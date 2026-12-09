#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

// Walnut radio knob: a fixed base (shadow + side), a rotating wooden top
// with an ivory pointer, and a fixed light layer on top, so it reads as a
// real 3D object. Brass ticks around show the value.
class WoodKnob : public juce::Slider
{
public:
    explicit WoodKnob (bool onDarkBackground = false);
    void paint (juce::Graphics&) override;
    void setOnDark (bool d) { onDark = d; repaint(); }

private:
    bool onDark = false;
    juce::Image base, top, light;
    juce::Image baseScaled, topScaled, lightScaled;   // pre-scaled to the drawn pixel size
    int scaledSize = 0;
};
