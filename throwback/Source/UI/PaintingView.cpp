#include "PaintingView.h"
#include "Theme.h"
#include <cmath>

namespace
{
    // Geometry of the source images (2x of the 880 x 579 painting).
    constexpr float srcW = 1760.0f, srcH = 1158.0f;
    constexpr float girlX = 439.0f;                     // girl.png is cropped from x = 439
    constexpr float pivotX = 1158.0f, pivotY = -17.0f;  // the knot on the branch

    float ease (float u) { return u * u * (3.0f - 2.0f * u); }

    juce::Colour leafColour (int i)
    {
        static const juce::uint32 c[] = { 0xff8a6a2e, 0xff6e7a3a, 0xffa0703a, 0xff5c6b33, 0xffb08a46 };
        return juce::Colour (c[i % 5]);
    }
}

PaintingView::PaintingView (Inputs in) : inputs (in)
{
    setInterceptsMouseClicks (false, false);
    bg = Theme::image ("painting_bg.jpg");
    girl = Theme::image ("girl.png");
    for (int i = 0; i < 8; ++i)
        flowerImages[(size_t) i] = Theme::image (("flower" + juce::String (i) + ".png").toRawUTF8());

    // film grain, generated once
    noise = juce::Image (juce::Image::ARGB, 192, 192, true);
    {
        juce::Image::BitmapData bd (noise, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < 192; ++y)
            for (int x = 0; x < 192; ++x)
            {
                const auto v = (juce::uint8) rng.nextInt (256);
                bd.setPixelColour (x, y, juce::Colour (v, v, v, (juce::uint8) 255));
            }
    }

    // flower spots on the bushes and foliage: x, y (bottom centre), width, MIX threshold, sprite
    const float spots[][5] = {
        { 150, 560, 150, 0.00f, 0 }, { 610, 560, 140, 0.05f, 1 }, { 800, 270, 120, 0.14f, 2 }, { 330, 585, 140, 0.22f, 3 },
        { 40, 500, 120, 0.30f, 4 },  { 720, 540, 130, 0.36f, 5 }, { 230, 120, 110, 0.44f, 6 }, { 470, 585, 120, 0.50f, 7 },
        { 770, 420, 110, 0.57f, 0 }, { 90, 575, 130, 0.63f, 2 },  { 690, 190, 100, 0.70f, 4 }, { 845, 520, 120, 0.76f, 1 },
        { 310, 160, 95, 0.82f, 5 },  { 560, 590, 120, 0.88f, 3 } };
    for (int i = 0; i < 14; ++i)
    {
        Flower f;
        f.x = spots[i][0]; f.y = spots[i][1]; f.w = spots[i][2]; f.threshold = spots[i][3];
        f.sprite = (int) spots[i][4]; f.sway = 3.4f + (float) (i % 4) * 0.8f;
        f.scale = f.threshold <= 0.06f ? 0.3f : 0.05f;
        f.alpha = f.threshold <= 0.06f ? 1.0f : 0.0f;
        flowers.push_back (f);
    }

    birds.reserve (16); leaves.reserve (20); petals.reserve (18);
    openTime = lastTime = juce::Time::getMillisecondCounterHiRes() * 0.001;
    if (inputs.clearCount != nullptr) lastClear = inputs.clearCount->load();
    startTimerHz (60);
}

PaintingView::~PaintingView()
{
    stopTimer();
}

float PaintingView::introAngle (double t) const
{
    // keyframes of the entrance: she starts far back and swings in
    static const float keys[][2] = { { 0.0f, 62.0f }, { 0.30f, -30.0f }, { 0.52f, 17.0f }, { 0.70f, -9.0f },
                                     { 0.84f, 4.0f }, { 0.94f, -1.5f }, { 1.0f, 0.0f } };
    const double u = (t - 0.35) / 3.6;
    if (u <= 0.0) return keys[0][1];
    if (u >= 1.0) return 0.0f;
    for (int i = 0; i < 6; ++i)
        if (u <= keys[i + 1][0])
        {
            const float k = (float) ((u - keys[i][0]) / (keys[i + 1][0] - keys[i][0]));
            return keys[i][1] + (keys[i + 1][1] - keys[i][1]) * ease (k);
        }
    return 0.0f;
}

