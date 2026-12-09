#include "Degradation.h"
#include <cmath>
#include <vector>
#include <algorithm>

namespace
{
    constexpr float twoPi = 6.283185307179586f;

    float clamp01 (float v) { return juce::jlimit (0.0f, 1.0f, v); }

    struct Rng
    {
        uint32_t s;
        explicit Rng (uint32_t seed) : s (seed ? seed : 0x9e3779b9u) {}
        uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
        float uni() { return (float) (next() & 0xffffff) / (float) 0x1000000; }      // 0..1
        float bi() { return uni() * 2.0f - 1.0f; }                                   // -1..1
        int range (int lo, int hi) { return lo + (int) (uni() * (float) (hi - lo + 1)) % juce::jmax (1, hi - lo + 1); }
    };

    // RBJ biquad (direct form I), used offline only.
    struct Biquad
    {
        float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, x1 = 0, x2 = 0, y1 = 0, y2 = 0;
        void lowpass (double sr, double fc, double q)
        {
            const double w = 2.0 * juce::MathConstants<double>::pi * fc / sr, c = std::cos (w), al = std::sin (w) / (2.0 * q);
            const double a0 = 1.0 + al;
            b0 = (float) ((1.0 - c) * 0.5 / a0); b1 = (float) ((1.0 - c) / a0); b2 = b0;
            a1 = (float) (-2.0 * c / a0); a2 = (float) ((1.0 - al) / a0);
        }
        void highpass (double sr, double fc, double q)
        {
            const double w = 2.0 * juce::MathConstants<double>::pi * fc / sr, c = std::cos (w), al = std::sin (w) / (2.0 * q);
            const double a0 = 1.0 + al;
            b0 = (float) ((1.0 + c) * 0.5 / a0); b1 = (float) (-(1.0 + c) / a0); b2 = b0;
            a1 = (float) (-2.0 * c / a0); a2 = (float) ((1.0 - al) / a0);
        }
        void lowShelf (double sr, double fc, double gainDb)
        {
            const double A = std::pow (10.0, gainDb / 40.0), w = 2.0 * juce::MathConstants<double>::pi * fc / sr;
            const double c = std::cos (w), s = std::sin (w), al = s / 2.0 * std::sqrt (2.0), sa = 2.0 * std::sqrt (A) * al;
            const double a0 = (A + 1) + (A - 1) * c + sa;
            b0 = (float) (A * ((A + 1) - (A - 1) * c + sa) / a0);
            b1 = (float) (2 * A * ((A - 1) - (A + 1) * c) / a0);
            b2 = (float) (A * ((A + 1) - (A - 1) * c - sa) / a0);
            a1 = (float) (-2 * ((A - 1) + (A + 1) * c) / a0);
            a2 = (float) (((A + 1) + (A - 1) * c - sa) / a0);
        }
        float process (float x)
        {
            const float y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
            x2 = x1; x1 = x; y2 = y1; y1 = y;
            return y;
        }
    };

