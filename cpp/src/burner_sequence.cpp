#include "burner_sequence.hpp"

#include <algorithm>
#include <cmath>

namespace boiler {

BurnerSequence::BurnerSequence(const Params& p) : p_(p) {}

void BurnerSequence::overrunCount(const Inputs& in, bool earlyStop) {
    // pump overrun: count up to the maximum; after the minimum time it ends early (latched by setting the counter
    // to the maximum) once Tflow - Tret has been below dTpo for ndeb samples (the heat has been carried away)
    if (npo_ < ticksFor(p_.tpumpoverrun)) {
        npo_ += 1;
        if (in.Tflow - in.Tret < p_.dTpo) nDTo_ += 1; else nDTo_ = 0;
        if (earlyStop && npo_ >= ticksFor(p_.tpomin) && nDTo_ >= p_.ndeb) npo_ = ticksFor(p_.tpumpoverrun);
    }
}

long BurnerSequence::ticksFor(double seconds) const {
    // after(n, sec): true once n seconds, counted in chart samples, have elapsed
    return static_cast<long>(std::llround(seconds / p_.Ts));
}

void BurnerSequence::enterIdle() {
    state_ = State::Idle; ticks_ = 0;
    out_.fan = 0; out_.gas = 0; out_.ignitor = 0; out_.Qout = 0; out_.stateid = 0;
}

void BurnerSequence::enterPrePurge() {
    state_ = State::PrePurge; ticks_ = 0;
    out_.fan = 1; out_.gas = 0; out_.ignitor = 0; out_.Qout = 0; out_.stateid = 1;
}

void BurnerSequence::enterIgnition() {
    state_ = State::Ignition; ticks_ = 0;
    out_.gas = 1; out_.ignitor = 1; out_.Qout = 0; out_.stateid = 2;
    ntry_ += 1;
}

void BurnerSequence::enterRun() {
    state_ = State::Run; ticks_ = 0;
    out_.ignitor = 0; out_.stateid = 3;
}

void BurnerSequence::enterPostPurge() {
    state_ = State::PostPurge; ticks_ = 0;
    out_.gas = 0; out_.ignitor = 0; out_.Qout = 0; out_.fan = 1; out_.stateid = 4;
}

void BurnerSequence::enterWait() {
    state_ = State::Wait; ticks_ = 0;
    out_.fan = 0; out_.stateid = 5;
}

void BurnerSequence::enterLockout(int faultCode) {
    out_.fault = faultCode;
    state_ = State::Lockout; ticks_ = 0; npo_ = 0; nDTo_ = 0;
    out_.gas = 0; out_.fan = 0; out_.ignitor = 0; out_.Qout = 0; out_.stateid = 6;
}

Outputs BurnerSequence::step(const Inputs& in) {
    if (!started_) {
        // default transitions: Operation (entry: fault = 0), then Idle
        started_ = true;
        out_.fault = FaultNone;
        nOT_ = 0; nSR_ = 0; nFan_ = 0; nFF_ = 0; nP_ = 0; nPl_ = 0; nFl_ = 0; nFo_ = 0; nDTo_ = 0; pok_ = false;
        npo_ = ticksFor(p_.tpumpoverrun);                  // entry of Operation: no overrun running, pump off
        out_.pump = 0;
        enterIdle();
        return out_;
    }

    if (state_ == State::Lockout) {
        // Lockout -> Operation [rst > 0 && rstprev <= 0 && nrst < nrstmax]{nrst = nrst + 1;}
        // (rising edge only, limited number of resets); default transition of Operation -> Idle
        if (in.rst > 0 && rstprev_ <= 0 && nrst_ < p_.nrstmax && in.stb <= 0) {
            nrst_ += 1;
            out_.fault = FaultNone;
            nOT_ = 0; nSR_ = 0; nFan_ = 0; nFF_ = 0; nP_ = 0; nPl_ = 0; nFl_ = 0; nFo_ = 0; nDTo_ = 0; pok_ = false;   // nFoev_ is kept
            npo_ = ticksFor(p_.tpumpoverrun);              // entry of Operation: the overrun after the lockout ends
            out_.pump = 0;                                 // ... and the pump stops in the same sample
            enterIdle();
            return out_;
        }
        // during action of Lockout: the pump keeps running for the overrun time to carry the heat away;
        // after over-temperature, sensor range, STB or plausibility faults the temperatures are not trusted
        // (or the heat must go), so there the overrun always runs the full time
        const bool fullTime = out_.fault == FaultOverTemp || out_.fault == FaultSensor ||
                              out_.fault == FaultStb || out_.fault == FaultPlausibility;
        overrunCount(in, !fullTime);
        out_.pump = (npo_ < ticksFor(p_.tpumpoverrun)) ? 1.0 : 0.0;
        rstprev_ = in.rst;
        return out_;
    }

    ticks_ += 1;

    // Outgoing transitions of the superstate Operation: valid from every inner state
    // (the condition counters belong to the previous samples: a fault must have persisted for ndeb samples)
    if (nOT_ >= p_.ndeb) { enterLockout(FaultOverTemp); return out_; }
    if (nSR_ >= p_.ndeb) { enterLockout(FaultSensor);   return out_; }
    if (nFan_ >= p_.ndeb) { enterLockout(FaultFan);     return out_; }
    if (nFF_ >= p_.ndeb) { enterLockout(FaultFalseFlame); return out_; }
    if (in.stb > 0)      { enterLockout(FaultStb);        return out_; }   // hardware limiter: at once, no debounce
    if (nPl_ >= p_.ndeb) { enterLockout(FaultPlausibility); return out_; }
    if (nFl_ >= p_.ndeb) { enterLockout(FaultCirculation); return out_; }

    // during action of Operation, in the order of the chart label (the counters see the state of the
    // previous sample, and out_.pump is still the previous sample's command until it is updated below)
    if (in.Tflow > p_.Tstb && in.Tflow <= p_.Tsmax) nOT_ += 1; else nOT_ = 0;
    // written as 'not inside' so that a NaN reading also counts as a sensor fault (every comparison with NaN is false)
    if (!(in.Tflow >= p_.Tsmin && in.Tflow <= p_.Tsmax)) nSR_ += 1; else nSR_ = 0;
    // the fan must run while the gas is open or the burner is purging after the burn (Ignition, Run, PostPurge)
    const State s = state_;
    if ((s == State::Ignition || s == State::Run || s == State::PostPurge) && in.fanrpm < p_.rpmok) nFan_ += 1; else nFan_ = 0;
    // no flame signal may be present where the gas is closed (Idle, PrePurge, PostPurge, Wait)
    if ((s == State::Idle || s == State::PrePurge || s == State::PostPurge || s == State::Wait) && in.flameok > 0) nFF_ += 1; else nFF_ = 0;
    // water pressure: out of the stop band for ndeb samples blocks the burner, back inside the start band releases it
    if (in.pwater < p_.pstopmin || in.pwater > p_.pstopmax) nP_ += 1; else nP_ = 0;
    if (nP_ >= p_.ndeb) pok_ = false;
    else if (in.pwater >= p_.pstartmin && in.pwater <= p_.pstartmax) pok_ = true;
    // fault output: 7 while the pressure is not ok (not latching), else warning 11 after repeated
    // no-flow events with the burner off (uses the event count of the previous sample), else 0
    if (!pok_) out_.fault = FaultPressure;
    else if (nFoev_ >= p_.nflowwarn) out_.fault = FaultFlowWarning;
    else out_.fault = FaultNone;
    // plausibility: while the burner runs the flow temperature cannot be far below the return temperature
    // plausibility only in CH mode: in DHW mode the return comes from the plate heat exchanger and may be warmer
    if (s == State::Run && in.dhwmode <= 0 && in.Tflow < in.Tret - p_.dTpl) nPl_ += 1; else nPl_ = 0;
    // circulation: the pump was commanded on (previous sample, like the one-sample delayed flow feedback)
    // while the burner purges, ignites or runs, but no flow is seen
    if ((s == State::PrePurge || s == State::Ignition || s == State::Run) && out_.pump > 0 && in.flowfb < 0.5) nFl_ += 1; else nFl_ = 0;
    // the same with the burner off (pump overrun): no lockout, an event is counted once per no-flow period
    if ((s == State::Idle || s == State::PostPurge || s == State::Wait) && out_.pump > 0 && in.flowfb < 0.5) {
        if (nFo_ <= p_.ndeb) nFo_ += 1;
        if (nFo_ == p_.ndeb) nFoev_ += 1;
    } else {
        nFo_ = 0;
    }
    // pump: runs all the time while CH is enabled (the sensor must see circulating water to detect a heat demand),
    // otherwise while there is a heat request, and for the overrun time after the gas was closed
    // (at least tpomin, then until Tflow - Tret < dTpo, at most tpumpoverrun)
    if (s == State::Ignition || s == State::Run) { npo_ = 0; nDTo_ = 0; }
    else { overrunCount(in, true); }
    out_.pump = (in.pumpreq > 0 || in.Qreq > 0 || npo_ < ticksFor(p_.tpumpoverrun)) ? 1.0 : 0.0;
    rstprev_ = in.rst;

    switch (state_) {
    case State::Idle:
        if (in.Qreq > 0 && pok_) { ntry_ = 0; enterPrePurge(); }
        break;

    case State::PrePurge:
        // at the end of the pre-purge the flame signal must be absent and the fan must run
        if (!pok_) {
            enterIdle();                                   // water pressure lost: nothing to purge, gas is closed
        } else if (after(p_.tprepurge) && in.flameok <= 0 && in.fanrpm >= p_.rpmok) {
            enterIgnition();
        } else if (after(p_.tprepurge) && in.flameok > 0) {
            enterLockout(FaultFalseFlame);
        } else if (after(p_.tprepurge) && in.flameok <= 0 && in.fanrpm < p_.rpmok) {
            enterLockout(FaultFan);
        }
        break;

    case State::Ignition:
        if (!pok_) {
            enterPostPurge();                              // water pressure lost: close the gas, purge
        } else if (in.flameok > 0 && after(p_.tflame)) {
            enterRun();
        } else if (in.flameok <= 0 && after(p_.tignsafety) && ntry_ < p_.nmax) {
            enterPrePurge();
        } else if (in.flameok <= 0 && after(p_.tignsafety) && ntry_ >= p_.nmax) {
            enterLockout(FaultIgnition);
        }
        break;

    case State::Run:
        if (in.flameok <= 0) {
            enterLockout(FaultFlameLoss);
        } else if ((in.Qreq <= 0 && (after(p_.tminon) || in.dhwmode > 0)) || !pok_) {
            enterPostPurge();                              // request ends, or the water pressure is lost
        } else {
            // during action
            double q = in.Qreq;
            if (in.Tflow > p_.Tlimit) q = in.Qreq * (p_.Tstb - in.Tflow) / (p_.Tstb - p_.Tlimit);
            if (in.Tflow - in.Tret > p_.dTmax) q = p_.Qmin;
            out_.Qout = std::min(std::max(q, p_.Qmin), p_.Qmax);
        }
        break;

    case State::PostPurge:
        if (after(p_.tpostpurge)) enterWait();
        break;

    case State::Wait:
        if (after(p_.tminoff) || in.dhwmode > 0) enterIdle();   // DHW: no anti-cycling wait
        break;

    case State::Lockout:
        break;
    }
    return out_;
}

}  // namespace boiler
