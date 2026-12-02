// test_robustness.cpp
// 1. Safety invariants under random inputs (property / fuzz test): millions of samples of random, partly absurd
//    inputs (NaN, jumps, chattering) into boiler::App; after every sample the safety rules must hold.
// 2. Boundary values of the thresholds and simultaneous faults (REQ-BS, exact edges).
// 3. Input validation (REQ-IN-001 ... 003), robustness REQ-IN-004, valve rest position REQ-MM-012.
#include <gtest/gtest.h>

#include <cmath>
#include <limits>
#include <functional>
#include <random>
#include <vector>

#include "app.hpp"

using namespace boiler;

namespace {

constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

// checks every safety rule for one sample; returns an empty string or the first broken rule
std::string brokenRule(const AppInputs& raw, const AppOutputs& o, const AppParams& p) {
    const Outputs& s = o.seq;
    const int st = static_cast<int>(s.stateid);
    for (double v : {s.Qout, s.fan, s.gas, s.ignitor, s.pump, o.mode.Qreq, o.mode.vcmd, o.mode.mode, o.pumpspd})
        if (!std::isfinite(v)) return "non-finite output";
    if (st < 0 || st > 6) return "invalid state";
    if (s.fault < 0 || s.fault > 11) return "invalid fault code";
    if (s.gas > 0 && st != 2 && st != 3) return "gas open outside Ignition/Run";
    if (s.ignitor > 0 && st != 2) return "ignitor on outside Ignition";
    if (st == 6 && (s.gas > 0 || s.fan > 0 || s.ignitor > 0 || s.Qout > 0)) return "Lockout with an output on";
    if (!(raw.stb <= 0) && s.gas > 0) return "gas open with the STB tripped (or unknown)";
    if (s.gas > 0 && s.pump <= 0) return "gas open without the pump";
    if (s.Qout < 0 || s.Qout > p.seq.Qmax + 1e-9) return "Qout outside 0 ... Qmax";
    if (s.Qout > 0 && s.Qout < p.seq.Qmin - 1e-9) return "Qout between 0 and Qmin";
    if (s.Qout > 0 && st != 3) return "power released outside Run";
    if (o.mode.vcmd != 0 && o.mode.vcmd != 1) return "valve command not 0/1";
    if (o.pumpspd < 0 || o.pumpspd > 1) return "pump speed outside 0 ... 1";
    if (o.mode.mode < 0 || o.mode.mode > 5) return "invalid mode";
    return "";
}

}  // namespace

// REQ-IN-004: safety invariants hold for random input sequences (fixed seeds, reproducible)
TEST(Robustness, SafetyInvariantsUnderRandomInputs) {
    AppParams p;
    long samples = 0;
    for (unsigned seed : {1u, 2u, 3u, 4u, 5u}) {
        p.ctrl.pumpmod = static_cast<int>(seed % 3);   // all three pump strategies
        std::mt19937 rng(seed);
        std::uniform_real_distribution<double> u(0.0, 1.0);
        App app(p);
        AppInputs in;
        in.Tflow = in.Tsens = 40; in.Tret = 30; in.Tdhw = 30; in.Toutdoor = 5; in.Troom = 20; in.pwater = 1.5;
        for (long k = 0; k < 200000; ++k) {
            // slow random walk with occasional jumps, NaN and chattering switches
            auto walk = [&](double& x, double lo, double hi, double step) {
                x += (u(rng) - 0.5) * step;
                if (u(rng) < 0.001) x = lo + u(rng) * (hi - lo);
                x = clamp(x, lo, hi);
            };
            walk(in.Tflow, -40, 150, 2.0); walk(in.Tsens, -40, 150, 2.0); walk(in.Tret, -40, 150, 2.0);
            walk(in.Tdhw, -40, 150, 2.0); walk(in.Toutdoor, -30, 40, 0.5); walk(in.Troom, 0, 35, 0.2);
            walk(in.pwater, 0, 4, 0.1); walk(in.ftap, 0, 15, 1.0); walk(in.fanrpm, 0, 6000, 500);
            walk(in.tsetch, 0, 120, 5); walk(in.Tdhwset, 0, 90, 5);
            in.flameok = u(rng) < 0.5; in.flowfb = u(rng) < 0.9; in.stb = u(rng) < 0.002;
            in.rst = u(rng) < 0.01; in.chen = u(rng) < 0.99 ? in.chen : !in.chen; in.dhwen = u(rng) < 0.99 ? in.dhwen : !in.dhwen;
            in.dhwcomfort = std::floor(u(rng) * 3.0);
            AppInputs feed = in;
            if (u(rng) < 0.0005) feed.Tflow = kNaN;
            if (u(rng) < 0.0005) feed.Tsens = kNaN;
            if (u(rng) < 0.0005) feed.pwater = kNaN;
            if (u(rng) < 0.0005) feed.stb = kNaN;
            const AppOutputs o = app.step(feed);
            const std::string r = brokenRule(feed, o, p);
            ASSERT_TRUE(r.empty()) << "seed " << seed << ", sample " << k << ": " << r;
            ++samples;
        }
    }
    EXPECT_EQ(samples, 1000000);
}

