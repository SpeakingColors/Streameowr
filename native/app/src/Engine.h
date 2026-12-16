// Streameowr native sound engine: parameters, channel strips, routing, devices, pads, actions, scenes, MIDI.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Dsp.h"
#include "Loopback.h"
#include "BinaryData.h"
#include <unordered_map>
namespace smw {
using namespace juce;
constexpr int MAXCH = 12, NPAD = 16, NFX = 14, XCH = 8, MAXX = 8;

struct Model { var root;
    Model() { root = JSON::parse(String::fromUTF8(BinaryData::model_json, BinaryData::model_jsonSize)); }
    static Model& get() { static Model m; return m; }
    static var m(const char* k) { return get().root["model"][k]; }
};
inline var vget(const var& o, const String& k) { return o.isObject() ? o.getProperty(Identifier(k), var()) : var(); }
inline bool vhas(const var& o, const String& k) { return o.isObject() && o.getDynamicObject()->hasProperty(Identifier(k)); }
inline var vobj() { return var(new DynamicObject()); }
inline void vset(var& o, const String& k, const var& v) { o.getDynamicObject()->setProperty(Identifier(k), v); }
inline var vclone(const var& v) { return JSON::parse(JSON::toString(v, true)); }

struct Host {
    String sid; Param* fxon = nullptr; std::function<String()> name;
    struct Slot { String key; Param* on = nullptr; Param* out = nullptr; std::unique_ptr<Fx> fx; Sm og; bool was = false; std::unordered_map<std::string, Param*> p; };
    Slot s[NFX]; std::atomic<int> order[NFX]; String cur = "eq";
    float* scope = nullptr; std::atomic<int>* scopeW = nullptr;   // set while this host is on a display
    Host() { for (int i = 0; i < NFX; ++i) order[i] = i; }
    Slot& slot(const String& k) { for (auto& x : s) if (x.key == k) return x; return s[0]; }
    void prepare(float sr, int block) { for (auto& x : s) { x.fx->prepare(sr, block); x.fx->reset(); x.og.snap(1); x.was = false; } }
    bool anyOn() const noexcept { if (fxon->get() < 0.5f) return false; for (auto& x : s) if (x.on->get() > 0.5f) return true; return false; }
    void tap(const float* L, const float* R, int n, int off) noexcept { if (! scope) return; int w = scopeW->load(std::memory_order_relaxed); for (int i = 0; i < n; ++i) scope[off + ((w + i) & 2047)] = (L[i] + R[i]) * 0.5f; }
    void process(float* L, float* R, int n) noexcept {
        tap(L, R, n, 0);
        if (fxon->get() >= 0.5f) for (int q = 0; q < NFX; ++q) { auto& x = s[order[q].load(std::memory_order_relaxed)];
            if (x.on->get() < 0.5f) { x.was = false; continue; } if (! x.was) { x.fx->reset(); x.was = true; x.og.snap(db2lin(x.out->get())); }
            x.fx->process(L, R, n); x.og.t = db2lin(x.out->get()); for (int i = 0; i < n; ++i) { const float g = x.og.next(); L[i] *= g; R[i] *= g; } }
        else for (auto& x : s) x.was = false;
        tap(L, R, n, 2048); if (scope) scopeW->store((scopeW->load() + n) & 2047);
    }
};

struct Io { std::atomic<int> kind { 0 }, dev { 0 }, a { 0 }, b { -1 }; String key = "none"; };   // kind: 0 none, 1 main device, 2 extra device, 3 sound pads

struct Strip { bool isIn = true; int i = 0; String sid, name; Param *trim, *hi, *mid, *lo, *fad, *mute, *solo, *pan; BQ eq[3]; Sm gT, gF, gM, pl, pr; Host host; Io io;
    std::atomic<float> pk { 0 }; std::atomic<bool> sends[MAXCH]; AudioBuffer<float> buf; };

struct Sample : ReferenceCountedObject { using Ptr = ReferenceCountedObjectPtr<Sample>; AudioBuffer<float> b; double sr = 44100; std::vector<float> pkMin, pkMax;
    void makePeaks() { const int n = b.getNumSamples(), bins = 814; pkMin.assign((size_t) bins, 0.0f); pkMax.assign((size_t) bins, 0.0f); if (n < 2) return;
        for (int x = 0; x < bins; ++x) { const int a = (int) ((int64) x * n / bins), e = jmax(a + 1, (int) ((int64) (x + 1) * n / bins)); auto r = b.findMinMax(0, a, jmin(e, n) - a); pkMin[(size_t) x] = r.getStart(); pkMax[(size_t) x] = r.getEnd(); } } };

struct Pad { int i = 0; String name, gen, mode = "oneshot", vfx = "none", file, pic;   /* pic: picture action, "replay", "screen:N", "screen:off", "pscene:NAME" */ Colour col; bool cut = true, choke = false, snd = true; Sample::Ptr smp;
    Param *trig, *start, *end, *fin, *fout, *gain, *semi, *rev; Host host; var act; bool actOn = false; std::atomic<int> voices { 0 }; double t0 = 0, dur = 0; bool looping = false; int tail = 0; AudioBuffer<float> buf;
    struct Ramp { Param* p; float from, to; double t0, dur; String c; var pts; };
    struct Run { double t0 = 0, endAt = 0; bool ending = false; Array<Host*> hs; Array<var> saved; Array<bool> done; std::vector<Ramp> ramps; }; std::unique_ptr<Run> run; };

struct ExtraIO : AudioIODeviceCallback {
    String name; bool input = true; std::unique_ptr<AudioIODevice> dev; AbstractFifo fifo { 65536 }; AudioBuffer<float> ring { XCH, 65536 }, bus, scratch { XCH, 40000 }; double pos = 0, devSr = 48000, mainSr = 48000; int nch = 2; std::atomic<bool> ok { false }; bool primed = false;
    StringArray chNames;
    // A capture that is not a sound card (system sound, or one app; see Loopback.h). The audio thread fetches its frames itself, without locks.
    bool loop = false; void* cap = nullptr; int (*capPull)(void*, float*, int) noexcept = nullptr; double (*capRate)(void*) noexcept = nullptr; std::vector<float> capTmp = std::vector<float>(4096 * 2);
    void feed() noexcept { if (! capPull) return; const double r = capRate ? capRate(cap) : 48000.0; if (r > 1000.0) devSr = r;
        for (int round = 0; round < 16; ++round) { const int room = std::min(4096, fifo.getFreeSpace()); if (room <= 0) return; const int got = capPull(cap, capTmp.data(), room); if (got <= 0) return; int s1, n1, s2, n2; fifo.prepareToWrite(got, s1, n1, s2, n2);
            for (int i = 0; i < n1 + n2; ++i) { const int k = i < n1 ? s1 + i : s2 + (i - n1); ring.setSample(0, k, capTmp[(size_t) i * 2]); ring.setSample(1, k, capTmp[(size_t) i * 2 + 1]); }
            for (int c = 2; c < XCH; ++c) { if (n1) ring.clear(c, s1, n1); if (n2) ring.clear(c, s2, n2); } fifo.finishedWrite(n1 + n2); } }
    void push(const float* const* src, int numCh, int n) noexcept { if (fifo.getFreeSpace() < n) return; int s1, n1, s2, n2; fifo.prepareToWrite(n, s1, n1, s2, n2);
        for (int c = 0; c < XCH; ++c) { const float* s = c < numCh ? src[c] : nullptr; if (s) { if (n1) ring.copyFrom(c, s1, s, n1); if (n2) ring.copyFrom(c, s2, s + n1, n2); } else { if (n1) ring.clear(c, s1, n1); if (n2) ring.clear(c, s2, n2); } } fifo.finishedWrite(n1 + n2); }
    // reads n frames at the caller's rate from the ring, which runs at srcSr; small speed changes keep the two clocks together
    void pull(float* const* dst, int numCh, int n, double srcSr, double dstSr) noexcept {
        const int have = fifo.getNumReady(), target = (int) (srcSr * 0.04); double step = srcSr / dstSr; if (have > target * 2) step *= 1.003; else if (have < target / 2) step *= 0.997;
        if (have > (int) (srcSr * 0.3)) { int s1, n1, s2, n2; const int drop = have - target; fifo.prepareToRead(drop, s1, n1, s2, n2); fifo.finishedRead(n1 + n2); }
        // after running dry, wait until a small reserve is back instead of stuttering on every late packet
        if (! primed) { if (fifo.getNumReady() < target + (int) (step * n)) { for (int c = 0; c < numCh; ++c) if (dst[c]) FloatVectorOperations::clear(dst[c], n); return; } primed = true; }
        const int need = (int) (pos + step * n) + 2; if (fifo.getNumReady() < need || need > scratch.getNumSamples()) { primed = false; for (int c = 0; c < numCh; ++c) if (dst[c]) FloatVectorOperations::clear(dst[c], n); return; }
        int s1, n1, s2, n2; fifo.prepareToRead(need, s1, n1, s2, n2); for (int c = 0; c < XCH; ++c) { scratch.copyFrom(c, 0, ring, c, s1, n1); if (n2) scratch.copyFrom(c, n1, ring, c, s2, n2); }
        for (int c = 0; c < numCh; ++c) { if (! dst[c]) continue; const float* s = scratch.getReadPointer(jmin(c, XCH - 1)); double p = pos; for (int i = 0; i < n; ++i) { const int k = (int) p; const float f = (float) (p - k); dst[c][i] = s[k] + (s[k + 1] - s[k]) * f; p += step; } }
        const double e = pos + step * n; const int used = (int) e; pos = e - used; int a1, m1, a2, m2; fifo.prepareToRead(used, a1, m1, a2, m2); fifo.finishedRead(m1 + m2);
    }
    void audioDeviceIOCallbackWithContext(const float* const* in, int nIn, float* const* out, int nOut, int n, const AudioIODeviceCallbackContext&) override {
        if (input) { push(in, nIn, n); for (int c = 0; c < nOut; ++c) if (out[c]) FloatVectorOperations::clear(out[c], n); }
        else pull(out, nOut, n, mainSr, devSr);
    }
    void audioDeviceAboutToStart(AudioIODevice* d) override { devSr = d->getCurrentSampleRate(); fifo.reset(); pos = 0; ok = true; }
    void audioDeviceStopped() override { ok = false; }
};

// A tap copies chosen output mixes, interleaved, into a queue that another thread reads (recording, streaming, virtual outputs).
struct Tap { std::atomic<bool> on { false }; int outs[4] { 0, 0, 0, 0 }; std::atomic<int> n { 1 }; AbstractFifo fifo { 1 << 18 }; std::vector<float> buf = std::vector<float>((size_t) (1 << 18)); };

class Engine : public AudioIODeviceCallback, public MidiInputCallback, private Timer {
public:
    AudioDeviceManager dm; AudioFormatManager fmt;
    OwnedArray<Param> params; std::unordered_map<std::string, Param*> pmap;
    Strip ins[MAXCH], outs[MAXCH]; Pad pads[NPAD]; StringArray fxo;
    std::atomic<int> nIn { 8 }, nOut { 8 }, mon { 5 }, mA { 0 }, mB { 1 }; std::atomic<bool> audioOn { true }, wantReset { false };
    Param *mFad, *mMute, *mDim, *mMono, *mLim; Sm mg; Limiter mlim; std::atomic<float> mpk[2]; std::atomic<float> cpu { 0 };
    double sr = 48000; int block = 512; AudioBuffer<float> padBus, master;
    OwnedArray<ExtraIO> extras; std::atomic<ExtraIO*> xio[MAXX]; Tap taps[6];
    float scope[4096] {}; std::atomic<int> scopeW { 0 }; Host* scopeHost = nullptr;
    // touched control, for the display
    Param* touched = nullptr; double touchT = 0; String infoA, infoB, infoC; StringArray history;
    // MIDI
    std::function<void(Pad&)> onPadFx, onPadPic;
    // the picture layout as an optional part of scenes: filled in by the window when the person wants it
    std::function<var()> snapPic; std::function<void(const var&)> applyPic;
    bool learn = false; Param* learnTgt = nullptr; std::map<int, String> midiMap; String midiName; std::function<void()> onChange, onLearned; OwnedArray<MidiInput> midiIns;
    // scenes
    struct Scene { String name; bool fac = false; var d; File f; }; Array<Scene> scenes; int scI = 0;
    var userFxp = vobj(), userStk = vobj();

