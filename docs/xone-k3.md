# Playing Zither with a Xone:K3

Zither works with the Allen & Heath Xone:K3 without any MIDI mapping. Plug the K3 in, open Zither, and switch on **k3**
at the top right. The switch appears when a K3 is connected, and is saved with your session.

## Controls

| K3 control | Does |
|---|---|
| **LAYER** | Next page: tune · strike → string → strum → space → back to the start |
| **Top 4 encoders** | The first four controls on the page |
| **SHIFT** + top encoders | The next four |
| Push a top encoder | Resets its control (strum: switches it on or off) |
| **Bottom-left encoder** | Output level, on every page. Push to reset |
| **Bottom-right encoder** | Slides the buttons along the strings. Push to centre them again |
| **4 × 4 buttons** | Strum 16 neighbouring strings, lowest at the bottom left |

| Page | Encoders 1–4 | With SHIFT |
|---|---|---|
| tune · strike | root, mode, strings, octave | strike, hardness, position |
| string | decay, brightness, stiffness, damping | |
| strum | strum, speed, span, direction | humanize |
| space | phaser, drift, echo, feedback | echo mix, depth, reverb, output |

A thin aqua line in Zither's window marks the four controls the encoders are on. Turn slowly for fine changes and
quickly for big ones. The buttons follow the strum and release damping settings, like keys do.

The pots, their switches and the faders do nothing yet.

## Setting up

Zither listens to the K3 directly, so nothing else should be sending it to Zither as well:

- **Ableton Live:** in Settings → Link, Tempo & MIDI, turn **Track** and **Remote** off for the K3's input, and don't
  select a K3 control surface script. Otherwise its buttons also play as notes, or its encoders move Live too.
- **Other hosts:** don't route the K3 to Zither's track.
- **Standalone app:** leave the K3 unticked in the audio/MIDI settings.

On the K3 itself:

- Use the factory map, or a map that keeps its note and controller numbers. Any MIDI channel works.
- Latching Layers can be on or off. If it's on, the LAYER button's colour cycles through three layers while Zither steps
  through four pages, so go by the screen, not the colour.

## More than one Zither

The K3 controls one instance at a time: whichever window you opened or clicked in last, out of those with **k3** switched on.
Some hosts run plugins in separate processes. There, every instance with **k3** on may respond, so switch it on in one only.

## If it doesn't respond

- **The switch says "k3 unplugged":** Zither can't see a K3. Check the cable, and that the K3 is connected over USB.
- **The switch says "k3 in use":** another program is holding the K3. On Windows only one program can use a MIDI
  device at a time, so close the other one, then switch **k3** off and on.
- **There's no aqua line:** another Zither instance has the K3. Click in this window to take over.