void PaintingView::timerCallback()
{
    const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
    const float dt = (float) juce::jlimit (0.0, 0.1, now - lastTime);
    lastTime = now;

    auto val = [] (std::atomic<float>* a, float def) { return a != nullptr ? a->load() : def; };
    const float bk = val (inputs.backifier, 0.35f), amount = val (inputs.amount, 0.5f), mix = val (inputs.mix, 0.6f);
    frozen = val (inputs.freeze, 0.0f) > 0.5f;

    if (inputs.clearCount != nullptr && inputs.clearCount->load() != lastClear)
    {
        lastClear = inputs.clearCount->load();
        petals.clear();
        for (int i = 0; i < 18; ++i)
            petals.push_back ({ (float) (60 + (i * 47) % 760), (float) (300 + (i * 83) % 260),
                                i % 3 ? juce::Colour (0xffefe6cf) : juce::Colour (0xffd98a7e), (float) (i % 6) * 0.06f });
        petalTime = 0.0;
    }
    if (petalTime >= 0.0) { petalTime += dt; if (petalTime > 2.0) { petalTime = -1.0; petals.clear(); } }

    if (! frozen)
    {
        animTime += dt;

        // swing: amplitude follows BACKIFIER smoothly, the phase never jumps
        const float targetAmp = 0.6f + 7.4f * bk;
        swingAmp += (targetAmp - swingAmp) * juce::jmin (1.0f, dt * 1.5f);
        const float period = 2.0f * (3.6f - 0.5f * bk);
        swingPhase = std::fmod (swingPhase + juce::MathConstants<float>::twoPi * dt / period, juce::MathConstants<float>::twoPi);

        // spawning (every 0.4 s), like the approved design
        spawnAcc += dt;
        while (spawnAcc >= 0.4)
        {
            spawnAcc -= 0.4;
            if (amount > 0.02f && (int) birds.size() < 3 + juce::roundToInt (amount * 9.0f) && rng.nextFloat() < amount * 0.42f)
            {
                Bird b;
                b.dir = rng.nextBool() ? 1 : -1;
                b.x = b.dir > 0 ? -70.0f : 950.0f;
                b.y = 15.0f + rng.nextFloat() * 230.0f;
                b.size = 20.0f + rng.nextFloat() * 18.0f;
                b.speed = 1020.0f / (9.0f + rng.nextFloat() * 8.0f);
                b.flapPhase = rng.nextFloat(); b.bobPhase = rng.nextFloat();
                birds.push_back (b);
            }
            if (bk > 0.02f && (int) leaves.size() < 2 + juce::roundToInt (bk * 12.0f) && rng.nextFloat() < bk * 0.4f)
                leaves.push_back ({ 60.0f + rng.nextFloat() * 800.0f, 0.0f, 8.0f + rng.nextFloat() * 6.0f,
                                    12.0f + rng.nextFloat() * 8.0f, leafColour (rng.nextInt (5)) });
        }

        for (auto& b : birds) { b.x += (float) b.dir * b.speed * dt; b.flapPhase += dt / 0.6f; b.bobPhase += dt / 3.4f; }
        birds.erase (std::remove_if (birds.begin(), birds.end(), [] (const Bird& b) { return b.x < -90.0f || b.x > 980.0f; }), birds.end());

        for (auto& l : leaves) l.age += dt;
        leaves.erase (std::remove_if (leaves.begin(), leaves.end(), [] (const Leaf& l) { return l.age >= l.dur; }), leaves.end());

        // flowers grow / close continuously
        for (auto& f : flowers)
        {
            const float g = juce::jlimit (0.0f, 1.0f, (mix - f.threshold) / 0.22f);
            const bool bud = f.threshold <= 0.06f;
            const float targetScale = g > 0.0f ? 0.3f + 0.7f * g : (bud ? 0.3f : 0.05f);
            const float targetAlpha = (g > 0.0f || bud) ? 1.0f : 0.0f;
            f.scale += (targetScale - f.scale) * juce::jmin (1.0f, dt * 2.2f);
            f.alpha += (targetAlpha - f.alpha) * juce::jmin (1.0f, dt * 2.5f);
        }
    }

    repaint();
}

