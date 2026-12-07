Test build of the Streameowr app for Windows, macOS and Linux.

**New in 0.10.0**
- macOS and Linux: the sound of the whole computer, or of one running app, as the source of any input, like on Windows. In ROUTING, COMES FROM: "System sound" or "App: name". What you hear does not change; Streameowr gets a copy. Scenes keep the app by name, so `App: spotify` made on Windows finds Spotify on the other systems too.
- macOS: needs macOS 14.2 or later (Apple's audio taps, nothing to install). The first time, macOS asks whether Streameowr may record system audio. System sound leaves out Streameowr's own output.
- Linux: works with PipeWire's own tools (pw-record, pw-link, pw-dump), with all of an app's streams at once (a browser's tabs), and falls back to the PulseAudio tools (pactl, parec). Inside a Flatpak, or without the tools, the choices are greyed out with the reason. System sound includes Streameowr's own output when it plays on the same output, and says so.
- Tested: on Linux in a PipeWire 1.0.5 session with test tones (one app, system sound, an app that quits and comes back, the PulseAudio fallback); the macOS code is built and checked on the CI Mac. Not yet tried: real sound and the permission question on a real Mac, and a real Linux desktop.

**New in 0.9.2**
- Windows: a browser (a YouTube video, a web page), a game or any other window drawn by the graphics card can now be a picture. The app uses Windows' own window capture (Windows.Graphics.Capture), which sees those windows where the old method showed black, and it follows the window itself, so a tab whose title keeps changing still works. The window list now shows the program name too, for example "(chrome)".
- The window keeps its size: opening or closing the picture side no longer takes a maximized or full screen window out of that state, and a normal window comes back to the same size instead of shrinking a little each time.

**Fixed in 0.9.1**
- Windows: pictures (webcam, screen, windows) would not start and showed "stopped: ... Move this option before the file it belongs to". The ffmpeg that ships with the installer is a newer version that no longer accepts one option the app gave it. The app now asks ffmpeg which kind it is and only gives that option to versions that take it. Checked on Linux with the same new ffmpeg version and with an older one; the Windows build now runs a picture test with the shipped ffmpeg before it is released.

**New in 0.9.0**
- Windows: the sound of the whole PC, or of one running app, as the source of any input, with no cable and no driver. In ROUTING, COMES FROM: "System sound" or "App: name". System sound leaves out Streameowr's own output, so it cannot feed back. One app alone needs Windows 11 (or Windows 10 build 20348 and later).
- Linux: CAMERA OUT now works, through a v4l2loopback device. If there is none, the app shows the command to make one, with a COPY button: `sudo modprobe v4l2loopback devices=1 video_nr=10 card_label="Streameowr" exclusive_caps=1`
- macOS: when ffmpeg is missing, the picture side shows how to get it, with a COPY button: open Terminal and run `brew install ffmpeg` (install Homebrew first from https://brew.sh if brew is not found). ffmpeg is also found on your PATH now.
- Extra devices and captures recover more cleanly after a gap in their sound (a short refill instead of stutter).

**Tested so far**
- On Linux: the self test (sound engine, the new capture feed with a made-up source, the camera command, recording a screen with a camera branch).
- On the Windows build machine (a server, no speakers): Windows handed out both capture streams (system sound without our own output, and one app), frames arrived at 48 kHz, and stopping worked. What was captured there was silence.
- Not tested on real machines: the Windows capture with real sound on a Windows 11 PC, and picking it in the app's lists; the Linux camera with a real v4l2loopback device; the macOS ffmpeg screen; the Windows 11 virtual camera; streaming and cameras.

**Not in this build**
- Virtual camera on macOS. A virtual audio cable built into the app on Windows and macOS (it needs VB-CABLE or BlackHole).
- ffmpeg inside the macOS installer: no build was found that is both universal (Intel and Apple Silicon) and comes with clear terms for passing it on, so it is installed with Homebrew instead. On Windows it comes with the installer; on Linux, from your package manager.
- Installers are not code signed, so Windows and macOS show a warning on first start. See INSTALL.txt.

**Code signing policy**
- Not signed yet. We have applied for free code signing provided by SignPath.io, certificate by SignPath Foundation. Full policy: https://github.com/SpeakingColors/Streameowr#code-signing-policy
