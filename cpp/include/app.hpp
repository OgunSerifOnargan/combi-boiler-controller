// app.hpp
// The complete control software of the boiler (Simulink: subsystem "Control Software" of boiler_system.slx).
// One call of step() per control sample (Ts = 0.1 s): sensor readings and user settings in, actuator commands out.
//
//   SetpointGenerator -> ChController --Qch--+
//   ChDemand ---------------------chdem------+--> ModeManager --Qreq, pumpreq, dhwmode--> BurnerSequence
//   DhwController ----------------Qdhw-------+          |vcmd                                |Qout, fan, gas, ignitor, pump
//
// Application layer (what the boiler does) and safety layer (may the burner run) stay separate classes.
// No heap, no exceptions, no hardware access: the HAL / signal layer converts pins to these engineering units.
#pragma once

#include "burner_sequence.hpp"
#include "controllers.hpp"
#include "mode_manager.hpp"

namespace boiler {

struct AppParams {
    ControlParams ctrl;
    ModeParams mode;
    Params seq;      // burner sequence (safety layer)
};

struct AppInputs {
    // user panel
    double chen = 0.0, dhwen = 0.0;       // > 0: heating / hot water enabled
    double tsetch = 60.0;                 // degC, heating setpoint (hcmode 1)
    double Tdhwset = 45.0;                // degC, hot water setpoint
    double dhwcomfort = 1.0;              // eco button: 0 comfort, 1 eco, 2 eco + demand signal
    // sensors (engineering units from the signal layer)
    double Tflow = 0.0;                   // degC, flow temperature for the safety layer (safety NTC)
    double Tsens = 0.0;                   // degC, flow temperature for control (control NTC)
    double Tret = 0.0;                    // degC, return temperature
    double Tdhw = 0.0;                    // degC, hot water outlet temperature
    double ftap = 0.0;                    // L/min, hot water flow
    double Toutdoor = 0.0;                // degC
    double Troom = 0.0;                   // degC, room unit (hcmode 3)
    double flameok = 0.0, fanrpm = 0.0, pwater = 0.0, stb = 0.0, flowfb = 0.0, rst = 0.0;
};

struct AppOutputs {
    Outputs seq;          // Qout, fan, gas, ignitor, fault, stateid, pump
    ModeOutputs mode;     // Qreq, vcmd, pumpreq, mode, dhwmode
    double Qch = 0.0;     // diagnostics
    double Qdhw = 0.0;
    double Tset = 0.0;
    double chdem = 0.0;
    double pumpspd = 0.0; // pump speed 0 ... 1 (modulating pump)
};

// Limits of the user settings (a display board sends whatever its buttons give; the boiler limits them).
struct InputLimits {
    double tsetchMin = 25.0, tsetchMax = 80.0;     // degC, heating setpoint
    double TdhwsetMin = 35.0, TdhwsetMax = 60.0;   // degC, hot water setpoint (scalding risk above 60)
    double Tsmin = -20.0, Tsmax = 130.0;           // degC, valid range of a temperature reading
};

// Input validation (REQ-IN-001 ... 003): user setpoints are limited; a non-finite value (NaN, inf) of any input is
// replaced by its fail-safe value (temperature: out of range = sensor fault; flow, pressure, flame, fan speed,
// reset: 0; STB: tripped); a control temperature outside the valid range stops the heat request of its loop.
AppInputs sanitize(const AppInputs& in, const InputLimits& lim = InputLimits());

class App {
public:
    explicit App(const AppParams& p = AppParams());
    // step() validates the inputs first (sanitize) and then runs the control software
    AppOutputs step(const AppInputs& in);
private:
    ControlParams ctrl_;
    InputLimits lim_;
    SetpointGenerator setpoint_;
    ChController ch_;
    DhwController dhw_;
    ChDemand demand_;
    ModeManager mode_;
    BurnerSequence seq_;
    PumpSpeed pump_;
};

}  // namespace boiler
