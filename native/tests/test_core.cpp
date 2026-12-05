// Tests for the Streameowr core. Build and run: sh native/tests/run.sh
#include "../core/Action.h"
#include "../core/Mixer.h"
#include <cstdio>
using namespace smw;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)
static bool near(double a, double b, double e = 1e-6) { return std::fabs(a - b) < e; }
int main() {
    // fader law
    CHECK(near(faderToDb(0.75), 0.0)); CHECK(near(faderToDb(1.0), 10.0)); CHECK(faderToGain(0.0) == 0.0);
    CHECK(near(faderToGain(0.75), 1.0)); CHECK(faderToDb(0.3) < faderToDb(0.5)); CHECK(faderToGain(0.01) < faderToGain(0.02));
    // routing
    Routing r; r.set(0, 5, true); r.set(1, 5, true); r.set(99, 0, true);
    CHECK(r.get(0, 5)); CHECK(!r.get(0, 4)); CHECK(r.feeds(5) == 2); CHECK(!r.get(99, 0));
    CHECK(audible(false, false, false)); CHECK(!audible(true, true, true)); CHECK(!audible(false, false, true)); CHECK(audible(false, true, true));
    // curves
    Curve c; CHECK(near(c.eval(0.5), 0.5)); c.kind = CurveKind::SlowStart; CHECK(c.eval(0.5) < 0.5); c.kind = CurveKind::FastStart; CHECK(c.eval(0.5) > 0.5);
    c.kind = CurveKind::Drawn; c.pts = {{{0, 0}, {0.5, 1.0}, {1, 0.2}}}; c.count = 3;
    CHECK(near(c.eval(0.25), 0.5)); CHECK(near(c.eval(0.5), 1.0)); CHECK(near(c.eval(0.75), 0.6)); CHECK(near(c.eval(2.0), 0.2)); CHECK(near(c.eval(-1.0), 0.0));
    // action: tape stop 0 to -12 over 2 s, then a second step at 2 s; lasts 5 s; fades out over 1.5 s
    Action a; a.count = 2; a.lasts = 5; a.fadeOut = true; a.fade = 1.5;
    a.steps[0].from = 0; a.steps[0].to = -12; a.steps[0].over = 2;
    a.steps[1].at = 2; a.steps[1].from = 0; a.steps[1].to = 40; a.steps[1].over = 0.5;
    CHECK(near(a.length(), 5.0));
    ActionRunner run; CHECK(run.state() == Phase::Idle); run.press(a);
    run.advance(1.0); CHECK(near(run.value(0), -6.0)); CHECK(!run.started(1)); CHECK(near(run.value(1), 0.0));
    run.advance(1.25); CHECK(near(run.value(0), -12.0)); CHECK(run.started(1)); CHECK(near(run.value(1), 20.0));
    run.advance(2.80); CHECK(run.state() == Phase::Ending);                 // passed 5 s
    run.advance(0.75); CHECK(run.value(0) > -12.0 && run.value(0) < 0.0);  // fading back
    run.advance(1.0); CHECK(run.state() == Phase::Idle); CHECK(near(run.value(0), 0.0));
    // press again to stop, cut ending
    Action b; b.count = 1; b.steps[0].to = 1; b.steps[0].over = 1; run.press(b); run.advance(0.5); run.release(); run.advance(0.2); CHECK(run.state() == Phase::Idle);
    std::printf(fails ? "%d test(s) failed\n" : "all core tests passed\n", fails);
    return fails ? 1 : 0;
}
