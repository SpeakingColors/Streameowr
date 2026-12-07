// Windows-only helpers for the picture desk: start ffmpeg with pipes, and list window titles.
// Kept apart from the rest so windows.h never meets the JUCE names.
#include <juce_core/juce_core.h>
#include "Loopback.h"
#if JUCE_WINDOWS
#ifndef NOMINMAX
 #define NOMINMAX
#endif
#include <windows.h>
#include <string>
#include <mfapi.h>
#include <mfidl.h>
#include <mfvirtualcamera.h>
#include <mmreg.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <audiopolicy.h>
#include <audioclientactivationparams.h>
#include <tlhelp32.h>
#include <objidl.h>
#include <atomic>
#include <thread>
#include <vector>
#include <algorithm>
#include <cwctype>
#pragma comment(lib, "mmdevapi")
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
    STARTUPINFOEXW si {}; si.StartupInfo.cb = sizeof(si); si.StartupInfo.dwFlags = STARTF_USESTDHANDLES; si.StartupInfo.hStdInput = inR; si.StartupInfo.hStdOutput = outW; si.StartupInfo.hStdError = hLog; PROCESS_INFORMATION pi {};
    // The child inherits only its own three handles. Without this list it would inherit every inheritable handle of the app at that moment, for example
    // the pipe ends of an ffmpeg started at the same time from another thread; a browser kept running would then hold ffmpeg's output open forever.
    HANDLE list[3] = { inR, outW, hLog }; const DWORD nList = hLog != INVALID_HANDLE_VALUE ? 3 : 2; SIZE_T sz = 0; InitializeProcThreadAttributeList(nullptr, 1, 0, &sz); std::vector<char> al(sz > 0 ? sz : 1);
    const bool useList = sz > 0 && InitializeProcThreadAttributeList((LPPROC_THREAD_ATTRIBUTE_LIST) al.data(), 1, 0, &sz) && UpdateProcThreadAttribute((LPPROC_THREAD_ATTRIBUTE_LIST) al.data(), 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, list, nList * sizeof(HANDLE), nullptr, nullptr);
    if (useList) si.lpAttributeList = (LPPROC_THREAD_ATTRIBUTE_LIST) al.data();
    std::wstring w = cmd.toWideCharPointer(); const BOOL ok = CreateProcessW(nullptr, w.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW | (useList ? EXTENDED_STARTUPINFO_PRESENT : 0), nullptr, nullptr, &si.StartupInfo, &pi); if (useList) DeleteProcThreadAttributeList((LPPROC_THREAD_ATTRIBUTE_LIST) al.data());
    CloseHandle(inR); CloseHandle(outW); if (hLog != INVALID_HANDLE_VALUE) CloseHandle(hLog);
    if (! ok) { CloseHandle(inW); CloseHandle(outR); return nullptr; } CloseHandle(pi.hThread); *hIn = inW; *hOut = outR; return pi.hProcess; }
bool smwWrite(void* h, const void* d, size_t n) { DWORD w = 0; const char* p = (const char*) d; while (n > 0) { if (! WriteFile((HANDLE) h, p, (DWORD) n, &w, nullptr)) return false; p += w; n -= w; } return true; }
int smwRead(void* h, void* d, int n) { DWORD r = 0; return ReadFile((HANDLE) h, d, (DWORD) n, &r, nullptr) ? (int) r : -1; }
bool smwRunning(void* proc) { return WaitForSingleObject((HANDLE) proc, 0) == WAIT_TIMEOUT; }
void smwClose(void* h) { CloseHandle((HANDLE) h); }
static std::atomic<int> lastStop { 0 };   // how the last stop went, for the picture test: 1 it had ended (after "q"), 4 it had to be killed
int smwLastStop() { return lastStop.load(); }
void smwStopProc(void* proc) { HANDLE p = (HANDLE) proc; lastStop = 1; if (WaitForSingleObject(p, 1500) == WAIT_TIMEOUT) { TerminateProcess(p, 0); lastStop = 4; } CloseHandle(p); }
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
// Each entry: window handle (decimal), tab, program file name, tab, title. The handle lets ffmpeg's Windows.Graphics.Capture source follow a window whose title keeps changing (a browser tab, a video).
static BOOL CALLBACK enumProc2(HWND h, LPARAM lp) { if (! IsWindowVisible(h) || GetWindow(h, GW_OWNER) != nullptr) return TRUE; wchar_t t[256]; if (GetWindowTextW(h, t, 256) <= 0) return TRUE; const juce::String title(t); if (title == "Streameowr" || title == "Program Manager") return TRUE;
    DWORD pid = 0; GetWindowThreadProcessId(h, &pid); juce::String exe; if (HANDLE ph = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid)) { wchar_t buf[MAX_PATH]; DWORD n = MAX_PATH; if (QueryFullProcessImageNameW(ph, 0, buf, &n)) exe = juce::File(juce::String(buf)).getFileName(); CloseHandle(ph); }
    ((juce::StringArray*) lp)->add(juce::String((juce::int64) (juce::pointer_sized_int) h) + "\t" + exe + "\t" + title); return TRUE; }