    float hermite (const float* d, int len, double pos)
    {
        const int i = (int) pos;
        const float t = (float) (pos - i);
        auto at = [&] (int k) { return d[juce::jlimit (0, len - 1, k)]; };
        const float y0 = at (i - 1), y1 = at (i), y2 = at (i + 1), y3 = at (i + 2);
        const float c0 = y1, c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * t + c2) * t + c1) * t + c0;
    }

    float rms (const std::vector<float>& l, const std::vector<float>& r, int n)
    {
        double s = 0;
        for (int i = 0; i < n; ++i) s += (double) l[(size_t) i] * l[(size_t) i] + (double) r[(size_t) i] * r[(size_t) i];
        return n > 0 ? (float) std::sqrt (s / (2.0 * n)) : 0.0f;
    }

    void fadeEdges (std::vector<float>& l, std::vector<float>& r, int n, int fadeLen)
    {
        fadeLen = juce::jmin (fadeLen, n / 2);
        for (int i = 0; i < fadeLen; ++i)
        {
            const float g = (float) i / (float) fadeLen;
            l[(size_t) i] *= g; r[(size_t) i] *= g;
            l[(size_t) (n - 1 - i)] *= g; r[(size_t) (n - 1 - i)] *= g;
        }
    }

    void toBuffer (const std::vector<float>& l, const std::vector<float>& r, int n, juce::AudioBuffer<float>& dst)
    {
        const int chans = dst.getNumChannels();
        juce::FloatVectorOperations::copy (dst.getWritePointer (0), l.data(), n);
        if (chans > 1) juce::FloatVectorOperations::copy (dst.getWritePointer (1), r.data(), n);
    }

    // Keep loudness consistent between generations, and never above ~-1 dBFS.
    void matchLevel (std::vector<float>& l, std::vector<float>& r, int n, float targetRms)
    {
        const float now = rms (l, r, n);
        float g = (now > 1.0e-6f && targetRms > 1.0e-6f) ? targetRms / now : 1.0f;
        g = juce::jlimit (0.25f, 2.0f, g);
        float peak = 0;
        for (int i = 0; i < n; ++i) peak = juce::jmax (peak, std::abs (l[(size_t) i] * g), std::abs (r[(size_t) i] * g));
        if (peak > 0.89f) g *= 0.89f / peak;
        for (int i = 0; i < n; ++i) { l[(size_t) i] *= g; r[(size_t) i] *= g; }
    }
}

// ---------------------------------------------------------------------------
ProcessAmounts profileWeights (Profile p)
{
    switch (p)
    {
        case Profile::Warm:   return { 1.00f, 0.35f, 0.90f, 0.20f, 0.12f, 0, 0 };
        case Profile::Dreamy: return { 0.60f, 0.90f, 0.30f, 0.30f, 0.15f, 0, 0 };
        case Profile::Broken: return { 0.40f, 0.50f, 0.45f, 1.00f, 0.90f, 0, 0 };
        case Profile::Custom: break;
    }
    return { 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0, 0 };
}

static ProcessAmounts effectiveWeights (const DegradeInput& in)
{
    const auto w = profileWeights (in.profile);
    auto e = [] (float base, float trim) { return juce::jlimit (0.0f, 1.2f, base * trim * 2.0f); };
    ProcessAmounts r;
    r.aging      = e (w.aging, in.trims.aging);
    r.pitch      = e (w.pitch, in.trims.pitch);
    r.saturation = e (w.saturation, in.trims.saturation);
    r.temporal   = e (w.temporal, in.trims.temporal);
    r.digital    = e (w.digital, in.trims.digital);
    // The two additions are design choices of a preset, not ageing: they
    // follow their own knob and only partly the macro.
    r.lowCut   = clamp01 (in.trims.lowCut)   * (0.5f + 0.5f * clamp01 (in.backifier));
    r.dynDrift = clamp01 (in.trims.dynDrift) * (0.4f + 0.6f * clamp01 (in.backifier));
    return r;
}

ProcessAmounts computeAmounts (const DegradeInput& in, int generation)
{
    const auto e = effectiveWeights (in);
    const float macro = std::pow (clamp01 (in.backifier), 1.15f);
    // Balanced, saturating progression: GEN 1 = full step, then 0.72^n.
    const float inc = std::pow (0.72f, (float) juce::jmax (0, generation - 1));
    ProcessAmounts r;
    r.aging      = clamp01 (macro * e.aging * inc * (0.75f + 0.5f * in.brightness));
    r.pitch      = clamp01 (macro * e.pitch * inc);
    r.saturation = clamp01 (macro * e.saturation * inc * (0.8f + 0.4f * (1.0f - in.energy)));
    r.temporal   = clamp01 (macro * e.temporal * inc * (0.7f + 0.6f * in.transient));
    r.digital    = clamp01 (macro * e.digital * inc);
    r.lowCut     = e.lowCut;
    r.dynDrift   = e.dynDrift;
    return r;
}

