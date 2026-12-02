// controllers.hpp
// Application layer controllers of the control software (Simulink: Control Software subsystem of boiler_system.slx):
//   SetpointGenerator  flow temperature setpoint by hcmode (fixed, heating curve, room cascade)
//   ChController       heating PI with burner hysteresis (model reference Controller.slx)
//   DhwController      hot water PI with flow feed-forward and hysteresis (DHWController subsystem)
//   ChDemand           heating demand by hcmode (summer switch, room thermostat contact)
// All run at the control sample time Ts = 0.1 s; the room PI of the setpoint generator runs at Tsr = 1 s.
#pragma once

#include <cmath>

#include "control_blocks.hpp"

namespace boiler {

struct ControlParams {
    double Ts = 0.1;          // s, control sample time
    // power limits of the burner
    double Qmin = 2400.0;     // W
    double Qmax = 24000.0;    // W
    // setpoint generator
    int    hcmode = 1;        // 1 fixed setpoint, 2 heating curve, 3 room temperature control
    double Tflowmin = 30.0;   // degC
    double Tflowmax = 75.0;   // degC
    double hcx[5] = {-15.0, -5.0, 5.0, 15.0, 20.0};   // degC outdoor
    double hcy[5] = {75.0, 62.0, 49.0, 36.0, 30.0};   // degC flow setpoint
    double Troomset = 21.0;   // degC
    double Kpr = 10.0, Kir = 0.002, Ktr = 0.5, Tsr = 1.0;   // room PI
    // heating controller
    double Kpch = 3400.0, Kich = 7.3, Ktch = 0.005;
    double Honch = 3.0, Hoffch = 3.0;                 // K, burner on at setpoint - Hon, off at setpoint + Hoff
    // hot water controller
    double Kpdhw = 1270.0, Kidhw = 230.0, Ktdhw = 3.0;
    double Hon = 3.0, Hoff = 3.0;                     // K
    double flowon = 2.5, flowoff = 2.0;               // L/min
    double ffon = 1.0;                                // 1 = flow feed-forward on
    double cpw = 4186.0;                              // J/(kg K)
    double Tin = 15.0;                                // degC, mains water (no inlet sensor: parameter)
    // heating demand
    double Tsumoff = 20.0, Tsumon = 18.0;             // degC outdoor, hcmode 2
    double dTthoff = 1.0, dTthon = 0.5;               // K above Troomset, hcmode 3
    // modulating pump
    int    pumpmod = 0;                               // 0 full speed when on, 1 proportional to the burner power in CH
                                                      // (Bosch 3-d1), 2 delta-T control in CH
    double pmin = 0.4;                                // minimum speed (fraction of the full flow)
    double dTpump = 15.0;                             // K, pumpmod 2: flow-return difference held by the speed PI
    double Kppump = 0.02, Kipump = 0.002;             // pumpmod 2: PI gains (1/K, 1/(K s))
};

class SetpointGenerator {
public:
    explicit SetpointGenerator(const ControlParams& p)
        : p_(p), pi_(p.Kpr, p.Kir, p.Ktr, p.Tsr), every_(std::lround(p.Tsr / p.Ts)) {}

    // tsetch: setpoint of the user panel (hcmode 1)
    double step(double tsetch, double Toutdoor, double Troom) {
        const double curve = clamp(interp1(p_.hcx, p_.hcy, Toutdoor), p_.Tflowmin, p_.Tflowmax);
        if (tick_ % every_ == 0) {                         // room PI sample (slow rate)
            const double e = p_.Troomset - Troom;
            const double u = pi_.output(e, false);
            const double sat1 = clamp(curve + u, p_.Tflowmin, p_.Tflowmax);
            pi_.update(e, u, sat1 - curve, false);
            uRoom_ = u;
        }
        ++tick_;
        switch (p_.hcmode) {
            case 1:  return tsetch;
            case 2:  return curve;
            default: return clamp(curve + uRoom_, p_.Tflowmin, p_.Tflowmax);
        }
    }
private:
    ControlParams p_;
    DiscretePi pi_;
    long every_;
    long tick_ = 0;
    double uRoom_ = 0.0;   // held output of the room PI between its samples
};

class ChController {
public:
    explicit ChController(const ControlParams& p)
        : p_(p), relay_(p.Honch, -p.Hoffch), pi_(p.Kpch, p.Kich, p.Ktch, p.Ts) {}

