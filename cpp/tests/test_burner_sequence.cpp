// Unit tests of the C++ burner sequence. The scenarios mirror test_burner_sequence.m / test_burner.m
// (REQ-BS-001 ... 030, REQ-BR-001 ... 002).
#include <gtest/gtest.h>

#include <cmath>
#include <vector>

#include "burner.hpp"
#include "burner_sequence.hpp"

using namespace boiler;

namespace {

struct Change { double t; int state; };

// Runs the chart for T seconds. `inputs(t)` returns the inputs at time t, where `flameok` is the
// flame enable (1 = the flame can burn, 0 = injected flame failure). Like in the Simulink model
// the flame signal is: (gas of the previous sample AND flame enable) OR false flame (from
// falseFlameFrom on). The fan speed follows the fan command with a first order lag (3000 rpm,
// time constant 1 s) and stays at 0 from fanFailFrom on (fan stopped). The flow feedback is the
// pump command of the previous sample times the pump health (Unit Delay in the Simulink Pump
// subsystem); the pump is broken (no flow) from pumpFailFrom until pumpFailUntil.
template <class F>
std::vector<Change> run(BurnerSequence& seq, const Params& p, double T, F inputs,
                        std::vector<Outputs>* log = nullptr, double falseFlameFrom = 1e9,
                        double fanFailFrom = 1e9, double pumpFailFrom = 1e9, double pumpFailUntil = 1e9) {
    std::vector<Change> ch;
    const long n = static_cast<long>(T / p.Ts + 0.5);
    double gasPrev = 0.0, rpm = 0.0, flowPrev = 0.0;
    for (long k = 0; k <= n; ++k) {
        const double t = k * p.Ts;
        Inputs in = inputs(t);
        in.flameok = (((in.flameok > 0) && (gasPrev > 0)) || (t >= falseFlameFrom)) ? 1.0 : 0.0;
        in.fanrpm = rpm;
        in.flowfb = flowPrev;
        const Outputs o = seq.step(in);
        gasPrev = o.gas;
        const bool pumpBroken = (t >= pumpFailFrom && t < pumpFailUntil);
        flowPrev = pumpBroken ? 0.0 : o.pump;
        const double target = (o.fan > 0 && t < fanFailFrom) ? 3000.0 : 0.0;
        rpm += (target - rpm) * (1.0 - std::exp(-p.Ts / 1.0));
        if (log) log->push_back(o);
        if (ch.empty() || ch.back().state != o.stateid) ch.push_back({t, o.stateid});
    }
    return ch;
}

Inputs heat(double Qreq = 5000, double Tflow = 40) {
    Inputs in; in.Qreq = Qreq; in.Tflow = Tflow; in.Tret = Tflow - 10; in.flameok = 1; in.fanrpm = 3000; in.pwater = 1.5; in.flowfb = 1;
    in.pumpreq = 1; return in;   // CH mode with continuous pump (mode manager default)
}

// same, but without a pump request (intelligent pump: the pump runs only with the heat request and the overrun)
Inputs heat0(double Qreq = 5000, double Tflow = 40) {
    Inputs in = heat(Qreq, Tflow); in.pumpreq = 0; return in;
}

}  // namespace

// REQ-BS-001
TEST(BurnerSequence, StartSequence) {
    Params p; BurnerSequence seq(p);
    auto ch = run(seq, p, 30, [](double) { return heat(); });
    ASSERT_GE(ch.size(), 4u);
    EXPECT_EQ(ch[0].state, 0); EXPECT_EQ(ch[1].state, 1); EXPECT_EQ(ch[2].state, 2); EXPECT_EQ(ch[3].state, 3);
    EXPECT_NEAR(ch[2].t - ch[1].t, p.tprepurge, 0.25);
    EXPECT_NEAR(ch[3].t - ch[2].t, p.tflame, 0.25);
}

// REQ-BS-002
TEST(BurnerSequence, IgnitionFailureLeadsToLockout) {
    Params p; BurnerSequence seq(p);
    std::vector<Outputs> log;
    auto ch = run(seq, p, 40, [](double) { Inputs in = heat(); in.flameok = 0; return in; }, &log);
    const std::vector<int> expected = {0, 1, 2, 1, 2, 1, 2, 6};
    ASSERT_EQ(ch.size(), expected.size());
    for (size_t i = 0; i < expected.size(); ++i) EXPECT_EQ(ch[i].state, expected[i]) << i;
    EXPECT_EQ(log.back().fault, FaultIgnition);
}

// REQ-BS-003
TEST(BurnerSequence, FlameLossInRunLeadsToLockout) {
    Params p; BurnerSequence seq(p);
    std::vector<Outputs> log;
    auto ch = run(seq, p, 330, [](double t) { Inputs in = heat(); in.flameok = (t < 300) ? 1 : 0; return in; }, &log);
    EXPECT_EQ(ch.back().state, 6);
    EXPECT_NEAR(ch.back().t, 300.0, 1.0);
    EXPECT_EQ(log.back().fault, FaultFlameLoss);
    EXPECT_EQ(log.back().gas, 0);
}

// REQ-BS-004 and REQ-BS-005: fast cycling (request on and off every 40 s)
TEST(BurnerSequence, AntiCyclingAndMinimumBurnTime) {
    Params p; p.tminon = 100; BurnerSequence seq(p);
    auto ch = run(seq, p, 1200, [](double t) { return heat((static_cast<long>(t / 40) % 2 == 0) ? 5000 : 0); });
    int bursts = 0;
    for (size_t j = 1; j < ch.size(); ++j) {
        if (ch[j].state == 4 && ch[j - 1].state == 3) {              // Run ended
            ++bursts;
            EXPECT_GE(ch[j].t - ch[j - 1].t, p.tminon - 0.25);        // burn time
            for (size_t k = j + 1; k < ch.size(); ++k) {
                if (ch[k].state == 2) { EXPECT_GE(ch[k].t - ch[j].t, p.tminoff - 0.25); break; }  // gas closed
            }
        }
    }
    EXPECT_GE(bursts, 2);
}

