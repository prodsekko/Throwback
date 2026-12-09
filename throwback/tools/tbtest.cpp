// Offline test for the THROWBACK engine.
//   tbtest <factory_presets.json> [seconds]
// Runs every factory preset on a synthetic loop (drums + chords) at 120 BPM
// and checks: no NaN, bounded peaks, memories captured, memories replayed,
// generations created, dry signal untouched when MIX = 0, CPU time.
#include <juce_audio_processors/juce_audio_processors.h>
#include "DSP/Params.h"
#include "DSP/ParamReader.h"
#include "DSP/MemoryEngine.h"
#include "Presets/PresetManager.h"

namespace
{
    struct DummyProcessor : juce::AudioProcessor
    {
        DummyProcessor() : juce::AudioProcessor (BusesProperties().withInput ("In", juce::AudioChannelSet::stereo())
                                                                    .withOutput ("Out", juce::AudioChannelSet::stereo())),
                           state (*this, nullptr, "PARAMS", createParameterLayout()) {}
        const juce::String getName() const override { return "dummy"; }
        void prepareToPlay (double, int) override {}
        void releaseResources() override {}
        void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override {}
        double getTailLengthSeconds() const override { return 0; }
        bool acceptsMidi() const override { return false; }
        bool producesMidi() const override { return false; }
        juce::AudioProcessorEditor* createEditor() override { return nullptr; }
        bool hasEditor() const override { return false; }
        int getNumPrograms() override { return 1; }
        int getCurrentProgram() override { return 0; }
        void setCurrentProgram (int) override {}
        const juce::String getProgramName (int) override { return {}; }
        void changeProgramName (int, const juce::String&) override {}
        void getStateInformation (juce::MemoryBlock&) override {}
        void setStateInformation (const void*, int) override {}
        juce::AudioProcessorValueTreeState state;
    };

