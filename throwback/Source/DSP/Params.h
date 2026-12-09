#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

// ---------------------------------------------------------------------------
// Every parameter of THROWBACK. IDs are stable: presets and saved projects
// refer to them, so never rename one (add new ones instead).
// ---------------------------------------------------------------------------
namespace ParamIDs
{
    // Main page
    inline constexpr const char* amount      = "amount";      // how often / how loud memories come back
    inline constexpr const char* backifier   = "backifier";   // global degradation macro
    inline constexpr const char* mix         = "mix";         // memory layer level (dry always 100 %)
    inline constexpr const char* pitch       = "pitch";       // semitones, memory layers only
    inline constexpr const char* freeze      = "freeze";

    // Advanced: character
    inline constexpr const char* blur        = "blur";
    inline constexpr const char* profile     = "profile";     // WARM / DREAMY / BROKEN / CUSTOM
    inline constexpr const char* personality = "personality"; // BALANCED / ORGANIC / DREAMY / UNSTABLE

    // Advanced: timing
    inline constexpr const char* syncMode    = "syncMode";    // FREE / SYNC
    inline constexpr const char* division    = "division";    // 1/4 1/8 1/16 1/32
    inline constexpr const char* humanize    = "humanize";

    // Advanced: generations + collision
    inline constexpr const char* maxGens     = "maxGens";
    inline constexpr const char* collision   = "collision";
    inline constexpr const char* collMode    = "collMode";    // BLEND / GRANULAR / MUTATION
    inline constexpr const char* collAmount  = "collAmount";
    inline constexpr const char* collProb    = "collProb";
    inline constexpr const char* mutation    = "mutation";
    inline constexpr const char* saveColl    = "saveColl";

    // Advanced: capture + pool + playback
    inline constexpr const char* smartCapture = "smartCapture";
    inline constexpr const char* sensitivity = "sensitivity";
    inline constexpr const char* memSize     = "memSize";
    inline constexpr const char* maxMemories = "maxMemories";
    inline constexpr const char* maxVoices   = "maxVoices";
    inline constexpr const char* crossfade   = "crossfade";
    inline constexpr const char* randomness  = "randomness";

    // Advanced: degradation trims (0.5 = neutral for the chosen profile)
    inline constexpr const char* aging       = "aging";
    inline constexpr const char* pitchInst   = "pitchInst";
    inline constexpr const char* saturation  = "saturation";
    inline constexpr const char* temporal    = "temporal";
    inline constexpr const char* digital     = "digital";
    inline constexpr const char* lowCut      = "lowCut";      // high-pass inside Magnetic Aging
    inline constexpr const char* dynDrift    = "dynDrift";    // pitch that sags and recovers

    // Advanced: output
    inline constexpr const char* width       = "width";
    inline constexpr const char* outGain     = "outGain";
}

namespace ParamChoices
{
    inline const juce::StringArray profiles      { "WARM", "DREAMY", "BROKEN", "CUSTOM" };
    inline const juce::StringArray personalities { "BALANCED", "ORGANIC", "DREAMY", "UNSTABLE" };
    inline const juce::StringArray syncModes     { "FREE", "SYNC" };
    inline const juce::StringArray divisions     { "1/4", "1/8", "1/16", "1/32" };
    inline const juce::StringArray collModes     { "BLEND", "GRANULAR", "MUTATION" };
}