// REQ-BS-006
TEST(BurnerSequence, OverTemperature) {
    Params p; p.Tstb = 50; BurnerSequence seq(p);
    std::vector<Outputs> log;
    run(seq, p, 20, [](double t) { return heat(5000, 20 + 3 * t); }, &log);
    EXPECT_EQ(log.back().stateid, 6);
    EXPECT_EQ(log.back().fault, FaultOverTemp);
    EXPECT_EQ(log.back().gas, 0);
}

// REQ-BS-012: a flame signal before the gas valve opens (false flame) prevents the ignition
TEST(BurnerSequence, FalseFlameBlocksIgnition) {
    Params p;
    {
        BurnerSequence seq(p);
        std::vector<Outputs> log;
        auto ch = run(seq, p, 20, [](double) { return heat(); }, &log, 0.0);   // flame signal from the start
        ASSERT_EQ(ch.size(), 3u);
        EXPECT_EQ(ch[0].state, 0); EXPECT_EQ(ch[1].state, 1); EXPECT_EQ(ch[2].state, 6);
        EXPECT_LT(ch[2].t, p.tprepurge);                                       // caught by the continuous check (debounce time), before the end of the pre-purge
        EXPECT_EQ(log.back().fault, FaultFalseFlame);
        double gasMax = 0; for (const auto& o : log) gasMax = std::max(gasMax, o.gas);
        EXPECT_EQ(gasMax, 0.0);                                                // the gas valve never opened
    }
    {
        BurnerSequence seq(p);
        std::vector<Outputs> log;
        auto ch = run(seq, p, 20, [](double) { return heat(); }, &log, 2.0);   // appears during the pre-purge
        EXPECT_EQ(ch.back().state, 6);
        EXPECT_EQ(log.back().fault, FaultFalseFlame);
    }
    {
        BurnerSequence seq(p);                                                  // present while burning: no effect
        std::vector<Outputs> log;
        run(seq, p, 40, [](double) { return heat(); }, &log, 20.0);
        EXPECT_EQ(log.back().stateid, 3);
        EXPECT_EQ(log.back().fault, FaultNone);
    }
}

// REQ-BS-013: the fan must run at the end of the pre-purge, otherwise the gas valve is not opened
TEST(BurnerSequence, FanNotRunningBlocksIgnition) {
    Params p; BurnerSequence seq(p);
    std::vector<Outputs> log;
    auto ch = run(seq, p, 20, [](double) { return heat(); }, &log, 1e9, 0.0);   // the fan never turns
    ASSERT_EQ(ch.size(), 3u);
    EXPECT_EQ(ch[0].state, 0); EXPECT_EQ(ch[1].state, 1); EXPECT_EQ(ch[2].state, 6);
    EXPECT_NEAR(ch[2].t - ch[1].t, p.tprepurge, 0.25);
    EXPECT_EQ(log.back().fault, FaultFan);
    double gasMax = 0; for (const auto& o : log) gasMax = std::max(gasMax, o.gas);
    EXPECT_EQ(gasMax, 0.0);
}

// REQ-BS-014: the fan stops while the burner runs: lockout after the debounce time
TEST(BurnerSequence, FanStopsInRun) {
    Params p; BurnerSequence seq(p);
    std::vector<Outputs> log;
    auto ch = run(seq, p, 130, [](double) { return heat(); }, &log, 1e9, 100.0);
    EXPECT_EQ(ch.back().state, 6);
    EXPECT_EQ(log.back().fault, FaultFan);
    EXPECT_GE(ch.back().t - 100.0, p.ndeb * p.Ts);        // not faster than the debounce time
    EXPECT_LE(ch.back().t - 100.0, 2.0);
    EXPECT_EQ(log.back().gas, 0);
}

TEST(BurnerSequence, FanDipShorterThanDebounceIsIgnored) {
    Params p; BurnerSequence seq(p);
    run(seq, p, 20, [](double) { return heat(); });       // the chart is in Run now
    ASSERT_EQ(seq.state(), State::Run);
    Inputs in = heat();
    in.fanrpm = 0;
    for (int i = 0; i < p.ndeb - 1; ++i) seq.step(in);     // 0.9 s too slow
    in.fanrpm = 3000;
    for (int i = 0; i < 20; ++i) seq.step(in);
    EXPECT_EQ(seq.state(), State::Run);
    EXPECT_EQ(seq.outputs().fault, FaultNone);
    in.fanrpm = 0;
    for (int i = 0; i < p.ndeb + 1; ++i) seq.step(in);     // 1 s and more: lockout
    EXPECT_EQ(seq.state(), State::Lockout);
    EXPECT_EQ(seq.outputs().fault, FaultFan);
}

// REQ-BS-015: a flame signal with the gas closed (here in Idle) leads to lockout after the debounce time
TEST(BurnerSequence, FlameWithoutGasInIdleLocks) {
    Params p; BurnerSequence seq(p);
    std::vector<Outputs> log;
    auto ch = run(seq, p, 100, [](double) { return heat(0); }, &log, 50.0);   // no heat demand, flame signal from 50 s
    ASSERT_EQ(ch.size(), 2u);
    EXPECT_EQ(ch[0].state, 0); EXPECT_EQ(ch[1].state, 6);
    EXPECT_NEAR(ch[1].t - 50.0, p.ndeb * p.Ts, 0.25);
    EXPECT_EQ(log.back().fault, FaultFalseFlame);
    EXPECT_EQ(log.back().gas, 0);
}

