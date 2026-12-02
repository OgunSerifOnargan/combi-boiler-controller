// mode_manager.hpp
// C++ version of the Stateflow chart ModeManager (boiler_system.slx, Control Software): application layer above
// the burner sequence. Decides the mode, picks the power request, commands the 3-way valve and the pump.
// Called once per control sample (Ts = 0.1 s). The chart is executed at initialization: the constructor
// enters Standby, the first step() already evaluates the transitions.
#pragma once

#include <cstdint>

namespace boiler {

enum class Mode : uint8_t { Standby = 0, Ch = 1, Dhw = 2, Frost = 3, AntiSeize = 4, Preheat = 5 };

struct ModeParams {
    double Ts      = 0.1;      // s
    double flowon  = 2.5;      // L/min, DHW request on
    double flowoff = 2.0;      // L/min, DHW request off
    int    pumpctl = 0;        // 0 = pump runs all the time in CH, 1 = intelligent shutdown (Bosch 3-d2)
    double Qmin    = 2400.0;   // W, power request in frost protection
    double Tfron   = 5.0;      // degC, frost protection on (Standby)
    double Tfroff  = 15.0;     // degC, frost protection off
    double tas     = 86400.0;  // s, anti-seizing after this time without pump operation
    double tasrun  = 20.0;     // s, anti-seizing run time
    double Tkeepon  = 40.0;    // degC, comfort: preheat at or below this hot water temperature
    double Tkeepoff = 45.0;    // degC, preheat ends at or above this hot water temperature
    double tpulse   = 5.0;     // s, eco + demand: a tap opening shorter than this starts a preheat
};

struct ModeInputs {
    double ftap  = 0.0;   // L/min, hot water flow
    double Qch   = 0.0;   // W, request of the heating controller
    double Qdhw  = 0.0;   // W, request of the hot water controller
    double chen  = 0.0;   // > 0: heating enabled (user panel)
    double dhwen = 0.0;   // > 0: hot water enabled (user panel)
    double chdem = 0.0;   // > 0: heating demand (hcmode)
    double Tflow = 0.0;   // degC, flow temperature reading (control sensor)
    double Tdhw  = 0.0;   // degC, hot water outlet temperature
    double dhwcomfort = 1.0;   // user panel eco button: 0 comfort, 1 eco, 2 eco + demand signal
};

struct ModeOutputs {
    double Qreq    = 0.0;   // W, request to the burner sequence
    double vcmd    = 0.0;   // 3-way valve: 0 heating, 1 hot water
    double pumpreq = 0.0;   // pump request
    double mode    = 0.0;   // Mode as a number
    double dhwmode = 0.0;   // 1 in DHW mode (burner sequence skips anti-cycling and minimum burn time)
};

class ModeManager {
public:
    explicit ModeManager(const ModeParams& p = ModeParams());
    ModeOutputs step(const ModeInputs& in);
    Mode mode() const { return mode_; }
private:
    void enterStandby();
    void enterCh(const ModeInputs& in);
    void enterDhw(const ModeInputs& in);
    void enterFrost();
    void enterAntiSeize();
    void enterPreheat();
    bool comfortOn(const ModeInputs& in) const { return in.dhwcomfort == 0 && in.dhwen > 0 && in.Tdhw <= p_.Tkeepon; }
    bool dhwOn(const ModeInputs& in) const { return in.dhwen > 0 && in.ftap >= p_.flowon; }
    static bool chOn(const ModeInputs& in) { return in.chen > 0 && in.chdem > 0; }
    long ticksFor(double seconds) const;

    ModeParams p_;
    Mode mode_ = Mode::Standby;
    ModeOutputs out_;
    long nidle_ = 0;   // samples in Standby without pump operation
    long ticks_ = 0;   // samples since the state was entered (after())
};

}  // namespace boiler
