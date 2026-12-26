#include "XoneK3Hub.h"
#include "XoneK3Surface.h"

#include <algorithm>

namespace zither
{
XoneK3Hub::XoneK3Hub()
{
    deviceListConnection = juce::MidiDeviceListConnection::make ([this] { refreshDevice(); });
    refreshDevice();
}

XoneK3Hub::~XoneK3Hub()
{
    deviceListConnection.reset();
    input.reset();
}

bool XoneK3Hub::isXoneK3 (const juce::String& portName)
{
    // Tolerates "XONE:K3", "Xone K3" and prefixes or suffixes added by the system.
    return portName.retainCharacters ("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789").containsIgnoreCase ("xonek3");
}

void XoneK3Hub::add (XoneK3Surface& surface)
{
    {
        const juce::ScopedLock scope (lock);
        if (std::find (surfaces.begin(), surfaces.end(), &surface) == surfaces.end())
            surfaces.push_back (&surface);
    }
    claim (surface);
    updatePort();
}

void XoneK3Hub::remove (XoneK3Surface& surface)
{
    {
        const juce::ScopedLock scope (lock);
        surfaces.erase (std::remove (surfaces.begin(), surfaces.end(), &surface), surfaces.end());
    }
    updatePort();
}

void XoneK3Hub::claim (XoneK3Surface& surface)
{
    const juce::ScopedLock scope (lock);
    if (const auto found = std::find (surfaces.begin(), surfaces.end(), &surface); found != surfaces.end())
        std::rotate (found, found + 1, surfaces.end());
}

void XoneK3Hub::refreshDevice()
{
    juce::String found;
    for (const auto& device : juce::MidiInput::getAvailableDevices())
    {
        if (! isXoneK3 (device.name))
            continue;
        // Stay with the current one if a second K3 is plugged in.
        if (found.isEmpty() || device.identifier == deviceId)
            found = device.identifier;
    }

    if (found != deviceId)
    {
        input.reset();
        deviceId = found;
    }
    updatePort();
}

void XoneK3Hub::updatePort()
{
    // Hold the port only while an instance wants it, so other programs can have it the rest of the time.
    if (surfaces.empty() || deviceId.isEmpty())
    {
        input.reset();
    }
    else if (input == nullptr)
    {
        input = juce::MidiInput::openDevice (deviceId, this);
        if (input != nullptr)
            input->start();
    }
}

void XoneK3Hub::handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage& message)
{
    if (message.getRawDataSize() != 3)
        return;

    const auto* bytes = message.getRawData();
    const auto event = xoneK3::decode (bytes[0], bytes[1], bytes[2]);
    if (! event)
        return;

    const juce::ScopedLock scope (lock);
    if (! surfaces.empty())
        surfaces.back()->receive (*event, message.getTimeStamp());
}
} // namespace zither
