#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <vector>
#include <array>

// ---------------------------------------------------------------------------
// BLUR: a short, dark diffusion (Freeverb-style combs + allpasses) used only
// on the memory layers. Buffers are allocated in prepare(), never in process().
// ---------------------------------------------------------------------------
class BlurReverb
{
public:
    void prepare (double sampleRate, int maxBlock);
    void reset();
    // amount 0..1: size, feedback and wet level grow together.
    void process (float* left, float* right, const float* sendL, const float* sendR, int numSamples, float amount);

private:
    struct Comb
    {
        std::vector<float> buf; int idx = 0; float store = 0;
        float process (float in, float fb, float damp)
        {
            const float out = buf[(size_t) idx];
            store = out * (1.0f - damp) + store * damp;
            buf[(size_t) idx] = in + store * fb;
            if (++idx >= (int) buf.size()) idx = 0;
            return out;
        }
    };
    struct Allpass
    {
        std::vector<float> buf; int idx = 0;
        float process (float in)
        {
            const float b = buf[(size_t) idx];
            const float out = -in + b;
            buf[(size_t) idx] = in + b * 0.5f;
            if (++idx >= (int) buf.size()) idx = 0;
            return out;
        }
    };
    std::array<Comb, 4> combL, combR;
    std::array<Allpass, 2> apL, apR;
    juce::SmoothedValue<float> smoothAmount;
    double sr = 44100.0;
};
