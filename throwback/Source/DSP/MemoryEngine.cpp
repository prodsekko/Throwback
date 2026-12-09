#include "MemoryEngine.h"
#include <cmath>

namespace
{
    constexpr float halfPi = 1.5707963267948966f;

    inline float readLinear (const juce::AudioBuffer<float>& buf, int len, int ch, double pos)
    {
        if (pos < 0.0 || len < 2) return 0.0f;
        const int i = (int) pos;
        if (i >= len - 1) return 0.0f;
        const float t = (float) (pos - i);
        const float* d = buf.getReadPointer (ch);
        return d[i] + t * (d[i + 1] - d[i]);
    }

    inline float softLimit (float x)
    {
        const float a = std::abs (x);
        if (a <= 0.7f) return x;
        const float over = a - 0.7f;
        return std::copysign (0.7f + over / (1.0f + over * 2.2f), x);
    }

    inline double divisionBeats (int division) { return 1.0 / (double) (1 << juce::jlimit (0, 3, division)); }
}

// ---------------------------------------------------------------------------
// Worker thread: renders generations and saved collisions off the audio thread.
// ---------------------------------------------------------------------------
class MemoryEngine::Worker : public juce::Thread
{
public:
    explicit Worker (MemoryEngine& e) : juce::Thread ("Throwback renderer"), engine (e) {}

    void run() override
    {
        while (! threadShouldExit())
        {
            int s1, n1, s2, n2;
            engine.jobFifo.prepareToRead (1, s1, n1, s2, n2);
            if (n1 + n2 == 0)
            {
                wait (8);
                continue;
            }
            const Job job = engine.jobs[(size_t) (n1 > 0 ? s1 : s2)];
            engine.jobFifo.finishedRead (n1 + n2);
            runJob (job);
        }
    }

private:
    void runJob (const Job& job)
    {
        auto& dst = engine.slots[(size_t) job.dst];
        auto unpin = [&]
        {
            if (job.src >= 0)  engine.slots[(size_t) job.src].pins.fetch_sub (1);
            if (job.srcB >= 0) engine.slots[(size_t) job.srcB].pins.fetch_sub (1);
        };

        if (job.epoch != engine.epoch.load())
        {
            dst.state.store (SlotFree);
            unpin();
            return;
        }

        GenerationResult r;
        const auto& a = engine.slots[(size_t) job.src];
        if (job.type == 0)
        {
            r = renderGeneration (a.audio, a.length, dst.audio, engine.capacity, engine.sr,
                                  job.input, job.newGeneration, job.seed, job.pitchDown);
        }
        else
        {
            const auto& b = engine.slots[(size_t) job.srcB];
            r = renderCollision (a.audio, a.length, b.audio, b.length, dst.audio, engine.capacity,
                                 engine.sr, job.collMode, job.collAmount, job.mutation, job.seed);
        }
        unpin();

        if (r.length < 64 || job.epoch != engine.epoch.load())
        {
            dst.state.store (SlotFree);
            return;
        }
        dst.length = r.length;
        dst.version.fetch_add (1);
        dst.state.store (SlotReady, std::memory_order_release);
    }

    MemoryEngine& engine;
};

// ---------------------------------------------------------------------------
MemoryEngine::MemoryEngine() = default;

MemoryEngine::~MemoryEngine()
{
    release();
}

void MemoryEngine::release()
{
    if (worker != nullptr)
    {
        worker->stopThread (2000);
        worker.reset();
    }
}

float MemoryEngine::rand01()
{
    rngState ^= rngState << 13; rngState ^= rngState >> 17; rngState ^= rngState << 5;
    return (float) (rngState & 0xffffff) / (float) 0x1000000;
}

double MemoryEngine::samplesPerBeat (const TransportInfo& t) const
{
    const double bpm = t.hasInfo && t.bpm > 20.0 && t.bpm < 400.0 ? t.bpm : 120.0;
    return 60.0 / bpm * sr;
}

void MemoryEngine::prepare (double sampleRate, int maxBlockSize)
{
    release();   // the worker must not touch slots while we reallocate them

    const bool rateChanged = std::abs (sampleRate - sr) > 0.5;
    sr = sampleRate;
    maxBlock = juce::jmax (32, maxBlockSize);
    capacity = (int) (maxMemorySeconds * sr) + 64;

    for (auto& s : slots)
    {
        if (s.audio.getNumSamples() != capacity)
            s.audio.setSize (2, capacity, false, true, false);
        if (rateChanged || s.state.load() == SlotRendering)
            s.state.store (SlotFree);
        s.pins.store (0);
        s.activeVoices = 0;
    }

    circSize = (int) (4.0 * sr);
    circ.setSize (2, circSize, false, true, false);
    circ.clear();
    circWrite = 0;

    wet.setSize (2, maxBlock, false, true, false);
    send.setSize (2, maxBlock, false, true, false);
    blur.prepare (sr, maxBlock);

    for (auto& v : voices) { v.active = false; v.colour.prepare (sr); }
    for (auto& e : echoes) e.used = false;

    wetGain.reset (sr, 0.05);  outGain.reset (sr, 0.05);
    widthSmooth.reset (sr, 0.05); pitchRate.reset (sr, 0.03);
    pitchRate.setCurrentAndTargetValue (1.0f);
    wetGain.setCurrentAndTargetValue (0.0f);
    outGain.setCurrentAndTargetValue (1.0f);
    widthSmooth.setCurrentAndTargetValue (1.0f);

    capturing = false; sinceLastCapture = 1.0e9; quietTimer = 0; inputSilence = 0;
    nextTriggerSamples = 0.5 * sr; nextTriggerPpq = -1.0; lastPpq = -1.0;
    transportFade = 1.0f;
    epoch.fetch_add (1);

    // empty any stale jobs
    jobFifo.reset();

    worker = std::make_unique<Worker> (*this);
    worker->startThread (juce::Thread::Priority::low);
}

