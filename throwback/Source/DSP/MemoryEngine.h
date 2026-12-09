#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>
#include <juce_data_structures/juce_data_structures.h>
#include <atomic>
#include <array>
#include <memory>
#include "Degradation.h"
#include "BlurReverb.h"

// ---------------------------------------------------------------------------
// MODULE 01 - Memory Engine (capture, pool, generations, playback, collision)
//
// Threading:
//  * process() runs on the audio thread: no allocation, no locks, no I/O.
//  * A worker thread renders new generations / saved collisions into slots
//    that the audio thread reserved for it (state Rendering).
//  * Slot ownership is a tiny state machine on an atomic:
//        Free --(audio)--> Rendering --(worker)--> Ready --(audio)--> Free
//    A slot that is read by the worker is "pinned" and is never evicted.
// ---------------------------------------------------------------------------

struct EngineParams
{
    float amount = 0.55f, backifier = 0.35f, mix = 0.6f, blur = 0.25f;
    int pitch = 0;
    bool freeze = false;
    Profile profile = Profile::Warm;
    int personality = 0;          // 0 balanced, 1 organic, 2 dreamy, 3 unstable
    bool sync = true;
    int division = 1;             // 0 1/4, 1 1/8, 2 1/16, 3 1/32
    float humanize = 0.3f;
    int maxGens = 6;
    bool collision = false;
    int collMode = 0;
    float collAmount = 0.5f, collProb = 0.3f, mutation = 0.4f;
    bool saveCollision = false;
    bool smartCapture = true;
    float sensitivity = 0.5f, memSize = 0.5f;
    int maxMemories = 8, maxVoices = 4;
    float crossfadeMs = 10.0f, randomness = 0.35f;
    ProcessAmounts trims { 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.0f, 0.0f };
    float width = 1.0f, outGainDb = 0.0f;
};

struct TransportInfo
{
    bool hasInfo = false;
    bool isPlaying = true;
    double bpm = 120.0;
    bool hasPpq = false;
    double ppq = 0.0;
};

enum class Behaviour { Echo = 0, Ghost, Fragment, Atmospheric, Collision };

class MemoryEngine
{
public:
    static constexpr int maxSlots = 16;
    static constexpr int maxVoiceObjects = 12;     // 8 playing + room for releasing voices
    static constexpr double maxMemorySeconds = 2.6;

    MemoryEngine();
    ~MemoryEngine();

    void prepare (double sampleRate, int maxBlockSize);
    void release();

    // In-place: buffer holds the dry input on entry, dry + memories on exit.
    void process (juce::AudioBuffer<float>& buffer, const EngineParams& params, const TransportInfo& transport);

    void requestClear() { clearRequested.store (true); }

    // --- Telemetry for the UI (read from any thread) ---
    int  getNumMemories() const   { return statMemories.load(); }
    int  getNumVoices() const     { return statVoices.load(); }
    int  getHighestGeneration() const { return statMaxGen.load(); }
    // Increments every time a memory starts playing (the UI can react to it).
    uint32_t getTriggerCount() const { return statTriggers.load(); }

    // --- Persistence (message thread) ---
    // Writes the ready memories into the tree as 16-bit audio.
    void saveMemories (juce::ValueTree& tree) const;
    // Queues memories for the audio thread to install at its next block.
    void loadMemories (const juce::ValueTree& tree);

private:
    enum SlotState : int { SlotFree = 0, SlotRendering, SlotReady };

    struct Slot
    {
        std::atomic<int> state { SlotFree };
        std::atomic<int> pins { 0 };
        std::atomic<uint32_t> version { 0 };
        juce::AudioBuffer<float> audio;
        int length = 0;
        int id = 0, parentId = -1, generation = 0;
        uint32_t seed = 1;
        float energy = 0, transient = 0, brightness = 0;
        double birthTime = 0;
        int playCount = 0;
        int activeVoices = 0;          // audio thread only
        bool fromCollision = false;
        bool pitchDown = false;
    };

    struct Voice
    {
        bool active = false, releasing = false;
        Behaviour behaviour = Behaviour::Echo;
        int slot = -1, slotB = -1;
        double pos = 0.0, rate = 1.0;
        int age = 0, duration = 0;
        float gain = 1.0f, env = 0.0f, attackInc = 0.01f, releaseInc = 0.01f;
        float panL = 1.0f, panR = 1.0f, send = 0.0f;
        int echoesLeft = 0;
        // fragment
        int chunkLen = 0, chunkCount = 0, chunkIndex = 0, chunkPos = 0, fadeLen = 1;
        std::array<int, 16> chunkStarts {};
        // atmospheric / granular
        int grainLen = 1; double grainRead[2] { 0, 0 }; int grainAge[2] { 0, 0 }; double stretch = 0.4;
        double readCenter = 0.0;
        // collision
        int collMode = 0; double rateB = 1.0; float drive = 1.0f;
        VoiceColour colour;
        uint32_t rng = 1;
    };

