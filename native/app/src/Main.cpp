// Streameowr: streamer mixer, sound pads and picture desk. Studio 87. AGPL-3.0-or-later.
// No telemetry. The only network use is the update check, which the user can switch off in Settings.
#include "Views.h"
#include <juce_cryptography/juce_cryptography.h>
extern "C" int ed25519_verify(const unsigned char* signature, const unsigned char* message, size_t message_len, const unsigned char* public_key);
static bool sigOk(const juce::String& text, const juce::String& sigHex) { juce::MemoryBlock sig, key; sig.loadFromHexString(sigHex.trim()); key.loadFromHexString(SMW_PUBKEY); if (sig.getSize() != 64 || key.getSize() != 32) return false; const auto u = text.toRawUTF8(); return ed25519_verify((const unsigned char*) sig.getData(), (const unsigned char*) u, std::strlen(u), (const unsigned char*) key.getData()) == 1; }
using namespace smw;

struct Stage : Component { MainView& mv; Stage(MainView& m) : mv(m) { addAndMakeVisible(mv); setOpaque(true); } void paint(Graphics& g) override { g.fillAll(Colours::black); }
    void resized() override { const float z = (float) getWidth() / mv.W; mv.setTransform(AffineTransform::scale(z)); mv.setTopLeftPosition(0, 0); } };

class Updater : private Thread { public:
    MainView& mv; String url, sha; Updater(MainView& m) : Thread("updates"), mv(m) {} ~Updater() override { stopThread(4000); }
    int mode = 0; void check() { if (isThreadRunning()) return; mode = 0; startThread(); } void install() { if (isThreadRunning() || url.isEmpty()) return; mode = 1; startThread(); }
    static int cmp(const String& a, const String& b) { auto x = StringArray::fromTokens(a, ".", ""), y = StringArray::fromTokens(b, ".", ""); for (int i = 0; i < 3; ++i) { const int d = x[i].getIntValue() - y[i].getIntValue(); if (d) return d; } return 0; }
    static String fetch(const String& u) { int status = 0; auto in = URL(u).createInputStream(URL::InputStreamOptions(URL::ParameterHandling::inAddress).withConnectionTimeoutMs(8000).withNumRedirectsToFollow(6).withStatusCode(&status)); if (! in || status >= 400) return {}; return in->readEntireStreamAsString(); }
    void run() override { auto note = [this] (const String& t) { MessageManager::callAsync([this, t] { mv.updNote = t; }); };
        if (mode == 0) { note("Looking..."); const String raw = fetch("https://github.com/SpeakingColors/Streameowr/releases/latest/download/latest.json"); const var o = JSON::parse(raw); if (! o.isObject()) { note("Could not reach the release page"); return; }
            if (cmp(o["version"].toString(), kVersion) > 0 && ! sigOk(raw, fetch("https://github.com/SpeakingColors/Streameowr/releases/latest/download/latest.json.sig"))) { note("The update file is not signed correctly, so it was ignored"); return; }
            const String v = o["version"].toString(); const char* os =
               #if JUCE_WINDOWS
                "windows";
               #elif JUCE_MAC
                "macos";
               #else
                "linux";
               #endif
            const var f = o["files"][os]; if (cmp(v, kVersion) > 0 && f.isObject() && f["url"].toString().startsWith("https://github.com/SpeakingColors/Streameowr/releases/")) { const String u = f["url"].toString(), s = f["sha256"].toString(); MessageManager::callAsync([this, v, u, s] { url = u; sha = s; mv.updVersion = v; mv.updReady = true; mv.over.repaint(); }); } else note("You have the newest version"); return; }
        note("Downloading..."); int status = 0; auto in = URL(url).createInputStream(URL::InputStreamOptions(URL::ParameterHandling::inAddress).withConnectionTimeoutMs(15000).withNumRedirectsToFollow(6).withStatusCode(&status)); if (! in || status >= 400) { note("Download failed"); return; }
        const File dst = File::getSpecialLocation(File::tempDirectory).getChildFile(URL(url).getFileName()); dst.deleteFile(); { FileOutputStream out(dst); if (! out.openedOk()) { note("Could not save the download"); return; } out.writeFromInputStream(*in, -1); }
        if (threadShouldExit()) return; if (SHA256(dst).toHexString().compareIgnoreCase(sha) != 0) { dst.deleteFile(); note("The download did not match its checksum, so it was thrown away"); return; }
        MessageManager::callAsync([this, dst] { mv.updReady = false; mv.updNote = "Starting the installer";
           #if JUCE_LINUX
            dst.setExecutePermission(true); dst.revealToUser();
           #else
            dst.startAsProcess();
           #endif
        }); }
};

