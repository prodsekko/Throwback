#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Knob.h"

// Small reusable controls bound to parameters ------------------------------

// Row of pill buttons for a choice parameter.
class SegmentedChoice : public juce::Component
{
public:
    SegmentedChoice (juce::AudioProcessorValueTreeState&, const juce::String& paramID, juce::StringArray labels = {});
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    juce::AudioParameterChoice* param = nullptr;
    std::unique_ptr<juce::ParameterAttachment> attachment;
    juce::StringArray labels;
    juce::Array<juce::Rectangle<float>> boxes;
    int current = 0;
};

// Pill that toggles a bool parameter.
class PillToggle : public juce::Component
{
public:
    PillToggle (juce::AudioProcessorValueTreeState&, const juce::String& paramID, juce::String onText, juce::String offText);
    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    juce::RangedAudioParameter* param = nullptr;
    std::unique_ptr<juce::ParameterAttachment> attachment;
    juce::String onText, offText;
    bool state = false;
};

// - value + for an int parameter.
class Stepper : public juce::Component
{
public:
    Stepper (juce::AudioProcessorValueTreeState&, const juce::String& paramID);
    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    juce::RangedAudioParameter* param = nullptr;
    std::unique_ptr<juce::ParameterAttachment> attachment;
    int value = 0, minV = 0, maxV = 1;
};

// Small wooden knob with its label and value.
class LabeledKnob : public juce::Component
{
public:
    LabeledKnob (juce::AudioProcessorValueTreeState&, const juce::String& paramID, const juce::String& label);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    WoodKnob knob;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    juce::RangedAudioParameter* param = nullptr;
    juce::String label;
};

// The Advanced page --------------------------------------------------------
class AdvancedPanel : public juce::Component
{
public:
    explicit AdvancedPanel (juce::AudioProcessorValueTreeState&);
    void paint (juce::Graphics&) override;
    void resized() override;
    std::function<void()> onClose;

private:
    juce::AudioProcessorValueTreeState& apvts;
    SegmentedChoice profile, personality, timing, division, collMode;
    PillToggle collision, saveColl, smart;
    Stepper gens, memories, voices;
    juce::OwnedArray<LabeledKnob> degKnobs, playKnobs, collKnobs, outKnobs;
    juce::TextButton closeButton;
};