ProcessAmounts computeLiveAmounts (const DegradeInput& in, int generation)
{
    const auto e = effectiveWeights (in);
    const float macro = clamp01 (in.backifier);
    const float age = 0.55f + 0.09f * (float) juce::jmin (generation, 5);
    ProcessAmounts r;
    r.aging      = clamp01 (macro * e.aging * age);
    r.pitch      = clamp01 (macro * e.pitch * age);
    r.saturation = clamp01 (macro * e.saturation * age);
    r.temporal   = clamp01 (macro * e.temporal * age * 0.8f);
    r.digital    = clamp01 (macro * e.digital * age);
    r.lowCut     = e.lowCut;
    r.dynDrift   = e.dynDrift;
    return r;
}

// ---------------------------------------------------------------------------
GenerationResult renderGeneration (const juce::AudioBuffer<float>& src, int srcLength,
                                   juce::AudioBuffer<float>& dst, int capacity,
                                   double sampleRate, const DegradeInput& in,
                                   int newGeneration, uint32_t seed, bool pitchDown)
{
    GenerationResult res;
    srcLength = juce::jmin (srcLength, src.getNumSamples());
    if (srcLength < 16 || capacity < 16)
        return res;

    Rng rng (seed);
    const auto amt = computeAmounts (in, newGeneration);
    const float* sl = src.getReadPointer (0);
    const float* sr = src.getReadPointer (src.getNumChannels() > 1 ? 1 : 0);

    std::vector<float> L (sl, sl + srcLength), R (sr, sr + srcLength);
    const float sourceRms = rms (L, R, srcLength);
    int n = srcLength;

    // 1. Pitch Drift: a stable detune baked into this generation.
    if (amt.pitch > 0.01f)
    {
        const float dir = pitchDown ? -1.0f : (rng.uni() < 0.5f ? -1.0f : 1.0f);
        const float cents = dir * amt.pitch * (14.0f + 18.0f * rng.uni());
        const double ratio = std::pow (2.0, cents / 1200.0);
        const int outLen = juce::jmin (capacity, (int) ((double) n / ratio) - 2);
        if (outLen > 16)
        {
            std::vector<float> nl ((size_t) outLen), nr ((size_t) outLen);
            for (int i = 0; i < outLen; ++i)
            {
                const double pos = i * ratio;
                nl[(size_t) i] = hermite (L.data(), n, pos);
                nr[(size_t) i] = hermite (R.data(), n, pos);
            }
            L.swap (nl); R.swap (nr); n = outLen;
        }
    }

    // 2. Temporal Damage: micro timing, repeats and omissions of short pieces,
    //    always joined with crossfades.
    if (amt.temporal > 0.03f)
    {
        const int xf = juce::jmax (16, (int) (0.004 * sampleRate));
        std::vector<float> ol, orr;
        ol.reserve ((size_t) capacity); orr.reserve ((size_t) capacity);
        int pos = 0, prevStart = 0, prevLen = 0;
        while (pos < n && (int) ol.size() < capacity - xf)
        {
            int seg = (int) ((0.025 + 0.085 * rng.uni()) * sampleRate);
            seg = juce::jmin (seg, n - pos);
            int start = pos;
            const float roll = rng.uni();
            const float p = amt.temporal * 0.55f;
            if (roll < p * 0.35f && prevLen > 0) { start = prevStart; seg = prevLen; }             // repeat
            else if (roll < p * 0.6f) { pos += seg; continue; }                                    // omit
            else if (roll < p) start = juce::jlimit (0, n - seg, pos + (int) (rng.bi() * 0.008 * sampleRate)); // shift
            for (int i = 0; i < seg && (int) ol.size() < capacity; ++i)
            {
                float a = L[(size_t) (start + i)], b = R[(size_t) (start + i)];
                const size_t outIdx = ol.size();
                if (i < xf && outIdx >= (size_t) xf)
                {
                    // crossfade with the tail already written
                    const float g = (float) i / (float) xf;
                    ol[outIdx - (size_t) xf + (size_t) i] = ol[outIdx - (size_t) xf + (size_t) i] * (1.0f - g) + a * g;
                    orr[outIdx - (size_t) xf + (size_t) i] = orr[outIdx - (size_t) xf + (size_t) i] * (1.0f - g) + b * g;
                    continue;
                }
                ol.push_back (a); orr.push_back (b);
            }
            prevStart = start; prevLen = seg;
            pos += seg;
        }
        if ((int) ol.size() > 64) { L.swap (ol); R.swap (orr); n = (int) L.size(); }
    }

    // 3. Magnetic Aging: progressive (limited) high loss, softened transients,
    //    texture tilt, and the optional low cut.
    {
        const double fc = juce::jmax (2400.0, 19000.0 * std::pow (0.5, amt.aging * 1.5));
        Biquad lpL, lpR; lpL.lowpass (sampleRate, juce::jmin (fc, sampleRate * 0.45), 0.6); lpR = lpL;
        Biquad tiltL, tiltR; tiltL.lowShelf (sampleRate, 280.0, rng.bi() * 1.6 * amt.aging + 0.8 * amt.aging); tiltR = tiltL;
        const bool doHp = amt.lowCut > 0.01f;
        Biquad hpL, hpR;
        if (doHp) { hpL.highpass (sampleRate, 25.0 + std::pow (amt.lowCut, 1.4) * 720.0, 0.7071); hpR = hpL; }
        float fast = 0, slow = 0;
        const float fa = 1.0f - std::exp (-1.0f / (0.0015f * (float) sampleRate));
        const float sa = 1.0f - std::exp (-1.0f / (0.030f * (float) sampleRate));
        const float soften = 0.45f * amt.aging;
        for (int i = 0; i < n; ++i)
        {
            float a = lpL.process (L[(size_t) i]), b = lpR.process (R[(size_t) i]);
            a = tiltL.process (a); b = tiltR.process (b);
            if (doHp) { a = hpL.process (a); b = hpR.process (b); }
            const float lev = std::abs (a) + std::abs (b);
            fast += fa * (lev - fast); slow += sa * (lev - slow);
            const float over = fast > slow * 1.4f && fast > 1.0e-4f ? (slow * 1.4f) / fast : 1.0f;
            const float g = 1.0f - soften * (1.0f - over);
            L[(size_t) i] = a * g; R[(size_t) i] = b * g;
        }
    }

    // 4. Saturation (adaptive: soft, magnetic or harmonic by generation and content).
    if (amt.saturation > 0.01f)
    {
        const float drive = 1.0f + 4.0f * amt.saturation;
        const int mode = (newGeneration + (in.brightness > 0.55f ? 1 : 0)) % 3;
        for (int i = 0; i < n; ++i)
        {
            for (auto* ch : { &L, &R })
            {
                float x = (*ch)[(size_t) i] * drive;
                float y;
                if (mode == 0)      y = std::tanh (x);                                    // soft
                else if (mode == 1) y = std::tanh (x + 0.18f * x * x) - 0.18f * std::tanh (x) * 0.2f; // magnetic (asym)
                else { const float t = std::tanh (x); y = t + 0.08f * (4.0f * t * t * t - 3.0f * t); } // harmonic
                (*ch)[(size_t) i] = y / drive;
            }
        }
        // remove DC created by the asymmetric curve
        float dcL = 0, dcR = 0, prevL = 0, prevR = 0;
        const float k = 1.0f - (float) (twoPi * 15.0 / sampleRate);
        for (int i = 0; i < n; ++i)
        {
            const float a = L[(size_t) i], b = R[(size_t) i];
            dcL = a - prevL + k * dcL; prevL = a; L[(size_t) i] = dcL;
            dcR = b - prevR + k * dcR; prevR = b; R[(size_t) i] = dcR;
        }
    }

    // 5. Digital Corruption: vintage sampler grain (only on the memory).
    if (amt.digital > 0.02f)
    {
        const float bits = 16.0f - 10.0f * amt.digital;
        const float step = std::pow (2.0f, -(bits - 1.0f));
        const int hold = 1 + (int) std::round (amt.digital * 5.0f);
        float hl = 0, hr = 0;
        for (int i = 0; i < n; ++i)
        {
            if (i % hold == 0) { hl = L[(size_t) i]; hr = R[(size_t) i]; }
            const float tex = amt.digital * 0.0008f * rng.bi();
            L[(size_t) i] = std::round ((hl + tex) / step) * step;
            R[(size_t) i] = std::round ((hr + tex) / step) * step;
        }
    }

    fadeEdges (L, R, n, (int) (0.003 * sampleRate));
    matchLevel (L, R, n, sourceRms * 0.97f);
    n = juce::jmin (n, capacity, dst.getNumSamples());
    toBuffer (L, R, n, dst);
    res.length = n;
    return res;
}

