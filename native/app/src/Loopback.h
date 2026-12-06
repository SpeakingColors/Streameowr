// Streameowr: sound of the whole PC, or of one running app, without any driver (Windows only).
// Plain C++ on purpose: the Windows code lives in ProcWin.cpp, the only file that includes windows.h.
// On macOS and Linux these functions exist but do nothing, and smwLoopSupported() says no.
#pragma once
#include <string>
#include <vector>
namespace smw {
// true where the capture can work at all (Windows)
bool smwLoopSupported();
// exe names (lower case, UTF-8, for example "spotify.exe") of the apps that have a sound session right now
std::vector<std::string> smwLoopApps();
// Starts a capture thread. exeUtf8 empty or null: system sound (everything the PC plays, without Streameowr itself
// where Windows allows it). Otherwise: the sound of that app and the processes it started. The app does not have to
// run yet: the thread waits for it, and finds it again when it is restarted. Returns null where not supported.
void* smwLoopStart(const char* exeUtf8);
void smwLoopStop(void* h);
// Lock-free and wait-free: copies up to maxFrames stereo frames (left, right, left, right...) and returns how many.
// Safe to call from the audio thread while the capture thread writes.
int smwLoopPull(void* h, float* interleavedStereo, int maxFrames) noexcept;
// sample rate of the frames smwLoopPull gives
double smwLoopRate(void* h) noexcept;
// 0 waiting (app not running), 1 capturing, 2 capturing the whole default output device (older Windows: Streameowr's
// own output is included), 3 this Windows cannot capture one app (needs Windows 10 build 20348 or Windows 11)
int smwLoopState(void* h) noexcept;
}
