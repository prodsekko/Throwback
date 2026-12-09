#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <cstdint>

// ---------------------------------------------------------------------------
// MODULE 02 - Memory Degradation Engine.
//
// Two halves:
//  * renderGeneration(): an offline pass (worker thread) that turns GEN n
//    into GEN n+1. It never touches the source buffer.
//  * VoiceColour: a light, real-time and non-destructive colouring applied to
//    every memory while it plays, so BACKIFIER is audible at once, even on
//    GEN 0 (which itself is never modified).
// ---------------------------------------------------------------------------

enum class Profile { Warm = 0, Dreamy, Broken, Custom };

// The five processes plus the two additions (low cut, dynamic drift).
struct ProcessAmounts
{
    float aging = 0, pitch = 0, saturation = 0, temporal = 0, digital = 0;
    float lowCut = 0, dynDrift = 0;
};

struct DegradeInput
{
    Profile profile = Profile::Warm;
    ProcessAmounts trims;      // the Advanced knobs, 0..1, 0.5 = neutral
    float backifier = 0.35f;   // the global macro
    float brightness = 0.5f;   // content analysis of the memory, 0..1
    float energy = 0.5f;
    float transient = 0.5f;
};

// Weight of each process for a profile (profiles never switch a process
// fully off, they only rebalance them).
ProcessAmounts profileWeights (Profile p);

// Effective amount of each process (0..1) for a memory. 'generation' is the
// generation being created (1 = first copy). Increments are non-linear:
// clear at GEN 1, smaller and smaller later on (balanced intensity).
ProcessAmounts computeAmounts (const DegradeInput& in, int generation);

// Total "age" of a memory: how much colouring the real-time stage applies.
ProcessAmounts computeLiveAmounts (const DegradeInput& in, int generation);

struct GenerationResult
{
    int length = 0;
};

// Renders the next generation. src/dst are separate buffers; dst must hold
// 'capacity' samples per channel. Deterministic for a given seed.
GenerationResult renderGeneration (const juce::AudioBuffer<float>& src, int srcLength,
                                   juce::AudioBuffer<float>& dst, int capacity,
                                   double sampleRate, const DegradeInput& in,
                                   int newGeneration, uint32_t seed, bool pitchDown);

// Renders a collision of two memories into dst (used by Save Collision).
GenerationResult renderCollision (const juce::AudioBuffer<float>& a, int lenA,
                                  const juce::AudioBuffer<float>& b, int lenB,
                                  juce::AudioBuffer<float>& dst, int capacity,
                                  double sampleRate, int mode, float amount, float mutation, uint32_t seed);

// ---------------------------------------------------------------------------
// Real-time colouring for one voice (stereo). No allocation, no locks.
// ---------------------------------------------------------------------------
class VoiceColour
{
public:
    void prepare (double sampleRate);
    void reset();
    void setAmounts (const ProcessAmounts& live, float extraDarken, uint32_t seed);

    // Returns the playback-rate multiplier for this sample (wow, flutter,
    // dynamic drift) - call once per output sample before reading audio.
    double nextRateMod();

    // Colours one stereo sample in place.
    void process (float& l, float& r);

private:
    double sr = 44100.0;
    ProcessAmounts amt;
    float lpCoef = 1.0f, hpCoef = 0.0f;
    float lpL = 0, lpR = 0, lp2L = 0, lp2R = 0, hpL = 0, hpR = 0, hpInL = 0, hpInR = 0;
    float drive = 1.0f, driveComp = 1.0f;
    float crushStep = 0.0f; int holdLen = 1, holdCount = 0; float holdL = 0, holdR = 0;
    double wowPhase = 0, flutterPhase = 0, wowInc = 0, flutterInc = 0, wowDepth = 0, flutterDepth = 0;
    double driftValue = 0, driftTarget = 0, driftDepth = 0; int driftCounter = 0;
    float dropGain = 1.0f, dropTarget = 1.0f; int dropCounter = 0; float dropProb = 0;
    uint32_t rng = 1;
    float rand01();
};