    Engine() { for (auto& a : xio) a = nullptr; mpk[0] = mpk[1] = 0; fmt.registerBasicFormats(); build(); }
    ~Engine() override { stopTimer(); dm.removeAudioCallback(this); for (auto* m : midiIns) m->stop(); for (auto& a : xio) a = nullptr; for (auto* x : extras) { if (x->dev) { x->dev->stop(); x->dev->close(); } if (x->cap && loopStop) loopStop(x->cap); x->cap = nullptr; } }

    Param* add(const String& id, const String& label, float mn, float mx, float def, const String& unit = {}, bool lg = false, bool tog = false, bool trig = false) {
        auto* p = params.add(new Param()); p->id = id; p->label = label; p->mn = mn; p->mx = mx; p->def = def; p->unit = unit; p->log = lg; p->tog = tog; p->trig = trig; p->v = def; pmap[id.toStdString()] = p; return p; }
    Param* P(const String& id) { auto it = pmap.find(id.toStdString()); return it == pmap.end() ? nullptr : it->second; }
    static File dataDir() { File base = File::getSpecialLocation(File::userApplicationDataDirectory);
       #if JUCE_LINUX
        { const String x = SystemStats::getEnvironmentVariable("XDG_CONFIG_HOME", {}); if (File::isAbsolutePath(x)) base = File(x); }   // inside a Flatpak only this folder is kept between runs
       #endif
        auto d = base
       #if JUCE_MAC
        .getChildFile("Application Support")
       #endif
        .getChildFile("Studio 87").getChildFile("Streameowr"); d.createDirectory(); return d; }

    void addFx(Host& h, const String& sid) { h.sid = sid; h.fxon = add(sid + ".fxon", "FX power", 0, 1, 1, {}, false, true); const var fxd = Model::m("fxd");
        for (int q = 0; q < NFX; ++q) { auto& sl = h.s[q]; const String k = fxo[q]; const var D = fxd[Identifier(k)]; sl.key = k; sl.on = add(sid + "." + k + ".on", "On", 0, 1, 0, {}, false, true); sl.out = add(sid + "." + k + ".out", "Output", -24, 12, 0, "dB"); sl.fx = makeFx(k);
            for (auto& a : *D["p"].getArray()) { auto* p = add(sid + "." + k + "." + a[0].toString(), a[1].toString(), (float) a[2], (float) a[3], (float) a[4], a[5].toString(), a.size() > 6 && (int) a[6] != 0); sl.p[a[0].toString().toStdString()] = p; sl.fx->p.push_back(p); } } }
    void build() {
        for (auto& k : *Model::m("fxo").getArray()) fxo.add(k.toString());
        mFad = add("m.fader", "Level", 0, 1, 0.75f); mFad->fmtKind = 1; mMute = add("m.mute", "Mute", 0, 1, 0, {}, false, true); mDim = add("m.dim", "Dim", 0, 1, 0, {}, false, true); mMono = add("m.mono", "Mono", 0, 1, 0, {}, false, true); mLim = add("m.limit", "Safety limiter", 0, 1, 1, {}, false, true);
        for (auto* p : { mFad, mMute, mDim, mMono, mLim }) p->own = "Master";
        const var din = Model::m("din"), dout = Model::m("dout");
        auto mk = [this] (Strip& s, bool in, int i, const String& nm) { s.isIn = in; s.i = i; s.sid = (in ? "in" : "out") + String(i); s.name = nm; const String d = s.sid;
            s.trim = add(d + ".trim", "GAIN", -24, 24, 0, "dB"); s.hi = add(d + ".hi", "HIGH", -15, 15, 0, "dB"); s.mid = add(d + ".mid", "MID", -15, 15, 0, "dB"); s.lo = add(d + ".lo", "LOW", -15, 15, 0, "dB");
            s.fad = add(d + ".fader", "Fader", 0, 1, 0.75f); s.fad->fmtKind = 1; s.mute = add(d + ".mute", "Mute", 0, 1, 0, {}, false, true); s.solo = add(d + ".solo", in ? "Solo" : "Listen", 0, 1, 0, {}, false, true); s.pan = add(d + ".pan", "Pan", -100, 100, 0); s.pan->fmtKind = 2;
            addFx(s.host, d); s.host.name = [&s] { return s.name; }; for (auto& x : s.sends) x = false; };
        for (int i = 0; i < MAXCH; ++i) mk(outs[i], false, i, dout[i][0].toString());
        for (int i = 0; i < MAXCH; ++i) { mk(ins[i], true, i, din[i][0].toString()); for (int j = 0; j < MAXCH; ++j) ins[i].sends[j] = i < 8 && j < 8 && defSend(i, j); }
        ins[6].io.key = "pads";   // no microphone is connected until the user picks one: speakers next to an open mic howl
        const var pcol = Model::m("pcol");
        for (int i = 0; i < NPAD; ++i) { auto& pd = pads[i]; pd.i = i; const String d = "pad" + String(i); pd.col = Colour::fromString("ff" + pcol[i % 8].toString().substring(1));
            pd.trig = add(d, "Pad", 0, 1, 0, {}, false, true, true); pd.start = add(d + ".start", "Start", 0, 1, 0); pd.start->fmtKind = 3; pd.end = add(d + ".end", "End", 0, 1, 1); pd.end->fmtKind = 3; pd.fin = add(d + ".fin", "Fade in", 0, 500, 0, "ms"); pd.fout = add(d + ".fout", "Fade out", 0, 2000, 0, "ms");
            pd.gain = add(d + ".gain", "Level", -24, 24, 0, "dB"); pd.semi = add(d + ".semi", "Pitch", -12, 12, 0, "st"); pd.rev = add(d + ".rev", "Reverse", 0, 1, 0, {}, false, true); addFx(pd.host, d + "fx"); pd.host.cur = "limit"; pd.host.name = [&pd] { return pd.name.isNotEmpty() ? pd.name : "Pad " + String(pd.i + 1); }; pd.act = emptyAct(); }
        for (auto* p : params) ownOf(p);
    }
    // A ready-made mix for the recorded file: every input except the music, on the next free output. Returns its output number, or -1 when all outputs are used.
    int addVodMix() { const String nm = "VOD No Music"; int o = -1; for (int i = 0; i < MAXCH; ++i) if (outs[i].name == nm) o = i; if (o < 0) { o = nOut.load(); if (o >= MAXCH) return -1; nOut = o + 1; outs[o].name = nm; }
        const int ni = nIn.load(); int music = -1; for (int i = 0; i < ni && music < 0; ++i) if (ins[i].name.containsIgnoreCase("music")) music = i; if (music < 0) music = 3;
        for (int i = 0; i < MAXCH; ++i) ins[i].sends[o] = i < ni && i != music; return o; }
    static bool defSend(int i, int j) { return j == 0 || j == 5 || j == 7 ? true : j == 1 ? i == 0 : j == 2 ? i == 1 : j == 3 ? i == 6 : j == 4 ? i == 2 : j == 6 ? (i == 0 || i == 6) : false; }
    static var emptyAct() { return JSON::parse(R"({"ch":[0],"lasts":0,"end":"cut","fade":1.5,"steps":[]})"); }
    Host* hostFor(const String& sid) { for (auto& s : ins) if (s.sid == sid) return &s.host; for (auto& s : outs) if (s.sid == sid) return &s.host; for (auto& p : pads) if (p.host.sid == sid) return &p.host; return nullptr; }
    void ownOf(Param*) {}
    String ownerName(Param* p) { const String id = p->id; if (id.startsWith("m.")) return "Master"; const String sid = id.upToFirstOccurrenceOf(".", false, false);
        if (auto* h = hostFor(sid)) { const String rest = id.fromFirstOccurrenceOf(".", false, false); const String fk = rest.upToFirstOccurrenceOf(".", false, false); if (rest.contains(".") && fxo.contains(fk)) return h->name() + String::fromUTF8(" \xc2\xb7 ") + Model::m("fxd")[Identifier(fk)]["n"].toString(); return h->name(); }
        if (sid.startsWith("pad")) { auto& pd = pads[jlimit(0, NPAD - 1, sid.substring(3).getIntValue())]; return pd.host.name(); } return {}; }
    void touch(Param* p) { touched = p; touchT = Time::getMillisecondCounterHiRes(); infoA = (ownerName(p) + String::fromUTF8(" \xc2\xb7 ") + p->label).toUpperCase(); infoB = p->text(); infoC = {}; }
    void info(const String& a, const String& b, const String& c = {}) { touched = nullptr; touchT = Time::getMillisecondCounterHiRes(); infoA = a; infoB = b; infoC = c; }
    void setScope(Host* h) { if (scopeHost) scopeHost->scope = nullptr; scopeHost = h; if (h) { h->scopeW = &scopeW; h->scope = scope; } }

