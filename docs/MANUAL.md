# Streameowr manual

Version 0.9. Studio 87, cat suite. Free and open source.

![The main window: inputs on top with the effects of Mic open, outputs under them, sound pads at the bottom, display and master on the right.](tour/main.png)

## 1. The window in one minute
- **Top row: INPUTS.** Everything that comes in: microphone, game, chat, music, browser, the computer's own sound, the sound pads.
- **Middle row: OUTPUTS.** The mixes that go out: the stream mix, mic only, game only, headphones, the Xbox send, the recording.
- **Bottom: SOUND PADS.**
- **Right: the display, the buttons, the engine panel and MASTER OUT.**
- The first start is a **Clean Slate**: nothing changed, no effects, empty pads. Press ► next to the scene name to load **Demo: Streamer**: a ready voice chain and pads full of sounds.
- **AUDIO ON** in the top bar is a panic button. If anything ever goes wrong, press it and every sound is cut at once. Press it again to bring the sound back.

## 1a. The menus: File, Edit, View, Mixer, Stream, Help
On macOS, and on Linux desktops with a menu bar at the top (KDE Plasma with the Global Menu widget), Streameowr shows its menus there. Everything in them also has its place in the window, so nothing is missing where there is no such bar.

| Shortcut | Does |
|---|---|
| Ctrl+S | save the scene |
| Ctrl+O, Ctrl+E | import, export a scene file |
| Ctrl+comma | Settings |
| Ctrl+1, Ctrl+2, Ctrl+3 | Mixer, Routing, Video |
| Ctrl+0, F11 | window at 100%, full screen |
| Ctrl+M | MIDI learn |
| Ctrl+R | record |
| Space | stop all pads |
| F1 | quick guide |
| Ctrl+Q | quit |

The shortcuts work on every system (Cmd instead of Ctrl on a Mac). Going live has no shortcut on purpose.

## 1b. First setup: the sound card
1. Press SETTINGS. Under SOUND CARD pick your audio interface for Output and Input, and tick the channels you use.
2. MASTER PLAYS ON: choose the outputs your headphones or speakers are on.
3. To feed OBS, Discord or a DAW, install a virtual cable (VB-CABLE on Windows, BlackHole on macOS), then click it under MORE OUTPUTS.
4. Click a channel name, or press ROUTING, and pick for each input where its sound comes from, and for each output where it is sent. Nothing is connected until you pick it.
5. **Using speakers and a microphone in the same room?** Keep the Mic out of the mix you listen to, or use headphones, or it will howl.

![Settings: sound card on the left, extra devices, look and updates on the right.](tour/settings.png)

## 2. A channel, top to bottom
| Control | What it does |
|---|---|
| GAIN | How hot the signal comes in. Double click for 0 dB. |
| HIGH, MID, LOW | Quick tone, like a DJ mixer. |
| Name | Click to choose where the sound comes from (inputs) or goes to (outputs), or to rename. |
| Pan slider | Left to right. Double click for the centre. |
| Fader and meter | Level in dB. Blue is safe, purple is hot, pink is clipping. |
| M | Mute. |
| S | Inputs: hear only this one. Outputs: listen to this mix on the master. |
| FX | Opens the effects beside the channel. |
| ⏻ | All effects of this channel on or off in one click. |

Every knob: drag up or down, hold Shift for fine moves, double click to reset, or use the mouse wheel.

## 3. Effects
Usual order, left to right: Gate, EQ, De-Esser, Compressor, OTT, Voice Pitch, Robot, Devil, Chorus, Phaser, Delay, Reverb, Clipper, Limiter.
- Right click an effect name to move it earlier or later in the chain.
- Click an effect name to look at it. Click it again to switch it on or off.
- **PRESETS** holds settings for the one effect. **STACKS** holds whole chains. The + beside each saves your own.

**Example: a clean streaming voice.** Open FX on Mic, STACKS, Clean Voice. Talk, and raise GAIN until the meter sits around -12 dB.
**Example: radio voice.** STACKS, Radio Host.
**Example: a quick joke voice.** Click Devil, then ON. Add a little Dry so words stay clear.

## 4. Routing
Press ROUTING. Each input row shows where it comes from and the outputs it feeds. Each output row shows where it is sent.

![Routing: every input and output in plain rows.](tour/routing.png)