// ---------------------------------------------------------------------------
// Main entry point
// ---------------------------------------------------------------------------
void MemoryEngine::process (juce::AudioBuffer<float>& buffer, const EngineParams& p, const TransportInfo& t)
{
    const int total = buffer.getNumSamples();
    const int chans = juce::jmin (2, buffer.getNumChannels());
    if (chans == 0 || capacity == 0) return;

    installPending();

    if (clearRequested.exchange (false))
        doClear();

    // keep the pool inside the user's limit (one eviction per block)
    {
        int count = 0;
        for (auto& s : slots) if (s.state.load() != SlotFree) ++count;
        if (count > p.maxMemories)
        {
            for (auto& s : slots)
                if (s.state.load() == SlotReady && s.activeVoices == 0 && s.pins.load() == 0)
                { s.state.store (SlotFree); s.version.fetch_add (1); break; }
        }
    }

    // clearing: free memories as soon as nothing plays them any more
    if (clearFade > 0)
    {
        bool any = false;
        for (auto& s : slots)
        {
            if (s.state.load() != SlotReady) continue;
            if (s.activeVoices == 0 && s.pins.load() == 0) { s.state.store (SlotFree); s.version.fetch_add (1); }
            else any = true;
        }
        if (! any) clearFade = 0;
    }

    currentSpb = samplesPerBeat (t);
    const bool playing = ! t.hasInfo || t.isPlaying;
    if (playing && ! wasPlaying) { nextTriggerPpq = -1.0; nextTriggerSamples = 0.25 * sr; }
    wasPlaying = playing;

    const float level = p.amount <= 0.001f ? 0.0f : 0.6f + 0.4f * std::sqrt (p.amount);
    wetGain.setTargetValue (1.15f * std::pow (juce::jlimit (0.0f, 1.0f, p.mix), 1.3f) * level);
    outGain.setTargetValue (juce::Decibels::decibelsToGain (p.outGainDb));
    widthSmooth.setTargetValue (p.width);
    pitchRate.setTargetValue ((float) std::exp2 ((double) p.pitch / 12.0));

    int start = 0;
    while (start < total)
    {
        const int n = juce::jmin (maxBlock, total - start);
        juce::AudioBuffer<float> block (buffer.getArrayOfWritePointers(), chans, start, n);

        if (playing && ! p.freeze)
            analyseAndCapture (block, n, p, t);
        else if (capturing && p.freeze)
            capturing = false;

        // ---- scheduling (memories reappearing) ----
        int offset = 0;
        if (playing)
            schedule (n, p, t, offset);

        // ---- pending echoes / extra triggers ----
        for (auto& e : echoes)
        {
            if (! e.used) continue;
            e.delay -= n;
            if (e.delay <= 0)
            {
                e.used = false;
                if (! playing) continue;
                if (e.slot >= 0 && slots[(size_t) e.slot].state.load() != SlotReady) continue;
                trigger (p, e.slot, e.gain, e.slot >= 0);
            }
        }

        // ---- render voices ----
        wet.clear (0, 0, n); wet.clear (1, 0, n);
        send.clear (0, 0, n); send.clear (1, 0, n);
        float* wl = wet.getWritePointer (0); float* wr = wet.getWritePointer (1);
        float* sl = send.getWritePointer (0); float* srr = send.getWritePointer (1);

        int playingCount = 0;
        for (auto& v : voices) if (v.active && ! v.releasing) ++playingCount;
        const float norm = juce::jlimit (0.45f, 1.0f, 1.25f / std::sqrt ((float) juce::jmax (1, playingCount)));

        for (auto& v : voices)
            if (v.active)
                renderVoice (v, wl, wr, sl, srr, 0, n, p);

        // transport stop: fade the memory layers out (memory is kept)
        const float fadeStep = (float) (1.0 / (0.06 * sr));

        blur.process (wl, wr, sl, srr, n, p.blur);

        float* outL = block.getWritePointer (0);
        float* outR = block.getWritePointer (chans > 1 ? 1 : 0);
        for (int i = 0; i < n; ++i)
        {
            transportFade = playing ? juce::jmin (1.0f, transportFade + fadeStep) : juce::jmax (0.0f, transportFade - fadeStep);
            const float w = widthSmooth.getNextValue();
            const float g = wetGain.getNextValue() * norm * transportFade;
            const float og = outGain.getNextValue();
            float a = wl[i], b = wr[i];
            const float mid = 0.5f * (a + b), side = 0.5f * (a - b) * w;
            a = softLimit ((mid + side) * g);
            b = softLimit ((mid - side) * g);
            if (! std::isfinite (a)) a = 0.0f;
            if (! std::isfinite (b)) b = 0.0f;
            if (chans > 1)
            {
                outL[i] = (outL[i] + a) * og;
                outR[i] = (outR[i] + b) * og;
            }
            else
            {
                outL[i] = (outL[i] + 0.5f * (a + b)) * og;
            }
        }

        if (! playing && transportFade <= 0.0f)
        {
            for (auto& v : voices)
                if (v.active) { v.active = false; if (v.slot >= 0) --slots[(size_t) v.slot].activeVoices;
                                if (v.slotB >= 0) --slots[(size_t) v.slotB].activeVoices; }
        }

        clock += (double) n / sr;
        collisionCooldown = juce::jmax (0.0, collisionCooldown - (double) n / sr);
        start += n;
    }

    updateStats();
}

