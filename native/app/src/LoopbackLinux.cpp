// Streameowr on Linux: sound of the whole computer, or of one app, through the tools PipeWire and PulseAudio ship.
// PipeWire (pw-record, pw-link, pw-dump):
//   one app:      pw-record runs with "--target 0" (not linked to anything) and a node name of our own. Every second pw-dump
//                 shows the app's output streams (all of them: a browser opens one per tab), and pw-link links each stream's
//                 output ports to our recorder. The app's links to the speakers stay as they are, so what the user hears does
//                 not change. A link goes away with the stream; new streams are linked on the next look.
//   system sound: the same, but every stream that is not ours is linked, so Streameowr's own output is never in it.
// PulseAudio (pactl, parec), used where the PipeWire tools are missing:
//   one app:      parec --monitor-stream=<sink input> (one stream at a time, the newest one of the app).
//   system sound: parec from @DEFAULT_MONITOR@.
// The tools write raw 32 bit float stereo at 48000 Hz to a pipe; a thread reads it into the same lock-free ring as on Windows.
#include <juce_core/juce_core.h>
#include "Loopback.h"
#if JUCE_LINUX || JUCE_BSD
#include <atomic>
#include <thread>
#include <mutex>
#include <set>
#include <map>
#include <algorithm>
#include <cstring>
#include <unistd.h>
#include <signal.h>
#include <fcntl.h>
#include <poll.h>
#include <sys/wait.h>
#include <sys/stat.h>
namespace smw {
namespace {
using juce::String; using juce::var;
constexpr int kRate = 48000;

std::string lower(std::string s) { for (auto& c : s) c = (char) std::tolower((unsigned char) c); return s; }
// the name an app is known by: lower case, no ".exe", so a scene made on Windows finds the same app here
std::string normName(const std::string& s) { std::string n = lower(String(s).trim().toStdString()); if (n.size() > 4 && n.compare(n.size() - 4, 4, ".exe") == 0) n.resize(n.size() - 4); return n; }

std::string findTool(const char* name) { const char* p = std::getenv("PATH"); std::string path = p && *p ? p : "/usr/local/bin:/usr/bin:/bin";
    size_t a = 0; while (a <= path.size()) { size_t b = path.find(':', a); if (b == std::string::npos) b = path.size(); std::string dir = path.substr(a, b - a); if (dir.empty()) dir = ".";
        const std::string f = dir + "/" + name; if (::access(f.c_str(), X_OK) == 0) return f; a = b + 1; } return {}; }

// ---- child processes: started with fork and exec, output read through a pipe ----
struct Child { pid_t pid = -1; int fd = -1;
    // stdout to a pipe, stdin and stderr to /dev/null. Everything is prepared before fork: after it only async-signal-safe calls.
    bool start(const std::vector<std::string>& args) { stop(); if (args.empty()) return false; int p[2]; if (::pipe(p) != 0) return false;
        std::vector<char*> av; for (auto& a : args) av.push_back(const_cast<char*>(a.c_str())); av.push_back(nullptr); const int maxFd = (int) std::min(4096L, std::max(256L, ::sysconf(_SC_OPEN_MAX)));
        const pid_t k = ::fork();
        if (k == 0) { const int nul = ::open("/dev/null", O_RDWR); if (nul >= 0) { ::dup2(nul, 0); ::dup2(nul, 2); } ::dup2(p[1], 1); for (int f = 3; f < maxFd; ++f) ::close(f); ::signal(SIGPIPE, SIG_DFL); ::execv(av[0], av.data()); ::_exit(127); }
        ::close(p[1]); if (k < 0) { ::close(p[0]); return false; } pid = k; fd = p[0]; ::fcntl(fd, F_SETFD, FD_CLOEXEC); return true; }
    bool running() { if (pid <= 0) return false; int st = 0; const pid_t r = ::waitpid(pid, &st, WNOHANG); if (r == 0) return true; pid = -1; return false; }
    // waits up to ms for data; returns bytes read, 0 for nothing yet, -1 when the child closed its output
    int read(void* d, int n, int ms) { if (fd < 0) return -1; pollfd q { fd, POLLIN, 0 }; const int r = ::poll(&q, 1, ms); if (r <= 0) return 0; const ssize_t got = ::read(fd, d, (size_t) n); return got > 0 ? (int) got : (got == 0 ? -1 : 0); }
    void stop() { if (fd >= 0) { ::close(fd); fd = -1; } if (pid > 0) { ::kill(pid, SIGTERM); for (int i = 0; i < 40; ++i) { int st = 0; if (::waitpid(pid, &st, WNOHANG) != 0) { pid = -1; break; } ::usleep(25000); } if (pid > 0) { ::kill(pid, SIGKILL); int st = 0; ::waitpid(pid, &st, 0); pid = -1; } } }
    ~Child() { stop(); } };

// runs a tool to its end (at most timeoutMs) and returns what it wrote; ok is false if it could not run or failed
std::string runTool(const std::vector<std::string>& args, bool& ok, int timeoutMs = 3000) { ok = false; Child c; if (! c.start(args)) return {}; std::string out; char buf[16384]; const auto t0 = juce::Time::getMillisecondCounter();
    for (;;) { const int n = c.read(buf, (int) sizeof(buf), 50); if (n > 0) out.append(buf, (size_t) n); else if (n < 0) break; if (juce::Time::getMillisecondCounter() - t0 > (juce::uint32) timeoutMs) { c.stop(); return out; } }
    int st = 0; if (c.pid > 0) { ::waitpid(c.pid, &st, 0); c.pid = -1; ok = WIFEXITED(st) && WEXITSTATUS(st) == 0; } return out; }

// ---- which tools there are ----
struct Env { bool flatpak = false, pw = false, pulse = false; std::string pwRecord, pwLink, pwDump, pactl, parec, why; };
const Env& env() { static const Env e = [] { Env v; v.flatpak = ::access("/.flatpak-info", F_OK) == 0; const char* force = std::getenv("SMW_LOOP_BACKEND"); const std::string f = force ? force : "";
        v.pwRecord = findTool("pw-record"); v.pwLink = findTool("pw-link"); v.pwDump = findTool("pw-dump"); v.pactl = findTool("pactl"); v.parec = findTool("parec");
        const char* rt = std::getenv("XDG_RUNTIME_DIR"); const char* remote = std::getenv("PIPEWIRE_REMOTE"); const std::string sock = remote && *remote ? std::string(remote) : std::string(rt ? rt : "") + "/pipewire-0";
        const bool pwSock = (remote && *remote) || (rt && ::access(sock.c_str(), F_OK) == 0);
        v.pw = f != "pulse" && f != "none" && pwSock && ! v.pwRecord.empty() && ! v.pwLink.empty() && ! v.pwDump.empty();
        if (! v.pw && f != "none" && ! v.pactl.empty() && ! v.parec.empty()) { bool ok = false; runTool({ v.pactl, "info" }, ok, 2000); v.pulse = ok; }
        if (! v.pw && ! v.pulse) v.why = v.flatpak ? "this Flatpak could not reach PipeWire or PulseAudio" : "needs PipeWire or PulseAudio tools";
        return v; }(); return e; }

// ---- what plays: parsing pw-dump and pactl output ----
struct Stream { int node = -1, pid = 0; std::string appId, name; std::vector<std::pair<int, std::string>> ports; int sinkInput = -1; };
struct Graph { bool ok = false; std::vector<Stream> streams; int capFL = -1, capFR = -1; std::set<std::pair<int, int>> links; int defaultSink = -1; std::map<int, int> portNode; };
int vint(const var& v) { return v.isString() ? v.toString().getIntValue() : (int) v; }
std::string vstr(const var& v) { return v.isVoid() ? std::string() : v.toString().toStdString(); }
int parentOf(int pid) { const String s = juce::File("/proc/" + String(pid) + "/stat").loadFileAsString(); const String rest = s.fromLastOccurrenceOf(")", false, false).trim(); return juce::StringArray::fromTokens(rest, " ", "")[1].getIntValue(); }
bool isUsPid(int pid) { const int me = (int) ::getpid(); return pid > 0 && (pid == me || parentOf(pid) == me); }
std::string ownAppId() { static const std::string id = [] { std::string r; const juce::StringArray l = juce::StringArray::fromLines(juce::File("/.flatpak-info").loadFileAsString()); bool app = false; for (auto& x : l) { const juce::String t = x.trim(); if (t.startsWith("[")) app = t == "[Application]"; else if (app && t.startsWith("name=")) r = t.substring(5).toStdString(); } return r; }(); return id; }
bool isUs(const Stream& s) { if (env().flatpak) return ! ownAppId().empty() && s.appId == ownAppId(); return isUsPid(s.pid); }
Graph parsePwDump(const String& json, const std::string& capName) { Graph g; const var all = juce::JSON::parse(json); if (! all.isArray()) return g; g.ok = true;
    std::map<int, var> clients; std::string defName; std::map<std::string, int> nodeByName; int capNode = -1;
    for (auto& o : *all.getArray()) { const String type = o["type"].toString(); const var pr = o["info"]["props"];
        if (type.endsWith(":Client")) clients[(int) o["id"]] = pr;
        else if (type.endsWith(":Metadata")) { if (pr["metadata.name"].toString() == "default" && o["metadata"].isArray()) for (auto& m : *o["metadata"].getArray()) if (m["key"].toString() == "default.audio.sink") { const var v = m["value"]; defName = vstr(v.isObject() ? v["name"] : juce::JSON::parse(v.toString())["name"]); } }
        else if (type.endsWith(":Link")) g.links.insert({ vint(o["info"]["output-port-id"]), vint(o["info"]["input-port-id"]) }); }
    for (auto& o : *all.getArray()) { if (! o["type"].toString().endsWith(":Node")) continue; const var pr = o["info"]["props"]; const int id = (int) o["id"]; const std::string nn = vstr(pr["node.name"]); nodeByName[nn] = id;
        if (! capName.empty() && nn == capName) capNode = id;
        if (pr["media.class"].toString() != "Stream/Output/Audio") continue; Stream s; s.node = id; const var cl = clients.count(vint(pr["client.id"])) ? clients[vint(pr["client.id"])] : var();
        std::string bin = vstr(pr["application.process.binary"]); if (bin.empty()) bin = vstr(cl["application.process.binary"]); if (bin.empty()) bin = vstr(pr["application.name"]); if (bin.empty()) bin = vstr(cl["application.name"]);
        s.pid = vint(pr["application.process.id"]); if (s.pid == 0) s.pid = vint(cl["application.process.id"]); s.appId = vstr(pr["pipewire.access.portal.app_id"]); if (s.appId.empty()) s.appId = vstr(cl["pipewire.access.portal.app_id"]); s.name = normName(bin); if (! s.name.empty()) g.streams.push_back(s); }
    if (! defName.empty() && nodeByName.count(defName)) g.defaultSink = nodeByName[defName];
    for (auto& o : *all.getArray()) { if (! o["type"].toString().endsWith(":Port")) continue; const var pr = o["info"]["props"]; const int id = (int) o["id"], node = vint(pr["node.id"]); const String dir = pr["port.direction"].toString(); const bool mon = (bool) pr["port.monitor"]; g.portNode[id] = node;
        if (node == capNode && dir == "in") { const String ch = pr["audio.channel"].toString(); if (ch == "FL" || ch == "MONO") g.capFL = id; if (ch == "FR") g.capFR = id; }
        if (dir == "out" && ! mon) for (auto& s : g.streams) if (s.node == node) s.ports.push_back({ id, vstr(pr["audio.channel"]) }); }
    for (auto& s : g.streams) std::sort(s.ports.begin(), s.ports.end());
    return g; }
// pactl -f json list sink-inputs, and list clients for streams that do not carry the program's name themselves
std::vector<Stream> parsePactl(const String& inputs, const String& clientsJson) { std::vector<Stream> r; const var a = juce::JSON::parse(inputs), c = juce::JSON::parse(clientsJson); if (! a.isArray()) return r; std::map<int, var> cl;
    if (c.isArray()) for (auto& x : *c.getArray()) cl[vint(x["index"])] = x["properties"];
    for (auto& x : *a.getArray()) { const var pr = x["properties"]; const var cp = cl.count(vint(x["client"])) ? cl[vint(x["client"])] : var(); Stream s; s.sinkInput = vint(x["index"]);
        std::string bin = vstr(pr["application.process.binary"]); if (bin.empty()) bin = vstr(cp["application.process.binary"]); if (bin.empty()) bin = vstr(pr["application.name"]); s.pid = vint(pr["application.process.id"]); if (s.pid == 0) s.pid = vint(cp["application.process.id"]);
        s.name = normName(bin); if (! s.name.empty()) r.push_back(s); } return r; }
// the links our recorder needs for one stream: left to left, right to right, mono to both, surround folded to the side it is on
std::vector<std::pair<int, int>> wantedLinks(const Stream& s, int capFL, int capFR) { std::vector<std::pair<int, int>> r; if (capFL < 0 || capFR < 0) return r; bool named = false;
    for (auto& p : s.ports) { const std::string& ch = p.second; if (ch == "FL" || ch == "RL" || ch == "SL") { r.push_back({ p.first, capFL }); named = true; } else if (ch == "FR" || ch == "RR" || ch == "SR") { r.push_back({ p.first, capFR }); named = true; } else if (ch == "MONO") { r.push_back({ p.first, capFL }); r.push_back({ p.first, capFR }); named = true; } }
    if (! named && ! s.ports.empty()) { r.push_back({ s.ports[0].first, capFL }); r.push_back({ s.ports[s.ports.size() > 1 ? 1 : 0].first, capFR }); }   // AUX0, AUX1 and the like
    return r; }

Graph snapshot(const std::string& capName) { bool ok = false; const auto& e = env(); if (e.pw) { const std::string out = runTool({ e.pwDump }, ok); return ok ? parsePwDump(String::fromUTF8(out.c_str()), capName) : Graph(); }
    Graph g; if (! e.pulse) return g; const std::string a = runTool({ e.pactl, "-f", "json", "list", "sink-inputs" }, ok); if (! ok) return g; bool ok2 = false; const std::string c = runTool({ e.pactl, "-f", "json", "list", "clients" }, ok2);
    g.streams = parsePactl(String::fromUTF8(a.c_str()), String::fromUTF8(c.c_str())); g.ok = true; return g; }

std::vector<std::string> appsOf(const Graph& g) { std::vector<std::string> r; for (auto& s : g.streams) if (! isUs(s) && std::find(r.begin(), r.end(), s.name) == r.end()) r.push_back(s.name); std::sort(r.begin(), r.end()); return r; }

std::vector<std::string> recordArgs(bool system, const std::string& capName, int sinkInput) { const auto& e = env(); const std::string rate = std::to_string(kRate);
    if (e.pw) { std::vector<std::string> a { e.pwRecord, "--rate", rate, "--channels", "2", "--format", "f32" };
        const std::string props = "{ node.name = \"" + capName + "\" media.name = \"Streameowr capture\" node.description = \"Streameowr capture\"" + std::string(" node.autoconnect = false") + " }";
        a.push_back("--target"); a.push_back("0"); a.push_back("-P"); a.push_back(props); a.push_back("-"); return a; }
    std::vector<std::string> a { e.parec, "--format=float32le", "--rate=" + rate, "--channels=2", "--raw", "--latency-msec=40", "--client-name=Streameowr capture" };
    if (system) a.push_back("--device=@DEFAULT_MONITOR@"); else a.push_back("--monitor-stream=" + std::to_string(sinkInput)); return a; }
}

struct SmwLoopL { std::string app; std::thread th; std::atomic<bool> quit { false }; std::atomic<int> state { 0 }; std::atomic<double> rate { (double) kRate };
    static constexpr unsigned N = 1u << 16; std::atomic<unsigned> w { 0 }, r { 0 }; std::vector<float> ring = std::vector<float>((size_t) N * 2, 0.0f);
    std::string capName; Child child; int curInput = -1; std::vector<unsigned char> part;
    void deliver(const float* d, unsigned frames) { const unsigned wp = w.load(std::memory_order_relaxed), space = N - (wp - r.load(std::memory_order_acquire)); if (frames > space) frames = space;
        for (unsigned i = 0; i < frames; ++i) { const size_t k = (size_t) ((wp + i) & (N - 1)) * 2; ring[k] = d[i * 2]; ring[k + 1] = d[i * 2 + 1]; } w.store(wp + frames, std::memory_order_release); }
    // reads what the tool wrote for up to ms milliseconds; false when it stopped
    bool pump(int ms) { const auto t0 = juce::Time::getMillisecondCounter(); alignas(float) unsigned char buf[8192 + 8];
        while (! quit.load()) { const int left = ms - (int) (juce::Time::getMillisecondCounter() - t0); if (left <= 0) return true; const size_t have = part.size(); if (have) std::memcpy(buf, part.data(), have); part.clear();
            const int n = child.read(buf + have, 8192, std::min(left, 100)); if (n < 0) return false; const size_t tot = have + (size_t) std::max(n, 0); const size_t whole = tot / 8;
            if (whole) { float f[2048 + 2]; std::memcpy(f, buf, whole * 8); deliver(f, (unsigned) whole); } part.assign(buf + whole * 8, buf + tot); } return true; }
    void sleepMs(int ms) { for (int i = 0; i < ms / 20 && ! quit.load(); ++i) ::usleep(20000); }
    void run() { const auto& e = env(); const bool system = app.empty(); static std::atomic<int> counter { 0 }; capName = "streameowr_capture_" + std::to_string((int) ::getpid()) + "_" + std::to_string(++counter);
        juce::uint32 lastLook = 0, started = 0; int fails = 0;
        while (! quit.load()) {
            const juce::uint32 now = juce::Time::getMillisecondCounter();
            if (e.pw) {
                if (! child.running() && child.fd < 0) { if (! child.start(recordArgs(system, capName, -1))) { state.store(4); sleepMs(2000); continue; } started = now; lastLook = 0; }
                const juce::uint32 every = now - started < 3000 ? 250 : system ? 500 : 1000;
                if (lastLook == 0 || now - lastLook > every) { lastLook = now; const Graph g = snapshot(capName);
                    if (g.ok) { bool found = false; for (auto& s : g.streams) { if ((! system && s.name != app) || isUs(s)) continue; found = true;
                            for (auto& l : wantedLinks(s, g.capFL, g.capFR)) if (! g.links.count(l)) { bool ok = false; runTool({ e.pwLink, std::to_string(l.first), std::to_string(l.second) }, ok, 2000); } }
                        state.store(system || found ? 1 : 0); } }
            }
            else if (e.pulse) {
                if (lastLook == 0 || now - lastLook > 1000) { lastLook = now; const Graph g = snapshot({});
                    if (system) { bool own = false; for (auto& s : g.streams) own = own || s.pid == (int) ::getpid(); if (child.fd < 0 && ! child.start(recordArgs(true, capName, -1))) state.store(4); else state.store(own ? 2 : 1); }
                    else if (g.ok) { int pick = -1; bool still = false; for (auto& s : g.streams) if (s.name == app && ! isUs(s)) { pick = std::max(pick, s.sinkInput); still = still || s.sinkInput == curInput; }
                        if (child.fd >= 0 && ! still) { child.stop(); part.clear(); curInput = -1; }
                        if (child.fd < 0 && pick >= 0) { if (child.start(recordArgs(false, capName, pick))) curInput = pick; }
                        state.store(child.fd >= 0 ? 1 : 0); } }
            }
            else { state.store(4); sleepMs(1000); continue; }
            if (child.fd >= 0) { if (! pump(100)) { child.stop(); part.clear(); curInput = -1; if (++fails > 3) state.store(4); sleepMs(1000); lastLook = 0; } else fails = 0; }
            else sleepMs(100); }
        child.stop(); state.store(0); } };

bool smwLoopSupported() { return env().pw || env().pulse; }
std::string smwLoopWhyNot() { return env().why; }
// The list is read by another thread every two seconds at most, so the screen never waits for the tools.
std::vector<std::string> smwLoopApps() { if (! smwLoopSupported()) return {};
    struct Shared { std::mutex m; std::vector<std::string> list; juce::uint32 when = 0; bool busy = false, first = true; }; static Shared* sh = new Shared();   // never freed: a refresh may still run while the app quits
    std::unique_lock<std::mutex> lk(sh->m); if (sh->first) { sh->first = false; lk.unlock(); auto l = appsOf(snapshot({})); lk.lock(); sh->list = l; sh->when = juce::Time::getMillisecondCounter(); return sh->list; }
    if (! sh->busy && juce::Time::getMillisecondCounter() - sh->when > 1500) { sh->busy = true; std::thread([] { auto l = appsOf(snapshot({})); std::lock_guard<std::mutex> g(sh->m); sh->list = l; sh->when = juce::Time::getMillisecondCounter(); sh->busy = false; }).detach(); }
    return sh->list; }
void* smwLoopStart(const char* exeUtf8) { if (! smwLoopSupported()) return nullptr; auto* l = new SmwLoopL(); if (exeUtf8 && *exeUtf8) l->app = normName(exeUtf8); l->th = std::thread([l] { l->run(); }); return l; }
void smwLoopStop(void* h) { auto* l = (SmwLoopL*) h; if (! l) return; l->quit.store(true); if (l->th.joinable()) l->th.join(); delete l; }
int smwLoopPull(void* h, float* out, int maxFrames) noexcept { auto* l = (SmwLoopL*) h; if (! l || maxFrames <= 0) return 0; const unsigned rp = l->r.load(std::memory_order_relaxed), have = l->w.load(std::memory_order_acquire) - rp, n = std::min(have, (unsigned) maxFrames);
    for (unsigned i = 0; i < n; ++i) { const size_t k = (size_t) ((rp + i) & (SmwLoopL::N - 1)) * 2; out[i * 2] = l->ring[k]; out[i * 2 + 1] = l->ring[k + 1]; } l->r.store(rp + n, std::memory_order_release); return (int) n; }
double smwLoopRate(void* h) noexcept { return h ? ((SmwLoopL*) h)->rate.load() : (double) kRate; }
int smwLoopState(void* h) noexcept { return h ? ((SmwLoopL*) h)->state.load() : 0; }

// Recorded from a real PipeWire 1.0.5 session (trimmed): pw-play and paplay playing, our recorder waiting with no links yet,
// one link already made from paplay's left output to our left input.
static const char* kPwDumpSample = R"JSON([
 {"id":33,"type":"PipeWire:Interface:Client","info":{"props":{"application.name":"pipewire","application.process.binary":"pipewire","application.process.id":2020}}},
 {"id":44,"type":"PipeWire:Interface:Client","info":{"props":{"application.name":"pw-play","application.process.binary":"pw-cat","application.process.id":2402}}},
 {"id":43,"type":"PipeWire:Interface:Client","info":{"props":{"application.name":"paplay","application.process.binary":"pacat","application.process.id":2134}}},
 {"id":36,"type":"PipeWire:Interface:Metadata","info":{"props":{"metadata.name":"default"}},"metadata":[{"subject":0,"key":"default.audio.sink","type":"Spa:String:JSON","value":{"name":"auto_null"}}]},
 {"id":32,"type":"PipeWire:Interface:Node","info":{"props":{"client.id":33,"media.class":"Audio/Sink","node.name":"auto_null","object.serial":35}}},
 {"id":45,"type":"PipeWire:Interface:Node","info":{"props":{"application.name":"paplay","application.process.binary":"pacat","application.process.id":"2134","client.id":43,"media.class":"Stream/Output/Audio","node.name":"paplay","object.serial":"59"}}},
 {"id":47,"type":"PipeWire:Interface:Node","info":{"props":{"application.name":"pw-play","client.id":44,"media.class":"Stream/Output/Audio","node.name":"pw-play","object.serial":64}}},
 {"id":48,"type":"PipeWire:Interface:Node","info":{"props":{"application.name":"Mono","application.process.binary":"Mono.EXE","client.id":44,"media.class":"Stream/Output/Audio","node.name":"mono","object.serial":66}}},
 {"id":50,"type":"PipeWire:Interface:Node","info":{"props":{"application.name":"pw-record","client.id":44,"media.class":"Stream/Input/Audio","node.name":"smwcap","object.serial":91}}},
 {"id":39,"type":"PipeWire:Interface:Port","info":{"direction":"input","props":{"audio.channel":"FL","node.id":32,"port.direction":"in","port.name":"playback_FL"}}},
 {"id":41,"type":"PipeWire:Interface:Port","info":{"direction":"input","props":{"audio.channel":"FR","node.id":32,"port.direction":"in","port.name":"playback_FR"}}},
 {"id":40,"type":"PipeWire:Interface:Port","info":{"direction":"output","props":{"audio.channel":"FL","node.id":32,"port.direction":"out","port.monitor":true,"port.name":"monitor_FL"}}},
 {"id":60,"type":"PipeWire:Interface:Port","info":{"direction":"output","props":{"audio.channel":"FL","node.id":45,"port.direction":"out","port.name":"output_FL"}}},
 {"id":61,"type":"PipeWire:Interface:Port","info":{"direction":"output","props":{"audio.channel":"FR","node.id":45,"port.direction":"out","port.name":"output_FR"}}},
 {"id":53,"type":"PipeWire:Interface:Port","info":{"direction":"output","props":{"audio.channel":"FL","node.id":47,"port.direction":"out","port.name":"output_FL"}}},
 {"id":54,"type":"PipeWire:Interface:Port","info":{"direction":"output","props":{"audio.channel":"FR","node.id":47,"port.direction":"out","port.name":"output_FR"}}},
 {"id":70,"type":"PipeWire:Interface:Port","info":{"direction":"output","props":{"audio.channel":"MONO","node.id":48,"port.direction":"out","port.name":"output_MONO"}}},
 {"id":52,"type":"PipeWire:Interface:Port","info":{"direction":"input","props":{"audio.channel":"FL","node.id":50,"port.direction":"in","port.name":"input_FL"}}},
 {"id":51,"type":"PipeWire:Interface:Port","info":{"direction":"input","props":{"audio.channel":"FR","node.id":50,"port.direction":"in","port.name":"input_FR"}}},
 {"id":55,"type":"PipeWire:Interface:Port","info":{"direction":"output","props":{"audio.channel":"FL","node.id":50,"port.direction":"out","port.monitor":true,"port.name":"monitor_FL"}}},
 {"id":80,"type":"PipeWire:Interface:Link","info":{"output-port-id":60,"input-port-id":52}},
 {"id":81,"type":"PipeWire:Interface:Link","info":{"output-port-id":60,"input-port-id":39}}
])JSON";
// Recorded from pactl 15 (pipewire-pulse), trimmed: paplay names its program; pw-play's stream does not, its client does.
static const char* kPactlInputs = R"JSON([{"index":59,"driver":"PipeWire","client":"57","sink":35,"properties":{"application.name":"paplay","application.process.id":"2134","application.process.binary":"pacat","object.serial":"59"}},
 {"index":64,"driver":"PipeWire","client":"58","sink":35,"properties":{"application.name":"pw-play","node.name":"pw-play","object.serial":"64"}}])JSON";
