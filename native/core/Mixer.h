// Streameowr core: fader law and the input-to-output routing matrix. Pure C++17, no JUCE.
#pragma once
#include <array>
#include <cmath>
#include <limits>
namespace smw {
constexpr int kMaxCh = 12;
// Fader position 0..1 to dB: 0.75 is 0 dB, top is +10 dB, bottom is silence.
inline double faderToDb(double n) noexcept {
    if (n <= 0.0) return -std::numeric_limits<double>::infinity();
    if (n >= 0.75) return (std::fmin(n, 1.0) - 0.75) / 0.25 * 10.0;
    return -60.0 * std::pow(1.0 - n / 0.75, 1.5);
}
inline double dbToGain(double db) noexcept { return std::pow(10.0, db / 20.0); }
inline double faderToGain(double n) noexcept {
    if (n <= 0.0) return 0.0;
    return dbToGain(faderToDb(n)) * std::fmin(1.0, n / 0.03);   // soft landing into silence
}
struct Routing {
    std::array<std::array<bool, kMaxCh>, kMaxCh> send{};   // send[input][output]
    void set(int in, int out, bool on) noexcept { if (ok(in) && ok(out)) send[in][out] = on; }
    bool get(int in, int out) const noexcept { return ok(in) && ok(out) && send[in][out]; }
    int feeds(int out) const noexcept { int n = 0; if (ok(out)) for (int i = 0; i < kMaxCh; ++i) n += send[i][out]; return n; }
    static bool ok(int i) noexcept { return i >= 0 && i < kMaxCh; }
};
// Solo in place: with any solo on, only soloed inputs are heard. Mute always wins.
inline bool audible(bool mute, bool solo, bool anySolo) noexcept { return !mute && (!anySolo || solo); }
}