// ---------------------------------------------------------------------------
// Capture + light analysis
// ---------------------------------------------------------------------------
void MemoryEngine::analyseAndCapture (const juce::AudioBuffer<float>& in, int n, const EngineParams& p, const TransportInfo& t)
{
    const float* l = in.getReadPointer (0);
    const float* r = in.getReadPointer (in.getNumChannels() > 1 ? 1 : 0);

    double e = 0.0; int zc = 0; float prev = l[0];
    for (int i = 0; i < n; ++i)
    {
        circ.setSample (0, circWrite, l[i]);
        circ.setSample (1, circWrite, r[i]);
        if (++circWrite >= circSize) circWrite = 0;
        e += (double) l[i] * l[i] + (double) r[i] * r[i];
        const float m = l[i];
        if ((m >= 0.0f) != (prev >= 0.0f)) ++zc;
        prev = m;
    }
    const float E = (float) (e / (2.0 * n));
    const float dt = (float) n / (float) sr;
    const float zcHz = (float) zc * (float) sr / (2.0f * (float) n);
    const float bright = juce::jlimit (0.0f, 1.0f, zcHz / 4000.0f);

    energyFast += 0.5f * (E - energyFast);
    energySlow += (1.0f - std::exp (-dt / 0.4f)) * (E - energySlow);
    const float flux = juce::jmax (0.0f, E - prevBlockEnergy) / (energySlow + 1.0e-9f);
    prevBlockEnergy = E;

    inputSilence = E < 1.0e-7f ? inputSilence + dt : 0.0;
    sinceLastCapture += dt;
    quietTimer += dt;

    if (capturing)
    {
        captured += n;
        captureTransient = juce::jmax (captureTransient, flux);
        captureEnergy += E; captureBright += bright; ++captureBlocks;
        if (captured >= captureLen)
            finishCapture (p);
        return;
    }

    if (E < 1.0e-6f || sinceLastCapture < 0.25)
        return;

    bool start = false; float lenScale = 1.0f;
    if (p.smartCapture)
    {
        const float thr = juce::jmap (p.sensitivity, 6.0f, 1.1f);
        if (flux > thr) { start = true; lenScale = 0.6f + 0.4f * rand01(); }
        else if (quietTimer > 5.0 - 3.0 * p.sensitivity && E > 1.0e-5f) { start = true; lenScale = 1.25f; }   // sustained / textural material too
    }
    else
    {
        const double every = p.sync ? 4.0 * samplesPerBeat (t) / sr : 2.0;
        if (sinceLastCapture >= every) start = true;
    }

    if (! start) return;

    const double base = 0.15 + 1.85 * (double) p.memSize;
    captureLen = juce::jlimit ((int) (0.08 * sr), capacity - 64, (int) (base * lenScale * sr));
    const int preroll = (int) (0.01 * sr);
    captureStart = (circWrite - n - preroll + 2 * circSize) % circSize;
    captured = n + preroll;
    captureTransient = flux; captureEnergy = E; captureBright = bright; captureBlocks = 1;
    capturing = true;
}

void MemoryEngine::finishCapture (const EngineParams& p)
{
    capturing = false;
    sinceLastCapture = 0.0; quietTimer = 0.0;

    const int slotIndex = findFreeSlot (p, true);
    if (slotIndex < 0) return;
    auto& s = slots[(size_t) slotIndex];

    const int len = juce::jmin (captureLen, capacity - 8);
    for (int ch = 0; ch < 2; ++ch)
    {
        const int first = juce::jmin (len, circSize - captureStart);
        s.audio.copyFrom (ch, 0, circ, ch, captureStart, first);
        if (first < len) s.audio.copyFrom (ch, first, circ, ch, 0, len - first);
    }
    const int fade = juce::jmin (len / 4, (int) (0.003 * sr));
    s.audio.applyGainRamp (0, fade, 0.0f, 1.0f);
    s.audio.applyGainRamp (len - fade, fade, 1.0f, 0.0f);

    const float avgE = captureEnergy / (float) juce::jmax (1, captureBlocks);
    s.length = len;
    s.id = nextId++;
    s.parentId = -1;
    s.generation = 0;
    s.seed = (uint32_t) (rand01() * 4.0e9f) | 1u;
    s.energy = juce::jlimit (0.0f, 1.0f, (10.0f * std::log10 (avgE + 1.0e-12f) + 60.0f) / 60.0f);
    s.transient = juce::jlimit (0.0f, 1.0f, captureTransient / 10.0f);
    s.brightness = juce::jlimit (0.0f, 1.0f, captureBright / (float) juce::jmax (1, captureBlocks));
    s.birthTime = clock;
    s.playCount = 0;
    s.activeVoices = 0;
    s.fromCollision = false;
    s.pitchDown = p.trims.dynDrift > 0.05f;
    s.version.fetch_add (1);
    s.state.store (SlotReady, std::memory_order_release);
}

int MemoryEngine::findFreeSlot (const EngineParams& p, bool allowEvict)
{
    int used = 0, freeIdx = -1;
    for (int i = 0; i < maxSlots; ++i)
    {
        const int st = slots[(size_t) i].state.load();
        if (st == SlotFree) { if (freeIdx < 0 && slots[(size_t) i].pins.load() == 0) freeIdx = i; }
        else ++used;
    }
    if (freeIdx >= 0 && used < p.maxMemories)
        return freeIdx;
    if (! allowEvict)
        return -1;

    // evict: old, much played, not playing, not being read by the worker
    int best = -1; float bestScore = -1.0f;
    for (int i = 0; i < maxSlots; ++i)
    {
        auto& s = slots[(size_t) i];
        if (s.state.load() != SlotReady || s.activeVoices > 0 || s.pins.load() > 0) continue;
        const float ageN = (float) juce::jlimit (0.0, 1.0, (clock - s.birthTime) / 60.0);
        const float score = 0.5f * ageN + 0.35f * juce::jmin (1.0f, (float) s.playCount / 8.0f) + 0.15f * rand01();
        if (score > bestScore) { bestScore = score; best = i; }
    }
    if (best >= 0)
    {
        slots[(size_t) best].state.store (SlotFree);
        slots[(size_t) best].version.fetch_add (1);
    }
    return best;
}

