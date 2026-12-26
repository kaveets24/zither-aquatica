#include "ControlPages.h"
#include "../Parameters.h"

namespace zither::ui
{
const std::vector<PageSpec>& controlPages()
{
    using namespace zither::param;
    using Kind = ControlKind;

    // Tune fills the first bank, so strike lands whole on the second.
    static const std::vector<PageSpec> pages {
        { "tune \xc2\xb7 strike",
          { { Kind::choice, root, "root" }, { Kind::choice, mode, "mode" },
            { Kind::knob, numStrings, "strings" }, { Kind::knob, lowestOctave, "octave" },
            { Kind::choice, exciter, "strike" }, { Kind::knob, hardness, "hardness" },
            { Kind::knob, strikePos, "position" } },
          kControlsPerBank },
        { "string",
          { { Kind::knob, decay, "decay" }, { Kind::knob, brightness, "brightness" },
            { Kind::knob, inharmonicity, "stiffness" }, { Kind::knob, damping, "damping" } } },
        { "strum",
          { { Kind::toggle, strum, "strum" }, { Kind::knob, strumSpeed, "speed" },
            { Kind::knob, strumSpan, "span" }, { Kind::choice, strumDir, "direction" },
            { Kind::knob, humanize, "humanize" } } },
        { "space",
          { { Kind::knob, phaserMix, "phaser" }, { Kind::knob, phaserRate, "drift" },
            { Kind::knob, delayTime, "echo" }, { Kind::knob, delayFeedback, "feedback" },
            { Kind::knob, delayMix, "echo mix" }, { Kind::knob, reverbSize, "depth" },
            { Kind::knob, reverbMix, "reverb" }, { Kind::knob, output, "output" } } },
    };
    return pages;
}
} // namespace zither::ui
