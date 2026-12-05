# Streameowr manual

Version 0.5 of the interface. Studio 87, cat suite. Free and open source.

## 1. The window in one minute
- **Top row: INPUTS.** Everything that comes in: microphone, game, chat, music, browser, the computer's own sound, the sound pads.
- **Middle row: OUTPUTS.** The mixes that go out: the stream mix, mic only, game only, headphones, the Xbox send, the recording.
- **Bottom: SOUND PADS.**
- **Right: the display, the buttons, the engine panel and MASTER OUT.**
- The first start is a **Clean Slate**: nothing changed, no effects, empty pads. Press ► next to the scene name to load **Demo: Streamer** and hear something right away.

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
Order, left to right: Gate, EQ, De-Esser, Compressor, OTT, Voice Pitch, Robot, Devil, Chorus, Phaser, Delay, Reverb, Clipper, Limiter. The limiter is always last.
- Click an effect name to look at it. Click it again to switch it on or off.
- **PRESETS** holds settings for the one effect. **STACKS** holds whole chains. The + beside each saves your own.

**Example: a clean streaming voice.** Open FX on Mic, STACKS, Clean Voice. Talk, and raise GAIN until the meter sits around -12 dB.
**Example: radio voice.** STACKS, Radio Host.
**Example: a quick joke voice.** Click Devil, then ON. Add a little Dry so words stay clear.

## 4. Routing
Press ROUTING. Each input row shows where it comes from, a test sound, and the outputs it feeds. Each output row shows where it is sent and the name other apps see.

**Example: record your voice and the game on separate tracks.** Mic feeds "Mic Only", Game feeds "Game Only", both feed "Stream Mix". In your recording app, pick those three as audio sources, one track each.
**Example: friends on Xbox hear your processed mic and your pads.** Mic and SFX feed "Xbox Send", which goes to the second output of the sound card, then by cable to the controller's headset jack.

## 5. Sound pads
- Click to play. Keys 1 to 8 and Q to I play them too. Space stops everything.
- Drop a sound file on a pad to load it.
- Right click, or the ⋯ on the pad, opens the menu: level with a meter, the editor, load, rename, mode, visual effect, colour, MIDI learn, clear.

**Modes.** One shot plays to its end. Hold plays only while pressed. Loop runs until pressed again. "Pressed again" either cuts and restarts, or layers.
**Example: the alarm stutter.** Alarm on Hold: tap, tap, tap, then hold for the long one.

**The editor.** Drag the green and pink lines to trim. Fades, level (up to +24 dB), pitch, reverse and normalize are below. The effects module on the right belongs to this pad alone: add the Clipper or the Limiter to push a pad loud without clipping.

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
It shows what you touch. Click it to choose what it shows when idle: clock, scene name, big scope, your own text, or a picture. Drop a picture or an animated GIF on it and it is redrawn as two-tone pixel art.

## 9. Video side
VIDEO opens the picture side: sources, and the program picture with a movable webcam box and text. Pads can fire visual effects there.

## 10. Detach, themes, scenes
- ⧉ DETACH lifts the pads or the video side out, for another monitor. Drag back to the edge, press DOCK, double click the title, or use BRING EVERYTHING BACK in Settings.
- The row under MIDI / VIDEO / SCENES switches colour theme and dark or light.
- Scenes store the whole desk. SAVE asks before overwriting. Scene files end in `.streameowr`.

## 11. What the browser version cannot do
It has no access to your sound card, cameras or other apps, so channels play test sounds and video shows test cards. OTT and tape stop are simplified. The installed app does the real thing.
