// burner_sequence.hpp
// C++ implementation of the Stateflow chart "BurnerSequence" (see docs/burner_sequence.png).
// Plain C++17, no dynamic memory, one call of step() per chart sample (Ts).
#pragma once

#include <cstdint>

namespace boiler {

enum class State : uint8_t { Idle = 0, PrePurge = 1, Ignition = 2, Run = 3, PostPurge = 4, Wait = 5, Lockout = 6 };

// Fault codes (same as the Simulink output "fault")
enum Fault : uint8_t { FaultNone = 0, FaultOverTemp = 1, FaultSensor = 2, FaultIgnition = 3, FaultFlameLoss = 4, FaultFalseFlame = 5, FaultFan = 6, FaultPressure = 7, FaultStb = 8, FaultPlausibility = 9, FaultCirculation = 10,
                   FaultFlowWarning = 11 };  // 11: warning only, does not lock

struct Params {
    double Ts         = 0.1;     // s, chart sample time
    double tprepurge  = 5.0;     // s
    double tflame     = 1.0;     // s, flame proving time
    double tignsafety = 3.0;     // s, ignition safety time
    int    nmax       = 3;       // ignition attempts
    double tpostpurge = 10.0;    // s
    double tminoff    = 60.0;    // s, anti-cycling hold
    double tminon     = 30.0;    // s, minimum burn time
    double Tstb       = 95.0;    // degC, over-temperature limit
    double Tlimit     = 90.0;    // degC, start of power derating
    double dTmax      = 30.0;    // K, maximum flow minus return
    double Tsmin      = -20.0;   // degC, valid sensor range
    double Tsmax      = 130.0;   // degC
    int    ndeb       = 10;      // chart samples a fault condition must persist before lockout (debounce)
    int    nrstmax    = 3;       // resets accepted since power-up, then the lockout is permanent
    double Qmin       = 2400.0;  // W, minimum modulated power
    double Qmax       = 24000.0; // W, maximum power
    double rpmok      = 2400.0;  // rpm, the fan counts as running at or above this speed
    double pstopmin   = 0.5;     // bar, below this water pressure the burner must not run
    double pstartmin  = 0.8;     // bar, the burner may run again above this pressure
    double pstopmax   = 2.8;     // bar, above this water pressure the burner must not run
    double pstartmax  = 2.5;     // bar, the burner may run again below this pressure
    double tpumpoverrun = 120.0; // s, maximum pump overrun after the gas was closed (and after a lockout)
    double tpomin     = 60.0;    // s, minimum pump overrun (carries the residual heat of the heat exchanger away)
    double dTpo       = 3.0;     // K, after tpomin the overrun ends when Tflow - Tret < dTpo for ndeb samples
    double dTpl       = 5.0;     // K, in Run the flow temperature may be at most this much below the return temperature
    int    nflowwarn  = 3;       // no-flow events with the burner off (pump overrun) since power-up, from this count on warning 11
};

struct Inputs {
    double Qreq    = 0.0;  // W, power request from the controller
    double Tflow   = 0.0;  // degC, flow temperature (sensor reading)
    double Tret    = 0.0;  // degC, return temperature
    double flameok = 0.0;  // > 0: flame detected
    double rst     = 0.0;  // > 0: reset request
    double fanrpm  = 0.0;  // rpm, fan speed (the driver layer converts the tach pulses)
    double pwater  = 0.0;  // bar, water pressure (the driver layer converts the sensor signal)
    double stb     = 0.0;  // > 0: the hardware limiter (STB) has tripped (contact open)
    double flowfb  = 0.0;  // flow feedback of the heating circuit, 0 ... 1 (>= 0.5: water circulates); default 0 = no flow (fail-safe)
    double pumpreq = 0.0;  // > 0: pump request of the mode manager (CH with continuous pump, DHW, frost, anti-seizing)
    double dhwmode = 0.0;  // > 0: the mode manager is in DHW mode: no anti-cycling wait and no minimum burn time
};

struct Outputs {
    double Qout    = 0.0;  // W, power released to the burner
    double fan     = 0.0;
    double gas     = 0.0;
    double ignitor = 0.0;
    double pump    = 0.0;  // pump command (demand or overrun)
    int    fault   = FaultNone;
    int    stateid = 0;    // State as integer
};

class BurnerSequence {
public:
    explicit BurnerSequence(const Params& p = Params());

    // One chart sample. The first call only initialises the chart (default transitions),
    // like the first execution of the Simulink chart.
    Outputs step(const Inputs& in);

    State state() const { return state_; }
    const Outputs& outputs() const { return out_; }

private:
    long ticksFor(double seconds) const;
    void overrunCount(const Inputs& in, bool earlyStop);   // one sample of the pump overrun counter
    bool after(double seconds) const { return ticks_ >= ticksFor(seconds); }

    void enterIdle();
    void enterPrePurge();
    void enterIgnition();
    void enterRun();
    void enterPostPurge();
    void enterWait();
    void enterLockout(int faultCode);

    Params  p_;
    State   state_  = State::Idle;
    Outputs out_;
    long    ticks_  = 0;      // samples since the active state was entered
    int     ntry_   = 0;      // ignition attempts
    int     nOT_    = 0;      // samples the over-temperature condition has been true in a row
    int     nSR_    = 0;      // samples the sensor range condition has been true in a row
    int     nFan_   = 0;      // samples the fan was too slow in a row (only where it must run)
    int     nFF_    = 0;      // samples a flame signal was present with the gas closed in a row
    int     nP_     = 0;      // samples the water pressure was outside the stop band in a row
    long    npo_    = 0;      // samples since the gas was closed (pump overrun counter), set to the maximum when the overrun ends early
    int     nDTo_   = 0;      // overrun samples in a row with Tflow - Tret < dTpo
    int     nPl_    = 0;      // samples in Run the flow temperature was implausibly far below the return temperature
    int     nFl_    = 0;      // samples the pump was commanded on (PrePurge, Ignition, Run) without flow feedback
    int     nFo_    = 0;      // samples the pump was commanded on with the burner off (Idle, PostPurge, Wait) without flow, saturates at ndeb + 1
    int     nFoev_  = 0;      // no-flow events with the burner off since power-up (not cleared by a reset)
    bool    pok_    = false;  // water pressure allows the burner (with hysteresis); not a latching fault
    int     nrst_   = 0;      // resets accepted so far
    double  rstprev_ = 0.0;   // reset input of the previous sample (edge detection)
    bool    started_ = false;
};

}  // namespace boiler
