#pragma once

#include <vector>

namespace zither::ui
{
enum class ControlKind { knob, choice, toggle };

struct ControlSpec
{
    ControlKind kind;
    const char* id;
    const char* name;
};

/** Controls come in banks of four, to match a hardware controller's row of four encoders. */
inline constexpr int kControlsPerBank = 4;

struct PageSpec
{
    const char* title; // UTF-8
    std::vector<ControlSpec> controls;
    int groupBreak = 0; // leaves a gap before this control, or nowhere if 0
};

/** The pages of controls, shared by the on-screen panel and the Xone:K3 so the two always agree. */
const std::vector<PageSpec>& controlPages();
} // namespace zither::ui