    // ---------- devices ----------
    void start(XmlElement* saved) { dm.initialise(8, 8, saved, true); dm.addAudioCallback(this); refreshMidi(); startTimerHz(60); }
    void refreshMidi() { for (auto* m : midiIns) m->stop(); midiIns.clear(); StringArray names; for (auto& d : MidiInput::getAvailableDevices()) if (auto m = MidiInput::openDevice(d.identifier, this)) { m->start(); names.add(d.name); midiIns.add(m.release()); } midiName = names.isEmpty() ? String("no device yet") : names.joinIntoString(", "); }
    struct Choice { String key, label; bool on = true; };   // on false: shown greyed out, with the reason in the label
    bool virtAvail = false;
    Array<Choice> choices(bool input) { Array<Choice> c; c.add({ "none", input ? "Nothing" : "Not connected" }); if (input) { c.add({ "pads", "Sound pads" }); if (! loopOk && loopWhy().isNotEmpty()) { c.add({ "sys", "System sound (" + loopWhy() + ")", false }); c.add({ "app:", "App (" + loopWhy() + ")", false }); } if (loopOk) { c.add({ "sys", "System sound (everything this PC plays)" }); for (auto& a : loopApps()) c.add({ "app:" + a, "App: " + appName(a) }); for (auto* x : extras) if (x->loop && x->name.startsWith("app:") && ! loopApps().contains(x->name.substring(4))) c.add({ x->name, "App: " + appName(x->name.substring(4)) + " (not playing now)" }); } } else if (virtAvail) c.add({ "virt", "Streameowr virtual output (other apps can pick it)" });
        if (auto* d = dm.getCurrentAudioDevice()) { auto names = input ? d->getInputChannelNames() : d->getOutputChannelNames(); auto act = input ? d->getActiveInputChannels() : d->getActiveOutputChannels(); StringArray an; for (int i = 0; i < names.size(); ++i) if (act[i]) an.add(names[i]);
            for (int i = 0; i + 1 < an.size(); i += 2) c.add({ "main:" + String(i) + ":" + String(i + 1), d->getName() + ": " + String(i + 1) + "/" + String(i + 2) + " stereo" });
            for (int i = 0; i < an.size(); ++i) c.add({ "main:" + String(i) + ":-1", d->getName() + ": " + String(i + 1) + " (" + an[i] + ")" }); }
        for (auto* x : extras) if (x->input == input && ! x->loop) { for (int i = 0; i + 1 < x->nch; i += 2) c.add({ "x:" + x->name + ":" + String(i) + ":" + String(i + 1), x->name + ": " + String(i + 1) + "/" + String(i + 2) + " stereo" }); for (int i = 0; i < x->nch; ++i) c.add({ "x:" + x->name + ":" + String(i) + ":-1", x->name + ": " + String(i + 1) }); }
        return c; }
    // ---------- system sound and single apps (Windows, macOS 14.2 or later, Linux with PipeWire or PulseAudio): captured without a driver, see Loopback.h ----------
    bool loopOk = smwLoopSupported(); void* (*loopStart)(const char*) = smwLoopStart; void (*loopStop)(void*) = smwLoopStop; int (*loopPull)(void*, float*, int) noexcept = smwLoopPull; double (*loopRate)(void*) noexcept = smwLoopRate; int (*loopState)(void*) noexcept = smwLoopState;
    StringArray appCache; uint32 appCacheT = 0;
    // why there is no capture here (macOS before 14.2, Linux without the tools, inside a Flatpak); empty on Windows
    static String loopWhy() {
       #if JUCE_WINDOWS
        return {};
       #else
        static const String w = String::fromUTF8(smwLoopWhyNot().c_str()); return w;
       #endif
    }
    static bool isLoopKey(const String& k) { return k == "sys" || (k.startsWith("app:") && k.length() > 4); }
    static String appName(const String& exe) { return exe.endsWithIgnoreCase(".exe") ? exe.dropLastCharacters(4) : exe; }
    const StringArray& loopApps() { const uint32 now = Time::getMillisecondCounter(); if (appCacheT == 0 || now - appCacheT > 2000) { appCacheT = jmax((uint32) 1, now); appCache.clear(); for (auto& a : smwLoopApps()) appCache.add(String::fromUTF8(a.c_str())); } return appCache; }
    int loopIndex(const String& key) const { for (int i = 0; i < extras.size(); ++i) if (extras[i]->loop && extras[i]->name == key) return i; return -1; }
    int addLoop(const String& key) { if (! loopOk || ! loopStart || extras.size() >= MAXX) return -1; auto* x = new ExtraIO(); x->name = key; x->input = true; x->loop = true; x->nch = 2; x->mainSr = sr; x->bus.setSize(XCH, 8192); x->bus.clear(); x->capPull = loopPull; x->capRate = loopRate;
        x->cap = loopStart(key == "sys" ? "" : key.substring(4).toRawUTF8()); if (! x->cap) { delete x; return -1; } x->ok = true; extras.add(x); xio[extras.size() - 1] = x; return extras.size() - 1; }
    // closes the captures no input uses any more; true if the list of devices changed
    bool pruneLoops() { bool any = false; for (int i = extras.size(); --i >= 0;) { auto* x = extras[i]; if (! x->loop) continue; bool used = false; for (auto& s : ins) used = used || s.io.key == x->name; if (used) continue;
            if (! any) { for (auto& a : xio) a = nullptr; Thread::sleep(60); } any = true; if (x->cap && loopStop) loopStop(x->cap); x->cap = nullptr; extras.remove(i); }
        if (any) for (int k = 0; k < extras.size(); ++k) xio[k] = extras[k]; return any; }
    String loopLabel(const String& key) { const String base = key == "sys" ? String("System sound") : "App: " + appName(key.substring(4)); if (! loopOk) return base + " (" + (loopWhy().isNotEmpty() ? loopWhy() : String("not on this system")) + ")"; const int i = loopIndex(key); if (i < 0) return base + " (not open)"; const int st = loopState ? loopState(extras[i]->cap) : 1;
        if (key == "sys" && st <= 2) return st == 2 ? base + " (with Streameowr's own sound)" : base; return st == 1 ? base : st == 3 ? base + " (needs Windows 11)" : st == 4 ? base + " (could not start, trying again)" : st == 5 ? base + " (no permission, see the manual)" : base + " (waiting for it)"; }
    String labelFor(const String& key, bool input) { if (input && isLoopKey(key)) return loopLabel(key); for (auto& c : choices(input)) if (c.key == key) return c.label; if (key == "none") return String(input ? "Nothing" : "Not connected"); if (key.startsWith("main:")) return "Sound card " + String(input ? "input " : "output ") + String(key.fromFirstOccurrenceOf(":", false, false).getIntValue() + 1) + " (not open)"; return key.substring(2).upToLastOccurrenceOf(":", false, false).upToLastOccurrenceOf(":", false, false) + " (not open)"; }
    void setIo(Io& io, const String& key) { const bool wasLoop = isLoopKey(io.key); io.key = key; resolve(io); if (wasLoop && pruneLoops()) resolveAll(); }
    void resolve(Io& io) { const String k = io.key; int kind = 0, dev = 0, a = 0, b = -1;
        if (k == "pads") kind = 3; else if (isLoopKey(k)) { int i = loopIndex(k); if (i < 0 && &io >= &ins[0].io && &io <= &ins[MAXCH - 1].io) i = addLoop(k); if (i >= 0) { kind = 2; dev = i; a = 0; b = 1; } } else if (k.startsWith("main:")) { auto t = StringArray::fromTokens(k, ":", ""); kind = 1; a = t[1].getIntValue(); b = t[2].getIntValue(); }
        else if (k.startsWith("x:")) { const String rest = k.substring(2); b = rest.fromLastOccurrenceOf(":", false, false).getIntValue(); const String r2 = rest.upToLastOccurrenceOf(":", false, false); a = r2.fromLastOccurrenceOf(":", false, false).getIntValue(); const String nm = r2.upToLastOccurrenceOf(":", false, false);
            for (int i = 0; i < extras.size(); ++i) if (extras[i]->name == nm && ! extras[i]->loop) { kind = 2; dev = i; } }
        io.kind = 0; io.dev = dev; io.a = a; io.b = b; io.kind = kind; }
    void resolveAll() { for (int pass = 0; pass < 2; ++pass) { for (auto& s : ins) resolve(s.io); for (auto& s : outs) resolve(s.io); if (! pruneLoops()) break; } }
    StringArray extraCandidates(bool input) { StringArray r; if (auto* t = dm.getCurrentDeviceTypeObject()) { t->scanForDevices(); r = t->getDeviceNames(input); } if (auto* d = dm.getCurrentAudioDevice()) r.removeString(d->getName()); return r; }
    bool hasExtra(const String& nm, bool input) { for (auto* x : extras) if (x->name == nm && x->input == input && ! x->loop) return true; return false; }
    String addExtra(const String& nm, bool input) { if (hasExtra(nm, input)) return {}; if (extras.size() >= MAXX) return "Too many extra devices"; auto* t = dm.getCurrentDeviceTypeObject(); if (! t) return "No audio system";
        std::unique_ptr<AudioIODevice> d(t->createDevice(input ? String() : nm, input ? nm : String())); if (! d) return "Could not open " + nm;
        auto* x = new ExtraIO(); x->name = nm; x->input = input; x->mainSr = sr; auto names = input ? d->getInputChannelNames() : d->getOutputChannelNames(); x->nch = jlimit(1, XCH, names.size()); x->chNames = names; BigInteger ch; ch.setRange(0, x->nch, true);
        auto rates = d->getAvailableSampleRates(); const double want = rates.contains(sr) ? sr : (rates.isEmpty() ? sr : rates[0]); const String err = d->open(input ? ch : BigInteger(), input ? BigInteger() : ch, want, d->getDefaultBufferSize());
        if (err.isNotEmpty()) { delete x; return err; } x->bus.setSize(XCH, 8192); x->dev = std::move(d); extras.add(x); x->dev->start(x); xio[extras.size() - 1] = x; resolveAll(); return {}; }
    void removeExtra(const String& nm, bool input) { for (int i = 0; i < extras.size(); ++i) if (extras[i]->name == nm && extras[i]->input == input && ! extras[i]->loop) { for (auto& a : xio) a = nullptr; Thread::sleep(60); extras[i]->dev->stop(); extras[i]->dev->close(); extras.remove(i); for (int k = 0; k < extras.size(); ++k) xio[k] = extras[k]; resolveAll(); return; } }

