// boiler_controller.hpp
// The firmware core: HAL + signal layer + control software, driven by a 1 ms tick.
//
//   tick() every 1 ms (SysTick on the target, the test loop on the PC)
//     every 10 ms   I/O task : ADC averaging, input debounce, pulse rates, fan speed control (PWM)
//     every 100 ms  app task : AppInputs from the signal layer, App::step (application + safety layer),
//                              digital outputs (gas valve, ignitor, pump, 3-way valve)
//     every tick    watchdog : kicked only when the tick has run through (a hung task stops the kicks)
//
// All outputs are switched off in the constructor (safe state at power-up). No heap, no exceptions.
#pragma once

#include "app.hpp"
#include "hal.hpp"
#include "signal_layer.hpp"

namespace boiler {

struct BoardParams {
    FanParams fan;
    FlowParams flow;
    uint8_t debFlame = 2;     // I/O task samples (10 ms each)
    uint8_t debStb = 3;
    uint8_t debReset = 5;
    uint8_t debFlowSwitch = 3;
};

class BoilerController {
public:
    static constexpr uint32_t kIoPeriodMs = 10;
    static constexpr uint32_t kAppPeriodMs = 100;
    static constexpr std::size_t kAdcAvg = 4;      // ADC values averaged per channel (last 4 I/O samples)
    static constexpr std::size_t kRateWindow = 50; // I/O samples for the pulse rates (0.5 s)

    explicit BoilerController(Hal& hal, const AppParams& app = AppParams(), const BoardParams& board = BoardParams());

    void tick();

    const AppInputs& inputs() const { return in_; }
    const AppOutputs& outputs() const { return out_; }
    double fanRpm() const { return fanRpm_; }
    bool pressureSensorFault() const { return pFault_; }

private:
    void ioTask();
    void appTask();
    double adc(AdcChannel ch) const;

    Hal& hal_;
    App app_;
    BoardParams b_;
    FanControl fan_;
    PulseRate<kRateWindow> tach_, flow_;
    Debouncer flame_, stb_, rst_, flowsw_;
    uint16_t adcHist_[static_cast<unsigned>(AdcChannel::Count)][kAdcAvg] = {};
    std::size_t adcPos_ = 0;
    bool adcFilled_ = false;
    uint32_t ms_ = 0;
    double fanRpm_ = 0.0;
    double ftap_ = 0.0;
    bool pFault_ = false;
    AppInputs in_;
    AppOutputs out_;
};

}  // namespace boiler
