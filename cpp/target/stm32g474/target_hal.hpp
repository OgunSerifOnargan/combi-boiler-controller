// target_hal.hpp
// HAL of the STM32G474 board (register level, no vendor library). Pin assignment (assumption for a
// reference board, see docs/hardware_interface.md; to be checked against the datasheet of a real board):
//   ADC1  PA0 IN1 flow NTC, PA1 IN2 flow safety NTC, PA2 IN3 return NTC, PA3 IN4 DHW NTC,
//         PB0 IN15 outdoor NTC, PB1 IN12 room NTC, PB11 IN14 water pressure
//   in    PC0 flame, PC1 reset button, PC2 STB contact open, PC3 flow switch
//   out   PB4 gas valve, PB5 ignitor, PB6 pump, PB7 3-way valve to DHW
//   PWM   PA6 TIM3_CH1 fan, PA7 TIM3_CH2 pump speed, 25 kHz
//   count PA5 TIM2_ETR fan tach (32 bit), PB3 TIM4_ETR DHW flow turbine (16 bit, extended in software)
// Clock: HSI16 after reset (16 MHz), no PLL. SysTick 1 ms. Independent watchdog about 0.5 s.
#pragma once

#include "hal.hpp"

namespace boiler {

class TargetHal : public Hal {
public:
    // cppcheck-suppress functionStatic
    void init();   // clocks, pins, ADC, timers, watchdog; all outputs off

    uint16_t readAdc(AdcChannel ch) override;
    bool     readPin(DigitalIn in) override;
    void     writePin(DigitalOut out, bool on) override;
    void     setPwm(PwmChannel ch, uint16_t permille) override;
    uint32_t readPulseCount(PulseIn in) override;
    PanelSettings readPanel() override { return panel_; }
    void     kickWatchdog() override;
    uint32_t nowMs() override { return ms_; }

    void onSysTick() { ++ms_; }   // called from SysTick_Handler
    // The display board protocol is not defined in this project: the panel driver would call this.
    void setPanel(const PanelSettings& p) { panel_ = p; }

private:
    volatile uint32_t ms_ = 0;
    uint16_t flowLast_ = 0;     // last 16 bit value of TIM4
    uint32_t flowCount_ = 0;    // extended to 32 bit
    PanelSettings panel_;       // default: heating and hot water off until the panel sends settings
};

}  // namespace boiler
