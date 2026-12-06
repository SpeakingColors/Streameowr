Test build of the Streameowr app for Windows, macOS and Linux.

**Fixed in 0.7.1 (from the first test on a Mac)**
- The window always fits the screen it is on, and no longer moves when the theme changes.
- No microphone is connected at first start any more, so speakers next to an open mic cannot howl. Click a channel name to pick where its sound comes from.
- Buttons that rebuild the window or reopen a dialog (settings, themes, channel counts) now always respond.

**New in 0.7.0**
- Pictures: capture the whole screen, one window, a camera or a capture card; a second picture in a corner; text on screen.
- Recording to your Videos folder with up to four separate sound tracks.
- Streaming to Twitch or any RTMP address.
- The program picture in its own window or full screen.
- Updates are now signed: the app refuses an update file whose signature does not match.
- Linux: virtual outputs that other apps can record from.

**Tested so far**
- Recording a screen with text and two sound tracks works on Linux. Streaming, cameras, and everything on Windows and macOS have not been tried on real machines yet.

**Not in this build yet**
- A virtual camera. Visual effects on pads. The app's own virtual audio driver on Windows and macOS.
- Installers are not code signed, so Windows and macOS show a warning on first start. See INSTALL.txt.
- macOS and Linux need ffmpeg installed for the picture side; on Windows it comes with the installer.
