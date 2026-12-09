#include "PluginEditor.h"

namespace
{
    // Layout of the design (960 x 745): frame 40 px, painting 880 x 579.
    const juce::Rectangle<int> paintingArea { 40, 40, 880, 579 };
    const juce::Rectangle<int> bandArea { 40, 619, 880, 86 };

    double nowSeconds() { return juce::Time::getMillisecondCounterHiRes() * 0.001; }

    juce::String uni (const char* utf8) { return juce::String::fromUTF8 (utf8); }
}

// ---------------------------------------------------------------------------
// PitchLine
// ---------------------------------------------------------------------------
PitchLine::PitchLine (juce::AudioProcessorValueTreeState& s)
{
    param = s.getParameter (ParamIDs::pitch);
    attachment = std::make_unique<juce::ParameterAttachment> (*param, [this] (float v) { value = juce::roundToInt (v); repaint(); });
    attachment->sendInitialUpdate();
    setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
}

juce::Rectangle<float> PitchLine::lineArea() const { return { 6.0f, 26.0f, (float) getWidth() - 12.0f, 12.0f }; }

void PitchLine::paint (juce::Graphics& g)
{
    const auto line = lineArea();
    const float y = line.getCentreY();
    const float prop = (float) (value + 12) / 24.0f;
    const float hx = line.getX() + prop * line.getWidth();

    const juce::String valueText = (value > 0 ? "+" : value < 0 ? uni ("\xe2\x88\x92") : juce::String()) + juce::String (std::abs (value)) + " st";
    Theme::drawShadowedText (g, "PITCH", { 0.0f, 0.0f, 120.0f, 20.0f }, juce::Justification::centredLeft, Theme::serifBold (12.0f, 0.24f), Theme::creamText);
    Theme::drawShadowedText (g, valueText, { (float) getWidth() - 120.0f, 0.0f, 120.0f, 20.0f }, juce::Justification::centredRight, Theme::serifItalic (18.0f), Theme::creamText);

    g.setColour (juce::Colours::black.withAlpha (0.25f));
    g.fillRect (line.getX(), y + 0.5f, line.getWidth(), 1.0f);
    g.setColour (Theme::creamText.withAlpha (0.8f));
    g.fillRect (line.getX(), y - 0.5f, line.getWidth(), 1.0f);
    g.fillRect (line.getCentreX() - 0.5f, y - 5.0f, 1.0f, 10.0f);   // centre tick
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillEllipse (hx - 5.5f, y - 4.5f, 11.0f, 11.0f);
    g.setColour (Theme::creamText);
    g.fillEllipse (hx - 5.5f, y - 5.5f, 11.0f, 11.0f);

    g.setFont (Theme::serif (12.0f));
    g.setColour (Theme::creamText.withAlpha (0.75f));
    g.drawText (uni ("\xe2\x88\x92" "12"), 0, 40, 40, 14, juce::Justification::centredLeft, false);
    g.drawText ("0", getWidth() / 2 - 20, 40, 40, 14, juce::Justification::centred, false);
    g.drawText ("+12", getWidth() - 40, 40, 40, 14, juce::Justification::centredRight, false);
}

void PitchLine::setFromX (float x)
{
    const auto line = lineArea();
    const int v = juce::roundToInt (juce::jlimit (0.0f, 1.0f, (x - line.getX()) / line.getWidth()) * 24.0f) - 12;
    if (v != value) attachment->setValueAsPartOfGesture ((float) v);
}

void PitchLine::mouseDown (const juce::MouseEvent& e) { attachment->beginGesture(); setFromX (e.position.x); }
void PitchLine::mouseDrag (const juce::MouseEvent& e) { setFromX (e.position.x); }
void PitchLine::mouseUp (const juce::MouseEvent&) { attachment->endGesture(); }
void PitchLine::mouseDoubleClick (const juce::MouseEvent&) { attachment->setValueAsCompleteGesture (0.0f); }

