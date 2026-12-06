// Windows-only helpers for the picture desk: start ffmpeg with pipes, and list window titles.
// Kept apart from the rest so windows.h never meets the JUCE names.
#include <juce_core/juce_core.h>
#if JUCE_WINDOWS
#ifndef NOMINMAX
 #define NOMINMAX
#endif
#include <windows.h>
#include <string>
namespace smw {
void* smwProcStart(const juce::String& cmd, const juce::String& logPath, void** hIn, void** hOut) {
    SECURITY_ATTRIBUTES sa { sizeof(sa), nullptr, TRUE }; HANDLE inR = nullptr, inW = nullptr, outR = nullptr, outW = nullptr;
    if (! CreatePipe(&inR, &inW, &sa, 1 << 20)) return nullptr; if (! CreatePipe(&outR, &outW, &sa, 1 << 20)) { CloseHandle(inR); CloseHandle(inW); return nullptr; }
    SetHandleInformation(inW, HANDLE_FLAG_INHERIT, 0); SetHandleInformation(outR, HANDLE_FLAG_INHERIT, 0);
    HANDLE hLog = CreateFileW(logPath.toWideCharPointer(), GENERIC_WRITE, FILE_SHARE_READ, &sa, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    STARTUPINFOW si {}; si.cb = sizeof(si); si.dwFlags = STARTF_USESTDHANDLES; si.hStdInput = inR; si.hStdOutput = outW; si.hStdError = hLog; PROCESS_INFORMATION pi {};
    std::wstring w = cmd.toWideCharPointer(); const BOOL ok = CreateProcessW(nullptr, w.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
    CloseHandle(inR); CloseHandle(outW); if (hLog != INVALID_HANDLE_VALUE) CloseHandle(hLog);
    if (! ok) { CloseHandle(inW); CloseHandle(outR); return nullptr; } CloseHandle(pi.hThread); *hIn = inW; *hOut = outR; return pi.hProcess; }
bool smwWrite(void* h, const void* d, size_t n) { DWORD w = 0; const char* p = (const char*) d; while (n > 0) { if (! WriteFile((HANDLE) h, p, (DWORD) n, &w, nullptr)) return false; p += w; n -= w; } return true; }
int smwRead(void* h, void* d, int n) { DWORD r = 0; return ReadFile((HANDLE) h, d, (DWORD) n, &r, nullptr) ? (int) r : -1; }
bool smwRunning(void* proc) { return WaitForSingleObject((HANDLE) proc, 0) == WAIT_TIMEOUT; }
void smwClose(void* h) { CloseHandle((HANDLE) h); }
void smwStopProc(void* proc) { if (WaitForSingleObject((HANDLE) proc, 1500) == WAIT_TIMEOUT) TerminateProcess((HANDLE) proc, 0); CloseHandle((HANDLE) proc); }
static BOOL CALLBACK enumProc(HWND h, LPARAM lp) { if (! IsWindowVisible(h) || GetWindow(h, GW_OWNER) != nullptr) return TRUE; wchar_t t[256]; if (GetWindowTextW(h, t, 256) <= 0) return TRUE; const juce::String s(t); if (s != "Streameowr" && s != "Program Manager") ((juce::StringArray*) lp)->add(s); return TRUE; }
juce::StringArray smwWindowTitles() { juce::StringArray r; EnumWindows(enumProc, (LPARAM) &r); return r; }
}
#endif