// ---------------------------------------------------------------------------
// Scheduling: when do memories come back?
// ---------------------------------------------------------------------------
void MemoryEngine::schedule (int n, const EngineParams& p, const TransportInfo& t, int& offset)
{
    offset = 0;
    bool any = false;
    for (auto& s : slots) if (s.state.load() == SlotReady) { any = true; break; }
    if (! any || p.amount <= 0.001f) return;

    // when the input goes quiet only Ghost / Atmospheric keep going, then fade
    if (inputSilence > 14.0) return;
    const float silenceChance = inputSilence > 0.6 ? (float) std::exp (-(inputSilence - 0.6) / 5.0) : 1.0f;

    const float a = std::pow (p.amount, 0.8f);
    const float spread = 1.0f + (rand01() - 0.5f) * 0.6f * p.randomness;

    bool fire = false;
    if (p.sync && t.hasPpq)
    {
        const double spb = samplesPerBeat (t);
        const double blockBeats = (double) n / spb;
        if (nextTriggerPpq < 0.0 || t.ppq < lastPpq - 0.5 || t.ppq > nextTriggerPpq + 16.0)
        {
            const double grid = divisionBeats (p.division);
            nextTriggerPpq = std::ceil ((t.ppq + 0.5) / grid) * grid;
        }
        lastPpq = t.ppq;
        if (nextTriggerPpq < t.ppq + blockBeats)
        {
            offset = juce::jlimit (0, n - 1, (int) ((nextTriggerPpq - t.ppq) * spb));
            fire = true;
            const double bars = 8.0 * std::pow (0.125, (double) a) * spread;    // 8 bars .. 1 bar
            const double grid = divisionBeats (p.division);   // in beats: 1/4 = 1 beat
            double target = t.ppq + bars * 4.0;
            target = std::ceil (target / grid) * grid;
            target += (rand01() - 0.5) * grid * 0.5 * p.humanize;
            nextTriggerPpq = target;
        }
    }
    else
    {
        nextTriggerSamples -= n;
        if (nextTriggerSamples <= 0.0)
        {
            offset = juce::jlimit (0, n - 1, n + (int) nextTriggerSamples);
            fire = true;
            const double seconds = 16.0 * std::pow (0.125, (double) a) * spread; // 16 s .. 2 s
            nextTriggerSamples = seconds * sr;
        }
    }

    if (! fire) return;
    if (rand01() > silenceChance) return;

    trigger (p, -1, 1.0f, false);

    // high AMOUNT: extra layers between the main reappearances
    if (p.amount > 0.45f && rand01() < (p.amount - 0.45f) * 1.2f)
    {
        for (auto& e : echoes)
            if (! e.used)
            {
                const double gap = p.sync ? samplesPerBeat (t) * (1.0 + std::floor (rand01() * 3.0)) : (0.4 + 0.9 * rand01()) * sr;
                e = { -1, (int) gap, 0.8f, true };
                break;
            }
    }
    juce::ignoreUnused (offset);
}

int MemoryEngine::chooseSlot (const EngineParams& p)
{
    int best = -1; float bestScore = -1.0e9f;
    // diversity: favour memories whose brightness differs from the ones playing
    float playingBright = -1.0f;
    for (auto& v : voices)
        if (v.active && ! v.releasing && v.slot >= 0) { playingBright = slots[(size_t) v.slot].brightness; break; }

    for (int i = 0; i < maxSlots; ++i)
    {
        auto& s = slots[(size_t) i];
        if (s.state.load() != SlotReady || s.length < 64) continue;
        const float ageN = (float) juce::jlimit (0.0, 1.0, (clock - s.birthTime) / 30.0);
        const float diversity = playingBright < 0 ? 0.5f : std::abs (s.brightness - playingBright);
        const float genBonus = p.backifier * 0.35f * (float) s.generation / (float) juce::jmax (1, p.maxGens);
        const float score = 0.22f * s.energy + 0.2f * s.transient + 0.12f * ageN + 0.25f * diversity
                          + genBonus - 0.12f * (float) juce::jmin (s.playCount, 6) - 0.3f * (float) s.activeVoices
                          + (0.15f + 0.35f * p.randomness) * rand01();
        if (score > bestScore) { bestScore = score; best = i; }
    }
    return best;
}

Behaviour MemoryEngine::chooseBehaviour (const Slot& s, const EngineParams& p)
{
    const float lenSec = (float) s.length / (float) sr;
    float wEcho = 0.4f + 1.0f * s.transient;
    float wGhost = 0.5f + 0.8f * s.energy * (1.0f - s.transient);
    float wFrag = 0.2f + (lenSec < 0.6f ? 0.6f : 0.0f) + 0.5f * s.brightness + 0.4f * s.transient;
    float wAtmos = 0.2f + 0.8f * (1.0f - s.transient) + 0.3f * juce::jmin (1.0f, lenSec / 1.5f);

    switch (p.personality)
    {
        case 1: wEcho *= 2.0f; wGhost *= 1.7f; wFrag *= 0.5f; wAtmos *= 0.6f; break;   // organic
        case 2: wAtmos *= 2.2f; wGhost *= 1.6f; wEcho *= 0.6f; wFrag *= 0.4f; break;   // dreamy
        case 3: wFrag *= 2.4f; wEcho *= 0.8f; wAtmos *= 0.7f; wGhost *= 0.7f; break;   // unstable
        default: break;
    }
    wAtmos *= 1.0f + 2.0f * p.blur;

    if (inputSilence > 0.6) { wEcho = 0.0f; wFrag = 0.0f; }

    const float sum = wEcho + wGhost + wFrag + wAtmos;
    float r = rand01() * sum;
    if ((r -= wEcho) < 0) return Behaviour::Echo;
    if ((r -= wGhost) < 0) return Behaviour::Ghost;
    if ((r -= wFrag) < 0) return Behaviour::Fragment;
    return Behaviour::Atmospheric;
}

int MemoryEngine::allocVoice (const EngineParams& p)
{
    int playing = 0;
    for (auto& v : voices) if (v.active && ! v.releasing) ++playing;

    if (playing >= p.maxVoices)
    {
        // voice stealing: little left to play, quiet, old
        int victim = -1; float worst = 1.0e9f;
        for (int i = 0; i < maxVoiceObjects; ++i)
        {
            auto& v = voices[(size_t) i];
            if (! v.active || v.releasing) continue;
            const float remaining = (float) (v.duration - v.age) / (float) sr;
            const float prio = 0.5f * remaining + 0.5f * v.gain - 0.1f * (float) v.age / (float) sr;
            if (prio < worst) { worst = prio; victim = i; }
        }
        if (victim >= 0)
        {
            auto& v = voices[(size_t) victim];
            v.releasing = true;
            v.releaseInc = (float) (1.0 / (juce::jmax (2.0f, p.crossfadeMs) * 0.001 * sr));
        }
    }

    for (int i = 0; i < maxVoiceObjects; ++i)
        if (! voices[(size_t) i].active) return i;

    // every object busy: take the quietest releasing one
    int idx = -1; float lowest = 2.0f;
    for (int i = 0; i < maxVoiceObjects; ++i)
        if (voices[(size_t) i].releasing && voices[(size_t) i].env < lowest) { lowest = voices[(size_t) i].env; idx = i; }
    if (idx >= 0)
    {
        auto& v = voices[(size_t) idx];
        if (v.slot >= 0) --slots[(size_t) v.slot].activeVoices;
        if (v.slotB >= 0) --slots[(size_t) v.slotB].activeVoices;
        v.active = false;
    }
    return idx;
}

