#include "control/XoneK3Map.h"

#include <catch2/catch_test_macros.hpp>

using namespace zither;
using Type = XoneK3Event::Type;

namespace
{
constexpr uint8_t kCc = 0xbe, kNoteOn = 0x9e, kNoteOff = 0x8e; // channel 15, the K3's default

std::optional<XoneK3Event> send (uint8_t status, int number, int value)
{
    return xoneK3::decode (status, static_cast<uint8_t> (number), static_cast<uint8_t> (value));
}

void requireSwitch (int note, Type type, int index)
{
    INFO ("note " << note);
    REQUIRE (send (kNoteOn, note, 127) == XoneK3Event { type, index, 1 });
    REQUIRE (send (kNoteOff, note, 0) == XoneK3Event { type, index, 0 });
    REQUIRE (send (kNoteOn, note, 0) == XoneK3Event { type, index, 0 });
}
} // namespace

TEST_CASE ("K3 encoders decode the same on every hardware layer", "[k3]")
{
    const int top[] = { 0, 22, 44 }, topPush[] = { 52, 88, 124 };
    const int bottom[] = { 20, 42, 68 }, bottomPush[] = { 13, 17, 21 };

    for (int layer = 0; layer < 3; ++layer)
    {
        for (int i = 0; i < 4; ++i)
        {
            REQUIRE (send (kCc, top[layer] + i, 1) == XoneK3Event { Type::turn, i, 1 });
            REQUIRE (send (kCc, top[layer] + i, 127) == XoneK3Event { Type::turn, i, -1 });
            requireSwitch (topPush[layer] + i, Type::push, i);
        }
        for (int i = 0; i < 2; ++i)
        {
            REQUIRE (send (kCc, bottom[layer] + i, 1) == XoneK3Event { Type::turn, 4 + i, 1 });
            REQUIRE (send (kCc, bottom[layer] + i, 127) == XoneK3Event { Type::turn, 4 + i, -1 });
            requireSwitch (bottomPush[layer] + i, Type::push, 4 + i);
        }
    }
}

TEST_CASE ("K3 turns are two's complement", "[k3]")
{
    REQUIRE (send (kCc, 0, 5)->value == 5);
    REQUIRE (send (kCc, 0, 63)->value == 63);
    REQUIRE (send (kCc, 0, 64)->value == -64);
    REQUIRE (send (kCc, 0, 123)->value == -5);
    REQUIRE_FALSE (send (kCc, 0, 0).has_value());
}

TEST_CASE ("K3 layer, shift and buttons decode the same on every hardware layer", "[k3]")
{
    for (int layer = 0; layer < 3; ++layer)
    {
        requireSwitch (12 + 4 * layer, Type::layer, 0);
        requireSwitch (15 + 4 * layer, Type::shift, 0);

        // Row by row from the bottom left.
        const int rows[] = { 24, 28, 32, 36 };
        for (int row = 0; row < 4; ++row)
            for (int column = 0; column < 4; ++column)
                requireSwitch (rows[row] + column + 36 * layer, Type::button, row * 4 + column);
    }
}

TEST_CASE ("Other K3 controls and messages are ignored", "[k3]")
{
    for (const int potOrFader : { 4, 15, 16, 19, 26, 41, 48, 63, 64, 70, 127 })
        REQUIRE_FALSE (send (kCc, potOrFader, 1).has_value());
    for (const int potSwitch : { 0, 11, 40, 51, 76, 87, 112, 123 })
        REQUIRE_FALSE (send (kNoteOn, potSwitch, 127).has_value());

    REQUIRE_FALSE (send (0xee, 0, 1).has_value()); // pitch bend
    REQUIRE_FALSE (send (0xf8, 0, 1).has_value()); // clock

    // Any channel will do: players can change it on the hardware.
    REQUIRE (send (0xb0, 0, 1).has_value());
}

TEST_CASE ("A quick spin moves further", "[k3]")
{
    REQUIRE (xoneK3::spinMultiplier (0.5) == 1);
    REQUIRE (xoneK3::spinMultiplier (0.04) == 2);
    REQUIRE (xoneK3::spinMultiplier (0.01) == 4);
}

TEST_CASE ("K3 buttons stay on the bank", "[k3]")
{
    REQUIRE (xoneK3::firstButtonString (36, 0) == 10);
    REQUIRE (xoneK3::firstButtonString (36, 100) == 20);
    REQUIRE (xoneK3::firstButtonString (36, -100) == 0);
    REQUIRE (xoneK3::firstButtonString (12, 0) == 0);
    REQUIRE (xoneK3::firstButtonString (12, 3) == 0);
}
