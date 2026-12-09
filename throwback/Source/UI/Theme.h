#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

// Colours, fonts and images shared by the whole interface.
namespace Theme
{
    // Embedded typefaces. Owned through juce::SharedResourcePointer<Theme::Fonts>
    // (the editor keeps one alive), so nothing stays in static storage when
    // the host unloads the plugin.
    struct Fonts
    {
        Fonts();
        juce::Typeface::Ptr script, serif, italic, bold;
    };

    // palette (from the approved design)
    inline const juce::Colour cream     { 0xffefe9dc };   // band + panels
    inline const juce::Colour creamText { 0xfffbf7ef };   // text on the painting
    inline const juce::Colour navy      { 0xff1e2a3a };   // text on cream
    inline const juce::Colour navySoft  { 0xff4a5566 };
    inline const juce::Colour brass     { 0xffc9a86a };
    inline const juce::Colour rule      { 0xffcdbfa6 };
    inline const juce::Colour danger    { 0xff8e3b2e };

    juce::Font script (float height);                 // Monsieur La Doulaise (title)
    juce::Font serif (float height);                  // Cormorant Garamond
    juce::Font serifItalic (float height);
    juce::Font serifBold (float height, float tracking = 0.0f);   // small caps labels

    juce::Image image (const char* name);              // cached, from the embedded assets

    // Draws text with a soft shadow (used on the painting).
    void drawShadowedText (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> area,
                           juce::Justification just, const juce::Font& font, juce::Colour colour, float shadowAlpha = 0.45f);

    class LookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        LookAndFeel();
        void drawPopupMenuBackground (juce::Graphics&, int width, int height) override;
        void drawPopupMenuItem (juce::Graphics&, const juce::Rectangle<int>& area, bool isSeparator, bool isActive,
                                bool isHighlighted, bool isTicked, bool hasSubMenu, const juce::String& text,
                                const juce::String& shortcutKeyText, const juce::Drawable* icon, const juce::Colour* textColour) override;
        juce::Font getPopupMenuFont() override;
        void drawCornerResizer (juce::Graphics&, int w, int h, bool isMouseOver, bool isMouseDragging) override;
        juce::Font getAlertWindowTitleFont() override;
        juce::Font getAlertWindowMessageFont() override;
        juce::Font getAlertWindowFont() override;
        juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
        void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
        void fillTextEditorBackground (juce::Graphics&, int width, int height, juce::TextEditor&) override;
        void drawTextEditorOutline (juce::Graphics&, int width, int height, juce::TextEditor&) override;
        void drawScrollbar (juce::Graphics&, juce::ScrollBar&, int x, int y, int width, int height, bool isScrollbarVertical,
                            int thumbStartPosition, int thumbSize, bool isMouseOver, bool isMouseDown) override;
    };
}
