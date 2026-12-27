Test build of the Streameowr app for Windows, macOS and Linux.

New in 0.10.8
- Menus in the desktop's own menu bar: File, Edit, View, Mixer, Stream and Help, on KDE Plasma (Global Menu) and on macOS.
- Keyboard shortcuts on every system, for example Ctrl+S saves the scene, Ctrl+1 to 3 switch the view, Ctrl+R records, F11 is full screen. The list is in the manual.
- MIXER, SAVE, DETACH and similar buttons: the words sit in the middle again.
- About: buttons for GitHub and Studio 87 Gear Updater.

New in 0.10.7
- Linux: installing is a double click. Download Streameowr-linux.flatpak, double click it, press Install. Everything it needs comes along, ffmpeg included.
- Linux: Studio 87 Gear Updater can install and update it now. Before, the file was missing from the zip Gear Updater downloads, so it only opened a folder.
- Linux: UPDATE in Settings downloads and checks the new version and opens it for you, instead of sending you to a web page.
- Linux: your app store shows the right version number.

New in 0.10.6
- Scene rules: in PICTURE SCENES, pick a picture scene for when GO LIVE starts and one for when it stops. The switch happens in the same start, so the sites connect once.
- Remote control, off by default: a small server on this computer only (127.0.0.1) with a secret token, so a Stream Deck plugin or a script can switch picture and audio scenes and read the status. It can not start or stop a stream. Web pages can not use it. The self test checks that a missing or wrong token, a browser request and a foreign host name are all refused.

New in 0.10.5
- Ready-made mix for the recorded file without music: in SOUND TRACKS, "Add a VOD mix without music" adds an output called "VOD No Music" that carries every input except the Music channel, and ticks it as a sound track. The recording then has your normal mix and a clean one for uploading, with no copyright claims from the music. The stream itself still carries only the first track.

New in 0.10.4
- Release build: the Windows ffmpeg now comes from the stable 8.1 line (the same major version as the Linux Flatpak) instead of the daily development build, so it changes only with bug-fix releases.

New in 0.10.3
- Safety: a stream key can no longer show in the status line when ffmpeg stops with an error (the key is taken out of any ffmpeg text before it is shown). On Linux and macOS the settings file (it holds the stream keys) and the picture log are now readable by your user only.
- Release build: the Windows installer is built again (the build machine had lost its unzip tool).

New in 0.10.2
- Green screen tuning without a restart: SIMILARITY, SMOOTH and the key colour now change in the running picture, also while LIVE or recording. Crop, size, camera mode and switching a source still restart the picture for about a second (planned next).
- Linux and macOS: the mixed sound now goes to ffmpeg through its own pipe, like on Windows, and recordings are ended the same way on all three systems.
- Tested: the self test changes the key colour of a running picture and checks that the green goes away with no restart (Linux with ffmpeg 6.1, and in the Windows and Flatpak builds with their own ffmpeg).

**New in 0.10.0**
- macOS and Linux: the sound of the whole computer, or of one running app, as the source of any input, like on Windows. In ROUTING, COMES FROM: "System sound" or "App: name". What you hear does not change; Streameowr gets a copy. Scenes keep the app by name, so `App: spotify` made on Windows finds Spotify on the other systems too.
- macOS: needs macOS 14.2 or later (Apple's audio taps, nothing to install). The first time, macOS asks whether Streameowr may record system audio. System sound leaves out Streameowr's own output.
- Linux: works with PipeWire's own tools (pw-record, pw-link, pw-dump), with all of an app's streams at once (a browser's tabs), and falls back to the PulseAudio tools (pactl, parec). Without the tools, the choices are greyed out with the reason; the Flatpak has them inside. With PipeWire, System sound leaves out Streameowr's own output (every other app is mixed in); only with the PulseAudio fallback does it include it, and then it says so.
- Tested: on Linux in a PipeWire 1.0.5 session with test tones (one app, system sound, an app that quits and comes back, the PulseAudio fallback); the macOS code is built and checked on the CI Mac. Not yet tried: real sound and the permission question on a real Mac, and a real Linux desktop.
- Graphics card video encoding: STREAM SETUP, ENCODER: AUTO (default), GRAPHICS CARD or PROCESSOR. Auto uses NVIDIA NVENC, AMD AMF or Intel Quick Sync on Windows, VideoToolbox on a Mac, NVENC or VA-API on Linux, when a tiny test encode works, else the processor (x264). Bitrate: 2500, 4500, 6000 or 8000 kbps.
- Webcam size and frame rate: the camera's modes are listed (ADJUST..., CAMERA MODE) and the best 1920 x 1080 or 1280 x 720 at 30 a second is picked by itself, as MJPEG when the camera offers it. A C920 no longer stays at 640 x 480.
- Green screen, blue screen, custom colour, or removing a still background without a green screen, with similarity, smooth and crop, so your face and body can sit over the game.
- Web pages as pictures: StreamElements and Streamlabs alerts and chat, see-through, drawn in the background by Chrome, Edge or Chromium.
- Screens: Starting soon, Be right back, Break, Paused, Welcome, Thanks for watching, with title, sub text, colours, background, countdown and animation, a full screen editor, and pads that show them. They switch without restarting the picture.
- Several sites at once from one encode (Twitch, YouTube, Kick, Facebook, your own), each on or off; one failing does not stop the others. Keys are masked.
- Replay: keeps the last 15 to 120 seconds; SAVE REPLAY (button or pad, so MIDI too) writes them to your Videos folder.
- Picture scenes: the whole picture layout under a name, from a menu, a pad, or inside audio scenes.
- Fixed: on Windows, stopping a recording ended ffmpeg by force, so the end of the file (or, for a short one, all of it) was lost. ffmpeg now gets its sound through a pipe of its own and is told to quit like pressing q, and it closes the file itself. The picture test checks that a 3 second recording plays back.

**Tested so far (0.10.0)**
- On Linux with ffmpeg 6.1: the picture parts of the self test, run for real: a short recording, green screen keying of a test card, still background removal, a Screen through the layer pipe, a web page through headless Chrome (see-through checked by colour), two sites at once through tee (two files stand in for RTMP) plus the replay ring, and a saved replay that plays back. The same picture test runs in the Windows build with the shipped ffmpeg, on a machine without a graphics card.
- Not tested on real machines: graphics card encoders on real NVIDIA, AMD, Intel and Apple hardware; camera modes with a real C920; web pages on Windows and macOS desktops; streaming to real sites; how the Screens look on a real stream.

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
- ffmpeg inside the macOS installer: no build was found that is both universal (Intel and Apple Silicon) and comes with clear terms for passing it on, so it is installed with Homebrew instead. On Windows it comes with the installer; on Linux, it is inside the Flatpak, or from your package manager for the .tar.gz.
- Installers are not code signed, so Windows and macOS show a warning on first start. See INSTALL.txt.

**Code signing policy**
- Not signed yet. We have applied for free code signing provided by SignPath.io, certificate by SignPath Foundation. Full policy: https://github.com/SpeakingColors/Streameowr#code-signing-policy

- Linux Flatpak (`Streameowr-linux.flatpak`): ffmpeg 8.1.4 and the PipeWire tools inside; the full self test passes inside the sandbox in CI. Needs the Freedesktop 25.08 runtime from Flathub on first install. No in-app update, no web pages as a picture (no browser inside). Not tried on a real desktop (Wayland screen capture, camera, graphics card).
