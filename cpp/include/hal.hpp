// hal.hpp
// Hardware abstraction layer (HAL): the only way the application code touches "pins".
// The application never reads a register or a pin directly. It calls these functions.
// Two implementations exist:
//   - SimHal    (cpp/sim/sim_hal.hpp): fake pins for tests on the PC
//   - TargetHal (later): real ADC, GPIO, PWM and timer of the microcontroller
// No heap, no exceptions, no virtual destructor tricks: plain interface.
#pragma once
#include <cstdint>

namespace boiler {

// ADC channels. Raw value is the converter result, 12 bit: 0 ... 4095 (0 V ... 3.3 V).
enum class AdcChannel : uint8_t { FlowNtc = 0, ReturnNtc, Count };

// Digital inputs. true = signal active.
// Flame: output of the flame conditioning circuit (flame present).
// Reset: reset button, already debounced by the driver.
enum class DigitalIn : uint8_t { Flame = 0, Reset, Count };

// Digital outputs. true = switched on. At power-up every output must be false (safe state).
enum class DigitalOut : uint8_t { GasValve = 0, Ignitor, FanEnable, Count };

// PWM outputs. Duty in permille: 0 ... 1000.
enum class PwmChannel : uint8_t { Fan = 0, Count };

class Hal {
public:
    virtual ~Hal() = default;

    virtual uint16_t readAdc(AdcChannel ch) = 0;
    virtual bool     readPin(DigitalIn in) = 0;
    virtual void     writePin(DigitalOut out, bool on) = 0;
    virtual void     setPwm(PwmChannel ch, uint16_t permille) = 0;

    // Period between two fan tach pulses in microseconds. 0 = no pulses (fan stopped).
    virtual uint32_t readTachPeriodUs() = 0;

    // Milliseconds since power-up. Wraps after about 49.7 days (uint32_t).
    virtual uint32_t nowMs() = 0;
};

}  // namespace boiler
