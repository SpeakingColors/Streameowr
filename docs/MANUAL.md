# Streameowr manual

Version 0.6.1. Studio 87, cat suite. Free and open source.

![The main window: inputs on top with the effects of Mic open, outputs under them, sound pads at the bottom, display and master on the right.](tour/main.png)

## 1. The window in one minute
- **Top row: INPUTS.** Everything that comes in: microphone, game, chat, music, browser, the computer's own sound, the sound pads.
- **Middle row: OUTPUTS.** The mixes that go out: the stream mix, mic only, game only, headphones, the Xbox send, the recording.
- **Bottom: SOUND PADS.**
- **Right: the display, the buttons, the engine panel and MASTER OUT.**
- The first start is a **Clean Slate**: nothing changed, no effects, empty pads. Press ► next to the scene name to load **Demo: Streamer**: a ready voice chain and pads full of sounds.
- **AUDIO ON** in the top bar is a panic button. If anything ever goes wrong, press it and every sound is cut at once. Press it again to bring the sound back.

## 1b. First setup: the sound card
1. Press SETTINGS. Under SOUND CARD pick your audio interface for Output and Input, and tick the channels you use.
2. MASTER PLAYS ON: choose the outputs your headphones or speakers are on.
3. To feed OBS, Discord or a DAW, install a virtual cable (VB-CABLE on Windows, BlackHole on macOS), then click it under MORE OUTPUTS.
4. Press ROUTING and pick, for each input, where its sound comes from, and for each output, where it is sent.

![Settings: sound card on the left, extra devices, look and updates on the right.](tour/settings.png)

## 2. A channel, top to bottom
| Control | What it does |
|---|---|
| GAIN | How hot the signal comes in. Double click for 0 dB. |
| HIGH, MID, LOW | Quick tone, like a DJ mixer. |
| Name | Double click to rename. |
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

## 9. Video side
VIDEO opens the picture side: sources, and the program picture with a movable webcam box and text. Pads can fire visual effects there.

## 10. Detach, themes, scenes
- DETACH lifts the pads into their own window, for another monitor. Right click VIDEO for the video in its own window. Close that window, or use BRING EVERYTHING BACK in Settings, to put them back.
- **Slow computer?** Settings has a SAFETY BUFFER (1024, 2048, 4096): fewer crackles, more delay.
- The row under MIDI / VIDEO / SCENES switches colour theme and dark or light.
- Scenes store the whole desk. SAVE asks before overwriting. Scene files end in `.streameowr`.

## 11. Not in this version yet
- Screen, window and game capture, the program picture with text and visual effects, a virtual camera and streaming by itself. For now, use OBS for the picture and Streameowr for every sound.
- The video side shows cameras and capture cards on Windows and macOS only.
- The app's own virtual audio driver. Use VB-CABLE or BlackHole.

## 12. The web page version
The page on the website looks and works the same, but a browser cannot reach your sound card, so channels there only play test sounds.
