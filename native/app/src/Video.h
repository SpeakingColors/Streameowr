// Streameowr picture desk: ffmpeg does the capturing, mixing of pictures, recording and streaming; the app feeds it sound.
#pragma once
#include "Engine.h"
#if ! JUCE_WINDOWS
 #include <sys/stat.h>
 #include <unistd.h>
 #include <signal.h>
 #include <fcntl.h>
 #include <sys/wait.h>
#endif
#if JUCE_LINUX
 #include <sys/ioctl.h>
 #include <linux/videodev2.h>
#endif
namespace smw {
#if JUCE_WINDOWS
// implemented in ProcWin.cpp, the only file that includes windows.h
void* smwProcStart(const juce::String& cmd, const juce::String& logPath, void** hIn, void** hOut); bool smwWrite(void* h, const void* d, size_t n); int smwRead(void* h, void* d, int n); bool smwRunning(void* proc); void smwClose(void* h); void smwStopProc(void* proc); juce::StringArray smwWindowTitles(); juce::StringArray smwWindowList(); void* smwPipeCreate(const juce::String& name); bool smwPipeConnect(void* h); void smwPipeUnblock(const juce::String& name); void* smwCamStart(int w, int h, const juce::String& clsid, juce::String& err); void smwCamStop(void* cam); void smwCamFrame(void* cam, const void* bgra);
#endif
// A child process with its input and output as pipes, and its messages written to a log file.
struct Proc {
   #if JUCE_WINDOWS
    void* hProc = nullptr; void* hIn = nullptr; void* hOut = nullptr;
    static String quote(const String& a) { return "\"" + a.replace("\"", "\\\"") + "\""; }
    bool start(const StringArray& args, const File& log) { stop(); String cmd; for (auto& a : args) cmd << quote(a) << " "; hProc = smwProcStart(cmd, log.getFullPathName(), &hIn, &hOut); return hProc != nullptr; }
    bool write(const void* d, size_t n) { return hIn && smwWrite(hIn, d, n); }
    int read(void* d, int n) { return hOut ? smwRead(hOut, d, n) : -1; }
    bool running() const { return hProc && smwRunning(hProc); }
    void stop() { if (hIn) { smwClose(hIn); hIn = nullptr; } if (hProc) { smwStopProc(hProc); hProc = nullptr; } if (hOut) { smwClose(hOut); hOut = nullptr; } }
   #else
    pid_t pid = -1; int fdIn = -1, fdOut = -1;
    bool start(const StringArray& args, const File& log) { stop(); ::signal(SIGPIPE, SIG_IGN); int in[2], out[2]; if (::pipe(in) != 0 || ::pipe(out) != 0) return false; std::vector<std::string> keep; for (auto& a : args) keep.push_back(a.toStdString()); std::vector<char*> av; for (auto& k : keep) av.push_back(k.data()); av.push_back(nullptr); const std::string lg = log.getFullPathName().toStdString();
        pid = ::fork(); if (pid == 0) { ::dup2(in[0], 0); ::dup2(out[1], 1); const int l = ::open(lg.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644); if (l >= 0) ::dup2(l, 2); for (int f = 3; f < 256; ++f) ::close(f); ::execvp(av[0], av.data()); ::_exit(127); }
        ::close(in[0]); ::close(out[1]); if (pid < 0) { ::close(in[1]); ::close(out[0]); return false; } fdIn = in[1]; fdOut = out[0]; return true; }
    bool write(const void* d, size_t n) { if (fdIn < 0) return false; const char* p = (const char*) d; while (n > 0) { const ssize_t w = ::write(fdIn, p, n); if (w <= 0) return false; p += w; n -= (size_t) w; } return true; }
    int read(void* d, int n) { if (fdOut < 0) return -1; const ssize_t r = ::read(fdOut, d, (size_t) n); return r > 0 ? (int) r : -1; }
    bool running() const { if (pid <= 0) return false; int st = 0; return ::waitpid(pid, &st, WNOHANG) == 0; }
    void stop() { if (fdIn >= 0) { ::close(fdIn); fdIn = -1; } if (pid > 0) { ::kill(pid, SIGINT); for (int i = 0; i < 30; ++i) { int st = 0; if (::waitpid(pid, &st, WNOHANG) != 0) { pid = -1; break; } Thread::sleep(50); } if (pid > 0) { ::kill(pid, SIGKILL); int st = 0; ::waitpid(pid, &st, 0); pid = -1; } } if (fdOut >= 0) { ::close(fdOut); fdOut = -1; } }
   #endif
    ~Proc() { stop(); }
};

// Linux: real virtual outputs through PipeWire or PulseAudio. Each one is a sink named "Streameowr Out N"; other apps record from its monitor.
struct VirtOuts { struct One : Thread { Engine& e; int strip, tap; Proc p; String module; One(Engine& en, int s, int t) : Thread("virtual out"), e(en), strip(s), tap(t) {}
        void run() override { std::vector<float> tmp(8192); auto& t = e.taps[tap]; while (! threadShouldExit()) { const int rdy = jmin((int) tmp.size(), t.fifo.getNumReady()); if (rdy <= 0) { wait(3); continue; } int s1, n1, s2, n2; t.fifo.prepareToRead(rdy, s1, n1, s2, n2); std::copy(t.buf.begin() + s1, t.buf.begin() + s1 + n1, tmp.begin()); std::copy(t.buf.begin() + s2, t.buf.begin() + s2 + n2, tmp.begin() + n1); t.fifo.finishedRead(n1 + n2); if (! p.write(tmp.data(), sizeof(float) * (size_t) (n1 + n2))) wait(100); } } };
    OwnedArray<One> list; static bool available() {
       #if JUCE_LINUX
        return File("/usr/bin/pactl").existsAsFile() && File("/usr/bin/pacat").existsAsFile();
       #else
        return false;
       #endif
    }
    void sync(Engine& e) { if (! e.virtAvail) return; for (int i = list.size(); --i >= 0;) if (e.outs[list[i]->strip].io.key != "virt" || list[i]->strip >= e.nOut.load()) remove(e, i);
        for (int s = 0; s < e.nOut.load(); ++s) { if (e.outs[s].io.key != "virt") continue; bool have = false; for (auto* o : list) have = have || o->strip == s; if (have || list.size() >= 5) continue; int tap = 1; for (; tap < 6; ++tap) { bool used = false; for (auto* o : list) used = used || o->tap == tap; if (! used) break; } if (tap >= 6) continue;
            auto* o = new One(e, s, tap); const String name = "streameowr_out_" + String(s + 1); ChildProcess c; if (c.start(StringArray { "pactl", "load-module", "module-null-sink", "sink_name=" + name, "sink_properties=device.description=Streameowr_Out_" + String(s + 1) })) { o->module = c.readAllProcessOutput().trim(); }
            auto& t = e.taps[tap]; t.fifo.reset(); t.outs[0] = s; t.n = 1; if (! o->p.start({ "pacat", "--playback", "--device=" + name, "--format=float32le", "--rate=" + String((int) e.sr), "--channels=2", "--latency-msec=30" }, Engine::dataDir().getChildFile("virtual-out-log.txt"))) { delete o; continue; } t.on = true; o->startThread(); list.add(o); } }
    void remove(Engine& e, int i) { auto* o = list[i]; e.taps[o->tap].on = false; o->signalThreadShouldExit(); o->p.stop(); o->stopThread(1500); if (o->module.containsOnly("0123456789") && o->module.isNotEmpty()) { ChildProcess c; if (c.start(StringArray { "pactl", "unload-module", o->module })) c.waitForProcessToFinish(1500); } list.remove(i); }
    void clear(Engine& e) { for (int i = list.size(); --i >= 0;) remove(e, i); } };

class Video : private Thread {
public:
    struct Src { String label, kind, arg; };   // kind: none, screen, window, cam
    Engine& e; Proc proc; File ffmpeg; Src mainSrc { "No picture", "none", {} }, pipSrc { "No second picture", "none", {} }, thirdSrc { "No third picture", "none", {} }; int corner = 3, pipSize = 1; String text, streamUrl, status = "off", lastFile; bool recording = false, streaming = false, wanted = false, vcam = false; void* cam = nullptr; String camDev, camFmt = "v4l2";   /* camDev, Linux: the v4l2loopback device the program picture is sent to */ int fw = PW, fh = PH, bpp = 3; Array<int> tracks { 0 };
    // visual effects fired by pads: drawn by the app into a small see-through picture that ffmpeg lays over the program picture
    struct Fx { String kind, text; Colour col; double t0; }; std::vector<Fx> fx; bool fxDirty = true; Random rnd;
    // the effect picture goes to ffmpeg as a steady 15 pictures a second through a named pipe
    static constexpr int FXW = 640, FXH = 360;
    struct FxPipe : Thread { std::vector<uint8> frame = std::vector<uint8>((size_t) (FXW * FXH * 4), (uint8) 0); CriticalSection cs; String path;
        FxPipe() : Thread("picture effects") {
           #if JUCE_WINDOWS
            path = "\\\\.\\pipe\\streameowr_fx";
           #else
            path = Engine::dataDir().getChildFile("picture-fx.pipe").getFullPathName();
           #endif
        }
        void run() override { std::vector<uint8> local(frame.size());
           #if JUCE_WINDOWS
            void* h = smwPipeCreate(path); if (! h) return; if (! smwPipeConnect(h) || threadShouldExit()) { smwClose(h); return; }
            while (! threadShouldExit()) { { const ScopedLock sl(cs); local = frame; } if (! smwWrite(h, local.data(), local.size())) break; wait(40); } smwClose(h);
           #else
            ::unlink(path.toRawUTF8()); if (::mkfifo(path.toRawUTF8(), 0600) != 0) return; int fd = -1; while (! threadShouldExit() && (fd = ::open(path.toRawUTF8(), O_WRONLY | O_NONBLOCK)) < 0) wait(50); if (fd < 0) return; ::fcntl(fd, F_SETFL, ::fcntl(fd, F_GETFL) & ~O_NONBLOCK);
            while (! threadShouldExit()) { { const ScopedLock sl(cs); local = frame; } size_t off = 0; bool ok = true; while (off < local.size()) { const ssize_t w = ::write(fd, local.data() + off, local.size() - off); if (w <= 0) { ok = false; break; } off += (size_t) w; } if (! ok) break; wait(40); } ::close(fd); ::unlink(path.toRawUTF8());
           #endif
        }
        void stopNow() { signalThreadShouldExit();
           #if JUCE_WINDOWS
            smwPipeUnblock(path);
           #endif
            stopThread(1500); } } fxPipe;
    void fire(const String& kind, const String& txt, Colour c) { fx.push_back({ kind, txt, c, Time::getMillisecondCounterHiRes() }); }
    void writeFx(const Image& im) { Image::BitmapData bd(im, Image::BitmapData::readOnly); const ScopedLock sl(fxPipe.cs); uint8* d = fxPipe.frame.data(); for (int y = 0; y < FXH; ++y) for (int x = 0; x < FXW; ++x) { const Colour c = bd.getPixelColour(x, y); *d++ = c.getRed(); *d++ = c.getGreen(); *d++ = c.getBlue(); *d++ = c.getAlpha(); } }
    void fxTick() { const double now = Time::getMillisecondCounterHiRes(); for (size_t i = 0; i < fx.size();) { const double life = (fx[i].kind == "confetti" || fx[i].kind == "hearts") ? 2600 : fx[i].kind == "text" ? 1400 : 500; if (now - fx[i].t0 > life) fx.erase(fx.begin() + (long) i); else ++i; }
        if (fx.empty() && ! fxDirty) return; const int W = FXW, H = FXH; Image im(Image::ARGB, W, H, true); { Graphics g(im);
            for (auto& f : fx) { const float a = (float) ((now - f.t0) / 1000.0); Random r((int64) f.t0);
                if (f.kind == "confetti") for (int i = 0; i < 70; ++i) { const float x = r.nextFloat(), vx = (r.nextFloat() - .5f) * .3f, vy = .3f + r.nextFloat() * .5f, rot = r.nextFloat() * 6; g.setColour(Colour::fromHSV(r.nextFloat(), .8f, 1.0f, 1.0f)); g.fillRect(Rectangle<float>(-5, -3, 10, 6).transformedBy(AffineTransform::rotation(rot + a * 5).translated((x + vx * a) * W, (-.05f + vy * a + .25f * a * a) * H))); }
                else if (f.kind == "hearts") for (int i = 0; i < 16; ++i) { const float x = .1f + r.nextFloat() * .8f, vx = (r.nextFloat() - .5f) * .1f, vy = -.25f - r.nextFloat() * .3f, cx = (x + vx * a + std::sin(a * 4) * .02f) * W, cy = (1.05f + vy * a) * H; Path p; p.startNewSubPath(0, 8); p.cubicTo(-22, -10, -8, -22, 0, -8); p.cubicTo(8, -22, 22, -10, 0, 8); g.setColour(Colour(0xffFF1383).withAlpha(jlimit(0.0f, 1.0f, 1.6f - a * .7f))); g.fillPath(p, AffineTransform::translation(cx, cy)); }
                else if (f.kind == "flash") { g.setColour(Colours::white.withAlpha(jlimit(0.0f, 1.0f, .85f - a * 1.8f))); g.fillAll(); }
                else if (f.kind == "shake") { const float k = jlimit(0.0f, 1.0f, 1 - a * 2); g.setColour(f.col.withAlpha(k)); g.drawRect(Rectangle<float>(0, 0, (float) W, (float) H).reduced(4 + 10 * std::abs(std::sin(a * 40))), 14 * k); }
                else if (f.kind == "text") { const float sc = 1 + jmax(0.0f, .25f - a) * 2, al = jlimit(0.0f, 1.0f, 1.4f - a); Font ft(FontOptions().withTypeface(Typeface::createSystemTypefaceFor(BinaryData::BarlowCondensedBlack_ttf, (size_t) BinaryData::BarlowCondensedBlack_ttfSize)).withPointHeight(64 * sc)); g.setFont(ft); g.setColour(Colours::black.withAlpha(al)); for (int dx = -3; dx <= 3; dx += 3) for (int dy = -3; dy <= 3; dy += 3) g.drawText(f.text.toUpperCase(), Rectangle<int>(dx, dy, W, H), Justification::centred, false); g.setColour(f.col.withAlpha(al)); g.drawText(f.text.toUpperCase(), Rectangle<int>(0, 0, W, H), Justification::centred, false); } } }
        writeFx(im); fxDirty = ! fx.empty(); }
    CriticalSection lock; Image frame; std::atomic<int> frames { 0 }; static constexpr int PW = 480, PH = 270;
    struct Feeder : Thread { Video& v; Feeder(Video& vv) : Thread("video sound"), v(vv) {} void run() override { std::vector<float> tmp(16384); auto& t = v.e.taps[0]; while (! threadShouldExit()) { const int rdy = jmin((int) tmp.size(), t.fifo.getNumReady()); if (rdy <= 0) { wait(4); continue; } int s1, n1, s2, n2; t.fifo.prepareToRead(rdy, s1, n1, s2, n2); std::copy(t.buf.begin() + s1, t.buf.begin() + s1 + n1, tmp.begin()); std::copy(t.buf.begin() + s2, t.buf.begin() + s2 + n2, tmp.begin() + n1); t.fifo.finishedRead(n1 + n2); if (! v.proc.write(tmp.data(), sizeof(float) * (size_t) (n1 + n2))) wait(50); } } } feeder { *this };
    Video(Engine& en) : Thread("video preview"), e(en) { findFfmpeg(); }
    ~Video() override { stopAll(); camOff(); }
    // ffmpeg 9.1 made -thread_queue_size an output-only option, and an input option there stops ffmpeg with "Move this option before the file it belongs to". So ask the found ffmpeg once whether it still takes it on an input.
    bool tqIn = false;
    bool probeTq() const { ChildProcess c; if (! c.start(StringArray { ffmpeg.getFullPathName(), "-hide_banner", "-loglevel", "error", "-thread_queue_size", "8", "-f", "lavfi", "-i", "nullsrc=s=16x16:d=0.1", "-f", "null", "-" }, ChildProcess::wantStdOut | ChildProcess::wantStdErr)) return false; c.readAllProcessOutput(); return c.waitForProcessToFinish(5000) && c.getExitCode() == 0; }
    void tq(StringArray& a, const char* n) const { if (tqIn) a.addArray({ "-thread_queue_size", n }); }
    // gfxcapture (ffmpeg 8 and later, Windows): Windows.Graphics.Capture. Unlike gdigrab it sees browsers, games and other GPU-drawn windows, and it follows a window by its handle even when the title changes.
    bool gfx = false, gfxHas = false, gfxChecked = false;
    // It also needs a Direct3D 11 device (a graphics card or driver). Tried once, the first time the source list is built; without it, windows fall back to gdigrab.
    void checkGfx() { if (gfxChecked) return; gfxChecked = true; if (! gfxHas) return; ChildProcess c; if (! c.start(StringArray { ffmpeg.getFullPathName(), "-hide_banner", "-loglevel", "error", "-filter_complex", "gfxcapture=monitor_idx=0,hwdownload,format=bgra", "-frames:v", "1", "-f", "null", "-" }, ChildProcess::wantStdOut | ChildProcess::wantStdErr)) return; c.readAllProcessOutput(); gfx = c.waitForProcessToFinish(8000) && c.getExitCode() == 0; }
    void findFfmpeg() { locateFfmpeg(); tqIn = available() && probeTq();
       #if JUCE_WINDOWS
        gfxHas = available() && runAndRead({ ffmpeg.getFullPathName(), "-hide_banner", "-h", "filter=gfxcapture" }).contains("Filter gfxcapture");   // the help names the filter when the build has it, else "Unknown filter"
        gfx = false; gfxChecked = false;
       #endif
    }
    void locateFfmpeg() { ffmpeg = File(); if (SystemStats::getEnvironmentVariable("STREAMEOWR_NO_FFMPEG", {}).isNotEmpty()) return;   /* for testing the "ffmpeg was not found" screens */
        const File here = File::getSpecialLocation(File::currentExecutableFile).getParentDirectory();
       #if JUCE_WINDOWS
        for (auto f : { here.getChildFile("ffmpeg.exe") }) if (f.existsAsFile()) { ffmpeg = f; return; } const String path = SystemStats::getEnvironmentVariable("PATH", {}); for (auto& d : StringArray::fromTokens(path, ";", "")) if (File::isAbsolutePath(d) && File(d).getChildFile("ffmpeg.exe").existsAsFile()) { ffmpeg = File(d).getChildFile("ffmpeg.exe"); return; }
       #else
        for (auto p : { here.getChildFile("ffmpeg").getFullPathName(), String("/opt/homebrew/bin/ffmpeg"), String("/usr/local/bin/ffmpeg"), String("/usr/bin/ffmpeg") }) if (File(p).existsAsFile()) { ffmpeg = File(p); return; }
        for (auto& d : StringArray::fromTokens(SystemStats::getEnvironmentVariable("PATH", {}), ":", "")) if (File::isAbsolutePath(d) && File(d).getChildFile("ffmpeg").existsAsFile()) { ffmpeg = File(d).getChildFile("ffmpeg"); return; }
       #endif
    }
    bool available() const { return ffmpeg.existsAsFile(); }
    // what to tell someone whose computer has no ffmpeg: the exact command where there is one
    static String ffmpegInstallCommand() {
       #if JUCE_MAC
        return "brew install ffmpeg";
       #else
        return {};
       #endif
    }
    static bool homebrewFound() { return File("/opt/homebrew/bin/brew").existsAsFile() || File("/usr/local/bin/brew").existsAsFile(); }
    // ---- Linux virtual camera: a v4l2loopback device, which other apps see as a camera ----
    static constexpr const char* loopbackCommand = "sudo modprobe v4l2loopback devices=1 video_nr=10 card_label=\"Streameowr\" exclusive_caps=1";
    static bool camOutSupported() {
       #if JUCE_WINDOWS || JUCE_LINUX
        return true;
       #else
        return false;
       #endif
    }
    // true when the driver behind a video device says it is v4l2loopback (asked with VIDIOC_QUERYCAP)
    static bool isLoopbackDevice(const String& path) {
       #if JUCE_LINUX
        int fd = ::open(path.toRawUTF8(), O_RDWR | O_NONBLOCK); if (fd < 0) fd = ::open(path.toRawUTF8(), O_RDONLY | O_NONBLOCK); if (fd < 0) return false;
        struct v4l2_capability cap; std::memset(&cap, 0, sizeof(cap)); const bool ok = ::ioctl(fd, VIDIOC_QUERYCAP, &cap) == 0 && isLoopbackDriver(String::fromUTF8((const char*) cap.driver, (int) ::strnlen((const char*) cap.driver, sizeof(cap.driver)))); ::close(fd); return ok;
       #else
        ignoreUnused(path); return false;
       #endif
    }
    static bool isLoopbackDriver(const String& driver) { return driver.trim().equalsIgnoreCase("v4l2 loopback"); }
    // the loopback devices on this computer, a device with our own label first
    static StringArray loopbackDevices() { StringArray r;
       #if JUCE_LINUX
        for (int i = 0; i < 64; ++i) { const String p = "/dev/video" + String(i); if (! File(p).exists() || ! isLoopbackDevice(p)) continue; if (File("/sys/class/video4linux/video" + String(i) + "/name").loadFileAsString().containsIgnoreCase("Streameowr")) r.insert(0, p); else r.add(p); }
       #endif
        return r; }
    static File logFile() { return Engine::dataDir().getChildFile("picture-log.txt"); }
    String runAndRead(const StringArray& args) { ChildProcess c; if (! c.start(args, ChildProcess::wantStdOut | ChildProcess::wantStdErr)) return {}; const String out = c.readAllProcessOutput(); c.waitForProcessToFinish(4000); return out; }
    Array<Src> sources() { Array<Src> r; r.add({ "No picture", "none", {} }); if (! available()) return r;
       #if JUCE_WINDOWS
        checkGfx();
        r.add({ "Whole screen", "screen", "desktop" });
        for (auto& l : smwWindowList()) { const auto p = StringArray::fromTokens(l, "\t", ""); if (p.size() < 3) continue; const String exe = p[1].upToLastOccurrenceOf(".", false, false); r.add({ "Window: " + p[2].substring(0, 44) + (exe.isNotEmpty() ? " (" + exe + ")" : String()), "window", p[0] + "\t" + p[2] }); }
        for (auto& l : StringArray::fromLines(runAndRead({ ffmpeg.getFullPathName(), "-hide_banner", "-list_devices", "true", "-f", "dshow", "-i", "dummy" }))) if (l.contains("(video)") && l.contains("\"")) { const String nm = l.fromFirstOccurrenceOf("\"", false, false).upToLastOccurrenceOf("\"", false, false); r.add({ "Camera: " + nm, "cam", nm }); }
       #elif JUCE_MAC
        bool vid = false; for (auto& l : StringArray::fromLines(runAndRead({ ffmpeg.getFullPathName(), "-hide_banner", "-f", "avfoundation", "-list_devices", "true", "-i", "" }))) { if (l.contains("video devices")) { vid = true; continue; } if (l.contains("audio devices")) vid = false; if (! vid || ! l.contains("] [")) continue; const String rest = l.fromLastOccurrenceOf("] [", false, false); const String idx = rest.upToFirstOccurrenceOf("]", false, false), nm = rest.fromFirstOccurrenceOf("] ", false, false).trim(); const bool scr = nm.startsWithIgnoreCase("Capture screen"); r.add({ scr ? "Screen " + nm.getLastCharacters(1) : "Camera: " + nm, scr ? "screen" : "cam", idx }); }
       #else
        const String disp = SystemStats::getEnvironmentVariable("DISPLAY", {}); if (disp.isNotEmpty()) r.add({ "Whole screen", "screen", disp });
        for (int i = 0; i < 10; ++i) { const File dev("/dev/video" + String(i)); if (! dev.exists() || isLoopbackDevice(dev.getFullPathName())) continue; const String nm = File("/sys/class/video4linux/video" + String(i) + "/name").loadFileAsString().trim(); r.add({ "Camera: " + (nm.isEmpty() ? dev.getFullPathName() : nm) + " (" + String(i) + ")", "cam", dev.getFullPathName() }); }
       #endif
        return r; }
    void addInput(StringArray& a, const Src& s) const { tq(a, "512");
       #if JUCE_WINDOWS
        if (s.kind == "cam") a.addArray({ "-f", "dshow", "-rtbufsize", "256M", "-i", "video=" + s.arg }); else a.addArray({ "-f", "gdigrab", "-framerate", "30", "-draw_mouse", "1", "-i", s.kind == "window" ? "title=" + s.arg.fromFirstOccurrenceOf("\t", false, false) : String("desktop") });
       #elif JUCE_MAC
        a.addArray({ "-f", "avfoundation", "-framerate", "30", "-capture_cursor", "1", "-i", s.arg + ":none" });
       #else
        if (s.kind == "cam") a.addArray({ "-f", "v4l2", "-i", s.arg }); else a.addArray({ "-f", "x11grab", "-framerate", "30", "-i", s.arg });
       #endif
    }
    // One picture source as a filter graph pad. Windows windows with gfxcapture are a source filter inside the graph (it does not open as an -i input), the rest are ffmpeg inputs.
    String srcPad(StringArray& a, String& pre, int& idx, const Src& s, const char* tag) const {
       #if JUCE_WINDOWS
        if (s.kind == "window" && gfx) { pre << "gfxcapture=hwnd=" << s.arg.upToFirstOccurrenceOf("\t", false, false) << ":max_framerate=30:capture_cursor=1,hwdownload,format=bgra[g" << tag << "];"; return "[g" + String(tag) + "]"; }
       #endif
        addInput(a, s); return "[" + String(idx++) + ":v]"; }
    static String esc(String t) { return t.replace("\\", "/").replace(":", "\\:").replace("'", "").replace("%", "").replace(",", " ").replace(";", " "); }
    StringArray command(const File& recFile) { StringArray a { ffmpeg.getFullPathName(), "-hide_banner", "-loglevel", "warning", "-y" }; const bool out = recFile != File() || streaming; const int nt = jlimit(1, 4, tracks.size()); int vi = 0;
        if (out) { tq(a, "1024"); a.addArray({ "-f", "f32le", "-ar", String((int) e.sr), "-ac", String(nt * 2), "-i", "pipe:0" }); vi = 1; }
        String fc, pre; int idx = vi; String mref; if (mainSrc.kind == "none") { a.addArray({ "-f", "lavfi", "-i", "color=c=0x040908:s=1280x720:r=30" }); mref = "[" + String(idx++) + ":v]"; } else mref = srcPad(a, pre, idx, mainSrc, "m");
        fc << mref << "scale=1280:720:force_original_aspect_ratio=decrease,pad=1280:720:(ow-iw)/2:(oh-ih)/2,setsar=1,fps=30[bg]"; String cur = "bg";
        if (pipSrc.kind != "none") { const String pref = srcPad(a, pre, idx, pipSrc, "p"); const int pw = pipSize == 0 ? 256 : pipSize == 1 ? 384 : 560; const String x = (corner == 0 || corner == 2) ? "24" : "W-w-24", y = corner < 2 ? "24" : "H-h-24"; fc << ";" << pref << "scale=" << pw << ":-2[pip];[" << cur << "][pip]overlay=" << x << ":" << y << "[v1]"; cur = "v1"; }
        if (thirdSrc.kind != "none") { const String tref = srcPad(a, pre, idx, thirdSrc, "t"); const int pw = pipSize == 0 ? 256 : pipSize == 1 ? 384 : 560, c3 = 3 - corner; const String x = (c3 == 0 || c3 == 2) ? "24" : "W-w-24", y = c3 < 2 ? "24" : "H-h-24"; fc << ";" << tref << "scale=" << pw << ":-2[pip3];[" << cur << "][pip3]overlay=" << x << ":" << y << "[v1b]"; cur = "v1b"; }
        if (text.isNotEmpty()) { const File font = Engine::dataDir().getChildFile("picture-font.ttf"); if (! font.existsAsFile()) font.replaceWithData(BinaryData::BarlowCondensedBold_ttf, (size_t) BinaryData::BarlowCondensedBold_ttfSize); fc << ";[" << cur << "]drawtext=fontfile='" << esc(font.getFullPathName()) << "':text='" << esc(text) << "':x=(w-text_w)/2:y=h-text_h-40:fontsize=54:fontcolor=white:box=1:boxcolor=black@0.55:boxborderw=14[v2]"; cur = "v2"; }
        tq(a, "64"); a.addArray({ "-f", "rawvideo", "-pix_fmt", "rgba", "-s", String(FXW) + "x" + String(FXH), "-framerate", "15", "-i", fxPipe.path }); fc << ";[" << idx << ":v]scale=1280:720[fxl];[" << cur << "][fxl]overlay=0:0:format=auto[v3]"; cur = "v3"; ++idx;
        const bool camFile = vcam && camDev.isNotEmpty(), camBig = vcam && ! camFile;   // camFile: Linux, ffmpeg writes to the loopback device itself. camBig: Windows, the app passes big pictures on
        const int nOutV = 1 + (recFile != File() ? 1 : 0) + (streaming ? 1 : 0) + (camFile ? 1 : 0); fc << ";[" << cur << "]split=" << nOutV << "[vp0]"; if (recFile != File()) fc << "[vrec]"; if (streaming) fc << "[vstr]"; if (camFile) fc << "[vcamo]"; if (camBig) fc << ";[vp0]fps=15,format=bgra[prev]"; else fc << ";[vp0]fps=10,scale=" << PW << ":" << PH << "[prev]";
        if (out) for (int t = 0; t < nt; ++t) fc << ";[0:a]pan=stereo|c0=c" << t * 2 << "|c1=c" << t * 2 + 1 << (t == 0 && streaming && recFile != File() ? ",asplit=2[a0][as]" : "[a" + String(t) + "]");
        a.addArray({ "-filter_complex", pre + fc });
        if (recFile != File()) { a.addArray({ "-map", "[vrec]" }); for (int t = 0; t < nt; ++t) a.addArray({ "-map", "[a" + String(t) + "]" }); a.addArray({ "-c:v", "libx264", "-preset", "veryfast", "-crf", "20", "-pix_fmt", "yuv420p", "-c:a", "aac", "-b:a", "192k", recFile.getFullPathName() }); }
        if (streaming) a.addArray({ "-map", "[vstr]", "-map", recFile != File() ? "[as]" : "[a0]", "-c:v", "libx264", "-preset", "veryfast", "-b:v", "4500k", "-maxrate", "4500k", "-bufsize", "9000k", "-g", "60", "-pix_fmt", "yuv420p", "-c:a", "aac", "-b:a", "160k", "-ar", "48000", "-f", "flv", streamUrl });
        if (camFile) a.addArray({ "-map", "[vcamo]", "-c:v", "rawvideo", "-pix_fmt", "yuv420p", "-f", camFmt, camDev });
        a.addArray({ "-map", "[prev]", "-f", "rawvideo", "-pix_fmt", camBig ? "bgra" : "rgb24", "pipe:1" }); return a; }
    static constexpr const char* noLoopback = "No v4l2loopback camera device was found";
    void camOff() {
       #if JUCE_WINDOWS
        if (cam) { smwCamStop(cam); cam = nullptr; }
       #endif
    }
    void stopAll() { wanted = false; fxPipe.stopNow(); signalThreadShouldExit(); feeder.signalThreadShouldExit(); e.taps[0].on = false; proc.stop(); stopThread(3000); feeder.stopThread(2000); status = "off"; }
    // (re)starts ffmpeg with the current choices. Preview runs whenever the video side is open.
    String restart(bool preview) { const bool rec = recording, str = streaming; stopAll(); recording = rec; streaming = str; if (! preview && ! rec && ! str && ! vcam) { camOff(); return {}; }
       #if JUCE_WINDOWS
        if (vcam && ! cam) { String err; cam = smwCamStart(1280, 720, SMW_CAM_CLSID, err); if (! cam) { vcam = false; return err; } } else if (! vcam) camOff();
        camDev = {};
       #elif JUCE_LINUX
        if (vcam && camFmt == "v4l2") { camDev = loopbackDevices()[0]; if (camDev.isEmpty()) { vcam = false; return noLoopback; } } else if (! vcam) camDev = {};
       #else
        camDev = {}; if (vcam) { vcam = false; return "The virtual camera works on Windows 11 and Linux only, for now"; }
       #endif
        const bool camBig = vcam && camDev.isEmpty(); fw = camBig ? 1280 : PW; fh = camBig ? 720 : PH; bpp = camBig ? 4 : 3; if (! available()) { recording = streaming = false; return "ffmpeg was not found, so pictures cannot run"; }
        if (str && ! streamUrl.startsWith("rtmp")) { streaming = false; return "Set the stream address first (STREAM SETUP)"; }
        File rf; if (rec) { File dir = File::getSpecialLocation(File::userMoviesDirectory).getChildFile("Streameowr"); dir.createDirectory(); rf = dir.getChildFile("Streameowr " + Time::getCurrentTime().formatted("%Y-%m-%d %H.%M.%S") + ".mkv"); lastFile = rf.getFullPathName(); }
        if (rec || str) { auto& t = e.taps[0]; t.fifo.reset(); const int nt = jlimit(1, 4, tracks.size()); for (int i = 0; i < 4; ++i) t.outs[i] = i < tracks.size() ? tracks[i] : 0; t.n = nt; t.on = true; }
        fx.clear(); fxDirty = true; fxTick(); fxPipe.startThread();
        if (! proc.start(command(rf), logFile())) { fxPipe.stopNow(); recording = streaming = false; e.taps[0].on = false; return "Could not start ffmpeg"; }
        wanted = true; status = String(str ? "LIVE" : "") + (str && rec ? " + " : "") + (rec ? "REC" : "") + (! str && ! rec ? "preview" : "") + (vcam ? " + camera out" + (camDev.isNotEmpty() ? " (" + camDev + ")" : String()) : String()); if (rec || str) feeder.startThread(); startThread(); return {}; }
    void run() override { std::vector<uint8> buf((size_t) (fw * fh * bpp)); size_t got = 0; while (! threadShouldExit()) { const int r = proc.read(buf.data() + got, (int) std::min<size_t>(buf.size() - got, (size_t) 1 << 20)); if (r <= 0) { if (! threadShouldExit()) { const String tail = StringArray::fromLines(logFile().loadFileAsString()).joinIntoString(" ").getLastCharacters(140); MessageManager::callAsync([this, tail] { if (wanted) { status = "stopped: " + tail; recording = streaming = false; e.taps[0].on = false; } }); } return; } got += (size_t) r; if (got < buf.size()) continue; got = 0;
           #if JUCE_WINDOWS
            if (bpp == 4 && cam) smwCamFrame(cam, buf.data());
           #endif
            Image im(Image::RGB, PW, PH, false); { Image::BitmapData bd(im, Image::BitmapData::writeOnly); for (int y = 0; y < PH; ++y) { uint8* d = bd.getLinePointer(y); const uint8* s = buf.data() + (size_t) ((y * fh / PH) * fw * bpp); for (int x = 0; x < PW; ++x) { const uint8* q = s + (size_t) ((x * fw / PW) * bpp); if (bpp == 4) { d[x * bd.pixelStride] = q[0]; d[x * bd.pixelStride + 1] = q[1]; d[x * bd.pixelStride + 2] = q[2]; } else { d[x * bd.pixelStride + 2] = q[0]; d[x * bd.pixelStride + 1] = q[1]; d[x * bd.pixelStride] = q[2]; } } } } { const ScopedLock sl(lock); frame = im; } ++frames; } }
    Image current() { const ScopedLock sl(lock); return frame; }
};
}