// ---------------------------------------------------------------- boundary values (burner sequence)
namespace {
Inputs heatIn(double Tflow = 40) {
    Inputs in; in.Qreq = 5000; in.Tflow = Tflow; in.Tret = Tflow - 10; in.flameok = 1; in.fanrpm = 3000;
    in.pwater = 1.5; in.flowfb = 1; in.pumpreq = 1; return in;
}
// runs n samples with a flame that follows the gas command of the previous sample; returns the last outputs
Outputs runSeq(BurnerSequence& seq, int n, const std::function<Inputs(int)>& f) {
    Outputs o; double gasPrev = 0;
    for (int k = 0; k < n; ++k) {
        Inputs in = f(k);
        in.flameok = (in.flameok > 0 && gasPrev > 0) ? 1 : 0;
        o = seq.step(in); gasPrev = o.gas;
    }
    return o;
}
}  // namespace

// REQ-BS-006 / 007: exactly at the limit is still allowed, just above (and at Tsmax + epsilon) is a fault
TEST(Boundaries, TemperatureLimitsAreExclusive) {
    Params p;
    {   BurnerSequence seq(p);   // exactly Tstb for 60 s: no lockout
        Outputs o = runSeq(seq, 600, [&](int k) { return heatIn(k > 150 ? p.Tstb : 40); });
        EXPECT_EQ(o.stateid, 3); EXPECT_EQ(o.fault, FaultNone); }
    {   BurnerSequence seq(p);   // Tstb + 0.01: over-temperature
        Outputs o = runSeq(seq, 600, [&](int k) { return heatIn(k > 150 ? p.Tstb + 0.01 : 40); });
        EXPECT_EQ(o.stateid, 6); EXPECT_EQ(o.fault, FaultOverTemp); }
    {   BurnerSequence seq(p);   // exactly Tsmin: valid
        Outputs o = runSeq(seq, 300, [&](int) { Inputs in = heatIn(40); in.Tflow = p.Tsmin; return in; });
        EXPECT_NE(o.fault, FaultSensor); }
    {   BurnerSequence seq(p);   // Tsmax + 0.01: sensor range
        Outputs o = runSeq(seq, 600, [&](int k) { return heatIn(k > 150 ? p.Tsmax + 0.01 : 40); });
        EXPECT_EQ(o.fault, FaultSensor); }
}