    // power request for heating, 0 or Qmin ... Qmax
    double step(double Tset, double Tsens) {
        const double e = Tset - Tsens;
        const bool on = relay_.step(e);
        const double u = pi_.output(e, !on);
        const double q = clamp(u, p_.Qmin, p_.Qmax);
        pi_.update(e, u, q, !on);
        return on ? q : 0.0;
    }
private:
    ControlParams p_;
    Relay relay_;
    DiscretePi pi_;
};

class DhwController {
public:
    explicit DhwController(const ControlParams& p)
        : p_(p), flow_(p.flowon, p.flowoff), hyst_(p.Hon, -p.Hoff), pi_(p.Kpdhw, p.Kidhw, p.Ktdhw, p.Ts) {}

    // power request for hot water, 0 or Qmin ... Qmax; ftap in L/min
    double step(double Tdhw, double ftap, double Tdhwset) {
        const double e = Tdhwset - Tdhw;
        const double ff = p_.ffon * p_.cpw / 60.0 * ftap * (Tdhwset - p_.Tin);
        const bool flowOn = flow_.step(ftap);
        const bool tempOn = hyst_.step(e);
        const bool reset = !(flowOn && tempOn);
        const double u = pi_.output(e, reset);
        const double q = clamp(u + ff, p_.Qmin, p_.Qmax);
        pi_.update(e, u, q - ff, reset);
        return (flowOn && tempOn) ? q : 0.0;
    }
private:
    ControlParams p_;
    Relay flow_, hyst_;
    DiscretePi pi_;
};

class ChDemand {
public:
    explicit ChDemand(const ControlParams& p)
        : p_(p), summer_(-p.Tsumon, -p.Tsumoff), thermostat_(-(p.Troomset + p.dTthon), -(p.Troomset + p.dTthoff)) {}

    double step(double Toutdoor, double Troom) {
        const bool s = summer_.step(-Toutdoor);
        const bool t = thermostat_.step(-Troom);
        switch (p_.hcmode) {
            case 1:  return 1.0;
            case 2:  return s ? 1.0 : 0.0;
            default: return t ? 1.0 : 0.0;
        }
    }
private:
    ControlParams p_;
    Relay summer_, thermostat_;
};

// Pump speed (fraction of the full flow) from the pump command of the burner sequence (Simulink: PumpSpeed).
// pumpmod 0: full speed when on. 1: CH mode, proportional to the burner power. 2: CH mode, PI keeps
// Tflow - Tret near dTpump. Modes 1 and 2: full speed while the burner runs at its minimum power (fewer burner
// starts at low load, case study 5). DHW mode: full speed. The PI state tracks the speed set by any other rule.
class PumpSpeed {
public:
    explicit PumpSpeed(const ControlParams& p) : p_(p) {}

    double step(double pump, double Qout, double dhwmode, double Tflow, double Tret) {
        double spd = 0.0;
        if (pump <= 0) {
            spd = 0.0;
            I_ = 1.0;
        } else if (p_.pumpmod == 0 || dhwmode > 0 || (Qout > 0 && Qout <= p_.Qmin)) {
            spd = 1.0;
            I_ = 1.0;
        } else if (p_.pumpmod == 1) {
            const double f = clamp((Qout - p_.Qmin) / (p_.Qmax - p_.Qmin), 0.0, 1.0);
            spd = p_.pmin + (1.0 - p_.pmin) * f;
            I_ = spd;
        } else {
            const double e = (Tflow - Tret) - p_.dTpump;
            spd = clamp(p_.Kppump * e + I_, p_.pmin, 1.0);
            I_ = clamp(I_ + p_.Kipump * p_.Ts * e, p_.pmin, 1.0);
        }
        return spd;
    }

private:
    ControlParams p_;
    double I_ = 1.0;
};

}  // namespace boiler
