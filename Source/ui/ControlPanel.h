#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <vector>

namespace zither::ui
{
/**
    One frosted-glass panel with paged controls (see ControlPages.h),
    so only a handful of controls show at a time.
*/
class ControlPanel final : public juce::Component
{
public:
    explicit ControlPanel (juce::AudioProcessorValueTreeState&);
    ~ControlPanel() override;

    void showPage (int index);
    /** The player clicked a tab. Not called by showPage(). */
    std::function<void (int)> onPageChosen;

    /** Marks the four controls a hardware controller is on (0 or 1), or none if negative. */
    void setMarkedBank (int bank);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    class Tab;
    class Page;

    std::vector<std::unique_ptr<Tab>> tabs;
    std::vector<std::unique_ptr<Page>> pages;
    int currentPage = -1;
};
} // namespace zither::ui