void MemoryEngine::trigger (const EngineParams& p, int forcedSlot, float gainScale, bool isEcho)
{
    const int slot = forcedSlot >= 0 ? forcedSlot : chooseSlot (p);
    if (slot < 0) return;

    if (! isEcho && p.collision && collisionCooldown <= 0.0 && inputSilence < 0.6)
    {
        maybeCollide (p, slot);
        if (collisionCooldown > 0.0) return;    // a collision voice took this trigger
    }

    const int vi = allocVoice (p);
    if (vi < 0) return;
    auto& s = slots[(size_t) slot];
    const Behaviour b = isEcho ? Behaviour::Echo : chooseBehaviour (s, p);
    startVoice (voices[(size_t) vi], slot, b, p, gainScale);
    if (isEcho) voices[(size_t) vi].echoesLeft = 0;
    statTriggers.fetch_add (1);
}

void MemoryEngine::startVoice (Voice& v, int slot, Behaviour b, const EngineParams& p, float gainScale)
{
    auto& s = slots[(size_t) slot];
    ++s.activeVoices; ++s.playCount;

    v = Voice {};
    v.colour.prepare (sr);
    v.active = true;
    v.behaviour = b;
    v.slot = slot;
    v.rng = (uint32_t) (rand01() * 4.0e9f) | 1u;
    v.age = 0;
    v.env = 0.0f;

    DegradeInput in;
    in.profile = p.profile; in.trims = p.trims; in.backifier = p.backifier;
    in.brightness = s.brightness; in.energy = s.energy; in.transient = s.transient;
    const auto live = computeLiveAmounts (in, s.generation);

    const float len = (float) s.length;
    float attackMs = 5.0f, releaseMs = 40.0f, spread = 0.3f, darken = 0.0f;
    v.rate = 1.0;

    switch (b)
    {
        case Behaviour::Echo:
            attackMs = 3.0f + p.blur * 40.0f; releaseMs = 35.0f; spread = 0.25f; darken = 0.2f;
            v.gain = 0.8f; v.send = 0.15f;
            v.duration = (int) len;
            v.echoesLeft = (p.personality == 1 ? 2 : 1) + (p.randomness > 0.5f ? 1 : 0);
            break;

        case Behaviour::Ghost:
            attackMs = 120.0f + p.blur * 200.0f; releaseMs = 450.0f; spread = 0.6f; darken = 0.5f;
            v.gain = 0.6f; v.send = 0.35f;
            v.rate = 1.0 - 0.004 * rand01();
            v.duration = len < 0.8f * (float) sr ? (int) (len * 2.0f) : (int) len;   // short memories ping-pong once
            break;

        case Behaviour::Fragment:
        {
            attackMs = juce::jmax (2.0f, p.crossfadeMs * 0.5f); releaseMs = p.crossfadeMs; spread = 0.5f;
            v.gain = 0.75f; v.send = 0.05f;
            const double divLen = p.sync ? currentSpb * divisionBeats (p.division) : 0.0;
            int chunk = p.sync ? (int) divLen : (int) ((0.05 + 0.13 * rand01()) * sr);
            chunk = juce::jlimit ((int) (0.03 * sr), (int) (0.4 * sr), chunk);
            chunk = juce::jmin (chunk, juce::jmax (64, (int) len / 2));
            v.chunkLen = chunk;
            v.chunkCount = juce::jlimit (3, 16, 4 + (int) (p.randomness * 8.0f + rand01() * 3.0f) + (p.personality == 3 ? 3 : 0));
            const int maxStart = juce::jmax (1, (int) len - chunk - 2);
            for (int c = 0; c < v.chunkCount; ++c)
            {
                if (c > 0 && rand01() < 0.25f + 0.3f * p.randomness) v.chunkStarts[(size_t) c] = v.chunkStarts[(size_t) c - 1];
                else v.chunkStarts[(size_t) c] = (int) (rand01() * (float) maxStart);
            }
            v.fadeLen = juce::jmax (8, juce::jmin (chunk / 3, (int) (p.crossfadeMs * 0.001f * (float) sr)));
            v.duration = v.chunkLen * v.chunkCount;
            break;
        }

        case Behaviour::Atmospheric:
            attackMs = 250.0f + p.blur * 300.0f; releaseMs = 600.0f; spread = 0.8f; darken = 0.35f;
            v.gain = 0.55f; v.send = 0.8f;
            v.grainLen = juce::jmax (64, juce::jmin ((int) (0.09 * sr), (int) len / 3));
            v.stretch = 0.28 + 0.25 * rand01();
            v.duration = (int) juce::jmin ((double) len / v.stretch, 7.0 * sr);
            v.grainRead[0] = 0.0; v.grainRead[1] = 0.0;
            v.grainAge[0] = 0; v.grainAge[1] = v.grainLen / 2;
            v.readCenter = 0.0;
            break;

        case Behaviour::Collision:
            break;
    }

    v.gain *= gainScale;
    v.attackInc = (float) (1.0 / juce::jmax (1.0, attackMs * 0.001 * sr));
    v.releaseInc = (float) (1.0 / juce::jmax (1.0, releaseMs * 0.001 * sr));
    const float pan = juce::jlimit (-1.0f, 1.0f, (rand01() * 2.0f - 1.0f) * spread);
    v.panL = std::cos ((pan + 1.0f) * 0.5f * halfPi) * 1.4142f;
    v.panR = std::sin ((pan + 1.0f) * 0.5f * halfPi) * 1.4142f;
    v.colour.setAmounts (live, darken, v.rng);
}

