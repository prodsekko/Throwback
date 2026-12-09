#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <TBAssets.h>

ThrowbackProcessor::ThrowbackProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createParameterLayout()),
      reader (apvts)
{
    presets = std::make_unique<PresetManager> (apvts,
        juce::String::fromUTF8 (TBAssets::factory_presets_json, TBAssets::factory_presets_jsonSize));

    // A fresh instance starts on the first factory preset; a saved project
    // replaces this in setStateInformation().
    if (! presets->getFactory().isEmpty())
        presets->load (presets->getFactory().getReference (0));
}

ThrowbackProcessor::~ThrowbackProcessor()
{
    engine.release();
}

void ThrowbackProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, samplesPerBlock);
}

void ThrowbackProcessor::releaseResources()
{
}

bool ThrowbackProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

void ThrowbackProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());

    TransportInfo t;
    if (auto* head = getPlayHead())
    {
        if (auto pos = head->getPosition())
        {
            t.hasInfo = true;
            t.isPlaying = pos->getIsPlaying();
            if (auto bpm = pos->getBpm()) t.bpm = *bpm;
            if (auto ppq = pos->getPpqPosition()) { t.hasPpq = true; t.ppq = *ppq; }
        }
    }

    engine.process (buffer, reader.read(), t);
}

juce::AudioProcessorEditor* ThrowbackProcessor::createEditor()
{
    return new ThrowbackEditor (*this);
}

// ---------------------------------------------------------------------------
// State: parameters, preset name, editor size and (16-bit) memories.
// ---------------------------------------------------------------------------
void ThrowbackProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    juce::ValueTree root ("THROWBACK");
    root.setProperty ("version", 1, nullptr);
    root.setProperty ("editorWidth", editorWidth, nullptr);
    presets->writeState (root);
    root.appendChild (apvts.copyState(), nullptr);

    juce::ValueTree mem ("MEMORIES");
    engine.saveMemories (mem);
    root.appendChild (mem, nullptr);

    juce::MemoryOutputStream os (destData, false);
    root.writeToStream (os);
}

void ThrowbackProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    const auto root = juce::ValueTree::readFromData (data, (size_t) sizeInBytes);
    if (! root.isValid() || ! root.hasType ("THROWBACK"))
        return;                                  // corrupt or foreign data: keep the current state

    const auto params = root.getChildWithName (apvts.state.getType());
    if (params.isValid())
        apvts.replaceState (params);

    editorWidth = (int) root.getProperty ("editorWidth", 960);
    presets->readState (root);

    const auto mem = root.getChildWithName ("MEMORIES");
    if (mem.isValid())
        engine.loadMemories (mem);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ThrowbackProcessor();
}