GenerationResult renderCollision (const juce::AudioBuffer<float>& a, int lenA,
                                  const juce::AudioBuffer<float>& b, int lenB,
                                  juce::AudioBuffer<float>& dst, int capacity,
                                  double sampleRate, int mode, float amount, float mutation, uint32_t seed)
{
    GenerationResult res;
    Rng rng (seed);
    const int n = juce::jmin (capacity, dst.getNumSamples(), juce::jmax (lenA, lenB));
    if (n < 64 || lenA < 16 || lenB < 16) return res;

    auto get = [] (const juce::AudioBuffer<float>& buf, int len, int ch, double pos)
    {
        const float* d = buf.getReadPointer (juce::jmin (ch, buf.getNumChannels() - 1));
        if (pos < 0 || pos >= len - 1) return 0.0f;
        return hermite (d, len, pos);
    };

    std::vector<float> L ((size_t) n), R ((size_t) n);
    const float drive = 1.0f + 2.5f * amount;
    const double rA = mode == 2 ? std::pow (2.0, (mutation * 7.0) / 12.0) : 1.0;
    const double rB = mode == 2 ? std::pow (2.0, -(mutation * 5.0) / 12.0) : 1.0;
    const int grain = juce::jmax (64, (int) (0.045 * sampleRate));
    double gpA = 0, gpB = 0;
    for (int i = 0; i < n; ++i)
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            float v;
            if (mode == 1)
            {
                const int g = i / grain;
                const float w = 0.5f - 0.5f * std::cos (twoPi * (float) (i % grain) / (float) grain);
                if (i % grain == 0 && ch == 0) { gpA = rng.uni() * juce::jmax (1, lenA - grain); gpB = rng.uni() * juce::jmax (1, lenB - grain); }
                v = w * ((g & 1) ? get (b, lenB, ch, gpB + i % grain) : get (a, lenA, ch, gpA + i % grain));
            }
            else
            {
                v = get (a, lenA, ch, i * rA) * 0.6f + get (b, lenB, ch, i * rB) * 0.6f;
            }
            v = std::tanh (v * drive) / drive;
            (ch == 0 ? L : R)[(size_t) i] = v;
        }
    }
    fadeEdges (L, R, n, (int) (0.004 * sampleRate));
    matchLevel (L, R, n, 0.12f);
    toBuffer (L, R, n, dst);
    res.length = n;
    return res;
}

