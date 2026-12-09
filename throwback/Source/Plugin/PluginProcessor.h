#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "DSP/Params.h"
#include "DSP/ParamReader.h"
#include "DSP/MemoryEngine.h"
#include "Presets/PresetManager.h"

class ThrowbackProcessor : public juce::AudioProcessor
{
public:
    ThrowbackProcessor();
    ~ThrowbackProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Throwback"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return presets->getCurrentName(); }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    MemoryEngine engine;
    std::unique_ptr<PresetManager> presets;

    int editorWidth = 960;
    // Counts CLEAR presses so the painting can show its petals.
    std::atomic<int> clearCount { 0 };
    void clearMemory() { engine.requestClear(); clearCount.fetch_add (1); }

private:
    ParamReader reader;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ThrowbackProcessor)
};
