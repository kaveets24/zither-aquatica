#include "Parameters.h"
#include "PluginProcessor.h"
#include "ui/ControlPages.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <array>
#include <vector>

using Catch::Matchers::WithinAbs;
using zither::XoneK3Event;
using Type = XoneK3Event::Type;
namespace param = zither::param;

namespace
{
/** An instance with a pretend K3: events go straight to its surface, so no hardware is needed. */
struct Player
{
    Player()
    {
        processor.setPlayConfigDetails (0, 2, 48000.0, 512);
        processor.prepareToPlay (48000.0, 512);
    }

    void send (Type type, int index, int value)
    {
        time += 1.0; // slow, deliberate clicks
        processor.getXoneK3().receive ({ type, index, value }, time);
        processor.getXoneK3().flush();
    }

    void turn (int encoder, int clicks) { send (Type::turn, encoder, clicks); }
    void push (int encoder) { send (Type::push, encoder, 1); send (Type::push, encoder, 0); }
    void layer() { send (Type::layer, 0, 1); send (Type::layer, 0, 0); }
    void shift (bool held) { send (Type::shift, 0, held ? 1 : 0); }

    float get (const char* id) { return processor.getParameters().getRawParameterValue (id)->load(); }
    float getNormalised (const char* id) { return processor.getParameters().getParameter (id)->getValue(); }
    void set (const char* id, float value)
    {
        auto* p = processor.getParameters().getParameter (id);
        p->setValueNotifyingHost (p->convertTo0to1 (value));
    }

    void render()
    {
        juce::AudioBuffer<float> buffer (2, 512);
        juce::MidiBuffer midi;
        processor.processBlock (buffer, midi);
    }

    /** The one string struck by pressing a button, or -1 if none was. */
    int stringUnder (int button)
    {
        render(); // picks up parameter changes
        std::array<uint32_t, zither::Tuning::kMaxStrings> before {};
        for (int i = 0; i < zither::Tuning::kMaxStrings; ++i)
            before[static_cast<size_t> (i)] = processor.getStrikeCount (i);

        processor.getXoneK3().receive ({ Type::button, button, 1 }, time);
        processor.getXoneK3().receive ({ Type::button, button, 0 }, time);
        render();

        int struck = -1;
        for (int i = 0; i < zither::Tuning::kMaxStrings; ++i)
            if (processor.getStrikeCount (i) != before[static_cast<size_t> (i)])
            {
                REQUIRE (struck == -1);
                struck = i;
            }
        return struck;
    }

    juce::ScopedJuceInitialiser_GUI juceInit;
    ZitherAudioProcessor processor;
    double time = 0.0;
};
} // namespace

TEST_CASE ("Every control page fits the K3's two banks and names real parameters", "[k3]")
{
    Player player;
    REQUIRE (zither::ui::controlPages().size() == 4);

    juce::StringArray ids;
    for (const auto& page : zither::ui::controlPages())
    {
        REQUIRE (page.controls.size() <= 2 * zither::ui::kControlsPerBank);
        for (const auto& control : page.controls)
        {
            REQUIRE (player.processor.getParameters().getParameter (control.id) != nullptr);
            ids.addIfNotAlreadyThere (control.id);
        }
    }
    REQUIRE (ids.size() == player.processor.getParameters().processor.getParameters().size());
}

TEST_CASE ("LAYER steps through the pages and wraps", "[k3]")
{
    Player player;
    for (const int expected : { 1, 2, 3, 0, 1 })
    {
        player.layer();
        REQUIRE (player.processor.getXoneK3().getPage() == expected);
    }
}

TEST_CASE ("Encoders move the controls on the page, and SHIFT reaches the second four", "[k3]")
{
    Player player;
    player.turn (0, 1);
    REQUIRE (static_cast<int> (player.get (param::root)) == 1);
    player.turn (2, -1);
    REQUIRE (static_cast<int> (player.get (param::numStrings)) == 29);

    const float hardness = player.get (param::hardness);
    player.shift (true);
    player.turn (1, 1);
    REQUIRE_THAT (player.get (param::hardness), WithinAbs (hardness + 0.01, 1.0e-4));
    player.shift (false);
    player.turn (1, 1);
    REQUIRE (static_cast<int> (player.get (param::mode)) == 1);
    REQUIRE_THAT (player.get (param::hardness), WithinAbs (hardness + 0.01, 1.0e-4));

    player.layer(); // string
    const float decay = player.getNormalised (param::decay);
    player.turn (0, 1);
    REQUIRE_THAT (player.getNormalised (param::decay), WithinAbs (decay + 0.01, 1.0e-4));
}

TEST_CASE ("Encoders with no control do nothing", "[k3]")
{
    Player player;
    player.layer(); // string has four controls, so nothing under SHIFT
    player.shift (true);

    std::vector<float> before;
    for (auto* p : player.processor.getParameters().processor.getParameters())
        before.push_back (p->getValue());
    for (int encoder = 0; encoder < 4; ++encoder)
    {
        player.turn (encoder, 1);
        player.push (encoder);
    }
    size_t i = 0;
    for (auto* p : player.processor.getParameters().processor.getParameters())
        REQUIRE (juce::exactlyEqual (p->getValue(), before[i++]));
}

