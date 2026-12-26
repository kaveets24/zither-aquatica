#include "DolphinPod.h"
#include "Palette.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <utility>

namespace zither::ui
{
namespace
{
    constexpr float kPi = juce::MathConstants<float>::pi;

    // This instrument is played slowly, so a pause between notes isn't the end of the music.
    constexpr float kSecondsToNotice = 2.5f;
    constexpr float kPatience = 6.0f;

    constexpr float kCruise = 52.0f; // px/s
    constexpr float kEdgeMargin = 34.0f;

    /** A smooth closed curve through the points (Catmull-Rom, as cubics). */
    template <size_t N>
    juce::Path smoothClosed (const juce::Point<float> (&p)[N])
    {
        juce::Path path;
        path.startNewSubPath (p[0]);
        for (size_t i = 0; i < N; ++i)
        {
            const auto a = p[(i + N - 1) % N], b = p[i], c = p[(i + 1) % N], d = p[(i + 2) % N];
            path.cubicTo (b + (c - a) / 6.0f, c - (d - b) / 6.0f, c);
        }
        path.closeSubPath();
        return path;
    }
} // namespace

DolphinPod::DolphinPod (juce::int64 seed) : random (seed)
{
    setInterceptsMouseClicks (false, false);
}

int DolphinPod::getNumDolphins() const noexcept
{
    return static_cast<int> (std::count_if (dolphins.begin(), dolphins.end(), [] (const auto& d) { return d.alive; }));
}

void DolphinPod::clear()
{
    for (auto& d : dolphins)
        d.alive = false;

    playing = quiet = delight = 0.0f;
    heardAnything = interested = false;
}

void DolphinPod::update (double deltaSeconds, std::optional<juce::Point<float>> strike)
{
    const auto dt = static_cast<float> (deltaSeconds);

    quiet += dt;
    if (strike.has_value())
    {
        heard = *strike;
        if (! std::exchange (heardAnything, true))
            music = heard;

        quiet = 0.0f;
        delight = 1.0f;
    }

    if (! heardAnything)
        return;

    playing = quiet < kPatience ? playing + dt : 0.0f;
    delight *= std::exp (-dt / 0.9f);

    // Fast strums jump around the strings. The dolphins drift towards the playing instead of chasing each note.
    music += (heard - music) * (1.0f - std::exp (-dt / 1.5f));

    // A single stray note isn't enough: noticing takes a second note after a moment.
    const bool wasInterested = interested;
    interested = playing > 0.0f && (interested || (strike.has_value() && playing > kSecondsToNotice));

    if (interested)
    {
        if (! wasInterested)
            nextArrival = 0.5f + 2.0f * random.nextFloat();

        nextArrival -= dt;
        if (nextArrival <= 0.0f)
            arrive();
    }

    for (auto& d : dolphins)
        if (d.alive)
            swim (d, dt);
}

void DolphinPod::arrive()
{
    const auto free = std::find_if (dolphins.begin(), dolphins.end(), [] (const auto& d) { return ! d.alive; });
    nextArrival = 24.0f + 22.0f * random.nextFloat();

    if (free == dolphins.end())
        return;

    const auto slot = static_cast<float> (std::distance (dolphins.begin(), free));
    const auto width = static_cast<float> (getWidth());
    const auto height = static_cast<float> (getHeight());

    Dolphin d;
    d.length = 58.0f + 28.0f * random.nextFloat();
    d.side = arriveFromLeft ? 1.0f : -1.0f;
    d.turn = d.side;
    d.depthOffset = (slot - 1.0f) * 58.0f + 16.0f * (random.nextFloat() - 0.5f);
    d.position = { arriveFromLeft ? -d.length : width + d.length,
                   juce::jlimit (kEdgeMargin, juce::jmax (kEdgeMargin, height - kEdgeMargin),
                                 music.y + d.depthOffset + 60.0f * (random.nextFloat() - 0.5f)) };
    d.stroke = 2.0f * kPi * random.nextFloat();
    d.visit = 10.0f + 10.0f * random.nextFloat();
    d.reach = 90.0f + 90.0f * random.nextFloat();
    d.alive = true;
    *free = d;

    // Now and then a friend follows close behind. Otherwise the next one may come from either side.
    if (random.nextFloat() < 0.35f)
        nextArrival = 1.6f;
    else
        arriveFromLeft = random.nextBool();
}

void DolphinPod::swim (Dolphin& d, float dt) const
{
    const auto width = static_cast<float> (getWidth());
    const auto height = static_cast<float> (getHeight());

    d.visit -= dt;
    d.sinceTurn += dt;
    const bool staying = interested && d.visit > 0.0f;

    // A curious dolphin swims a little past the music, then turns back for another look. One that is leaving
    // just keeps going the way it is facing.
    if (staying && d.sinceTurn > 2.0f && (d.position.x - music.x) * d.side > d.reach)
    {
        d.side = -d.side;
        d.sinceTurn = 0.0f;
    }

    d.turn += juce::jlimit (-dt * 1.7f, dt * 1.7f, d.side - d.turn);

    const float speed = kCruise * (staying ? 1.0f + 0.35f * delight : 1.25f);
    const float bob = 12.0f * std::sin (d.stroke * 0.21f);
    const float wantedY = juce::jlimit (kEdgeMargin, juce::jmax (kEdgeMargin, height - kEdgeMargin),
                                        (staying ? music.y + d.depthOffset : d.position.y) + bob);
    const float wantedClimb = juce::jlimit (-0.4f * speed, 0.4f * speed, (wantedY - d.position.y) * 0.6f);
    d.climb += (wantedClimb - d.climb) * (1.0f - std::exp (-dt / 0.6f));

    d.position += juce::Point<float> (speed * std::sin (d.turn * kPi * 0.5f), d.climb) * dt;
    d.stroke = std::fmod (d.stroke + dt * (staying ? 4.2f + 2.0f * delight : 5.0f), 200.0f * kPi);

    const bool outside = d.position.x < -d.length || d.position.x > width + d.length;
    if (outside && (d.position.x > width * 0.5f) == (d.side > 0.0f))
        d.alive = false;
}

void DolphinPod::paint (juce::Graphics& g)
{
    for (const auto& d : dolphins)
        if (d.alive)
            paintDolphin (g, d);
}

void DolphinPod::paintDolphin (juce::Graphics& g, const Dolphin& d)
{
    // Drawn one unit long, nose at +0.5 and tail at -0.5, facing right. Dolphins swim by flexing up and down,
    // so a wave travels back along the body and grows towards the tail, while the head stays nearly still.
    const auto bent = [&d] (float x, float y) -> juce::Point<float>
    {
        const float back = juce::jmax (0.0f, 0.25f - x) / 0.75f;
        return { x, y + 0.075f * back * back * std::sin (d.stroke + 2.4f * x) - 0.006f * std::sin (d.stroke) };
    };

    const juce::Point<float> outline[] = {
        bent (0.50f, 0.045f), bent (0.43f, 0.005f), bent (0.385f, -0.055f), bent (0.31f, -0.125f), bent (0.17f, -0.165f),
        bent (0.0f, -0.155f), bent (-0.18f, -0.105f), bent (-0.33f, -0.05f), bent (-0.45f, -0.022f),
        bent (-0.45f, 0.022f), bent (-0.30f, 0.06f), bent (-0.12f, 0.115f), bent (0.08f, 0.145f), bent (0.25f, 0.135f),
        bent (0.36f, 0.10f), bent (0.44f, 0.078f)
    };
    const juce::Point<float> bellyOutline[] = {
        bent (0.475f, 0.058f), bent (0.36f, 0.06f), bent (0.22f, 0.055f), bent (0.05f, 0.075f), bent (-0.14f, 0.075f),
        bent (-0.30f, 0.05f), bent (-0.12f, 0.108f), bent (0.08f, 0.137f), bent (0.25f, 0.127f), bent (0.36f, 0.093f)
    };

    juce::Path body = smoothClosed (outline);

    juce::Path dorsal;
    dorsal.startNewSubPath (bent (0.08f, -0.14f));
    dorsal.quadraticTo (bent (0.0f, -0.24f), bent (-0.11f, -0.265f));
    dorsal.quadraticTo (bent (-0.065f, -0.19f), bent (-0.10f, -0.11f));
    dorsal.closeSubPath();

    juce::Path fluke;
    fluke.startNewSubPath (bent (-0.42f, 0.0f));
    fluke.quadraticTo (bent (-0.47f, -0.09f), bent (-0.59f, -0.11f));
    fluke.quadraticTo (bent (-0.55f, -0.04f), bent (-0.525f, 0.0f));
    fluke.quadraticTo (bent (-0.55f, 0.04f), bent (-0.58f, 0.10f));
    fluke.quadraticTo (bent (-0.47f, 0.08f), bent (-0.42f, 0.0f));
    fluke.closeSubPath();

    juce::Path flipper;
    flipper.startNewSubPath (bent (0.21f, 0.085f));
    flipper.quadraticTo (bent (0.14f, 0.20f), bent (0.02f, 0.235f));
    flipper.quadraticTo (bent (0.06f, 0.15f), bent (0.09f, 0.085f));
    flipper.closeSubPath();

    juce::Path smile;
    smile.startNewSubPath (bent (0.47f, 0.05f));
    smile.quadraticTo (bent (0.39f, 0.065f), bent (0.345f, 0.03f));

    // While turning it is seen nose-on. It never gets thinner than its own girth.
    const float yaw = std::sin (d.turn * kPi * 0.5f);
    const float foreshortening = std::copysign (juce::jmax (0.3f, std::abs (yaw)), yaw);
    const auto place = juce::AffineTransform::scale (d.length)
                           .rotated (std::atan2 (d.climb, kCruise))
                           .scaled (foreshortening, 1.0f)
                           .translated (d.position);

    const auto skin = palette::mist.interpolatedWith (palette::lagoon, 0.35f);
    const auto finSkin = skin.interpolatedWith (palette::lagoon, 0.3f);

    // One see-through layer for the whole animal, so overlapping fins don't show through each other.
    const juce::Graphics::ScopedSaveState state (g);
    const auto bounds = juce::Rectangle<float> (d.length * 1.5f, d.length * 1.2f).withCentre (d.position).getSmallestIntegerContainer();
    if (! g.reduceClipRegion (bounds))
        return;

    g.beginTransparencyLayer (0.8f);

    g.addTransform (place);
    g.setColour (finSkin);
    g.fillPath (dorsal);
    g.fillPath (fluke);

    g.setGradientFill (juce::ColourGradient::vertical (skin.interpolatedWith (palette::aqua, 0.25f), -0.17f, skin, 0.12f));
    g.fillPath (body);
    g.setColour (palette::pearl.withAlpha (0.75f));
    g.fillPath (smoothClosed (bellyOutline));

    g.setColour (finSkin);
    g.fillPath (flipper);

    const auto dot = [&g, &bent] (float x, float y, float size, juce::Colour colour)
    {
        g.setColour (colour);
        g.fillEllipse (juce::Rectangle<float> (size, size).withCentre (bent (x, y)));
    };
    dot (0.285f, 0.035f, 0.06f, palette::coral.withAlpha (0.55f));
    dot (0.315f, -0.022f, 0.05f, palette::abyss);
    dot (0.323f, -0.032f, 0.019f, palette::pearl);

    g.setColour (palette::abyss.withAlpha (0.6f));
    g.strokePath (smile, juce::PathStrokeType (0.013f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    g.endTransparencyLayer();
}
} // namespace zither::ui
