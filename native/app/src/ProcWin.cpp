// Windows-only helpers for the picture desk: start ffmpeg with pipes, and list window titles.
// Kept apart from the rest so windows.h never meets the JUCE names.
#include <juce_core/juce_core.h>
#if JUCE_WINDOWS
#ifndef NOMINMAX
 #define NOMINMAX
#endif
#include <windows.h>
#include <string>
#include <mfapi.h>
#include <mfidl.h>
#include <mfvirtualcamera.h>
#pragma comment(lib, "mfplat")
#pragma comment(lib, "mfsensorgroup")
#pragma comment(lib, "mfuuid")
#pragma comment(lib, "ole32")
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
void* smwPipeCreate(const juce::String& name) { HANDLE h = CreateNamedPipeW(name.toWideCharPointer(), PIPE_ACCESS_OUTBOUND, PIPE_TYPE_BYTE | PIPE_WAIT, 1, 1 << 22, 0, 0, nullptr); return h == INVALID_HANDLE_VALUE ? nullptr : h; }
bool smwPipeConnect(void* h) { return ConnectNamedPipe((HANDLE) h, nullptr) || GetLastError() == ERROR_PIPE_CONNECTED; }
void smwPipeUnblock(const juce::String& name) { HANDLE c = CreateFileW(name.toWideCharPointer(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr); if (c != INVALID_HANDLE_VALUE) CloseHandle(c); }
// ---- virtual camera: the app writes the program picture into a shared file; Windows shows it as a camera named Streameowr ----
struct SmwCam { IMFVirtualCamera* cam = nullptr; HANDLE file = INVALID_HANDLE_VALUE; HANDLE map = nullptr; BYTE* view = nullptr; UINT w = 0, h = 0, seq = 0; };
void smwCamStop(void* p) { auto* c = (SmwCam*) p; if (! c) return; if (c->cam) { c->cam->Remove(); c->cam->Shutdown(); c->cam->Release(); } if (c->view) UnmapViewOfFile(c->view); if (c->map) CloseHandle(c->map); if (c->file != INVALID_HANDLE_VALUE) CloseHandle(c->file); delete c; }
void* smwCamStart(int w, int h, const juce::String& clsid, juce::String& err) { auto* c = new SmwCam(); c->w = (UINT) w; c->h = (UINT) h; wchar_t base[MAX_PATH]; ExpandEnvironmentStringsW(L"%ProgramData%\\Studio 87", base, MAX_PATH); CreateDirectoryW(base, nullptr); std::wstring dir = std::wstring(base) + L"\\Streameowr"; CreateDirectoryW(dir.c_str(), nullptr); const std::wstring path = dir + L"\\camera.bin";
    c->file = CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr); if (c->file == INVALID_HANDLE_VALUE) { err = "Could not create the camera file"; smwCamStop(c); return nullptr; }
    const DWORD size = 16 + (DWORD) (w * h * 4); c->map = CreateFileMappingW(c->file, nullptr, PAGE_READWRITE, 0, size, nullptr); c->view = c->map ? (BYTE*) MapViewOfFile(c->map, FILE_MAP_WRITE, 0, 0, size) : nullptr; if (! c->view) { err = "Could not map the camera file"; smwCamStop(c); return nullptr; }
    UINT* hd = (UINT*) c->view; hd[0] = 0x43574D53; hd[1] = (UINT) w; hd[2] = (UINT) h; hd[3] = 0;
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); HRESULT hr = MFStartup(MF_VERSION); if (SUCCEEDED(hr)) hr = MFCreateVirtualCamera(MFVirtualCameraType_SoftwareCameraSource, MFVirtualCameraLifetime_Session, MFVirtualCameraAccess_CurrentUser, L"Streameowr", clsid.toWideCharPointer(), nullptr, 0, &c->cam); if (SUCCEEDED(hr)) hr = c->cam->Start(nullptr);
    if (FAILED(hr)) { err = "Windows could not start the virtual camera (code 0x" + juce::String::toHexString((int) hr) + "). It needs Windows 11."; smwCamStop(c); return nullptr; } return c; }
void smwCamFrame(void* p, const void* bgra) { auto* c = (SmwCam*) p; if (! c || ! c->view) return; memcpy(c->view + 16, bgra, (size_t) c->w * c->h * 4); ((UINT*) c->view)[3] = ++c->seq; }
juce::StringArray smwWindowTitles() { juce::StringArray r; EnumWindows(enumProc, (LPARAM) &r); return r; }
}
#endif
