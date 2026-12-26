#pragma once

#include <cstdint>
#include <optional>

namespace zither
{
/** Something the player did on an Allen & Heath Xone:K3. */
struct XoneK3Event
{
    enum class Type
    {
        turn,   // index: encoder, value: clicks, clockwise positive
        push,   // index: encoder, value: 1 pressed, 0 released
        layer,  // value: 1 pressed, 0 released
        shift,  // value: 1 pressed, 0 released
        button  // index: 0 at the bottom left, rightwards then upwards; value: 1 pressed, 0 released
    };

    Type type;
    int index;
    int value;

    bool operator== (const XoneK3Event&) const = default;
};

/**
    The Xone:K3's factory MIDI map.

    With Latching Layers on, the K3 sends different numbers for the same control on each of its three layers.
    They all decode to the same event, because the instrument keeps its own pages: it plays the same whichever
    way the K3 is set up. The channel is ignored too, since players can change it on the hardware.
*/
namespace xoneK3
{
    inline constexpr int kNumTopEncoders = 4;
    inline constexpr int kBottomLeftEncoder = 4;
    inline constexpr int kBottomRightEncoder = 5;
    inline constexpr int kNumEncoders = 6;
    inline constexpr int kNumButtons = 16;

    /** Decodes a three-byte MIDI message, or returns nothing if it isn't one of the controls we use. */
    std::optional<XoneK3Event> decode (uint8_t status, uint8_t data1, uint8_t data2) noexcept;

    /** The K3 reports single clicks however fast it is turned, so a quick spin is recognised by its timing. */
    int spinMultiplier (double secondsSinceLastClick) noexcept;

    /** The string under the bottom-left button. An offset of 0 centres the buttons on the bank. */
    int firstButtonString (int numStrings, int offset) noexcept;
} // namespace xoneK3
} // namespace zither
