#include "burner_sequence.hpp"

#include <algorithm>
#include <cmath>

namespace boiler {

BurnerSequence::BurnerSequence(const Params& p) : p_(p) {}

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
    state_ = State::Lockout; ticks_ = 0;
    out_.gas = 0; out_.fan = 0; out_.ignitor = 0; out_.Qout = 0; out_.stateid = 6;
}

Outputs BurnerSequence::step(const Inputs& in) {
    if (!started_) {
        // default transitions: Operation (entry: fault = 0), then Idle
        started_ = true;
        out_.fault = FaultNone;
        nOT_ = 0; nSR_ = 0;
        enterIdle();
        return out_;
    }

    if (state_ == State::Lockout) {
        // Lockout -> Operation [rst > 0 && rstprev <= 0 && nrst < nrstmax]{nrst = nrst + 1;}
        // (rising edge only, limited number of resets); default transition of Operation -> Idle
        if (in.rst > 0 && rstprev_ <= 0 && nrst_ < p_.nrstmax) {
            nrst_ += 1;
            out_.fault = FaultNone;
            nOT_ = 0; nSR_ = 0;
            enterIdle();
            return out_;
        }
        rstprev_ = in.rst;       // during action of Lockout
        return out_;
    }

    ticks_ += 1;

    // Outgoing transitions of the superstate Operation: valid from every inner state
    // (the condition counters belong to the previous samples: a fault must have persisted for ndeb samples)
    if (nOT_ >= p_.ndeb) { enterLockout(FaultOverTemp); return out_; }
    if (nSR_ >= p_.ndeb) { enterLockout(FaultSensor);   return out_; }

    // during action of Operation: debounce counters
    if (in.Tflow > p_.Tstb && in.Tflow <= p_.Tsmax) nOT_ += 1; else nOT_ = 0;
    if (in.Tflow < p_.Tsmin || in.Tflow > p_.Tsmax) nSR_ += 1; else nSR_ = 0;
    rstprev_ = in.rst;

    switch (state_) {
    case State::Idle:
        if (in.Qreq > 0) { ntry_ = 0; enterPrePurge(); }
        break;

    case State::PrePurge:
        // the flame signal must be absent before the gas valve opens
        if (after(p_.tprepurge) && in.flameok <= 0) {
            enterIgnition();
        } else if (after(p_.tprepurge) && in.flameok > 0) {
            enterLockout(FaultFalseFlame);
        }
        break;

    case State::Ignition:
        if (in.flameok > 0 && after(p_.tflame)) {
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
        } else if (in.Qreq <= 0 && after(p_.tminon)) {
            enterPostPurge();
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
        if (after(p_.tminoff)) enterIdle();
        break;

    case State::Lockout:
        break;
    }
    return out_;
}

}  // namespace boiler
