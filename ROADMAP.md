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

## 0.6: first native build
Done: native window drawn from the exported page layout, sound engine with all 14 effects, devices and extra devices, routing, pads with sound library, actions, MIDI learn, scenes, panic button, update check (GitHub Releases, SHA-256), installers and CI.

Not done: test on real Windows and macOS hardware; screen, window and game capture; program picture, text and visual effects; virtual camera; streaming; own virtual audio driver; signed update file (Ed25519 key); code signing; animated GIF on the native display; cut and paste in the pad sound editor; detachable pads and video windows in the app; recording to files.

## 0.7: picture desk
Done: capture, second picture, text, recording with separate sound tracks, streaming, all through ffmpeg; signed updates; Linux virtual outputs.
Not done: virtual camera (Windows 11 has MFCreateVirtualCamera, needs a small media source component; macOS needs an Apple developer account); pad visual effects; more than two pictures; the page's video side still shows the older controls; own virtual audio driver for Windows and macOS (needs driver signing through Microsoft or Apple).

## 0.8
Done: Windows 11 virtual camera (native/vcam, based on VCamSample by Simon Mourier, MIT; frames through %ProgramData%\\Studio 87\\Streameowr\\camera.bin), pad visual effects through a named pipe into ffmpeg, third picture, cable helper, page video side matched.
Checked and not possible for now: bundling VB-CABLE (its page gives no redistribution terms; needs VB-Audio's agreement), the open source Virtual Audio Driver (its page says it is in beta and needs Windows test signing unless production signed).

## 0.9
Done: Windows system sound and single app capture without a driver (WASAPI process loopback through ActivateAudioInterfaceAsync, in `native/app/src/ProcWin.cpp` behind `Loopback.h`; system sound is taken with our own process tree excluded, with the classic loopback of the default device as the fallback on older Windows 10); Linux virtual camera through v4l2loopback (found with VIDIOC_QUERYCAP, fed by ffmpeg as yuv420p); macOS ffmpeg help with the Homebrew command.
Not done: all three are untested on real hardware. Per-app capture on macOS (audio taps) and Linux (PipeWire streams). Virtual camera on macOS.
Checked and not done: bundling ffmpeg in the macOS installer (the usual static builds are Intel only and state no redistribution terms).

## 0.10
Done: per-app and system sound capture on macOS and Linux, with the same choices, labels and saved names as Windows.
- macOS 14.2 and later: Core Audio process taps (`AudioHardwareCreateProcessTap` with a `CATapDescription`, stereo mixdown of the app's process objects, or a global tap that leaves out our own process) inside a private aggregate device read by an IOProc, in `native/app/src/LoopbackMac.mm`. `NSAudioCaptureUsageDescription` is in Info.plist (`PLIST_TO_MERGE`). The missing permission is found by writing the tap's description back (the check Chromium uses).
- Linux: PipeWire tools; `pw-record --target 0` plus `pw-link` of every output stream of the app (found with `pw-dump`), and `pw-record --target 0` plus links of every stream that is not ours for system sound. PulseAudio fallback with `parec --monitor-stream` and `@DEFAULT_MONITOR@`. In `native/app/src/LoopbackLinux.cpp`. Tested in a PipeWire 1.0.5 session (test tones from pw-play and paplay: app, system sound, app quitting and coming back, PulseAudio fallback).
Not done: the macOS taps are only compiled and run on the CI Mac, not tried with real sound and the permission prompt on a real Mac; Linux not tried on a real desktop. With the PulseAudio fallback, System sound cannot leave out Streameowr's own output (it says so); with PipeWire it does. Inside the Flatpak capture works (tested in CI with test tones).

Done (picture desk): graphics card encoding (NVENC, AMF, Quick Sync, VideoToolbox, VA-API, each probed once with a real test encode, x264 as the fallback); camera modes (dshow list_options, v4l2 ioctls, avfoundation) with MJPEG; chromakey and backgroundkey with crop; web pages through a headless Chrome, Edge or Chromium over the DevTools protocol (screencast with alpha, own profile, background services off); Screens drawn by the app into the layer pipe, with a full screen editor; several RTMP sites through the tee muxer with fifo and onfail=ignore; replay ring with the segment muxer and concat copy; picture scenes, also inside audio scenes; pad picture actions.
Done (0.10.2): keying similarity, smooth and colour change in the running ffmpeg (filter commands through the "c" key on stdin; sound moved to its own pipe on Linux and macOS for that). Tried and dropped: live crop through the crop filter's commands, the size change does not reach the scale filter behind it (ffmpeg 6.1).
Not done: changing sources, crop or size while live without a short ffmpeg restart (needs a compositor of our own feeding one ffmpeg that never restarts); per-site status beyond what the ffmpeg log says; Firefox or Flatpak-only browsers for web pages.
Untested on real hardware: GPU encoders, real camera modes, web pages on Windows and macOS desktops, real RTMP sites.

## Flatpak (0.10.1)

Done: `packaging/flatpak` (ffmpeg 8.1.4, PipeWire tools, runtime 25.08), `.github/workflows/flatpak.yml` builds it, runs the self test inside and uploads `Streameowr-linux.flatpak` to a release.
Done (0.10.7): built inside the release run and put in the zip (Gear Updater), checked on a clean computer, UPDATE downloads and opens the new file.
Not done: real desktop test (Wayland screen, camera, GPU); Flathub submission; browser for web pages.

## Menus (0.10.8)

Done: File, Edit, View, Mixer, Stream, Help in KDE's top bar (`GlobalMenu.h`, shared with WhiskerMix) and the macOS menu bar, from one model (`AppMenu.h`). Tested in Plasma 5.27 on X11 and from outside the Flatpak in CI (`tests/menu_host.py`).
Not done: tried on a real Mac; an undo.
