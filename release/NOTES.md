Test build of the Streameowr app for Windows, macOS and Linux.

**New in 0.8.0**
- Virtual camera on Windows 11: CAMERA OUT makes the program picture show up as a camera named Streameowr in other apps.
- Visual effects fired by pads on the program picture: confetti, flash, frame jolt, hearts, big text.
- A third picture, in the opposite corner.
- One click setup for a virtual cable (Settings, SEND AN OUTPUT TO THE VIRTUAL CABLE).
- The web page's video side now has the same controls as the app.

**Tested so far**
- On Linux: recording a screen with text, two sound tracks and a pad effect. The virtual camera component compiles and installs with the Windows installer, but it has not been run on a real Windows 11 machine. Streaming and cameras are not tried on real machines yet.

**Not in this build**
- Virtual camera on macOS and Linux. A virtual audio cable built into the app on Windows and macOS (it needs VB-CABLE or BlackHole).
- Installers are not code signed, so Windows and macOS show a warning on first start. See INSTALL.txt.
- macOS and Linux need ffmpeg installed for the picture side; on Windows it comes with the installer.

**Code signing policy**
- Not signed yet. We have applied for free code signing provided by SignPath.io, certificate by SignPath Foundation. Full policy: https://github.com/SpeakingColors/Streameowr#code-signing-policy