**The sound of the computer, or of one app, with no cable and no driver (Windows, macOS, Linux).** In the COMES FROM list of any input you will also find:
- **System sound**: everything the computer plays (a game, a browser, music), without Streameowr's own sound where the system allows it, so the mix cannot feed back into itself.
- **App: name**: the sound of one running app only, for example `App: spotify` or `App: chrome`. The list shows the apps that are making sound right now. If the app is closed, the channel shows "waiting for it" and picks the app up again when it is back.

What you hear does not change: the app still plays on your speakers as before, Streameowr only gets a copy. Scenes keep the app by name, so a scene made on Windows with `App: spotify` finds Spotify on a Mac or on Linux too (as long as the app has the same name there).

*Windows.* This uses what Windows itself offers (WASAPI loopback), so nothing has to be installed. One app alone, and system sound without Streameowr's own output, need Windows 11 (or Windows 10 build 20348 and later). On older Windows 10, System sound still works but records the whole default output device, Streameowr's own sound included: do not send that channel back to the same speakers. If two copies of the same app run at once, the one that is playing sound is taken.

*macOS.* Needs macOS 14.2 (Sonoma) or later; on older macOS these choices are greyed out with "needs macOS 14.2 or later". It uses Apple's own audio taps, nothing to install. The first time you pick System sound or an App, macOS asks whether Streameowr may record system audio: allow it. If you said no, the channel shows "no permission": open System Settings, Privacy & Security, Screen & System Audio Recording, and turn Streameowr on under System Audio Recording Only, then pick the input again. An app is found by the name of its .app, so a browser's helper processes (the tabs) count as the browser.

*Linux.* Works with PipeWire (Bazzite, Fedora, Ubuntu and most current systems) and uses its own tools `pw-record`, `pw-link` and `pw-dump`, which are normally installed with PipeWire (on Debian and Ubuntu the package is `pipewire-bin`). Without them, the PulseAudio tools `pactl` and `parec` are used instead (package `pulseaudio-utils`); then only one stream of an app is taken at a time, the newest one. If neither is there, the choices are greyed out with the reason. The Flatpak build has the PipeWire tools inside, so it works there too. Apps are listed by their program name, for example `App: firefox`. While an app is captured, a recording stream named "Streameowr capture" shows in your sound settings; that is normal. With PipeWire, System sound is the sound of every other app, never Streameowr's own, so it cannot feed back; an app that starts playing joins within about half a second. With the PulseAudio tools it records the monitor of your default output: if Streameowr's own output goes to that same output, the channel says "(with Streameowr's own sound)", and you should not send it back to the same speakers.

**Example: game and music on their own faders.** Channel "Game": COMES FROM `App:` your game. Channel "Music": COMES FROM `App: spotify`. Each has its own fader, effects and outputs.

**Example: record your voice and the game on separate tracks.** Mic feeds "Mic Only", Game feeds "Game Only", both feed "Stream Mix". In your recording app, pick those three as audio sources, one track each.
**Example: friends on Xbox hear your processed mic and your pads.** Mic and SFX feed "Xbox Send", which goes to the second output of the sound card, then by cable to the controller's headset jack.

## 5. Sound pads
- Click to play. Keys 1 to 8 and Q to I play them too. Space stops everything.
- Drop a sound file on a pad to load it.
- Right click, or the ⋯ on the pad, opens the menu: the editor, load, built-in sounds, rename, mode, level, colour, MIDI learn, clear.
- **Built-in sounds**: air horn, alarm, ba dum tss, bass drop, boom, ding, drums, farts, lasers, sparkle, ta-da, wow and more. Pick one from the pad menu.

