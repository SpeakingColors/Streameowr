// Streameowr picture desk: ffmpeg does the capturing, mixing of pictures, recording and streaming; the app feeds it sound.
#pragma once
#include "Engine.h"
#if ! JUCE_WINDOWS
 #include <sys/stat.h>
 #include <unistd.h>
 #include <signal.h>
 #include <fcntl.h>
 #include <sys/wait.h>
 #include <poll.h>
 #include <cerrno>
#endif
#if JUCE_LINUX
 #include <sys/ioctl.h>
 #include <linux/videodev2.h>
#endif
namespace smw {
#if JUCE_WINDOWS
// implemented in ProcWin.cpp, the only file that includes windows.h
int smwLastStop(); void* smwProcStart(const juce::String& cmd, const juce::String& logPath, void** hIn, void** hOut); bool smwWrite(void* h, const void* d, size_t n); int smwRead(void* h, void* d, int n); bool smwRunning(void* proc); void smwClose(void* h); void smwStopProc(void* proc); juce::StringArray smwWindowTitles(); juce::StringArray smwWindowList(); void* smwPipeCreate(const juce::String& name); bool smwPipeConnect(void* h); void smwPipeUnblock(const juce::String& name); void* smwCamStart(int w, int h, const juce::String& clsid, juce::String& err); void smwCamStop(void* cam); void smwCamFrame(void* cam, const void* bgra);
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
    mutable pid_t pid = -1; int fdIn = -1, fdOut = -1;
    bool start(const StringArray& args, const File& log) { stop(); ::signal(SIGPIPE, SIG_IGN); int in[2], out[2]; if (::pipe(in) != 0 || ::pipe(out) != 0) return false; std::vector<std::string> keep; for (auto& a : args) keep.push_back(a.toStdString()); std::vector<char*> av; for (auto& k : keep) av.push_back(k.data()); av.push_back(nullptr); const std::string lg = log.getFullPathName().toStdString();
        pid = ::fork(); if (pid == 0) { ::dup2(in[0], 0); ::dup2(out[1], 1); const int l = ::open(lg.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600); if (l >= 0) { ::fchmod(l, 0600); ::dup2(l, 2); }   /* ffmpeg messages can name a stream address with its key: the log is for this user only */ for (int f = 3; f < 256; ++f) ::close(f); ::execvp(av[0], av.data()); ::_exit(127); }
        ::close(in[0]); ::close(out[1]); if (pid < 0) { ::close(in[1]); ::close(out[0]); return false; } fdIn = in[1]; fdOut = out[0]; return true; }
    bool write(const void* d, size_t n) { if (fdIn < 0) return false; const char* p = (const char*) d; while (n > 0) { const ssize_t w = ::write(fdIn, p, n); if (w <= 0) return false; p += w; n -= (size_t) w; } return true; }
    int read(void* d, int n) { if (fdOut < 0) return -1; const ssize_t r = ::read(fdOut, d, (size_t) n); return r > 0 ? (int) r : -1; }
    bool running() const { if (pid <= 0) return false; int st = 0; const pid_t r = ::waitpid(pid, &st, WNOHANG); if (r == 0) return true; pid = -1; return false; }   // a child that has ended is reaped here, so stop() never signals a reused pid
    void stop() { if (fdIn >= 0) { ::close(fdIn); fdIn = -1; } if (pid > 0) { ::kill(pid, SIGINT); for (int i = 0; i < 30; ++i) { int st = 0; if (::waitpid(pid, &st, WNOHANG) != 0) { pid = -1; break; } Thread::sleep(50); } if (pid > 0) { ::kill(pid, SIGKILL); int st = 0; ::waitpid(pid, &st, 0); pid = -1; } } if (fdOut >= 0) { ::close(fdOut); fdOut = -1; } }
   #endif
    ~Proc() { stop(); }
};