// REQ-BS-016: water pressure too low from the start, the burner does not start (not a lockout)
TEST(BurnerSequence, LowPressureBlocksStart) {
    Params p; BurnerSequence seq(p);
    std::vector<Outputs> log;
    auto ch = run(seq, p, 30, [](double) { Inputs in = heat(); in.pwater = 0.3; return in; }, &log);
    ASSERT_EQ(ch.size(), 1u);
    EXPECT_EQ(ch[0].state, 0);
    EXPECT_EQ(log.back().fault, FaultPressure);
    double gasMax = 0; for (const auto& o : log) gasMax = std::max(gasMax, o.gas);
    EXPECT_EQ(gasMax, 0.0);
}

// REQ-BS-017 and REQ-BS-018: water pressure leaves the allowed range while the burner runs
static void pressureLostInRun(double pbad) {
    Params p; BurnerSequence seq(p);
    std::vector<Outputs> log;
    auto ch = run(seq, p, 130, [pbad](double t) { Inputs in = heat(); in.pwater = (t >= 100.0) ? pbad : 1.5; return in; }, &log);
    double tstop = -1;
    for (const auto& c : ch) if (c.state == 4 && c.t > 100.0) { tstop = c.t; break; }
    ASSERT_GT(tstop, 0.0);
    EXPECT_GE(tstop - 100.0, 0.8);
    EXPECT_LE(tstop - 100.0, 1.5);                                   // debounce time (1 s)
    for (const auto& c : ch) EXPECT_NE(c.state, 6);                  // no lockout
    EXPECT_EQ(log.back().fault, FaultPressure);
    EXPECT_EQ(log.back().gas, 0);
}
TEST(BurnerSequence, LowPressureStopsBurner)  { pressureLostInRun(0.3); }
TEST(BurnerSequence, HighPressureStopsBurner) { pressureLostInRun(3.0); }

// The burner starts again only when the pressure is back inside the start band (hysteresis);
// the fault goes away with the pressure
TEST(BurnerSequence, PressureHysteresisAndRecovery) {
    Params p; BurnerSequence seq(p);
    std::vector<Outputs> log;
    auto ch = run(seq, p, 400, [](double t) {
        Inputs in = heat();
        in.pwater = (t < 100.0) ? 1.5 : (t < 120.0) ? 0.3 : (t < 200.0) ? 0.6 : 1.5;   // 0.6 bar: above the stop, below the start limit
        return in; }, &log);
    for (const auto& c : ch) {
        if (c.state == 1) { EXPECT_TRUE(c.t < 100.0 || c.t >= 200.0); }   // no start while 0.3 ... 0.6 bar
    }
    EXPECT_EQ(log[1500].fault, FaultPressure);                                             // at 150 s: still in the anti-cycling hold
    EXPECT_EQ(log[1500].stateid, 5);
    EXPECT_EQ(log[1800].fault, FaultPressure);                                             // at 180 s: Idle, blocked by the pressure (0.6 bar)
    EXPECT_EQ(log[1800].stateid, 0);
    EXPECT_EQ(log[2100].fault, FaultNone);                                                 // at 210 s: pressure ok, burning again
    EXPECT_EQ(log[2100].stateid == 1 || log[2100].stateid == 2 || log[2100].stateid == 3, true);
}

// a short pressure dip (shorter than the debounce time) is ignored
TEST(BurnerSequence, ShortPressureDipIsIgnored) {
    Params p; BurnerSequence seq(p);
    std::vector<Outputs> log;
    run(seq, p, 40, [](double t) { Inputs in = heat(); in.pwater = (t >= 20.0 && t < 20.5) ? 0.2 : 1.5; return in; }, &log);
    EXPECT_EQ(log.back().stateid, 3);
    EXPECT_EQ(log.back().fault, FaultNone);
}

// the pressure is lost during the pre-purge: back to Idle, the gas was never opened
TEST(BurnerSequence, PressureLostInPrePurgeReturnsToIdle) {
    Params p; BurnerSequence seq(p);
    std::vector<Outputs> log;
    auto ch = run(seq, p, 20, [](double t) { Inputs in = heat(); in.pwater = (t >= 2.0) ? 0.3 : 1.5; return in; }, &log);
    ASSERT_EQ(ch.size(), 3u);
    EXPECT_EQ(ch[0].state, 0); EXPECT_EQ(ch[1].state, 1); EXPECT_EQ(ch[2].state, 0);
    double gasMax = 0; for (const auto& o : log) gasMax = std::max(gasMax, o.gas);
    EXPECT_EQ(gasMax, 0.0);
}

// REQ-BS-019: the hardware limiter (STB) trips: lockout at once, from every state
TEST(BurnerSequence, StbLocksAtOnce) {
    Params p; BurnerSequence seq(p);
    std::vector<Outputs> log;
    auto ch = run(seq, p, 130, [](double t) { Inputs in = heat(); in.stb = (t >= 100.0) ? 1 : 0; return in; }, &log);
    EXPECT_EQ(ch.back().state, 6);
    EXPECT_LE(ch.back().t - 100.0, 0.15);
    EXPECT_EQ(log.back().fault, FaultStb);
    EXPECT_EQ(log.back().gas, 0);
    BurnerSequence seq2(p);                                              // also when the burner is idle
    std::vector<Outputs> log2;
    auto ch2 = run(seq2, p, 30, [](double t) { Inputs in = heat(0); in.stb = (t >= 10.0) ? 1 : 0; return in; }, &log2);
    EXPECT_EQ(ch2.back().state, 6);
    EXPECT_EQ(log2.back().fault, FaultStb);
}