void PaintingView::drawBird (juce::Graphics& g, const Bird& b) const
{
    const float s = b.size / 40.0f;
    const float bob = -8.0f - 8.0f * std::sin (juce::MathConstants<float>::twoPi * b.bobPhase);
    const float flap = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * b.flapPhase);
    const float flapScale = 1.0f - 1.55f * flap;

    juce::Graphics::ScopedSaveState save (g);
    g.addTransform (b.dir > 0 ? juce::AffineTransform::scale (s, s).translated (b.x, b.y + bob)
                              : juce::AffineTransform::scale (-s, s).translated (b.x + 40.0f * s, b.y + bob));

    auto wing = [&] (const juce::Path& p, juce::Colour c, float pivotY, float scaleY)
    {
        g.setColour (c);
        g.fillPath (p, juce::AffineTransform::scale (1.0f, scaleY, 19.5f, pivotY));
    };
    juce::Path far; far.startNewSubPath (19, 13); far.cubicTo (15, 4, 9, 2, 4, 4); far.cubicTo (9, 7, 13, 10, 18, 14); far.closeSubPath();
    juce::Path nearW; nearW.startNewSubPath (20, 13); nearW.cubicTo (17, 3, 12, 0, 6, 1); nearW.cubicTo (11, 5, 15, 9, 19, 14); nearW.closeSubPath();
    juce::Path tail; tail.addTriangle (8, 15, 13, 13, 13, 16);
    juce::Path beak; beak.addTriangle (30.5f, 12.0f, 33.5f, 12.8f, 30.5f, 13.6f);

    wing (far, juce::Colour (0xff5e3a2a), 13.0f, flapScale);
    g.setColour (juce::Colour (0xff6b3b2a)); g.fillPath (tail);
    g.setColour (juce::Colour (0xff7a4630)); g.fillEllipse (12.0f, 10.6f, 16.0f, 6.8f);
    g.setColour (juce::Colour (0xffd9a58a)); g.fillEllipse (15.5f, 13.5f, 11.0f, 3.6f);
    g.setColour (juce::Colour (0xff7a4630)); g.fillEllipse (25.2f, 9.6f, 5.6f, 5.6f);
    g.setColour (juce::Colour (0xffe0b25c)); g.fillPath (beak);
    const float flap2 = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (b.flapPhase - 0.08f));
    wing (nearW, juce::Colour (0xff9a6244), 13.0f, 1.0f - 1.55f * flap2);
}