juce::StringArray smwWindowList() { juce::StringArray r; EnumWindows(enumProc2, (LPARAM) &r); return r; }

// ---- sound of the whole PC or of one app, without a driver (WASAPI loopback) ----
// One app: process loopback, ActivateAudioInterfaceAsync on VIRTUAL_AUDIO_DEVICE_PROCESS_LOOPBACK with the app's process id and
// PROCESS_LOOPBACK_MODE_INCLUDE_TARGET_PROCESS_TREE. Needs Windows 10 build 20348 or Windows 11.
// System sound: the same call with our own process id and PROCESS_LOOPBACK_MODE_EXCLUDE_TARGET_PROCESS_TREE, which gives everything
// except what Streameowr itself plays, so the mix cannot feed back into itself. Where that is refused (older Windows 10) it falls back
// to the classic loopback of the default output device, which does include our own output.
namespace {
const GUID kSubFloat = { 0x00000003, 0x0000, 0x0010, { 0x80, 0x00, 0x00, 0xaa, 0x00, 0x38, 0x9b, 0x71 } };
struct CoInit { HRESULT hr; CoInit() { hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED); } ~CoInit() { if (SUCCEEDED(hr)) CoUninitialize(); } };
struct PInfo { DWORD pid, parent; std::wstring exe; };
std::vector<PInfo> procList() { std::vector<PInfo> r; HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0); if (s == INVALID_HANDLE_VALUE) return r; PROCESSENTRY32W pe {}; pe.dwSize = sizeof(pe);
    if (Process32FirstW(s, &pe)) do { std::wstring n = pe.szExeFile; for (auto& c : n) c = (wchar_t) std::towlower((wint_t) c); r.push_back({ pe.th32ProcessID, pe.th32ParentProcessID, n }); } while (Process32NextW(s, &pe));
    CloseHandle(s); return r; }
// process ids that have a sound session on any active output device (not the system sounds, not ourselves)
std::vector<DWORD> sessionPids() { std::vector<DWORD> r; IMMDeviceEnumerator* en = nullptr; if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator), (void**) &en)) || ! en) return r;
    IMMDeviceCollection* col = nullptr; if (SUCCEEDED(en->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE, &col)) && col) { UINT nd = 0; col->GetCount(&nd);
        for (UINT d = 0; d < nd; ++d) { IMMDevice* dev = nullptr; if (FAILED(col->Item(d, &dev)) || ! dev) continue; IAudioSessionManager2* mgr = nullptr;
            if (SUCCEEDED(dev->Activate(__uuidof(IAudioSessionManager2), CLSCTX_ALL, nullptr, (void**) &mgr)) && mgr) { IAudioSessionEnumerator* se = nullptr;
                if (SUCCEEDED(mgr->GetSessionEnumerator(&se)) && se) { int ns = 0; se->GetCount(&ns);
                    for (int i = 0; i < ns; ++i) { IAudioSessionControl* c = nullptr; if (FAILED(se->GetSession(i, &c)) || ! c) continue; IAudioSessionControl2* c2 = nullptr;
                        if (SUCCEEDED(c->QueryInterface(__uuidof(IAudioSessionControl2), (void**) &c2)) && c2) { DWORD pid = 0; if (c2->IsSystemSoundsSession() != S_OK && SUCCEEDED(c2->GetProcessId(&pid)) && pid != 0 && pid != GetCurrentProcessId()) r.push_back(pid); c2->Release(); }
                        c->Release(); }
                    se->Release(); }
                mgr->Release(); }
            dev->Release(); }
        col->Release(); }
    en->Release(); return r; }
// The process to capture for an exe name: the topmost process of that name (its children are captured with it), and
// when several copies run, the one that has a sound session.
DWORD findRoot(const std::wstring& exe) { const auto procs = procList(); auto find = [&procs] (DWORD pid) -> const PInfo* { for (auto& p : procs) if (p.pid == pid) return &p; return nullptr; };
    auto rootOf = [&] (const PInfo* p) { for (int guard = 0; guard < 64; ++guard) { const PInfo* up = find(p->parent); if (! up || up == p || up->exe != exe) break; p = up; } return p->pid; };
    for (DWORD pid : sessionPids()) if (auto* p = find(pid)) if (p->exe == exe) return rootOf(p);
    for (auto& p : procs) if (p.exe == exe) return rootOf(&p); return 0; }