// ---------------------------------------------------------------------------
// PaintingOverlay
// ---------------------------------------------------------------------------
PaintingOverlay::PaintingOverlay (juce::AudioProcessorValueTreeState& s) : apvts (s), openTime (nowSeconds())
{
    setInterceptsMouseClicks (false, false);
    startTimerHz (30);
}

void PaintingOverlay::timerCallback()
{
    const float v = apvts.getRawParameterValue (ParamIDs::backifier)->load();
    if (nowSeconds() - openTime < 4.0 || std::abs (v - lastValue) > 0.0005f)
    {
        lastValue = v;
        repaint();
    }
}

void PaintingOverlay::paint (juce::Graphics& g)
{
    const float w = (float) getWidth(), h = (float) getHeight();

    // shade on the left so the title and knob read well
    juce::ColourGradient shade (juce::Colour (0x8c08100e), 0.0f, 0.0f, juce::Colour (0x0008100e), w * 0.48f, 0.0f, false);
    shade.addColour (0.66, juce::Colour (0x2608100e));
    g.setGradientFill (shade);
    g.fillRect (0.0f, 0.0f, w * 0.48f, h);

    // title: fades in once she has settled on the swing (only on opening)
    const double t = nowSeconds() - openTime;
    const float u = (float) juce::jlimit (0.0, 1.0, (t - 2.6) / 1.1);
    const float a = 1.0f - std::pow (1.0f - u, 2.0f);
    if (a > 0.0f)
    {
        juce::Graphics::ScopedSaveState save (g);
        g.setOpacity (a);
        Theme::drawShadowedText (g, "Throwback", { 30.0f, 30.0f + 10.0f * (1.0f - a), 520.0f, 100.0f },
                                 juce::Justification::centredLeft, Theme::script (88.0f), Theme::creamText, 0.5f);
    }

    // BACKIFIER caption under the big knob
    const float v = apvts.getRawParameterValue (ParamIDs::backifier)->load();
    Theme::drawShadowedText (g, "BACKIFIER", { 0.0f, 390.0f, 230.0f, 18.0f }, juce::Justification::centred,
                             Theme::serifBold (14.0f, 0.24f), Theme::creamText);
    Theme::drawShadowedText (g, juce::String (juce::roundToInt (v * 100.0f)) + " %", { 0.0f, 410.0f, 230.0f, 24.0f },
                             juce::Justification::centred, Theme::serifItalic (22.0f), Theme::creamText);
}

