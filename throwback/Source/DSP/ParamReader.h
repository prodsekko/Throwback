#pragma once

#include "Params.h"
#include "MemoryEngine.h"

// Reads every parameter into the engine's plain struct. Holds raw pointers
// to the parameters' atomics, so reading is lock-free on the audio thread.
class ParamReader
{
public:
    explicit ParamReader (juce::AudioProcessorValueTreeState& s)
    {
        using namespace ParamIDs;
        auto get = [&] (const char* id) { return s.getRawParameterValue (id); };
        amountP = get (amount); backP = get (backifier); mixP = get (mix); pitchP = get (pitch); freezeP = get (freeze);
        blurP = get (blur); profileP = get (profile); persP = get (personality); syncP = get (syncMode);
        divP = get (division); humP = get (humanize); gensP = get (maxGens); collP = get (collision);
        collModeP = get (collMode); collAmtP = get (collAmount); collProbP = get (collProb); mutP = get (mutation);
        saveCollP = get (saveColl); smartP = get (smartCapture); sensP = get (sensitivity); memSizeP = get (memSize);
        maxMemP = get (maxMemories); maxVoiceP = get (maxVoices); xfadeP = get (crossfade); randP = get (randomness);
        agingP = get (aging); pitchInstP = get (pitchInst); satP = get (saturation); tempP = get (temporal);
        digP = get (digital); lowCutP = get (lowCut); driftP = get (dynDrift); widthP = get (width); gainP = get (outGain);
    }

    EngineParams read() const
    {
        EngineParams p;
        p.amount = amountP->load(); p.backifier = backP->load(); p.mix = mixP->load();
        p.pitch = juce::roundToInt (pitchP->load()); p.freeze = freezeP->load() > 0.5f;
        p.blur = blurP->load();
        p.profile = (Profile) juce::jlimit (0, 3, juce::roundToInt (profileP->load()));
        p.personality = juce::jlimit (0, 3, juce::roundToInt (persP->load()));
        p.sync = syncP->load() > 0.5f;
        p.division = juce::jlimit (0, 3, juce::roundToInt (divP->load()));
        p.humanize = humP->load();
        p.maxGens = juce::jlimit (1, 12, juce::roundToInt (gensP->load()));
        p.collision = collP->load() > 0.5f;
        p.collMode = juce::jlimit (0, 2, juce::roundToInt (collModeP->load()));
        p.collAmount = collAmtP->load(); p.collProb = collProbP->load(); p.mutation = mutP->load();
        p.saveCollision = saveCollP->load() > 0.5f;
        p.smartCapture = smartP->load() > 0.5f;
        p.sensitivity = sensP->load(); p.memSize = memSizeP->load();
        p.maxMemories = juce::jlimit (2, MemoryEngine::maxSlots, juce::roundToInt (maxMemP->load()));
        p.maxVoices = juce::jlimit (1, 8, juce::roundToInt (maxVoiceP->load()));
        p.crossfadeMs = xfadeP->load(); p.randomness = randP->load();
        p.trims = { agingP->load(), pitchInstP->load(), satP->load(), tempP->load(), digP->load(), lowCutP->load(), driftP->load() };
        p.width = widthP->load(); p.outGainDb = gainP->load();
        return p;
    }

private:
    std::atomic<float>* amountP, *backP, *mixP, *pitchP, *freezeP, *blurP, *profileP, *persP, *syncP, *divP, *humP,
        *gensP, *collP, *collModeP, *collAmtP, *collProbP, *mutP, *saveCollP, *smartP, *sensP, *memSizeP, *maxMemP,
        *maxVoiceP, *xfadeP, *randP, *agingP, *pitchInstP, *satP, *tempP, *digP, *lowCutP, *driftP, *widthP, *gainP;
};
