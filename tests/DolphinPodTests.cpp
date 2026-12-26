#include "ui/DolphinPod.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>

using zither::ui::DolphinPod;

namespace
{
constexpr double kFrame = 1.0 / 30.0;

struct Water
{
    explicit Water (juce::int64 seed) : pod (seed) { pod.setSize (960, 426); }

    /** Strikes a string every `interval` seconds (never, if 0) and returns the most dolphins seen at once. */
    int run (double seconds, double interval)
    {
        int most = 0;
        double untilStrike = 0.0;
        for (double t = 0.0; t < seconds; t += kFrame)
        {
            std::optional<juce::Point<float>> strike;
            if (interval > 0.0 && (untilStrike -= kFrame) <= 0.0)
            {
                strike = juce::Point<float> (300.0f, 200.0f);
                untilStrike = interval;
            }
            pod.update (kFrame, strike);
            most = std::max (most, pod.getNumDolphins());
        }
        return most;
    }

    juce::ScopedJuceInitialiser_GUI juceInit;
    DolphinPod pod;
};
} // namespace

TEST_CASE ("Dolphins stay away from silence and a single stray note", "[dolphins]")
{
    Water water (1);
    REQUIRE (water.run (60.0, 0.0) == 0);

    water.pod.update (kFrame, juce::Point<float> (300.0f, 200.0f));
    REQUIRE (water.run (60.0, 0.0) == 0);
}

TEST_CASE ("Dolphins visit while someone plays, and leave when they stop", "[dolphins]")
{
    for (juce::int64 seed = 1; seed <= 20; ++seed)
    {
        // Slow, spacious playing has to hold their interest too.
        for (const double interval : { 0.2, 4.0 })
        {
            Water water (seed);
            REQUIRE (water.run (10.0, interval) >= 1);
            REQUIRE (water.run (180.0, interval) <= DolphinPod::kMaxDolphins);
            REQUIRE (water.pod.isInterested());

            water.run (30.0, 0.0);
            REQUIRE_FALSE (water.pod.isInterested());
            REQUIRE (water.pod.getNumDolphins() == 0);

            REQUIRE (water.run (10.0, interval) >= 1);
        }
    }
}

TEST_CASE ("Visits are occasional: the water is sometimes empty during long playing", "[dolphins]")
{
    Water water (7);
    int emptyFrames = 0, frames = 0;
    for (; frames < 30 * 600; ++frames)
    {
        water.pod.update (kFrame, juce::Point<float> (480.0f, 200.0f));
        emptyFrames += water.pod.getNumDolphins() == 0 ? 1 : 0;
    }
    REQUIRE (emptyFrames > frames / 20);
    REQUIRE (emptyFrames < frames * 3 / 4);
}

TEST_CASE ("Freezing the visuals clears the dolphins", "[dolphins]")
{
    Water water (3);
    REQUIRE (water.run (10.0, 0.5) >= 1);
    water.pod.clear();
    REQUIRE (water.pod.getNumDolphins() == 0);
    REQUIRE (water.run (30.0, 0.0) == 0);
}
