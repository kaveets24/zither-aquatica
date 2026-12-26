#pragma once

#include "XoneK3Hub.h"
#include "XoneK3Map.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <atomic>
#include <functional>
#include <optional>
#include <vector>

namespace zither
{
/**
    What the Xone:K3 does to one instance: encoders move the controls of the current page, LAYER turns the page,
    and the buttons play strings. The page lives here rather than in the editor, so it works with the window closed.

    Message thread only, except for receive() and getButtonOffset().
*/
class XoneK3Surface final : private juce::AsyncUpdater,
                            private juce::Timer
{
public:
    /** buttonPressed (button, isDown) is called on the MIDI thread, so playing doesn't wait for the UI. */
    XoneK3Surface (juce::AudioProcessorValueTreeState&, std::function<void (int, bool)> buttonPressed);
    ~XoneK3Surface() override;

    /** Switches the K3 on or off for this instance. */
    void setEnabled (bool);
    bool isEnabled() const noexcept { return hub.has_value(); }

    /** Makes this the instance the K3 controls, if it is switched on. */
    void claim();
    /** The K3 is connected and controlling this instance. */
    bool isLive() const;

    int getPage() const noexcept { return page; }
    void setPage (int);
    /** 0 for the first four controls of the page, 1 for the next four while SHIFT is held. */
    int getBank() const noexcept { return shiftHeld ? 1 : 0; }

    /** How far the player has slid the buttons along the strings, from the middle. Any thread. */
    int getButtonOffset() const noexcept { return buttonOffset.load (std::memory_order_relaxed); }

    /** Any thread but the audio thread. Everything but the buttons is applied later, on the message thread. */
    void receive (const XoneK3Event&, double timeSeconds);
    /** Applies what has been received so far, without waiting for the message loop. */
    void flush() { handleUpdateNowIfNeeded(); }

private:
    struct TimedEvent
    {
        XoneK3Event event;
        double time;
    };

    struct LastTurn
    {
        double time = -1.0;
        int direction = 0;
    };

    /** A knob being turned. Hosts need to know when it starts and stops, to record automation properly. */
    struct Gesture
    {
        juce::RangedAudioParameter* parameter;
        juce::uint32 lastMoved;
    };

    void handleAsyncUpdate() override;
    void timerCallback() override;

    void apply (const TimedEvent&);
    void turn (int encoder, int clicks, double time);
    void push (int encoder);
    void slideButtons (int strings);
    juce::RangedAudioParameter* parameterFor (int encoder) const;
    void setValue (juce::RangedAudioParameter&, float normalised);
    void endGestures (juce::uint32 idleMs);

    juce::AudioProcessorValueTreeState& parameters;
    std::function<void (int, bool)> onButton;
    std::optional<juce::SharedResourcePointer<XoneK3Hub>> hub; // held only while switched on

    juce::CriticalSection queueLock;
    std::vector<TimedEvent> queue;

    int page = 0;
    bool shiftHeld = false;
    std::atomic<int> buttonOffset { 0 };
    std::array<LastTurn, xoneK3::kNumEncoders> lastTurns {};
    std::vector<Gesture> gestures;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (XoneK3Surface)
};
} // namespace zither
