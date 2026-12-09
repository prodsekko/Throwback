#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "UI/Theme.h"
#include "UI/Knob.h"
#include "UI/PaintingView.h"
#include "UI/AdvancedPanel.h"
#include "UI/PresetBrowser.h"

// Thin white line for PITCH (bottom right of the painting).
class PitchLine : public juce::Component
{
public:
    explicit PitchLine (juce::AudioProcessorValueTreeState&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    juce::Rectangle<float> lineArea() const;
    void setFromX (float x);
    juce::RangedAudioParameter* param = nullptr;
    std::unique_ptr<juce::ParameterAttachment> attachment;
    int value = 0;
};

// Everything that is drawn on top of the painting but is not interactive:
// the left shade, the title (with its intro) and the BACKIFIER caption.
class PaintingOverlay : public juce::Component, private juce::Timer
{
public:
    explicit PaintingOverlay (juce::AudioProcessorValueTreeState&);
    void paint (juce::Graphics&) override;
    bool hitTest (int, int) override { return false; }

private:
    void timerCallback() override;
    juce::AudioProcessorValueTreeState& apvts;
    double openTime;
    float lastValue = -1.0f;
};

// The whole interface at its design size (960 x 745); the editor scales it.
class MainView : public juce::Component, private juce::Timer
{
public:
    static constexpr int width = 960, height = 745;

    explicit MainView (ThrowbackProcessor&);
    ~MainView() override;
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    void timerCallback() override;
    void showSaveMenu();
    void saveAs();
    void flashSave (const juce::String& text);
    void toggleAdvanced();
    void toggleLibrary();
    juce::Rectangle<int> presetButtonArea() const;

    ThrowbackProcessor& proc;
    PaintingView painting;
    PaintingOverlay overlay;
    WoodKnob backifierKnob { true }, amountKnob, mixKnob;
    juce::AudioProcessorValueTreeState::SliderAttachment backifierAtt, amountAtt, mixAtt;
    PitchLine pitch;
    PillToggle freeze;
    juce::TextButton clearButton, advancedButton, saveButton;
    AdvancedPanel advanced;
    PresetBrowser browser;
    juce::Image frame;

    juce::String presetText, saveLabel { "SAVE" };
    bool clearArmed = false;
    double clearArmTime = 0.0, saveFlashTime = 0.0, openTime = 0.0;
};

class ThrowbackEditor : public juce::AudioProcessorEditor
{
public:
    explicit ThrowbackEditor (ThrowbackProcessor&);
    ~ThrowbackEditor() override;
    void resized() override;
    void paint (juce::Graphics&) override {}

private:
    // Drag to resize; a click without dragging opens the size menu.
    class Corner : public juce::ResizableCornerComponent
    {
    public:
        Corner (ThrowbackEditor& e) : juce::ResizableCornerComponent (&e, e.getConstrainer()), editor (e) {}
        void mouseDown (const juce::MouseEvent& m) override { dragged = false; juce::ResizableCornerComponent::mouseDown (m); }
        void mouseDrag (const juce::MouseEvent& m) override
        {
            if (m.getDistanceFromDragStart() > 3) dragged = true;
            juce::ResizableCornerComponent::mouseDrag (m);
        }
        void mouseUp (const juce::MouseEvent& m) override
        {
            juce::ResizableCornerComponent::mouseUp (m);
            if (! dragged) editor.showSizeMenu();
        }
    private:
        ThrowbackEditor& editor;
        bool dragged = false;
    };

    void showSizeMenu();

    ThrowbackProcessor& proc;
    juce::SharedResourcePointer<Theme::Fonts> fonts;
    Theme::LookAndFeel lookAndFeel;
    MainView view;
    std::unique_ptr<Corner> corner;
    static constexpr int minWidth = 640, maxWidth = 1920;
};