TEST_CASE ("Values stop at both ends", "[k3]")
{
    Player player;
    for (int i = 0; i < 20; ++i)
        player.turn (0, 1);
    REQUIRE (static_cast<int> (player.get (param::root)) == 11);
    for (int i = 0; i < 20; ++i)
        player.turn (0, -1);
    REQUIRE (static_cast<int> (player.get (param::root)) == 0);

    for (int i = 0; i < 4; ++i)
        player.turn (4, 63);
    REQUIRE_THAT (player.get (param::output), WithinAbs (6.0, 1.0e-3));
    for (int i = 0; i < 4; ++i)
        player.turn (4, -63);
    REQUIRE_THAT (player.get (param::output), WithinAbs (-36.0, 1.0e-3));
}

TEST_CASE ("A quick spin moves continuous values further, but lists still go one at a time", "[k3]")
{
    Player player;
    auto& k3 = player.processor.getXoneK3();
    const float output = player.getNormalised (param::output);

    for (const int encoder : { 4, 0 })
    {
        k3.receive ({ Type::turn, encoder, -1 }, 10.0); // turning back never counts as a spin
        k3.receive ({ Type::turn, encoder, 1 }, 10.01);
        k3.receive ({ Type::turn, encoder, 1 }, 10.02);
    }
    k3.flush();

    REQUIRE_THAT (player.getNormalised (param::output), WithinAbs (output + 0.04, 1.0e-4));
    REQUIRE (static_cast<int> (player.get (param::root)) == 2);
}

TEST_CASE ("Pushing an encoder resets its control, or flips a switch", "[k3]")
{
    Player player;
    player.set (param::output, 3.0f);
    player.push (4);
    REQUIRE_THAT (player.get (param::output), WithinAbs (-6.0, 1.0e-3));

    player.layer();
    player.layer(); // strum
    player.push (0);
    REQUIRE (player.get (param::strum) < 0.5f);
    player.push (0);
    REQUIRE (player.get (param::strum) > 0.5f);
}

TEST_CASE ("Turning an encoder is one gesture for the host", "[k3]")
{
    struct Listener final : juce::AudioProcessorParameter::Listener
    {
        void parameterValueChanged (int, float) override {}
        void parameterGestureChanged (int, bool starting) override { ++(starting ? begun : ended); }
        int begun = 0, ended = 0;
    } listener;

    Player player;
    auto* output = player.processor.getParameters().getParameter (param::output);
    output->addListener (&listener);
    player.processor.getXoneK3().setEnabled (true);
    for (int i = 0; i < 5; ++i)
        player.turn (4, 1);
    REQUIRE (listener.begun == 1);
    REQUIRE (listener.ended == 0);

    player.processor.getXoneK3().setEnabled (false); // must not leave the host recording
    REQUIRE (listener.ended == 1);
    output->removeListener (&listener);
}

TEST_CASE ("Buttons play neighbouring strings", "[k3]")
{
    Player player;
    player.set (param::strum, 0.0f);

    player.set (param::numStrings, 36.0f);
    REQUIRE (player.stringUnder (0) == 10);
    REQUIRE (player.stringUnder (15) == 25);

    // The offset stops at the end of the bank, so turning back responds at once.
    for (int i = 0; i < 30; ++i)
        player.turn (5, 1);
    REQUIRE (player.stringUnder (15) == 35);
    player.turn (5, -1);
    REQUIRE (player.stringUnder (15) == 34);
    player.push (5);
    REQUIRE (player.stringUnder (0) == 10);

    // Fewer strings than buttons: the top row is silent.
    player.set (param::numStrings, 12.0f);
    REQUIRE (player.stringUnder (0) == 0);
    REQUIRE (player.stringUnder (11) == 11);
    REQUIRE (player.stringUnder (12) == -1);
}

TEST_CASE ("The K3 switch is saved with the session, and is off in older ones", "[k3][state]")
{
    Player player;
    juce::MemoryBlock without, with;
    player.processor.getStateInformation (without);
    REQUIRE_FALSE (player.processor.getXoneK3().isEnabled());
    player.processor.setXoneK3Enabled (true);
    player.processor.getStateInformation (with);

    const auto property = [] (ZitherAudioProcessor& p) {
        return static_cast<bool> (p.getParameters().state.getProperty (ZitherAudioProcessor::xoneK3Property, false));
    };

    ZitherAudioProcessor restored;
    restored.setStateInformation (with.getData(), static_cast<int> (with.getSize()));
    REQUIRE (property (restored));
    restored.setStateInformation (without.getData(), static_cast<int> (without.getSize()));
    REQUIRE_FALSE (property (restored));
}

TEST_CASE ("The K3 follows the last instance claimed", "[k3]")
{
    juce::ScopedJuceInitialiser_GUI juceInit;
    juce::SharedResourcePointer<zither::XoneK3Hub> hub;
    ZitherAudioProcessor first, second, off;
    {
        ZitherAudioProcessor third;
        for (auto* p : { &first, &second, &third })
            p->setXoneK3Enabled (true);
        REQUIRE (hub->isActive (third.getXoneK3()));

        first.getXoneK3().claim();
        off.getXoneK3().claim(); // switched off, so it can't take over
        REQUIRE (hub->isActive (first.getXoneK3()));
        third.getXoneK3().claim();
    }
    REQUIRE (hub->isActive (first.getXoneK3())); // the third has closed

    first.setXoneK3Enabled (false);
    REQUIRE (hub->isActive (second.getXoneK3()));
}

TEST_CASE ("K3 port names are recognised", "[k3]")
{
    for (const auto* name : { "XONE:K3", "Xone K3", "XONE:K3 MIDI", "Allen & Heath Xone_K3 2" })
        REQUIRE (zither::XoneK3Hub::isXoneK3 (name));
    for (const auto* name : { "XONE:K2", "Xone:96", "Launchkey MK3", "" })
        REQUIRE_FALSE (zither::XoneK3Hub::isXoneK3 (name));
}