    void audioDeviceAboutToStart(AudioIODevice* d) override { prepare(d->getCurrentSampleRate(), d->getCurrentBufferSizeSamples()); MessageManager::callAsync([this] { resolveAll(); if (onChange) onChange(); }); }
    void prepare(double rate, int blk) { sr = rate; block = jmax(64, blk); const int mb = jmax(block, 8192);
        for (auto* s : { ins, outs }) for (int i = 0; i < MAXCH; ++i) { auto& st = s[i]; st.buf.setSize(2, mb); st.host.prepare((float) sr, mb); for (auto& e : st.eq) e.reset(); st.gT.snap(1); st.gF.snap(Param::fad2lin(st.fad->get())); st.gM.snap(1); st.pl.snap(1); st.pr.snap(1); }
        for (auto& p : pads) { p.buf.setSize(2, mb); p.host.prepare((float) sr, mb); } padBus.setSize(2, mb); master.setSize(2, mb); mg.snap(Param::fad2lin(mFad->get())); mlim.reset(); for (auto& v : voices) v.on = false;
        for (auto* x : extras) x->mainSr = sr; }
    void audioDeviceStopped() override {}

    // ---------- pads: voices ----------
    struct Voice { bool on = false; Sample* s = nullptr; int pad = 0; double pos = 0, rate = 1, a = 0, len = 0; float gl = 1, rel = 0, rg = 1; double finN = 0, foutN = 0, played = 0, total = 0; bool loop = false, rev = false; };
    struct Cmd { int type = 0, pad = 0; Voice v; float tc = 0.004f; };   // 0 start, 1 stop pad, 2 stop all, 3 stop all but pad
    Voice voices[48]; AbstractFifo cmdFifo { 256 }; Cmd cmds[256]; Array<std::pair<Sample::Ptr, uint32>> graveyard;
    void send(const Cmd& c) { int s1, n1, s2, n2; cmdFifo.prepareToWrite(1, s1, n1, s2, n2); if (n1 + n2 < 1) return; cmds[n1 ? s1 : s2] = c; cmdFifo.finishedWrite(1); }
    void runCmds() noexcept { int s1, n1, s2, n2; cmdFifo.prepareToRead(cmdFifo.getNumReady(), s1, n1, s2, n2);
        auto doit = [this] (const Cmd& c) { if (c.type == 0) { for (auto& v : voices) if (! v.on) { v = c.v; v.on = true; return; } return; }
            const float k = std::exp(-1.0f / (c.tc * (float) sr)); for (auto& v : voices) if (v.on && (c.type == 2 || (c.type == 1 && v.pad == c.pad) || (c.type == 3 && v.pad != c.pad))) { v.rel = k; v.loop = false; } };
        for (int i = 0; i < n1; ++i) doit(cmds[s1 + i]); for (int i = 0; i < n2; ++i) doit(cmds[s2 + i]); cmdFifo.finishedRead(n1 + n2); }
    void renderPads(int n) noexcept {
        padBus.clear(0, n); int cnt[NPAD] {}; bool used[NPAD] {};
        for (auto& v : voices) { if (! v.on) continue; auto& pd = pads[v.pad]; if (! used[v.pad]) { pd.buf.clear(0, n); used[v.pad] = true; } float* L = pd.buf.getWritePointer(0); float* R = pd.buf.getWritePointer(1); const auto& sb = v.s->b; const int sn = sb.getNumSamples(), nc = sb.getNumChannels(); const float* s0 = sb.getReadPointer(0); const float* s1 = sb.getReadPointer(nc > 1 ? 1 : 0);
            for (int i = 0; i < n; ++i) { if (v.pos >= v.len) { if (v.loop) v.pos -= v.len; else { v.on = false; break; } }
                const double sp = v.rev ? v.a + v.len - 1 - v.pos : v.a + v.pos; int k = (int) sp; const float f = (float) (sp - k); if (k < 0 || k >= sn) { v.on = false; break; } const int k2 = jmin(sn - 1, k + 1);
                float g = v.gl; if (v.played < v.finN) g *= (float) (v.played / v.finN); if (! v.loop && v.foutN > 0 && v.total - v.played < v.foutN) g *= (float) jmax(0.0, (v.total - v.played) / v.foutN);
                if (v.rel > 0) { v.rg *= v.rel; g *= v.rg; if (v.rg < 1e-4f) { v.on = false; break; } }
                L[i] += (s0[k] + (s0[k2] - s0[k]) * f) * g; R[i] += (s1[k] + (s1[k2] - s1[k]) * f) * g; v.pos += v.rate; v.played += 1; }
            if (v.on) cnt[v.pad]++; }
        for (int p = 0; p < NPAD; ++p) { auto& pd = pads[p]; pd.voices.store(cnt[p], std::memory_order_relaxed); const bool fx = pd.host.anyOn(); if (used[p]) pd.tail = fx ? (int) (sr * 10) : 0; else if (pd.tail > 0) { pd.buf.clear(0, n); pd.tail -= n; } else continue;
            pd.host.process(pd.buf.getWritePointer(0), pd.buf.getWritePointer(1), n); padBus.addFrom(0, 0, pd.buf, 0, 0, n, 0.6f); padBus.addFrom(1, 0, pd.buf, 1, 0, n, 0.6f); } }

