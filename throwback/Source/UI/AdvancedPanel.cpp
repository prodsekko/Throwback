#include "AdvancedPanel.h"
#include "Theme.h"
#include "DSP/Params.h"

namespace
{
    void drawPill (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& text, bool on)
    {
        if (on) { g.setColour (Theme::navy); g.fillRoundedRectangle (r, r.getHeight() * 0.5f); }
        g.setColour (Theme::navy.withAlpha (on ? 1.0f : 0.35f));
        g.drawRoundedRectangle (r.reduced (0.5f), r.getHeight() * 0.5f, 1.0f);
        g.setColour (on ? Theme::cream : Theme::navy);
        g.setFont (Theme::serifBold (12.0f, 0.12f));
        g.drawText (text, r, juce::Justification::centred, false);
    }

    void sectionLabel (juce::Graphics& g, const juce::String& text, int x, int y)
    {
        g.setColour (Theme::navy);
        g.setFont (Theme::serifBold (12.0f, 0.24f));
        g.drawText (text, x, y, 400, 16, juce::Justification::centredLeft, false);
    }
}

// ---------------------------------------------------------------------------
SegmentedChoice::SegmentedChoice (juce::AudioProcessorValueTreeState& s, const juce::String& id, juce::StringArray l)
{
    param = dynamic_cast<juce::AudioParameterChoice*> (s.getParameter (id));
    jassert (param != nullptr);
    labels = l.isEmpty() ? param->choices : l;
    attachment = std::make_unique<juce::ParameterAttachment> (*param, [this] (float v) { current = juce::roundToInt (v); repaint(); });
    attachment->sendInitialUpdate();
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void SegmentedChoice::resized()
{
    boxes.clear();
    juce::GlyphArrangement ga;
    const auto font = Theme::serifBold (12.0f, 0.12f);
    float x = 0, y = 0;
    const float h = 26.0f, gap = 5.0f;
    for (auto& l : labels)
    {
        const float w = juce::GlyphArrangement::getStringWidth (font, l) + 22.0f;
        if (x > 0 && x + w > (float) getWidth()) { x = 0; y += h + gap; }
        boxes.add ({ x, y, w, h });
        x += w + gap;
    }
}

void SegmentedChoice::paint (juce::Graphics& g)
{
    for (int i = 0; i < boxes.size(); ++i)
        drawPill (g, boxes[i], labels[i], i == current);
}

void SegmentedChoice::mouseUp (const juce::MouseEvent& e)
{
    for (int i = 0; i < boxes.size(); ++i)
        if (boxes[i].contains (e.position))
            attachment->setValueAsCompleteGesture ((float) i);
}

// ---------------------------------------------------------------------------
PillToggle::PillToggle (juce::AudioProcessorValueTreeState& s, const juce::String& id, juce::String on, juce::String off)
    : onText (std::move (on)), offText (std::move (off))
{
    param = s.getParameter (id);
    attachment = std::make_unique<juce::ParameterAttachment> (*param, [this] (float v) { state = v > 0.5f; repaint(); });
    attachment->sendInitialUpdate();
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void PillToggle::paint (juce::Graphics& g)
{
    drawPill (g, getLocalBounds().toFloat().reduced (0.5f), state ? onText : offText, state);
}

void PillToggle::mouseUp (const juce::MouseEvent& e)
{
    if (getLocalBounds().contains (e.getPosition()))
        attachment->setValueAsCompleteGesture (state ? 0.0f : 1.0f);
}

// ---------------------------------------------------------------------------
Stepper::Stepper (juce::AudioProcessorValueTreeState& s, const juce::String& id)
{
    param = s.getParameter (id);
    const auto& r = param->getNormalisableRange();
    minV = (int) r.start; maxV = (int) r.end;
    attachment = std::make_unique<juce::ParameterAttachment> (*param, [this] (float v) { value = juce::roundToInt (v); repaint(); });
    attachment->sendInitialUpdate();
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void Stepper::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    const float h = r.getHeight();
    auto minus = r.removeFromLeft (h + 8), plus = r.removeFromRight (h + 8);
    drawPill (g, minus.reduced (1.0f), juce::String::fromUTF8 ("\xe2\x88\x92"), false);
    drawPill (g, plus.reduced (1.0f), "+", false);
    g.setColour (Theme::navy);
    g.setFont (Theme::serifItalic (22.0f));
    g.drawText (juce::String (value), r, juce::Justification::centred, false);
}

void Stepper::mouseUp (const juce::MouseEvent& e)
{
    const float h = (float) getHeight();
    int v = value;
    if (e.position.x < h + 8) --v;
    else if (e.position.x > (float) getWidth() - h - 8) ++v;
    v = juce::jlimit (minV, maxV, v);
    if (v != value) attachment->setValueAsCompleteGesture ((float) v);
}

// ---------------------------------------------------------------------------
LabeledKnob::LabeledKnob (juce::AudioProcessorValueTreeState& s, const juce::String& id, const juce::String& l)
    : label (l)
{
    param = s.getParameter (id);
    addAndMakeVisible (knob);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (s, id, knob);
    knob.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
    knob.onValueChange = [this] { repaint(); };
}

void LabeledKnob::resized()
{
    const int k = juce::jmin (getWidth(), getHeight() - 32);
    knob.setBounds ((getWidth() - k) / 2, 0, k, k);
}

void LabeledKnob::paint (juce::Graphics& g)
{
    const int k = knob.getHeight();
    g.setColour (Theme::navy);
    g.setFont (Theme::serifBold (11.0f, 0.2f));
    g.drawText (label, 0, k + 2, getWidth(), 14, juce::Justification::centred, false);
    g.setFont (Theme::serifItalic (14.0f));
    g.setColour (Theme::navySoft);
    g.drawText (param->getCurrentValueAsText(), 0, k + 15, getWidth(), 16, juce::Justification::centred, false);
}

// ---------------------------------------------------------------------------
AdvancedPanel::AdvancedPanel (juce::AudioProcessorValueTreeState& s)
    : apvts (s),
      profile (s, ParamIDs::profile),
      personality (s, ParamIDs::personality, { "AUTO", "ORGANIC", "DREAMY", "UNSTABLE" }),
      timing (s, ParamIDs::syncMode),
      division (s, ParamIDs::division),
      collMode (s, ParamIDs::collMode),
      collision (s, ParamIDs::collision, "ON", "OFF"),
      saveColl (s, ParamIDs::saveColl, "SAVE ON", "SAVE OFF"),
      smart (s, ParamIDs::smartCapture, "SMART", "REGULAR"),
      gens (s, ParamIDs::maxGens), memories (s, ParamIDs::maxMemories), voices (s, ParamIDs::maxVoices)
{
    for (auto* c : std::initializer_list<juce::Component*> { &profile, &personality, &timing, &division, &collMode,
                                                              &collision, &saveColl, &smart, &gens, &memories, &voices })
        addAndMakeVisible (c);

    auto add = [&] (juce::OwnedArray<LabeledKnob>& arr, const char* id, const char* label)
    { addAndMakeVisible (arr.add (new LabeledKnob (s, id, label))); };

    add (degKnobs, ParamIDs::blur, "BLUR");
    add (degKnobs, ParamIDs::aging, "AGING");
    add (degKnobs, ParamIDs::pitchInst, "PITCH");
    add (degKnobs, ParamIDs::saturation, "SATURATION");
    add (degKnobs, ParamIDs::temporal, "TEMPORAL");
    add (degKnobs, ParamIDs::digital, "DIGITAL");
    add (degKnobs, ParamIDs::lowCut, "LOW CUT");
    add (degKnobs, ParamIDs::dynDrift, "DRIFT");

    add (playKnobs, ParamIDs::sensitivity, "SENSITIVITY");
    add (playKnobs, ParamIDs::memSize, "SIZE");
    add (playKnobs, ParamIDs::crossfade, "XFADE");
    add (playKnobs, ParamIDs::randomness, "RANDOM");
    add (playKnobs, ParamIDs::humanize, "HUMANIZE");

    add (collKnobs, ParamIDs::collAmount, "AMOUNT");
    add (collKnobs, ParamIDs::collProb, "PROBABILITY");
    add (collKnobs, ParamIDs::mutation, "MUTATION");

    add (outKnobs, ParamIDs::width, "WIDTH");
    add (outKnobs, ParamIDs::outGain, "GAIN");

    closeButton.setButtonText ("CLOSE");
    closeButton.onClick = [this] { if (onClose) onClose(); };
    addAndMakeVisible (closeButton);
}

void AdvancedPanel::resized()
{
    closeButton.setBounds (getWidth() - 110, 20, 86, 30);

    // row 1: character + timing + generations
    profile.setBounds (26, 92, 190, 60);
    personality.setBounds (236, 92, 200, 60);
    timing.setBounds (456, 92, 130, 28);
    division.setBounds (456, 126, 200, 28);
    gens.setBounds (690, 92, 150, 34);

    // row 2: degradation
    for (int i = 0; i < degKnobs.size(); ++i)
        degKnobs[i]->setBounds (26 + i * 104, 208, 92, 76);

    // row 3: capture + playback
    smart.setBounds (26, 340, 96, 28);
    memories.setBounds (26, 400, 130, 30);
    voices.setBounds (170, 400, 130, 30);
    for (int i = 0; i < playKnobs.size(); ++i)
        playKnobs[i]->setBounds (330 + i * 104, 340, 92, 76);

    // row 4: collision + output
    collision.setBounds (26, 476, 70, 28);
    collMode.setBounds (106, 476, 290, 28);
    saveColl.setBounds (26, 512, 96, 28);
    for (int i = 0; i < collKnobs.size(); ++i)
        collKnobs[i]->setBounds (408 + i * 98, 466, 90, 76);
    for (int i = 0; i < outKnobs.size(); ++i)
        outKnobs[i]->setBounds (700 + i * 90, 476, 84, 76);
}

void AdvancedPanel::paint (juce::Graphics& g)
{
    g.fillAll (Theme::cream.withAlpha (0.98f));
    g.setColour (Theme::brass);
    g.fillRect (0, 0, getWidth(), 1);

    g.setColour (Theme::navy);
    g.setFont (Theme::script (50.0f));
    g.drawText ("Advanced", 26, 8, 400, 60, juce::Justification::centredLeft, false);

    sectionLabel (g, "PROFILE", 26, 70);
    sectionLabel (g, "PLAYBACK", 236, 70);
    sectionLabel (g, "TIMING", 456, 70);
    sectionLabel (g, "GENERATIONS", 690, 70);
    sectionLabel (g, "DEGRADATION  /  BLUR", 26, 186);
    sectionLabel (g, "CAPTURE", 26, 318);
    sectionLabel (g, "MEMORIES          VOICES", 26, 380);
    sectionLabel (g, "PLAYBACK", 330, 318);
    sectionLabel (g, "COLLISION", 26, 454);
    sectionLabel (g, "OUTPUT", 700, 454);

    g.setColour (Theme::rule);
    for (int y : { 178, 310, 446 })
        g.fillRect (26, y, getWidth() - 52, 1);
}
