#include "Theme.h"
#include <TBAssets.h>

namespace
{
    juce::Typeface::Ptr load (const void* data, int size)
    {
        return juce::Typeface::createSystemTypefaceFor (data, (size_t) size);
    }
}

Theme::Fonts::Fonts()
    : script (load (TBAssets::MonsieurLaDoulaiseRegular_ttf, TBAssets::MonsieurLaDoulaiseRegular_ttfSize)),
      serif  (load (TBAssets::CormorantGaramondRegular_ttf, TBAssets::CormorantGaramondRegular_ttfSize)),
      italic (load (TBAssets::CormorantGaramondItalic_ttf, TBAssets::CormorantGaramondItalic_ttfSize)),
      bold   (load (TBAssets::CormorantGaramondBold_ttf, TBAssets::CormorantGaramondBold_ttfSize))
{
}

namespace Theme
{
    juce::Font script (float h)      { juce::SharedResourcePointer<Fonts> f; return juce::Font (juce::FontOptions (f->script).withHeight (h)); }
    juce::Font serif (float h)       { juce::SharedResourcePointer<Fonts> f; return juce::Font (juce::FontOptions (f->serif).withHeight (h)); }
    juce::Font serifItalic (float h) { juce::SharedResourcePointer<Fonts> f; return juce::Font (juce::FontOptions (f->italic).withHeight (h)); }
    juce::Font serifBold (float h, float tracking)
    {
        juce::SharedResourcePointer<Fonts> f;
        return juce::Font (juce::FontOptions (f->bold).withHeight (h).withKerningFactor (tracking));
    }

    juce::Image image (const char* name)
    {
        int size = 0;
        const juce::String resName = juce::String (name).replaceCharacter ('.', '_');
        const char* data = TBAssets::getNamedResource (resName.toRawUTF8(), size);
        return data != nullptr ? juce::ImageCache::getFromMemory (data, size) : juce::Image();
    }

    void drawShadowedText (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> area,
                           juce::Justification just, const juce::Font& font, juce::Colour colour, float shadowAlpha)
    {
        g.setFont (font);
        g.setColour (juce::Colours::black.withAlpha (shadowAlpha * 0.5f));
        g.drawText (text, area.translated (0.0f, 1.5f), just, false);
        g.setColour (juce::Colours::black.withAlpha (shadowAlpha * 0.25f));
        g.drawText (text, area.translated (0.0f, 2.5f), just, false);
        g.setColour (colour);
        g.drawText (text, area, just, false);
    }