// REQ-BS-020: a reset does not release the lockout while the STB is open; after the STB has closed a
// new rising edge of the reset input does
TEST(BurnerSequence, StbBlocksReset) {
    Params p; BurnerSequence seq(p);
    std::vector<Outputs> log;
    run(seq, p, 170, [](double t) {
        Inputs in = heat();
        in.stb = (t >= 100.0 && t < 150.0) ? 1 : 0;
        in.rst = ((t >= 130.0 && t < 140.0) || t >= 160.0) ? 1 : 0;      // pulse while the STB is open, edge after it closed
        return in; }, &log);
    EXPECT_EQ(log[1450].stateid, 6);                                      // 145 s: reset at 130 s was ignored
    EXPECT_EQ(log[1450].fault, FaultStb);
    EXPECT_NE(log[1650].stateid, 6);                                      // 165 s: released by the edge at 160 s
}

// REQ-BS-021: in Run the flow temperature reads far below the return temperature: lockout after the
// debounce time (1 s), fault 9. Small differences and states other than Run are not affected.
TEST(BurnerSequence, PlausibilityLocksAfterDebounce) {
    Params p; BurnerSequence seq(p);
    std::vector<Outputs> log;
    auto ch = run(seq, p, 130, [](double t) {
        Inputs in = heat(5000, 40);
        if (t >= 100.0) in.Tflow = 20;                                  // reads 20 K below the return (Tret = 40 degC)
        in.Tret = 40;
        return in; }, &log);
    EXPECT_EQ(ch.back().state, 6);
    EXPECT_GE(ch.back().t - 100.0, 0.9);
    EXPECT_LE(ch.back().t - 100.0, 1.3);
    EXPECT_EQ(log.back().fault, FaultPlausibility);
    EXPECT_EQ(log.back().gas, 0);
}

TEST(BurnerSequence, PlausibilityIgnoresSmallDifferenceAndOtherStates) {
    Params p;
    {   // 3 K below the return: within the 5 K tolerance
        BurnerSequence seq(p);
        std::vector<Outputs> log;
        run(seq, p, 60, [](double) { Inputs in = heat(5000, 40); in.Tret = 43; return in; }, &log);
        EXPECT_EQ(log.back().stateid, 3);
        EXPECT_EQ(log.back().fault, FaultNone);
    }
    {   // 20 K below the return, but the burner is not running (no heat request): no fault
        BurnerSequence seq(p);
        std::vector<Outputs> log;
        run(seq, p, 20, [](double) { Inputs in = heat(0, 20); in.Tret = 40; return in; }, &log);
        EXPECT_EQ(log.back().stateid, 0);
        EXPECT_EQ(log.back().fault, FaultNone);
    }
    {   // a short dip in Run (0.5 s) is debounced
        BurnerSequence seq(p);
        std::vector<Outputs> log;
        run(seq, p, 40, [](double t) { Inputs in = heat(5000, (t >= 20.0 && t < 20.5) ? 20 : 40); in.Tret = 40; return in; }, &log);
        EXPECT_EQ(log.back().stateid, 3);
    }
}

// REQ-BS-022: the pump is off at the start and runs from the heat request on, in PrePurge, Ignition and Run
TEST(BurnerSequence, PumpRunsWithTheRequest) {
    Params p; BurnerSequence seq(p);
    std::vector<Outputs> log;
    run(seq, p, 60, [](double) { return heat0(); }, &log);
    EXPECT_EQ(log.front().pump, 0.0);
    for (const auto& o : log) {
        if (o.stateid >= 1 && o.stateid <= 3) { EXPECT_EQ(o.pump, 1.0); }
    }
}

// REQ-BS-029: with Tflow - Tret staying high (heat(): 10 K) the overrun runs the maximum tpumpoverrun (120 s)
TEST(BurnerSequence, PumpOverrunAfterTheBurn) {
    Params p; BurnerSequence seq(p);
    std::vector<Outputs> log;
    run(seq, p, 300, [](double t) { return heat0(t < 60.0 ? 5000 : 0); }, &log);   // the request ends at 60 s, gas closes at about 60 s
    EXPECT_EQ(log[1700].pump, 1.0);                                              // 170 s: still in the overrun
    EXPECT_EQ(log[1900].pump, 0.0);                                              // 190 s: overrun over
}

// REQ-BS-030: after a lockout the pump also runs for the overrun time (STB: always the full time),
// a heat request does not extend it
TEST(BurnerSequence, PumpOverrunAfterLockout) {
    Params p; BurnerSequence seq(p);                                             // pump requested: Lockout ignores pumpreq
    std::vector<Outputs> log;
    run(seq, p, 320, [](double t) { Inputs in = heat(); in.stb = (t >= 100.0) ? 1 : 0; return in; }, &log);
    EXPECT_EQ(log[2150].pump, 1.0);                                              // 215 s: 115 s after the lockout
    EXPECT_EQ(log[2250].pump, 0.0);                                              // 225 s: 125 s after the lockout
}

// index of the first logged sample with the given state (log.size() if never)
static size_t firstState(const std::vector<Outputs>& log, int state) {
    for (size_t k = 0; k < log.size(); ++k) if (log[k].stateid == state) return k;
    return log.size();
}

// index of the first logged sample from k0 on with the pump off (log.size() if never)
static size_t pumpOffFrom(const std::vector<Outputs>& log, size_t k0) {
    for (size_t k = k0; k < log.size(); ++k) if (log[k].pump == 0.0) return k;
    return log.size();
}

// REQ-BS-023: Tflow - Tret below dTpo: the overrun ends after exactly tpomin (60 s), and it stays off when the
// difference rises again (latched: with the pump off the temperatures say nothing about the heat exchanger)
TEST(BurnerSequence, OverrunEndsAfterMinimumWhenHeatIsGone) {
    Params p; BurnerSequence seq(p);
    std::vector<Outputs> log;
    run(seq, p, 300, [](double t) {
        Inputs in = heat0(t < 60.0 ? 5000 : 0);
        in.Tret = (t >= 60.0 && t < 140.0) ? in.Tflow - 1 : in.Tflow - 10;          // 1 K after the burn, 10 K again from 140 s
        return in; }, &log);
    const size_t kg = firstState(log, 4);                                        // gas closed (PostPurge)
    ASSERT_LT(kg, log.size());
    const size_t koff = pumpOffFrom(log, kg);
    ASSERT_LT(koff, log.size());
    EXPECT_NEAR((koff - kg) * p.Ts, p.tpomin, 0.15);
    for (size_t k = koff; k < log.size(); ++k) EXPECT_EQ(log[k].pump, 0.0) << k;
}