void MemoryEngine::maybeCollide (const EngineParams& p, int newSlot)
{
    auto& a = slots[(size_t) newSlot];
    int other = -1;
    for (auto& v : voices)
    {
        if (! v.active || v.releasing || v.slot < 0 || v.slot == newSlot || v.behaviour == Behaviour::Collision) continue;
        const auto& b = slots[(size_t) v.slot];
        if (b.parentId == a.id || a.parentId == b.id) continue;       // no self / direct-lineage collisions
        other = v.slot; break;
    }
    if (other < 0 || rand01() > p.collProb) return;

    const int vi = allocVoice (p);
    if (vi < 0) return;
    auto& v = voices[(size_t) vi];
    startVoice (v, newSlot, Behaviour::Echo, p, 1.0f);    // sets common fields
    v.behaviour = Behaviour::Collision;
    v.slotB = other;
    ++slots[(size_t) other].activeVoices;
    v.collMode = p.collMode;
    v.echoesLeft = 0;
    v.drive = 1.0f + 2.5f * p.collAmount;
    v.gain = 0.4f + 0.5f * p.collAmount;
    v.send = 0.3f;
    v.rate = p.collMode == 2 ? std::exp2 (p.mutation * 7.0 / 12.0) : 1.0;
    v.rateB = p.collMode == 2 ? std::exp2 (-p.mutation * 5.0 / 12.0) : 1.0;
    v.grainLen = juce::jmax (64, (int) (0.045 * sr));
    const auto& b = slots[(size_t) other];
    v.duration = p.collMode == 1 ? (int) ((1.5 + 1.5 * p.collAmount) * sr)
                                 : (int) (juce::jmin ((double) a.length / v.rate, (double) b.length / v.rateB));
    v.grainRead[0] = 0; v.grainAge[0] = 0;
    collisionCooldown = 1.5 + rand01();
    statTriggers.fetch_add (1);

    // Save Collision: keep some of them as new (derived) memories
    if (p.saveCollision)
    {
        int derived = 0;
        for (auto& s : slots) if (s.state.load() != SlotFree && s.fromCollision) ++derived;
        if (derived < 3)
        {
            a.pins.fetch_add (1); slots[(size_t) other].pins.fetch_add (1);
            const int dst = findFreeSlot (p, true);
            if (dst >= 0 && dst != newSlot && dst != other)
            {
                auto& d = slots[(size_t) dst];
                d.state.store (SlotRendering);
                d.id = nextId++; d.parentId = a.id; d.generation = juce::jmax (a.generation, b.generation) + 1;
                d.seed = (uint32_t) (rand01() * 4.0e9f) | 1u; d.birthTime = clock; d.playCount = 0; d.activeVoices = 0;
                d.energy = 0.5f * (a.energy + b.energy); d.transient = 0.5f * (a.transient + b.transient);
                d.brightness = 0.5f * (a.brightness + b.brightness); d.fromCollision = true; d.pitchDown = false;
                Job job; job.type = 1; job.src = newSlot; job.srcB = other; job.dst = dst; job.seed = d.seed;
                job.collMode = p.collMode; job.collAmount = p.collAmount; job.mutation = p.mutation; job.epoch = epoch.load();
                int s1, n1, s2, n2;
                jobFifo.prepareToWrite (1, s1, n1, s2, n2);
                if (n1 + n2 > 0) { jobs[(size_t) (n1 > 0 ? s1 : s2)] = job; jobFifo.finishedWrite (n1 + n2); return; }
                d.state.store (SlotFree);
            }
            a.pins.fetch_sub (1); slots[(size_t) other].pins.fetch_sub (1);
        }
    }
}