static const char* kPactlClients = R"JSON([{"index":57,"properties":{"application.name":"paplay","application.process.binary":"pacat"}},{"index":58,"properties":{"application.name":"pw-play","application.process.binary":"pw-cat","application.process.id":"2402"}}])JSON";

int smwLoopSelfTest(std::string& rep) { int bad = 0; String r;
    const Graph g = parsePwDump(kPwDumpSample, "smwcap"); const auto apps = appsOf(g); String names; for (auto& a : apps) names << a.c_str() << " ";
    const bool appsOk = apps == std::vector<std::string> { "mono", "pacat", "pw-cat" }; r << "pw-dump: apps " << names.trim() << (appsOk ? " ok" : " WRONG");
    const bool capOk = g.capFL == 52 && g.capFR == 51 && g.defaultSink == 32; r << ", recorder ports " << (capOk ? "ok" : "WRONG"); bad += appsOk ? 0 : 1; bad += capOk ? 0 : 1;
    std::vector<std::pair<int, int>> need; for (auto& s : g.streams) if (s.name == "pacat") for (auto& l : wantedLinks(s, g.capFL, g.capFR)) if (! g.links.count(l)) need.push_back(l);
    const bool linkOk = need == std::vector<std::pair<int, int>> { { 61, 51 } }; r << ", missing links for pacat " << (linkOk ? "ok (61 to 51)" : "WRONG"); bad += linkOk ? 0 : 1;
    std::vector<std::pair<int, int>> mono; for (auto& s : g.streams) if (s.name == "mono") mono = wantedLinks(s, g.capFL, g.capFR); const bool monoOk = mono == std::vector<std::pair<int, int>> { { 70, 52 }, { 70, 51 } }; r << ", mono to both sides " << (monoOk ? "ok" : "WRONG"); bad += monoOk ? 0 : 1;
    const auto pa = parsePactl(kPactlInputs, kPactlClients); const bool paOk = pa.size() == 2 && pa[0].name == "pacat" && pa[0].sinkInput == 59 && pa[1].name == "pw-cat" && pa[1].pid == 2402; r << ", pactl " << (paOk ? "ok" : "WRONG"); bad += paOk ? 0 : 1;
    const bool nOk = normName("Spotify.EXE") == "spotify" && normName("firefox") == "firefox"; r << ", names " << (nOk ? "ok" : "WRONG"); bad += nOk ? 0 : 1;
    auto join = [] (const std::vector<std::string>& a) { std::string s; for (auto& x : a) s += x + " "; return s; };
    const auto& e = env(); const std::string ra = join(recordArgs(false, "cap", 7)), rs = join(recordArgs(true, "cap", -1));
    bool argsOk = true; if (e.pw) argsOk = ra.find("--target 0") != std::string::npos && ra.find("node.autoconnect = false") != std::string::npos && rs.find("--target 0") != std::string::npos && rs.find("stream.capture.sink") == std::string::npos && ra.find("--format f32") != std::string::npos;
    else if (e.pulse) argsOk = ra.find("--monitor-stream=7") != std::string::npos && rs.find("@DEFAULT_MONITOR@") != std::string::npos && ra.find("--raw") != std::string::npos;
    r << ", command " << (argsOk ? "ok" : "WRONG"); bad += argsOk ? 0 : 1;
    r << "; tools here: " << (e.pw ? "PipeWire" : e.pulse ? "PulseAudio" : ("none (" + e.why + ")").c_str()); rep = r.toStdString(); return bad; }
}
#endif
