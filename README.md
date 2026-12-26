# Streameowr

A streamer's mixer, sound pad board and picture desk in one window. Part of the Studio 87 cat suite. Free and open source.

![Streameowr](docs/screenshot.png)

## Download and install

| System | File | Then |
|---|---|---|
| Windows | [Streameowr-Setup.exe](https://github.com/SpeakingColors/Streameowr/releases/latest/download/Streameowr-Setup.exe) | Double click, follow the steps |
| macOS | [Streameowr-macOS.pkg](https://github.com/SpeakingColors/Streameowr/releases/latest/download/Streameowr-macOS.pkg) | Double click, follow the steps |
| Linux | [Streameowr-linux.flatpak](https://github.com/SpeakingColors/Streameowr/releases/latest/download/Streameowr-linux.flatpak) | Double click, press Install |

Or install and update it with [Studio 87 Gear Updater](https://github.com/SpeakingColors/gearupdater). Everything in one zip, with the manual: [Releases page](https://github.com/SpeakingColors/Streameowr/releases). Test builds: not tried on much real hardware yet.

## What it does

- **Inputs on top, outputs under them, sound pads at the bottom, master on the right.**
- Every channel: gain, high, mid, low, fader, level meter in dB, mute, solo, and an **FX** button that opens the effects right beside the channel.
- Effects per channel: noise gate, equalizer, de-esser, compressor, voice pitch, robot voice, evil devil voice, chorus, delay, reverb, soft clipper and a limiter that is always last.
- **Routing view** in plain rows: where each input comes from, which outputs it feeds, and under which name each output shows up in OBS, Streamlabs, Discord or a DAW.
- **Sound pads**: drop a sound on a pad, click again and again to restart it, right click for rename, mode, colour and a visual effect.
- **MIDI learn**: press MIDI, click any control, move something on your controller.
- **Video side**: game and camera pictures, plus a program picture with a webcam box, green screen, web page overlays, text, Screens and visual effects; recording, streaming to several sites, replay.
- Scenes store the whole desk. Three colour themes. Resizable from every side and corner.

## Status

Version 0.10 is a test build of the real app (Windows, macOS, Linux): mixer, effects, pads, picture desk with recording, streaming to several sites at once, graphics card encoding, green screen and background removal, web page overlays (alerts, chat), Screens (Starting soon, Be right back...), a replay buffer and picture scenes, a virtual camera on Windows 11 and Linux, and the sound of the PC or of single apps as inputs (Windows without any driver, macOS 14.2 and later, Linux with PipeWire). Most of the Windows and macOS side has not been run on real machines yet. There is also the same interface as a web page with a browser sound engine, in `ui/Streameowr.html` (one file, open it in a browser). The app's window is generated from that page. Manual: [docs/MANUAL.md](docs/MANUAL.md). See [ROADMAP.md](ROADMAP.md).

Build the page: `python3 ui/build.py path/to/cat-ui/assets/wood/cat-wood.css`

## Privacy

Collects nothing. Goes online only for the update check (can be turned off), the stream you start with GO LIVE, and web pages you add as pictures yourself.

## Code signing policy
- Windows installers: we have applied for free code signing provided by [SignPath.io](https://about.signpath.io), certificate by [SignPath Foundation](https://signpath.org). Until that is approved, the installers are not signed.
- Only files built by this repo's GitHub Actions release workflow, from the source in this repo, are released.
- Team roles: committers, reviewers and approvers: [SpeakingColors](https://github.com/SpeakingColors) (owner).
- Privacy: this program will not transfer any information to other networked systems unless specifically requested by the user or the person installing or operating it. The only network use is the update check (it reads one small file from this repo's GitHub releases at start, sends nothing about you, and can be turned off in Settings) the stream you send when you press GO LIVE, and web pages you add as pictures yourself.

## Licence

AGPL-3.0-or-later. Forks are welcome and on their own: this repo takes no pull requests or issues.

Support: https://ko-fi.com/studio87

## Build it yourself
`cmake -S native/app -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build`. After changing the page in `ui/`, run `python3 ui/build.py` and `python3 tools/export_native.py` so the app picks up the new layout.

## Fonts and sounds
Barlow Condensed and JetBrains Mono are under the SIL Open Font License (see `native/app/fonts`). Factory pad sounds are in `assets/pads`.
