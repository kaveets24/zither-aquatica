#pragma once

#include <juce_audio_devices/juce_audio_devices.h>

#include <memory>
#include <vector>

namespace zither
{
class XoneK3Surface;

/**
    The one connection to a Xone:K3, shared by every instance in the process (hold it with a
    juce::SharedResourcePointer). It listens to the port itself rather than through the host: the K3's notes and
    controllers overlap ordinary playing, and hosts may merge the MIDI channels that would tell them apart.

    Of the instances that have the K3 switched on, only the active one hears it. That is the last one claimed.

    Message thread only, except for the MIDI callback. The lock is never taken by the audio thread.
*/
class XoneK3Hub final : private juce::MidiInputCallback
{
public:
    XoneK3Hub();
    ~XoneK3Hub() override;

    void add (XoneK3Surface&);    // also claims
    void remove (XoneK3Surface&); // hands over to the most recent of the rest
    void claim (XoneK3Surface&);  // does nothing for a surface that hasn't been added

    bool isActive (const XoneK3Surface& surface) const noexcept { return ! surfaces.empty() && surfaces.back() == &surface; }

    /** A K3 is plugged in. */
    bool isPresent() const noexcept { return deviceId.isNotEmpty(); }
    /** Its port is open. False while nobody wants it, or if another program holds it (on Windows, ports are exclusive). */
    bool isOpen() const noexcept { return input != nullptr; }

    static bool isXoneK3 (const juce::String& portName);

private:
    void handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage&) override;
    void refreshDevice();
    void updatePort();

    juce::CriticalSection lock;            // guards writes to surfaces against the MIDI thread
    std::vector<XoneK3Surface*> surfaces;  // most recently claimed last
    juce::String deviceId;
    std::unique_ptr<juce::MidiInput> input;
    juce::MidiDeviceListConnection deviceListConnection;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (XoneK3Hub)
};
} // namespace zither