class Window : public DocumentWindow { public:
    Engine engine; Settings set; std::unique_ptr<MainView> mv; std::unique_ptr<Stage> stage; std::unique_ptr<Updater> upd; File file = Engine::dataDir().getChildFile("settings.json"); ComponentBoundsConstrainer con; bool ready = false;
    Window() : DocumentWindow("Streameowr", Colours::black, DocumentWindow::allButtons) { setUsingNativeTitleBar(true); LookAndFeel::getDefaultLookAndFeel().setDefaultSansSerifTypeface(Fonts::get().b700);
        const var s = JSON::parse(file); std::unique_ptr<XmlElement> dev; if (s.isObject()) { set.theme = s["theme"].toString().isEmpty() ? String("purr") : s["theme"].toString(); set.light = (bool) s["light"]; set.tips = ! (s["tips"].isBool() && ! (bool) s["tips"]); set.disp = s["disp"].toString().isEmpty() ? String("clock") : s["disp"].toString(); set.dtext = s["dtext"].toString(); set.picFile = s["pic"].toString(); set.upd = s["upd"].isVoid() ? 1 : (int) s["upd"]; engine.safeBlock = (int) s["safe"]; dev = parseXML(s["device"].toString());
            if (s["midi"].isObject()) for (auto& kv : s["midi"].getDynamicObject()->getProperties()) engine.midiMap[kv.name.toString().getIntValue()] = kv.value.toString(); if (s["fxp"].isObject()) engine.userFxp = s["fxp"]; if (s["stk"].isObject()) engine.userStk = s["stk"]; }
        engine.start(dev.get());
        if (s.isObject()) { if (s["extras"].isArray()) for (auto& x : *s["extras"].getArray()) engine.addExtra(x["name"].toString(), (bool) x["input"]); for (int i = 0; i < MAXCH; ++i) { if (s["ins"].isArray() && i < s["ins"].size()) engine.ins[i].io.key = s["ins"][i].toString(); if (s["outs"].isArray() && i < s["outs"].size()) engine.outs[i].io.key = s["outs"][i].toString(); } if (s["mA"].isInt()) { engine.mA = (int) s["mA"]; engine.mB = (int) s["mB"]; } }
        engine.resolveAll(); engine.loadScenes(); if (s.isObject() && s["state"].isObject()) { engine.applySnap(s["state"]); engine.scI = jlimit(0, engine.scenes.size() - 1, (int) s["scene"]); } else engine.sceneLoad(0);
        engine.info("STREAMEOWR", engine.scenes[engine.scI].name.toUpperCase(), "welcome");
        mv = std::make_unique<MainView>(engine, set); stage = std::make_unique<Stage>(*mv); upd = std::make_unique<Updater>(*mv); if (set.picFile.isNotEmpty() && set.disp == "pic") mv->loadPic(File(set.picFile));
        if (s.isObject() && s["video"].isObject()) { const var vv = s["video"]; auto& V = mv->video; V.streamUrl = vv["url"].toString(); V.text = vv["text"].toString(); V.corner = jlimit(0, 3, (int) vv["corner"]); V.pipSize = jlimit(0, 2, (int) vv["size"]); if (vv["tracks"].isArray() && vv["tracks"].size() > 0) { V.tracks.clear(); for (auto& t : *vv["tracks"].getArray()) if (V.tracks.size() < 4) V.tracks.addIfNotAlreadyThere(jlimit(0, MAXCH - 1, (int) t)); } }
        mv->saveSettings = [this] { save(); }; mv->checkUpdates = [this] { upd->check(); }; mv->installUpdate = [this] { upd->install(); }; mv->defaultSize = [this] { fit(defaultScale()); }; mv->onSize = [this] { if (ready) fit((float) stage->getWidth() / lastW); lastW = mv->W; };
        setContentNonOwned(stage.get(), false); setResizable(true, true); setConstrainer(&con); lastW = mv->W; ready = true; float z = defaultScale(); if (s.isObject() && (double) s["zoom"] > 0.3) z = jmin((float) (double) s["zoom"], z * 1.6f); fit(z); centreWithSize(getWidth(), getHeight()); setVisible(true); mv->grabKeyboardFocus();
        if (set.upd == 1) Timer::callAfterDelay(2500, [this] { if (upd) upd->check(); }); }
    ~Window() override { save(); upd.reset(); setContentNonOwned(nullptr, false); stage.reset(); mv.reset(); }
    float lastW = 1500;
    float defaultScale() { auto a = Desktop::getInstance().getDisplays().getPrimaryDisplay()->userArea; return jmin(1.0f, (float) a.getWidth() * 0.96f / mv->W, ((float) a.getHeight() - 60) * 0.96f / mv->H); }
    void fit(float z) { z = jlimit(0.35f, 2.5f, z); const double asp = (double) mv->W / (double) mv->H; con.setFixedAspectRatio(asp); con.setMinimumSize((int) (mv->W * 0.4f), (int) (mv->H * 0.4f)); setContentComponentSize((int) std::lround(mv->W * z), (int) std::lround(mv->H * z)); stage->resized(); }
    void closeButtonPressed() override { JUCEApplication::getInstance()->systemRequestedQuit(); }
    void save() { var o = vobj(); vset(o, "theme", set.theme); vset(o, "light", set.light); vset(o, "tips", set.tips); vset(o, "disp", set.disp); vset(o, "dtext", set.dtext); vset(o, "pic", set.picFile); vset(o, "upd", set.upd); vset(o, "safe", engine.safeBlock.load()); vset(o, "zoom", stage ? (double) stage->getWidth() / mv->W : 1.0);
        if (auto x = engine.dm.createStateXml()) vset(o, "device", x->toString()); var m = vobj(); for (auto& kv : engine.midiMap) vset(m, String(kv.first), kv.second); vset(o, "midi", m); vset(o, "fxp", engine.userFxp); vset(o, "stk", engine.userStk);
        Array<var> ex, I, O, cams; for (auto* x : engine.extras) { var e = vobj(); vset(e, "name", x->name); vset(e, "input", x->input); ex.add(e); } for (auto& s : engine.ins) I.add(s.io.key); for (auto& s : engine.outs) O.add(s.io.key); if (mv) for (auto& c : mv->camName) cams.add(c); vset(o, "extras", ex); vset(o, "ins", I); vset(o, "outs", O); vset(o, "cams", cams); if (mv) { var vv = vobj(); vset(vv, "url", mv->video.streamUrl); vset(vv, "text", mv->video.text); vset(vv, "corner", mv->video.corner); vset(vv, "size", mv->video.pipSize); Array<var> tr; for (int t : mv->video.tracks) tr.add(t); vset(vv, "tracks", tr); vset(o, "video", vv); } vset(o, "mA", engine.mA.load()); vset(o, "mB", engine.mB.load());
        vset(o, "state", engine.snap()); vset(o, "scene", engine.scI); file.replaceWithText(JSON::toString(o)); }
};