bool pidRuns(DWORD pid, const std::wstring& exe) { for (auto& p : procList()) if (p.pid == pid && p.exe == exe) return true; return false; }
// told by Windows when the audio client is ready; agile, so it may be called on any thread
struct ActDone : IActivateAudioInterfaceCompletionHandler, IAgileObject { LONG rc = 1; HANDLE ev = CreateEventW(nullptr, TRUE, FALSE, nullptr); AUDIOCLIENT_ACTIVATION_PARAMS ap {}; PROPVARIANT pv {};
    virtual ~ActDone() { if (ev) CloseHandle(ev); }
    STDMETHODIMP QueryInterface(REFIID id, void** out) override { if (! out) return E_POINTER; if (IsEqualIID(id, __uuidof(IUnknown)) || IsEqualIID(id, __uuidof(IActivateAudioInterfaceCompletionHandler))) *out = static_cast<IActivateAudioInterfaceCompletionHandler*>(this); else if (IsEqualIID(id, __uuidof(IAgileObject))) *out = static_cast<IAgileObject*>(this); else { *out = nullptr; return E_NOINTERFACE; } AddRef(); return S_OK; }
    STDMETHODIMP_(ULONG) AddRef() override { return (ULONG) InterlockedIncrement(&rc); }
    STDMETHODIMP_(ULONG) Release() override { const LONG n = InterlockedDecrement(&rc); if (n == 0) delete this; return (ULONG) n; }
    STDMETHODIMP ActivateCompleted(IActivateAudioInterfaceAsyncOperation*) override { SetEvent(ev); return S_OK; } };