// REQ-BS-023: a dip of Tflow - Tret below dTpo shorter than the debounce time does not end the overrun,
// one that lasts 1 s does (after tpomin)
TEST(BurnerSequence, OverrunDtDipIsDebounced) {
    Params p; BurnerSequence seq(p);
    std::vector<Outputs> log;
    run(seq, p, 300, [](double t) {
        Inputs in = heat0(t < 60.0 ? 5000 : 0);                                   // 10 K, the gas closes at about 60 s
        if ((t >= 140.0 && t < 140.5) || t >= 160.0) in.Tret = in.Tflow - 1;   // 0.5 s dip at 140 s, low from 160 s
        return in; }, &log);
    const size_t kg = firstState(log, 4);
    const size_t koff = pumpOffFrom(log, kg);
    ASSERT_LT(koff, log.size());
    EXPECT_NEAR(koff * p.Ts, 161.0, 0.15);                                       // 160 s + 1 s debounce, not 141 s
}

// REQ-BS-030: after a lockout with fault 1, 2, 8 or 9 the overrun runs the full time although Tflow - Tret is small;
// after other faults (here 4, flame loss) the dT rule ends it after tpomin
TEST(BurnerSequence, OverrunAfterLockoutDependsOnTheFault) {
    struct Case { const char* name; int fault; double expect; };
    for (const Case c : {Case{"flame loss", FaultFlameLoss, 60.0}, Case{"STB", FaultStb, 120.0},
                         Case{"over-temperature", FaultOverTemp, 120.0}}) {
        Params p; p.Tstb = 50; BurnerSequence seq(p);
        std::vector<Outputs> log;
        run(seq, p, 300, [&](double t) {
            Inputs in = heat(5000, (c.fault == FaultOverTemp && t >= 100.0) ? 60 : 40);
            in.Tret = in.Tflow - 1;                                              // small difference all the time
            if (c.fault == FaultFlameLoss && t >= 100.0) in.flameok = 0;
            if (c.fault == FaultStb && t >= 100.0) in.stb = 1;
            return in; }, &log);
        const size_t kl = firstState(log, 6);
        ASSERT_LT(kl, log.size()) << c.name;
        EXPECT_EQ(log[kl].fault, c.fault) << c.name;
        const size_t koff = pumpOffFrom(log, kl);
        ASSERT_LT(koff, log.size()) << c.name;
        EXPECT_NEAR((koff - kl) * p.Ts, c.expect, 0.15) << c.name;
    }
}

// REQ-BS-028: with CH enabled the pump runs in every state of Operation, also without a heat request
// (Idle, Wait); with CH off the same profile stops the pump after the overrun
TEST(BurnerSequence, PumpRunsAllTheTimeWithChEnabled) {
    for (double chen : {1.0, 0.0}) {                                            // pump request of the mode manager
        Params p; BurnerSequence seq(p);
        std::vector<Outputs> log;
        run(seq, p, 400, [chen](double t) { Inputs in = heat(t < 60.0 ? 5000 : 0); in.pumpreq = chen; return in; }, &log);   // request ends at 60 s
        EXPECT_EQ(log.front().pump, 0.0) << chen;                                    // first sample: Operation entry
        EXPECT_EQ(log[1].pump, 1.0) << chen;                                         // Idle with request
        EXPECT_EQ(log[3500].stateid, 0) << chen;                                     // 350 s: Idle, no request
        EXPECT_EQ(log[3500].pump, chen) << chen;                                     // on only with CH enabled
    }
}

// REQ-BS-024: the pump fails while the burner runs: no flow feedback for the debounce time
// (plus the one-sample delay of the feedback) -> lockout, fault 10, gas closed
TEST(BurnerSequence, NoCirculationInRunLocks) {
    Params p; BurnerSequence seq(p);
    std::vector<Outputs> log;
    auto ch = run(seq, p, 130, [](double) { return heat(); }, &log, 1e9, 1e9, 100.0);
    EXPECT_EQ(ch.back().state, 6);
    EXPECT_GE(ch.back().t - 100.0, 1.0);
    EXPECT_LE(ch.back().t - 100.0, 1.3);
    EXPECT_EQ(log.back().fault, FaultCirculation);
    EXPECT_EQ(log.back().gas, 0);
    EXPECT_EQ(log.back().pump, 1.0);                                  // the overrun after the lockout still commands the pump
}

// REQ-BS-025: the pump is dead from the start: lockout already in PrePurge, the gas never opens
TEST(BurnerSequence, NoCirculationBeforeIgnitionLocks) {
    Params p; BurnerSequence seq(p);
    std::vector<Outputs> log;
    auto ch = run(seq, p, 30, [](double) { return heat(); }, &log, 1e9, 1e9, 0.0);
    const std::vector<int> expected = {0, 1, 6};
    ASSERT_EQ(ch.size(), expected.size());
    for (size_t i = 0; i < expected.size(); ++i) EXPECT_EQ(ch[i].state, expected[i]) << i;
    EXPECT_EQ(log.back().fault, FaultCirculation);
    for (const auto& o : log) EXPECT_EQ(o.gas, 0);
}