// ---------------------------------------------------------------------------
// MainView
// ---------------------------------------------------------------------------
MainView::MainView (ThrowbackProcessor& p)
    : proc (p),
      painting ({ p.apvts.getRawParameterValue (ParamIDs::backifier), p.apvts.getRawParameterValue (ParamIDs::amount),
                  p.apvts.getRawParameterValue (ParamIDs::mix), p.apvts.getRawParameterValue (ParamIDs::freeze), &p.clearCount }),
      overlay (p.apvts),
      backifierAtt (p.apvts, ParamIDs::backifier, backifierKnob),
      amountAtt (p.apvts, ParamIDs::amount, amountKnob),
      mixAtt (p.apvts, ParamIDs::mix, mixKnob),
      pitch (p.apvts),
      freeze (p.apvts, ParamIDs::freeze, "FREEZE", "FREEZE"),
      advanced (p.apvts),
      browser (*p.presets)
{
    setOpaque (true);
    frame = Theme::image ("frame.png");

    addAndMakeVisible (painting);
    addAndMakeVisible (overlay);
    for (auto* k : { &backifierKnob, &amountKnob, &mixKnob })
    {
        addAndMakeVisible (k);
        auto* prm = p.apvts.getParameter (k == &backifierKnob ? ParamIDs::backifier : k == &amountKnob ? ParamIDs::amount : ParamIDs::mix);
        k->setDoubleClickReturnValue (true, prm->convertFrom0to1 (prm->getDefaultValue()));
        k->onValueChange = [this] { repaint (bandArea); };
    }
    addAndMakeVisible (pitch);
    addAndMakeVisible (freeze);

    clearButton.setButtonText ("CLEAR");
    clearButton.onClick = [this]
    {
        if (! clearArmed)
        {
            clearArmed = true; clearArmTime = nowSeconds();
            clearButton.setButtonText (uni ("\xc2\xbfSEGURO?"));
            clearButton.getProperties().set ("danger", true);
            clearButton.setColour (juce::TextButton::textColourOffId, Theme::cream);
            return;
        }
        clearArmed = false; clearButton.setButtonText ("CLEAR");
        clearButton.getProperties().set ("danger", false);
        clearButton.setColour (juce::TextButton::textColourOffId, Theme::navy);
        proc.clearMemory();
    };
    addAndMakeVisible (clearButton);

    advancedButton.setButtonText ("ADVANCED");
    advancedButton.onClick = [this] { toggleAdvanced(); };
    addAndMakeVisible (advancedButton);

    saveButton.setButtonText ("SAVE");
    saveButton.onClick = [this] { showSaveMenu(); };
    saveButton.setColour (juce::TextButton::textColourOffId, Theme::creamText);
    saveButton.getProperties().set ("onPainting", true);
    addAndMakeVisible (saveButton);

    advanced.onClose = [this] { toggleAdvanced(); };
    addChildComponent (advanced);

    browser.onClose = [this] { toggleLibrary(); };
    browser.onPresetLoaded = [this] { toggleLibrary(); };
    addChildComponent (browser);

    openTime = nowSeconds();
    setAlpha (0.0f);
    startTimerHz (30);
}

MainView::~MainView() { stopTimer(); }

juce::Rectangle<int> MainView::presetButtonArea() const
{
    const auto text = "PRESET  " + uni ("\xc2\xb7") + "  " + presetText;
    const int w = juce::GlyphArrangement::getStringWidthInt (Theme::serifBold (13.0f, 0.2f), text) + 30;
    return { paintingArea.getX() + 64, paintingArea.getY() + 160, juce::jmin (w, 420), 28 };
}

void MainView::timerCallback()
{
    const double now = nowSeconds();
    if (getAlpha() < 1.0f) setAlpha ((float) juce::jlimit (0.0, 1.0, (now - openTime) / 0.35));

    if (clearArmed && now - clearArmTime > 2.5)
    {
        clearArmed = false; clearButton.setButtonText ("CLEAR");
        clearButton.getProperties().set ("danger", false);
        clearButton.setColour (juce::TextButton::textColourOffId, Theme::navy);
    }
    if (saveFlashTime > 0.0 && now - saveFlashTime > 1.6) { saveFlashTime = 0.0; saveButton.setButtonText ("SAVE"); }

    auto text = proc.presets->getCurrentName().toUpperCase();
    if (proc.presets->isModified()) text << " *";
    if (text != presetText) { presetText = text; repaint (presetButtonArea().expanded (60, 4)); }
}

void MainView::resized()
{
    painting.setBounds (paintingArea);
    overlay.setBounds (paintingArea);
    backifierKnob.setBounds (paintingArea.getX() + 40, paintingArea.getY() + 232, 150, 150);
    saveButton.setBounds (paintingArea.getX() + 18, paintingArea.getBottom() - 18 - 32, 96, 32);
    pitch.setBounds (paintingArea.getRight() - 26 - 230, paintingArea.getBottom() - 22 - 56, 230, 56);

    const int cy = bandArea.getCentreY();
    amountKnob.setBounds (268, cy - 29, 58, 58);
    mixKnob.setBounds (432, cy - 29, 58, 58);
    freeze.setBounds (612, cy - 15, 84, 30);
    clearButton.setBounds (702, cy - 15, 92, 30);
    advancedButton.setBounds (800, cy - 15, 104, 30);

    advanced.setBounds (paintingArea);
    browser.setBounds (paintingArea);
}

