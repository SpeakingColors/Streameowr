// Streameowr core: pad actions (quick automations). A step moves one value from A to B over time along a curve.
// The runner is stepped with the time since the press and reports each step's current value. Pure C++17, no JUCE.
#pragma once
#include "Curve.h"
#include <array>
#include <cstddef>
namespace smw {
struct Step {
    double at = 0.0;      // seconds after the press
    double over = 1.0;    // seconds the move takes
    double from = 0.0, to = 1.0;
    Curve curve;
};
struct Action {
    std::array<Step, 4> steps{};
    std::size_t count = 0;
    double lasts = 0.0;       // 0 = until pressed again
    bool fadeOut = false;
    double fade = 1.5;        // seconds
    double length() const noexcept {
        if (lasts > 0.0) return lasts;
        double m = 1.0;
        for (std::size_t i = 0; i < count; ++i) { const double e = steps[i].at + steps[i].over; if (e > m) m = e; }
        return m + 0.5;
    }
};
enum class Phase { Idle, Running, Ending };
class ActionRunner {
public:
    void press(const Action& a) noexcept { act = a; phase = Phase::Running; t = 0.0; endT = 0.0; }
    void release() noexcept { if (phase == Phase::Running) { for (std::size_t i = 0; i < act.count; ++i) held[i] = value(i); phase = Phase::Ending; endT = t; } }
    void advance(double seconds) noexcept {
        if (phase == Phase::Idle) return;
        t += seconds;
        if (phase == Phase::Running && act.lasts > 0.0 && t >= act.lasts) release();
        if (phase == Phase::Ending && t - endT >= tail()) phase = Phase::Idle;
    }
    bool started(std::size_t i) const noexcept { return phase != Phase::Idle && i < act.count && t >= act.steps[i].at; }
    // Current value of step i. Before its start it sits at "from". While ending it returns towards "from".
    double value(std::size_t i) const noexcept {
        if (i >= act.count) return 0.0;
        const Step& s = act.steps[i];
        if (phase == Phase::Idle) return s.from;
        if (phase == Phase::Ending) {
            const double x = tail() > 0.0 ? (t - endT) / tail() : 1.0;
            return held[i] + (s.from - held[i]) * (x > 1.0 ? 1.0 : x);
        }
        if (t < s.at) return s.from;
        const double x = s.over > 0.0 ? (t - s.at) / s.over : 1.0;
        return s.from + (s.to - s.from) * s.curve.eval(x);
    }
    Phase state() const noexcept { return phase; }
private:
    double tail() const noexcept { return act.fadeOut ? act.fade : 0.16; }
    Action act; Phase phase = Phase::Idle; double t = 0.0, endT = 0.0; std::array<double, 4> held{};
};
}
