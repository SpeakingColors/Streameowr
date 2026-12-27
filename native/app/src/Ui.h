// Streameowr native window: draws the approved page from its exported layout (native/app/data/model.json), in JUCE.
#pragma once
#include "Engine.h"
namespace smw {
struct Fonts {
    Typeface::Ptr b500, b600, b700, b800, b900, b900i, m600, m700;
    Fonts() { auto L = [] (const char* d, int n) { return Typeface::createSystemTypefaceFor(d, (size_t) n); };
        b500 = L(BinaryData::BarlowCondensedMedium_ttf, BinaryData::BarlowCondensedMedium_ttfSize); b600 = L(BinaryData::BarlowCondensedSemiBold_ttf, BinaryData::BarlowCondensedSemiBold_ttfSize); b700 = L(BinaryData::BarlowCondensedBold_ttf, BinaryData::BarlowCondensedBold_ttfSize);
        b800 = L(BinaryData::BarlowCondensedExtraBold_ttf, BinaryData::BarlowCondensedExtraBold_ttfSize); b900 = L(BinaryData::BarlowCondensedBlack_ttf, BinaryData::BarlowCondensedBlack_ttfSize); b900i = L(BinaryData::BarlowCondensedBlackItalic_ttf, BinaryData::BarlowCondensedBlackItalic_ttfSize);
        m600 = L(BinaryData::JetBrainsMonoSemiBold_ttf, BinaryData::JetBrainsMonoSemiBold_ttfSize); m700 = L(BinaryData::JetBrainsMonoBold_ttf, BinaryData::JetBrainsMonoBold_ttfSize); }
    static Fonts& get() { static Fonts f; return f; }
    static Font font(float px, int w = 800, bool mono = false, bool ital = false, float ls = 0) { auto& f = get(); Typeface::Ptr t = mono ? (w >= 650 ? f.m700 : f.m600) : ital ? f.b900i : w >= 850 ? f.b900 : w >= 750 ? f.b800 : w >= 650 ? f.b700 : w >= 550 ? f.b600 : f.b500;
        Font fo(FontOptions().withTypeface(t).withPointHeight(px)); return ls != 0 ? fo.withExtraKerningFactor(ls / fo.getHeight()) : fo; }
    static float width(const Font& f, const String& s) { return GlyphArrangement::getStringWidth(f, s); }
};

struct Node { Rectangle<float> r, tr; String cls, id, pid, tip, cnt, text, tag; float bw = 0, rad = 0, op = 1, fs = 12, ls = 0; int al = 0, fw = 800; bool mono = false, ital = false, hasText = false;
    std::vector<uint32> bg, bd, tx, kc; struct Grad { float ang = 180; std::vector<std::pair<float, uint32>> st; }; std::vector<Grad> gr; std::vector<std::array<uint32, 3>> off, on, cur, oc;
    bool is(const char* c) const { return (" " + cls + " ").contains(" " + String(c) + " "); }
    static uint32 pick(const std::vector<uint32>& v, int th) { return v.empty() ? 0u : v.size() == 1 ? v[0] : v[(size_t) jmin(th, (int) v.size() - 1)]; }
    const std::array<uint32, 3>* st(const std::vector<std::array<uint32, 3>>& v, int th) const { return v.empty() ? nullptr : &v[(size_t) jmin(th, (int) v.size() - 1)]; }
};
struct Tpl { float w = 0, h = 0; std::vector<Node> n; };
struct Layouts { std::map<String, Tpl> t; var geo, tok; StringArray tokNames;
    static std::vector<uint32> cols(const var& v) { std::vector<uint32> o; if (v.isArray()) for (auto& x : *v.getArray()) o.push_back((uint32) (int64) x); else if (! v.isVoid()) o.push_back((uint32) (int64) v); return o; }
    static Node::Grad grad(const var& v) { Node::Grad g; g.ang = (float) v["a"]; for (auto& s : *v["s"].getArray()) g.st.push_back({ (float) s[0], (uint32) (int64) s[1] }); return g; }
    static std::vector<std::array<uint32, 3>> sts(const var& v) { std::vector<std::array<uint32, 3>> o; if (v.isArray()) for (auto& x : *v.getArray()) o.push_back({ (uint32) (int64) x[0], (uint32) (int64) x[1], (uint32) (int64) x[2] }); return o; }
    Layouts() { const var root = Model::get().root; geo = root["geo"]; tok = root["tokens"]["tok"]; for (auto& p : root["tpl"].getDynamicObject()->getProperties()) { Tpl tp; tp.w = (float) p.value["w"]; tp.h = (float) p.value["h"];
            for (auto& o : *p.value["n"].getArray()) { Node n; n.r = { (float) o["x"], (float) o["y"], (float) o["w"], (float) o["h"] }; n.cls = o["c"].toString(); n.tag = o["tag"].toString(); n.id = o["id"].toString(); n.pid = o["pid"].toString(); n.tip = o["tip"].toString(); n.cnt = o["cnt"].toString(); n.bw = (float) o["bw"]; n.rad = (float) o["rad"]; if (! o["op"].isVoid()) n.op = (float) o["op"];
                if (! o["t"].isVoid()) { n.hasText = true; n.text = o["t"].toString(); n.tr = { (float) o["tr"][0], (float) o["tr"][1], (float) o["tr"][2], (float) o["tr"][3] }; n.al = (int) o["al"]; n.fs = (float) o["f"][0]; n.fw = (int) o["f"][1]; n.ls = (float) o["f"][2]; n.mono = (int) o["f"][3] != 0; n.ital = (int) o["f"][4] != 0; }
                n.bg = cols(o["bg"]); n.bd = cols(o["bd"]); n.tx = cols(o["tx"]); n.kc = cols(o["kc"]); const var g = o["gr"]; if (g.isArray()) for (auto& x : *g.getArray()) n.gr.push_back(x.isObject() ? grad(x) : Node::Grad()); else if (g.isObject()) n.gr.push_back(grad(g));
                n.off = sts(o["off"]); n.on = sts(o["on"]); n.cur = sts(o["cur"]); n.oc = sts(o["oc"]); tp.n.push_back(std::move(n)); }
            t[p.name.toString()] = std::move(tp); } }
    static Layouts& get() { static Layouts l; return l; }
    Rectangle<float> rect(const char* k) const { const var v = geo[k]; return { (float) v[0], (float) v[1], (float) v[2], (float) v[3] }; }
    Colour token(const char* name, int th) const { const var a = tok[name]; return Colour((uint32) (int64) a[jmin(th, a.size() - 1)]); }
};
inline Colour C(uint32 v) { return Colour(v); }

// icons that the two fonts do not carry are drawn here, so they look the same on every system
inline bool drawIcon(Graphics& g, juce_wchar ch, Rectangle<float> a) { const float s = jmin(a.getWidth(), a.getHeight()), cx = a.getCentreX(), cy = a.getCentreY(); Path p;
    if (ch == 0x25C4) p.addTriangle(cx + s * .32f, cy - s * .36f, cx + s * .32f, cy + s * .36f, cx - s * .34f, cy); else if (ch == 0x25BA || ch == 0x25B6) p.addTriangle(cx - s * .32f, cy - s * .36f, cx - s * .32f, cy + s * .36f, cx + s * .34f, cy);
    else if (ch == 0x25BE) p.addTriangle(cx - s * .3f, cy - s * .18f, cx + s * .3f, cy - s * .18f, cx, cy + s * .24f); else if (ch == 0x25A0) p.addRectangle(cx - s * .3f, cy - s * .3f, s * .6f, s * .6f);
    else if (ch == 0x2715) { p.addLineSegment({ cx - s * .28f, cy - s * .28f, cx + s * .28f, cy + s * .28f }, s * .13f); p.addLineSegment({ cx - s * .28f, cy + s * .28f, cx + s * .28f, cy - s * .28f }, s * .13f); }
    else if (ch == 0x23FB) { Path arc; arc.addCentredArc(cx, cy + s * .04f, s * .3f, s * .3f, 0, 0.6f, 5.68f, true); g.strokePath(arc, PathStrokeType(s * .12f, PathStrokeType::curved, PathStrokeType::rounded)); p.addLineSegment({ cx, cy - s * .4f, cx, cy }, s * .12f); }
    else if (ch == 0x29C9) { g.drawRect(Rectangle<float>(cx - s * .32f, cy - s * .12f, s * .44f, s * .44f), s * .1f); g.drawRect(Rectangle<float>(cx - s * .1f, cy - s * .34f, s * .44f, s * .44f), s * .1f); return true; }
    else if (ch == 0x22EF) { for (int i = -1; i <= 1; ++i) p.addEllipse(cx + i * s * .3f - s * .08f, cy - s * .08f, s * .16f, s * .16f); }
    else if (ch == 0x2212) p.addRectangle(cx - s * .28f, cy - s * .06f, s * .56f, s * .12f);
    else if (ch == 0x2726) p.addStar({ cx, cy }, 4, s * .14f, s * .4f);
    else return false; g.fillPath(p); return true; }
inline bool isIcon(juce_wchar c) { return c == 0x25C4 || c == 0x25BA || c == 0x25B6 || c == 0x25BE || c == 0x25A0 || c == 0x2715 || c == 0x23FB || c == 0x29C9 || c == 0x22EF || c == 0x2212 || c == 0x2726; }
inline void drawTextIcons(Graphics& g, const Font& f, String t, Rectangle<float> a, Justification j) { g.setFont(f); t = t.trim(); if (t.isEmpty()) return;
    const juce_wchar c0 = t[0]; if (! isIcon(c0)) { g.drawText(t, a, j, false); return; } const String rest = t.substring(1).trim(); const float ih = f.getHeight() * 0.62f, tw = rest.isEmpty() ? 0.0f : Fonts::width(f, rest) + ih * 0.5f, total = ih + tw; float x = j.testFlags(Justification::horizontallyCentred) ? a.getCentreX() - total / 2 : j.testFlags(Justification::right) ? a.getRight() - total : a.getX();
    drawIcon(g, c0, { x, a.getCentreY() - ih / 2, ih, ih }); if (rest.isNotEmpty()) g.drawText(rest, Rectangle<float>(x + ih * 1.5f, a.getY(), tw + 4, a.getHeight()), Justification::centredLeft, false); }

inline void paintNode(Graphics& g, const Node& n, int th, const std::array<uint32, 3>* st = nullptr, const String* txt = nullptr, bool noBox = false) {
    const auto r = n.r; if (! noBox) { const uint32 bg = st ? (*st)[0] : Node::pick(n.bg, th), bd = st ? (*st)[1] : Node::pick(n.bd, th); const Node::Grad* gr = (st || n.gr.empty()) ? nullptr : &n.gr[(size_t) (n.gr.size() == 1 ? 0 : jmin(th, (int) n.gr.size() - 1))];
        if (gr && gr->st.size() > 1) { const bool hz = std::abs(gr->ang - 90) < 1; ColourGradient cg(C(gr->st.front().second), r.getX(), r.getY(), C(gr->st.back().second), hz ? r.getRight() : r.getX(), hz ? r.getY() : r.getBottom(), false); for (size_t i = 1; i + 1 < gr->st.size(); ++i) cg.addColour(jlimit(0.0, 1.0, (double) gr->st[i].first), C(gr->st[i].second)); g.setGradientFill(cg); g.fillRoundedRectangle(r, n.rad); }
        else if (bg >> 24) { g.setColour(C(bg).withMultipliedAlpha(n.op)); g.fillRoundedRectangle(r, n.rad); }
        if (n.bw > 0 && (bd >> 24)) { g.setColour(C(bd).withMultipliedAlpha(n.op)); g.drawRoundedRectangle(r.reduced(n.bw / 2), jmax(0.0f, n.rad - n.bw / 2), n.bw); } }
    const String& t = txt ? *txt : n.text; if ((n.hasText || txt) && t.isNotEmpty()) { g.setColour(C(st ? (*st)[2] : Node::pick(n.tx, th)).withMultipliedAlpha(n.op)); const Font f = Fonts::font(n.fs, n.fw, n.mono, n.ital, n.ls); const float ty = n.hasText ? n.tr.getY() : r.getY(), thh = n.hasText ? n.tr.getHeight() : r.getHeight();
        if (n.al == 1 || ! n.hasText) drawTextIcons(g, f, t, { r.getX(), ty, r.getWidth(), thh }, Justification::centred); else if (n.al == 2) drawTextIcons(g, f, t, { r.getX(), ty, r.getWidth(), thh }, Justification::centredRight); else drawTextIcons(g, f, t, { n.tr.getX(), ty, jmax(n.tr.getWidth() + 2, r.getRight() - n.tr.getX() - 2), thh }, Justification::centredLeft); } }

inline void scopeBg(Graphics& g, float w, float h) { g.setColour(Colour(0xff040908)); g.fillRect(0.0f, 0.0f, w, h); g.setColour(Colour(0x332e685c)); for (float x = 0.5f; x < w; x += 22) g.fillRect(x, 0.0f, 1.0f, h); for (float y = 0.5f; y < h; y += 22) g.fillRect(0.0f, y, w, 1.0f); }
inline void glow(Graphics& g, const Path& p, Colour c, float lw) { g.setColour(c.withAlpha(0.16f)); g.strokePath(p, PathStrokeType(lw + 5, PathStrokeType::curved, PathStrokeType::rounded)); g.setColour(c.withAlpha(0.3f)); g.strokePath(p, PathStrokeType(lw + 2.2f, PathStrokeType::curved, PathStrokeType::rounded)); g.setColour(c); g.strokePath(p, PathStrokeType(lw, PathStrokeType::curved, PathStrokeType::rounded)); }
inline void lab(Graphics& g, const String& t, float x, float y, Colour c, float sz = 9.5f) { g.setColour(c); g.setFont(Fonts::font(sz, 800)); g.drawText(t, Rectangle<float>(x, y - sz, 400, sz * 1.3f), Justification::centredLeft, false); }
inline void num(Graphics& g, const String& t, float x, float y, Colour c) { g.setColour(c); g.setFont(Fonts::font(7.5f, 600, true)); g.drawText(t, Rectangle<float>(x, y - 7.5f, 100, 10), Justification::centredLeft, false); }
inline float MY(float db, float H) { return 4 + (1 - (jlimit(-60.0f, 6.0f, db) + 60) / 66) * (H - 8); }
inline void drawMeter(Graphics& g, float x, float w, float H, float lvl, float hold) { g.setColour(Colours::black); g.fillRect(x, 2.0f, w, H - 4); const float y = MY(lvl, H), y12 = MY(-12, H), y0 = MY(0, H), b = H - 4;
    if (lvl > -60) { g.setColour(Colour(0xff6CC9F5)); g.fillRect(x, jmax(y, y12), w, b - jmax(y, y12)); if (y < y12) { g.setColour(Colour(0xffA43DFF)); g.fillRect(x, jmax(y, y0), w, y12 - jmax(y, y0)); } if (y < y0) { g.setColour(Colour(0xffFF1383)); g.fillRect(x, y, w, y0 - y); } }
    g.setColour(Colour(0x99000000)); for (float yy = 3; yy < H - 2; yy += 3) g.fillRect(x, yy, w, 1.0f); if (hold > -60) { g.setColour(Colour(hold >= 0 ? 0xffFF1383 : hold > -12 ? 0xffA43DFF : 0xff6CC9F5)); g.fillRect(x, MY(hold, H) - 1, w, 1.5f); } }
inline void meterScale(Graphics& g, float x, float H, std::initializer_list<int> list) { for (int d : list) { const float y = MY((float) d, H); const Colour c(d >= 0 ? 0xffFF7BB1 : d >= -12 ? 0xffCD92FE : 0xff6CC9F5); num(g, String(d), x + 3, y + 3, c); g.fillRect(x, y - .5f, 2.0f, 1.0f); } }

class Surface;
struct Wg : Component { Surface& s; Node n; String tip; Param* p = nullptr; Wg(Surface& su, const Node& nd); void mouseEnter(const MouseEvent&) override; void mouseExit(const MouseEvent&) override; bool learnClick(); virtual void place() { setBounds(n.r.getSmallestIntegerContainer()); }
    Rectangle<float> local() const { return n.r - getPosition().toFloat(); } Node ln() const { Node c = n; c.r = local(); c.tr = n.tr - getPosition().toFloat(); return c; } int th() const; void paintOverChildren(Graphics& g) override; virtual void tick() {} };

struct Settings { String theme = "purr"; bool light = false, tips = true; String disp = "clock", dtext, picFile; int upd = 1; bool video = false; };

// A surface shows template nodes: static ones are painted once, live ones become small components.
class Surface : public Component {
public:
    Engine& e; Settings& set; Param* lastParam = nullptr; std::vector<Node> statics; OwnedArray<Wg> ws; std::function<void(Wg*, bool)> onTip; std::function<void()> rebuildAll;
    struct Bg : Component { Surface& s; Bg(Surface& su) : s(su) { setInterceptsMouseClicks(false, false); setBufferedToImage(true); } void paint(Graphics& g) override { const int t = s.th(); s.paintUnder(g); for (auto& n : s.statics) paintNode(g, n, t); s.paintExtra(g); } } bg { *this };
    Surface(Engine& en, Settings& st) : e(en), set(st) { addAndMakeVisible(bg); }
    int th() const { const var ths = Model::m("themes"); int ti = 0; for (int i = 0; i < ths.size(); ++i) if (ths[i][0].toString() == set.theme) ti = i; return ti * 2 + (set.light ? 1 : 0); }
    Colour tok(const char* k) const { return Layouts::get().token(k, th()); }
    virtual void paintExtra(Graphics&) {}
    virtual void paintUnder(Graphics&) {}
    void clearAll() { ws.clear(); statics.clear(); }
    void resized() override { bg.setBounds(getLocalBounds()); }
    template <class T, class... A> T* addW(A&&... a) { auto* w = new T(*this, std::forward<A>(a)...); ws.add(w); addAndMakeVisible(w); w->place(); return w; }
    struct Ctx { String from, to; Strip* strip = nullptr; Host* host = nullptr; float ox = 0, oy = 0, sx = 1; std::function<void(Node&)> adjust; };
    void addTpl(const String& name, const Ctx& c);
    virtual bool claim(Node&, const Ctx&) { return false; }
    void tickAll() { for (auto* w : ws) w->tick(); }
};
inline Wg::Wg(Surface& su, const Node& nd) : s(su), n(nd), tip(nd.tip) {}
inline int Wg::th() const { return s.th(); }
inline void Wg::mouseEnter(const MouseEvent&) { if (s.onTip && tip.isNotEmpty()) s.onTip(this, true); }
inline void Wg::mouseExit(const MouseEvent&) { if (s.onTip) s.onTip(this, false); }
inline bool Wg::learnClick() { if (! s.e.learn || ! p) return false; s.e.learnTgt = p; s.e.info("MIDI LEARN", "MOVE A CONTROL", p->label); repaint(); return true; }
inline void Wg::paintOverChildren(Graphics& g) { if (p && s.e.learn) { bool mapped = false; for (auto& kv : s.e.midiMap) if (kv.second == p->id) mapped = true; if (s.e.learnTgt == p || mapped) { g.setColour(Colour(s.e.learnTgt == p ? 0xffFFD100 : 0xff02EBBA)); g.drawRect(getLocalBounds().toFloat(), 1.5f); } } }

struct WParam : Wg { float last = -1e9f; WParam(Surface& su, const Node& nd, Param* pp) : Wg(su, nd) { p = pp; }
    void tick() override { const float v = p->get(); if (v != last) { last = v; repaint(); } }
    float dn = 0; Point<float> d0;
    void begin(const MouseEvent& ev) { d0 = ev.position; dn = p->norm(); s.e.touch(p); }
    void drag(const MouseEvent& ev, bool horiz, float range) { const float d = horiz ? ev.position.x - d0.x : d0.y - ev.position.y; p->setNorm(dn + d / (range * (ev.mods.isShiftDown() ? 4.0f : 1.0f))); s.e.touch(p); }
    void mouseDoubleClick(const MouseEvent&) override { if (! s.e.learn) { p->set(p->def); s.e.touch(p); } }
    void mouseWheelMove(const MouseEvent& ev, const MouseWheelDetails& w) override { if (std::abs(w.deltaY) < 1e-4f) return; p->setNorm(p->norm() + (w.deltaY > 0 ? 1.0f : -1.0f) * (ev.mods.isShiftDown() ? 0.005f : 0.02f)); s.e.touch(p); } };

struct WKnob : WParam { using WParam::WParam;
    void mouseDown(const MouseEvent& ev) override { if (learnClick() || ev.mods.isPopupMenu()) return; begin(ev); }
    void mouseDrag(const MouseEvent& ev) override { if (! s.e.learn) drag(ev, false, 150); }
    void paint(Graphics& g) override { const auto r = local(); const float cx = r.getCentreX(), cy = r.getCentreY(), R = r.getWidth() / 2 - 1.6f, nv = p->norm(); const bool bi = p->mn < 0 && p->mx > 0 && ! p->log; const float a0 = MathConstants<float>::pi * 1.25f, sw = MathConstants<float>::pi * 1.5f;
        Path tr; tr.addCentredArc(cx, cy, R, R, 0, a0, a0 + sw, true); g.setColour(s.tok("trk")); g.strokePath(tr, PathStrokeType(2.6f));
        const float va = bi ? jmin(nv, 0.5f) : 0.0f, vb = bi ? jmax(nv, 0.5f) : nv; if (vb - va > 0.004f) { Path v; v.addCentredArc(cx, cy, R, R, 0, a0 + sw * va, a0 + sw * vb, true); g.setColour(C(Node::pick(n.kc, th()))); g.strokePath(v, PathStrokeType(2.6f)); }
        const float cr = r.getWidth() / 2 - 5; ColourGradient cg(Colour(0xff565a66), cx - cr * .3f, cy - cr * .44f, Colour(0xff0d0e11), cx + cr, cy + cr, true); cg.addColour(0.55, Colour(0xff23252c)); g.setColour(Colour(0xcc000000)); g.fillEllipse(cx - cr, cy - cr + 1.5f, cr * 2, cr * 2); g.setGradientFill(cg); g.fillEllipse(cx - cr, cy - cr, cr * 2, cr * 2); g.setColour(Colours::black); g.drawEllipse(cx - cr, cy - cr, cr * 2, cr * 2, 1);
        const float ang = a0 + sw * nv; g.setColour(Colours::white); Path ptr; ptr.addRoundedRectangle(-1, -cr + 1.5f, 2, cr * .55f, 1); g.fillPath(ptr, AffineTransform::rotation(ang).translated(cx, cy)); } };

struct WFader : WParam { Rectangle<float> cap; WFader(Surface& su, const Node& nd, Param* pp, Rectangle<float> c) : WParam(su, nd, pp), cap(c) {}
    void mouseDown(const MouseEvent& ev) override { if (learnClick()) return; begin(ev); }
    void mouseDrag(const MouseEvent& ev) override { if (! s.e.learn) drag(ev, false, n.r.getHeight() - cap.getHeight()); }
    void paint(Graphics& g) override { const auto r = local(); const float cx = cap.getCentreX() - n.r.getX(), H = r.getHeight(), ch = cap.getHeight(), cw = cap.getWidth(); g.setColour(Colours::black); g.fillRoundedRectangle(cx - 2, 6, 4, H - 12, 2); g.setColour(Colour(0x1cffffff)); g.drawRoundedRectangle(cx - 2, 6, 4, H - 12, 2, 1);
        const float y = (1 - p->norm()) * (H - ch), x = cx - cw / 2; g.setColour(Colour(0xaa000000)); g.fillRoundedRectangle(x, y + 3, cw, ch, 2); ColourGradient cg(Colour(0xff484c58), x, y, Colour(0xff0e0f12), x, y + ch, false); cg.addColour(0.45, Colour(0xff262830)); cg.addColour(0.55, Colour(0xff1b1d23)); g.setGradientFill(cg); g.fillRoundedRectangle(x, y, cw, ch, 2); g.setColour(Colours::white); g.fillRect(x + 1, y + ch * .46f, cw - 2, ch * .08f); g.setColour(Colours::black); g.drawRoundedRectangle(x, y, cw, ch, 2, 1); } };

struct WHSl : WParam { Rectangle<float> thumb; WHSl(Surface& su, const Node& nd, Param* pp, Rectangle<float> t) : WParam(su, nd, pp), thumb(t) {}
    void mouseDown(const MouseEvent& ev) override { if (learnClick()) return; begin(ev); }
    void mouseDrag(const MouseEvent& ev) override { if (! s.e.learn) drag(ev, true, n.r.getWidth()); }
    void paint(Graphics& g) override { const auto r = local(); const bool small = thumb.getWidth() < 10; const float ty = small ? 6.0f : 7.0f, thh = small ? 2.0f : 4.0f; g.setColour(Colours::black); g.fillRoundedRectangle(r.getX(), ty, r.getWidth(), thh, thh / 2); if (! small) { g.setColour(Colour(0xff3a3c44)); g.drawRoundedRectangle(r.getX(), ty, r.getWidth(), thh, 2, 1); }
        if (small) { g.setFont(Fonts::font(8, 700, true)); const char* lcr[3] = { "L", "C", "R" }; for (int k = 0; k < 3; ++k) { const float lx = k == 0 ? 0.0f : k == 1 ? r.getWidth() / 2 - 4.5f : r.getWidth() - 9; g.setColour(s.tok("panel2")); g.fillRect(lx, 2.0f, 9.0f, 10.0f); g.setColour(s.tok("dim")); g.drawText(lcr[k], Rectangle<float>(lx, 2, 9, 10), Justification::centred, false); } }
        const float tw = thumb.getWidth(), thH = thumb.getHeight(), x = jlimit(0.0f, r.getWidth() - tw, p->norm() * r.getWidth() - tw / 2), y = 1; ColourGradient cg(small ? Colour(0xff484c58) : Colour(0xfff6f7fa), x, y, small ? Colour(0xff1b1d23) : Colour(0xff8b8e98), x + tw, y, false); g.setGradientFill(cg); g.fillRoundedRectangle(x, y, tw, thH, small ? 1.0f : 3.0f); g.setColour(small ? Colours::white : Colour(0xff22242a)); g.fillRect(x + tw * .42f, y + 1, tw * .16f, thH - 2); if (small) { g.setColour(Colours::black); g.drawRoundedRectangle(x, y, tw, thH, 1, 1); } } };

struct WBtn : Wg { std::function<void()> click; std::function<bool()> isOn, isCur; std::function<String()> text; bool lastOn = false, lastCur = false; String lastT; bool down = false; std::function<void(const MouseEvent&)> rclick;
    WBtn(Surface& su, const Node& nd, Param* pp = nullptr) : Wg(su, nd) { p = pp; if (p) { isOn = [this] { return p->get() > 0.5f; }; click = [this] { p->set(p->get() > 0.5f ? 0.0f : 1.0f); s.e.touch(p); }; } }
    void tick() override { const bool o = isOn && isOn(), c = isCur && isCur(); const String t = text ? text() : String(); if (o != lastOn || c != lastCur || t != lastT) { lastOn = o; lastCur = c; lastT = t; repaint(); } }
    void mouseDown(const MouseEvent& ev) override { if (learnClick()) return; if (ev.mods.isPopupMenu()) { auto f = rclick; if (f) f(ev); return; } down = true; repaint(); }
    void mouseUp(const MouseEvent& ev) override { if (! down) return; down = false; repaint(); auto f = click; if (contains(ev.getPosition()) && f) f(); }
    void paint(Graphics& g) override { Node l = ln(); if (l.hasText && std::abs(l.tr.getCentreX() - l.r.getCentreX()) < 1.5f) l.al = 1;   /* words that sit in the middle on the page: centred, not pushed to the right edge */ const bool o = isOn && isOn(), c = isCur && isCur(); const std::array<uint32, 3>* st = (o && c && ! n.oc.empty()) ? n.st(n.oc, th()) : o ? n.st(n.on, th()) : c ? n.st(n.cur, th()) : n.st(n.off, th()); String t = text ? text() : n.text; paintNode(g, l, th(), st, &t); if (down) { g.setColour(Colour(0x22ffffff)); g.fillRoundedRectangle(l.r, l.rad); } } };

struct WSel : Wg { std::function<String()> text; std::function<void(WSel&)> open; String lastT; WSel(Surface& su, const Node& nd) : Wg(su, nd) {}
    void tick() override { const String t = text ? text() : String(); if (t != lastT) { lastT = t; repaint(); } }
    void mouseDown(const MouseEvent&) override { auto f = open; if (! s.e.learn && f) f(*this); }
    void paint(Graphics& g) override { Node l = ln(); String t = text ? text() : n.text; const Font f = Fonts::font(n.fs, n.fw, n.mono, false, n.ls); const float pad = 7, aw = 14; const String none; paintNode(g, l, th(), nullptr, &none, false); g.setColour(C(Node::pick(n.tx, th()))); g.setFont(f); const auto ta = l.r.withTrimmedLeft(pad).withTrimmedRight(aw); String shown = t; while (shown.length() > 3 && Fonts::width(f, shown) > ta.getWidth()) shown = shown.dropLastCharacters(2); if (shown != t) shown = shown.trimEnd() + String::fromUTF8("\xe2\x80\xa6"); g.drawText(shown, ta, Justification::centredLeft, false); g.setColour(s.tok("a1")); drawIcon(g, 0x25BE, { l.r.getRight() - aw, l.r.getCentreY() - 5, 10, 10 }); } };

struct WText : Wg { std::function<String()> text; String lastT; std::function<void()> dbl, click; std::function<Colour()> colour; WText(Surface& su, const Node& nd) : Wg(su, nd) { setInterceptsMouseClicks(false, false); }
    void place() override { if (n.hasText && n.al == 2) n.r = n.r.withLeft(n.r.getX() - 170); else if (n.tag == "em") n.r = n.r.expanded(10, 0); Wg::place(); }
    void tick() override { const String t = text ? text() : String(); if (t != lastT) { lastT = t; repaint(); } }
    void mouseDoubleClick(const MouseEvent&) override { auto f = dbl; if (f) f(); } void mouseDown(const MouseEvent&) override { auto f = click; if (f) f(); }
    void paint(Graphics& g) override { Node l = ln(); String t = text ? text() : n.text; if (colour) { l.tx = { colour().getARGB() }; } l.al = n.hasText ? n.al : 1; if (! n.hasText) { l.hasText = false; } const Font f = Fonts::font(n.fs, n.fw, n.mono, false, n.ls); while (t.length() > 2 && Fonts::width(f, t) > l.r.getWidth() + 6 && n.al == 1) t = t.dropLastCharacters(1); paintNode(g, l, th(), nullptr, &t); } };

struct WCanvas : Wg { std::function<void(Graphics&, Rectangle<float>)> draw; std::function<void(const MouseEvent&, int)> mouse; WCanvas(Surface& su, const Node& nd) : Wg(su, nd) {}
    void tick() override { repaint(); } void paint(Graphics& g) override { if (draw) draw(g, local()); }
    void go(const MouseEvent& ev, int k) { auto f = mouse; if (f) f(ev, k); } void mouseDown(const MouseEvent& ev) override { go(ev, 0); } void mouseDrag(const MouseEvent& ev) override { go(ev, 1); } void mouseUp(const MouseEvent& ev) override { go(ev, 2); } void mouseDoubleClick(const MouseEvent& ev) override { go(ev, 3); } };

inline void Surface::addTpl(const String& name, const Ctx& c) { auto& L = Layouts::get(); auto it = L.t.find(name); if (it == L.t.end()) return; auto& nodes = it->second.n;
    for (size_t i = 0; i < nodes.size(); ++i) { Node n = nodes[i]; n.r = Rectangle<float>(n.r.getX() * c.sx + c.ox, n.r.getY() + c.oy, n.r.getWidth() * (n.r.getWidth() > 60 ? c.sx : 1.0f), n.r.getHeight()); if (c.sx != 1 && nodes[i].r.getWidth() <= 60) n.r.setX(c.ox + (nodes[i].r.getCentreX() * c.sx) - n.r.getWidth() / 2); n.tr = Rectangle<float>(n.r.getX() + (nodes[i].tr.getX() - nodes[i].r.getX()), nodes[i].tr.getY() + c.oy, nodes[i].tr.getWidth(), nodes[i].tr.getHeight());
        if (c.from.isNotEmpty() && n.pid.startsWith(c.from)) n.pid = c.to + n.pid.substring(c.from.length()); if (c.adjust) c.adjust(n);
        Param* p = n.pid.isNotEmpty() ? e.P(n.pid) : nullptr;
        if (n.is("kn") && p) { addW<WKnob>(n, p); lastParam = p; ++i; continue; }
        if (n.is("fd") && p) { Rectangle<float> cap(n.r.getX() + 7, n.r.getY(), 22, 30); if (i + 1 < nodes.size() && nodes[i + 1].tag == "b") { const auto& b = nodes[i + 1].r; cap = { n.r.getX() + (b.getX() - nodes[i].r.getX()), n.r.getY(), b.getWidth(), b.getHeight() }; ++i; } addW<WFader>(n, p, cap); lastParam = p; continue; }
        if (n.is("hsl") && p) { Rectangle<float> t(0, 0, 12, 16); if (i + 1 < nodes.size() && nodes[i + 1].tag == "b") { t = nodes[i + 1].r; ++i; } while (i + 1 < nodes.size() && (nodes[i + 1].is("pl") || (nodes[i + 1].tag == "span" && nodes[i + 1].text.length() == 1 && String("LCR").contains(nodes[i + 1].text)))) ++i; addW<WHSl>(n, p, t); lastParam = p; continue; }
        if (claim(n, c)) continue;
        if ((n.is("sb") || n.is("hb")) && p) { addW<WBtn>(n, p); continue; }
        if (n.tag == "canvas" || n.tag == "input") continue;
        statics.push_back(n); }
    bg.repaint(); }
}
