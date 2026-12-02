// hal.hpp
// Hardware abstraction layer (HAL): the only way the control software touches the hardware.
// The application never reads a register or a pin directly; the signal layer (signal_layer.hpp) calls these
// functions and converts raw values to engineering units. Two implementations exist:
//   - SimHal    (cpp/sim/sim_hal.hpp): fake hardware for tests on the PC
//   - TargetHal (cpp/target/stm32g474): registers of an STM32G474 (Cortex-M4F)
// No heap, no exceptions. The interface is virtual so that the same controller code runs on both.
#pragma once
#include <cstdint>

namespace boiler {

// ADC channels, raw 12 bit result 0 ... 4095 (0 V ... 3.3 V).
//   FlowNtc        flow temperature for control
//   FlowSafetyNtc  second flow NTC for the safety layer (independent of the control NTC)
//   ReturnNtc, DhwNtc (hot water outlet), OutdoorNtc, RoomNtc (room unit, hcmode 3)
//   WaterPressure  ratiometric pressure sensor (after a divider to the 3.3 V ADC range)
enum class AdcChannel : uint8_t { FlowNtc = 0, FlowSafetyNtc, ReturnNtc, DhwNtc, OutdoorNtc, RoomNtc, WaterPressure, Count };

// Digital inputs, raw pin level after the input circuit: true = active.
//   Flame       output of the flame (ionisation) conditioning circuit: flame present
//   Reset       reset button
//   StbOpen     contact of the hardware limiter (STB) is open = tripped
//   FlowSwitch  flow switch of the heating circuit: water circulates
enum class DigitalIn : uint8_t { Flame = 0, Reset, StbOpen, FlowSwitch, Count };

// Digital outputs. true = switched on. At power-up every output must be false (safe state).
//   ValveDhw  3-way valve motor: on = drive to hot water, off = heating (spring/motor return)
enum class DigitalOut : uint8_t { GasValve = 0, Ignitor, Pump, ValveDhw, Count };

// PWM outputs, duty in permille 0 ... 1000.
// Pump: speed input of a modulating circulator (duty = speed; the pump-specific PWM profile is in the driver)
enum class PwmChannel : uint8_t { Fan = 0, Pump, Count };

// Pulse inputs with a free-running hardware counter (wraps at 2^32).
//   FanTach  fan tachometer, DhwFlow  Hall turbine of the hot water flow sensor
enum class PulseIn : uint8_t { FanTach = 0, DhwFlow, Count };

// Settings of the user panel (display board), already decoded by the driver.
struct PanelSettings {
    bool  chEnable    = false;   // heating on
    bool  dhwEnable   = false;   // hot water on
    float chSetpoint  = 60.0f;   // degC, flow setpoint (hcmode 1)
    float dhwSetpoint = 45.0f;   // degC, hot water setpoint
    uint8_t dhwComfort = 1;      // eco button: 0 comfort, 1 eco, 2 eco + demand signal
};

class Hal {
public:
    virtual ~Hal() = default;

    virtual uint16_t readAdc(AdcChannel ch) = 0;
    virtual bool     readPin(DigitalIn in) = 0;
    virtual void     writePin(DigitalOut out, bool on) = 0;
    virtual void     setPwm(PwmChannel ch, uint16_t permille) = 0;
    virtual uint32_t readPulseCount(PulseIn in) = 0;
    virtual PanelSettings readPanel() = 0;
    virtual void     kickWatchdog() = 0;

    // Milliseconds since power-up. Wraps after about 49.7 days (uint32_t).
    virtual uint32_t nowMs() = 0;
};

}  // namespace boiler