    // ---------- the audio callback ----------
    void runStrip(Strip& s, int n, bool heard) noexcept { float* L = s.buf.getWritePointer(0); float* R = s.buf.getWritePointer(1); const float fs = (float) sr;
        s.eq[0].set(BQ::LoShelf, 120, 0.7f, s.lo->get(), fs); s.eq[1].set(BQ::Peak, 1000, 0.8f, s.mid->get(), fs); s.eq[2].set(BQ::HiShelf, 6000, 0.7f, s.hi->get(), fs); s.gT.t = db2lin(s.trim->get());
        const bool flat = std::abs(s.lo->get()) < 0.01f && std::abs(s.mid->get()) < 0.01f && std::abs(s.hi->get()) < 0.01f;
        for (int i = 0; i < n; ++i) { const float g = s.gT.next(); float l = L[i] * g, r = R[i] * g; if (! flat) for (auto& e : s.eq) { l = e.tick(l, 0); r = e.tick(r, 1); } L[i] = l; R[i] = r; }
        s.host.process(L, R, n);
        const float p = s.pan->get() / 100.0f, x = (p <= 0 ? p + 1 : p) * 1.5707963f; s.pl.t = std::cos(x); s.pr.t = std::sin(x); s.gF.t = Param::fad2lin(s.fad->get()); s.gM.t = heard ? 1.0f : 0.0f; float pk = 0;
        for (int i = 0; i < n; ++i) { const float g = s.gF.next() * s.gM.next(), a = s.pl.next(), b = s.pr.next(), l = L[i], r = R[i]; float ol, orr; if (p <= 0) { ol = l + r * a; orr = r * b; } else { ol = l * a; orr = r + l * b; } L[i] = ol * g; R[i] = orr * g; pk = jmax(pk, std::abs(L[i]), std::abs(R[i])); }
        if (pk > s.pk.load(std::memory_order_relaxed)) s.pk.store(pk, std::memory_order_relaxed); }
    // Safety buffer: for slow computers the engine can work in bigger blocks than the sound card gives, at the cost of delay.
    std::atomic<int> safeBlock { 0 }; AudioBuffer<float> sIn { 16, 16384 }, sOut { 16, 16384 }, sTmp { 16, 8192 }; int sInN = 0, sOutN = 0, sCur = 0;
    void audioDeviceIOCallbackWithContext(const float* const* in, int numIn, float* const* out, int numOut, int n, const AudioIODeviceCallbackContext&) override {
        const int sb = safeBlock.load(); if (sb <= 0 || sb > 8192 || n >= sb || n > 8192) { sCur = 0; processBlock(in, numIn, out, numOut, n); return; }
        if (sCur != sb) { sCur = sb; sInN = 0; sOutN = 0; } const int ci = jmin(16, numIn), co = jmin(16, numOut);
        for (int c = 0; c < ci; ++c) { if (in[c]) sIn.copyFrom(c, sInN, in[c], n); else sIn.clear(c, sInN, n); } sInN += n;
        while (sInN >= sb && sOutN + sb <= 16384) { const float* ip[16]; float* op[16]; for (int c = 0; c < 16; ++c) { ip[c] = sIn.getReadPointer(c); op[c] = sTmp.getWritePointer(c); } processBlock(ip, ci, op, co, sb);
            for (int c = 0; c < co; ++c) sOut.copyFrom(c, sOutN, sTmp, c, 0, sb); sOutN += sb; sInN -= sb; for (int c = 0; c < ci; ++c) std::memmove(sIn.getWritePointer(c), sIn.getReadPointer(c) + sb, sizeof(float) * (size_t) sInN); }
        for (int c = 0; c < numOut; ++c) { if (! out[c]) continue; if (c < co && sOutN >= n) FloatVectorOperations::copy(out[c], sOut.getReadPointer(c), n); else FloatVectorOperations::clear(out[c], n); }
        if (sOutN >= n) { sOutN -= n; for (int c = 0; c < co; ++c) std::memmove(sOut.getWritePointer(c), sOut.getReadPointer(c) + n, sizeof(float) * (size_t) sOutN); } }
    void processBlock(const float* const* in, int numIn, float* const* out, int numOut, int n) noexcept {
        ScopedNoDenormals nd; for (int c = 0; c < numOut; ++c) if (out[c]) FloatVectorOperations::clear(out[c], n);
        if (n > master.getNumSamples() || master.getNumSamples() == 0) return; runCmds();
        if (! audioOn.load()) { wantReset = true; for (auto& v : voices) v.on = false; return; }
        if (wantReset.exchange(false)) { for (auto* s : { ins, outs }) for (int i = 0; i < MAXCH; ++i) for (auto& x : s[i].host.s) x.was = false; for (auto& p : pads) for (auto& x : p.host.s) x.was = false; mlim.reset(); }
        ExtraIO* xs[MAXX]; for (int i = 0; i < MAXX; ++i) { xs[i] = xio[i].load(); if (auto* x = xs[i]) { if (x->bus.getNumSamples() < n) { xs[i] = nullptr; continue; } if (x->input) { if (x->loop) x->feed(); float* d[XCH]; for (int c = 0; c < XCH; ++c) d[c] = x->bus.getWritePointer(c); x->pull(d, XCH, n, x->devSr, sr); } else x->bus.clear(0, n); } }
        renderPads(n);
        const int ni = nIn.load(), no = nOut.load(); bool anySolo = false; for (int i = 0; i < ni; ++i) anySolo = anySolo || ins[i].solo->get() > 0.5f;
        for (int j = 0; j < no; ++j) outs[j].buf.clear(0, n);
        for (int i = 0; i < ni; ++i) { auto& s = ins[i]; const int kind = s.io.kind.load(), a = s.io.a.load(), b = s.io.b.load(); const float* sa = nullptr; const float* sb = nullptr;
            if (kind == 1) { if (a >= 0 && a < numIn) sa = in[a]; if (b >= 0 && b < numIn) sb = in[b]; }
            else if (kind == 2) { if (auto* x = xs[jlimit(0, MAXX - 1, s.io.dev.load())]) if (x->input) { if (a >= 0 && a < XCH) sa = x->bus.getReadPointer(a); if (b >= 0 && b < XCH) sb = x->bus.getReadPointer(b); } }
            else if (kind == 3) { sa = padBus.getReadPointer(0); sb = padBus.getReadPointer(1); }
            if (sa) { s.buf.copyFrom(0, 0, sa, n); s.buf.copyFrom(1, 0, sb ? sb : sa, n); } else s.buf.clear(0, n);
            runStrip(s, n, s.mute->get() < 0.5f && (! anySolo || s.solo->get() > 0.5f));
            for (int j = 0; j < no; ++j) if (s.sends[j].load(std::memory_order_relaxed)) { outs[j].buf.addFrom(0, 0, s.buf, 0, 0, n); outs[j].buf.addFrom(1, 0, s.buf, 1, 0, n); } }
        master.clear(0, n); const int m = mon.load();
        for (int j = 0; j < no; ++j) { auto& s = outs[j]; runStrip(s, n, s.mute->get() < 0.5f); const int kind = s.io.kind.load(), a = s.io.a.load(), b = s.io.b.load(); const float* L = s.buf.getReadPointer(0); const float* R = s.buf.getReadPointer(1);
            if (kind == 1) { if (b < 0) { if (a >= 0 && a < numOut && out[a]) for (int i = 0; i < n; ++i) out[a][i] += (L[i] + R[i]) * 0.5f; } else { if (a >= 0 && a < numOut && out[a]) FloatVectorOperations::add(out[a], L, n); if (b < numOut && out[b]) FloatVectorOperations::add(out[b], R, n); } }
            else if (kind == 2) { if (auto* x = xs[jlimit(0, MAXX - 1, s.io.dev.load())]) if (! x->input) { if (b < 0) { if (a >= 0 && a < XCH) { float* d = x->bus.getWritePointer(a); for (int i = 0; i < n; ++i) d[i] += (L[i] + R[i]) * 0.5f; } } else { if (a >= 0 && a < XCH) x->bus.addFrom(a, 0, L, n); if (b < XCH) x->bus.addFrom(b, 0, R, n); } } }
            if (j == m) { master.addFrom(0, 0, L, n); master.addFrom(1, 0, R, n); } }
        for (auto& t : taps) { if (! t.on.load(std::memory_order_relaxed)) continue; const int nt = jlimit(1, 4, t.n.load()), need = n * nt * 2; if (t.fifo.getFreeSpace() < need) continue; int s1, n1, s2, n2; t.fifo.prepareToWrite(need, s1, n1, s2, n2); int w = 0; const float* src[8]; for (int k = 0; k < nt; ++k) { auto& o = outs[jlimit(0, MAXCH - 1, t.outs[k])]; src[k * 2] = o.buf.getReadPointer(0); src[k * 2 + 1] = o.buf.getReadPointer(1); }
            for (int i = 0; i < n; ++i) for (int c = 0; c < nt * 2; ++c, ++w) t.buf[(size_t) (w < n1 ? s1 + w : s2 + w - n1)] = src[c][i]; t.fifo.finishedWrite(need); }
        float* ML = master.getWritePointer(0); float* MR = master.getWritePointer(1); const bool mono = mMono->get() > 0.5f; mg.t = Param::fad2lin(mFad->get()) * (mDim->get() > 0.5f ? 0.1f : 1.0f) * (mMute->get() > 0.5f ? 0.0f : 1.0f);
        for (int i = 0; i < n; ++i) { const float g = mg.next(); if (mono) { const float x = (ML[i] + MR[i]) * 0.5f; ML[i] = MR[i] = x * g; } else { ML[i] *= g; MR[i] *= g; } }
        if (mLim->get() > 0.5f) { float q = 1; mlim.run(ML, MR, n, 0.891f, 1.0f - std::exp(-1.0f / (0.08f * (float) sr)), q); }
        float pl = 0, pr = 0; for (int i = 0; i < n; ++i) { pl = jmax(pl, std::abs(ML[i])); pr = jmax(pr, std::abs(MR[i])); } if (pl > mpk[0].load()) mpk[0] = pl; if (pr > mpk[1].load()) mpk[1] = pr;
        const int a = mA.load(), b = mB.load(); if (a >= 0 && a < numOut && out[a]) FloatVectorOperations::add(out[a], ML, n); if (b >= 0 && b < numOut && out[b]) FloatVectorOperations::add(out[b], MR, n);
        for (int i = 0; i < MAXX; ++i) if (auto* x = xs[i]) if (! x->input) { const float* s[XCH]; for (int c = 0; c < XCH; ++c) s[c] = x->bus.getReadPointer(c); x->push(s, XCH, n); }
    }