// ---------------------------------------------------------------------------
// VoiceColour
// ---------------------------------------------------------------------------
float VoiceColour::rand01()
{
    rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
    return (float) (rng & 0xffffff) / (float) 0x1000000;
}

void VoiceColour::prepare (double sampleRate) { sr = sampleRate; reset(); }

void VoiceColour::reset()
{
    lpL = lpR = lp2L = lp2R = hpL = hpR = hpInL = hpInR = 0;
    holdCount = 0; holdL = holdR = 0;
    wowPhase = flutterPhase = 0; driftValue = driftTarget = 0; driftCounter = 0;
    dropGain = dropTarget = 1.0f; dropCounter = 0;
}

void VoiceColour::setAmounts (const ProcessAmounts& live, float extraDarken, uint32_t seed)
{
    amt = live;
    rng = seed ? seed : 12345u;
    const double fc = juce::jlimit (1200.0, 19500.0, 19000.0 * std::pow (0.5, live.aging * 2.0) * (1.0 - 0.6 * extraDarken));
    lpCoef = (float) (1.0 - std::exp (-2.0 * juce::MathConstants<double>::pi * fc / sr));
    const double hfc = live.lowCut > 0.01f ? 25.0 + std::pow (live.lowCut, 1.4) * 720.0 : 0.0;
    hpCoef = hfc > 0 ? (float) std::exp (-2.0 * juce::MathConstants<double>::pi * hfc / sr) : 0.0f;
    drive = 1.0f + 2.2f * live.saturation;
    driveComp = 1.0f + 0.3f * (drive - 1.0f) / 2.2f;
    crushStep = live.digital > 0.06f ? std::pow (2.0f, -(15.0f - 8.0f * live.digital)) : 0.0f;
    holdLen = 1 + (int) (live.digital * 2.5f);
    wowInc = (0.4 + 0.5 * rand01()) / sr;
    flutterInc = (5.0 + 4.0 * rand01()) / sr;
    wowDepth = live.pitch * 0.0032;
    flutterDepth = live.pitch * 0.0007;
    driftDepth = live.dynDrift * (1.3 / 12.0);
    dropProb = live.temporal * 0.07f;
    wowPhase = rand01();
}

