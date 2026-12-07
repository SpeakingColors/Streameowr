// Streameowr: sound of the whole computer, or of one running app, without any driver.
// Plain C++ on purpose: no OS header may be included here.
//   Windows: ProcWin.cpp (WASAPI process loopback), the only file that includes windows.h.
//   macOS:   LoopbackMac.mm (Core Audio process taps, macOS 14.2 or later).
//   Linux:   LoopbackLinux.cpp (PipeWire tools pw-record, pw-link and pw-dump; PulseAudio tools pactl and parec as a fallback).
// Where none of these work, smwLoopSupported() says no and smwLoopWhyNot() says why.
// App names are lower case and saved without ".exe", so "app:spotify.exe" from a Windows scene finds "spotify" on Linux or macOS.
#pragma once
#include <string>
#include <vector>
namespace smw {
// true where the capture can work at all
bool smwLoopSupported();
// macOS and Linux only: a short reason when smwLoopSupported() is false (for example "needs macOS 14.2 or later"), else empty
std::string smwLoopWhyNot();
// names (lower case, UTF-8; Windows: the exe name, for example "spotify.exe"; macOS: the app's name; Linux: the program's
// binary name) of the apps that have a sound stream right now
std::vector<std::string> smwLoopApps();
// Starts a capture thread. exeUtf8 empty or null: system sound (everything the computer plays, without Streameowr itself
// where the system allows it). Otherwise: the sound of that app and the processes it started. The app does not have to
// run yet: the thread waits for it, and finds it again when it is restarted. Returns null where not supported.
void* smwLoopStart(const char* exeUtf8);
void smwLoopStop(void* h);
// Lock-free and wait-free: copies up to maxFrames stereo frames (left, right, left, right...) and returns how many.
// Safe to call from the audio thread while the capture thread writes.
int smwLoopPull(void* h, float* interleavedStereo, int maxFrames) noexcept;
// sample rate of the frames smwLoopPull gives
double smwLoopRate(void* h) noexcept;
// 0 waiting (app not running), 1 capturing, 2 capturing everything including Streameowr's own output,
// 3 this Windows cannot capture one app (needs Windows 10 build 20348 or Windows 11),
// 4 the app was found but the capture could not start (it is tried again),
// 5 macOS: no permission to capture sound (System Settings, Privacy and Security)
int smwLoopState(void* h) noexcept;
// macOS and Linux only: checks of the parts that need no sound hardware (parsing recorded tool output, command lines).
// Returns the number of failures and writes a one-line report.
int smwLoopSelfTest(std::string& report);
}