class App : public JUCEApplication { std::unique_ptr<Window> w; public:
    const String getApplicationName() override { return "Streameowr"; } const String getApplicationVersion() override { return SMW_VERSION; } bool moreThanOneInstanceAllowed() override { return false; }
    static int selfTest() { Engine e; e.prepare(48000, 512); e.loadScenes(); e.sceneLoad(1); e.setIo(e.ins[0].io, "main:0:-1"); e.setIo(e.ins[6].io, "pads"); e.setIo(e.outs[0].io, "main:2:3"); int bad = 0; AudioBuffer<float> in(2, 512), out(4, 512); double ph = 0;
        auto run = [&] (int blocks, float& pkM, float& pkO) { pkM = pkO = 0; for (int b = 0; b < blocks; ++b) { for (int i = 0; i < 512; ++i) { in.setSample(0, i, 0.3f * (float) std::sin(ph) + 0.1f * (float) std::sin(ph * 7.3)); ph += 6.283185307 * 220.0 / 48000.0; } in.clear(1, 0, 512); const float* ip[2] = { in.getReadPointer(0), in.getReadPointer(1) }; float* op[4] = { out.getWritePointer(0), out.getWritePointer(1), out.getWritePointer(2), out.getWritePointer(3) }; e.audioDeviceIOCallbackWithContext(ip, 2, op, 4, 512, {});
                for (int c = 0; c < 4; ++c) for (int i = 0; i < 512; ++i) { const float v = out.getSample(c, i); if (! std::isfinite(v)) { ++bad; return; } (c < 2 ? pkM : pkO) = jmax(c < 2 ? pkM : pkO, std::abs(v)); } } };
        float a, b; run(100, a, b); std::printf("demo scene: master %.3f, stream mix out %.3f\n", a, b); if (a < 0.01f || b < 0.01f) ++bad;
        for (auto& k : e.fxo) { e.applyStack(e.ins[0].host, vobj()); var one = vobj(); vset(one, k, vobj()); e.applyStack(e.ins[0].host, one); if (k == "pitch") e.ins[0].host.slot(k).p["semi"]->set(-5); run(120, a, b); std::printf("  %-7s master %.3f out %.3f gr %.1f\n", k.toRawUTF8(), a, b, e.ins[0].host.slot(k).fx->gr.load()); if (a < 0.003f || a > 4.0f) ++bad; }
        e.applyStack(e.ins[0].host, vobj()); e.ins[0].mute->set(1); e.padDown(e.pads[0]); run(60, a, b); std::printf("pad 1 alone: master %.3f voices %d\n", a, e.pads[0].voices.load()); if (a < 0.01f) ++bad; e.padUp(e.pads[0]); run(40, a, b); std::printf("after release: %.4f\n", a);
        e.padDown(e.pads[12]); const double t0 = Time::getMillisecondCounterHiRes(); for (int i = 0; i < 20; ++i) { e.actTick(t0 + i * 50.0); } std::printf("tape stop action: pitch on %.0f semi %.2f\n", e.ins[0].host.slot("pitch").on->get(), e.ins[0].host.slot("pitch").p["semi"]->get()); if (e.ins[0].host.slot("pitch").p["semi"]->get() > -1) ++bad; e.padDown(e.pads[12]); e.actTick(t0 + 5000); e.actTick(t0 + 9000); std::printf("after action: pitch on %.0f\n", e.ins[0].host.slot("pitch").on->get());
        e.ins[0].mute->set(0); e.safeBlock = 2048; run(40, a, b); std::printf("safety buffer 2048: master %.3f\n", a); if (a < 0.01f) ++bad; e.safeBlock = 0; { e.padEditOp(e.pads[1], 1); const int n0 = e.pads[1].smp->b.getNumSamples(); e.pads[1].start->set(.2f); e.pads[1].end->set(.5f); e.padEditOp(e.pads[1], 0); const int n1 = e.pads[1].smp->b.getNumSamples(); e.padEditOp(e.pads[1], 2); const int n2 = e.pads[1].smp->b.getNumSamples(); std::printf("cut and paste: %d %d %d\n", n0, n1, n2); if (! (n1 < n0 && std::abs(n2 - n0) < 4)) ++bad; File(e.pads[1].file).deleteFile(); }
        for (auto* gp : { "/mnt/user-data/uploads/5f3fe383-image.gif", "/mnt/user-data/uploads/aa45baa0-image.gif" }) if (File(gp).existsAsFile()) { Gif g; const bool ok = g.load(File(gp)); std::printf("gif %s: %d frames, first delay %d ms\n", ok ? "ok" : "FAILED", (int) g.frames.size(), g.delay.empty() ? 0 : g.delay[0]); if (! ok) ++bad; }
        { const bool s1 = sigOk("streameowr self test", SMW_TESTSIG), s2 = sigOk("streameowr self tesT", SMW_TESTSIG); std::printf("update signature: good one %s, tampered one %s\n", s1 ? "accepted" : "REFUSED", s2 ? "ACCEPTED" : "refused"); if (! s1 || s2) ++bad; }
        { Video v(e); if (v.available() && SystemStats::getEnvironmentVariable("DISPLAY", {}).isNotEmpty()) { for (auto& s : v.sources()) if (s.kind == "screen") v.mainSrc = s; v.text = "Self test: it's 100% fine"; v.recording = true; v.tracks = { 0, 1 }; const String err = v.restart(true); e.audioOn = true; for (int i = 0; i < 60 && err.isEmpty(); ++i) { run(5, a, b); Thread::sleep(50); } v.stopAll(); const File f(v.lastFile); std::printf("picture: %s, preview frames %d, file %d bytes (%s)\n", err.isEmpty() ? "started" : err.toRawUTF8(), v.frames.load(), (int) f.getSize(), v.lastFile.toRawUTF8()); if (err.isNotEmpty() || v.frames.load() < 3 || f.getSize() < 5000) { ++bad; std::printf("%s\n", Video::logFile().loadFileAsString().getLastCharacters(600).toRawUTF8()); } } else std::printf("picture: skipped (no ffmpeg or no screen here)\n"); }
        e.audioOn = false; run(4, a, b); std::printf("panic: master %.4f\n", a); if (a > 0) ++bad; const var s = e.snap(); e.sceneLoad(0); e.applySnap(s); std::printf("snapshot round trip ok, %d params\n", e.params.size()); std::printf(bad ? "SELFTEST FAILED (%d)\n" : "SELFTEST PASSED\n", bad); return bad; }
    void initialise(const String& args) override { if (args.contains("--selftest")) { setApplicationReturnValue(selfTest()); quit(); return; } w = std::make_unique<Window>(); if (args.contains("--shot")) { const String path = args.fromFirstOccurrenceOf("--shot", false, false).trim(); const bool demo = args.contains("--demo"), rt = args.contains("--rt"), pad = args.contains("--pad"), sett = args.contains("--settings"), light = args.contains("--light"), vid = args.contains("--video"); auto* win = w.get();
            Timer::callAfterDelay(900, [win, path, demo, rt, pad, sett, light, vid] { if (demo) { win->engine.sceneLoad(1); win->mv->openFx(win->engine.ins[0], true); } if (vid) { win->set.video = true; for (auto& s : win->mv->video.sources()) if (s.kind == "screen") win->mv->video.mainSrc = s; win->mv->video.text = "Hello from Streameowr"; win->mv->rebuild(); win->mv->videoApply(); } if (rt) win->mv->setView("rt"); if (pad) win->mv->padEditor(win->engine.pads[14]); if (sett) win->mv->settingsDialog(); if (light) win->mv->setTheme("retro", 1); Timer::callAfterDelay(2600, [win, path] { auto img = win->stage->createComponentSnapshot(win->stage->getLocalBounds(), true, 1.0f); const File f(path.upToFirstOccurrenceOf(" ", false, false)); f.deleteFile(); FileOutputStream os(f); PNGImageFormat().writeImageToStream(img, os); os.flush(); JUCEApplication::quit(); }); }); } }
    void shutdown() override { w.reset(); } void systemRequestedQuit() override { quit(); }
};
START_JUCE_APPLICATION(App)