HRESULT activateProcess(DWORD pid, bool include, IAudioClient** out) { *out = nullptr; auto* h = new ActDone(); h->ap.ActivationType = AUDIOCLIENT_ACTIVATION_TYPE_PROCESS_LOOPBACK; h->ap.ProcessLoopbackParams.TargetProcessId = pid;
    h->ap.ProcessLoopbackParams.ProcessLoopbackMode = include ? PROCESS_LOOPBACK_MODE_INCLUDE_TARGET_PROCESS_TREE : PROCESS_LOOPBACK_MODE_EXCLUDE_TARGET_PROCESS_TREE; h->pv.vt = VT_BLOB; h->pv.blob.cbSize = sizeof(h->ap); h->pv.blob.pBlobData = (BYTE*) &h->ap;
    IActivateAudioInterfaceAsyncOperation* op = nullptr; HRESULT hr = ActivateAudioInterfaceAsync(VIRTUAL_AUDIO_DEVICE_PROCESS_LOOPBACK, __uuidof(IAudioClient), &h->pv, h, &op);
    if (SUCCEEDED(hr)) { if (WaitForSingleObject(h->ev, 8000) != WAIT_OBJECT_0 || ! op) hr = E_FAIL; else { HRESULT res = E_FAIL; IUnknown* unk = nullptr; hr = op->GetActivateResult(&res, &unk); if (SUCCEEDED(hr)) hr = res; if (SUCCEEDED(hr)) hr = unk ? unk->QueryInterface(__uuidof(IAudioClient), (void**) out) : E_FAIL; if (unk) unk->Release(); } }
    if (op) op->Release(); h->Release(); return hr; }
}
struct SmwLoop { std::wstring exe; std::thread th; HANDLE stop = nullptr; std::atomic<int> state { 0 }; std::atomic<double> rate { 48000.0 }; bool noProc = false;
    // one writer (the capture thread), one reader (the audio thread): the positions only ever grow, and wrap by the mask
    static constexpr unsigned N = 1u << 16; std::atomic<unsigned> w { 0 }, r { 0 }; std::vector<float> ring = std::vector<float>((size_t) N * 2, 0.0f);
    int ch = 2, bits = 32, align = 8; bool flt = true;
    void setFmt(const WAVEFORMATEX* f) { ch = f->nChannels; bits = f->wBitsPerSample; align = f->nBlockAlign; flt = f->wFormatTag == WAVE_FORMAT_IEEE_FLOAT || (f->wFormatTag == WAVE_FORMAT_EXTENSIBLE && f->cbSize >= 22 && IsEqualGUID(((const WAVEFORMATEXTENSIBLE*) f)->SubFormat, kSubFloat) != 0); }
    float sample(const BYTE* p) const { if (flt && bits == 32) { float v; memcpy(&v, p, 4); return v; } if (bits == 16) { short v; memcpy(&v, p, 2); return (float) v / 32768.0f; } if (bits == 24) { const int v = (int) ((unsigned) p[0] << 8 | (unsigned) p[1] << 16 | (unsigned) p[2] << 24) >> 8; return (float) v / 8388608.0f; } if (bits == 32) { int v; memcpy(&v, p, 4); return (float) ((double) v / 2147483648.0); } return 0.0f; }
    void deliver(const BYTE* d, unsigned frames, bool silent) { const unsigned wp = w.load(std::memory_order_relaxed), space = N - (wp - r.load(std::memory_order_acquire)); if (frames > space) frames = space; const int bytes = bits / 8;
        for (unsigned i = 0; i < frames; ++i) { float l = 0.0f, rr = 0.0f; if (! silent && d) { const BYTE* p = d + (size_t) i * (size_t) align; l = sample(p); rr = ch > 1 ? sample(p + bytes) : l; } const size_t k = (size_t) ((wp + i) & (N - 1)) * 2; ring[k] = l; ring[k + 1] = rr; }
        w.store(wp + frames, std::memory_order_release); }
    bool stopping(DWORD ms = 0) const { return WaitForSingleObject(stop, ms) == WAIT_OBJECT_0; }
    // Runs until the stop is asked, the watched process ends, or the stream breaks. Returns false if it could not start at all.
    bool capture(IAudioClient* cl, const WAVEFORMATEX* wf, DWORD flags, DWORD pid, int runState) { HANDLE ev = CreateEventW(nullptr, FALSE, FALSE, nullptr); bool useEv = true;
        HRESULT hr = cl->Initialize(AUDCLNT_SHAREMODE_SHARED, flags | AUDCLNT_STREAMFLAGS_EVENTCALLBACK, 2000000, 0, wf, nullptr);
        if (FAILED(hr)) { useEv = false; hr = cl->Initialize(AUDCLNT_SHAREMODE_SHARED, flags, 2000000, 0, wf, nullptr); }   // Windows 10 before 1703 has no event driven loopback: poll instead
        if (SUCCEEDED(hr) && useEv) hr = cl->SetEventHandle(ev); IAudioCaptureClient* cap = nullptr; if (SUCCEEDED(hr)) hr = cl->GetService(__uuidof(IAudioCaptureClient), (void**) &cap); if (SUCCEEDED(hr)) hr = cl->Start(); const bool started = SUCCEEDED(hr) && cap != nullptr;
        if (started) { setFmt(wf); rate.store((double) wf->nSamplesPerSec); state.store(runState); HANDLE hs[2] = { stop, ev }; ULONGLONG lastLook = GetTickCount64();
            for (;;) { const DWORD wr = useEv ? WaitForMultipleObjects(2, hs, FALSE, 20) : WaitForSingleObject(stop, 8); if (wr == WAIT_OBJECT_0 || wr == WAIT_FAILED) break; bool broken = false;
                for (;;) { UINT32 pk = 0; if (FAILED(cap->GetNextPacketSize(&pk))) { broken = true; break; } if (pk == 0) break; BYTE* d = nullptr; UINT32 fr = 0; DWORD fl = 0; if (FAILED(cap->GetBuffer(&d, &fr, &fl, nullptr, nullptr))) { broken = true; break; } deliver(d, fr, (fl & AUDCLNT_BUFFERFLAGS_SILENT) != 0); cap->ReleaseBuffer(fr); }
                if (broken) break; if (pid != 0 && GetTickCount64() - lastLook > 2000) { lastLook = GetTickCount64(); if (! pidRuns(pid, exe)) break; } }
            cl->Stop(); }
        if (cap) cap->Release(); CloseHandle(ev); state.store(0); return started; }
    void run() { const CoInit co;
        while (! stopping()) {
            if (exe.empty()) { WAVEFORMATEXTENSIBLE wf = floatFormat(); IAudioClient* cl = nullptr; bool ran = false;
                if (! noProc) { if (SUCCEEDED(activateProcess(GetCurrentProcessId(), false, &cl)) && cl) ran = capture(cl, &wf.Format, AUDCLNT_STREAMFLAGS_LOOPBACK | AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY, 0, 1); if (cl) cl->Release(); if (! ran) noProc = true; }
                if (noProc && ! stopping()) { IMMDeviceEnumerator* en = nullptr; IMMDevice* dev = nullptr; IAudioClient* dc = nullptr; WAVEFORMATEX* mix = nullptr;
                    if (SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator), (void**) &en)) && en && SUCCEEDED(en->GetDefaultAudioEndpoint(eRender, eConsole, &dev)) && dev && SUCCEEDED(dev->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, (void**) &dc)) && dc && SUCCEEDED(dc->GetMixFormat(&mix)) && mix) capture(dc, mix, AUDCLNT_STREAMFLAGS_LOOPBACK, 0, 2);
                    if (mix) CoTaskMemFree(mix); if (dc) dc->Release(); if (dev) dev->Release(); if (en) en->Release(); } }
            else { const DWORD pid = findRoot(exe); if (pid == 0) { if (state.load() != 3) state.store(0); }
                else { WAVEFORMATEXTENSIBLE wf = floatFormat(); IAudioClient* cl = nullptr; bool ran = false;
                    if (SUCCEEDED(activateProcess(pid, true, &cl)) && cl) ran = capture(cl, &wf.Format, AUDCLNT_STREAMFLAGS_LOOPBACK | AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY, pid, 1); if (cl) cl->Release(); if (! ran) state.store(3); } }
            if (stopping(1500)) break; } }
    static WAVEFORMATEXTENSIBLE floatFormat() { WAVEFORMATEXTENSIBLE f {}; f.Format.wFormatTag = WAVE_FORMAT_EXTENSIBLE; f.Format.nChannels = 2; f.Format.nSamplesPerSec = 48000; f.Format.wBitsPerSample = 32; f.Format.nBlockAlign = 8; f.Format.nAvgBytesPerSec = 48000 * 8; f.Format.cbSize = 22; f.Samples.wValidBitsPerSample = 32; f.dwChannelMask = 0x3;   /* front left and right */ f.SubFormat = kSubFloat; return f; } };