// ---------------------------------------------------------------------------
// Voice rendering
// ---------------------------------------------------------------------------
void MemoryEngine::renderVoice (Voice& v, float* outL, float* outR, float* sendL, float* sendR, int start, int n, const EngineParams& p)
{
    const auto& s = slots[(size_t) v.slot];
    const auto* sb = v.slotB >= 0 ? &slots[(size_t) v.slotB] : nullptr;
    const int len = s.length;
    const float pr = pitchRate.getTargetValue();
    const double releaseSamples = 1.0 / juce::jmax (1.0e-6f, v.releaseInc);
    const int releaseStart = v.duration - (int) releaseSamples;
    const bool timeBased = v.behaviour == Behaviour::Ghost || v.behaviour == Behaviour::Fragment
                        || v.behaviour == Behaviour::Collision;

    for (int i = start; i < n; ++i)
    {
        if (! v.releasing && timeBased && v.age >= releaseStart) v.releasing = true;

        if (v.releasing) { v.env -= v.releaseInc; if (v.env <= 0.0f) { voiceFinished (v, p); return; } }
        else if (v.env < 1.0f) v.env = juce::jmin (1.0f, v.env + v.attackInc);

        const double r = v.rate * (double) pr * v.colour.nextRateMod();
        float l = 0.0f, rr = 0.0f;

        switch (v.behaviour)
        {
            case Behaviour::Echo:
                l = readLinear (s.audio, len, 0, v.pos); rr = readLinear (s.audio, len, 1, v.pos);
                v.pos += r;
                if (! v.releasing && v.pos + releaseSamples * r >= len - 2) v.releasing = true;
                break;

            case Behaviour::Ghost:
            {
                // ping-pong: forward, then (for short memories) backwards
                const double cycle = 2.0 * (len - 2);
                double ph = std::fmod (v.pos, cycle);
                const double rp = ph < len - 2 ? ph : cycle - ph;
                l = readLinear (s.audio, len, 0, rp); rr = readLinear (s.audio, len, 1, rp);
                v.pos += r;
                break;
            }

            case Behaviour::Fragment:
            {
                if (v.chunkIndex >= v.chunkCount) { if (! v.releasing) v.releasing = true; break; }
                const double rp = v.chunkStarts[(size_t) v.chunkIndex] + v.chunkPos * r;
                float w = 1.0f;
                if (v.chunkPos < v.fadeLen) w = (float) v.chunkPos / (float) v.fadeLen;
                else if (v.chunkPos > v.chunkLen - v.fadeLen) w = (float) (v.chunkLen - v.chunkPos) / (float) v.fadeLen;
                l = w * readLinear (s.audio, len, 0, rp); rr = w * readLinear (s.audio, len, 1, rp);
                if (++v.chunkPos >= v.chunkLen) { v.chunkPos = 0; ++v.chunkIndex; }
                break;
            }

            case Behaviour::Atmospheric:
            {
                for (int g = 0; g < 2; ++g)
                {
                    const float ph = (float) v.grainAge[g] / (float) v.grainLen;
                    const float w = 0.5f - 0.5f * std::cos (6.2831853f * ph);
                    l += w * readLinear (s.audio, len, 0, v.grainRead[g]);
                    rr += w * readLinear (s.audio, len, 1, v.grainRead[g]);
                    v.grainRead[g] += r;
                    if (++v.grainAge[g] >= v.grainLen)
                    {
                        v.grainAge[g] = 0;
                        const double jitter = (rand01() - 0.5) * 0.02 * sr * (0.3 + p.randomness);
                        v.grainRead[g] = juce::jlimit (0.0, (double) juce::jmax (1, len - v.grainLen * 2), v.readCenter + jitter);
                    }
                }
                l *= 0.8f; rr *= 0.8f;
                v.readCenter += v.stretch;
                if (! v.releasing && v.readCenter + releaseSamples * v.stretch >= len - v.grainLen * 2) v.releasing = true;
                break;
            }

            case Behaviour::Collision:
            {
                if (sb == nullptr) break;
                const int lenB = sb->length;
                if (v.collMode == 1)
                {
                    const float ph = (float) v.grainAge[0] / (float) v.grainLen;
                    const float w = 0.5f - 0.5f * std::cos (6.2831853f * ph);
                    const bool useB = ((v.age / v.grainLen) & 1) != 0;
                    const auto& src = useB ? *sb : s;
                    const int sl = useB ? lenB : len;
                    l = w * readLinear (src.audio, sl, 0, v.grainRead[0]);
                    rr = w * readLinear (src.audio, sl, 1, v.grainRead[0]);
                    v.grainRead[0] += r;
                    if (++v.grainAge[0] >= v.grainLen)
                    {
                        v.grainAge[0] = 0;
                        const int nextLen = useB ? len : lenB;
                        v.grainRead[0] = rand01() * (float) juce::jmax (1, nextLen - v.grainLen * 2);
                    }
                }
                else
                {
                    const double pb = v.pos * v.rateB / juce::jmax (0.01, v.rate);   // B follows its own rate
                    l  = 0.6f * (readLinear (s.audio, len, 0, v.pos) + readLinear (sb->audio, lenB, 0, pb));
                    rr = 0.6f * (readLinear (s.audio, len, 1, v.pos) + readLinear (sb->audio, lenB, 1, pb));
                    l = std::tanh (l * v.drive) / v.drive;
                    rr = std::tanh (rr * v.drive) / v.drive;
                    v.pos += r;
                }
                break;
            }
        }

        v.colour.process (l, rr);
        const float g = v.gain * v.env;
        const float a = l * g, b = rr * g;
        outL[i] += a * v.panL; outR[i] += b * v.panR;
        sendL[i] += a * v.send; sendR[i] += b * v.send;
        ++v.age;
    }
}

void MemoryEngine::voiceFinished (Voice& v, const EngineParams& p)
{
    v.active = false;
    if (v.slot >= 0) --slots[(size_t) v.slot].activeVoices;
    if (v.slotB >= 0) --slots[(size_t) v.slotB].activeVoices;

    if (v.behaviour == Behaviour::Collision || v.slot < 0 || clearFade > 0)
        return;

    if (v.behaviour == Behaviour::Echo && v.echoesLeft > 0)
    {
        for (auto& e : echoes)
            if (! e.used)
            {
                const double gap = p.sync ? currentSpb * (rand01() < 0.5 ? 0.5 : 1.0) : (0.25 + 0.35 * rand01()) * sr;
                e = { v.slot, (int) gap, v.gain * 0.55f, true };
                break;
            }
    }
    maybeRegenerate (v.slot, p);
}

// A memory that has just been played may be "re-recorded" as the next generation.
void MemoryEngine::maybeRegenerate (int slotIndex, const EngineParams& p)
{
    auto& s = slots[(size_t) slotIndex];
    if (s.state.load() != SlotReady || s.generation >= p.maxGens || s.fromCollision) return;
    if (rand01() > 0.3f + 0.3f * p.backifier) return;

    for (auto& o : slots)    // one child per memory: a chain, never a tree explosion
        if (o.state.load() != SlotFree && o.parentId == s.id && ! o.fromCollision) return;

    s.pins.fetch_add (1);
    const int dst = findFreeSlot (p, true);
    if (dst < 0 || dst == slotIndex) { s.pins.fetch_sub (1); return; }

    auto& d = slots[(size_t) dst];
    d.state.store (SlotRendering);
    d.id = nextId++; d.parentId = s.id; d.generation = s.generation + 1;
    d.seed = s.seed * 1664525u + 1013904223u;
    d.energy = s.energy; d.transient = s.transient; d.brightness = s.brightness;
    d.birthTime = clock; d.playCount = 0; d.activeVoices = 0; d.fromCollision = false; d.pitchDown = s.pitchDown;

    Job job;
    job.type = 0; job.src = slotIndex; job.dst = dst;
    job.input.profile = p.profile; job.input.trims = p.trims; job.input.backifier = p.backifier;
    job.input.brightness = s.brightness; job.input.energy = s.energy; job.input.transient = s.transient;
    job.newGeneration = d.generation; job.seed = d.seed; job.pitchDown = s.pitchDown; job.epoch = epoch.load();

    int s1, n1, s2, n2;
    jobFifo.prepareToWrite (1, s1, n1, s2, n2);
    if (n1 + n2 == 0) { d.state.store (SlotFree); s.pins.fetch_sub (1); return; }
    jobs[(size_t) (n1 > 0 ? s1 : s2)] = job;
    jobFifo.finishedWrite (n1 + n2);
}