double VoiceColour::nextRateMod()
{
    wowPhase += wowInc; if (wowPhase >= 1.0) wowPhase -= 1.0;
    flutterPhase += flutterInc; if (flutterPhase >= 1.0) flutterPhase -= 1.0;
    double mod = 1.0 + wowDepth * std::sin (6.283185307179586 * wowPhase)
                     + flutterDepth * std::sin (6.283185307179586 * flutterPhase);
    if (driftDepth > 0.0)
    {
        if (--driftCounter <= 0)
        {
            // pick a new target: mostly sagging below pitch, then recovering
            driftCounter = (int) ((0.7 + 1.8 * rand01()) * sr);
            driftTarget = rand01() < 0.6f ? -driftDepth * (0.4 + 0.6 * rand01()) : driftDepth * 0.15 * rand01();
        }
        driftValue += (driftTarget - driftValue) * (1.0 / (0.45 * sr));
        mod *= std::exp2 (driftValue);
    }
    return mod;
}

void VoiceColour::process (float& l, float& r)
{
    // dropouts (live Temporal Damage), always smoothed
    if (dropProb > 0.0f)
    {
        if (--dropCounter <= 0)
        {
            dropCounter = (int) (0.05 * sr);
            dropTarget = rand01() < dropProb ? 0.15f + 0.35f * rand01() : 1.0f;
        }
        dropGain += (dropTarget - dropGain) * 0.004f;
        l *= dropGain; r *= dropGain;
    }

    lpL += lpCoef * (l - lpL); lp2L += lpCoef * (lpL - lp2L);
    lpR += lpCoef * (r - lpR); lp2R += lpCoef * (lpR - lp2R);
    l = lp2L; r = lp2R;

    if (hpCoef > 0.0f)
    {
        hpL = hpCoef * (hpL + l - hpInL); hpInL = l; l = hpL;
        hpR = hpCoef * (hpR + r - hpInR); hpInR = r; r = hpR;
    }

    if (drive > 1.01f)
    {
        l = std::tanh (l * drive) / drive * driveComp;
        r = std::tanh (r * drive) / drive * driveComp;
    }

    if (crushStep > 0.0f)
    {
        if (++holdCount >= holdLen) { holdCount = 0; holdL = l; holdR = r; }
        l = std::round (holdL / crushStep) * crushStep;
        r = std::round (holdR / crushStep) * crushStep;
    }
}
