#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <atomic>
#include <vector>
#include <array>

// ---------------------------------------------------------------------------
// The living painting: Fragonard's "The Swing", repainted, with the girl on
// her own layer.
//   BACKIFIER -> she swings higher, and leaves start falling
//   AMOUNT    -> birds fly across (spawned continuously, they leave by the edge)
//   MIX       -> flowers bloom and grow in the bushes
//   FREEZE    -> everything stops, frosted edge
//   CLEAR     -> petals blow away
// Plus a one-time intro: she swings in from far back and settles.
// ---------------------------------------------------------------------------
class PaintingView : public juce::Component, private juce::Timer
{
public:
    struct Inputs
    {
        std::atomic<float>* backifier = nullptr;
        std::atomic<float>* amount = nullptr;
        std::atomic<float>* mix = nullptr;
        std::atomic<float>* freeze = nullptr;
        std::atomic<int>* clearCount = nullptr;
    };

    explicit PaintingView (Inputs in);
    ~PaintingView() override;

    void paint (juce::Graphics&) override;
    bool hitTest (int, int) override { return false; }   // purely decorative

private:
    void timerCallback() override;
    float introAngle (double t) const;

    struct Bird { float x, y, size, speed, flapPhase, bobPhase; int dir; };
    struct Leaf { float x, age, dur, size; juce::Colour colour; };
    struct Flower { float x, y, w, threshold; int sprite; float scale = 0.05f, alpha = 0.0f, sway; };
    struct Petal { float x, y; juce::Colour colour; float delay; };

    void drawBird (juce::Graphics&, const Bird&) const;

    Inputs inputs;
    juce::Image bg, girl, noise;
    std::array<juce::Image, 8> flowerImages;
    std::vector<Bird> birds;
    std::vector<Leaf> leaves;
    std::vector<Flower> flowers;
    std::vector<Petal> petals;

    double lastTime = 0.0, openTime = 0.0, animTime = 0.0, spawnAcc = 0.0, petalTime = -1.0;
    float swingAmp = 1.0f, swingPhase = 0.0f;
    int lastClear = 0;
    bool frozen = false;
    juce::Random rng;
};