![The pad editor: trim, fades, level and pitch, the pad's own effects on the right, and the action with its timeline.](tour/pad.png)

**Modes.** One shot plays to its end. Hold plays only while pressed. Loop runs until pressed again. "Pressed again" either cuts and restarts, or layers.
**Example: the alarm stutter.** Alarm on Hold: tap, tap, tap, then hold for the long one.

**The editor.** Drag the green and pink lines to trim. CUT, COPY, PASTE and CROP work on the part between the two lines; PASTE goes in at the green line, also on another pad. Fades, level (up to +24 dB), pitch, reverse and normalize are below. The effects module on the right belongs to this pad alone: add the Clipper or the Limiter to push a pad loud without clipping.

## 6. Actions: quick automations on a pad
An action is a small, DAW-like automation that one press fires. It works on the channels you choose and puts everything back when it ends.

1. Open the pad editor and go to ACTION.
2. Pick the CHANNELS.
3. Pick a PRESET, or add steps yourself. A step is one of:
   - **FX stack**: a whole chain comes in, with a fade in.
   - **Tape stop**: the pitch falls (or rises) over time.
   - **Move one control**: any control of any effect goes from one value to another.
   - **Effects on / off.**
4. Each step has a start time. Click its bar on the timeline, then click the line to add dots and drag them to draw the curve.
5. LASTS sets the length, or leave it at "until pressed again". THEN chooses a hard cut or a fade out.
6. PAD SOUND chooses whether the pad's own sound goes through the automation or stays clean on top.

**Example: "I died" (Game Over).** Channels Mic and Game. Step 1: tape stop to -12 over 2 s. Step 2 at 2 s: stack Big Echo. Lasts 5 s, fades out over 1.5 s.
**Example: dream sequence.** Channels Mic and Chat. One step: stack Dream Drenched, fade in 0.4 s. Until pressed again, then fades out over 2 s.
**Example: boom on top, chaos below.** Load an impact sound on the pad, PAD SOUND "Stays clean". Channels Mic and Game, preset Tape stop. The impact plays clean while voice and game sink.
**Example: under water.** Preset "Under water" moves two EQ bands down. Use a Hold pad so it lasts only while pressed.
**Example: build-up.** Move one control: Phaser, RATE, from 0.1 to 5 Hz over 4 s, slow start.

## 7. MIDI
Press MIDI, click any knob, fader, button or pad, move a control on your MIDI device. Settings lists every link.

## 8. The display
It shows what you touch. Click it to choose what it shows when idle: clock, scene name, big scope, your own text, or a picture. Drop a picture or an animated GIF on it and it is redrawn as two-tone pixel art, animation included.

## 9. Pictures: capture, record, stream
Press VIDEO to open the picture side.

![The picture side: the program picture on top, the main picture, then the second picture with recording and streaming.](tour/video.png)

- **MAIN PICTURE**: the whole screen, one window (a game, or a browser playing a video), or a camera or capture card. An Xbox on a capture card shows up as a camera.
- **SECOND PICTURE**: shown small in a corner, usually your webcam. Pick the corner and the size.
- **TEXT ON SCREEN** writes one line at the bottom of the picture.
- **SOUND TRACKS**: which output mixes go into the recording, each on its own track (up to four). The first one is also the sound of the stream.
- **RECORD** saves to your Videos folder, in a folder named Streameowr.
- **GO LIVE** streams to every site switched on in STREAM SETUP (see 9e).
- **ADJUST...** (on the main, second and third picture): camera size and frame rate, green screen or background removal, crop, full size, web page settings (see 9b, 9c and 9d).
- **SCREENS...**, **SCENES...**, **REPLAY** and **SAVE REPLAY**: see 9f, 9g and 9h.
- **THIRD PICTURE** (in the main picture panel): one more camera or window, in the opposite corner.
- **CAMERA OUT** (Windows 11 and Linux): other apps such as Discord, Zoom or a browser can pick a camera named Streameowr and get the program picture. On Linux, see "CAMERA OUT on Linux" below.
- **Visual effects**: right click a pad, Visual effect on the picture. Confetti, flash, frame jolt, hearts, or the pad's name in big letters, shown on the program picture when the pad is hit.
- FULL SCREEN and DETACH show the program picture in its own window.

**Example: record your voice and the game on separate tracks.** SOUND TRACKS: tick Stream Mix, Mic Only and Game Only. Press RECORD. The file has one picture and three sound tracks, ready for editing.

**Example: a clean copy for uploading, without music.** SOUND TRACKS, then "Add a VOD mix without music". It makes an output called "VOD No Music" with every input except the one named Music (if no input has "music" in its name, the fourth one is left out), and adds it as a sound track. Press RECORD: the file has your normal mix and the clean one. Upload the clean track, or pick it in your video editor. The stream itself carries only the first track, so the live viewers still hear the music. If you rename or move your music channel, tick or untick its send to VOD No Music by hand in the OUTPUTS row.
**Example: stream to Twitch.** In Twitch, copy your stream key. STREAM SETUP, + ADD A SITE, Twitch, paste the key. Pick the pictures, then GO LIVE.

Pictures are handled by ffmpeg, a free program. On Windows it is installed with the app. On Linux, the Flatpak build has ffmpeg inside; for the plain .tar.gz, install the package named ffmpeg with your package manager. On Linux with Wayland, screen capture only sees windows that run through X11.

**ffmpeg on a Mac.** The Mac installer does not contain ffmpeg. Install it once with Homebrew:
1. Open the Terminal app.
2. Paste `brew install ffmpeg` and press Return.
3. If the Terminal answers that brew is not found, install Homebrew first from https://brew.sh (one command, shown on that page), then do step 2 again.
4. In Streameowr, press VIDEO. If it still says ffmpeg was not found, press that button, then CHECK AGAIN.

The app looks in `/opt/homebrew/bin`, `/usr/local/bin` and the folders on your PATH. When ffmpeg is missing, the picture side shows a button, FFMPEG WAS NOT FOUND: HOW TO GET IT, with the same command and a COPY button.

**CAMERA OUT on Linux.** Linux has no built-in virtual camera, so Streameowr sends the program picture to a v4l2loopback device, a kernel module that makes a camera other apps can open. Press CAMERA OUT. If no such device exists yet, the app shows this command with a COPY button; paste it in a terminal:

`sudo modprobe v4l2loopback devices=1 video_nr=10 card_label="Streameowr" exclusive_caps=1`

Then press TRY AGAIN. The camera is named Streameowr and lives at `/dev/video10` until the computer restarts; run the command again after a restart. Bazzite, Aurora and Bluefin normally ship the v4l2loopback module already, so the command is all you need. Other Fedora Atomic desktops (Silverblue, Kinoite) do not ship it: it comes from RPM Fusion (package v4l2loopback) and has to be layered with rpm-ostree. On other distributions, install v4l2loopback first (the package is often named v4l2loopback-dkms). The picture is sent as 1280 x 720, 30 pictures a second.

## 9b. Cameras: size and frame rate
Many webcams, a Logitech C920 too, start at 640 x 480 unless they are asked for more. When you pick a camera, Streameowr asks it which modes it has and picks the best one by itself: 1920 x 1080 or 1280 x 720 at 30 pictures a second, sent as MJPEG when the camera offers that (USB cameras send big pictures fast only as MJPEG). To choose yourself, press ADJUST... next to the picture, then CAMERA MODE. "Camera default" leaves the choice to the camera.

## 9c. Green screen, background removal, crop
Press ADJUST... on the second (or third) picture.
- **KEY OUT**: OFF, GREEN SCREEN, BLUE SCREEN, CUSTOM COLOUR (pick a swatch or type a hex colour), or STILL BACKGROUND.
- **SIMILARITY**: how close a colour must be to the key to be removed. Raise it until the cloth is gone; lower it if parts of you start to vanish. **SMOOTH** softens the edge.
- **STILL BACKGROUND** removes a background that does not move, without a green screen. The camera must stay still. Step out of the picture and press TAKE BACKGROUND NOW: the picture restarts and its first steady picture becomes the background. Light that changes (a window, a lamp switched on) spoils it; take it again then. It needs ffmpeg 6.0 or newer.
- **CROP** cuts the left, right, top and bottom off, so only you stay.
- **SIZE**: IN THE CORNER, or FILLS THE PICTURE (on top of the whole picture).
SIMILARITY, SMOOTH and the key colour (green, blue or custom) change at once, also while LIVE or recording, with no restart: tune the green screen while you look at the picture. Everything else in this box (crop, size, camera mode, key on or off) shows when you press APPLY NOW or close the box; then the picture restarts for about a second, and while LIVE the sites reconnect by themselves.

**Example: your face over the game.** Main picture: the game. Second picture: the webcam. ADJUST..., GREEN SCREEN, SIMILARITY about 0.15, crop the sides so only you stay. CORNER: LOW RIGHT, SIZE: LARGE.

## 9d. Web pages: alerts and chat
Every source menu has **Web page (alerts, chat)...**. Paste the link of an alert or chat widget from StreamElements or Streamlabs (they are normal web pages with a see-through background). The page is drawn in the background by Google Chrome, Microsoft Edge or Chromium, without a window, in its own empty profile in the app data folder; its background services are switched off. Microsoft Edge comes with Windows 11. If none of the three is installed, the menu says so.
- In ADJUST..., PAGE BACKGROUND: SEE-THROUGH forces the page background away, AS THE PAGE SETS IT keeps it. RELOAD loads the page again.
- A web page as the second or third picture fills the whole picture by default, on top, the way overlays are made. Set it to IN THE CORNER for a small chat box.
- Alert sounds play on your computer's normal sound output. To put them in the stream on Windows, pick "App: msedge" (or chrome) as a channel source in ROUTING.
- On Linux the browser must be on your PATH (google-chrome, chromium or microsoft-edge); a browser installed only as a Flatpak is not found, and the Streameowr Flatpak cannot see browsers outside it, so web pages need the plain .tar.gz build. Firefox cannot be used for this.

## 9e. Stream to several sites at once
STREAM SETUP holds a list of sites. + ADD A SITE offers Twitch, YouTube, Kick, Facebook and Custom. Twitch, YouTube and Facebook fill in their server address; for Kick and other sites copy the Stream URL from their dashboard. Paste the stream key; it is kept only in the settings file on this computer and is never shown in full (only its last four characters). ON / OFF picks which sites the next GO LIVE uses.
GO LIVE encodes the picture once and sends it to every site that is on (ffmpeg's tee output). If one site fails, the others go on, and the failed one keeps trying to reconnect. While live, each site shows "sending" or "trouble, trying again". Sending to several sites needs upload speed for all of them together.
- **ENCODER**: AUTO uses the graphics card's video encoder when one works (Windows: NVIDIA NVENC, AMD AMF, Intel Quick Sync; Mac: VideoToolbox; Linux: NVIDIA NVENC or VA-API), else the processor (x264). Each one is tried once with a tiny test encode; the box shows which ones work here and which is in use. The status line under the picture shows it too while recording or live.
- **BITRATE**: 2500, 4500 (the default), 6000 or 8000 kbps. 4500 suits 1280 x 720 at 30 pictures a second. Ask your site for its upper limit.

## 9f. Screens: Starting soon, Be right back...
SCREENS... lists six full pictures the app draws itself: Starting soon, Be right back, Break, Paused, Welcome, Thanks for watching. Press one to show it, again to take it away. A Screen covers the program picture at once, with a short fade, without restarting anything, so it is safe while LIVE.
EDIT... opens the editor, which fills the screen (handy with one monitor): a live preview on the left, and on the right the title, sub text, text colour, accent, background (a colour, a picture file of yours, or a soft still of the main picture), a countdown (1 to 30 minutes, counted from when the screen comes on) and an animation (fade, slow zoom, floating particles, pulse). DONE closes it; the main window is as it was. Screens are saved with your settings.
A pad can show a Screen too: right click the pad, Picture action, then the screen. Pressing the pad again takes it away.

## 9g. Picture scenes
SCENES... (on the picture side) saves the whole picture as a named picture scene: the three sources (a camera by its name, a window by its program and title, the screen, a web page by its address), corners, size, keying, crop, text and the Screen. Press a scene to switch to it; a window or camera that is not there is skipped with a note. UPDATE saves the picture as it is now into that scene. A pad can switch to a picture scene (Picture action).
"AUDIO SCENES KEEP THE PICTURE TOO": with YES, saving an audio scene (SAVE, or Export in SCENES) puts the picture layout into it, and loading that scene brings the picture back. Switching a picture scene restarts the picture for about a second; while LIVE the sites reconnect. Screens switch without a restart.

**Scene rules.** In the PICTURE SCENES window, WHEN GO LIVE STARTS and WHEN GO LIVE STOPS each take a picture scene. Pressing GO LIVE switches to the first one in the same start, so the sites connect only once; stopping the stream switches to the second. Leave a rule on "(nothing)" to change nothing. Renaming a scene keeps the rules pointing at it. For a switch while you play, give a pad the action "pscene:NAME" (see Actions), or switch from your MIDI controller.

**Remote control (off by default).** PICTURE SCENES, REMOTE CONTROL... lets another program on this computer, such as a Stream Deck plugin or a script, switch scenes. It listens on 127.0.0.1 only (not on your network) and every request needs the secret token in an Authorization header. Web pages can not use it: browsers cannot send that header to another site, and requests that carry an Origin header or another host name are refused. It can switch scenes and read the status; it can not start or stop a stream. Turn it ON, press COPY to copy the token, and treat the token like a password; NEW TOKEN replaces it. What a program can send (replace YOUR_TOKEN and the port):

- GET  /status : live, recording, the scene names
- POST /picture-scene/NAME : switch to that picture scene
- POST /audio-scene/NAME : switch to that audio scene; or next, prev, or a number from 1

Example: `curl -H "Authorization: Bearer YOUR_TOKEN" http://127.0.0.1:7733/status`

## 9h. Replay
REPLAY keeps the last seconds of the program picture on disk while the picture runs (in the app data folder, as a ring of 2 second pieces that is cleaned up when the picture stops). SAVE REPLAY writes them into one MP4 file in your Videos folder, Streameowr, without encoding again, so the stream and the recording do not stutter. The length is set in STREAM SETUP: 15, 30 (the default), 60 or 120 seconds. While live, the replay shares the stream's encode. A pad can save a replay (Picture action, Save replay), and a pad can be MIDI learned, so a button on your controller can do it.
Changing the picture (a new source, ADJUST, a picture scene) restarts the replay.

## 9i. Send to Twitch, YouTube, Discord
- **Twitch, YouTube, Kick, Facebook**: STREAM SETUP, add the site, paste the stream key, GO LIVE. Several at once work too (9e).
- **Discord video**: press CAMERA OUT, then in Discord pick the camera named Streameowr. This works on Windows 11 and on Linux (with v4l2loopback, see below); not on macOS yet.
- **Discord microphone**: Discord has to hear a Streameowr mix as a microphone. On Windows that needs a virtual sound cable (VB-CABLE), because Streameowr has no signed audio driver of its own: Settings, GET VB-CABLE, then SEND AN OUTPUT TO THE VIRTUAL CABLE, and in Discord pick "CABLE Output" as the microphone. On a Mac use BlackHole the same way. On Linux pick "Streameowr Out" in Discord.

## 10. Detach, themes, scenes
- DETACH lifts the pads into their own window, for another monitor. Right click VIDEO for the video in its own window. Close that window, or use BRING EVERYTHING BACK in Settings, to put them back.
- **Slow computer?** Settings has a SAFETY BUFFER (1024, 2048, 4096): fewer crackles, more delay.
- The row under MIDI / VIDEO / SCENES switches colour theme and dark or light.
- Scenes store the whole desk. SAVE asks before overwriting. Scene files end in `.streameowr`.

## 11. Sound to other apps (Discord, OBS, a DAW)
- Recording and streaming from Streameowr need nothing extra.
- For another app to hear a Streameowr mix as its microphone, Windows and macOS need a virtual cable. Settings has GET VB-CABLE (or BLACKHOLE on a Mac) and, once it is installed, SEND AN OUTPUT TO THE VIRTUAL CABLE: pick the mix, and it is connected. In the other app choose the cable as the microphone (for VB-CABLE: CABLE Output).
- On Linux, send an output to "Streameowr virtual output"; other apps can record from it.

- To bring the sound of the computer or of one app into Streameowr you need no cable at all, on Windows, macOS 14.2 and later, and Linux: see System sound and App in Routing.

## 11b. Not in this version yet
- The virtual camera on macOS.
- A virtual audio cable built into the app on Windows and macOS, for sending a mix to other apps.
- Changing sources while LIVE without a short restart (only Screens and pad effects change without one).
- Web pages through Firefox or a Flatpak-only browser on Linux.

## 12. The web page version
The page on the website looks and works the same, but a browser cannot reach your sound card, so channels there only play test sounds.

## Install on Linux

**Double click:** download `Streameowr-linux.flatpak`, double click it, press Install. Your app store opens it: Bazaar on Bazzite, Discover on KDE, Software on GNOME. No terminal. It may ask for your password, because the store installs for the whole computer.

**Or with Studio 87 Gear Updater:** find Streameowr in the list and press Install. That way needs no password.

- ffmpeg (x264, NVIDIA NVENC, VA-API) and the PipeWire tools are inside. The first install also fetches a shared part, the Freedesktop runtime, from Flathub, so that one time you need to be online.
- **Update:** press UPDATE in Settings (it downloads and checks the new file, then opens it for you to press Install), use Gear Updater, or double click a newer file. Scenes and settings stay.
- **Remove:** in your app store, Installed, Streameowr, Remove. Settings live in `~/.var/app/io.github.SpeakingColors.Streameowr/`.
- Not in this version: web pages as a picture. The `.tar.gz` on the release page can do that; it needs ffmpeg and a Chrome type browser on the computer.
- If a double click opens nothing, use Gear Updater, or once in a terminal: `flatpak install --user Streameowr-linux.flatpak`
- Not yet tried on a real desktop: screen capture under Wayland, cameras, graphics card access from inside the sandbox.
