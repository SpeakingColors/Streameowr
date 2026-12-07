// Streameowr on macOS: sound of the whole computer, or of one app, through Core Audio process taps (macOS 14.2 or later).
// One app:      a CATapDescription that mixes down the app's process objects (the app and its helpers, found by the .app
//               bundle they run from) to stereo, made with AudioHardwareCreateProcessTap, inside a private aggregate device
//               whose IOProc writes the frames into the same lock-free ring as on Windows and Linux. The app is looked for
//               again every 1.5 seconds: when it starts, quits or starts a new helper, the tap is made again.
// System sound: a global stereo tap that leaves out Streameowr's own process, so the mix cannot feed back into itself.
// The tap is unmuted, so what the user hears does not change. macOS asks the user once for permission to record system
// audio (NSAudioCaptureUsageDescription in Info.plist); without it the tap is refused and the state says so.
// Compiled only on Apple, with ARC (see CMakeLists.txt).
#import <Foundation/Foundation.h>
#include <CoreAudio/CoreAudio.h>
#include <CoreAudio/AudioHardware.h>
#include <CoreAudio/AudioHardwareTapping.h>
#include <CoreAudio/CATapDescription.h>
#include <libproc.h>
#include <unistd.h>
#include <atomic>
#include <thread>
#include <vector>
#include <string>
#include <set>
#include <algorithm>
#include <cctype>
#include <memory>
#include "Loopback.h"