    // ---------- pads: message thread side ----------
    static bool hasAct(const Pad& pd) { return pd.act["steps"].isArray() && pd.act["steps"].size() > 0; }
    Sample::Ptr decode(std::unique_ptr<AudioFormatReader> r) { if (! r || r->lengthInSamples < 8) return nullptr; Sample::Ptr s = new Sample(); const int n = (int) std::min<int64>(r->lengthInSamples, (int64) (r->sampleRate * 600)); s->b.setSize(jmin(2, (int) r->numChannels), n); r->read(&s->b, 0, n, 0, true, true); s->sr = r->sampleRate; s->makePeaks(); return s; }
    Sample::Ptr factory(const String& gen) { const var names = Model::m("pads"); for (int i = 0; i < names.size(); ++i) if (names[i].toString() == gen) { int sz = 0; const String res = "pad_" + String(i) + "_wav"; if (auto* d = BinaryData::getNamedResource(res.toRawUTF8(), sz)) return decode(std::unique_ptr<AudioFormatReader>(fmt.createReaderFor(std::make_unique<MemoryInputStream>(d, (size_t) sz, false)))); } return nullptr; }
    void retire(Sample::Ptr s) { if (s) graveyard.add({ s, Time::getMillisecondCounter() }); }
    void padStop(Pad& pd, float tc = 0.004f) { Cmd c; c.type = 1; c.pad = pd.i; c.tc = tc; send(c); pd.looping = false; }
    void padStopAll() { Cmd c; c.type = 2; c.tc = 0.008f; send(c); for (auto& p : pads) p.looping = false; info("SOUND PADS", "STOPPED", "all pads cut"); }
    bool padLoadFile(Pad& pd, const File& f) { auto s = decode(std::unique_ptr<AudioFormatReader>(fmt.createReaderFor(f))); if (! s) return false; padStop(pd); retire(pd.smp); pd.smp = s; pd.gen = {}; pd.file = f.getFullPathName(); pd.name = f.getFileNameWithoutExtension().substring(0, 18); pd.snd = true;
        for (auto* p : { pd.start, pd.end, pd.fin, pd.fout, pd.gain, pd.semi, pd.rev }) p->set(p->def); return true; }
    Sample::Ptr clip;
    static Sample::Ptr join(std::initializer_list<std::tuple<Sample*, int, int>> parts, double sr) { int len = 0, ch = 1; for (auto& p : parts) { len += std::get<2>(p) - std::get<1>(p); ch = jmax(ch, std::get<0>(p)->b.getNumChannels()); } if (len < 8) return nullptr; Sample::Ptr n = new Sample(); n->sr = sr; n->b.setSize(ch, len); int o = 0;
        for (auto& p : parts) { auto* s = std::get<0>(p); const int a = std::get<1>(p), l = std::get<2>(p) - a; if (l <= 0) continue; for (int c = 0; c < ch; ++c) n->b.copyFrom(c, o, s->b, jmin(c, s->b.getNumChannels() - 1), a, l); o += l; } return n; }
    void padReplace(Pad& pd, Sample::Ptr n) { padStop(pd); retire(pd.smp); n->makePeaks(); pd.smp = n; pd.gen = {}; pd.start->set(0); pd.end->set(1); File dir = dataDir().getChildFile("sounds"); dir.createDirectory(); const File f = dir.getChildFile("pad" + String(pd.i + 1) + "_" + String(Time::currentTimeMillis()) + ".wav");
        if (auto os = f.createOutputStream()) { WavAudioFormat wav; std::unique_ptr<AudioFormatWriter> w(wav.createWriterFor(os.get(), n->sr, (unsigned int) n->b.getNumChannels(), 24, {}, 0)); if (w) { os.release(); w->writeFromAudioSampleBuffer(n->b, 0, n->b.getNumSamples()); pd.file = f.getFullPathName(); } } }
    String padEditOp(Pad& pd, int op) {   // 0 cut, 1 copy, 2 paste, 3 crop; works on the part between the start and end lines
        if (op == 2) { if (! clip) return "Nothing copied yet"; if (! pd.smp) { Sample::Ptr n = new Sample(); n->b.makeCopyOf(clip->b); n->sr = clip->sr; padReplace(pd, n); if (pd.name.isEmpty()) pd.name = "Pasted"; return {}; }
            Sample::Ptr c = clip; if (std::abs(c->sr - pd.smp->sr) > 1) { Sample::Ptr r = new Sample(); const double ratio = c->sr / pd.smp->sr; const int len = (int) (c->b.getNumSamples() / ratio); r->sr = pd.smp->sr; r->b.setSize(c->b.getNumChannels(), jmax(8, len)); for (int ch = 0; ch < c->b.getNumChannels(); ++ch) { const float* s = c->b.getReadPointer(ch); float* d = r->b.getWritePointer(ch); for (int i = 0; i < r->b.getNumSamples(); ++i) { const double p = i * ratio; const int k = jmin(c->b.getNumSamples() - 2, (int) p); d[i] = s[k] + (s[k + 1] - s[k]) * (float) (p - k); } } c = r; }
            const int n = pd.smp->b.getNumSamples(), a = (int) (pd.start->get() * (float) n); auto j = join({ { pd.smp.get(), 0, a }, { c.get(), 0, c->b.getNumSamples() }, { pd.smp.get(), a, n } }, pd.smp->sr); if (j) padReplace(pd, j); return {}; }
        if (! pd.smp) return "This pad has no sound"; const int n = pd.smp->b.getNumSamples(), a = (int) (pd.start->get() * (float) n), b = jmax(a + 1, (int) (pd.end->get() * (float) n));
        if (op == 0 || op == 1) { clip = join({ { pd.smp.get(), a, b } }, pd.smp->sr); if (op == 1) return "Copied " + String((b - a) / pd.smp->sr, 2) + " s"; auto j = join({ { pd.smp.get(), 0, a }, { pd.smp.get(), b, n } }, pd.smp->sr); if (! j) return "Nothing would be left"; padReplace(pd, j); return {}; }
        auto j = join({ { pd.smp.get(), a, b } }, pd.smp->sr); if (! j) return "Nothing would be left"; padReplace(pd, j); return {}; }
    void padClearSound(Pad& pd) { padStop(pd); retire(pd.smp); pd.smp = nullptr; pd.gen = {}; pd.file = {}; for (auto* p : { pd.start, pd.end, pd.fin, pd.fout, pd.rev }) p->set(p->def); }
    void padClear(Pad& pd) { padClearSound(pd); pd.name = {}; pd.vfx = "none"; pd.pic = {}; pd.mode = "oneshot"; pd.cut = true; pd.choke = false; if (pd.run) { actStop(pd); actFinish(pd); } pd.act = emptyAct(); pd.snd = true; applyStack(pd.host, vobj()); for (auto* p : { pd.gain, pd.semi }) p->set(p->def); }
    void padDown(Pad& pd, float vel = 1.0f) {
        if (pd.name.isEmpty() && ! pd.smp && ! hasAct(pd) && pd.pic.isEmpty()) { info("PAD " + String(pd.i + 1), "EMPTY", "drop a sound here, or right click"); return; }
        if (pd.vfx != "none" && onPadFx) onPadFx(pd);
        if (pd.pic.isNotEmpty() && onPadPic) onPadPic(pd);
        if (hasAct(pd)) { if (pd.actOn) actStop(pd); else actStart(pd); }
        if (pd.mode == "loop" && pd.looping) { padStop(pd, 0.01f); return; }
        pd.t0 = Time::getMillisecondCounterHiRes(); info("PAD " + String(pd.i + 1) + String::fromUTF8(" \xc2\xb7 ") + Model::m("keys")[pd.i].toString(), pd.name.toUpperCase(), hasAct(pd) ? String(pd.actOn ? "ACTION ON" : "ACTION OFF") : Model::m("modes")[Identifier(pd.mode)].toString());
        if (! pd.snd || ! pd.smp) return;
        if (pd.choke) { Cmd c; c.type = 3; c.pad = pd.i; send(c); for (auto& o : pads) if (&o != &pd) o.looping = false; } if (pd.cut) padStop(pd);
        const int sn = pd.smp->b.getNumSamples(); const double a = pd.start->get(), b = jmax((double) pd.end->get(), a + 0.002), rate = std::pow(2.0, pd.semi->get() / 12.0); Cmd c; c.type = 0; auto& v = c.v; v.s = pd.smp.get(); v.pad = pd.i; v.a = a * sn; v.len = jmax(8.0, (b - a) * sn); v.rate = rate * pd.smp->sr / sr; v.pos = 0;
        const double real = v.len / v.rate; v.total = real; v.finN = jmin((double) pd.fin->get() / 1000.0 * sr, real); v.foutN = jmin((double) pd.fout->get() / 1000.0 * sr, real - v.finN); v.gl = db2lin(pd.gain->get()) * vel; v.loop = pd.mode == "loop"; v.rev = pd.rev->get() > 0.5f; v.rel = 0; v.rg = 1; v.played = 0;
        pd.dur = real / sr; pd.looping = v.loop; send(c); }
    void padUp(Pad& pd) { if (pd.mode == "gate") { padStop(pd, 0.012f); if (pd.actOn) actStop(pd); } }

