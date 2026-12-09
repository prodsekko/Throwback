#include "Knob.h"
#include "Theme.h"

WoodKnob::WoodKnob (bool onDarkBackground) : onDark (onDarkBackground)
{
    setSliderStyle (juce::Slider::RotaryVerticalDrag);
    setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    setMouseDragSensitivity (220);
    setVelocityBasedMode (false);
    setScrollWheelEnabled (true);
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
    base = Theme::image ("knob_base.png");
    top = Theme::image ("knob_top.png");
    light = Theme::image ("knob_light.png");
}

void WoodKnob::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    const float s = juce::jmin (bounds.getWidth(), bounds.getHeight());
    const auto c = bounds.getCentre();
    const float prop = (float) valueToProportionOfLength (getValue());

    // ticks
    for (int i = 0; i <= 10; ++i)
    {
        const float a = juce::degreesToRadians (-135.0f + 27.0f * (float) i);
        const bool on = (float) i / 10.0f <= prop + 0.001f;
        g.setColour (on ? Theme::brass : (onDark ? juce::Colours::white.withAlpha (0.45f) : Theme::navy.withAlpha (0.28f)));
        const float r1 = s * 0.43f, r2 = s * 0.48f;
        g.drawLine (c.x + r1 * std::sin (a), c.y - r1 * std::cos (a), c.x + r2 * std::sin (a), c.y - r2 * std::cos (a),
                    juce::jmax (1.0f, s * 0.016f));
    }

    const auto area = juce::Rectangle<float> (s * 0.96f, s * 0.96f).withCentre (c);
    if (! (base.isValid() && top.isValid() && light.isValid())) return;

    // Scale the 320 px source images once to the real pixel size: large
    // downscales at draw time lose the wood detail.
    const float pixelScale = g.getInternalContext().getPhysicalPixelScaleFactor();
    const int px = juce::jmax (8, juce::roundToInt (area.getWidth() * pixelScale));
    if (px != scaledSize)
    {
        auto fit = [px] (const juce::Image& src)
        {
            juce::Image img = src;
            while (img.getWidth() / 2 >= px) img = img.rescaled (img.getWidth() / 2, img.getHeight() / 2, juce::Graphics::highResamplingQuality);
            return img.rescaled (px, px, juce::Graphics::highResamplingQuality);
        };
        baseScaled = fit (base); topScaled = fit (top); lightScaled = fit (light);
        scaledSize = px;
    }

    const float k = area.getWidth() / (float) px;
    const float angle = juce::degreesToRadians (-135.0f + 270.0f * prop);
    g.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality);
    g.setOpacity (1.0f);   // images are drawn with the current colour's alpha
    g.drawImageTransformed (baseScaled, juce::AffineTransform::scale (k).translated (area.getX(), area.getY()));
    g.drawImageTransformed (topScaled, juce::AffineTransform::scale (k).translated (area.getX(), area.getY()).rotated (angle, c.x, c.y));
    g.drawImageTransformed (lightScaled, juce::AffineTransform::scale (k).translated (area.getX(), area.getY()));
}