bool smwLoopSupported() { return true; }
std::vector<std::string> smwLoopApps() { std::vector<std::string> r; const CoInit co; const auto procs = procList(); for (DWORD pid : sessionPids()) for (auto& p : procs) if (p.pid == pid && ! p.exe.empty()) { const std::string s = juce::String(p.exe.c_str()).toStdString(); if (std::find(r.begin(), r.end(), s) == r.end()) r.push_back(s); break; } std::sort(r.begin(), r.end()); return r; }
void* smwLoopStart(const char* exeUtf8) { auto* l = new SmwLoop(); if (exeUtf8 && *exeUtf8) l->exe = juce::String(juce::CharPointer_UTF8(exeUtf8)).toLowerCase().toWideCharPointer(); l->stop = CreateEventW(nullptr, TRUE, FALSE, nullptr); l->th = std::thread([l] { l->run(); }); return l; }
void smwLoopStop(void* h) { auto* l = (SmwLoop*) h; if (! l) return; SetEvent(l->stop); if (l->th.joinable()) l->th.join(); CloseHandle(l->stop); delete l; }
int smwLoopPull(void* h, float* out, int maxFrames) noexcept { auto* l = (SmwLoop*) h; if (! l || maxFrames <= 0) return 0; const unsigned rp = l->r.load(std::memory_order_relaxed), have = l->w.load(std::memory_order_acquire) - rp, n = std::min(have, (unsigned) maxFrames);
    for (unsigned i = 0; i < n; ++i) { const size_t k = (size_t) ((rp + i) & (SmwLoop::N - 1)) * 2; out[i * 2] = l->ring[k]; out[i * 2 + 1] = l->ring[k + 1]; } l->r.store(rp + n, std::memory_order_release); return (int) n; }
double smwLoopRate(void* h) noexcept { return h ? ((SmwLoop*) h)->rate.load() : 48000.0; }
int smwLoopState(void* h) noexcept { return h ? ((SmwLoop*) h)->state.load() : 0; }
}
#elif ! JUCE_LINUX && ! JUCE_BSD && ! JUCE_MAC
// other systems: no capture (Linux: LoopbackLinux.cpp, macOS: LoopbackMac.mm)
namespace smw {
bool smwLoopSupported() { return false; }
std::string smwLoopWhyNot() { return "not on this system"; }
int smwLoopSelfTest(std::string& r) { r = "no capture on this system"; return 0; }
std::vector<std::string> smwLoopApps() { return {}; }
void* smwLoopStart(const char*) { return nullptr; }
void smwLoopStop(void*) {}
int smwLoopPull(void*, float*, int) noexcept { return 0; }
double smwLoopRate(void*) noexcept { return 48000.0; }
int smwLoopState(void*) noexcept { return 0; }
}
#endif