void MainView::paint (juce::Graphics& g)
{
    g.fillAll (Theme::cream);
    g.setColour (Theme::rule);
    g.fillRect (bandArea.getX(), bandArea.getY(), bandArea.getWidth(), 1);

    // SEKKO'S LAB
    g.setColour (Theme::navy);
    g.setFont (Theme::serifBold (18.0f, 0.3f));
    g.drawText ("SEKKO'S LAB", 60, bandArea.getY() + 22, 200, 22, juce::Justification::centredLeft, false);
    g.setColour (Theme::navySoft);
    g.setFont (Theme::serifItalic (15.0f));
    g.drawText ("memory & degradation", 60, bandArea.getY() + 44, 200, 18, juce::Justification::centredLeft, false);

    auto caption = [&] (const juce::String& name, const juce::String& id, int x)
    {
        g.setColour (Theme::navy);
        g.setFont (Theme::serifBold (12.0f, 0.24f));
        g.drawText (name, x, bandArea.getCentreY() - 18, 100, 16, juce::Justification::centredLeft, false);
        g.setFont (Theme::serifItalic (18.0f));
        g.drawText (proc.apvts.getParameter (id)->getCurrentValueAsText(), x, bandArea.getCentreY() - 2, 100, 20,
                    juce::Justification::centredLeft, false);
    };
    caption ("AMOUNT", ParamIDs::amount, 336);
    caption ("MIX", ParamIDs::mix, 500);
}

void MainView::paintOverChildren (juce::Graphics& g)
{
    // preset selector (drawn here so it sits above the painting layers)
    if (! advanced.isVisible() && ! browser.isVisible())
    {
        const auto r = presetButtonArea().toFloat();
        const auto text = "PRESET  " + uni ("\xc2\xb7") + "  " + presetText;
        Theme::drawShadowedText (g, text, r.withTrimmedRight (20.0f), juce::Justification::centredLeft,
                                 Theme::serifBold (13.0f, 0.2f), Theme::creamText);
        g.setColour (Theme::creamText.withAlpha (0.55f));
        g.fillRect (r.getX(), r.getBottom() - 1.0f, r.getWidth(), 1.0f);
        juce::Path caret;
        caret.startNewSubPath (r.getRight() - 14.0f, r.getCentreY() - 2.0f);
        caret.lineTo (r.getRight() - 9.0f, r.getCentreY() + 3.0f);
        caret.lineTo (r.getRight() - 4.0f, r.getCentreY() - 2.0f);
        g.setColour (Theme::creamText);
        g.strokePath (caret, juce::PathStrokeType (1.4f));
    }

    if (frame.isValid())
    {
        g.setOpacity (1.0f);
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImage (frame, getLocalBounds().toFloat(), juce::RectanglePlacement::stretchToFit);
    }
}

void MainView::mouseUp (const juce::MouseEvent& e)
{
    if (! advanced.isVisible() && ! browser.isVisible() && presetButtonArea().contains (e.getPosition()))
        toggleLibrary();
}

void MainView::toggleAdvanced()
{
    browser.setVisible (false);
    advanced.setVisible (! advanced.isVisible());
    advancedButton.setToggleState (advanced.isVisible(), juce::dontSendNotification);
    repaint();
}

void MainView::toggleLibrary()
{
    advanced.setVisible (false);
    advancedButton.setToggleState (false, juce::dontSendNotification);
    if (! browser.isVisible()) browser.refresh();
    browser.setVisible (! browser.isVisible());
    repaint();
}

void MainView::flashSave (const juce::String& text)
{
    saveButton.setButtonText (text);
    saveFlashTime = nowSeconds();
}