    struct PendingEcho { int slot = -1; int delay = 0; float gain = 0; bool used = false; };

    struct Job
    {
        int type = 0;                 // 0 generation, 1 collision save
        int src = -1, srcB = -1, dst = -1;
        DegradeInput input;
        int newGeneration = 1;
        uint32_t seed = 1;
        bool pitchDown = false;
        int collMode = 0; float collAmount = 0.5f, mutation = 0.4f;
        uint32_t epoch = 0;
    };

    class Worker;
    friend class Worker;

    // ---- audio-thread helpers ----
    void analyseAndCapture (const juce::AudioBuffer<float>& in, int numSamples, const EngineParams& p, const TransportInfo& t);
    void finishCapture (const EngineParams& p);
    int  findFreeSlot (const EngineParams& p, bool allowEvict);
    void schedule (int numSamples, const EngineParams& p, const TransportInfo& t, int& triggerOffset);
    void trigger (const EngineParams& p, int forcedSlot, float gainScale, bool isEcho);
    int  chooseSlot (const EngineParams& p);
    Behaviour chooseBehaviour (const Slot& s, const EngineParams& p);
    int  allocVoice (const EngineParams& p);
    void startVoice (Voice& v, int slot, Behaviour b, const EngineParams& p, float gainScale);
    void renderVoice (Voice& v, float* outL, float* outR, float* sendL, float* sendR, int start, int numSamples, const EngineParams& p);
    void voiceFinished (Voice& v, const EngineParams& p);
    void maybeRegenerate (int slot, const EngineParams& p);
    void maybeCollide (const EngineParams& p, int newSlot);
    void doClear();
    void installPending();
    void updateStats();
    float rand01();
    double samplesPerBeat (const TransportInfo& t) const;

    double sr = 44100.0;
    int maxBlock = 512;
    int capacity = 0;                // samples per slot

    std::array<Slot, maxSlots> slots;
    std::array<Voice, maxVoiceObjects> voices;
    std::array<PendingEcho, 16> echoes;

    // capture
    juce::AudioBuffer<float> circ;  // circular history
    int circSize = 0, circWrite = 0;
    float energySlow = 0, energyFast = 0, prevBlockEnergy = 0, brightAcc = 0;
    bool capturing = false; int captureStart = 0, captureLen = 0, captured = 0;
    float captureTransient = 0, captureEnergy = 0, captureBright = 0; int captureBlocks = 0;
    double sinceLastCapture = 1.0e9, quietTimer = 0.0, inputSilence = 0.0;
    int nextId = 1;
    double clock = 0.0;              // seconds since prepare
    double currentSpb = 22050.0;     // samples per beat (host tempo)

    // scheduling
    double nextTriggerSamples = 0.0; // free mode
    double nextTriggerPpq = -1.0;    // sync mode
    double lastPpq = -1.0;
    double collisionCooldown = 0.0;
    bool wasPlaying = true;
    int derivedCount = 0;

    // mixing
    juce::AudioBuffer<float> wet, send;
    BlurReverb blur;
    juce::SmoothedValue<float> wetGain, outGain, widthSmooth, pitchRate;
    float transportFade = 1.0f;

    // jobs
    juce::AbstractFifo jobFifo { 32 };
    std::array<Job, 32> jobs;
    std::atomic<uint32_t> epoch { 0 };
    std::unique_ptr<Worker> worker;

    // state restore
    struct PendingMemory { juce::AudioBuffer<float> audio; int length = 0, generation = 0; float energy = 0, transient = 0, brightness = 0; uint32_t seed = 1; };
    std::vector<PendingMemory> pending;   // filled on the message thread
    std::atomic<bool> pendingReady { false };
    juce::SpinLock pendingLock;           // only tryLock'ed on the audio thread

    std::atomic<bool> clearRequested { false };
    int clearFade = 0;

    std::atomic<int> statMemories { 0 }, statVoices { 0 }, statMaxGen { 0 };
    std::atomic<uint32_t> statTriggers { 0 };
    uint32_t rngState = 0x2545F491u;
};
