#include "XoneK3Surface.h"
#include "../Parameters.h"
#include "../ui/ControlPages.h"

#include <algorithm>

namespace zither
{
namespace
{
    constexpr float kFineStep = 0.01f; // of the knob's travel, per click
    constexpr juce::uint32 kGestureIdleMs = 500;

    static_assert (ui::kControlsPerBank == xoneK3::kNumTopEncoders);
} // namespace

XoneK3Surface::XoneK3Surface (juce::AudioProcessorValueTreeState& state, std::function<void (int, bool)> buttonPressed)
    : parameters (state), onButton (std::move (buttonPressed))
{
}

XoneK3Surface::~XoneK3Surface()
{
    setEnabled (false);
}

void XoneK3Surface::setEnabled (bool shouldBeEnabled)
{
    if (shouldBeEnabled == isEnabled())
        return;

    if (shouldBeEnabled)
    {
        hub.emplace();
        (*hub)->add (*this);
        return;
    }

    (*hub)->remove (*this);
    hub.reset();
    cancelPendingUpdate();
    {
        const juce::ScopedLock scope (queueLock);
        queue.clear();
    }
    shiftHeld = false;
    endGestures (0);
}

void XoneK3Surface::claim()
{
    if (hub && ! (*hub)->isActive (*this))
        (*hub)->claim (*this);
}

bool XoneK3Surface::isLive() const
{
    return hub && (*hub)->isOpen() && (*hub)->isActive (*this);
}

void XoneK3Surface::setPage (int newPage)
{
    page = juce::jlimit (0, static_cast<int> (ui::controlPages().size()) - 1, newPage);
}

void XoneK3Surface::receive (const XoneK3Event& event, double timeSeconds)
{
    if (event.type == XoneK3Event::Type::button)
    {
        onButton (event.index, event.value != 0);
        return;
    }

    {
        const juce::ScopedLock scope (queueLock);
        queue.push_back ({ event, timeSeconds });
    }
    triggerAsyncUpdate();
}

void XoneK3Surface::handleAsyncUpdate()
{
    std::vector<TimedEvent> events;
    {
        const juce::ScopedLock scope (queueLock);
        events.swap (queue);
    }
    for (const auto& event : events)
        apply (event);
}

void XoneK3Surface::apply (const TimedEvent& timed)
{
    const auto& event = timed.event;
    switch (event.type)
    {
        case XoneK3Event::Type::turn:
            turn (event.index, event.value, timed.time);
            break;
        case XoneK3Event::Type::push:
            if (event.value != 0)
                push (event.index);
            break;
        case XoneK3Event::Type::layer:
            if (event.value != 0)
                setPage ((page + 1) % static_cast<int> (ui::controlPages().size()));
            break;
        case XoneK3Event::Type::shift:
            shiftHeld = event.value != 0;
            break;
        case XoneK3Event::Type::button:
            break; // already played
    }
}

juce::RangedAudioParameter* XoneK3Surface::parameterFor (int encoder) const
{
    if (encoder == xoneK3::kBottomLeftEncoder)
        return parameters.getParameter (param::output);

    const auto& controls = ui::controlPages()[static_cast<size_t> (page)].controls;
    const auto index = static_cast<size_t> (getBank() * ui::kControlsPerBank + encoder);
    return index < controls.size() ? parameters.getParameter (controls[index].id) : nullptr;
}

void XoneK3Surface::turn (int encoder, int clicks, double time)
{
    auto& last = lastTurns[static_cast<size_t> (encoder)];
    const int direction = clicks > 0 ? 1 : -1;
    const int spin = last.direction == direction ? xoneK3::spinMultiplier (time - last.time) : 1;
    last = { time, direction };

    if (encoder == xoneK3::kBottomRightEncoder)
    {
        slideButtons (clicks);
        return;
    }

    auto* parameter = parameterFor (encoder);
    if (parameter == nullptr)
        return;

    // Lists and whole numbers move one step per click. Skipping entries would make them hard to land on.
    const auto& range = parameter->getNormalisableRange();
    const float target = range.interval > 0.0f
                             ? parameter->convertTo0to1 (juce::jlimit (range.start, range.end,
                                                                       parameter->convertFrom0to1 (parameter->getValue())
                                                                           + static_cast<float> (clicks) * range.interval))
                             : juce::jlimit (0.0f, 1.0f, parameter->getValue() + static_cast<float> (clicks * spin) * kFineStep);
    setValue (*parameter, target);
}

void XoneK3Surface::push (int encoder)
{
    if (encoder == xoneK3::kBottomRightEncoder)
    {
        buttonOffset.store (0, std::memory_order_relaxed);
        return;
    }

    if (auto* parameter = parameterFor (encoder))
    {
        const bool isSwitch = dynamic_cast<juce::AudioParameterBool*> (parameter) != nullptr;
        setValue (*parameter, isSwitch ? 1.0f - parameter->getValue() : parameter->getDefaultValue());
    }
}

void XoneK3Surface::slideButtons (int strings)
{
    // Keep the offset within reach, so turning back always responds at once.
    const auto value = [this] (const char* id) { return static_cast<int> (parameters.getRawParameterValue (id)->load()); };
    Tuning tuning;
    tuning.set ({ value (param::root), static_cast<Mode> (value (param::mode)), value (param::numStrings), value (param::lowestOctave) });

    const int numStrings = tuning.getNumStrings();
    const int first = xoneK3::firstButtonString (numStrings, getButtonOffset());
    const int centre = xoneK3::firstButtonString (numStrings, 0);
    const int moved = xoneK3::firstButtonString (numStrings, first - centre + strings);
    buttonOffset.store (moved - centre, std::memory_order_relaxed);
}

void XoneK3Surface::setValue (juce::RangedAudioParameter& parameter, float normalised)
{
    const auto now = juce::Time::getMillisecondCounter();
    const auto open = std::find_if (gestures.begin(), gestures.end(), [&] (const Gesture& g) { return g.parameter == &parameter; });
    if (open != gestures.end())
    {
        open->lastMoved = now;
    }
    else
    {
        parameter.beginChangeGesture();
        gestures.push_back ({ &parameter, now });
        startTimer (100);
    }

    if (! juce::approximatelyEqual (normalised, parameter.getValue()))
        parameter.setValueNotifyingHost (normalised);
}

void XoneK3Surface::endGestures (juce::uint32 idleMs)
{
    const auto now = juce::Time::getMillisecondCounter();
    for (auto gesture = gestures.begin(); gesture != gestures.end();)
    {
        if (now - gesture->lastMoved < idleMs)
        {
            ++gesture;
            continue;
        }
        gesture->parameter->endChangeGesture();
        gesture = gestures.erase (gesture);
    }

    if (gestures.empty())
        stopTimer();
}

void XoneK3Surface::timerCallback()
{
    endGestures (kGestureIdleMs);
}
} // namespace zither