// REQ-BS-024: a flow dip shorter than the debounce time is ignored, and no flow while the pump only
// runs the overrun (PostPurge, Wait, Idle) is not a lockout: the burner is off there
TEST(BurnerSequence, NoCirculationIgnoresShortDipAndOverrun) {
    Params p;
    {   // 0.5 s without flow in Run
        BurnerSequence seq(p);
        std::vector<Outputs> log;
        run(seq, p, 40, [](double) { return heat(); }, &log, 1e9, 1e9, 20.0, 20.5);
        EXPECT_EQ(log.back().stateid, 3);
        EXPECT_EQ(log.back().fault, FaultNone);
    }
    {   // the request ends at 60 s, the pump fails at 80 s during the overrun (CH off: overrun only)
        Params q = p;
        BurnerSequence seq(q);
        std::vector<Outputs> log;
        run(seq, q, 150, [](double t) { return heat0(t < 60.0 ? 5000 : 0); }, &log, 1e9, 1e9, 80.0);
        for (const auto& o : log) EXPECT_NE(o.stateid, 6);
        EXPECT_EQ(log.back().fault, FaultNone);
    }
    {   // the first sample after the pump is switched on has no flow yet (delayed feedback): no count
        BurnerSequence seq(p);
        Inputs in = heat(); in.flowfb = 0;
        in.flameok = 0;                                               // no flame model here: no flame signal with the gas closed
        seq.step(in);                                                 // initialisation
        seq.step(in);                                                 // Idle -> PrePurge, pump command 1
        for (int k = 0; k < p.ndeb - 1; ++k) seq.step(in);            // ndeb - 1 samples without flow
        in.flowfb = 1;
        for (int k = 0; k < 30; ++k) seq.step(in);
        EXPECT_EQ(seq.outputs().stateid, 1);                          // still purging, no lockout
        EXPECT_EQ(seq.outputs().fault, FaultNone);
    }
}

// Runs the chart for T seconds with the flow feedback given directly by `inputs(t)` (no pump model).
// The flame follows the gas of the previous sample, the fan speed is constant (from `inputs`).
template <class F>
std::vector<Outputs> runFlow(BurnerSequence& seq, const Params& p, double T, F inputs) {
    std::vector<Outputs> log;
    const long n = static_cast<long>(T / p.Ts + 0.5);
    double gasPrev = 0.0;
    for (long k = 0; k <= n; ++k) {
        Inputs in = inputs(k * p.Ts);
        in.flameok = (in.flameok > 0 && gasPrev > 0) ? 1.0 : 0.0;
        const Outputs o = seq.step(in);
        gasPrev = o.gas;
        log.push_back(o);
    }
    return log;
}

// REQ-BS-026, REQ-BS-027: no flow while the pump runs with the burner off (overrun) is counted as an event
// (1 s debounce, once per no-flow period). From the nflowwarn-th event (3) on the fault output shows the
// warning 11; the chart does not lock and the burner still starts. The count survives a lockout and reset.
TEST(BurnerSequence, OverrunNoFlowWarningAfterThreeEvents) {
    Params p; BurnerSequence seq(p);
    // heat request until 20 s: Run, gas closed at about 36 s (tminon), overrun until about 156 s (dT 10 K: maximum).
    // No-flow periods in the overrun: 0.5 s at 45 s (too short), 5 s at 50 s (one event), 1.5 s at 60 s
    // and at 70 s. Heat request again from 220 s (pump healthy). STB trips at 300 s, closes at 305 s,
    // reset pulse at 310 s.
    auto log = runFlow(seq, p, 400, [](double t) {
        Inputs in; in.Tflow = 40; in.Tret = 30; in.flameok = 1; in.fanrpm = 3000; in.pwater = 1.5;
        in.Qreq = (t < 20.0 || t >= 220.0) ? 5000 : 0;
        const bool noflow = (t >= 45.0 && t < 45.5) || (t >= 50.0 && t < 55.0) || (t >= 60.0 && t < 61.5) || (t >= 70.0 && t < 71.5);
        in.flowfb = noflow ? 0 : 1;
        in.stb = (t >= 300.0 && t < 305.0) ? 1 : 0;
        in.rst = (t >= 310.0 && t < 311.0) ? 1 : 0;
        return in; });
    auto at = [&](double t) { return log[static_cast<size_t>(t / p.Ts + 0.5)]; };
    EXPECT_EQ(at(44.0).stateid, 4);                               // gas closed at 36.1 s: the no-flow periods are in
    EXPECT_EQ(at(50.0).stateid, 5);                               // the overrun (PostPurge, then Wait)
    EXPECT_EQ(at(48.0).fault, FaultNone);                         // 0.5 s dip: no event
    EXPECT_EQ(at(58.0).fault, FaultNone);                         // 5 s without flow: one event only
    EXPECT_EQ(at(65.0).fault, FaultNone);                         // second event: no warning yet
    EXPECT_EQ(at(70.8).fault, FaultNone);                         // third period, but not yet 1 s long
    EXPECT_EQ(at(71.0).fault, FaultFlowWarning);                  // third event (10th sample at 70.9 s): warning
    for (size_t k = 0; k < 3000; ++k) ASSERT_NE(log[k].stateid, 6) << k;    // never a lockout before the STB trips (300 s)
    EXPECT_EQ(at(250.0).stateid, 3);                              // the burner still starts and runs
    EXPECT_EQ(at(250.0).fault, FaultFlowWarning);                 // with the warning shown
    EXPECT_EQ(at(302.0).fault, FaultStb);                         // a lockout shows its own code
    EXPECT_NE(at(320.0).stateid, 6);                              // released by the reset
    EXPECT_EQ(at(320.0).fault, FaultFlowWarning);                 // the warning is back: kept since power-up
}