void MemoryEngine::doClear()
{
    epoch.fetch_add (1);       // jobs in flight are dropped by the worker
    for (auto& v : voices)
        if (v.active && ! v.releasing)
        {
            v.releasing = true;
            v.releaseInc = (float) (1.0 / (0.03 * sr));
        }
    for (auto& e : echoes) e.used = false;
    capturing = false;
    clearFade = 1;
    for (auto& s : slots)
        if (s.state.load() == SlotReady && s.activeVoices == 0 && s.pins.load() == 0)
        { s.state.store (SlotFree); s.version.fetch_add (1); }
}

void MemoryEngine::updateStats()
{
    int mem = 0, maxGen = 0, vc = 0;
    for (auto& s : slots) if (s.state.load() == SlotReady) { ++mem; maxGen = juce::jmax (maxGen, s.generation); }
    for (auto& v : voices) if (v.active && ! v.releasing) ++vc;
    statMemories.store (mem); statVoices.store (vc); statMaxGen.store (maxGen);
}

// ---------------------------------------------------------------------------
// Persistence
// ---------------------------------------------------------------------------
void MemoryEngine::saveMemories (juce::ValueTree& tree) const
{
    tree.setProperty ("sampleRate", sr, nullptr);
    for (const auto& s : slots)
    {
        if (s.state.load (std::memory_order_acquire) != SlotReady) continue;
        const uint32_t v1 = s.version.load();
        const int len = juce::jmin (s.length, s.audio.getNumSamples());
        if (len < 64) continue;

        juce::MemoryBlock mb ((size_t) len * 2 * sizeof (int16_t));
        auto* out = static_cast<int16_t*> (mb.getData());
        for (int i = 0; i < len; ++i)
            for (int ch = 0; ch < 2; ++ch)
                out[i * 2 + ch] = (int16_t) juce::jlimit (-32767, 32767, (int) std::lrint (s.audio.getSample (ch, i) * 32767.0f));

        if (s.version.load() != v1 || s.state.load() != SlotReady) continue;   // changed while we copied

        juce::ValueTree m ("MEMORY");
        m.setProperty ("length", len, nullptr);
        m.setProperty ("generation", s.generation, nullptr);
        m.setProperty ("energy", s.energy, nullptr);
        m.setProperty ("transient", s.transient, nullptr);
        m.setProperty ("brightness", s.brightness, nullptr);
        m.setProperty ("seed", (int) (s.seed & 0x7fffffff), nullptr);
        m.setProperty ("audio", juce::var (mb), nullptr);
        tree.appendChild (m, nullptr);
    }
}

void MemoryEngine::loadMemories (const juce::ValueTree& tree)
{
    const double fileRate = (double) tree.getProperty ("sampleRate", 44100.0);
    std::vector<PendingMemory> list;
    for (const auto& m : tree)
    {
        if (! m.hasType ("MEMORY")) continue;
        const auto* mb = m.getProperty ("audio").getBinaryData();
        if (mb == nullptr) continue;
        const int stored = (int) (mb->getSize() / (2 * sizeof (int16_t)));
        const int len = juce::jmin (stored, (int) m.getProperty ("length", stored));
        if (len < 64) continue;

        PendingMemory pm;
        const double ratio = fileRate > 0 && sr > 0 ? fileRate / sr : 1.0;   // resample to the current rate
        const int outLen = juce::jmin ((int) (len / ratio), (int) (maxMemorySeconds * juce::jmax (8000.0, sr)));
        pm.audio.setSize (2, outLen);
        const auto* in = static_cast<const int16_t*> (mb->getData());
        for (int i = 0; i < outLen; ++i)
        {
            const double pos = i * ratio;
            const int k = juce::jmin ((int) pos, len - 2);
            const float t = (float) (pos - k);
            for (int ch = 0; ch < 2; ++ch)
            {
                const float a = in[k * 2 + ch] / 32767.0f, b = in[(k + 1) * 2 + ch] / 32767.0f;
                pm.audio.setSample (ch, i, a + t * (b - a));
            }
        }
        pm.length = outLen;
        pm.generation = (int) m.getProperty ("generation", 0);
        pm.energy = (float) m.getProperty ("energy", 0.5f);
        pm.transient = (float) m.getProperty ("transient", 0.5f);
        pm.brightness = (float) m.getProperty ("brightness", 0.5f);
        pm.seed = (uint32_t) (int) m.getProperty ("seed", 1) | 1u;
        list.push_back (std::move (pm));
        if ((int) list.size() >= maxSlots) break;
    }

    const juce::SpinLock::ScopedLockType lock (pendingLock);
    pending = std::move (list);
    pendingReady.store (! pending.empty());
}

void MemoryEngine::installPending()
{
    if (! pendingReady.load()) return;
    const juce::SpinLock::ScopedTryLockType lock (pendingLock);
    if (! lock.isLocked()) return;

    for (auto& pm : pending)
    {
        int idx = -1;
        for (int i = 0; i < maxSlots; ++i)
            if (slots[(size_t) i].state.load() == SlotFree && slots[(size_t) i].pins.load() == 0) { idx = i; break; }
        if (idx < 0) break;
        auto& s = slots[(size_t) idx];
        const int len = juce::jmin (pm.length, capacity - 8, pm.audio.getNumSamples());
        for (int ch = 0; ch < 2; ++ch) s.audio.copyFrom (ch, 0, pm.audio, ch, 0, len);
        s.length = len; s.generation = pm.generation; s.energy = pm.energy; s.transient = pm.transient;
        s.brightness = pm.brightness; s.seed = pm.seed; s.id = nextId++; s.parentId = -1;
        s.birthTime = clock; s.playCount = 0; s.activeVoices = 0; s.fromCollision = false; s.pitchDown = false;
        s.version.fetch_add (1);
        s.state.store (SlotReady, std::memory_order_release);
    }
    pendingReady.store (false);
}