void PaintingView::paint (juce::Graphics& g)
{
    const float w = (float) getWidth(), h = (float) getHeight();
    const float sx = w / srcW, sy = h / srcH;
    const float t = (float) animTime;
    g.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality);

    if (bg.isValid()) g.drawImage (bg, getLocalBounds().toFloat(), juce::RectanglePlacement::stretchToFit);
    else g.fillAll (juce::Colour (0xff1d2a26));

    // slow light shaft
    {
        const float off = 40.0f * std::sin (juce::MathConstants<float>::twoPi * t / 18.0f);
        const float a = 0.25f + 0.75f * (0.5f + 0.5f * std::sin (juce::MathConstants<float>::twoPi * t / 18.0f));
        const juce::Point<float> dir (0.906f, 0.423f);
        const juce::Point<float> p0 (-40.0f + off, -40.0f), p1 = p0 + dir * (w + 80.0f);
        juce::ColourGradient grad (juce::Colour (0x00fff0c8), p0, juce::Colour (0x00fff0c8), p1, false);
        grad.addColour (0.42, juce::Colour (0xffffecbe).withAlpha (0.16f * a));
        grad.addColour (0.28, juce::Colour (0x00fff0c8));
        grad.addColour (0.58, juce::Colour (0x00fff0c8));
        g.setGradientFill (grad);
        g.fillRect (getLocalBounds());
    }

    for (auto& b : birds) drawBird (g, b);   // behind her

    // the girl on the swing
    g.setOpacity (1.0f);
    if (girl.isValid())
    {
        const double sinceOpen = juce::Time::getMillisecondCounterHiRes() * 0.001 - openTime;
        const float angle = introAngle (sinceOpen) + swingAmp * std::sin (swingPhase);
        const auto tr = juce::AffineTransform::scale (sx, sy)
                            .translated (girlX * sx, 0.0f)
                            .rotated (juce::degreesToRadians (angle), pivotX * sx, pivotY * sy);
        g.drawImageTransformed (girl, tr);
    }

    // flowers
    g.setOpacity (1.0f);
    for (auto& f : flowers)
    {
        if (f.alpha < 0.01f) continue;
        const auto& img = flowerImages[(size_t) f.sprite];
        if (! img.isValid()) continue;
        const float fw = f.w * w / 880.0f;
        const float fh = fw * (float) img.getHeight() / (float) img.getWidth();
        const float bx = f.x * w / 880.0f, by = f.y * h / 579.0f;
        const float sway = juce::degreesToRadians (3.0f * std::sin (juce::MathConstants<float>::pi * t / f.sway));
        const auto tr = juce::AffineTransform::scale (fw / (float) img.getWidth(), fh / (float) img.getHeight())
                            .translated (bx - fw * 0.5f, by - fh)
                            .scaled (f.scale, f.scale, bx, by - fh * 0.15f)
                            .rotated (sway, bx, by - fh * 0.1f);
        g.setOpacity (juce::jlimit (0.0f, 1.0f, f.alpha));
        g.drawImageTransformed (img, tr);
        g.setOpacity (1.0f);
    }

    // falling leaves
    for (auto& l : leaves)
    {
        static const float kx[] = { 0, -40, 10, -60, -30 }, ky[] = { -30, 150, 300, 450, 630 }, kr[] = { 0, 120, 220, 330, 420 };
        const float u = juce::jlimit (0.0f, 0.9999f, l.age / l.dur) * 4.0f;
        const int i = (int) u; const float k = u - (float) i;
        const float x = l.x + kx[i] + (kx[i + 1] - kx[i]) * k;
        const float y = ky[i] + (ky[i + 1] - ky[i]) * k;
        const float r = juce::degreesToRadians (kr[i] + (kr[i + 1] - kr[i]) * k);
        juce::Path leaf;
        leaf.startNewSubPath (-l.size * 0.5f, 0.0f);
        leaf.cubicTo (-l.size * 0.25f, -l.size * 0.32f, l.size * 0.25f, -l.size * 0.32f, l.size * 0.5f, 0.0f);
        leaf.cubicTo (l.size * 0.25f, l.size * 0.32f, -l.size * 0.25f, l.size * 0.32f, -l.size * 0.5f, 0.0f);
        const auto tr = juce::AffineTransform::rotation (r).translated (x * w / 880.0f, y * h / 579.0f);
        g.setColour (l.colour);
        g.fillPath (leaf, tr);
        juce::Path vein; vein.startNewSubPath (-l.size * 0.5f, 0.0f); vein.lineTo (l.size * 0.5f, 0.0f);
        g.setColour (juce::Colour (0x73281a0a));
        g.strokePath (vein, juce::PathStrokeType (0.8f), tr);
    }

    // petals (CLEAR)
    if (petalTime >= 0.0)
        for (auto& p : petals)
        {
            const float u = juce::jlimit (0.0f, 1.0f, ((float) petalTime - p.delay) / 1.5f);
            if (u <= 0.0f) continue;
            const float e = 1.0f - std::pow (1.0f - u, 3.0f);
            const float alpha = u < 0.1f ? u * 10.0f : 1.0f - (u - 0.1f) / 0.9f;
            const auto tr = juce::AffineTransform::rotation (juce::degreesToRadians (540.0f * e))
                                .translated ((p.x + 420.0f * e) * w / 880.0f, (p.y - 180.0f * e) * h / 579.0f);
            g.setColour (p.colour.withAlpha (juce::jlimit (0.0f, 1.0f, alpha)));
            g.fillPath ([] { juce::Path pp; pp.addEllipse (-5.5f, -3.5f, 11.0f, 7.0f); return pp; }(), tr);
        }

    // grain + vignette
    g.setTiledImageFill (noise, 0, 0, 0.045f);
    g.fillRect (getLocalBounds());
    {
        juce::Graphics::ScopedSaveState save (g);
        const float cx = w * 0.5f, cy = h * 0.45f;
        g.addTransform (juce::AffineTransform::scale (1.0f, h / w, cx, cy));
        juce::ColourGradient vig (juce::Colour (0x00190f05), cx, cy, juce::Colour (0x73190f05), cx + w * 0.62f, cy, true);
        vig.addColour (0.6, juce::Colour (0x00190f05));
        g.setGradientFill (vig);
        g.fillRect (juce::Rectangle<float> (-w, -h * 2.0f, w * 3.0f, h * 6.0f));
    }

    if (frozen)
    {
        juce::Graphics::ScopedSaveState save (g);
        const float cx = w * 0.5f, cy = h * 0.5f;
        g.addTransform (juce::AffineTransform::scale (1.0f, h / w, cx, cy));
        juce::ColourGradient frost (juce::Colour (0x0ddcebf5), cx, cy, juce::Colour (0x8cd7e8f5), cx + w * 0.62f, cy, true);
        frost.addColour (0.55, juce::Colour (0x0ddcebf5));
        g.setGradientFill (frost);
        g.fillRect (juce::Rectangle<float> (-w, -h * 2.0f, w * 3.0f, h * 6.0f));
    }
}