    // -----------------------------------------------------------------------
    LookAndFeel::LookAndFeel()
    {
        setColour (juce::PopupMenu::backgroundColourId, cream);
        setColour (juce::PopupMenu::textColourId, navy);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, navy);
        setColour (juce::PopupMenu::highlightedTextColourId, cream);
        setColour (juce::AlertWindow::backgroundColourId, cream);
        setColour (juce::AlertWindow::textColourId, navy);
        setColour (juce::AlertWindow::outlineColourId, brass);
        setColour (juce::TextButton::buttonColourId, juce::Colours::transparentBlack);
        setColour (juce::TextButton::textColourOffId, navy);
        setColour (juce::TextButton::textColourOnId, cream);
        setColour (juce::TextEditor::backgroundColourId, juce::Colours::transparentBlack);
        setColour (juce::TextEditor::textColourId, navy);
        setColour (juce::TextEditor::highlightColourId, brass.withAlpha (0.4f));
        setColour (juce::TextEditor::outlineColourId, navy.withAlpha (0.35f));
        setColour (juce::TextEditor::focusedOutlineColourId, navy);
        setColour (juce::CaretComponent::caretColourId, navy);
        setColour (juce::ComboBox::backgroundColourId, cream);
        setColour (juce::ComboBox::textColourId, navy);
        setColour (juce::ComboBox::outlineColourId, navy.withAlpha (0.35f));
        setColour (juce::ComboBox::arrowColourId, navy);
        setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
        setColour (juce::ScrollBar::thumbColourId, navy.withAlpha (0.3f));
    }

    void LookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int width, int height)
    {
        g.fillAll (cream);
        g.setColour (brass);
        g.drawRect (0, 0, width, height, 1);
    }

    void LookAndFeel::drawPopupMenuItem (juce::Graphics& g, const juce::Rectangle<int>& area, bool isSeparator, bool isActive,
                                         bool isHighlighted, bool isTicked, bool, const juce::String& text,
                                         const juce::String&, const juce::Drawable*, const juce::Colour*)
    {
        if (isSeparator)
        {
            g.setColour (rule);
            g.fillRect (area.reduced (8, 0).withHeight (1).withY (area.getCentreY()));
            return;
        }
        auto r = area.reduced (4, 1);
        if (isHighlighted && isActive)
        {
            g.setColour (navy);
            g.fillRoundedRectangle (r.toFloat(), 3.0f);
        }
        g.setColour (isHighlighted && isActive ? cream : navy.withAlpha (isActive ? 1.0f : 0.4f));
        g.setFont (serifBold (14.0f, 0.12f));
        g.drawText ((isTicked ? juce::String::fromUTF8 ("\xe2\x80\xa2  ") : juce::String ("   ")) + text,
                    r.reduced (10, 0), juce::Justification::centredLeft, true);
    }

    juce::Font LookAndFeel::getPopupMenuFont() { return serifBold (15.0f, 0.12f); }

    void LookAndFeel::drawCornerResizer (juce::Graphics& g, int w, int h, bool isMouseOver, bool isMouseDragging)
    {
        const float alpha = isMouseDragging ? 0.95f : (isMouseOver ? 0.8f : 0.55f);
        g.setColour (juce::Colour (0xff6b5a44).withAlpha (alpha));
        const float s = (float) juce::jmin (w, h);
        for (int i = 1; i <= 3; ++i)
        {
            const float d = s * 0.28f * (float) i;
            g.drawLine ((float) w - d, (float) h - 2.0f, (float) w - 2.0f, (float) h - d, 1.6f);
        }
    }

    juce::Font LookAndFeel::getAlertWindowTitleFont()   { return script (44.0f); }
    juce::Font LookAndFeel::getAlertWindowMessageFont() { return serif (18.0f); }
    juce::Font LookAndFeel::getAlertWindowFont()        { return serif (17.0f); }
    juce::Font LookAndFeel::getTextButtonFont (juce::TextButton&, int) { return serifBold (13.0f, 0.18f); }

    void LookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
    {
        auto r = b.getLocalBounds().toFloat().reduced (1.0f);
        const float rad = r.getHeight() * 0.5f;
        if ((bool) b.getProperties().getWithDefault ("onPainting", false))
        {
            g.setColour (juce::Colour (0xff0e1614).withAlpha (over || down ? 0.75f : 0.55f));
            g.fillRoundedRectangle (r, rad);
            g.setColour (creamText.withAlpha (0.45f));
            g.drawRoundedRectangle (r, rad, 1.0f);
            return;
        }
        if ((bool) b.getProperties().getWithDefault ("danger", false))
        {
            g.setColour (danger);
            g.fillRoundedRectangle (r, rad);
            return;
        }
        const bool on = b.getToggleState();
        if (on) { g.setColour (navy); g.fillRoundedRectangle (r, rad); }
        else if (down) { g.setColour (navy.withAlpha (0.12f)); g.fillRoundedRectangle (r, rad); }
        g.setColour (navy.withAlpha (over ? 0.9f : 0.4f));
        g.drawRoundedRectangle (r, rad, 1.0f);
    }

    void LookAndFeel::fillTextEditorBackground (juce::Graphics& g, int w, int h, juce::TextEditor&)
    {
        g.setColour (juce::Colours::white.withAlpha (0.35f));
        g.fillRoundedRectangle (0.0f, 0.0f, (float) w, (float) h, 4.0f);
    }

    void LookAndFeel::drawTextEditorOutline (juce::Graphics& g, int w, int h, juce::TextEditor& e)
    {
        g.setColour (e.hasKeyboardFocus (true) ? navy : navy.withAlpha (0.35f));
        g.drawRoundedRectangle (0.5f, 0.5f, (float) w - 1.0f, (float) h - 1.0f, 4.0f, 1.0f);
    }

    void LookAndFeel::drawScrollbar (juce::Graphics& g, juce::ScrollBar&, int x, int y, int width, int height, bool vertical,
                                     int thumbStart, int thumbSize, bool over, bool)
    {
        auto thumb = vertical ? juce::Rectangle<int> (x + width / 2 - 2, thumbStart, 4, thumbSize)
                              : juce::Rectangle<int> (thumbStart, y + height / 2 - 2, thumbSize, 4);
        g.setColour (navy.withAlpha (over ? 0.5f : 0.25f));
        g.fillRoundedRectangle (thumb.toFloat(), 2.0f);
    }
}