TEST(BurnerSequence, OverrunNoFlowTwoEventsGiveNoWarningAndPressureHasPriority) {
    Params p;
    {   // two events only
        BurnerSequence seq(p);
        auto log = runFlow(seq, p, 100, [](double t) {
            Inputs in; in.Tflow = 40; in.Tret = 30; in.flameok = 1; in.fanrpm = 3000; in.pwater = 1.5;
            in.Qreq = (t < 20.0) ? 5000 : 0;
            in.flowfb = ((t >= 50.0 && t < 52.0) || (t >= 60.0 && t < 62.0)) ? 0 : 1;
            return in; });
        for (const auto& o : log) { EXPECT_EQ(o.fault, FaultNone); EXPECT_NE(o.stateid, 6); }
    }
    {   // warning active, then the water pressure drops: the fault output shows 7, back to 11 after it recovers
        Params q = p; q.nflowwarn = 1;
        BurnerSequence seq(q);
        auto log = runFlow(seq, q, 120, [](double t) {
            Inputs in; in.Tflow = 40; in.Tret = 30; in.flameok = 1; in.fanrpm = 3000;
            in.Qreq = (t < 20.0) ? 5000 : 0;
            in.flowfb = (t >= 50.0 && t < 52.0) ? 0 : 1;
            in.pwater = (t >= 80.0 && t < 90.0) ? 0.3 : 1.5;
            return in; });
        EXPECT_EQ(log[700].fault, FaultFlowWarning);              // 70 s
        EXPECT_EQ(log[850].fault, FaultPressure);                 // 85 s
        EXPECT_EQ(log[1100].fault, FaultFlowWarning);             // 110 s
    }
}

// REQ-BS-009: a short glitch of the over-temperature or sensor condition does not lock the chart,
// a condition that lasts for the debounce time does (here 1 s = 10 samples)
TEST(BurnerSequence, DebounceIgnoresShortGlitch) {
    Params p; p.Tstb = 50;
    {
        BurnerSequence seq(p);
        std::vector<Outputs> log;
        run(seq, p, 40, [](double t) { return heat(5000, (t >= 20.0 && t < 20.5) ? 60 : 40); }, &log);   // 0.5 s over the limit
        EXPECT_EQ(log.back().stateid, 3);
        EXPECT_EQ(log.back().fault, FaultNone);
    }
    {
        BurnerSequence seq(p);
        std::vector<Outputs> log;
        run(seq, p, 40, [](double t) { return heat(5000, (t >= 20.0 && t < 20.5) ? 200 : 40); }, &log);  // 0.5 s outside the sensor range
        EXPECT_EQ(log.back().stateid, 3);
        EXPECT_EQ(log.back().fault, FaultNone);
    }
}

TEST(BurnerSequence, DebounceLocksAfterDebounceTime) {
    Params p; p.Tstb = 50;
    BurnerSequence seq(p);
    std::vector<Outputs> log;
    auto ch = run(seq, p, 40, [](double t) { return heat(5000, t >= 20.0 ? 60 : 40); }, &log);
    EXPECT_EQ(log.back().fault, FaultOverTemp);
    EXPECT_EQ(ch.back().state, 6);
    EXPECT_NEAR(ch.back().t - 20.0, p.ndeb * p.Ts, 0.15);      // lockout one debounce time after the onset
}

TEST(BurnerSequence, DebounceCounterRestartsAfterInterruption) {
    Params p; p.Tstb = 50;
    BurnerSequence seq(p);
    std::vector<Outputs> log;
    // 0.8 s over the limit, one good sample, 0.8 s over the limit again: never 1 s in a row
    run(seq, p, 40, [](double t) { return heat(5000, ((t >= 20.0 && t < 20.8) || (t >= 20.9 && t < 21.7)) ? 60 : 40); }, &log);
    EXPECT_EQ(log.back().stateid, 3);
}

// REQ-BS-007
TEST(BurnerSequence, SensorOutOfRange) {
    Params p; BurnerSequence seq(p);
    std::vector<Outputs> log;
    run(seq, p, 10, [](double t) { return heat(5000, t < 5 ? 40 : 140); }, &log);
    EXPECT_EQ(log.back().stateid, 6);
    EXPECT_EQ(log.back().fault, FaultSensor);
}

// REQ-BS-008
TEST(BurnerSequence, ResetLeavesLockout) {
    Params p; BurnerSequence seq(p);
    std::vector<Outputs> log;
    auto ch = run(seq, p, 40, [](double t) {
        Inputs in = heat(); in.flameok = (t < 20) ? 1 : 0; in.rst = (t >= 30) ? 1 : 0; return in; }, &log);
    bool lock = false, left = false;
    for (const auto& c : ch) {
        if (c.state == 6) lock = true;
        else if (lock && !left) { left = true; EXPECT_NEAR(c.t, 30.0, 0.5); }   // first change after the lockout
    }
    EXPECT_TRUE(lock); EXPECT_TRUE(left);
}

// REQ-BS-010: a reset acts on the rising edge only. A reset input that is already 1 when the
// lockout starts (stuck button) does not release it
TEST(BurnerSequence, ResetNeedsRisingEdge) {
    Params p; BurnerSequence seq(p);
    std::vector<Outputs> log;
    // flame lost at 20 s, reset input high from the start: stays locked
    auto ch = run(seq, p, 29, [](double t) { Inputs in = heat(); in.flameok = (t < 20) ? 1 : 0; in.rst = 1; return in; }, &log);
    EXPECT_EQ(ch.back().state, 6);
    // the input falls and rises again: now the lockout is released
    BurnerSequence seq2(p);
    ch = run(seq2, p, 40, [](double t) {
        Inputs in = heat(); in.flameok = (t < 20) ? 1 : 0; in.rst = (t < 25 || t >= 35) ? 1 : 0; return in; }, &log);
    bool lock = false; double tleave = -1;
    for (const auto& c : ch) { if (c.state == 6) lock = true; else if (lock && tleave < 0) tleave = c.t; }
    EXPECT_NEAR(tleave, 35.0, 0.25);
}

