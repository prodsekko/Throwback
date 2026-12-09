#include "BlurReverb.h"

void BlurReverb::prepare (double sampleRate, int)
{
    sr = sampleRate;
    const double scale = sampleRate / 44100.0;
    const int combTimes[4] = { 1116, 1188, 1277, 1356 };
    const int apTimes[2] = { 556, 441 };
    for (int i = 0; i < 4; ++i)
    {
        combL[(size_t) i].buf.assign ((size_t) juce::jmax (8, (int) (combTimes[i] * scale)), 0.0f);
        combR[(size_t) i].buf.assign ((size_t) juce::jmax (8, (int) ((combTimes[i] + 23) * scale)), 0.0f);
    }
    for (int i = 0; i < 2; ++i)
    {
        apL[(size_t) i].buf.assign ((size_t) juce::jmax (8, (int) (apTimes[i] * scale)), 0.0f);
        apR[(size_t) i].buf.assign ((size_t) juce::jmax (8, (int) ((apTimes[i] + 23) * scale)), 0.0f);
    }
    smoothAmount.reset (sampleRate, 0.1);
    reset();
}

void BlurReverb::reset()
{
    for (auto* arr : { &combL, &combR })
        for (auto& c : *arr) { std::fill (c.buf.begin(), c.buf.end(), 0.0f); c.idx = 0; c.store = 0; }
    for (auto* arr : { &apL, &apR })
        for (auto& a : *arr) { std::fill (a.buf.begin(), a.buf.end(), 0.0f); a.idx = 0; }
}

void BlurReverb::process (float* left, float* right, const float* sendL, const float* sendR, int numSamples, float amount)
{
    smoothAmount.setTargetValue (juce::jlimit (0.0f, 1.0f, amount));
    for (int i = 0; i < numSamples; ++i)
    {
        const float a = smoothAmount.getNextValue();
        const float fb = 0.70f + 0.24f * a;
        const float damp = 0.45f + 0.3f * a;
        const float inL = (sendL[i] + left[i] * a) * 0.18f;
        const float inR = (sendR[i] + right[i] * a) * 0.18f;
        float oL = 0, oR = 0;
        for (int c = 0; c < 4; ++c)
        {
            oL += combL[(size_t) c].process (inL, fb, damp);
            oR += combR[(size_t) c].process (inR, fb, damp);
        }
        for (int k = 0; k < 2; ++k) { oL = apL[(size_t) k].process (oL); oR = apR[(size_t) k].process (oR); }
        // more blur = drier attacks and more tail
        left[i]  = left[i] * (1.0f - 0.35f * a) + oL * (0.35f + 0.9f * a);
        right[i] = right[i] * (1.0f - 0.35f * a) + oR * (0.35f + 0.9f * a);
    }
}