    // ---------- effect values, presets and stacks ----------
    void fxSet(Host& h, const String& k, const var& vals, bool keepOn = false) { auto& sl = h.slot(k); for (auto& a : *Model::m("fxd")[Identifier(k)]["p"].getArray()) { const String pn = a[0].toString(); const var v = vget(vals, pn); sl.p[pn.toStdString()]->set(v.isDouble() || v.isInt() || v.isInt64() ? (float) v : (float) a[4]); }
        const var o = vget(vals, "_out"); sl.out->set(o.isVoid() ? 0.0f : (float) o); if (! keepOn) sl.on->set(1); }
    var fxVals(Host& h, const String& k) { var o = vobj(); auto& sl = h.slot(k); for (auto& kv : sl.p) vset(o, String(kv.first), kv.second->get()); vset(o, "_out", sl.out->get()); return o; }
    var stackOf(const String& n) { if (vhas(userStk, n)) return userStk[Identifier(n)]; const var s = Model::m("stk"); return vhas(s, n) ? s[Identifier(n)] : vobj(); }
    void applyStack(Host& h, const var& st) { for (auto& k : fxo) { const var d = vget(st, k); if (d.isObject()) fxSet(h, k, d); else h.slot(k).on->set(0); } h.fxon->set(1); }
    var stackNow(Host& h) { var o = vobj(); for (auto& k : fxo) if (h.slot(k).on->get() > 0.5f) vset(o, k, fxVals(h, k)); return o; }
    var fxSnap(Host& h) { var o = vobj(), kk = vobj(); vset(o, "fxon", h.fxon->get()); for (auto& k : fxo) { var e = vobj(); vset(e, "on", h.slot(k).on->get()); vset(e, "v", fxVals(h, k)); vset(kk, k, e); } vset(o, "k", kk); return o; }
    void fxRestore(Host& h, const var& o) { for (auto& k : fxo) { const var e = o["k"][Identifier(k)]; fxSet(h, k, e["v"], true); h.slot(k).on->set((float) e["on"]); } h.fxon->set((float) o["fxon"]); }

    // ---------- actions: quick automations fired by a pad ----------
    static float shape(float x, const String& c, const var& pts) { if (c == "pts" && pts.isArray() && pts.size() > 1) { if (x <= (float) pts[0][0]) return (float) pts[0][1]; for (int i = 1; i < pts.size(); ++i) if (x <= (float) pts[i][0]) { const float ax = (float) pts[i - 1][0], ay = (float) pts[i - 1][1], bx = (float) pts[i][0], by = (float) pts[i][1]; return ay + (by - ay) * (x - ax) / jmax(1e-6f, bx - ax); } return (float) pts[pts.size() - 1][1]; }
        return c == "slow" ? std::pow(x, 2.2f) : c == "fast" ? 1.0f - std::pow(1.0f - x, 2.2f) : x; }
    static double actLen(const var& a) { double m = 1; if (a["steps"].isArray()) for (auto& s : *a["steps"].getArray()) { const String k = s["kind"].toString(); m = jmax(m, (double) s["at"] + (k == "tape" || k == "param" ? (double) s["over"] : k == "stack" ? jmax((double) s["fin"], 0.5) : 0.3)); } return (double) a["lasts"] > 0 ? (double) a["lasts"] : m + 0.5; }
    Array<Host*> actHosts(Pad& pd) { Array<Host*> hs; if (pd.act["ch"].isArray()) for (auto& c : *pd.act["ch"].getArray()) if ((int) c >= 0 && (int) c < nIn.load()) hs.add(&ins[(int) c].host); if (pd.act["outs"].isArray()) for (auto& c : *pd.act["outs"].getArray()) if ((int) c >= 0 && (int) c < nOut.load()) hs.add(&outs[(int) c].host); if ((bool) pd.act["self"]) hs.add(&pd.host); return hs; }
    void actFinish(Pad& pd) { if (! pd.run) return; for (int i = 0; i < pd.run->hs.size(); ++i) fxRestore(*pd.run->hs[i], pd.run->saved[i]); pd.run.reset(); }
    void actStart(Pad& pd) { if (pd.run) actFinish(pd); pd.actOn = true; pd.run = std::make_unique<Pad::Run>(); auto& r = *pd.run; r.t0 = Time::getMillisecondCounterHiRes(); r.hs = actHosts(pd); for (auto* h : r.hs) r.saved.add(fxSnap(*h)); for (int i = 0; i < pd.act["steps"].size(); ++i) r.done.add(false); }
    void actStep(Pad& pd, const var& st, double t) { auto& r = *pd.run; const String kind = st["kind"].toString(); const var wetk = Model::m("wetk");
        for (auto* h : r.hs) { if (kind == "bypass") h->fxon->set(h->fxon->get() > 0.5f ? 0.0f : 1.0f);
            if (kind == "tape") { var v = vobj(); vset(v, "semi", 0); vset(v, "dry", 0); vset(v, "wet", 100); fxSet(*h, "pitch", v); h->fxon->set(1); r.ramps.push_back({ h->slot("pitch").p["semi"], 0, (float) st["semi"], t, (double) st["over"] * 1000, st["curve"].toString(), st["pts"] }); }
            if (kind == "param" && fxo.contains(st["fx"].toString())) { auto& sl = h->slot(st["fx"].toString()); auto it = sl.p.find(st["prm"].toString().toStdString()); if (it != sl.p.end()) { sl.on->set(1); h->fxon->set(1); it->second->set((float) st["from"]); r.ramps.push_back({ it->second, (float) st["from"], (float) st["to"], t, (double) st["over"] * 1000, st["curve"].toString(), st["pts"] }); } }
            if (kind == "stack") { const var d = stackOf(st["stack"].toString()); for (auto& k : fxo) { const var e = vget(d, k); if (! e.isObject()) continue; fxSet(*h, k, e); const String w = vget(wetk, k).toString(); if (w.isNotEmpty() && (double) st["fin"] > 0) { auto* p = h->slot(k).p[w.toStdString()]; const float to = p->get(); p->set(0); r.ramps.push_back({ p, 0, to, t, (double) st["fin"] * 1000, "lin", var() }); } } h->fxon->set(1); } } }
    void actStop(Pad& pd) { pd.actOn = false; if (! pd.run || pd.run->ending) return; auto& r = *pd.run; r.ending = true; r.ramps.clear(); const double t = Time::getMillisecondCounterHiRes(); const bool fadeEnd = pd.act["end"].toString() == "fade"; const double fade = fadeEnd ? (double) pd.act["fade"] * 1000 : 160; const var wetk = Model::m("wetk");
        for (auto* h : r.hs) for (auto& k : fxo) { auto& sl = h->slot(k); if (sl.on->get() < 0.5f) continue; const String w = vget(wetk, k).toString();
            if (k == "pitch" && std::abs(sl.p["semi"]->get()) > 0.01f) r.ramps.push_back({ sl.p["semi"], sl.p["semi"]->get(), 0, t, fade, "lin", var() });
            else if (w.isNotEmpty() && fadeEnd && k != "pitch") { auto* p = sl.p[w.toStdString()]; r.ramps.push_back({ p, p->get(), 0, t, fade, "lin", var() }); } }
        double mx = 0; for (auto& q : r.ramps) mx = jmax(mx, q.dur); r.endAt = t + mx; }
    void actTick(double t) { for (auto& pd : pads) { if (! pd.run) continue; auto& r = *pd.run; const double el = (t - r.t0) / 1000.0;
            if (! r.ending) { const var steps = pd.act["steps"]; for (int i = 0; i < steps.size() && i < r.done.size(); ++i) if (! r.done[i] && el >= (double) steps[i]["at"]) { r.done.set(i, true); actStep(pd, steps[i], t); } if ((double) pd.act["lasts"] > 0 && el >= (double) pd.act["lasts"]) actStop(pd); }
            for (size_t i = 0; i < r.ramps.size();) { auto& q = r.ramps[i]; const float x = jlimit(0.0f, 1.0f, (float) ((t - q.t0) / jmax(1.0, q.dur))); q.p->set(q.from + (q.to - q.from) * shape(x, q.c, q.pts)); if (x >= 1) r.ramps.erase(r.ramps.begin() + (long) i); else ++i; }
            if (r.ending && t >= r.endAt) actFinish(pd); } }
    void timerCallback() override { const double t = Time::getMillisecondCounterHiRes(); actTick(t); cpu = (float) dm.getCpuUsage(); const uint32 now = Time::getMillisecondCounter(); for (int i = graveyard.size(); --i >= 0;) if (now - graveyard.getReference(i).second > 10000) graveyard.remove(i); }
    bool padHeld[NPAD] {};