namespace smw {
namespace {
std::string lowerStr(std::string s) { for (auto& c : s) c = (char) std::tolower((unsigned char) c); return s; }
std::string normName(const std::string& in) { std::string n = lowerStr(in); while (! n.empty() && std::isspace((unsigned char) n.back())) n.pop_back(); while (! n.empty() && std::isspace((unsigned char) n.front())) n.erase(n.begin());
    if (n.size() > 4 && n.compare(n.size() - 4, 4, ".exe") == 0) n.resize(n.size() - 4); return n; }
// The name an app is known by: the outermost "Name.app" in its path, so a browser's helper processes count as the browser.
// Outside any app bundle: the program's file name.
std::string nameFromPath(const std::string& path) { const size_t at = path.find(".app/"); if (at != std::string::npos) { const size_t slash = path.rfind('/', at); return normName(path.substr(slash == std::string::npos ? 0 : slash + 1, at - (slash == std::string::npos ? 0 : slash + 1))); }
    const size_t slash = path.rfind('/'); return normName(slash == std::string::npos ? path : path.substr(slash + 1)); }

bool supported() { if (@available(macOS 14.2, *)) return true; return false; }

template <typename T> bool getProp(AudioObjectID obj, AudioObjectPropertySelector sel, T& out, UInt32 qSize = 0, const void* q = nullptr) {
    AudioObjectPropertyAddress a { sel, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain }; UInt32 size = sizeof(T); return AudioObjectGetPropertyData(obj, &a, qSize, q, &size, &out) == noErr; }

struct PInfo { AudioObjectID obj = kAudioObjectUnknown; pid_t pid = 0; std::string name; bool playing = false; bool app = false; };
API_AVAILABLE(macos(14.2)) std::vector<PInfo> processes() { std::vector<PInfo> r; AudioObjectPropertyAddress a { kAudioHardwarePropertyProcessObjectList, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain };
    UInt32 size = 0; if (AudioObjectGetPropertyDataSize(kAudioObjectSystemObject, &a, 0, nullptr, &size) != noErr || size == 0) return r; std::vector<AudioObjectID> ids(size / sizeof(AudioObjectID));
    if (AudioObjectGetPropertyData(kAudioObjectSystemObject, &a, 0, nullptr, &size, ids.data()) != noErr) return r; ids.resize(size / sizeof(AudioObjectID));
    for (AudioObjectID o : ids) { PInfo p; p.obj = o; if (! getProp(o, kAudioProcessPropertyPID, p.pid) || p.pid <= 0) continue; UInt32 run = 0; if (getProp(o, kAudioProcessPropertyIsRunningOutput, run)) p.playing = run != 0;
        char path[PROC_PIDPATHINFO_MAXSIZE] = {}; if (proc_pidpath(p.pid, path, sizeof(path)) > 0) { p.name = nameFromPath(path); p.app = std::string(path).find(".app/") != std::string::npos; }
        if (p.name.empty()) { CFStringRef b = nullptr; if (getProp(o, kAudioProcessPropertyBundleID, b) && b) { NSString* s = CFBridgingRelease(b); NSString* last = [[s componentsSeparatedByString:@"."] lastObject]; if (last.length) p.name = normName(last.UTF8String); } }
        if (! p.name.empty()) r.push_back(p); }
    return r; }
}

struct SmwLoopM { std::string app; std::atomic<bool> quit { false }, done { false }; std::atomic<int> state { 0 }; std::atomic<double> rate { 48000.0 };
    static constexpr unsigned N = 1u << 16; std::atomic<unsigned> w { 0 }, r { 0 }; std::vector<float> ring = std::vector<float>((size_t) N * 2, 0.0f);
    AudioObjectID tap = kAudioObjectUnknown, agg = kAudioObjectUnknown; AudioDeviceIOProcID proc = nullptr; bool nonInterleaved = false; UInt32 chans = 2; std::set<AudioObjectID> openFor; bool open = false;
    // Core Audio's IO thread: no locks, no allocation. The tap's stream is the last one (an aggregate device lists sub-devices first).
    static OSStatus ioProc(AudioObjectID, const AudioTimeStamp*, const AudioBufferList* in, const AudioTimeStamp*, AudioBufferList*, const AudioTimeStamp*, void* me) {
        auto* l = (SmwLoopM*) me; if (! in || in->mNumberBuffers == 0) return noErr; const float* L = nullptr; const float* R = nullptr; UInt32 step = 1, frames = 0;
        if (l->nonInterleaved && in->mNumberBuffers >= 2 && l->chans >= 2) { const AudioBuffer& a = in->mBuffers[in->mNumberBuffers - 2]; const AudioBuffer& b = in->mBuffers[in->mNumberBuffers - 1]; L = (const float*) a.mData; R = (const float*) b.mData; frames = std::min(a.mDataByteSize, b.mDataByteSize) / 4; }
        else { const AudioBuffer& a = in->mBuffers[in->mNumberBuffers - 1]; const UInt32 ch = std::max<UInt32>(1, a.mNumberChannels); L = (const float*) a.mData; R = ch > 1 ? L + 1 : L; step = ch; frames = a.mDataByteSize / (4 * ch); }
        if (! L || ! R || frames == 0) return noErr; const unsigned wp = l->w.load(std::memory_order_relaxed), space = N - (wp - l->r.load(std::memory_order_acquire)); if (frames > space) frames = space;
        for (UInt32 i = 0; i < frames; ++i) { const size_t k = (size_t) ((wp + i) & (N - 1)) * 2; l->ring[k] = L[i * step]; l->ring[k + 1] = R[i * step]; } l->w.store(wp + frames, std::memory_order_release); return noErr; }
    void close() { if (agg != kAudioObjectUnknown) { if (proc) { AudioDeviceStop(agg, proc); AudioDeviceDestroyIOProcID(agg, proc); proc = nullptr; } AudioHardwareDestroyAggregateDevice(agg); agg = kAudioObjectUnknown; }
        if (@available(macOS 14.2, *)) { if (tap != kAudioObjectUnknown) AudioHardwareDestroyProcessTap(tap); } tap = kAudioObjectUnknown; open = false; openFor.clear(); }
    // makes the tap, the aggregate device and the IOProc; returns the state to show (1 or 2 running, 4 failed, 5 no permission)
    API_AVAILABLE(macos(14.2)) int start(NSArray<NSNumber*>* procs, bool global, bool ownIncluded) { close();
        CATapDescription* d = global ? [[CATapDescription alloc] initStereoGlobalTapButExcludeProcesses:procs] : [[CATapDescription alloc] initStereoMixdownOfProcesses:procs]; if (! d) return 4;
        [d setName:@"Streameowr capture"]; [d setPrivate:YES]; [d setMuteBehavior:CATapUnmuted];
        if (AudioHardwareCreateProcessTap(d, &tap) != noErr || tap == kAudioObjectUnknown) { tap = kAudioObjectUnknown; return 4; }
        AudioStreamBasicDescription f {}; if (! getProp(tap, kAudioTapPropertyFormat, f) || f.mFormatID != kAudioFormatLinearPCM || ! (f.mFormatFlags & kAudioFormatFlagIsFloat) || f.mBitsPerChannel != 32) { close(); return 4; }
        nonInterleaved = (f.mFormatFlags & kAudioFormatFlagIsNonInterleaved) != 0; chans = std::max<UInt32>(1, f.mChannelsPerFrame);
        NSDictionary* desc = @{ @kAudioAggregateDeviceNameKey: @"Streameowr capture", @kAudioAggregateDeviceUIDKey: [[NSUUID UUID] UUIDString], @kAudioAggregateDeviceIsPrivateKey: @YES, @kAudioAggregateDeviceTapAutoStartKey: @NO,
            @kAudioAggregateDeviceTapListKey: @[ @{ @kAudioSubTapUIDKey: [[d UUID] UUIDString], @kAudioSubTapDriftCompensationKey: @YES } ] };
        if (AudioHardwareCreateAggregateDevice((__bridge CFDictionaryRef) desc, &agg) != noErr || agg == kAudioObjectUnknown) { agg = kAudioObjectUnknown; close(); return 4; }
        Float64 sr = f.mSampleRate; AudioObjectPropertyAddress ra { kAudioDevicePropertyNominalSampleRate, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain }; if (sr > 0) AudioObjectSetPropertyData(agg, &ra, 0, nullptr, sizeof(sr), &sr);
        Float64 now = 0; getProp(agg, kAudioDevicePropertyNominalSampleRate, now); rate.store(now > 1000 ? now : (sr > 1000 ? sr : 48000.0));
        // The first time, this is where macOS asks the user for permission (and may wait for the answer): until then the
        // channel says "no permission", which points the user at the question.
        state.store(5);
        if (AudioDeviceCreateIOProcID(agg, &SmwLoopM::ioProc, this, &proc) != noErr || ! proc) { proc = nullptr; close(); return 4; }
        // Without the permission the tap's description can be read but not written back (the check Chromium uses).
        { AudioObjectPropertyAddress da { kAudioTapPropertyDescription, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain }; void* got = nullptr; UInt32 size = sizeof(got);
            if (AudioObjectGetPropertyData(tap, &da, 0, nullptr, &size, &got) != noErr || ! got) { close(); return 5; } CATapDescription* back = CFBridgingRelease(got); void* put = (__bridge void*) back;
            if (AudioObjectSetPropertyData(tap, &da, 0, nullptr, sizeof(put), &put) != noErr) { close(); return 5; } }
        if (AudioDeviceStart(agg, proc) != noErr) { close(); return 4; } open = true; return ownIncluded ? 2 : 1; }
    void nap(int ms) { for (int i = 0; i < ms / 50 && ! quit.load(); ++i) usleep(50000); }
    void run() { if (@available(macOS 14.2, *)) { const pid_t me = getpid(); const bool system = app.empty(); int lastBad = 0;
            while (! quit.load()) { @autoreleasepool {
                if (system) { AudioObjectID mine = kAudioObjectUnknown; getProp(kAudioObjectSystemObject, kAudioHardwarePropertyTranslatePIDToProcessObject, mine, sizeof(me), &me);
                    const std::set<AudioObjectID> want { mine };
                    // (re)open when not running, or when our own process object appeared after the start, so it can be left out
                    if (! open || openFor != want) { if (lastBad && ! open) nap(lastBad == 5 ? 5000 : 3000); if (quit.load()) break;
                        NSArray* ex = mine != kAudioObjectUnknown ? @[ @(mine) ] : @[]; const int st = start(ex, true, mine == kAudioObjectUnknown); state.store(st); lastBad = open ? 0 : st; if (open) openFor = want; } }
                else { std::set<AudioObjectID> ids; for (auto& p : processes()) if (p.pid != me && p.name == app) ids.insert(p.obj);
                    if (ids.empty()) { if (open) close(); state.store(0); lastBad = 0; }
                    else if (! open || ids != openFor) { if (lastBad && ! open) nap(lastBad == 5 ? 5000 : 3000); if (quit.load()) break; NSMutableArray* arr = [NSMutableArray array]; for (auto o : ids) [arr addObject:@(o)];
                        const int st = start(arr, false, false); state.store(st); lastBad = open ? 0 : st; if (open) openFor = ids; } }
                } nap(1500); }
            close(); }
        state.store(0); } };

bool smwLoopSupported() { return supported(); }
std::string smwLoopWhyNot() { return supported() ? std::string() : std::string("needs macOS 14.2 or later"); }
std::vector<std::string> smwLoopApps() { std::vector<std::string> r; if (@available(macOS 14.2, *)) { @autoreleasepool { const pid_t me = getpid();
        for (auto& p : processes()) if (p.pid != me && (p.playing || p.app) && std::find(r.begin(), r.end(), p.name) == r.end()) r.push_back(p.name); } std::sort(r.begin(), r.end()); } return r; }
// The handle keeps one reference and the capture thread another. The first time, macOS may hold the thread inside Core Audio
// until the user answers the permission question, so stopping waits two seconds at most and then lets the thread end by
// itself (it closes its tap and frees what is left when it gets back). The audio thread has stopped pulling by then.
struct SmwLoopHandle { std::shared_ptr<SmwLoopM> l; };
void* smwLoopStart(const char* exeUtf8) { if (! supported()) return nullptr; auto* h = new SmwLoopHandle { std::make_shared<SmwLoopM>() }; if (exeUtf8 && *exeUtf8) h->l->app = normName(exeUtf8);
    std::shared_ptr<SmwLoopM> keep = h->l; std::thread([keep] { keep->run(); keep->done.store(true); }).detach(); return h; }
void smwLoopStop(void* hv) { auto* h = (SmwLoopHandle*) hv; if (! h) return; h->l->quit.store(true); for (int i = 0; i < 200 && ! h->l->done.load(); ++i) usleep(10000); delete h; }
int smwLoopPull(void* hv, float* out, int maxFrames) noexcept { auto* l = hv ? ((SmwLoopHandle*) hv)->l.get() : nullptr; if (! l || maxFrames <= 0) return 0; const unsigned rp = l->r.load(std::memory_order_relaxed), have = l->w.load(std::memory_order_acquire) - rp, n = std::min(have, (unsigned) maxFrames);
    for (unsigned i = 0; i < n; ++i) { const size_t k = (size_t) ((rp + i) & (SmwLoopM::N - 1)) * 2; out[i * 2] = l->ring[k]; out[i * 2 + 1] = l->ring[k + 1]; } l->r.store(rp + n, std::memory_order_release); return (int) n; }
double smwLoopRate(void* h) noexcept { return h ? ((SmwLoopHandle*) h)->l->rate.load() : 48000.0; }
int smwLoopState(void* h) noexcept { return h ? ((SmwLoopHandle*) h)->l->state.load() : 0; }
int smwLoopSelfTest(std::string& rep) { int bad = 0; std::string r;
    const bool n1 = nameFromPath("/Applications/Google Chrome.app/Contents/Frameworks/Google Chrome Framework.framework/Versions/A/Helpers/Google Chrome Helper.app/Contents/MacOS/Google Chrome Helper") == "google chrome";
    const bool n2 = nameFromPath("/Applications/Spotify.app/Contents/MacOS/Spotify") == "spotify" && nameFromPath("/usr/local/bin/mpv") == "mpv" && normName("Spotify.EXE") == "spotify";
    r += std::string("names from paths ") + (n1 && n2 ? "ok" : "WRONG"); bad += n1 && n2 ? 0 : 1;
    NSOperatingSystemVersion v = [[NSProcessInfo processInfo] operatingSystemVersion]; const bool want = v.majorVersion > 14 || (v.majorVersion == 14 && v.minorVersion >= 2);
    r += "; macOS " + std::to_string((int) v.majorVersion) + "." + std::to_string((int) v.minorVersion) + ", capture " + (supported() ? "supported" : "not supported") + (want == supported() ? " (right)" : " (WRONG)"); bad += want == supported() ? 0 : 1;
    rep = r; return bad; }
}