// REQ-BS-016 ... 018: pressure band edges. Running at 1.5 bar, the pressure moves to the edge at 20 s:
// exactly 0.5 / 2.8 bar keeps the burner running, 0.01 bar beyond stops it (fault 7). From the start the
// pressure must be inside the start band 0.8 ... 2.5 bar (hysteresis): 0.79 bar does not start, 0.8 bar does.
TEST(Boundaries, PressureBandEdges) {
    Params p;
    auto after = [&](double pw) {
        BurnerSequence seq(p);
        return runSeq(seq, 400, [&](int k) { Inputs in = heatIn(); in.pwater = (k >= 200) ? pw : 1.5; return in; });
    };
    EXPECT_EQ(after(p.pstopmin).stateid, 3);
    EXPECT_EQ(after(p.pstopmin - 0.01).fault, FaultPressure);
    EXPECT_EQ(after(p.pstopmax).stateid, 3);
    EXPECT_EQ(after(p.pstopmax + 0.01).fault, FaultPressure);
    auto fromStart = [&](double pw) {
        BurnerSequence seq(p);
        return runSeq(seq, 300, [&](int) { Inputs in = heatIn(); in.pwater = pw; return in; });
    };
    EXPECT_EQ(fromStart(p.pstartmin - 0.01).stateid, 0);
    EXPECT_EQ(fromStart(p.pstartmin).stateid, 3);
    EXPECT_EQ(fromStart(p.pstartmax).stateid, 3);
    EXPECT_EQ(fromStart(p.pstartmax + 0.01).stateid, 0);
}

// simultaneous faults: the border checks run in a fixed order, the STB wins over a flame loss in the same sample
TEST(Boundaries, SimultaneousFaultsHaveAFixedPriority) {
    Params p; BurnerSequence seq(p);
    Outputs o = runSeq(seq, 400, [&](int k) { Inputs in = heatIn(); if (k == 300) { in.stb = 1; in.flameok = 0; } return in; });
    EXPECT_EQ(o.stateid, 6); EXPECT_EQ(o.fault, FaultStb);
}

// a reset while the pump runs its overrun after a lockout ends the overrun and returns to Idle
TEST(Boundaries, ResetDuringTheOverrun) {
    Params p; BurnerSequence seq(p);
    Outputs o = runSeq(seq, 1000, [&](int k) {
        Inputs in = heatIn(); in.pumpreq = 0;
        if (k >= 300) in.flameok = 0;                    // flame lost at 30 s -> lockout, overrun runs
        in.rst = (k >= 400 && k < 405) ? 1 : 0;          // reset at 40 s
        if (k >= 400) in.Qreq = 0;
        return in; });
    EXPECT_EQ(o.stateid, 0); EXPECT_EQ(o.fault, FaultNone); EXPECT_EQ(o.pump, 0.0);
}

// ---------------------------------------------------------------- input validation
// REQ-IN-001: user setpoints are limited (hot water at most 60 degC: scalding)
TEST(InputValidation, SetpointsAreLimited) {
    AppInputs in; in.tsetch = 95; in.Tdhwset = 75;
    AppInputs s = sanitize(in);
    EXPECT_EQ(s.tsetch, 80.0); EXPECT_EQ(s.Tdhwset, 60.0);
    in.tsetch = 5; in.Tdhwset = 10; s = sanitize(in);
    EXPECT_EQ(s.tsetch, 25.0); EXPECT_EQ(s.Tdhwset, 35.0);
}

// REQ-IN-002: a NaN safety flow temperature is a sensor fault (lockout, fault 2), not an ignored value
TEST(InputValidation, NaNSafetyTemperatureLocksOut) {
    AppParams p; App app(p);
    AppInputs in; in.chen = 1; in.dhwen = 1; in.Tflow = in.Tsens = 40; in.Tret = 30; in.Tdhw = 30; in.Toutdoor = 5;
    in.Troom = 20; in.pwater = 1.5; in.flowfb = 1; in.fanrpm = 3000;
    AppOutputs o;
    for (int k = 0; k < 400; ++k) { in.flameok = o.seq.gas > 0; o = app.step(in); }
    ASSERT_EQ(o.seq.stateid, 3);
    in.Tflow = kNaN;
    for (int k = 0; k < 30; ++k) { in.flameok = o.seq.gas > 0; o = app.step(in); }
    EXPECT_EQ(o.seq.stateid, 6); EXPECT_EQ(o.seq.fault, FaultSensor); EXPECT_EQ(o.seq.gas, 0.0);
}

