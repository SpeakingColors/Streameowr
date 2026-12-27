// The File, Edit, View, Mixer, Stream and Help menus. KDE Plasma shows them in its top bar (GlobalMenu.h), macOS in its own menu bar.
// The window itself does not change: everything in here also has its place there. The Studio 87 apps share the order and the names.
#pragma once
#include "PicViews.h"
namespace smw {
class AppMenu : public MenuBarModel {
public:
    struct Hooks { std::function<int()> percent; std::function<void(int)> setPercent; std::function<bool()> isFull; std::function<void()> full; };
    AppMenu(MainView& v, Hooks h) : mv(v), e(v.e), hk(std::move(h)) {}
    StringArray getMenuBarNames() override { return { "File", "Edit", "View", "Mixer", "Stream", "Help" }; }
    void menuItemSelected(int, int) override {}   // every item carries its own action
    PopupMenu getMenuForIndex(int top, const String&) override {
        PopupMenu m; const String dots = String::fromUTF8("\xe2\x80\xa6"); auto& V = mv.video; MainView* v = &mv; Engine* en = &e;
        const bool own = isPositiveAndBelow(e.scI, e.scenes.size()) && ! e.scenes[e.scI].fac;
        if (top == 0) {
            PopupMenu s; for (int i = 0; i < e.scenes.size(); ++i) add(s, e.scenes[i].name, {}, [en, i] { if (i < en->scenes.size()) en->sceneLoad(i); }, true, i == e.scI);
            m.addSubMenu("Open Scene", s); add(m, "Save Scene" + dots, "Ctrl+S", [v] { v->saveScene(); }); m.addSeparator();
            add(m, "Import Scene File" + dots, "Ctrl+O", [v] { v->importScene(false); }); add(m, "Export Scene File" + dots, "Ctrl+E", [v] { v->exportScene(); }); m.addSeparator();
            add(m, "Settings" + dots, "Ctrl+,", [v] { v->settingsDialog(); }); m.addSeparator(); add(m, "Quit", "Ctrl+Q", [] { JUCEApplicationBase::getInstance()->systemRequestedQuit(); });
        } else if (top == 1) {
            add(m, "Rename Scene" + dots, {}, [v] { v->renameScene(false); }, own); add(m, "Delete Scene", {}, [v] { v->deleteScene(); }, own); add(m, "All Scenes" + dots, {}, [v] { v->scenesDialog(); }); m.addSeparator();
            PopupMenu p; for (int i = 0; i < NPAD; ++i) { const String nm = e.pads[i].name; add(p, "Pad " + String(i + 1) + (nm.isEmpty() ? String() : ": " + nm) + dots, {}, [v, en, i] { v->padEditor(en->pads[i]); }); } m.addSubMenu("Edit Sound Pad", p); m.addSeparator();
            add(m, "MIDI Learn", "Ctrl+M", [v, en] { en->learn = ! en->learn; en->learnTgt = nullptr; en->info("MIDI LEARN", en->learn ? "ON" : "OFF", en->learn ? "click a control, then move something on your controller" : ""); v->repaint(); if (v->saveSettings) v->saveSettings(); }, true, e.learn);
            add(m, "Forget All MIDI Links", {}, [v, en] { en->midiMap.clear(); v->say("MIDI links cleared"); if (v->saveSettings) v->saveSettings(); }, ! e.midiMap.empty());
        } else if (top == 2) {
            add(m, "Mixer", "Ctrl+1", [v] { v->setView("mix"); }, true, mv.view == "mix"); add(m, "Routing", "Ctrl+2", [v] { v->setView("rt"); }, true, mv.view != "mix");
            add(m, "Video", "Ctrl+3", [v] { if (v->vidWin) { v->vidWin->toFront(true); return; } v->set.video = ! v->set.video; v->rebuild(); v->videoApply(); }, true, mv.set.video || mv.vidWin != nullptr); m.addSeparator();
            add(m, "Sound Pads in Their Own Window", {}, [v] { v->detachPads(v->padWin == nullptr); }, true, mv.padWin != nullptr); add(m, "Video in Its Own Window", {}, [v] { v->detachVideo(v->vidWin == nullptr); }, true, mv.vidWin != nullptr);
            add(m, "Bring Everything Back", {}, [v] { v->bringBack(); }, mv.padWin != nullptr || mv.vidWin != nullptr); m.addSeparator();
            PopupMenu t; const var ths = Model::m("themes"); for (int k = 0; k < ths.size(); ++k) { const String key = ths[k][0].toString(); add(t, ths[k][1].toString(), {}, [v, key] { v->setTheme(key); }, true, key == mv.set.theme); }
            t.addSeparator(); add(t, "Dark", {}, [v] { v->setTheme(v->set.theme, 0); }, true, ! mv.set.light); add(t, "Light", {}, [v] { v->setTheme(v->set.theme, 1); }, true, mv.set.light); m.addSubMenu("Theme", t);
            PopupMenu z; const int now = hk.percent(); for (int p : { 50, 60, 75, 90, 100, 110, 125, 150, 175, 200 }) add(z, String(p) + "%", p == 100 ? "Ctrl+0" : "", [this, p] { hk.setPercent(p); }, true, p == now); z.addSeparator(); add(z, "Fit the Screen", {}, [this] { hk.setPercent(0); }); m.addSubMenu("Window Size", z);
            add(m, "Full Screen", "F11", [this] { hk.full(); }, true, hk.isFull()); m.addSeparator(); add(m, "Info Bubbles", {}, [v] { v->set.tips = ! v->set.tips; if (v->saveSettings) v->saveSettings(); }, true, mv.set.tips);
        } else if (top == 3) {
            add(m, "Audio On", {}, [en] { en->audioOn = ! en->audioOn.load(); en->info("AUDIO", en->audioOn ? "ON" : "OFF", en->audioOn ? "sound is back" : "panic: everything is cut, press again to bring it back"); }, true, e.audioOn.load());
            add(m, "Stop All Pads", "Space", [en] { en->padStopAll(); }); m.addSeparator();
            for (auto& x : { std::pair<const char*, Param*> { "Mute Master", e.mMute }, { "Dim Master", e.mDim }, { "Mono", e.mMono }, { "Safety Limiter", e.mLim } }) { Param* p = x.second; add(m, x.first, {}, [en, p] { p->set(p->get() > 0.5f ? 0.0f : 1.0f); en->touch(p); }, true, p->get() > 0.5f); } m.addSeparator();
            PopupMenu l; for (int i = 0; i < e.nOut.load(); ++i) add(l, e.outs[i].name, {}, [en, i] { en->mon = i; en->info("MASTER", "LISTEN", en->outs[i].name); }, true, i == e.mon.load()); m.addSubMenu("Listen To", l);
        } else if (top == 4) {
            add(m, "Record", "Ctrl+R", [v] { v->showVideo(); v->toggleRecord(); }, true, V.recording); add(m, "Go Live", {}, [v] { v->showVideo(); v->toggleLive(); }, true, V.streaming); add(m, "Camera Out", {}, [v] { v->showVideo(); v->video.vcam = ! v->video.vcam; v->videoApply(); }, true, V.vcam); m.addSeparator();
            add(m, "Replay Buffer", {}, [v] { v->showVideo(); v->video.replayOn = ! v->video.replayOn; v->videoApply(); }, true, V.replayOn); add(m, "Save Replay", {}, [v] { v->doSaveReplay(); }, V.replayOn); m.addSeparator();
            PopupMenu s; for (auto& p : mv.picScenes) { const String nm = p.name; add(s, nm, {}, [v, nm] { v->showVideo(); v->loadPicScene(nm); }); } m.addSubMenu("Picture Scene", s, ! mv.picScenes.isEmpty());
            add(m, "Picture Scenes and Rules" + dots, {}, [v] { v->picScenesDialog(); }); add(m, "Screens" + dots, {}, [v] { v->screensDialog(); }); add(m, "Stream Setup" + dots, {}, [v] { v->streamSetupDialog(); }); add(m, "Remote Control" + dots, {}, [v] { v->remoteDialog(); });
        } else if (top == 5) {
            auto web = [] (const char* u) { return [u] { URL(u).launchInDefaultBrowser(); }; };
            add(m, "Quick Guide", "F1", [v] { v->guideDialog(); }); add(m, "Manual", {}, web("https://github.com/SpeakingColors/Streameowr/blob/main/docs/MANUAL.md")); m.addSeparator();
            add(m, "Check for Updates", {}, [v] { v->settingsDialog(); if (v->checkUpdates) v->checkUpdates(); });
            add(m, "Open Studio 87 Gear Updater", {}, [v] { v->openGearUpdater(); });
            add(m, "Streameowr on GitHub", {}, web("https://github.com/SpeakingColors/Streameowr")); add(m, "Support on Ko-fi", {}, web("https://ko-fi.com/studio87")); m.addSeparator();
            add(m, "About Streameowr", {}, [v] { v->aboutDialog(); });
        }
        return m;
    }
    // The shortcuts written in the menus, pressed in the window. Space and Escape have their own place in MainView.
    bool key(const KeyPress& k) { for (int i = 0; i < getMenuBarNames().size(); ++i) if (press(getMenuForIndex(i, {}), k)) return true; return false; }
private:
    static bool press(const PopupMenu& m, const KeyPress& k) {
        for (PopupMenu::MenuItemIterator it(m); it.next();) { auto& i = it.getItem(); if (i.subMenu != nullptr && press(*i.subMenu, k)) return true; if (i.shortcutKeyDescription.isEmpty() || i.shortcutKeyDescription == "Space" || i.action == nullptr) continue;
            if (KeyPress::createFromDescription(i.shortcutKeyDescription.replace("Ctrl", "command")) == k) { if (i.isEnabled) { const auto f = i.action; f(); } return true; } }
        return false; }
    static void add(PopupMenu& m, const String& t, const String& keys, std::function<void()> f, bool enabled = true, bool ticked = false) { PopupMenu::Item i(t); i.itemID = m.getNumItems() + 1; i.isEnabled = enabled; i.isTicked = ticked; i.shortcutKeyDescription = keys; i.action = std::move(f); m.addItem(std::move(i)); }
    MainView& mv; Engine& e; Hooks hk;
};
}