    void makeSignal (juce::AudioBuffer<float>& b, double sr, int64_t startSample)
    {
        const double spb = 0.5 * sr;     // 120 BPM
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            const double t = (double) (startSample + i);
            const double beatPos = std::fmod (t, spb) / sr;
            const double barPos = std::fmod (t, spb * 4) / sr;
            float kick = (float) (std::exp (-beatPos * 18.0) * std::sin (2.0 * juce::MathConstants<double>::pi * (55.0 + 80.0 * std::exp (-beatPos * 30.0)) * beatPos));
            float hat = (float) (std::exp (-std::fmod (t, spb * 0.5) / sr * 60.0) * (std::sin (t * 1.7) * std::sin (t * 2.31)) * 0.15);
            const double chordF[3] = { 261.6, 329.6, 392.0 };
            float chord = 0;
            for (double f : chordF) chord += (float) std::sin (2.0 * juce::MathConstants<double>::pi * f * t / sr);
            chord *= 0.08f * (float) (0.6 + 0.4 * std::exp (-barPos * 1.5));
            // a quiet section every 8 bars
            const bool quiet = std::fmod (t, spb * 32) > spb * 28;
            const float v = quiet ? 0.0f : 0.45f * kick + hat + chord;
            b.setSample (0, i, v);
            b.setSample (1, i, v * 0.95f);
        }
    }
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc < 2) { std::printf ("usage: tbtest factory_presets.json [seconds]\n"); return 2; }
    const double seconds = argc > 2 ? juce::String (argv[2]).getDoubleValue() : 24.0;
    const auto json = juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]).loadFileAsString();

    DummyProcessor proc;
    PresetManager presets (proc.state, json);
    ParamReader reader (proc.state);
    std::printf ("factory presets: %d\n", presets.getFactory().size());
    if (presets.getFactory().size() != 100) { std::printf ("FAIL: expected 100 presets\n"); return 1; }

    const double sr = 48000.0;
    const int block = 256;
    int failures = 0;
    double totalCpu = 0;
    juce::Array<double> wetLevels;

    for (auto& preset : presets.getFactory())
    {
        presets.load (preset);
        auto p = reader.read();

        MemoryEngine engine;
        engine.prepare (sr, block);
        juce::AudioBuffer<float> buf (2, block), dry (2, block);
        TransportInfo t; t.hasInfo = true; t.isPlaying = true; t.bpm = 120.0; t.hasPpq = true;

        double peak = 0, wetEnergy = 0, dryEnergy = 0, wetPeakBlock = 0; bool nan = false;
        const int64_t total = (int64_t) (seconds * sr);
        const auto startTime = juce::Time::getMillisecondCounterHiRes();
        int maxGen = 0, maxMem = 0;
        for (int64_t pos = 0; pos < total; pos += block)
        {
            makeSignal (buf, sr, pos);
            dry.makeCopyOf (buf, true);
            t.ppq = (double) pos / (0.5 * sr);
            engine.process (buf, p, t);
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < block; ++i)
                {
                    const float v = buf.getSample (ch, i);
                    if (! std::isfinite (v)) nan = true;
                    peak = juce::jmax (peak, (double) std::abs (v));
                    const float w = v - dry.getSample (ch, i);
                    wetEnergy += (double) w * w;
                    dryEnergy += (double) dry.getSample (ch, i) * dry.getSample (ch, i);
                }
            if ((pos / block) % 64 == 0) juce::Thread::sleep (1);   // let the worker run
            maxGen = juce::jmax (maxGen, engine.getHighestGeneration());
            maxMem = juce::jmax (maxMem, engine.getNumMemories());
        }
        const double ms = juce::Time::getMillisecondCounterHiRes() - startTime;
        totalCpu += ms;
        const double wetRms = std::sqrt (wetEnergy / (2.0 * (double) total));
        const double dryRms = std::sqrt (dryEnergy / (2.0 * (double) total));
        wetLevels.add (wetRms);
        const bool bad = nan || peak > 2.0 || maxMem == 0 || engine.getTriggerCount() == 0 || wetRms < 1.0e-4;
        if (bad) ++failures;
        std::printf ("%-24s %-24s dry/wet %5.1f dB peak %5.2f  wet %6.4f  mem %2d  gen %2d  trig %3u  cpu %5.1f%% %s\n",
                     preset.name.toRawUTF8(), preset.category.toRawUTF8(), juce::Decibels::gainToDecibels (wetRms / dryRms), peak, wetRms, maxMem, maxGen,
                     engine.getTriggerCount(), 100.0 * ms / (seconds * 1000.0), bad ? "  <-- FAIL" : "");
        engine.release();
    }

    // MIX = 0: the dry signal must come out untouched
    {
        auto p = reader.read();
        p.mix = 0.0f; p.outGainDb = 0.0f;
        MemoryEngine engine; engine.prepare (sr, block);
        juce::AudioBuffer<float> buf (2, block), dry (2, block);
        TransportInfo t; t.hasInfo = true; t.isPlaying = true; t.hasPpq = true;
        double maxDiff = 0;
        for (int64_t pos = 0; pos < (int64_t) (8 * sr); pos += block)
        {
            makeSignal (buf, sr, pos); dry.makeCopyOf (buf, true);
            t.ppq = (double) pos / (0.5 * sr);
            engine.process (buf, p, t);
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < block; ++i)
                    maxDiff = juce::jmax (maxDiff, (double) std::abs (buf.getSample (ch, i) - dry.getSample (ch, i)));
        }
        std::printf ("MIX=0 dry check: max difference %.8f %s\n", maxDiff, maxDiff < 1.0e-5 ? "ok" : "FAIL");
        if (maxDiff >= 1.0e-5) ++failures;
        engine.release();
    }

    // state round trip
    {
        MemoryEngine a; a.prepare (sr, block);
        auto p = reader.read(); p.amount = 0.7f;
        juce::AudioBuffer<float> buf (2, block);
        TransportInfo t;
        for (int64_t pos = 0; pos < (int64_t) (6 * sr); pos += block) { makeSignal (buf, sr, pos); a.process (buf, p, t); }
        juce::ValueTree tree ("MEMORIES");
        a.saveMemories (tree);
        MemoryEngine b; b.prepare (sr, block);
        b.loadMemories (tree);
        buf.clear(); b.process (buf, p, t);
        std::printf ("state round trip: saved %d, restored %d %s\n", tree.getNumChildren(), b.getNumMemories(),
                     b.getNumMemories() == tree.getNumChildren() && tree.getNumChildren() > 0 ? "ok" : "FAIL");
        if (b.getNumMemories() != tree.getNumChildren() || tree.getNumChildren() == 0) ++failures;
        a.release(); b.release();
    }

    std::printf ("average CPU per preset: %.2f%% of real time\n", 100.0 * totalCpu / (seconds * 1000.0 * presets.getFactory().size()));
    std::printf ("%s (%d failures)\n", failures == 0 ? "ALL OK" : "FAILURES", failures);
    return failures == 0 ? 0 : 1;
}