// REQ-IN-003: a broken control NTC (NaN or out of range) stops the heating request; NaN STB reads as tripped
TEST(InputValidation, BrokenControlSensorStopsTheRequest) {
    AppParams p; App app(p);
    AppInputs in; in.chen = 1; in.Tflow = 40; in.Tsens = kNaN; in.Tret = 30; in.Tdhw = 30; in.Toutdoor = 5;
    in.Troom = 20; in.pwater = 1.5; in.flowfb = 1; in.fanrpm = 3000;
    AppOutputs o;
    for (int k = 0; k < 200; ++k) o = app.step(in);
    EXPECT_EQ(o.Qch, 0.0); EXPECT_EQ(o.seq.gas, 0.0);
    EXPECT_EQ(sanitize(AppInputs{}).stb, 0.0);
    AppInputs bad; bad.stb = kNaN;
    EXPECT_EQ(sanitize(bad).stb, 1.0);
}

// REQ-MM-012: the 3-way valve rests at DHW in Standby and goes to CH only in CH mode (and frost, anti-seizing)
TEST(ModeManagerValve, RestPositionIsDhw) {
    ModeManager mm;
    ModeInputs in; in.Tflow = 40; in.Tdhw = 45; in.dhwcomfort = 1;
    ModeOutputs o = mm.step(in);                       // no demand: Standby
    EXPECT_EQ(o.mode, 0.0); EXPECT_EQ(o.vcmd, 1.0);
    in.chen = 1; in.chdem = 1; o = mm.step(in);         // heating demand: CH
    EXPECT_EQ(o.mode, 1.0); EXPECT_EQ(o.vcmd, 0.0);
    in.chdem = 0; o = mm.step(in);                      // demand gone: Standby, valve back to DHW
    EXPECT_EQ(o.mode, 0.0); EXPECT_EQ(o.vcmd, 1.0);
}

// ===== Pump speed strategies (REQ-PM-006, REQ-PM-007) =====
TEST(PumpSpeedRules, OffDhwAndMinimumPowerGiveFullSpeed) {
    for (int mode : {0, 1, 2}) {
        ControlParams p; p.pumpmod = mode;
        PumpSpeed s(p);
        EXPECT_EQ(s.step(0.0, 5000.0, 0.0, 60.0, 50.0), 0.0);          // pump off
        EXPECT_EQ(s.step(1.0, 12000.0, 1.0, 60.0, 59.0), 1.0);         // DHW mode
        EXPECT_EQ(s.step(1.0, p.Qmin, 0.0, 60.0, 59.0), 1.0);          // REQ-PM-006: burner at minimum power
    }
}

TEST(PumpSpeedRules, ProportionalToBurnerPower) {
    ControlParams p; p.pumpmod = 1;
    PumpSpeed s(p);
    EXPECT_EQ(s.step(1.0, 0.0, 0.0, 40.0, 38.0), p.pmin);              // burner off (overrun): minimum speed
    EXPECT_NEAR(s.step(1.0, 0.5 * (p.Qmin + p.Qmax), 0.0, 60.0, 50.0), p.pmin + 0.5 * (1.0 - p.pmin), 1e-12);
    EXPECT_EQ(s.step(1.0, p.Qmax, 0.0, 60.0, 40.0), 1.0);
}

TEST(PumpSpeedRules, DeltaTControlMovesTowardsTheTarget) {   // REQ-PM-007
    ControlParams p; p.pumpmod = 2;
    PumpSpeed s(p);
    const double Q = 8000.0;                                   // modulating, above Qmin
    double v = s.step(1.0, Q, 0.0, 60.0, 59.0);                // difference 1 K << dTpump: slows down
    for (int k = 0; k < 2000; ++k) v = s.step(1.0, Q, 0.0, 60.0, 59.0);
    EXPECT_EQ(v, p.pmin);
    for (int k = 0; k < 2000; ++k) v = s.step(1.0, Q, 0.0, 60.0, 30.0);   // 30 K >> dTpump: speeds up
    EXPECT_EQ(v, 1.0);
    const double before = v;                                    // exactly on target: speed holds
    for (int k = 0; k < 100; ++k) v = s.step(1.0, Q, 0.0, 60.0, 60.0 - p.dTpump);
    EXPECT_EQ(v, before);
}
