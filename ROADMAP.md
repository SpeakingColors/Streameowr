# Roadmap

## Done (0.1)
- Interface: mixer, effects view, routing view, pads, master, scenes, themes, MIDI learn, video side.
- Browser sound engine with test sounds, so every control can be heard.

## Next: native app (JUCE, C++)
1. Pure C++ core with tests (started in `native/`: fader law, routing, curves, action runner). Still to add: scenes, MIDI map, pad player.
2. Effects DSP, smooth and click free (parameter glides, oversampled clipper, look-ahead limiter, real pitch shifter).
3. Audio devices: any sound card, inputs and outputs added or removed freely (WASAPI and ASIO, CoreAudio, PipeWire and JACK).
4. Virtual outputs that other apps can pick as inputs:
   - Linux: PipeWire virtual devices, created by the app itself.
   - macOS: a loopback driver is needed. BlackHole is GPL-3.0; our AGPL app cannot simply bundle it without checking licence fit first.
   - Windows: needs a signed virtual audio driver. Options under study: VB-CABLE (donationware, one free cable, more cables by donation), or our own driver with free open source signing.
5. Per-app capture (browser, game, Discord as separate inputs): Windows process loopback, PipeWire streams, macOS audio taps.
6. Editor ported natively from `ui/Streameowr.html`, same layout and look.
7. Installers with icons and uninstallers, offline, one zip per release with the PDF manual.

## Later: picture desk
- Real capture of game, screen, webcam and phone camera.
- Program picture out as a virtual camera for OBS, Streamlabs, Discord and others.
- Recording with separate audio tracks, then streaming straight to Twitch and others.

## Also planned
- Signed updates through GitHub Releases: see docs/UPDATES.md.
- How it compares with OBS and Streamlabs, and the three stages: see docs/COMPARISON.md.
- Manual: docs/MANUAL.md (the PDF with pictures is built for the first installer release).
- Free effect order, cut and paste in the pad sound editor, actions on output channels.