    // ---------- MIDI ----------
    void handleIncomingMidiMessage(MidiInput*, const MidiMessage& m) override { int key = -1; float val = 0; bool note = false;
        if (m.isController()) { key = (m.getChannel() << 8) | m.getControllerNumber(); val = m.getControllerValue() / 127.0f; } else if (m.isNoteOn() || m.isNoteOff()) { key = 0x10000 | (m.getChannel() << 8) | m.getNoteNumber(); val = m.isNoteOn() ? 1.0f : 0.0f; note = true; } else return;
        if (learn) { if (! learnTgt || (note && val < 0.5f)) return; MessageManager::callAsync([this, key] { if (! learnTgt) return; for (auto it = midiMap.begin(); it != midiMap.end();) it = it->second == learnTgt->id ? midiMap.erase(it) : std::next(it); midiMap[key] = learnTgt->id; info("MIDI LEARN", "LINKED", learnTgt->label); learnTgt = nullptr; if (onLearned) onLearned(); }); return; }
        auto it = midiMap.find(key); if (it == midiMap.end()) return; auto* p = P(it->second); if (! p) return;
        if (p->trig) { const int pi = p->id.substring(3).getIntValue(); const bool dn = val > 0.5f; MessageManager::callAsync([this, pi, dn] { if (pi >= 0 && pi < NPAD) { if (dn) padDown(pads[pi]); else padUp(pads[pi]); } }); } else if (p->tog) { if (note) { if (val > 0.5f) p->set(p->get() > 0.5f ? 0.0f : 1.0f); } else p->set(val > 0.5f ? 1.0f : 0.0f); } else if (! note) p->setNorm(val); }

    // ---------- scenes ----------
    var snap() { var o = vobj(); vset(o, "v", 1); vset(o, "nIn", nIn.load()); vset(o, "nOut", nOut.load()); vset(o, "mon", mon.load()); vset(o, "dev", 0); var p = vobj(); for (auto* q : params) if (! q->trig && q->get() != q->def) vset(p, q->id, std::round(q->get() * 100000.0) / 100000.0); vset(o, "p", p);
        Array<var> I, O, PD; for (auto& s : ins) { var d = vobj(); vset(d, "name", s.name); vset(d, "src", 0); vset(d, "test", 0); Array<var> sd; for (auto& x : s.sends) sd.add(x.load()); vset(d, "sends", sd); vset(d, "ord", ordOf(s.host)); I.add(d); }
        for (auto& s : outs) { var d = vobj(); vset(d, "name", s.name); vset(d, "dest", 0); vset(d, "ord", ordOf(s.host)); O.add(d); }
        for (auto& pd : pads) { var d = vobj(); vset(d, "name", pd.name); vset(d, "gen", pd.gen); vset(d, "file", pd.file); vset(d, "mode", pd.mode); vset(d, "cut", pd.cut); vset(d, "choke", pd.choke); vset(d, "vfx", pd.vfx); vset(d, "pic", pd.pic); vset(d, "snd", pd.snd); vset(d, "col", "#" + pd.col.toDisplayString(false)); vset(d, "act", vclone(pd.act)); vset(d, "ord", ordOf(pd.host)); PD.add(d); }
        vset(o, "ins", I); vset(o, "outs", O); vset(o, "pads", PD); if (snapPic) { const var pv = snapPic(); if (pv.isObject()) vset(o, "pic", pv); } return o; }
    var ordOf(Host& h) { Array<var> a; for (auto& x : h.order) a.add(fxo[x.load()]); return a; }
    void setOrd(Host& h, const var& a) { StringArray want; if (a.isArray()) for (auto& x : *a.getArray()) if (fxo.contains(x.toString()) && ! want.contains(x.toString())) want.add(x.toString()); for (auto& k : fxo) if (! want.contains(k)) want.add(k); for (int i = 0; i < NFX; ++i) h.order[i] = fxo.indexOf(want[i]); }
    bool applySnap(const var& o) { if (! o.isObject() || ! o["p"].isObject()) return false; const var p = o["p"]; for (auto* q : params) { if (q->trig) continue; const var v = vget(p, q->id); q->set(v.isVoid() ? q->def : (float) v); }
        for (auto& pd : pads) if (pd.run) { pd.run.reset(); pd.actOn = false; }
        if (o["nIn"].isInt()) nIn = jlimit(2, MAXCH, (int) o["nIn"]); if (o["nOut"].isInt()) nOut = jlimit(2, MAXCH, (int) o["nOut"]);
        if (o["ins"].isArray()) for (int i = 0; i < jmin(MAXCH, o["ins"].size()); ++i) { const var d = o["ins"][i]; if (d["name"].isString()) ins[i].name = d["name"].toString().substring(0, 14); if (d["sends"].isArray()) for (int j = 0; j < MAXCH; ++j) ins[i].sends[j] = j < d["sends"].size() && (bool) d["sends"][j]; setOrd(ins[i].host, d["ord"]); }
        if (o["outs"].isArray()) for (int i = 0; i < jmin(MAXCH, o["outs"].size()); ++i) { const var d = o["outs"][i]; if (d["name"].isString()) outs[i].name = d["name"].toString().substring(0, 14); setOrd(outs[i].host, d["ord"]); }
        if (o["pads"].isArray()) for (int i = 0; i < jmin(NPAD, o["pads"].size()); ++i) { const var d = o["pads"][i]; auto& pd = pads[i]; padStop(pd); pd.name = d["name"].toString().substring(0, 18); const String gen = d["gen"].toString(), file = d["file"].toString();
            if (file.isNotEmpty() && File::isAbsolutePath(file) && File(file).existsAsFile()) { if (file != pd.file || ! pd.smp) { const String nm = pd.name; auto keep = snapPadParams(pd); if (padLoadFile(pd, File(file))) { pd.name = nm; restorePadParams(pd, keep); } } }
            else if (gen.isNotEmpty()) { if (gen != pd.gen || ! pd.smp) { retire(pd.smp); pd.smp = factory(gen); } pd.gen = gen; pd.file = {}; } else { retire(pd.smp); pd.smp = nullptr; pd.gen = {}; pd.file = {}; }
            String md = d["mode"].toString(); if (md == "retrig" || md == "overlap") md = "oneshot"; if (md == "hold") md = "gate"; pd.mode = (md == "gate" || md == "loop") ? md : String("oneshot"); pd.cut = d["mode"].toString() == "overlap" ? false : ! (d["cut"].isBool() && ! (bool) d["cut"]); pd.choke = (bool) d["choke"]; pd.snd = ! (d["snd"].isBool() && ! (bool) d["snd"]); pd.vfx = d["vfx"].toString().isEmpty() ? String("none") : d["vfx"].toString(); pd.pic = d["pic"].toString();
            if (d["col"].toString().startsWith("#")) pd.col = Colour::fromString("ff" + d["col"].toString().substring(1)); pd.act = d["act"].isObject() && d["act"]["steps"].isArray() ? vclone(d["act"]) : emptyAct(); pd.actOn = false; if (hasAct(pd) && ! d["snd"].isBool()) pd.snd = false; setOrd(pd.host, d["ord"]); }
        mon = jlimit(0, nOut.load() - 1, o["mon"].isInt() ? (int) o["mon"] : 5); if (applyPic && o["pic"].isObject()) applyPic(o["pic"]); return true; }
    std::vector<float> snapPadParams(Pad& pd) { std::vector<float> v; for (auto* p : { pd.start, pd.end, pd.fin, pd.fout, pd.gain, pd.semi, pd.rev }) v.push_back(p->get()); return v; }
    void restorePadParams(Pad& pd, const std::vector<float>& v) { int i = 0; for (auto* p : { pd.start, pd.end, pd.fin, pd.fout, pd.gain, pd.semi, pd.rev }) p->set(v[(size_t) i++]); }
    File sceneDir() { auto d = dataDir().getChildFile("scenes"); d.createDirectory(); return d; }
    void loadScenes() { scenes.clear(); for (auto& s : *Model::m("scenes").getArray()) scenes.add({ s["name"].toString(), true, s["d"], File() });
        for (auto& f : sceneDir().findChildFiles(File::findFiles, false, "*.streameowr")) { const var o = JSON::parse(f); if ((int) o["streameowr"] == 1 && o["d"].isObject()) scenes.add({ o["name"].toString().substring(0, 30), false, o["d"], f }); } }
    static var sceneFile(const String& name, const var& d) { var o = vobj(); vset(o, "streameowr", 1); vset(o, "name", name); vset(o, "d", d); return o; }
    void sceneLoad(int i) { if (scenes.isEmpty()) return; scI = (i + scenes.size()) % scenes.size(); applySnap(scenes[scI].d); info("SCENE", scenes[scI].name.toUpperCase().substring(0, 14), scenes[scI].fac ? "factory scene" : "your scene"); if (onChange) onChange(); }
    void sceneSaveNew(const String& name) { Scene s; s.name = name.substring(0, 30); s.d = snap(); s.f = sceneDir().getNonexistentChildFile(File::createLegalFileName(s.name), ".streameowr"); s.f.replaceWithText(JSON::toString(sceneFile(s.name, s.d))); scenes.add(s); scI = scenes.size() - 1; if (onChange) onChange(); }
    void sceneOverwrite() { auto& s = scenes.getReference(scI); if (s.fac) return; s.d = snap(); s.f.replaceWithText(JSON::toString(sceneFile(s.name, s.d))); }
    bool sceneImport(const File& f) { const var o = JSON::parse(f); if ((int) o["streameowr"] != 1 || ! o["d"].isObject() || ! o["d"]["p"].isObject()) return false; Scene s; s.name = o["name"].toString().substring(0, 30); if (s.name.isEmpty()) s.name = "Imported"; s.d = o["d"]; s.f = sceneDir().getNonexistentChildFile(File::createLegalFileName(s.name), ".streameowr"); s.f.replaceWithText(JSON::toString(sceneFile(s.name, s.d))); scenes.add(s); sceneLoad(scenes.size() - 1); return true; }
    void sceneDelete() { if (scenes[scI].fac) return; scenes[scI].f.deleteFile(); scenes.remove(scI); sceneLoad(0); }
};
}
