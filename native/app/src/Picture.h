// Streameowr picture desk, part 2: the pieces the ffmpeg command is built from.
// Picture sources with their adjustments, camera modes, the video encoders, layers the app draws (pad effects, Screens),
// web pages drawn by a headless Chrome, Edge or Chromium, and the built-in Screens.
#pragma once
namespace smw {

// ---------- one picture source and how it is adjusted ----------
struct Src {
    String label, kind, arg;          // kind: none, screen, window, cam, web
    String exe, title;                // window: the program and the window title, to find it again later
    String mode;                      // camera: "1280x720@30/mjpeg", empty for the camera's own default
    bool full = false;                // second and third picture: fill the whole picture instead of sitting in a corner
    int key = 0;                      // 0 off, 1 green screen, 2 blue screen, 3 custom colour, 4 still background
    Colour keyCol { 0xff00d040 }; float sim = 0.15f, smooth = 0.08f;
    float cl = 0, cr = 0, ct = 0, cb = 0;   // crop, as parts of the width and height
    bool webClear = true;             // web page: force a see-through page background
    Src() = default;
    Src(const String& l, const String& k, const String& a) : label(l), kind(k), arg(a) {}
    bool cropped() const { return cl > 0.001f || cr > 0.001f || ct > 0.001f || cb > 0.001f; }
    Colour keyColour() const { return key == 1 ? Colour(0xff00ff00) : key == 2 ? Colour(0xff0000ff) : keyCol; }
    void takeLook(const Src& o) { full = o.full; key = o.key; keyCol = o.keyCol; sim = o.sim; smooth = o.smooth; cl = o.cl; cr = o.cr; ct = o.ct; cb = o.cb; webClear = o.webClear; mode = o.mode; }
    var toVar() const { var o = vobj(); vset(o, "label", label); vset(o, "kind", kind); vset(o, "arg", kind == "window" ? arg.fromFirstOccurrenceOf("\t", false, false) : arg); vset(o, "exe", exe); vset(o, "title", title); vset(o, "mode", mode); vset(o, "full", full); vset(o, "key", key); vset(o, "kc", "#" + keyCol.toDisplayString(false)); vset(o, "sim", sim); vset(o, "smooth", smooth); vset(o, "crop", Array<var> { cl, cr, ct, cb }); vset(o, "clear", webClear); return o; }
    static Src fromVar(const var& v) { Src s; if (! v.isObject()) return s; s.label = v["label"].toString(); s.kind = v["kind"].toString(); s.arg = v["arg"].toString(); s.exe = v["exe"].toString(); s.title = v["title"].toString(); s.mode = v["mode"].toString(); s.full = (bool) v["full"]; s.key = jlimit(0, 4, (int) v["key"]); if (v["kc"].toString().length() == 7) s.keyCol = Colour::fromString("ff" + v["kc"].toString().substring(1)); if (v["sim"].isDouble() || v["sim"].isInt()) s.sim = jlimit(0.01f, 0.6f, (float) v["sim"]); if (v["smooth"].isDouble() || v["smooth"].isInt()) s.smooth = jlimit(0.0f, 0.5f, (float) v["smooth"]);
        if (v["crop"].isArray() && v["crop"].size() == 4) { s.cl = jlimit(0.0f, 0.45f, (float) v["crop"][0]); s.cr = jlimit(0.0f, 0.45f, (float) v["crop"][1]); s.ct = jlimit(0.0f, 0.45f, (float) v["crop"][2]); s.cb = jlimit(0.0f, 0.45f, (float) v["crop"][3]); } s.webClear = ! (v["clear"].isBool() && ! (bool) v["clear"]); if (s.kind.isEmpty()) s.kind = "none"; return s; }
    // the ffmpeg filters for the crop and the keying, put in front of the picture's scaling ("" when there is nothing to do)
    String cropFilter() const { if (! cropped()) return {}; const float w = 1 - cl - cr, h = 1 - ct - cb; return "crop=w=iw*" + String(w, 4) + ":h=ih*" + String(h, 4) + ":x=iw*" + String(cl, 4) + ":y=ih*" + String(ct, 4); }
    // the keying filters carry a name (chromakey@m, backgroundkey@p ...), so similarity, smooth and colour can be changed while ffmpeg runs
    String keyFilter(const String& tag) const { if (key == 0) return {}; if (key == 4) return "format=yuva420p,backgroundkey@" + tag + "=threshold=1:similarity=" + String(sim, 3) + ":blend=" + String(smooth, 3);
        return "format=yuva420p,chromakey@" + tag + "=color=0x" + keyColour().toDisplayString(false) + ":similarity=" + String(sim, 3) + ":blend=" + String(smooth, 3); }
};

// ---------- camera modes (size, pictures a second, and the way the camera sends them) ----------
struct CamMode { int w = 0, h = 0; double fps = 0; String codec;   // codec: mjpeg, h264, or a raw pixel format such as yuyv422
    String str() const { return String(w) + "x" + String(h) + "@" + String(fps, fps == std::floor(fps) ? 0 : 3) + "/" + codec; }
    static CamMode parse(const String& s) { CamMode m; if (! s.containsChar('x')) return m; m.w = s.upToFirstOccurrenceOf("x", false, false).getIntValue(); m.h = s.fromFirstOccurrenceOf("x", false, false).upToFirstOccurrenceOf("@", false, false).getIntValue(); m.fps = s.fromFirstOccurrenceOf("@", false, false).upToFirstOccurrenceOf("/", false, false).getDoubleValue(); m.codec = s.fromFirstOccurrenceOf("/", false, false); return m; }
    bool compressed() const { return codec == "mjpeg" || codec == "h264"; }
    String label() const { return String(w) + " x " + String(h) + ", " + String((int) std::round(fps)) + " a second" + (codec == "mjpeg" ? ", MJPEG" : codec == "h264" ? ", H.264" : codec.isNotEmpty() ? ", raw" : String()); } };

// The best default: 1920x1080 or 1280x720 at about 30 pictures a second, MJPEG when the camera offers it at that size (raw 1080p over USB 2 is often limited to 5 a second).
inline String bestCamMode(const Array<CamMode>& ms) { const CamMode* best = nullptr; auto score = [] (const CamMode& m) { double s = 0; if (m.w == 1920 && m.h == 1080) s = 100; else if (m.w == 1280 && m.h == 720) s = 90; else s = std::min(80.0, m.w * m.h / 30000.0); if (m.fps >= 29) s += 50; else if (m.fps >= 24) s += 30; else s -= 40; if (m.codec == "mjpeg") s += 8; if (m.codec == "h264") s -= 5; return s; };
    for (auto& m : ms) if (best == nullptr || score(m) > score(*best)) best = &m; return best ? best->str() : String(); }

// ---------- video encoders ----------
struct Encoders {
    struct One { String name, label; bool gpu = false; };
    static Array<One> candidates() { Array<One> r;
       #if JUCE_WINDOWS
        r.add({ "h264_nvenc", "NVIDIA graphics card (NVENC)", true }); r.add({ "h264_amf", "AMD graphics card (AMF)", true }); r.add({ "h264_qsv", "Intel graphics (Quick Sync)", true });
       #elif JUCE_MAC
        r.add({ "h264_videotoolbox", "Mac video engine (VideoToolbox)", true });
       #else
        r.add({ "h264_nvenc", "NVIDIA graphics card (NVENC)", true }); r.add({ "h264_vaapi", "Graphics card (VA-API)", true });
       #endif
        r.add({ "libx264", "Processor (x264)", false }); return r; }
    static String vaapiDevice() { for (int i = 128; i < 136; ++i) { const File f("/dev/dri/renderD" + String(i)); if (f.exists()) return f.getFullPathName(); } return {}; }
    // options in front of the inputs (VA-API needs its device)
    static StringArray globalArgs(const String& enc) { if (enc == "h264_vaapi") { const String d = vaapiDevice(); if (d.isNotEmpty()) return { "-vaapi_device", d }; } return {}; }
    // filters the encoder needs at the end of its picture branch
    static String tailFilter(const String& enc) { return enc == "h264_vaapi" ? "format=nv12,hwupload" : enc == "h264_qsv" ? "format=nv12" : "format=yuv420p"; }
    // Streaming settings: constant bitrate, a keyframe every 2 seconds (30 pictures a second), the encoder's low latency setting where it has one.
    // Option names are the ones in ffmpeg's libavcodec (nvenc_h264.c, amfenc_h264.c, qsvenc.h, videotoolboxenc.c, vaapi_encode.c).
    static StringArray args(const String& enc, int kbps) { const String b = String(kbps) + "k", buf = String(kbps * 2) + "k"; StringArray a { "-c:v", enc };
        if (enc == "h264_nvenc") a.addArray({ "-preset", "p4", "-tune", "ll", "-rc", "cbr", "-b:v", b, "-maxrate", b, "-bufsize", buf, "-bf", "0" });
        else if (enc == "h264_amf") a.addArray({ "-usage", "lowlatency", "-quality", "balanced", "-rc", "cbr", "-b:v", b, "-maxrate", b, "-bufsize", buf });
        else if (enc == "h264_qsv") a.addArray({ "-preset", "veryfast", "-look_ahead", "0", "-b:v", b, "-maxrate", b, "-bufsize", buf, "-bf", "0" });   // maxrate equal to the bitrate means CBR in qsvenc.c
        else if (enc == "h264_videotoolbox") a.addArray({ "-realtime", "1", "-allow_sw", "0", "-b:v", b, "-maxrate", b, "-bufsize", buf });
        else if (enc == "h264_vaapi") a.addArray({ "-b:v", b, "-maxrate", b, "-bufsize", buf });   // maxrate equal to the bitrate means CBR in vaapi_encode.c
        else a.addArray({ "-preset", "veryfast", "-b:v", b, "-maxrate", b, "-bufsize", buf });
        a.addArray({ "-g", "60", "-keyint_min", "60" }); return a; }
    // one tiny real encode: a few test pictures into nothing. True when this encoder works on this computer.
    static bool probe(const File& ffmpeg, const String& enc, String* why = nullptr) { StringArray a { ffmpeg.getFullPathName(), "-hide_banner", "-loglevel", "error" }; a.addArray(globalArgs(enc)); if (enc == "h264_vaapi" && vaapiDevice().isEmpty()) { if (why) *why = "no /dev/dri render device"; return false; }
        a.addArray({ "-f", "lavfi", "-i", "testsrc2=s=1280x720:r=30", "-frames:v", "12", "-vf", tailFilter(enc) }); a.addArray(args(enc, 4500)); a.addArray({ "-f", "null", "-" });
        ChildProcess c; if (! c.start(a, ChildProcess::wantStdOut | ChildProcess::wantStdErr)) { if (why) *why = "could not start ffmpeg"; return false; } const String out = c.readAllProcessOutput(); const bool done = c.waitForProcessToFinish(15000); if (! done) c.kill(); const bool ok = done && c.getExitCode() == 0; if (why) *why = ok ? String() : StringArray::fromLines(out.trim())[0].substring(0, 120); return ok; }
};

// ---------- a picture layer the app draws and hands to ffmpeg as raw RGBA pictures through a named pipe ----------
struct LayerPipe : Thread { const int W, H; std::vector<uint8> frame; CriticalSection cs; String path;
    LayerPipe(const String& name, int w, int h) : Thread("picture layer " + name), W(w), H(h), frame((size_t) (w * h * 4), (uint8) 0) {
       #if JUCE_WINDOWS
        path = "\\\\.\\pipe\\streameowr_" + name;
       #else
        path = Engine::dataDir().getChildFile("picture-" + name + ".pipe").getFullPathName();
       #endif
    }
    int mkErr = 0, starts = 0;   // for the self test report
   #if ! JUCE_WINDOWS
    // the named pipe must exist before ffmpeg is started, so it is made here and not on the thread (that was a race)
    void startThread() { ++starts; stopThread(3000); ::unlink(path.toRawUTF8()); mkErr = ::mkfifo(path.toRawUTF8(), 0600) != 0 ? errno : 0; if (mkErr) return; Thread::startThread(); }
   #endif
    // ffmpeg counts the pictures at 15 a second; they are written a little faster so the layer never holds the program picture back
    void run() override { std::vector<uint8> local(frame.size());
       #if JUCE_WINDOWS
        void* h = smwPipeCreate(path); if (! h) return; if (! smwPipeConnect(h) || threadShouldExit()) { smwClose(h); return; }
        while (! threadShouldExit()) { { const ScopedLock sl(cs); std::memcpy(local.data(), frame.data(), local.size()); } if (! smwWrite(h, local.data(), local.size())) break; wait(40); } smwClose(h);
       #else
        int fd = -1; while (! threadShouldExit() && (fd = ::open(path.toRawUTF8(), O_WRONLY | O_NONBLOCK)) < 0) wait(50); if (fd < 0) { ::unlink(path.toRawUTF8()); return; } 
        while (! threadShouldExit()) { { const ScopedLock sl(cs); std::memcpy(local.data(), frame.data(), local.size()); } if (! pipeWrite(fd, local.data(), local.size(), *this)) break; wait(40); } ::close(fd); ::unlink(path.toRawUTF8());
       #endif
    }
    void stopNow() { signalThreadShouldExit();
       #if JUCE_WINDOWS
        smwPipeUnblock(path);
       #endif
        stopThread(1500); }
    // JUCE images hold premultiplied colours; ffmpeg wants straight RGBA
    void set(const Image& im) { if (! im.isValid()) return; const Image src = (im.getWidth() == W && im.getHeight() == H && im.getFormat() == Image::ARGB) ? im : im.rescaled(W, H).convertedToFormat(Image::ARGB); Image::BitmapData bd(src, Image::BitmapData::readOnly); const ScopedLock sl(cs); uint8* d = frame.data();
        for (int y = 0; y < H; ++y) { const uint8* s = bd.getLinePointer(y); for (int x = 0; x < W; ++x, s += bd.pixelStride) { const auto* px = (const PixelARGB*) s; const uint32 a = px->getAlpha(); if (a == 0) { d[0] = d[1] = d[2] = d[3] = 0; } else if (a == 255) { d[0] = px->getRed(); d[1] = px->getGreen(); d[2] = px->getBlue(); d[3] = 255; } else { d[0] = (uint8) std::min<uint32>(255, px->getRed() * 255u / a); d[1] = (uint8) std::min<uint32>(255, px->getGreen() * 255u / a); d[2] = (uint8) std::min<uint32>(255, px->getBlue() * 255u / a); d[3] = (uint8) a; } d += 4; } } }
    void clear() { const ScopedLock sl(cs); std::fill(frame.begin(), frame.end(), (uint8) 0); }
    // ffmpeg input arguments for this layer
    void addInput(StringArray& a, bool tqIn) const { if (tqIn) a.addArray({ "-thread_queue_size", "8" }); a.addArray({ "-f", "rawvideo", "-pix_fmt", "rgba", "-s", String(W) + "x" + String(H), "-framerate", "15", "-i", path }); }
};

// ---------- web pages: a headless Chrome, Edge or Chromium draws them, and sends every new picture with its see-through parts ----------
// The app talks to it over the DevTools protocol on 127.0.0.1 only. It uses its own empty profile in the app data folder,
// and its background services (sync, component updates, metrics) are switched off. Pages load only when the user picks them.
struct WsClient { StreamingSocket s; bool ok = false; CriticalSection wl;
    bool readExact(void* d, int n) { char* p = (char*) d; while (n > 0) { const int r = s.read(p, n, true); if (r <= 0) return false; p += r; n -= r; } return true; }
    bool writeAll(const void* d, int n) { const char* p = (const char*) d; while (n > 0) { const int w = s.write(p, n); if (w <= 0) return false; p += w; n -= w; } return true; }
    bool connect(int port, const String& path) { if (! s.connect("127.0.0.1", port, 4000)) return false; Random r; uint8 k[16]; for (auto& b : k) b = (uint8) r.nextInt(256); const String key = Base64::toBase64(k, 16);
        const String req = "GET " + path + " HTTP/1.1\r\nHost: 127.0.0.1:" + String(port) + "\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Key: " + key + "\r\nSec-WebSocket-Version: 13\r\n\r\n"; if (! writeAll(req.toRawUTF8(), (int) req.getNumBytesAsUTF8())) return false;
        std::string head; char c; while (head.size() < 8192) { if (! readExact(&c, 1)) return false; head += c; if (head.size() >= 4 && head.compare(head.size() - 4, 4, "\r\n\r\n") == 0) break; } ok = head.find(" 101") != std::string::npos; return ok; }
    bool frame(int op, const void* d, size_t n) { const ScopedLock sl(wl); std::vector<uint8> f; f.push_back((uint8) (0x80 | op)); if (n < 126) f.push_back((uint8) (0x80 | n)); else if (n < 65536) { f.push_back(0x80 | 126); f.push_back((uint8) (n >> 8)); f.push_back((uint8) n); } else { f.push_back(0x80 | 127); for (int i = 7; i >= 0; --i) f.push_back((uint8) ((uint64) n >> (8 * i))); }
        Random r; uint8 m[4]; for (auto& b : m) b = (uint8) r.nextInt(256); f.insert(f.end(), m, m + 4); const size_t at = f.size(); f.resize(at + n); for (size_t i = 0; i < n; ++i) f[at + i] = ((const uint8*) d)[i] ^ m[i & 3]; return writeAll(f.data(), (int) f.size()); }
    bool send(const String& t) { return frame(1, t.toRawUTF8(), t.getNumBytesAsUTF8()); }
    // one whole message (fragments joined); answers pings; false when the connection is gone
    bool recv(std::string& msg) { msg.clear(); for (;;) { uint8 h[2]; if (! readExact(h, 2)) return false; const int op = h[0] & 15; uint64 n = h[1] & 127; if (n == 126) { uint8 e[2]; if (! readExact(e, 2)) return false; n = ((uint64) e[0] << 8) | e[1]; } else if (n == 127) { uint8 e[8]; if (! readExact(e, 8)) return false; n = 0; for (int i = 0; i < 8; ++i) n = (n << 8) | e[i]; }
            uint8 m[4] {}; const bool masked = (h[1] & 0x80) != 0; if (masked && ! readExact(m, 4)) return false; if (n > ((uint64) 64 << 20)) return false; std::string p((size_t) n, '\0'); if (n > 0 && ! readExact(p.data(), (int) n)) return false; if (masked) for (size_t i = 0; i < p.size(); ++i) p[i] = (char) (p[i] ^ m[i & 3]);
            if (op == 8) return false; if (op == 9) { frame(10, p.data(), p.size()); continue; } if (op == 10) continue; msg += p; if (h[0] & 0x80) return true; } }
    void close() { ok = false; s.close(); } };

struct WebHost : Thread {
    struct Page { String name, url; bool clear = true; std::unique_ptr<LayerPipe> pipe; String session; std::atomic<int> frames { 0 }; };
    OwnedArray<Page> pages; Proc proc; WsClient ws; File browser; String note; CriticalSection errLock; String err_;
    void setError(const String& t) { const ScopedLock sl(errLock); err_ = t; }
    String error() const { const ScopedLock sl(errLock); return err_; } std::atomic<bool> ready { false }; int nextId = 1;
    WebHost() : Thread("web pages") {}
    ~WebHost() override { stop(); }
    static File findBrowser() { Array<File> c;
       #if JUCE_WINDOWS
        for (auto env : { "ProgramFiles(x86)", "ProgramFiles", "LOCALAPPDATA" }) { const String base = SystemStats::getEnvironmentVariable(env, {}); if (base.isEmpty()) continue; c.add(File(base).getChildFile("Microsoft/Edge/Application/msedge.exe")); c.add(File(base).getChildFile("Google/Chrome/Application/chrome.exe")); c.add(File(base).getChildFile("Chromium/Application/chrome.exe")); c.add(File(base).getChildFile("BraveSoftware/Brave-Browser/Application/brave.exe")); }
       #elif JUCE_MAC
        for (auto p : { "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome", "/Applications/Microsoft Edge.app/Contents/MacOS/Microsoft Edge", "/Applications/Chromium.app/Contents/MacOS/Chromium", "/Applications/Brave Browser.app/Contents/MacOS/Brave Browser" }) c.add(File(p));
       #else
        for (auto& d : StringArray::fromTokens(SystemStats::getEnvironmentVariable("PATH", "/usr/bin"), ":", "")) if (File::isAbsolutePath(d)) for (auto n : { "google-chrome", "google-chrome-stable", "chromium", "chromium-browser", "microsoft-edge", "brave-browser" }) c.add(File(d).getChildFile(n));
       #endif
        for (auto& f : c) if (f.existsAsFile()) return f; return {}; }
    static String browserName(const File& f) { const String n = f.getFileNameWithoutExtension().toLowerCase(); return n.contains("edge") ? "Microsoft Edge" : n.contains("brave") ? "Brave" : n.contains("chromium") ? "Chromium" : "Google Chrome"; }
    File profile() const { return Engine::dataDir().getChildFile("web-profile"); }
    // the pages wanted now, by picture slot; restarts the browser only when they change
    bool wants(const StringArray& urls, const Array<bool>& clear) { if (urls.size() != pages.size()) return true; for (int i = 0; i < urls.size(); ++i) if (pages[i]->url != urls[i] || pages[i]->clear != clear[i]) return true; return false; }
    void start(const StringArray& urls, const Array<bool>& clear, const StringArray& names) { stop(); setError({}); for (int i = 0; i < urls.size(); ++i) { auto* p = pages.add(new Page()); p->name = names[i]; p->url = urls[i]; p->clear = clear[i]; p->pipe = std::make_unique<LayerPipe>(names[i], 1280, 720); } if (pages.isEmpty()) return; browser = findBrowser(); if (browser == File()) { setError("Web pages need Google Chrome, Microsoft Edge or Chromium"); return; } startThread(); }
    void stop() { signalThreadShouldExit(); if (ws.ok) { ws.send("{\"id\":999999,\"method\":\"Browser.close\"}"); } ws.close(); stopThread(4000); proc.stop(); ready = false; for (auto* p : pages) if (p->pipe) p->pipe->stopNow(); pages.clear(); setError({}); }
    Page* forName(const String& n) { for (auto* p : pages) if (p->name == n && p->pipe) return p; return nullptr; }
    // one command; waits for its answer (events that come in the meantime are handled)
    var call(const String& method, const var& params, const String& session = {}) { const int id = nextId++; var o = vobj(); vset(o, "id", id); vset(o, "method", method); vset(o, "params", params.isObject() ? params : vobj()); if (session.isNotEmpty()) vset(o, "sessionId", session); if (! ws.send(JSON::toString(o, true))) return {}; std::string m;
        const double until = Time::getMillisecondCounterHiRes() + 10000; while (! threadShouldExit() && Time::getMillisecondCounterHiRes() < until) { if (! ws.recv(m)) return {}; if (event(m)) continue; const var r = JSON::parse(String::fromUTF8(m.data(), (int) m.size())); if ((int) r["id"] == id) { if (r["error"].isObject()) note = method + ": " + r["error"]["message"].toString(); return r["result"].isObject() ? r["result"] : var(vobj()); } } return {}; }
    static String field(const std::string& m, const char* key, size_t from = 0) { const std::string k = std::string("\"") + key + "\":"; const size_t at = m.find(k, from); if (at == std::string::npos) return {}; size_t p = at + k.size(); if (p < m.size() && m[p] == '"') { const size_t e = m.find('"', p + 1); return String::fromUTF8(m.data() + p + 1, (int) (e - p - 1)); } size_t e = p; while (e < m.size() && (std::isdigit((unsigned char) m[e]) || m[e] == '-')) ++e; return String::fromUTF8(m.data() + p, (int) (e - p)); }
    // a new picture of a page: decode it and hand it to that page's layer, then say thanks so the next one comes
    // the page sends its pictures once it has loaded, and again after it reloads itself
    void startCast(const String& sess) { ws.send("{\"id\":" + String(nextId++) + ",\"method\":\"Page.startScreencast\",\"params\":{\"format\":\"png\",\"maxWidth\":1280,\"maxHeight\":720,\"everyNthFrame\":1},\"sessionId\":\"" + sess + "\"}"); }
    bool event(const std::string& m) { if (m.find("\"method\":\"Page.loadEventFired\"") != std::string::npos) { const size_t at = m.rfind("\"sessionId\":\""); if (at != std::string::npos) startCast(field(m, "sessionId", at)); return true; }
        if (m.find("\"method\":\"Page.screencastFrame\"") == std::string::npos) return false; const size_t pa = m.find("\"params\":"); const String sess = field(m, "sessionId", m.rfind("\"sessionId\":\"") == std::string::npos ? 0 : m.rfind("\"sessionId\":\""));
        const size_t ds = m.find("\"data\":\""); String frameId; { const size_t ip = m.find("\"sessionId\":", pa); if (ip != std::string::npos) frameId = field(m, "sessionId", ip); }
        for (auto* p : pages) if (p->session == sess && ds != std::string::npos) { const size_t de = m.find('"', ds + 8); MemoryOutputStream png; Base64::convertFromBase64(png, String::fromUTF8(m.data() + ds + 8, (int) (de - ds - 8))); const Image im = ImageFileFormat::loadFrom(png.getData(), png.getDataSize()); if (im.isValid()) { p->pipe->set(im); ++p->frames; } }
        if (frameId.containsOnly("0123456789") && frameId.isNotEmpty()) ws.send("{\"id\":" + String(nextId++) + ",\"method\":\"Page.screencastFrameAck\",\"params\":{\"sessionId\":" + frameId + "},\"sessionId\":\"" + sess + "\"}"); return true; }
    void run() override { const File prof = profile(); prof.createDirectory(); prof.getChildFile("DevToolsActivePort").deleteFile();
        StringArray a { browser.getFullPathName(), "--headless=new", "--remote-debugging-port=0", "--user-data-dir=" + prof.getFullPathName(), "--no-first-run", "--no-default-browser-check", "--disable-background-networking", "--disable-component-update", "--disable-sync", "--disable-default-apps", "--disable-domain-reliability", "--disable-breakpad", "--metrics-recording-only", "--hide-scrollbars", "--autoplay-policy=no-user-gesture-required", "--window-size=1280,720", "about:blank" };
        if (! proc.start(a, Engine::dataDir().getChildFile("web-log.txt"))) { setError("Could not start " + browserName(browser)); return; }
        int port = 0; String path; for (int i = 0; i < 150 && ! threadShouldExit(); ++i) { const StringArray l = StringArray::fromLines(prof.getChildFile("DevToolsActivePort").loadFileAsString()); if (l.size() >= 2 && l[0].getIntValue() > 0 && l[1].startsWith("/")) { port = l[0].getIntValue(); path = l[1].trim(); break; } wait(100); }
        if (port == 0) { setError(browserName(browser) + " did not open its local control port"); return; } if (! ws.connect(port, path)) { setError("Could not talk to " + browserName(browser)); return; }
        for (auto* p : pages) { var cp = vobj(); vset(cp, "url", "about:blank"); const var t = call("Target.createTarget", cp); if (t["targetId"].toString().isEmpty()) { setError("The browser did not open a page. " + note); return; }
            var ap = vobj(); vset(ap, "targetId", t["targetId"]); vset(ap, "flatten", true); const var s = call("Target.attachToTarget", ap); p->session = s["sessionId"].toString(); if (p->session.isEmpty()) { setError("Could not attach to the page. " + note); return; }
            var dm = vobj(); vset(dm, "width", 1280); vset(dm, "height", 720); vset(dm, "deviceScaleFactor", 1); vset(dm, "mobile", false); call("Emulation.setDeviceMetricsOverride", dm, p->session);
            var bg = vobj(); var col = vobj(); vset(col, "r", 0); vset(col, "g", 0); vset(col, "b", 0); vset(col, "a", 0); vset(bg, "color", col); call("Emulation.setDefaultBackgroundColorOverride", bg, p->session);
            call("Page.enable", vobj(), p->session);
            if (p->clear) { var sc = vobj(); vset(sc, "source", "(()=>{const f=()=>{const s=document.createElement('style');s.textContent='html,body{background:transparent!important;background-color:rgba(0,0,0,0)!important;overflow:hidden!important}';(document.head||document.documentElement).appendChild(s);};if(document.readyState==='loading')document.addEventListener('DOMContentLoaded',f);else f();})()"); call("Page.addScriptToEvaluateOnNewDocument", sc, p->session); }
            var nv = vobj(); vset(nv, "url", p->url); call("Page.navigate", nv, p->session); }
        ready = true; std::string m; while (! threadShouldExit()) { if (! ws.recv(m)) break; event(m); } if (! threadShouldExit()) setError(browserName(browser) + " closed"); ready = false; }
};

// ---------- Screens: full pictures the app draws itself (starting soon, be right back...) ----------
struct Screen { String id, name, title, sub; Colour fg { 0xffffffff }, bg { 0xff1a1030 }, accent { 0xffFF1383 }; int bgMode = 0; String image; int count = 0; int anim = 0;   // bgMode: 0 colour, 1 picture file, 2 the main picture blurred. count: countdown in minutes. anim: 0 fade, 1 slow zoom, 2 floating particles, 3 pulse
    var toVar() const { var o = vobj(); vset(o, "id", id); vset(o, "name", name); vset(o, "title", title); vset(o, "sub", sub); vset(o, "fg", "#" + fg.toDisplayString(false)); vset(o, "bg", "#" + bg.toDisplayString(false)); vset(o, "accent", "#" + accent.toDisplayString(false)); vset(o, "bgMode", bgMode); vset(o, "image", image); vset(o, "count", count); vset(o, "anim", anim); return o; }
    void fromVar(const var& v) { if (! v.isObject()) return; auto col = [&] (const char* k, Colour& c) { const String s = v[k].toString(); if (s.length() == 7) c = Colour::fromString("ff" + s.substring(1)); }; if (v["title"].isString()) title = v["title"].toString().substring(0, 40); if (v["sub"].isString()) sub = v["sub"].toString().substring(0, 80); col("fg", fg); col("bg", bg); col("accent", accent); bgMode = jlimit(0, 2, (int) v["bgMode"]); image = v["image"].toString(); count = jlimit(0, 120, (int) v["count"]); anim = jlimit(0, 3, (int) v["anim"]); }
    static std::vector<Screen> defaults() { std::vector<Screen> r; auto add = [&] (const char* id, const char* nm, const char* t, const char* s, uint32 bg, uint32 ac, int cnt, int an) { Screen x; x.id = id; x.name = nm; x.title = t; x.sub = s; x.bg = Colour(bg); x.accent = Colour(ac); x.count = cnt; x.anim = an; r.push_back(x); };
        add("soon", "Starting soon", "STARTING SOON", "Grab a drink, we start in a moment", 0xff1a1030, 0xffFF1383, 5, 2); add("brb", "Be right back", "BE RIGHT BACK", "Stay tuned", 0xff0b2228, 0xff02EBBA, 0, 0); add("break", "Break", "SHORT BREAK", "Back in a few minutes", 0xff221a08, 0xffFFA600, 10, 1);
        add("paused", "Paused", "PAUSED", "Back very soon", 0xff101418, 0xff6CC9F5, 0, 3); add("welcome", "Welcome", "WELCOME", "Thanks for stopping by", 0xff1d0f24, 0xffFFD100, 0, 2); add("bye", "Thanks for watching", "THANKS FOR WATCHING", "See you next time, bye!", 0xff0f1a2a, 0xffFF7BB1, 0, 0); return r; }
    static const char* animName(int a) { const char* n[] = { "Fade", "Slow zoom", "Floating particles", "Pulse" }; return n[jlimit(0, 3, a)]; }
    static const char* bgName(int b) { const char* n[] = { "Colour", "Picture file", "Blurred main" }; return n[jlimit(0, 2, b)]; }
};
// Draws a screen into a 1280 x 720 area (the Graphics may be scaled). t: seconds since it was switched on. blur: a still of the main picture.
inline Typeface::Ptr screenFace(bool black) { static Typeface::Ptr b = Typeface::createSystemTypefaceFor(BinaryData::BarlowCondensedBlack_ttf, (size_t) BinaryData::BarlowCondensedBlack_ttfSize), d = Typeface::createSystemTypefaceFor(BinaryData::BarlowCondensedBold_ttf, (size_t) BinaryData::BarlowCondensedBold_ttfSize); return black ? b : d; }
inline void drawScreen(Graphics& g, const Screen& s, double t, float alpha, const Image& blur, const Image& pic) { const float W = 1280, H = 720; if (alpha <= 0.001f) return; g.saveState(); g.beginTransparencyLayer(jlimit(0.0f, 1.0f, alpha));
    const float zoom = s.anim == 1 ? 1.0f + 0.06f * (float) (0.5 - 0.5 * std::cos(t * 0.25)) : 1.0f; const auto zt = AffineTransform::scale(zoom, zoom, W / 2, H / 2);
    { ColourGradient cg(s.bg.brighter(0.25f), W / 2, H * 0.4f, s.bg.darker(0.6f), 0, H, true); g.setGradientFill(cg); g.fillRect(0.0f, 0.0f, W, H); }
    const Image& bgi = s.bgMode == 1 ? pic : s.bgMode == 2 ? blur : pic; if (s.bgMode != 0 && bgi.isValid()) { g.saveState(); g.addTransform(zt); g.setImageResamplingQuality(Graphics::highResamplingQuality); const float sc = std::max(W / (float) bgi.getWidth(), H / (float) bgi.getHeight()); const float iw = (float) bgi.getWidth() * sc, ih = (float) bgi.getHeight() * sc; g.drawImage(bgi, Rectangle<float>((W - iw) / 2, (H - ih) / 2, iw, ih)); g.restoreState(); g.setColour(Colours::black.withAlpha(s.bgMode == 2 ? 0.35f : 0.25f)); g.fillRect(0.0f, 0.0f, W, H); }
    if (s.anim == 2) { Random r(87); for (int i = 0; i < 70; ++i) { const float x = r.nextFloat() * W, sp = 18 + r.nextFloat() * 40, sz = 3 + r.nextFloat() * 9, ph = r.nextFloat() * H; const float y = H + 20 - std::fmod(ph + (float) t * sp, H + 40); const float wob = std::sin((float) t * 0.7f + (float) i) * 14; g.setColour((i % 3 == 0 ? s.accent : s.fg).withAlpha(0.12f + 0.25f * r.nextFloat())); g.fillEllipse(x + wob - sz / 2, y - sz / 2, sz, sz); } }
    g.setColour(s.accent); g.fillRect(W / 2 - 70, H * 0.33f, 140.0f, 6.0f);
    const float pulse = s.anim == 3 ? 1.0f + 0.035f * (float) std::sin(t * 2.4) : 1.0f; const float fadeIn = jlimit(0.0f, 1.0f, (float) t / 0.9f);
    Font tf(FontOptions().withTypeface(screenFace(true)).withPointHeight(120)); Font sf(FontOptions().withTypeface(screenFace(false)).withPointHeight(44));
    { g.saveState(); g.addTransform(AffineTransform::scale(pulse, pulse, W / 2, H * 0.47f)); g.setFont(tf); String tt = s.title; for (int k = 0; k < 20 && GlyphArrangement::getStringWidth(tf, tt) > W - 80; ++k) { tf = tf.withHeight(tf.getHeight() * 0.94f); g.setFont(tf); } g.setColour(Colours::black.withAlpha(0.45f * fadeIn)); g.drawText(tt, Rectangle<float>(4, H * 0.36f + 6, W, 170), Justification::centred, false); g.setColour(s.fg.withMultipliedAlpha(fadeIn)); g.drawText(tt, Rectangle<float>(0, H * 0.36f, W, 170), Justification::centred, false); g.restoreState(); }
    const float subA = s.anim == 0 ? 0.75f + 0.25f * (float) std::sin(t * 1.3) : 1.0f; g.setFont(sf); g.setColour(s.fg.withAlpha(0.85f * subA * fadeIn)); g.drawText(s.sub, Rectangle<float>(40, H * 0.36f + 170, W - 80, 60), Justification::centred, true);
    if (s.count > 0) { const double left = s.count * 60.0 - t; const String ct = left > 0 ? String((int) left / 60) + ":" + String((int) left % 60).paddedLeft('0', 2) : String("ANY SECOND NOW"); Font cf(FontOptions().withTypeface(screenFace(true)).withPointHeight(64)); g.setFont(cf); const float cw = GlyphArrangement::getStringWidth(cf, ct) + 60; const Rectangle<float> cr(W / 2 - cw / 2, H * 0.36f + 250, cw, 84); g.setColour(Colours::black.withAlpha(0.35f)); g.fillRoundedRectangle(cr, 14); g.setColour(s.accent); g.drawRoundedRectangle(cr, 14, 2.5f); g.drawText(ct, cr, Justification::centred, false); }
    g.endTransparencyLayer(); g.restoreState(); }

// a soft still of the main picture, for screens that use it as their background
inline Image blurred(const Image& im) { if (! im.isValid()) return {}; Image small = im.rescaled(48, 27, Graphics::mediumResamplingQuality); Image big(Image::RGB, 320, 180, true); { Graphics g(big); g.setImageResamplingQuality(Graphics::highResamplingQuality); g.drawImage(small, big.getBounds().toFloat()); } return big.rescaled(96, 54, Graphics::mediumResamplingQuality).rescaled(320, 180, Graphics::highResamplingQuality); }

// ---------- stream destinations ----------
struct Dest { String name, preset, server, key; bool on = true; String status;
    String url() const { const String s = server.trim(); const String k = key.trim(); if (k.isEmpty()) return s; return s.trimCharactersAtEnd("/") + "/" + k.trimCharactersAtStart("/"); }
    bool valid() const { return url().startsWithIgnoreCase("rtmp://") || url().startsWithIgnoreCase("rtmps://"); }
    String masked() const { const String k = key.trim(); if (k.isEmpty()) return "no key"; return String::fromUTF8("\xe2\x80\xa2\xe2\x80\xa2\xe2\x80\xa2\xe2\x80\xa2") + (k.length() > 8 ? k.getLastCharacters(4) : String()); }
    var toVar() const { var o = vobj(); vset(o, "name", name); vset(o, "preset", preset); vset(o, "server", server); vset(o, "key", key); vset(o, "on", on); return o; }
    static Dest fromVar(const var& v) { Dest d; d.name = v["name"].toString().substring(0, 30); d.preset = v["preset"].toString(); d.server = v["server"].toString(); d.key = v["key"].toString(); d.on = ! (v["on"].isBool() && ! (bool) v["on"]); return d; }
    // server addresses as each site documents them; Kick shows its own address on its dashboard
    static StringArray presets() { return { "Twitch", "YouTube", "Kick", "Facebook", "Custom" }; }
    static String presetServer(const String& p) { if (p == "Twitch") return "rtmp://live.twitch.tv/app"; if (p == "YouTube") return "rtmp://a.rtmp.youtube.com/live2"; if (p == "Facebook") return "rtmps://live-api-s.facebook.com:443/rtmp"; return {}; }
};

// tee muxer: one slave, escaped for the first level of av_get_token (backslash, quote and the | separator)
inline String teeEscape(const String& s) { String r; for (auto c : s) { if (c == '\\' || c == '\'' || c == '|') r << '\\'; r << String::charToString(c); } return r; }
// concat demuxer list entry: the path in single quotes, a quote written as '\''
inline String concatLine(const File& f) { return "file '" + f.getFullPathName().replace("\\", "/").replace("'", "'\\''") + "'"; }
}
