// sim_hal.hpp
// Fake hardware for tests on the PC. Header only.
// The test sets the "pin" inputs (setAdc, setPin, addPulses, setPanel, advanceMs)
// and reads what the controller wrote to the "pin" outputs (pin, pwm).
#pragma once
#include "hal.hpp"

namespace boiler {

class SimHal : public Hal {
public:
    // ---- Hal interface (called by the controller) ----
    uint16_t readAdc(AdcChannel ch) override { return adc_[idx(ch)]; }
    bool     readPin(DigitalIn in) override { return in_[idx(in)]; }
    void     writePin(DigitalOut out, bool on) override { out_[idx(out)] = on; }
    void     setPwm(PwmChannel ch, uint16_t permille) override {
        pwm_[idx(ch)] = permille > 1000 ? uint16_t(1000) : permille;   // limit like a real driver
    }
    uint32_t readPulseCount(PulseIn in) override { return pulses_[idx(in)]; }
    PanelSettings readPanel() override { return panel_; }
    void     kickWatchdog() override { ++kicks_; }
    uint32_t nowMs() override { return nowMs_; }

    // ---- Test side (called by the test, not by the controller) ----
    void setAdc(AdcChannel ch, uint16_t raw) { adc_[idx(ch)] = raw > 4095 ? uint16_t(4095) : raw; }
    void setPin(DigitalIn in, bool v) { in_[idx(in)] = v; }
    void addPulses(PulseIn in, uint32_t n) { pulses_[idx(in)] += n; }   // wraps like a hardware counter
    void setPanel(const PanelSettings& p) { panel_ = p; }
    void advanceMs(uint32_t ms) { nowMs_ += ms; }

    bool     pin(DigitalOut out) const { return out_[idx(out)]; }
    uint16_t pwm(PwmChannel ch) const { return pwm_[idx(ch)]; }
    uint32_t watchdogKicks() const { return kicks_; }

private:
    template <typename E> static constexpr unsigned idx(E e) { return static_cast<unsigned>(e); }

    // All zero at construction: every output off, no pulses, time 0 (power-up safe state).
    uint16_t adc_[static_cast<unsigned>(AdcChannel::Count)] = {};
    bool     in_[static_cast<unsigned>(DigitalIn::Count)] = {};
    bool     out_[static_cast<unsigned>(DigitalOut::Count)] = {};
    uint16_t pwm_[static_cast<unsigned>(PwmChannel::Count)] = {};
    uint32_t pulses_[static_cast<unsigned>(PulseIn::Count)] = {};
    PanelSettings panel_;
    uint32_t kicks_ = 0;
    uint32_t nowMs_ = 0;
};

}  // namespace boiler