// REQ-BS-011: at most nrstmax resets, then the lockout is permanent
TEST(BurnerSequence, ResetLimit) {
    Params p; BurnerSequence seq(p);
    // no flame at all (ignition failure each time), 2 s reset pulse every 20 s from 30 s on
    auto ch = run(seq, p, 400, [](double t) {
        Inputs in = heat(); in.flameok = 0; in.rst = (t >= 30 && std::fmod(t - 30, 20.0) < 2.0) ? 1 : 0; return in; });
    int resets = 0;
    for (size_t j = 1; j < ch.size(); ++j) if (ch[j - 1].state == 6 && ch[j].state != 6) ++resets;
    EXPECT_EQ(resets, p.nrstmax);
    EXPECT_EQ(ch.back().state, 6);
}

// Run state power limits
TEST(BurnerSequence, RunPowerLimits) {
    Params p;
    auto stateRun = [&](double Qreq, double Tflow, double Tret) {
        BurnerSequence seq(p);
        Outputs o;
        double gasPrev = 0.0;
        for (long k = 0; k < 121; ++k) {                                       // reach Run (flame follows the gas)
            Inputs in = heat(Qreq, 40); in.flameok = gasPrev;
            o = seq.step(in); gasPrev = o.gas;
        }
        Inputs in = heat(Qreq, Tflow); in.Tret = Tret; in.flameok = gasPrev;
        return seq.step(in).Qout;
    };
    EXPECT_NEAR(stateRun(5000, 40, 35), 5000, 1e-9);                          // passes through
    EXPECT_NEAR(stateRun(100000, 40, 35), p.Qmax, 1e-9);                      // upper limit
    EXPECT_NEAR(stateRun(1000, 40, 35), p.Qmin, 1e-9);                        // lower limit
    EXPECT_NEAR(stateRun(10000, 92.5, 80), 10000 * 2.5 / 5.0, 1e-9);          // derating above Tlimit
    EXPECT_NEAR(stateRun(10000, 60, 20), p.Qmin, 1e-9);                       // flow - return > dTmax
}

// REQ-BR-001 and REQ-BR-002
TEST(Burner, GasPower) {
    EXPECT_NEAR(gasPower(9750), 10000, 1e-9);
    EXPECT_NEAR(gasPower(20000), 20000 / 0.975, 1e-9);
    EXPECT_NEAR(gasPower(24000), 24600, 1e-9);                       // 24615 W would exceed Qgasmax
    EXPECT_NEAR(gasPower(1e6), 24600, 1e-9);
    EXPECT_NEAR(gasPower(0), 0, 1e-12);
    EXPECT_NEAR(gasPower(-100), 0, 1e-12);
}

TEST(Burner, Efficiency) {
    EXPECT_NEAR(efficiency(20), 1.02, 1e-12);
    EXPECT_NEAR(efficiency(30), 1.02, 1e-12);
    EXPECT_NEAR(efficiency(42.5), 0.9975, 1e-12);
    EXPECT_NEAR(efficiency(55), 0.975, 1e-12);
    EXPECT_NEAR(efficiency(90), 0.975, 1e-12);
    EXPECT_NEAR(heatPower(10000, 30), 10200, 1e-9);
}

// REQ-MM-008: in DHW mode the burner restarts without the anti-cycling wait and stops without the minimum burn time
TEST(BurnerSequence, DhwModeSkipsAntiCyclingAndMinimumBurn) {
    for (double dhw : {0.0, 1.0}) {
        Params p; BurnerSequence seq(p);
        std::vector<Outputs> log;
        // request 0 ... 20 s (shorter than tminon = 30 s), again from 40 s
        auto ch = run(seq, p, 200, [dhw](double t) {
            Inputs in = heat((t < 20.0 || t >= 40.0) ? 5000 : 0); in.dhwmode = dhw; return in; }, &log);
        const size_t kr = firstState(log, 3);                                    // first Run
        size_t kp = log.size(), ki = log.size();
        for (size_t k = kr; k < log.size(); ++k) if (log[k].stateid == 4) { kp = k; break; }
        for (size_t k = kp; k < log.size(); ++k) if (log[k].stateid == 1) { ki = k; break; }   // next PrePurge
        ASSERT_LT(ki, log.size()) << dhw;
        if (dhw > 0) {
            EXPECT_NEAR(kp * p.Ts, 20.0, 0.15) << "stop at the end of the request";
            EXPECT_NEAR(ki * p.Ts, 40.0, 0.25) << "restart with the new request";
        } else {
            EXPECT_NEAR((kp - kr) * p.Ts, p.tminon, 0.15) << "minimum burn time";
            EXPECT_GE((ki - kp) * p.Ts, p.tpostpurge + p.tminoff - 0.15) << "post-purge plus anti-cycling";
        }
    }
}

// REQ-BS-031: in DHW mode (and preheat) a return warmer than the flow is no plausibility fault: a hot plate
// heat exchanger heats the cold primary water; in CH mode the same readings still lock out with fault 9
TEST(BurnerSequence, PlausibilityOnlyInChMode) {
    for (double dhw : {1.0, 0.0}) {
        Params p; BurnerSequence seq(p);
        std::vector<Outputs> log;
        run(seq, p, 60, [dhw](double t) {
            Inputs in = heat(5000, 15); in.dhwmode = dhw;
            if (t >= 20.0) in.Tret = 25.0;               // return 10 K above the flow from 20 s
            return in; }, &log);
        if (dhw > 0) { EXPECT_EQ(log.back().stateid, 3); EXPECT_EQ(log.back().fault, FaultNone); }
        else         { EXPECT_EQ(log.back().stateid, 6); EXPECT_EQ(log.back().fault, FaultPlausibility); }
    }
}
