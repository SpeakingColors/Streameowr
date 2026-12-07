// Streameowr native sound engine: the effects. Realtime safe: nothing here allocates or locks while processing.
#pragma once
#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include <cmath>
#include <memory>
#include <vector>
namespace smw {
using juce::String;
inline float db2lin(float d) noexcept { return std::pow(10.0f, d / 20.0f); }
inline float lin2db(float l) noexcept { return l > 1e-6f ? 20.0f * std::log10(l) : -120.0f; }
inline float clampf(float v, float a, float b) noexcept { return v < a ? a : v > b ? b : v; }

struct Param {
    String id, label, unit, own;
    float mn = 0, mx = 1, def = 0;
    bool log = false, tog = false, trig = false;
    int fmtKind = 0;   // 0 plain, 1 fader dB, 2 pan, 3 percent of 0..1
    std::atomic<float> v { 0 };
    float get() const noexcept { return v.load(std::memory_order_relaxed); }
    void set(float x) noexcept { x = clampf(x, mn, mx); if (tog) x = x >= 0.5f ? 1.0f : 0.0f; v.store(x, std::memory_order_relaxed); }
    float norm() const noexcept { const float x = get(); return log ? std::log(x / mn) / std::log(mx / mn) : (x - mn) / (mx - mn); }
    float fromNorm(float n) const noexcept { n = clampf(n, 0, 1); return log ? mn * std::pow(mx / mn, n) : mn + n * (mx - mn); }
    void setNorm(float n) noexcept { set(fromNorm(n)); }
    static float fad2db(float n) noexcept { return n <= 0 ? -200.0f : n >= 0.75f ? (n - 0.75f) / 0.25f * 10.0f : -60.0f * std::pow(1.0f - n / 0.75f, 1.5f); }
    static float fad2lin(float n) noexcept { return n <= 0 ? 0.0f : db2lin(fad2db(n)) * std::min(1.0f, n / 0.03f); }
    String text() const { return text(get()); }
    String text(float x) const {
        if (fmtKind == 1) { const float d = fad2db(x); return d < -150 ? String("-inf dB") : String(d > 0 ? "+" : "") + String(d, 1) + " dB"; }
        if (fmtKind == 2) return std::abs(x) < 0.5f ? String("CENTRE") : String(x < 0 ? "L " : "R ") + String((int) std::lround(std::abs(x)));
        if (fmtKind == 3) return String(x * 100.0f, 1) + " %";
        if (tog) return x > 0.5f ? "ON" : "OFF";
        const float a = std::abs(x);
        String s = a >= 1000 ? String(x / 1000.0f, 2).trimCharactersAtEnd("0").trimCharactersAtEnd(".") + " k" : a >= 100 ? String((int) std::lround(x)) : a >= 10 ? String(x, 1) : String(x, 2);
        return String(unit == "dB" && x > 0 ? "+" : "") + s + (unit.isNotEmpty() ? (a >= 1000 ? unit : " " + unit) : String());
    }
};

struct Sm { float c = 0, t = 0, k = 0.002f; void snap(float x) noexcept { c = t = x; } inline float next() noexcept { c += (t - c) * k; return c; } };

struct BQ {
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1[2] {}, z2[2] {};
    void reset() noexcept { z1[0] = z1[1] = z2[0] = z2[1] = 0; }
    enum Type { LP, HP, Peak, LoShelf, HiShelf, AP };
    void set(Type t, float f, float q, float gdb, float sr) noexcept {
        f = clampf(f, 10.0f, sr * 0.47f); q = std::max(0.05f, q);
        const float w = 6.2831853f * f / sr, cs = std::cos(w), sn = std::sin(w), A = std::pow(10.0f, gdb / 40.0f);
        float al = sn / (2 * q), B0, B1, B2, A0, A1, A2;
        if (t == LP) { B0 = (1 - cs) / 2; B1 = 1 - cs; B2 = B0; A0 = 1 + al; A1 = -2 * cs; A2 = 1 - al; }
        else if (t == HP) { B0 = (1 + cs) / 2; B1 = -(1 + cs); B2 = B0; A0 = 1 + al; A1 = -2 * cs; A2 = 1 - al; }
        else if (t == AP) { B0 = 1 - al; B1 = -2 * cs; B2 = 1 + al; A0 = 1 + al; A1 = -2 * cs; A2 = 1 - al; }
        else if (t == Peak) { B0 = 1 + al * A; B1 = -2 * cs; B2 = 1 - al * A; A0 = 1 + al / A; A1 = -2 * cs; A2 = 1 - al / A; }
        else { al = sn / 2 * 1.41421356f; const float s2 = 2 * std::sqrt(A) * al;
            if (t == LoShelf) { B0 = A * ((A + 1) - (A - 1) * cs + s2); B1 = 2 * A * ((A - 1) - (A + 1) * cs); B2 = A * ((A + 1) - (A - 1) * cs - s2); A0 = (A + 1) + (A - 1) * cs + s2; A1 = -2 * ((A - 1) + (A + 1) * cs); A2 = (A + 1) + (A - 1) * cs - s2; }
            else { B0 = A * ((A + 1) + (A - 1) * cs + s2); B1 = -2 * A * ((A - 1) + (A + 1) * cs); B2 = A * ((A + 1) + (A - 1) * cs - s2); A0 = (A + 1) - (A - 1) * cs + s2; A1 = 2 * ((A - 1) - (A + 1) * cs); A2 = (A + 1) - (A - 1) * cs - s2; } }
        b0 = B0 / A0; b1 = B1 / A0; b2 = B2 / A0; a1 = A1 / A0; a2 = A2 / A0;
    }
    inline float tick(float x, int c) noexcept { const float y = b0 * x + z1[c]; z1[c] = b1 * x - a1 * y + z2[c]; z2[c] = b2 * x - a2 * y; return y; }
    // magnitude in dB at frequency f, for the curve displays
    float magDb(float f, float sr) const noexcept { const float w = 6.2831853f * f / sr; const std::complex<float> z = std::polar(1.0f, -w), z2c = z * z; return 20.0f * std::log10(std::max(1e-6f, std::abs((b0 + b1 * z + b2 * z2c) / (1.0f + a1 * z + a2 * z2c)))); }
};

// Feed-forward compressor gain computer with soft knee. Returns the gain to apply and keeps the reduction for the display.
struct Dyn {
    float thr = -20, ratio = 4, knee = 6, att = 0.005f, rel = 0.1f, env = 0, sr = 48000;
    void reset() noexcept { env = 0; }
    inline float gainFor(float level) noexcept {
        const float db = lin2db(level), over = db - thr; float red = 0;
        if (knee > 0 && over > -knee / 2 && over < knee / 2) { const float x = over + knee / 2; red = (1 - 1 / ratio) * x * x / (2 * knee); }
        else if (over >= knee / 2) red = (1 - 1 / ratio) * over;
        const float c = red > env ? 1.0f - std::exp(-1.0f / (std::max(0.0001f, att) * sr)) : 1.0f - std::exp(-1.0f / (std::max(0.001f, rel) * sr));
        env += (red - env) * c; return db2lin(-env);
    }
};

struct DelayLine {
    std::vector<float> b; int w = 0, n = 1;
    void size(int len) { n = std::max(4, len); b.assign((size_t) n, 0.0f); w = 0; }
    void clear() noexcept { std::fill(b.begin(), b.end(), 0.0f); }
    inline void push(float x) noexcept { b[(size_t) w] = x; if (++w >= n) w = 0; }
    inline float read(float d) const noexcept { d = clampf(d, 1.0f, (float) n - 3.0f); float p = (float) w - d; if (p < 0) p += (float) n; if (p >= (float) n) p -= (float) n; const int i = std::min((int) p, n - 1);   /* p can round up to exactly n */ const float f = p - (float) i; const int j = i + 1 >= n ? 0 : i + 1; return b[(size_t) i] + (b[(size_t) j] - b[(size_t) i]) * f; }
};

struct Shifter {   // two crossfaded moving delay taps, the same method the page uses
    DelayLine d; float ph = 0, sr = 48000, D = 0.0005f; bool up = false; Sm sD;
    void prepare(float s) { sr = s; d.size((int) (s * 0.3f)); ph = 0; sD.snap(0.0005f); }
    void reset() noexcept { d.clear(); }
    void semi(float st) noexcept { const float r = std::pow(2.0f, st / 12.0f); sD.t = std::abs(1 - r) * 0.1f + 0.0005f; up = r > 1; }
    inline float tick(float x) noexcept {
        d.push(x); const float Dn = sD.next(); ph += 1.0f / (0.1f * sr); if (ph >= 1) ph -= 1; float y = 0;
        for (int v = 0; v < 2; ++v) { float p = ph + 0.5f * (float) v; if (p >= 1) p -= 1; const float s = std::sin(3.14159265f * p), del = up ? (Dn + 0.001f - Dn * p) : (0.001f + Dn * p); y += d.read(del * sr) * s * s; }
        return y;
    }
};

struct Fx {
    std::vector<Param*> p; float sr = 48000; std::atomic<float> gr { 0 };
    virtual ~Fx() = default;
    virtual void prepare(float s, int) { sr = s; }
    virtual void reset() {}
    virtual void process(float* L, float* R, int n) = 0;
    float P(int i) const noexcept { return p[(size_t) i]->get(); }
};

struct FxGate : Fx { float env = 0, g = 1;
    void reset() override { env = 0; g = 1; }
    void process(float* L, float* R, int n) override { const float thr = P(0), closed = db2lin(-P(1)), kr = 1.0f - std::exp(-1.0f / (P(2) / 3000.0f * sr)), ka = 1.0f - std::exp(-1.0f / (0.003f * sr)), ke = std::exp(-1.0f / (0.03f * sr)); float want = 1;
        for (int i = 0; i < n; ++i) { const float a = std::max(std::abs(L[i]), std::abs(R[i])); env = a > env ? a : env * ke; want = lin2db(env) > thr ? 1.0f : closed; g += (want - g) * (want > g ? ka : kr); L[i] *= g; R[i] *= g; }
        gr.store(want >= 1 ? 0.0f : -P(1)); } };

struct FxEq : Fx { BQ f[4];
    void reset() override { for (auto& b : f) b.reset(); }
    void upd() noexcept { f[0].set(BQ::LoShelf, P(0), 0.7f, P(5), sr); f[1].set(BQ::Peak, P(1), P(4), P(6), sr); f[2].set(BQ::Peak, P(2), P(9), P(7), sr); f[3].set(BQ::HiShelf, P(3), 0.7f, P(8), sr); }
    void process(float* L, float* R, int n) override { upd(); for (int i = 0; i < n; ++i) { float l = L[i], r = R[i]; for (auto& b : f) { l = b.tick(l, 0); r = b.tick(r, 1); } L[i] = l; R[i] = r; } } };

struct FxDeess : Fx { BQ lp[2], hp[2]; Dyn c;
    void reset() override { for (auto& b : lp) b.reset(); for (auto& b : hp) b.reset(); c.reset(); }
    void process(float* L, float* R, int n) override { for (auto& b : lp) b.set(BQ::LP, P(0), 0.707f, 0, sr); for (auto& b : hp) b.set(BQ::HP, P(0), 0.707f, 0, sr); c.sr = sr; c.thr = P(1); c.ratio = P(2); c.knee = 6; c.att = 0.001f; c.rel = 0.06f;
        for (int i = 0; i < n; ++i) { const float ll = lp[1].tick(lp[0].tick(L[i], 0), 0), lr = lp[1].tick(lp[0].tick(R[i], 1), 1), hl = hp[1].tick(hp[0].tick(L[i], 0), 0), hr = hp[1].tick(hp[0].tick(R[i], 1), 1); const float g = c.gainFor(std::max(std::abs(hl), std::abs(hr))); L[i] = ll + hl * g; R[i] = lr + hr * g; }
        gr.store(-c.env); } };

struct FxComp : Fx { Dyn c; Sm mk, dry, wet;
    void reset() override { c.reset(); }
    void process(float* L, float* R, int n) override { c.sr = sr; c.thr = P(0); c.ratio = P(1); c.att = P(2) / 1000; c.rel = P(3) / 1000; c.knee = P(4); mk.t = db2lin(P(5)); dry.t = P(6) / 100; wet.t = P(7) / 100;
        for (int i = 0; i < n; ++i) { const float g = c.gainFor(std::max(std::abs(L[i]), std::abs(R[i]))) * mk.next(), d = dry.next(), w = wet.next(); L[i] = L[i] * d + L[i] * g * w; R[i] = R[i] * d + R[i] * g * w; }
        gr.store(-c.env); } };

struct FxOtt : Fx { BQ lo[2], m1[2], m2[2], hi[2]; Dyn c[3]; Sm depth, bg[3];
    void reset() override { for (int i = 0; i < 2; ++i) { lo[i].reset(); m1[i].reset(); m2[i].reset(); hi[i].reset(); } for (auto& d : c) d.reset(); }
    void prepare(float s, int b) override { Fx::prepare(s, b); for (int i = 0; i < 2; ++i) { lo[i].set(BQ::LP, 120, 0.707f, 0, s); m1[i].set(BQ::HP, 120, 0.707f, 0, s); m2[i].set(BQ::LP, 2500, 0.707f, 0, s); hi[i].set(BQ::HP, 2500, 0.707f, 0, s); } }
    void process(float* L, float* R, int n) override { depth.t = P(0) / 100; for (int k = 0; k < 3; ++k) { c[k].sr = sr; c[k].thr = -36; c[k].ratio = 8; c[k].knee = 6; c[k].att = 0.004f; c[k].rel = 0.1f * P(1) / 100; bg[k].t = db2lin(10 + P(2 + k)); }
        for (int i = 0; i < n; ++i) { float band[3][2]; const float in[2] = { L[i], R[i] };
            for (int ch = 0; ch < 2; ++ch) { band[0][ch] = lo[1].tick(lo[0].tick(in[ch], ch), ch); band[1][ch] = m2[1].tick(m2[0].tick(m1[1].tick(m1[0].tick(in[ch], ch), ch), ch), ch); band[2][ch] = hi[1].tick(hi[0].tick(in[ch], ch), ch); }
            float wl = 0, wr = 0; for (int k = 0; k < 3; ++k) { const float g = c[k].gainFor(std::max(std::abs(band[k][0]), std::abs(band[k][1]))) * bg[k].next(); wl += band[k][0] * g; wr += band[k][1] * g; }
            const float d = depth.next(); L[i] = in[0] * (1 - d) + wl * d; R[i] = in[1] * (1 - d) + wr * d; }
        gr.store(-std::max(c[0].env, std::max(c[1].env, c[2].env))); } };

struct FxPitch : Fx { Shifter s[2]; Sm dry, wet;
    void prepare(float sr_, int b) override { Fx::prepare(sr_, b); for (auto& x : s) x.prepare(sr_); }
    void reset() override { for (auto& x : s) x.reset(); }
    void process(float* L, float* R, int n) override { for (auto& x : s) x.semi(P(0)); dry.t = P(1) / 100; wet.t = P(2) / 100;
        for (int i = 0; i < n; ++i) { const float d = dry.next(), w = wet.next(); L[i] = L[i] * d + s[0].tick(L[i]) * w; R[i] = R[i] * d + s[1].tick(R[i]) * w; } } };

struct FxRobot : Fx { DelayLine cd[2]; BQ lp; float ph = 0; Sm fb, dry, wet;
    void prepare(float s, int b) override { Fx::prepare(s, b); for (auto& d : cd) d.size((int) (s * 0.05f)); }
    void reset() override { for (auto& d : cd) d.clear(); lp.reset(); }
    void process(float* L, float* R, int n) override { lp.set(BQ::LP, P(2), 0.7f, 0, sr); fb.t = P(1) / 100 * 0.9f; dry.t = P(3) / 100; wet.t = P(4) / 100; const float inc = P(0) / sr, dl = 0.009f * sr;
        for (int i = 0; i < n; ++i) { ph += inc; if (ph >= 1) ph -= 1; const float o = std::sin(6.2831853f * ph), f = fb.next(), d = dry.next(), w = wet.next() * 0.8f; float* io[2] = { L + i, R + i };
            for (int ch = 0; ch < 2; ++ch) { const float ring = *io[ch] * o, dout = cd[ch].read(dl); cd[ch].push(ring + dout * f); *io[ch] = *io[ch] * d + lp.tick(ring + dout, ch) * w; } } } };

struct FxDevil : Fx { Shifter s[2]; BQ lp, ls; Sm dry, wet;
    void prepare(float sr_, int b) override { Fx::prepare(sr_, b); for (auto& x : s) x.prepare(sr_); }
    void reset() override { for (auto& x : s) x.reset(); lp.reset(); ls.reset(); }
    void process(float* L, float* R, int n) override { for (auto& x : s) x.semi(P(0)); const float k = 0.6f + P(1) / 100 * 7, nk = 1.0f / std::tanh(k); lp.set(BQ::LP, P(2), 0.7f, 0, sr); ls.set(BQ::LoShelf, 180, 0.7f, 5, sr); dry.t = P(3) / 100; wet.t = P(4) / 100;
        for (int i = 0; i < n; ++i) { const float d = dry.next(), w = wet.next(); float* io[2] = { L + i, R + i };
            for (int ch = 0; ch < 2; ++ch) { const float x = s[ch].tick(*io[ch]); *io[ch] = *io[ch] * d + lp.tick(ls.tick(std::tanh(x * k) * nk, ch), ch) * w; } } } };

struct FxChorus : Fx { DelayLine d[2]; float ph[2] {}; Sm depth, dry, wet;
    void prepare(float s, int b) override { Fx::prepare(s, b); for (auto& x : d) x.size((int) (s * 0.1f)); }
    void reset() override { for (auto& x : d) x.clear(); }
    void process(float* L, float* R, int n) override { depth.t = P(1) / 100 * 0.006f; dry.t = P(2) / 100; wet.t = P(3) / 100; const float r = P(0);
        for (int i = 0; i < n; ++i) { const float m = (L[i] + R[i]) * 0.5f, dp = depth.next(), dr = dry.next(), w = wet.next(); float o[2];
            for (int v = 0; v < 2; ++v) { ph[v] += r * (v ? 1.13f : 1.0f) / sr; if (ph[v] >= 1) ph[v] -= 1; d[v].push(m); o[v] = d[v].read((0.014f + 0.006f * (float) v + dp * std::sin(6.2831853f * ph[v])) * sr); }
            L[i] = L[i] * dr + o[0] * w; R[i] = R[i] * dr + o[1] * w; } } };

struct FxPhaser : Fx { BQ ap[6]; float ph = 0, last[2] {}; int cnt = 0; Sm fb, dry, wet;
    void reset() override { for (auto& a : ap) a.reset(); last[0] = last[1] = 0; }
    void process(float* L, float* R, int n) override { fb.t = P(2) / 100 * 0.85f; dry.t = P(3) / 100; wet.t = P(4) / 100; const float r = P(0), dep = P(1) * 8;
        for (int i = 0; i < n; ++i) { ph += r / sr; if (ph >= 1) ph -= 1;
            if ((cnt++ & 15) == 0) { const float m = dep * std::sin(6.2831853f * ph); for (int k = 0; k < 6; ++k) ap[k].set(BQ::AP, std::max(40.0f, 900.0f + 180.0f * (float) k + m), 0.6f, 0, sr); }
            const float f = fb.next(), d = dry.next(), w = wet.next(); float* io[2] = { L + i, R + i };
            for (int ch = 0; ch < 2; ++ch) { float x = *io[ch] + last[ch] * f; for (auto& a : ap) x = a.tick(x, ch); last[ch] = x; *io[ch] = *io[ch] * d + x * w; } } } };

struct FxDelay : Fx { DelayLine d[2]; BQ lp; Sm t, fb, dry, wet;
    void prepare(float s, int b) override { Fx::prepare(s, b); for (auto& x : d) x.size((int) (s * 1.6f)); t.k = 0.0004f; t.snap(0.33f * s); }
    void reset() override { for (auto& x : d) x.clear(); lp.reset(); }
    void process(float* L, float* R, int n) override { t.t = P(0) / 1000 * sr; fb.t = P(1) / 100; lp.set(BQ::LP, P(2), 0.7f, 0, sr); dry.t = P(3) / 100; wet.t = P(4) / 100;
        for (int i = 0; i < n; ++i) { const float tt = t.next(), f = fb.next(), dr = dry.next(), w = wet.next(); float* io[2] = { L + i, R + i };
            for (int ch = 0; ch < 2; ++ch) { const float y = lp.tick(d[ch].read(tt), ch); d[ch].push(*io[ch] + y * f); *io[ch] = *io[ch] * dr + y * w; } } } };

struct FxReverb : Fx {   // 8 line feedback delay network with input diffusion, exact decay time
    static constexpr int N = 8; DelayLine ln[N], pre[2], dif[4]; float lpz[N] {}, g[N] {}, len[N] {}; BQ hp, lp; Sm dry, wet; float lastDecay = -1;
    void prepare(float s, int b) override { Fx::prepare(s, b); const float ms[N] = { 29.7f, 37.1f, 41.1f, 43.7f, 53.0f, 59.9f, 67.3f, 73.1f }; for (int i = 0; i < N; ++i) { len[i] = ms[i] / 1000 * s; ln[i].size((int) len[i] + 8); } for (auto& p : pre) p.size((int) (s * 0.25f)); const float dm[4] = { 4.7f, 3.6f, 12.7f, 9.3f }; for (int i = 0; i < 4; ++i) dif[i].size((int) (dm[i] / 1000 * s) + 4); lastDecay = -1; }
    void reset() override { for (auto& l : ln) l.clear(); for (auto& p : pre) p.clear(); for (auto& d : dif) d.clear(); hp.reset(); lp.reset(); std::fill(lpz, lpz + N, 0.0f); }
    inline float allpass(DelayLine& d, float x) noexcept { const float dl = d.read((float) d.n - 4.0f), y = dl - 0.6f * x; d.push(x + 0.6f * y); return y; }
    void process(float* L, float* R, int n) override { const float dec = P(0); if (dec != lastDecay) { lastDecay = dec; for (int i = 0; i < N; ++i) g[i] = std::pow(10.0f, -3.0f * len[i] / (sr * dec)); }
        const float pd = std::max(1.0f, P(1) / 1000 * sr); hp.set(BQ::HP, P(2), 0.7f, 0, sr); lp.set(BQ::LP, P(3), 0.7f, 0, sr); dry.t = P(4) / 100; wet.t = P(5) / 100; const float damp = 0.25f;
        for (int i = 0; i < n; ++i) { pre[0].push(L[i]); pre[1].push(R[i]); const float il = allpass(dif[1], allpass(dif[0], pre[0].read(pd))), ir = allpass(dif[3], allpass(dif[2], pre[1].read(pd)));
            float o[N], sum = 0; for (int k = 0; k < N; ++k) { o[k] = ln[k].read(len[k]); sum += o[k]; } sum *= 2.0f / N;
            for (int k = 0; k < N; ++k) { float x = (o[k] - sum) * g[k]; lpz[k] += (x - lpz[k]) * (1 - damp); ln[k].push(lpz[k] + ((k & 1) ? ir : il) * 0.5f); }
            const float wl = lp.tick(hp.tick((o[0] + o[2] + o[4] + o[6]) * 0.35f, 0), 0), wr = lp.tick(hp.tick((o[1] + o[3] + o[5] + o[7]) * 0.35f, 1), 1), d = dry.next(), w = wet.next(); L[i] = L[i] * d + wl * w; R[i] = R[i] * d + wr * w; } } };

struct FxClip : Fx { std::unique_ptr<juce::dsp::Oversampling<float>> os; Sm pre, post;
    void prepare(float s, int block) override { Fx::prepare(s, block); os = std::make_unique<juce::dsp::Oversampling<float>> (2, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false); os->initProcessing((size_t) block); pre.snap(1); post.snap(1); }
    void reset() override { if (os) os->reset(); }
    static inline float shape(float x, float kn) noexcept { const float a = std::abs(x); const float y = a < kn ? a : kn + (1 - kn) * std::tanh((a - kn) / (1 - kn)); return std::copysign(std::min(1.0f, y), x); }
    void process(float* L, float* R, int n) override { pre.t = db2lin(P(0)); post.t = db2lin(P(1)); const float kn = 1.0f - P(2) / 100 * 0.7f;
        for (int i = 0; i < n; ++i) { const float g = pre.next(); L[i] *= g; R[i] *= g; }
        float* ch[2] = { L, R }; juce::dsp::AudioBlock<float> blk(ch, 2, (size_t) n); auto up = os->processSamplesUp(blk); const int m = (int) up.getNumSamples();
        for (int c = 0; c < 2; ++c) { float* d = up.getChannelPointer((size_t) c); for (int i = 0; i < m; ++i) d[i] = shape(d[i], kn); }
        os->processSamplesDown(blk); for (int i = 0; i < n; ++i) { const float g = post.next(); L[i] *= g; R[i] *= g; } } };

struct Limiter { float env = 1; void reset() noexcept { env = 1; }
    inline void run(float* L, float* R, int n, float ceil, float relCoef, float& minG) noexcept { for (int i = 0; i < n; ++i) { const float a = std::max(std::abs(L[i]), std::abs(R[i])), want = a > ceil ? ceil / a : 1.0f; env = want < env ? want : env + (want - env) * relCoef; L[i] *= env; R[i] *= env; if (env < minG) minG = env; } } };
struct FxLimit : Fx { Limiter l; Sm pre;
    void prepare(float s, int b) override { Fx::prepare(s, b); pre.snap(1); }
    void reset() override { l.reset(); }
    void process(float* L, float* R, int n) override { pre.t = db2lin(P(0)); for (int i = 0; i < n; ++i) { const float g = pre.next(); L[i] *= g; R[i] *= g; } float mg = 1; l.run(L, R, n, db2lin(P(1)), 1.0f - std::exp(-1.0f / (P(2) / 1000 * sr)), mg); gr.store(lin2db(mg)); } };

inline std::unique_ptr<Fx> makeFx(const String& k) {
    if (k == "gate") return std::make_unique<FxGate>(); if (k == "eq") return std::make_unique<FxEq>(); if (k == "deess") return std::make_unique<FxDeess>(); if (k == "comp") return std::make_unique<FxComp>();
    if (k == "ott") return std::make_unique<FxOtt>(); if (k == "pitch") return std::make_unique<FxPitch>(); if (k == "robot") return std::make_unique<FxRobot>(); if (k == "devil") return std::make_unique<FxDevil>();
    if (k == "chorus") return std::make_unique<FxChorus>(); if (k == "phaser") return std::make_unique<FxPhaser>(); if (k == "delay") return std::make_unique<FxDelay>(); if (k == "reverb") return std::make_unique<FxReverb>();
    if (k == "clip") return std::make_unique<FxClip>(); return std::make_unique<FxLimit>();
}
}
