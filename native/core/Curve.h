// Streameowr core: automation curve shapes. Pure C++17, no JUCE, realtime safe (no allocation in eval).
#pragma once
#include <array>
#include <cmath>
#include <cstddef>
namespace smw {
enum class CurveKind { Even, SlowStart, FastStart, Drawn };
struct Point { double x, y; };
struct Curve {
    CurveKind kind = CurveKind::Even;
    std::array<Point, 12> pts{};   // used when kind == Drawn, sorted by x, x and y in 0..1
    std::size_t count = 0;
    double eval(double x) const noexcept {
        if (x <= 0.0) x = 0.0; else if (x >= 1.0) x = 1.0;
        if (kind == CurveKind::Drawn && count > 1) {
            if (x <= pts[0].x) return pts[0].y;
            for (std::size_t i = 1; i < count; ++i)
                if (x <= pts[i].x) {
                    const Point a = pts[i - 1], b = pts[i];
                    const double w = b.x - a.x;
                    return w < 1e-9 ? b.y : a.y + (b.y - a.y) * (x - a.x) / w;
                }
            return pts[count - 1].y;
        }
        if (kind == CurveKind::SlowStart) return std::pow(x, 2.2);
        if (kind == CurveKind::FastStart) return 1.0 - std::pow(1.0 - x, 2.2);
        return x;
    }
};
}
