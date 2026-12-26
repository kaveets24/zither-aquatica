#include "XoneK3Map.h"

#include <algorithm>

namespace zither::xoneK3
{
namespace
{
    std::optional<XoneK3Event> decodeTurn (int controller, int value) noexcept
    {
        // Two's complement in seven bits: 1 is a click clockwise, 127 a click back.
        const int clicks = value < 64 ? value : value - 128;
        if (clicks == 0)
            return {};

        for (const int first : { 0, 22, 44 })
            if (controller >= first && controller < first + kNumTopEncoders)
                return XoneK3Event { XoneK3Event::Type::turn, controller - first, clicks };

        for (const int first : { 20, 42, 68 })
            if (controller == first || controller == first + 1)
                return XoneK3Event { XoneK3Event::Type::turn, kBottomLeftEncoder + controller - first, clicks };

        return {};
    }

    std::optional<XoneK3Event> decodeSwitch (int note, bool down) noexcept
    {
        using Type = XoneK3Event::Type;
        const int value = down ? 1 : 0;

        // The bottom strip: four notes per layer, from 12.
        if (note >= 12 && note < 24)
        {
            switch ((note - 12) % 4)
            {
                case 0:  return XoneK3Event { Type::layer, 0, value };
                case 1:  return XoneK3Event { Type::push, kBottomLeftEncoder, value };
                case 2:  return XoneK3Event { Type::push, kBottomRightEncoder, value };
                default: return XoneK3Event { Type::shift, 0, value };
            }
        }

        // Everything else: 36 notes per layer, from 24, counting up from the bottom row of buttons.
        if (note >= 24)
        {
            const int position = (note - 24) % 36;
            if (position < kNumButtons)
                return XoneK3Event { Type::button, position, value };
            if (position >= 28 && position < 28 + kNumTopEncoders)
                return XoneK3Event { Type::push, position - 28, value };
        }

        return {};
    }
} // namespace

std::optional<XoneK3Event> decode (uint8_t status, uint8_t data1, uint8_t data2) noexcept
{
    if (data1 > 127 || data2 > 127)
        return {};

    switch (status & 0xf0)
    {
        case 0xb0: return decodeTurn (data1, data2);
        case 0x90: return decodeSwitch (data1, data2 > 0);
        case 0x80: return decodeSwitch (data1, false);
        default:   return {};
    }
}

int spinMultiplier (double secondsSinceLastClick) noexcept
{
    if (secondsSinceLastClick < 0.025)
        return 4;
    return secondsSinceLastClick < 0.06 ? 2 : 1;
}

int firstButtonString (int numStrings, int offset) noexcept
{
    const int highest = std::max (0, numStrings - kNumButtons);
    return std::clamp (highest / 2 + offset, 0, highest);
}
} // namespace zither::xoneK3