#if ! JUCE_WINDOWS
// writes to a pipe opened non-blocking, giving up as soon as the thread is asked to stop, so a writer never hangs on a pipe nobody reads
inline bool pipeWrite(int fd, const void* d, size_t n, Thread& t) { const char* p = (const char*) d; while (n > 0) { if (t.threadShouldExit()) return false; pollfd pf { fd, POLLOUT, 0 }; const int r = ::poll(&pf, 1, 50); if (r < 0) { if (errno == EINTR) continue; return false; } if (r == 0) continue; if (pf.revents & (POLLERR | POLLHUP | POLLNVAL)) return false; const ssize_t w = ::write(fd, p, n); if (w < 0) { if (errno == EAGAIN || errno == EINTR) continue; return false; } p += w; n -= (size_t) w; } return true; }
#endif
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

}
#include "Picture.h"
namespace smw {
class Video : private Thread {
public:
    using Src = smw::Src;
    Engine& e; Proc proc; File ffmpeg; Src mainSrc { "No picture", "none", {} }, pipSrc { "No second picture", "none", {} }, thirdSrc { "No third picture", "none", {} }; int corner = 3, pipSize = 1; String text, status = "off", lastFile; bool recording = false, streaming = false, wanted = false, vcam = false; void* cam = nullptr; String camDev, camFmt = "v4l2";   /* camDev, Linux: the v4l2loopback device the program picture is sent to */ int fw = PW, fh = PH, bpp = 3; Array<int> tracks { 0 };
    // where GO LIVE sends to, how the picture is encoded, and the replay buffer
    Array<Dest> dests; int encPref = 0, kbps = 4500, replaySec = 30; bool replayOn = false, allowFileDests = false; String encUsed;
    // Screens: full pictures drawn by the app (starting soon, be right back...)
    std::vector<Screen> screens = Screen::defaults(); int activeScreen = -1, fadingScreen = -1; double screenT0 = 0, screenOffT = 0; Image blurSnap; std::map<String, Image> picCache;
    WebHost web;
    // visual effects fired by pads: drawn by the app into a small see-through picture that ffmpeg lays over the program picture
    struct Fx { String kind, text; Colour col; double t0; }; std::vector<Fx> fx; bool fxDirty = true; Random rnd;
    // the layer the app draws (Screens and pad effects) goes to ffmpeg as a steady 15 pictures a second through a named pipe, at full size
    static constexpr int FXW = 1280, FXH = 720;
    LayerPipe fxPipe { "fx", FXW, FXH };
    void fire(const String& kind, const String& txt, Colour c) { fx.push_back({ kind, txt, c, Time::getMillisecondCounterHiRes() }); }
    Image picFor(const String& path) { if (path.isEmpty()) return {}; auto it = picCache.find(path); if (it != picCache.end()) return it->second; Image im = ImageFileFormat::loadFrom(File(path)); if (im.isValid() && im.getWidth() > 1920) im = im.rescaled(1920, std::max(1, im.getHeight() * 1920 / im.getWidth())); picCache[path] = im; return im; }
    // switches a Screen on (index) or off (-1), with a short cross fade
    void showScreen(int i) { if (i >= (int) screens.size()) i = -1; if (i == activeScreen) return; const double now = Time::getMillisecondCounterHiRes(); if (activeScreen < 0) { blurSnap = blurred(current()); } fadingScreen = activeScreen; screenOffT = now; activeScreen = i; screenT0 = now; fxDirty = true; }
    void drawScreens(Graphics& g, double now) { if (fadingScreen >= 0 && fadingScreen < (int) screens.size()) { const float a = 1.0f - (float) ((now - screenOffT) / 600.0); if (a <= 0) fadingScreen = -1; else { const auto& sc = screens[(size_t) fadingScreen]; drawScreen(g, sc, (now - screenT0) / 1000.0 + 10, a, blurSnap, picFor(sc.image)); } }
        if (activeScreen >= 0 && activeScreen < (int) screens.size()) { const auto& sc = screens[(size_t) activeScreen]; drawScreen(g, sc, (now - screenT0) / 1000.0, jlimit(0.0f, 1.0f, (float) ((now - screenT0) / 600.0)), blurSnap, picFor(sc.image)); } }
    void fxTick() { const double now = Time::getMillisecondCounterHiRes(); for (size_t i = 0; i < fx.size();) { const double life = (fx[i].kind == "confetti" || fx[i].kind == "hearts") ? 2600 : fx[i].kind == "text" ? 1400 : 500; if (now - fx[i].t0 > life) fx.erase(fx.begin() + (long) i); else ++i; }
        const bool scr = activeScreen >= 0 || fadingScreen >= 0; if (fx.empty() && ! scr && ! fxDirty) return; Image im(Image::ARGB, FXW, FXH, true); { Graphics g(im); drawScreens(g, now); g.addTransform(AffineTransform::scale(2.0f)); const int W = 640, H = 360;
            for (auto& f : fx) { const float a = (float) ((now - f.t0) / 1000.0); Random r((int64) f.t0);
                if (f.kind == "confetti") for (int i = 0; i < 70; ++i) { const float x = r.nextFloat(), vx = (r.nextFloat() - .5f) * .3f, vy = .3f + r.nextFloat() * .5f, rot = r.nextFloat() * 6; g.setColour(Colour::fromHSV(r.nextFloat(), .8f, 1.0f, 1.0f)); g.fillRect(Rectangle<float>(-5, -3, 10, 6).transformedBy(AffineTransform::rotation(rot + a * 5).translated((x + vx * a) * W, (-.05f + vy * a + .25f * a * a) * H))); }
                else if (f.kind == "hearts") for (int i = 0; i < 16; ++i) { const float x = .1f + r.nextFloat() * .8f, vx = (r.nextFloat() - .5f) * .1f, vy = -.25f - r.nextFloat() * .3f, cx = (x + vx * a + std::sin(a * 4) * .02f) * W, cy = (1.05f + vy * a) * H; Path p; p.startNewSubPath(0, 8); p.cubicTo(-22, -10, -8, -22, 0, -8); p.cubicTo(8, -22, 22, -10, 0, 8); g.setColour(Colour(0xffFF1383).withAlpha(jlimit(0.0f, 1.0f, 1.6f - a * .7f))); g.fillPath(p, AffineTransform::translation(cx, cy)); }
                else if (f.kind == "flash") { g.setColour(Colours::white.withAlpha(jlimit(0.0f, 1.0f, .85f - a * 1.8f))); g.fillAll(); }
                else if (f.kind == "shake") { const float k = jlimit(0.0f, 1.0f, 1 - a * 2); g.setColour(f.col.withAlpha(k)); g.drawRect(Rectangle<float>(0, 0, (float) W, (float) H).reduced(4 + 10 * std::abs(std::sin(a * 40))), 14 * k); }
                else if (f.kind == "text") { const float sc = 1 + jmax(0.0f, .25f - a) * 2, al = jlimit(0.0f, 1.0f, 1.4f - a); Font ft(FontOptions().withTypeface(Typeface::createSystemTypefaceFor(BinaryData::BarlowCondensedBlack_ttf, (size_t) BinaryData::BarlowCondensedBlack_ttfSize)).withPointHeight(64 * sc)); g.setFont(ft); g.setColour(Colours::black.withAlpha(al)); for (int dx = -3; dx <= 3; dx += 3) for (int dy = -3; dy <= 3; dy += 3) g.drawText(f.text.toUpperCase(), Rectangle<int>(dx, dy, W, H), Justification::centred, false); g.setColour(f.col.withAlpha(al)); g.drawText(f.text.toUpperCase(), Rectangle<int>(0, 0, W, H), Justification::centred, false); } } }
        fxPipe.set(im); fxDirty = ! fx.empty() || scr; }
    CriticalSection lock; Image frame; std::atomic<int> frames { 0 }; static constexpr int PW = 480, PH = 270;
    // The mixed sound goes to ffmpeg through a named pipe of its own, so stdin stays free for ffmpeg's keys: "q" ends it cleanly (the only clean way on Windows, where it gets no SIGINT),
    // and "c" sends a command to a running filter (live keying changes, see tweak()).
    struct Feeder : Thread { Video& v; String path; std::atomic<bool> drain { false }; Feeder(Video& vv) : Thread("video sound"), v(vv) {
           #if JUCE_WINDOWS
            path = "\\\\.\\pipe\\streameowr_audio";
           #else
            path = Engine::dataDir().getChildFile("picture-audio.pipe").getFullPathName();
           #endif
        }
        void run() override { std::vector<float> tmp(16384); auto& t = v.e.taps[0]; const int ch = 2 * jlimit(1, 4, v.tracks.size());
           #if JUCE_WINDOWS
            void* h = smwPipeCreate(path); if (! h) return; if (! smwPipeConnect(h) || threadShouldExit()) { smwClose(h); return; } auto put = [h] (const void* d, size_t n) { return smwWrite(h, d, n); };
           #else
            int fd = -1; while (! threadShouldExit() && (fd = ::open(path.toRawUTF8(), O_WRONLY | O_NONBLOCK)) < 0) wait(50); if (fd < 0) { ::unlink(path.toRawUTF8()); return; } auto put = [this, fd] (const void* d, size_t n) { return pipeWrite(fd, d, n, *this); };
           #endif
            while (! threadShouldExit()) { const int rdy = jmin((int) tmp.size(), t.fifo.getNumReady()); if (rdy <= 0) { if (drain.load()) { std::fill(tmp.begin(), tmp.begin() + 480 * ch, 0.0f); if (! put(tmp.data(), sizeof(float) * (size_t) (480 * ch))) break; wait(10); } else wait(4); continue; }   /* while ffmpeg finishes, silence keeps its sound input from waiting */ int s1, n1, s2, n2; t.fifo.prepareToRead(rdy, s1, n1, s2, n2); std::copy(t.buf.begin() + s1, t.buf.begin() + s1 + n1, tmp.begin()); std::copy(t.buf.begin() + s2, t.buf.begin() + s2 + n2, tmp.begin() + n1); t.fifo.finishedRead(n1 + n2); if (! put(tmp.data(), sizeof(float) * (size_t) (n1 + n2))) break; }
           #if JUCE_WINDOWS
            smwClose(h);
           #else
            ::close(fd); ::unlink(path.toRawUTF8());
           #endif
        }
       #if ! JUCE_WINDOWS
        // the named pipe must exist before ffmpeg is started
        void startThread() { stopThread(2000); ::unlink(path.toRawUTF8()); if (::mkfifo(path.toRawUTF8(), 0600) != 0) return; Thread::startThread(); }
       #endif
        void stopNow() { signalThreadShouldExit();
           #if JUCE_WINDOWS
            smwPipeUnblock(path);
           #endif
            stopThread(2000); } } feeder { *this }; bool filesOpen = false;
    Video(Engine& en) : Thread("video preview"), e(en) { findFfmpeg(); }
    ~Video() override { encProbe.signalThreadShouldExit(); encProbe.stopThread(20000); stopAll(); camOff(); web.stop(); while (saving.load() > 0) Thread::sleep(50); }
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
        bgKey = available() && runAndRead({ ffmpeg.getFullPathName(), "-hide_banner", "-h", "filter=backgroundkey" }).contains("Filter backgroundkey");
    }
    void locateFfmpeg() { ffmpeg = File(); if (SystemStats::getEnvironmentVariable("STREAMEOWR_NO_FFMPEG", {}).isNotEmpty()) return;   /* for testing the "ffmpeg was not found" screens */
        const File here = File::getSpecialLocation(File::currentExecutableFile).getParentDirectory();
       #if JUCE_WINDOWS
        for (auto f : { here.getChildFile("ffmpeg.exe") }) if (f.existsAsFile()) { ffmpeg = f; return; } const String path = SystemStats::getEnvironmentVariable("PATH", {}); for (auto& d : StringArray::fromTokens(path, ";", "")) if (File::isAbsolutePath(d) && File(d).getChildFile("ffmpeg.exe").existsAsFile()) { ffmpeg = File(d).getChildFile("ffmpeg.exe"); return; }
       #else
        for (auto p : { here.getChildFile("ffmpeg").getFullPathName(), String("/app/bin/ffmpeg"), String("/opt/homebrew/bin/ffmpeg"), String("/usr/local/bin/ffmpeg"), String("/usr/bin/ffmpeg") }) if (File(p).existsAsFile()) { ffmpeg = File(p); return; }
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
    static Src mk(const String& l, const String& k, const String& a, const String& exe = {}, const String& title = {}) { Src s(l, k, a); s.exe = exe; s.title = title; return s; }
    Array<Src> sources() { Array<Src> r; r.add(mk("No picture", "none", {})); if (! available()) return r;
       #if JUCE_WINDOWS
        checkGfx();
        r.add(mk("Whole screen", "screen", "desktop"));
        for (auto& l : smwWindowList()) { const auto p = StringArray::fromTokens(l, "\t", ""); if (p.size() < 3) continue; const String exe = p[1].upToLastOccurrenceOf(".", false, false); r.add(mk("Window: " + p[2].substring(0, 44) + (exe.isNotEmpty() ? " (" + exe + ")" : String()), "window", p[0] + "\t" + p[2], p[1], p[2])); }
        for (auto& l : StringArray::fromLines(runAndRead({ ffmpeg.getFullPathName(), "-hide_banner", "-list_devices", "true", "-f", "dshow", "-i", "dummy" }))) if (l.contains("(video)") && l.contains("\"")) { const String nm = l.fromFirstOccurrenceOf("\"", false, false).upToLastOccurrenceOf("\"", false, false); r.add(mk("Camera: " + nm, "cam", nm, {}, nm)); }
       #elif JUCE_MAC
        bool vid = false; for (auto& l : StringArray::fromLines(runAndRead({ ffmpeg.getFullPathName(), "-hide_banner", "-f", "avfoundation", "-list_devices", "true", "-i", "" }))) { if (l.contains("video devices")) { vid = true; continue; } if (l.contains("audio devices")) vid = false; if (! vid || ! l.contains("] [")) continue; const String rest = l.fromLastOccurrenceOf("] [", false, false); const String idx = rest.upToFirstOccurrenceOf("]", false, false), nm = rest.fromFirstOccurrenceOf("] ", false, false).trim(); const bool scr = nm.startsWithIgnoreCase("Capture screen"); r.add(mk(scr ? "Screen " + nm.getLastCharacters(1) : "Camera: " + nm, scr ? "screen" : "cam", idx, {}, nm)); }
       #else
        const String disp = SystemStats::getEnvironmentVariable("DISPLAY", {}); if (disp.isNotEmpty()) r.add(mk("Whole screen", "screen", disp));
        for (int i = 0; i < 10; ++i) { const File dev("/dev/video" + String(i)); if (! dev.exists() || isLoopbackDevice(dev.getFullPathName())) continue; const String nm = File("/sys/class/video4linux/video" + String(i) + "/name").loadFileAsString().trim(); r.add(mk("Camera: " + (nm.isEmpty() ? dev.getFullPathName() : nm) + " (" + String(i) + ")", "cam", dev.getFullPathName(), {}, nm)); }
       #endif
        return r; }
    static Src webSrc(const String& url) { Src s("Web page: " + URL(url).getDomain().substring(0, 40), "web", url); s.full = true; return s; }
    // Finds a saved picture again on this computer: a camera by its name, a window by its program and title, the screen, a web page by its address. Missing ones come back as "none" with a note.
    Src resolve(const Src& want, const Array<Src>& all, String& note) { if (want.kind == "none" || want.kind.isEmpty()) return want; Src out = want; if (want.kind == "web") { Src w = webSrc(want.arg); out.label = w.label; return out; }
        const Src* hit = nullptr;
        for (auto& s : all) if (s.kind == want.kind) { if (want.kind == "screen" && (hit == nullptr || s.arg == want.arg)) hit = &s; if (want.kind == "cam" && s.title.isNotEmpty() && s.title == want.title && (hit == nullptr || s.arg == want.arg)) hit = &s; }
        if (want.kind == "window") { for (auto& s : all) if (s.kind == "window" && s.exe.equalsIgnoreCase(want.exe) && s.title == want.title) { hit = &s; break; } if (! hit) for (auto& s : all) if (s.kind == "window" && want.exe.isNotEmpty() && s.exe.equalsIgnoreCase(want.exe)) { hit = &s; break; } if (! hit) for (auto& s : all) if (s.kind == "window" && s.title == want.title) { hit = &s; break; } }
        if (! hit) { note << (note.isEmpty() ? "" : ", ") << want.label << " is not here"; Src n("No picture", "none", {}); return n; }
        out.label = hit->label; out.arg = hit->arg; out.exe = hit->exe; out.title = hit->title; return out; }

    // ---------- camera modes ----------
    // dshow prints a line per format: "  vcodec=mjpeg  min s=1280x720 fps=5 max s=1280x720 fps=30" or "  pixel_format=yuyv422  min s=... max s=..." (libavdevice/dshow.c)
    static Array<CamMode> parseDshowModes(const String& out) { Array<CamMode> r; for (auto& l : StringArray::fromLines(out)) { if (! l.contains("max s=")) continue; CamMode m; if (l.contains("vcodec=")) m.codec = l.fromFirstOccurrenceOf("vcodec=", false, false).upToFirstOccurrenceOf(" ", false, false).trim(); else if (l.contains("pixel_format=")) m.codec = l.fromFirstOccurrenceOf("pixel_format=", false, false).upToFirstOccurrenceOf(" ", false, false).trim(); else continue;
            const String mx = l.fromFirstOccurrenceOf("max s=", false, false); m.w = mx.upToFirstOccurrenceOf("x", false, false).getIntValue(); m.h = mx.fromFirstOccurrenceOf("x", false, false).upToFirstOccurrenceOf(" ", false, false).getIntValue(); m.fps = mx.fromFirstOccurrenceOf("fps=", false, false).upToFirstOccurrenceOf(" ", false, false).getDoubleValue(); bool dup = false; for (auto& x : r) dup = dup || x.str() == m.str(); if (! dup && m.w > 0 && m.h > 0 && m.fps > 0) r.add(m); } return r; }
    // avfoundation lists "  1280x720@[1.000000 30.000000]fps" under "Supported modes:" when asked for a size the camera does not have (libavdevice/avfoundation.m)
    static Array<CamMode> parseAvfModes(const String& out) { Array<CamMode> r; for (auto& l : StringArray::fromLines(out)) { if (! l.contains("@[") || ! l.contains("]fps")) continue; const String head = l.upToFirstOccurrenceOf("@[", false, false).trim(); const String sz = head.containsChar(' ') ? head.fromLastOccurrenceOf(" ", false, false) : head; CamMode m;
            m.w = sz.upToFirstOccurrenceOf("x", false, false).getIntValue(); m.h = sz.fromFirstOccurrenceOf("x", false, false).getIntValue(); m.fps = l.fromFirstOccurrenceOf("@[", false, false).fromFirstOccurrenceOf(" ", false, false).upToFirstOccurrenceOf("]", false, false).getDoubleValue(); bool dup = false; for (auto& x : r) dup = dup || x.str() == m.str(); if (! dup && m.w > 0 && m.h > 0 && m.fps > 0) r.add(m); } return r; }
    Array<CamMode> camModes(const Src& s) { Array<CamMode> r; if (s.kind != "cam" || ! available()) return r; auto addOnce = [&r] (const CamMode& m) { for (auto& x : r) if (x.str() == m.str()) return; if (m.w > 0 && m.h > 0 && m.fps > 0) r.add(m); };
       #if JUCE_WINDOWS
        // dshow prints a line per format: "  vcodec=mjpeg  min s=1280x720 fps=5 max s=1280x720 fps=30" or "  pixel_format=yuyv422  min s=... max s=..."
        r = parseDshowModes(runAndRead({ ffmpeg.getFullPathName(), "-hide_banner", "-f", "dshow", "-list_options", "true", "-i", "video=" + s.arg })); ignoreUnused(addOnce);
       #elif JUCE_MAC
        // avfoundation lists "Supported modes:  1280x720@[1.000000 30.000000]fps" when asked for a size the camera does not have
        r = parseAvfModes(runAndRead({ ffmpeg.getFullPathName(), "-hide_banner", "-f", "avfoundation", "-video_size", "2x2", "-i", s.arg + ":none" })); ignoreUnused(addOnce);
       #elif JUCE_LINUX
        // asked straight from the driver: formats, sizes and frame intervals
        int fd = ::open(s.arg.toRawUTF8(), O_RDWR | O_NONBLOCK); if (fd < 0) return r;
        for (uint32 fi = 0; fi < 64; ++fi) { v4l2_fmtdesc fdsc; std::memset(&fdsc, 0, sizeof(fdsc)); fdsc.index = fi; fdsc.type = V4L2_BUF_TYPE_VIDEO_CAPTURE; if (::ioctl(fd, VIDIOC_ENUM_FMT, &fdsc) != 0) break; const uint32 pf = fdsc.pixelformat; const String codec = pf == V4L2_PIX_FMT_MJPEG ? "mjpeg" : pf == V4L2_PIX_FMT_YUYV ? "yuyv422" : pf == V4L2_PIX_FMT_H264 ? "h264" : pf == V4L2_PIX_FMT_NV12 ? "nv12" : String(); if (codec.isEmpty()) continue;
            for (uint32 si = 0; si < 128; ++si) { v4l2_frmsizeenum fs; std::memset(&fs, 0, sizeof(fs)); fs.index = si; fs.pixel_format = pf; if (::ioctl(fd, VIDIOC_ENUM_FRAMESIZES, &fs) != 0 || fs.type != V4L2_FRMSIZE_TYPE_DISCRETE) break; double best = 0;
                for (uint32 ii = 0; ii < 32; ++ii) { v4l2_frmivalenum iv; std::memset(&iv, 0, sizeof(iv)); iv.index = ii; iv.pixel_format = pf; iv.width = fs.discrete.width; iv.height = fs.discrete.height; if (::ioctl(fd, VIDIOC_ENUM_FRAMEINTERVALS, &iv) != 0) break; if (iv.type == V4L2_FRMIVAL_TYPE_DISCRETE && iv.discrete.numerator > 0) best = std::max(best, (double) iv.discrete.denominator / iv.discrete.numerator); else if (iv.stepwise.min.numerator > 0) { best = std::max(best, (double) iv.stepwise.min.denominator / iv.stepwise.min.numerator); break; } }
                CamMode m; m.w = (int) fs.discrete.width; m.h = (int) fs.discrete.height; m.fps = best > 0 ? std::round(best * 100) / 100 : 30; m.codec = codec; addOnce(m); } }
        ::close(fd);
       #endif
        return r; }

    void addInput(StringArray& a, const Src& s) const { tq(a, "512"); if (s.kind == "lavfi") { a.addArray({ "-f", "lavfi", "-i", s.arg }); return; }   /* lavfi: made-up pictures, for the tests */ const CamMode m = CamMode::parse(s.mode); const bool hasMode = s.kind == "cam" && m.w > 0;
       #if JUCE_WINDOWS
        if (s.kind == "cam") { a.addArray({ "-f", "dshow", "-rtbufsize", "256M" }); if (hasMode) { a.addArray({ "-video_size", String(m.w) + "x" + String(m.h), "-framerate", String(m.fps, m.fps == std::floor(m.fps) ? 0 : 3) }); if (m.compressed()) a.addArray({ "-vcodec", m.codec }); else if (m.codec.isNotEmpty()) a.addArray({ "-pixel_format", m.codec }); } a.addArray({ "-i", "video=" + s.arg }); }
        else a.addArray({ "-f", "gdigrab", "-framerate", "30", "-draw_mouse", "1", "-i", s.kind == "window" ? "title=" + s.arg.fromFirstOccurrenceOf("\t", false, false) : String("desktop") });
       #elif JUCE_MAC
        if (hasMode) a.addArray({ "-f", "avfoundation", "-framerate", String(m.fps, 3), "-video_size", String(m.w) + "x" + String(m.h), "-i", s.arg + ":none" });
        else a.addArray({ "-f", "avfoundation", "-framerate", "30", "-capture_cursor", "1", "-i", s.arg + ":none" });
       #else
        if (s.kind == "cam") { a.addArray({ "-f", "v4l2" }); if (hasMode) a.addArray({ "-input_format", m.codec, "-video_size", String(m.w) + "x" + String(m.h), "-framerate", String(m.fps, m.fps == std::floor(m.fps) ? 0 : 2) }); a.addArray({ "-i", s.arg }); }
        else a.addArray({ "-f", "x11grab", "-framerate", "30", "-i", s.arg });
       #endif
    }
    // One picture source as a filter graph pad. Windows windows with gfxcapture are a source filter inside the graph (it does not open as an -i input), web pages come from their layer pipe, the rest are ffmpeg inputs.
    String srcPad(StringArray& a, String& pre, int& idx, const Src& s, const char* tag) {
        if (s.kind == "web") { if (auto* p = web.forName(String("web_") + tag)) { p->pipe->addInput(a, tqIn); return "[" + String(idx++) + ":v]"; } pre << "color=c=black@0:s=1280x720:r=15,format=rgba[w" << tag << "];"; return "[w" + String(tag) + "]"; }
       #if JUCE_WINDOWS
        if (s.kind == "window" && gfx) { pre << "gfxcapture=hwnd=" << s.arg.upToFirstOccurrenceOf("\t", false, false) << ":max_framerate=30:capture_cursor=1,hwdownload,format=bgra[g" << tag << "];"; return "[g" + String(tag) + "]"; }
       #endif
        addInput(a, s); return "[" + String(idx++) + ":v]"; }
    static String esc(String t) { return t.replace("\\", "/").replace(":", "\\:").replace("'", "").replace("%", "").replace(",", " ").replace(";", " "); }
    // keying for one picture; "remove still background" needs the backgroundkey filter (ffmpeg 6.0 and later) and skips the first pictures while the camera settles
    bool bgKey = false;
    String keyF(const Src& s, const String& tag) const { if (s.key == 4) return bgKey ? "select=gte(n\\,20)," + s.keyFilter(tag) : String(); return s.keyFilter(tag); }
    static String chain(const StringArray& f) { StringArray g; for (auto& x : f) if (x.isNotEmpty()) g.add(x); return g.joinIntoString(","); }

    // ---------- encoders ----------
    std::map<String, bool> encOk; std::map<String, String> encWhy; CriticalSection encLock;
    bool encWorks(const String& name) { if (name == "libx264") return true; const ScopedLock sl(encLock); auto it = encOk.find(name); if (it != encOk.end()) return it->second; String why; const bool ok = available() && Encoders::probe(ffmpeg, name, &why); encOk[name] = ok; encWhy[name] = why; return ok; }
    bool encKnown(const String& name) { const ScopedLock sl(encLock); return encOk.count(name) > 0; }
    String pickEncoder() { if (encPref == 2) return "libx264"; for (auto& c : Encoders::candidates()) if (c.gpu && encWorks(c.name)) return c.name; return "libx264"; }
    static String encLabel(const String& name) { for (auto& c : Encoders::candidates()) if (c.name == name) return c.label; return name; }
    // probes the graphics card encoders in the background, once, so GO LIVE does not wait for it
    struct EncProbe : Thread { Video& v; EncProbe(Video& vv) : Thread("encoder check"), v(vv) {} void run() override { for (auto& c : Encoders::candidates()) { if (threadShouldExit()) return; if (c.gpu) v.encWorks(c.name); } } } encProbe { *this };
    // streaming and the replay share one encode; recording gets its own (it keeps more quality)
    StringArray liveArgs(const String& enc) const { if (enc == "libx264") return { "-c:v", "libx264", "-preset", "veryfast", "-b:v", String(kbps) + "k", "-maxrate", String(kbps) + "k", "-bufsize", String(kbps * 2) + "k", "-g", "60", "-pix_fmt", "yuv420p" }; return Encoders::args(enc, kbps); }
    StringArray recArgs(const String& enc) const { if (enc == "libx264") return { "-c:v", "libx264", "-preset", "veryfast", "-crf", "20", "-pix_fmt", "yuv420p" }; return Encoders::args(enc, std::max(kbps * 2, 10000)); }

    // ---------- stream destinations and the replay buffer ----------
    Array<Dest> liveDests() const { Array<Dest> r; for (auto& d : dests) if (d.on && (d.valid() || (allowFileDests && d.url().isNotEmpty()))) r.add(d); return r; }
    static File replayDir() { return Engine::dataDir().getChildFile("replay"); }
    int replayWrap() const { return replaySec / 2 + 6; }
    void clearReplay() { for (auto& f : replayDir().findChildFiles(File::findFiles, false, "replay*.ts")) f.deleteFile(); }
    String teeSlaves(const Array<Dest>& D) const { StringArray sl;
        for (auto& d : D) sl.add(teeEscape("[f=flv:onfail=ignore:use_fifo=1:fifo_options=drop_pkts_on_overflow=1\\:attempt_recovery=1\\:recovery_wait_time=2\\:max_recovery_attempts=0\\:restart_with_keyframe=1]" + d.url()));
        if (replayOn) sl.add(teeEscape("[f=segment:onfail=ignore:use_fifo=1:fifo_options=drop_pkts_on_overflow=1:segment_time=2:segment_wrap=" + String(replayWrap()) + ":reset_timestamps=1:segment_format=mpegts:bsfs/v=dump_extra=freq=keyframe]" + replayDir().getChildFile("replay%03d.ts").getFullPathName().replace("\\", "/")));
        return sl.joinIntoString("|"); }

    StringArray command(const File& recFile) { StringArray a { ffmpeg.getFullPathName(), "-hide_banner", "-loglevel", "warning", "-y" }; const bool rec = recFile != File(); const Array<Dest> D = streaming ? liveDests() : Array<Dest>(); const bool live = ! D.isEmpty() || replayOn, out = rec || live; const int nt = jlimit(1, 4, tracks.size()); int vi = 0;
        const String enc = encUsed.isEmpty() ? String("libx264") : encUsed; if (out) a.addArray(Encoders::globalArgs(enc));
        if (out) { tq(a, "1024"); a.addArray({ "-f", "f32le", "-ar", String((int) e.sr), "-ac", String(nt * 2), "-i", feeder.path }); vi = 1; }
        String fc, pre; int idx = vi; String mref; if (mainSrc.kind == "none") { a.addArray({ "-f", "lavfi", "-i", "color=c=0x040908:s=1280x720:r=30" }); mref = "[" + String(idx++) + ":v]"; } else mref = srcPad(a, pre, idx, mainSrc, "m");
        const String mkey = keyF(mainSrc, "m"); fc << mref << chain({ mainSrc.cropFilter(), mkey, "scale=1280:720:force_original_aspect_ratio=decrease,pad=1280:720:(ow-iw)/2:(oh-ih)/2" + String(mkey.isNotEmpty() ? ":color=black@0" : ""), "setsar=1,fps=30" });
        if (mkey.isNotEmpty()) { pre << "color=c=0x040908:s=1280x720:r=30[mbase];"; fc << "[mk];[mbase][mk]overlay=0:0:format=auto,format=yuv420p[bg]"; } else fc << "[bg]"; String cur = "bg";
        auto small = [&] (const Src& s, const char* tag, int cn) { const String ref = srcPad(a, pre, idx, s, tag); const int pw = pipSize == 0 ? 256 : pipSize == 1 ? 384 : 560; const String x = (cn == 0 || cn == 2) ? "24" : "W-w-24", y = cn < 2 ? "24" : "H-h-24";
            const String sc = s.full ? String("scale=1280:720:force_original_aspect_ratio=decrease") : "scale=" + String(pw) + ":-2"; const String nxt = String("v_") + tag;
            fc << ";" << ref << chain({ s.cropFilter(), sc, keyF(s, tag) }) << "[o" << tag << "];[" << cur << "][o" << tag << "]overlay=" << (s.full ? String("(W-w)/2:(H-h)/2") : x + ":" + y) << ":format=auto[" << nxt << "]"; cur = nxt; };
        if (pipSrc.kind != "none") small(pipSrc, "p", corner); if (thirdSrc.kind != "none") small(thirdSrc, "t", 3 - corner);
        if (text.isNotEmpty()) { const File font = Engine::dataDir().getChildFile("picture-font.ttf"); if (! font.existsAsFile()) font.replaceWithData(BinaryData::BarlowCondensedBold_ttf, (size_t) BinaryData::BarlowCondensedBold_ttfSize); fc << ";[" << cur << "]drawtext=fontfile='" << esc(font.getFullPathName()) << "':text='" << esc(text) << "':x=(w-text_w)/2:y=h-text_h-40:fontsize=54:fontcolor=white:box=1:boxcolor=black@0.55:boxborderw=14[v2]"; cur = "v2"; }
        fxPipe.addInput(a, tqIn); fc << ";[" << cur << "][" << idx << ":v]overlay=0:0:format=auto[v3]"; cur = "v3"; ++idx;
        const bool camFile = vcam && camDev.isNotEmpty(), camBig = vcam && ! camFile;   // camFile: Linux, ffmpeg writes to the loopback device itself. camBig: Windows, the app passes big pictures on
        const int nOutV = 1 + (rec ? 1 : 0) + (live ? 1 : 0) + (camFile ? 1 : 0); fc << ";[" << cur << "]split=" << nOutV << "[vp0]"; if (rec) fc << "[vrec]"; if (live) fc << "[vstr]"; if (camFile) fc << "[vcamo]"; if (camBig) fc << ";[vp0]fps=15,format=bgra[prev]"; else fc << ";[vp0]fps=10,scale=" << PW << ":" << PH << "[prev]";
        const bool gpu = enc != "libx264"; if (gpu && rec) fc << ";[vrec]" << Encoders::tailFilter(enc) << "[vrecE]"; if (gpu && live) fc << ";[vstr]" << Encoders::tailFilter(enc) << "[vstrE]";
        if (out) for (int t = 0; t < nt; ++t) fc << ";[0:a]pan=stereo|c0=c" << t * 2 << "|c1=c" << t * 2 + 1 << (t == 0 && live && rec ? ",asplit=2[a0][as]" : "[a" + String(t) + "]");
        a.addArray({ "-filter_complex", pre + fc });
        if (rec) { a.addArray({ "-map", gpu ? "[vrecE]" : "[vrec]" }); for (int t = 0; t < nt; ++t) a.addArray({ "-map", "[a" + String(t) + "]" }); a.addArray(recArgs(enc)); a.addArray({ "-c:a", "aac", "-b:a", "192k", recFile.getFullPathName() }); }
        if (live) { a.addArray({ "-map", gpu ? "[vstrE]" : "[vstr]", "-map", rec ? "[as]" : "[a0]" }); a.addArray(liveArgs(enc)); a.addArray({ "-c:a", "aac", "-b:a", "160k", "-ar", "48000" });
            if (D.size() == 1 && ! replayOn) a.addArray({ "-f", "flv", D[0].url() });   // one site: the plain path, as before
            else a.addArray({ "-flags:v", "+global_header", "-flags:a", "+global_header", "-f", "tee", teeSlaves(D) }); }
        if (camFile) a.addArray({ "-map", "[vcamo]", "-c:v", "rawvideo", "-pix_fmt", "yuv420p", "-f", camFmt, camDev });
        a.addArray({ "-map", "[prev]", "-f", "rawvideo", "-pix_fmt", camBig ? "bgra" : "rgb24", "pipe:1" }); return a; }
    static constexpr const char* noLoopback = "No v4l2loopback camera device was found";
    void camOff() {
       #if JUCE_WINDOWS
        if (cam) { smwCamStop(cam); cam = nullptr; }
       #endif
    }
    void stopPipes() { fxPipe.stopNow(); for (auto* p : web.pages) if (p->pipe) p->pipe->stopNow(); }
    void stopAll() { signalThreadShouldExit(); startSig = {};
        feeder.drain = true; if (filesOpen && proc.running() && proc.write("q", 1)) for (int i = 0; i < 60 && proc.running(); ++i) Thread::sleep(50);   // like pressing q: ffmpeg finishes the recording file and the streams itself
        filesOpen = false; wanted = false; fxPipe.signalThreadShouldExit(); for (auto* p : web.pages) if (p->pipe) p->pipe->signalThreadShouldExit(); signalThreadShouldExit(); feeder.signalThreadShouldExit(); e.taps[0].on = false; 
       #if JUCE_WINDOWS
        proc.stop(); stopPipes(); feeder.stopNow();   /* ffmpeg first: a writer blocked on a full pipe is freed when ffmpeg closes its end */
       #else
        stopPipes(); proc.stop(); feeder.stopNow();   /* layer writers never block here; if ffmpeg is still there after "q", SIGINT lets it finish its files */
       #endif
        stopThread(3000); status = "off"; if (replayOn) clearReplay(); }
    // the web pages wanted by the three picture slots; the browser is (re)started only when they change
    void syncWeb() { StringArray urls, names; Array<bool> clr; const Src* sl[3] = { &mainSrc, &pipSrc, &thirdSrc }; const char* tg[3] = { "m", "p", "t" }; for (int i = 0; i < 3; ++i) if (sl[i]->kind == "web") { urls.add(sl[i]->arg); clr.add(sl[i]->webClear); names.add(String("web_") + tg[i]); }
        if (urls.isEmpty()) { web.stop(); return; } if (web.wants(urls, clr)) web.start(urls, clr, names); }
    bool usesWeb() const { return mainSrc.kind == "web" || pipSrc.kind == "web" || thirdSrc.kind == "web"; }
    // (re)starts ffmpeg with the current choices. Preview runs whenever the video side is open.
    String restart(bool preview) { const bool rec = recording, str = streaming; stopAll(); recording = rec; streaming = str; if (! preview && ! rec && ! str && ! vcam) { camOff(); web.stop(); return {}; }
       #if JUCE_WINDOWS
        if (vcam && ! cam) { String err; cam = smwCamStart(1280, 720, SMW_CAM_CLSID, err); if (! cam) { vcam = false; return err; } } else if (! vcam) camOff();
        camDev = {};
       #elif JUCE_LINUX
        if (vcam && camFmt == "v4l2") { camDev = loopbackDevices()[0]; if (camDev.isEmpty()) { vcam = false; return noLoopback; } } else if (! vcam) camDev = {};
       #else
        camDev = {}; if (vcam) { vcam = false; return "The virtual camera works on Windows 11 and Linux only, for now"; }
       #endif
        const bool camBig = vcam && camDev.isEmpty(); fw = camBig ? 1280 : PW; fh = camBig ? 720 : PH; bpp = camBig ? 4 : 3; if (! available()) { recording = streaming = false; return "ffmpeg was not found, so pictures cannot run"; }
        if (str && liveDests().isEmpty()) { streaming = false; return "Add a site with its stream key first (STREAM SETUP)"; }
        File rf; if (rec) { File dir = File::getSpecialLocation(File::userMoviesDirectory).getChildFile("Streameowr"); dir.createDirectory(); rf = dir.getChildFile("Streameowr " + Time::getCurrentTime().formatted("%Y-%m-%d %H.%M.%S") + ".mkv"); lastFile = rf.getFullPathName(); }
        const bool live = str || replayOn; encUsed = (rec || live) ? pickEncoder() : String(); if (replayOn) { replayDir().createDirectory(); clearReplay(); }
        if (rec || live) { auto& t = e.taps[0]; t.fifo.reset(); const int nt = jlimit(1, 4, tracks.size()); for (int i = 0; i < 4; ++i) t.outs[i] = i < tracks.size() ? tracks[i] : 0; t.n = nt; t.on = true; }
        syncWeb(); for (auto& d : dests) d.status = {};
        fx.clear(); fxDirty = true; fxTick(); fxPipe.startThread(); for (auto* p : web.pages) if (p->pipe) p->pipe->startThread();
        filesOpen = rec || live; feeder.drain = false; if (rec || live) feeder.startThread();
        if (! proc.start(command(rf), logFile())) { stopPipes(); feeder.stopNow(); filesOpen = false; recording = streaming = false; e.taps[0].on = false; return "Could not start ffmpeg"; }
        startSig = lookSig(); for (int i = 0; i < 3; ++i) sent[i] = Sent::of(*slots()[i]);
        wanted = true; status = String(str ? "LIVE" : "") + (str && rec ? " + " : "") + (rec ? "REC" : "") + (! str && ! rec ? "preview" : "") + (vcam ? " + camera out" + (camDev.isNotEmpty() ? " (" + camDev + ")" : String()) : String()) + (replayOn ? " + replay" : String()) + (encUsed.isNotEmpty() ? dot2() + (encUsed == "libx264" ? String("processor") : encUsed.fromFirstOccurrenceOf("_", false, false).toUpperCase()) : String());
        startThread(); return usesWeb() ? web.error() : String(); }
    // ---------- live changes: keying similarity, smooth and colour go to the running ffmpeg as filter commands (the "c" key on its stdin), with no restart ----------
    // Everything else about a picture (source, camera mode, size, crop, key on or off) changes the filter graph itself and still needs a restart.
    struct Sent { String col, sim, bl; static Sent of(const Src& s) { return { "0x" + s.keyColour().toDisplayString(false), String(s.sim, 3), String(s.smooth, 3) }; } };
    Sent sent[3]; String startSig; bool flushing = false; std::shared_ptr<bool> alive = std::make_shared<bool>(true);
    std::array<Src*, 3> slots() { return { &mainSrc, &pipSrc, &thirdSrc }; }
    static int keyClass(int k) { return k == 0 ? 0 : k == 4 ? 4 : 1; }
    String lookSig() { String s; for (auto* p : slots()) s << p->kind << "|" << p->arg << "|" << p->mode << "|" << (int) p->full << "|" << keyClass(p->key) << "|" << p->cl << "|" << p->cr << "|" << p->ct << "|" << p->cb << "|" << (int) p->webClear << ";"; return s; }
    bool canTweak() { return wanted && startSig.isNotEmpty() && proc.running() && lookSig() == startSig; }
    // ffmpeg takes one command about every tenth of a second, so one is sent at a time, and the newest values win
    bool sendOne() { static const char* tg[3] = { "m", "p", "t" }; for (int i = 0; i < 3; ++i) { const Src& s = *slots()[i]; if (s.key == 0) continue; const Sent now = Sent::of(s); const String f = String(s.key == 4 ? "backgroundkey@" : "chromakey@") + tg[i]; String c;
            if (now.sim != sent[i].sim) { c = f + " -1 similarity " + now.sim; sent[i].sim = now.sim; } else if (now.bl != sent[i].bl) { c = f + " -1 blend " + now.bl; sent[i].bl = now.bl; } else if (s.key != 4 && now.col != sent[i].col) { c = f + " -1 color " + now.col; sent[i].col = now.col; }
            if (c.isNotEmpty()) { const std::string line = "c" + c.toStdString() + "\n"; proc.write(line.data(), line.size()); ++tweaksSent; return true; } } return false; }
    void flush() { if (! canTweak() || ! sendOne()) { flushing = false; return; } flushing = true; std::weak_ptr<bool> w = alive; Timer::callAfterDelay(120, [this, w] { if (auto a = w.lock()) flush(); }); }
    int tweaksSent = 0;
    // true: the change is on its way to the running picture, no restart needed
    bool tweak() { if (! canTweak()) return false; if (! flushing) flush(); return true; }
    // a stream key must never show on screen (the screen may be the thing being streamed): every key is taken out of text that came from ffmpeg
    String redact(String t) const { for (auto& d : dests) { const String k = d.key.trim(); if (k.length() >= 4) t = t.replace(k, "(key hidden)"); } return t; }
    static String dot2() { return String::fromUTF8(" \xc2\xb7 "); }
    // per site: what the ffmpeg messages say about it (read from the picture log)
    void pollDests() { if (! streaming || ! wanted) return; const String log = logFile().loadFileAsString().getLastCharacters(20000); const StringArray ll = StringArray::fromLines(log);
        for (auto& d : dests) { if (! d.on) { d.status = "off"; continue; } const String host = URL(d.server).getDomain(); String st = "sending"; for (auto& l : ll) if (host.isNotEmpty() && l.contains(host)) { if (l.containsIgnoreCase("error") || l.containsIgnoreCase("failed") || l.containsIgnoreCase("refused")) st = "trouble, trying again"; } d.status = st; } }

    // ---------- replay: the last seconds, written from the segments on disk into one file ----------
    std::atomic<int> saving { 0 };
    bool replayRunning() const { return wanted && replayOn; }
    // copies the newest segments aside (the ring keeps writing), joins them with the concat demuxer without encoding again
    String saveReplayNow(File& outFile) { auto segs = replayDir().findChildFiles(File::findFiles, false, "replay*.ts"); if (segs.isEmpty()) return "The replay has nothing yet";
        std::sort(segs.begin(), segs.end(), [] (const File& x, const File& y) { return x.getLastModificationTime() < y.getLastModificationTime(); }); const int want = replaySec / 2 + 1; while (segs.size() > want) segs.remove(0);
        const File stage = Engine::dataDir().getChildFile("replay-save"); stage.deleteRecursively(); stage.createDirectory(); StringArray lines; int n = 0; for (auto& f : segs) { if (f.getSize() < 1000) continue; const File c = stage.getChildFile("part" + String(n++).paddedLeft('0', 3) + ".ts"); if (f.copyFileTo(c)) lines.add(concatLine(c)); }
        if (lines.isEmpty()) return "The replay has nothing yet"; const File list = stage.getChildFile("list.txt"); list.replaceWithText(lines.joinIntoString("\n") + "\n");
        if (outFile == File()) { File dir = File::getSpecialLocation(File::userMoviesDirectory).getChildFile("Streameowr"); dir.createDirectory(); outFile = dir.getChildFile("Replay " + Time::getCurrentTime().formatted("%Y-%m-%d %H.%M.%S") + ".mp4"); }
        ChildProcess c; if (! c.start(StringArray { ffmpeg.getFullPathName(), "-hide_banner", "-loglevel", "error", "-y", "-f", "concat", "-safe", "0", "-i", list.getFullPathName(), "-c", "copy", "-movflags", "+faststart", outFile.getFullPathName() }, ChildProcess::wantStdOut | ChildProcess::wantStdErr)) return "Could not start ffmpeg";
        const String o = c.readAllProcessOutput(); c.waitForProcessToFinish(60000); stage.deleteRecursively(); if (! outFile.existsAsFile() || outFile.getSize() < 2000) return "The replay could not be saved: " + o.trim().substring(0, 100); return {}; }
    void saveReplay(std::function<void(String)> done) { if (! replayRunning()) { done("Switch REPLAY on first, it keeps the last " + String(replaySec) + " seconds"); return; } if (saving.load() > 0) { done("A replay is being saved already"); return; } ++saving;
        Thread::launch([this, done] { File f; const String err = saveReplayNow(f); const String msg = err.isNotEmpty() ? err : "Replay saved: " + f.getFileName(); MessageManager::callAsync([done, msg] { done(msg); }); --saving; }); }

    void run() override { std::vector<uint8> buf((size_t) (fw * fh * bpp)); size_t got = 0; for (;;) {   /* reads until ffmpeg closes its output: when asked to stop it keeps reading, so ffmpeg never waits on a full preview pipe while it finishes its files */ const int r = proc.read(buf.data() + got, (int) std::min<size_t>(buf.size() - got, (size_t) 1 << 20)); if (r <= 0) { if (! threadShouldExit()) { const String tail = redact(StringArray::fromLines(logFile().loadFileAsString()).joinIntoString(" ")).getLastCharacters(140); MessageManager::callAsync([this, tail] { if (wanted) { status = "stopped: " + tail; recording = streaming = false; e.taps[0].on = false; } }); } return; } got += (size_t) r; if (got < buf.size()) continue; got = 0;
           #if JUCE_WINDOWS
            if (bpp == 4 && cam) smwCamFrame(cam, buf.data());
           #endif
            Image im(Image::RGB, PW, PH, false); { Image::BitmapData bd(im, Image::BitmapData::writeOnly); for (int y = 0; y < PH; ++y) { uint8* d = bd.getLinePointer(y); const uint8* s = buf.data() + (size_t) ((y * fh / PH) * fw * bpp); for (int x = 0; x < PW; ++x) { const uint8* q = s + (size_t) ((x * fw / PW) * bpp); if (bpp == 4) { d[x * bd.pixelStride] = q[0]; d[x * bd.pixelStride + 1] = q[1]; d[x * bd.pixelStride + 2] = q[2]; } else { d[x * bd.pixelStride + 2] = q[0]; d[x * bd.pixelStride + 1] = q[1]; d[x * bd.pixelStride] = q[2]; } } } } { const ScopedLock sl(lock); frame = im; } ++frames; } }
    Image current() { const ScopedLock sl(lock); return frame; }
};
}