void MainView::showSaveMenu()
{
    juce::PopupMenu m;
    m.addItem (1, "SAVE");
    m.addItem (2, uni ("SAVE AS\xe2\x80\xa6"));
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&saveButton), [this] (int r)
    {
        auto& pm = *proc.presets;
        if (r == 1)
        {
            if (pm.currentIsFactory() || pm.getCurrentKey().isEmpty()) { saveAs(); return; }
            PresetBrowser::confirm (this, "Save", uni ("\xc2\xbfSobrescribir \"") + pm.getCurrentName() + "\"?", "SAVE", [this]
            {
                const auto err = proc.presets->saveCurrent();
                flashSave (err.isEmpty() ? "SAVED" : "ERROR");
            });
        }
        else if (r == 2) saveAs();
    });
}

void MainView::saveAs()
{
    auto& pm = *proc.presets;
    const auto initial = pm.currentIsFactory() ? pm.getCurrentName() + " 2" : pm.getCurrentName();
    PresetBrowser::askForText (this, "Save As", uni ("Guarda el sonido actual como un preset de usuario."), initial, nullptr,
                               "Carpeta", "User", [this] (juce::String name, juce::String folder)
    {
        auto& p = *proc.presets;
        if (PresetManager::sanitiseName (name).isEmpty()) { flashSave ("NO NAME"); return; }
        if (p.userPresetExists (name, folder))
        {
            PresetBrowser::confirm (this, "Save As", uni ("Ya existe \"") + name + uni ("\". \xc2\xbfSobrescribir?"), "SAVE", [this, name, folder]
            {
                flashSave (proc.presets->saveAs (name, folder, true).isEmpty() ? "SAVED" : "ERROR");
            });
            return;
        }
        flashSave (p.saveAs (name, folder, false).isEmpty() ? "SAVED" : "ERROR");
    });
}

// ---------------------------------------------------------------------------
// Editor window (scaling + resize corner + size menu)
// ---------------------------------------------------------------------------
ThrowbackEditor::ThrowbackEditor (ThrowbackProcessor& p)
    : AudioProcessorEditor (&p), proc (p), view (p)
{
    setOpaque (true);
    setLookAndFeel (&lookAndFeel);
    addAndMakeVisible (view);

    setResizable (true, false);
    setResizeLimits (minWidth, juce::roundToInt (minWidth * (double) MainView::height / MainView::width),
                     maxWidth, juce::roundToInt (maxWidth * (double) MainView::height / MainView::width));
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) MainView::width / (double) MainView::height);

    corner = std::make_unique<Corner> (*this);
    addAndMakeVisible (*corner);

    const int w = juce::jlimit (minWidth, maxWidth, proc.editorWidth);
    setSize (w, juce::roundToInt (w * (double) MainView::height / MainView::width));
}

ThrowbackEditor::~ThrowbackEditor()
{
    setLookAndFeel (nullptr);
}

void ThrowbackEditor::resized()
{
    const float scale = (float) getWidth() / (float) MainView::width;
    view.setTransform ({});
    view.setBounds (0, 0, MainView::width, MainView::height);
    view.setTransform (juce::AffineTransform::scale (scale));
    if (corner != nullptr) corner->setBounds (getWidth() - 22, getHeight() - 22, 20, 20);
    proc.editorWidth = getWidth();
}

void ThrowbackEditor::showSizeMenu()
{
    juce::PopupMenu m;
    const int sizes[] = { 75, 100, 125, 150, 200 };
    const int current = juce::roundToInt (100.0 * getWidth() / MainView::width);
    for (int s : sizes)
        m.addItem (s, juce::String (s) + " %", true, std::abs (current - s) <= 2);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (corner.get()), [this] (int r)
    {
        if (r <= 0) return;
        const int w = juce::jlimit (minWidth, maxWidth, MainView::width * r / 100);
        setSize (w, juce::roundToInt (w * (double) MainView::height / MainView::width));
    });
}
