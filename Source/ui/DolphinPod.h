#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <optional>

namespace zither::ui
{
/**
    A few small, curious dolphins. When someone has been playing for a moment, one swims in now and then, passes
    back and forth near the strings being struck, and moves on. When the playing stops they lose interest and leave.

    They follow strikes rather than loudness: strings ring for many seconds after the player has stopped.
    Time only moves when update() is called. The pool is fixed, so nothing is allocated to bring one in.
*/
class DolphinPod final : public juce::Component
{
public:
    static constexpr int kMaxDolphins = 3;

    explicit DolphinPod (juce::int64 seed = juce::Random::getSystemRandom().nextInt64());

    /** Advances the pod. Pass where the latest string was struck, if any was since the last call. */
    void update (double deltaSeconds, std::optional<juce::Point<float>> strike);

    /** Empties the water at once, for when the visuals are frozen. */
    void clear();

    bool isInterested() const noexcept { return interested; }
    int getNumDolphins() const noexcept;

    void paint (juce::Graphics&) override;

private:
    struct Dolphin
    {
        juce::Point<float> position;
        float length = 0.0f;       // px, nose to tail
        float side = 1.0f;         // the way it wants to swim: 1 right, -1 left
        float turn = 1.0f;         // eases towards side; between the two, it is seen nose-on
        float sinceTurn = 0.0f;    // s
        float climb = 0.0f;        // px/s, down is positive
        float stroke = 0.0f;       // tail-beat phase, radians
        float visit = 0.0f;        // seconds until it has seen enough
        float reach = 0.0f;        // how far past the music it swims before turning back, px
        float depthOffset = 0.0f;  // px from the struck string, so they don't overlap
        bool alive = false;
    };

    void arrive();
    void swim (Dolphin&, float dt) const;
    static void paintDolphin (juce::Graphics&, const Dolphin&);

    std::array<Dolphin, kMaxDolphins> dolphins;
    juce::Random random;

    juce::Point<float> music;   // where the playing is, smoothed
    juce::Point<float> heard;   // the latest strike
    float playing = 0.0f;       // seconds of playing without a long pause
    float quiet = 0.0f;         // seconds since the last strike
    float nextArrival = 0.0f;
    float delight = 0.0f;       // 0..1, jumps up on a strike: they swim a little livelier
    bool heardAnything = false;
    bool interested = false;
    bool arriveFromLeft = true;
};
} // namespace zither::ui