inline juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    using namespace juce;
    using P = AudioParameterFloat;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;

    auto pct = [] (const char* id, const char* name, float def)
    {
        return std::make_unique<P> (ParameterID { id, 1 }, name, NormalisableRange<float> (0.0f, 1.0f), def,
                                    AudioParameterFloatAttributes().withStringFromValueFunction (
                                        [] (float v, int) { return String (roundToInt (v * 100.0f)) + " %"; }));
    };

    p.push_back (pct (ParamIDs::amount,    "Amount",    0.55f));
    p.push_back (pct (ParamIDs::backifier, "Backifier", 0.35f));
    p.push_back (pct (ParamIDs::mix,       "Mix",       0.6f));
    p.push_back (std::make_unique<AudioParameterInt> (ParameterID { ParamIDs::pitch, 1 }, "Pitch", -12, 12, 0,
                    AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int)
                        { return (v > 0 ? "+" : "") + String (v) + " st"; })));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::freeze, 1 }, "Freeze", false));

    p.push_back (pct (ParamIDs::blur, "Blur", 0.25f));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::profile, 1 }, "Profile", ParamChoices::profiles, 0));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::personality, 1 }, "Personality", ParamChoices::personalities, 0));

    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::syncMode, 1 }, "Timing", ParamChoices::syncModes, 1));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::division, 1 }, "Division", ParamChoices::divisions, 1));
    p.push_back (pct (ParamIDs::humanize, "Humanize", 0.3f));

    p.push_back (std::make_unique<AudioParameterInt> (ParameterID { ParamIDs::maxGens, 1 }, "Max Generations", 1, 12, 6));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::collision, 1 }, "Collision", false));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::collMode, 1 }, "Collision Mode", ParamChoices::collModes, 0));
    p.push_back (pct (ParamIDs::collAmount, "Collision Amount", 0.5f));
    p.push_back (pct (ParamIDs::collProb,   "Collision Probability", 0.3f));
    p.push_back (pct (ParamIDs::mutation,   "Mutation", 0.4f));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::saveColl, 1 }, "Save Collision", false));

    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::smartCapture, 1 }, "Intelligent Capture", true));
    p.push_back (pct (ParamIDs::sensitivity, "Sensitivity", 0.5f));
    p.push_back (pct (ParamIDs::memSize,     "Memory Size", 0.5f));
    p.push_back (std::make_unique<AudioParameterInt> (ParameterID { ParamIDs::maxMemories, 1 }, "Max Memories", 2, 16, 8));
    p.push_back (std::make_unique<AudioParameterInt> (ParameterID { ParamIDs::maxVoices, 1 }, "Max Voices", 1, 8, 4));
    p.push_back (std::make_unique<P> (ParameterID { ParamIDs::crossfade, 1 }, "Crossfade",
                    NormalisableRange<float> (2.0f, 50.0f, 0.0f, 0.5f), 10.0f,
                    AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " ms"; })));
    p.push_back (pct (ParamIDs::randomness, "Randomness", 0.35f));

    p.push_back (pct (ParamIDs::aging,      "Magnetic Aging", 0.5f));
    p.push_back (pct (ParamIDs::pitchInst,  "Pitch Instability", 0.5f));
    p.push_back (pct (ParamIDs::saturation, "Saturation", 0.5f));
    p.push_back (pct (ParamIDs::temporal,   "Temporal Damage", 0.5f));
    p.push_back (pct (ParamIDs::digital,    "Digital Corruption", 0.5f));
    p.push_back (pct (ParamIDs::lowCut,     "Low Cut", 0.0f));
    p.push_back (pct (ParamIDs::dynDrift,   "Dynamic Drift", 0.0f));

    p.push_back (std::make_unique<P> (ParameterID { ParamIDs::width, 1 }, "Stereo Width",
                    NormalisableRange<float> (0.0f, 2.0f), 1.0f,
                    AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100.0f)) + " %"; })));
    p.push_back (std::make_unique<P> (ParameterID { ParamIDs::outGain, 1 }, "Output Gain",
                    NormalisableRange<float> (-24.0f, 12.0f), 0.0f,
                    AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " dB"; })));

    return { p.begin(), p.end() };
}

// Every parameter id, in a stable order (used by presets).
inline juce::StringArray allParamIDs()
{
    using namespace ParamIDs;
    return { amount, backifier, mix, pitch, freeze, blur, profile, personality, syncMode, division, humanize,
             maxGens, collision, collMode, collAmount, collProb, mutation, saveColl, smartCapture, sensitivity,
             memSize, maxMemories, maxVoices, crossfade, randomness, aging, pitchInst, saturation, temporal,
             digital, lowCut, dynDrift, width, outGain };
}
