#include "boiler_controller.hpp"

#include <cmath>

namespace boiler {

BoilerController::BoilerController(Hal& hal, const AppParams& app, const BoardParams& board)
    : hal_(hal), app_(app), b_(board), fan_(board.fan),
      tach_(kIoPeriodMs / 1000.0), flow_(kIoPeriodMs / 1000.0),
      flame_(board.debFlame), stb_(board.debStb), rst_(board.debReset), flowsw_(board.debFlowSwitch) {
    // safe state at power-up, before anything else runs
    hal_.writePin(DigitalOut::GasValve, false);
    hal_.writePin(DigitalOut::Ignitor, false);
    hal_.writePin(DigitalOut::Pump, false);
    hal_.writePin(DigitalOut::ValveDhw, false);
    hal_.setPwm(PwmChannel::Fan, 0);
    hal_.setPwm(PwmChannel::Pump, 0);
}

double BoilerController::adc(AdcChannel ch) const {
    const unsigned c = static_cast<unsigned>(ch);
    const std::size_t n = adcFilled_ ? kAdcAvg : adcPos_;
    if (n == 0) return 0.0;
    uint32_t sum = 0;
    for (std::size_t i = 0; i < n; ++i) sum += adcHist_[c][i];
    return static_cast<double>(sum) / static_cast<double>(n);
}

void BoilerController::ioTask() {
    // analog inputs: keep the last kAdcAvg samples per channel
    for (unsigned c = 0; c < static_cast<unsigned>(AdcChannel::Count); ++c)
        adcHist_[c][adcPos_] = hal_.readAdc(static_cast<AdcChannel>(c));
    adcPos_ = (adcPos_ + 1) % kAdcAvg;
    if (adcPos_ == 0) adcFilled_ = true;

    // digital inputs
    flame_.step(hal_.readPin(DigitalIn::Flame));
    stb_.step(hal_.readPin(DigitalIn::StbOpen));
    rst_.step(hal_.readPin(DigitalIn::Reset));
    flowsw_.step(hal_.readPin(DigitalIn::FlowSwitch));

    // pulse inputs
    tach_.step(hal_.readPulseCount(PulseIn::FanTach));
    flow_.step(hal_.readPulseCount(PulseIn::DhwFlow));
    fanRpm_ = tach_.rate() * 60.0 / b_.fan.pulsesPerRev;
    ftap_ = flow_.rate() * 60.0 / b_.flow.pulsesPerLitre;

    // fan speed control with the latest commands of the burner sequence
    hal_.setPwm(PwmChannel::Fan, fan_.step(out_.seq.fan > 0, out_.seq.Qout, fanRpm_));
}

void BoilerController::appTask() {
    const PanelSettings panel = hal_.readPanel();
    in_.chen = panel.chEnable ? 1.0 : 0.0;
    in_.dhwen = panel.dhwEnable ? 1.0 : 0.0;
    in_.tsetch = panel.chSetpoint;
    in_.Tdhwset = panel.dhwSetpoint;
    in_.dhwcomfort = panel.dhwComfort;

    // temperature from the averaged value; an open or shorted sensor is taken from the latest raw sample,
    // so that the average of a broken and a good reading cannot look like a valid temperature
    auto t = [this](AdcChannel ch) {
        const unsigned c = static_cast<unsigned>(ch);
        const uint16_t last = adcHist_[c][(adcPos_ + kAdcAvg - 1) % kAdcAvg];
        if (last >= NtcConverter::kRawOpen || last <= NtcConverter::kRawShort) return NtcConverter::toCelsius(last);
        return NtcConverter::toCelsius(static_cast<uint16_t>(std::lround(adc(ch))));
    };
    in_.Tsens = t(AdcChannel::FlowNtc);
    in_.Tflow = t(AdcChannel::FlowSafetyNtc);
    in_.Tret = t(AdcChannel::ReturnNtc);
    in_.Tdhw = t(AdcChannel::DhwNtc);
    in_.Toutdoor = t(AdcChannel::OutdoorNtc);
    in_.Troom = t(AdcChannel::RoomNtc);
    in_.pwater = PressureConverter::toBar(static_cast<uint16_t>(std::lround(adc(AdcChannel::WaterPressure))), &pFault_);

    in_.flameok = flame_.state() ? 1.0 : 0.0;
    in_.stb = stb_.state() ? 1.0 : 0.0;
    in_.rst = rst_.state() ? 1.0 : 0.0;
    in_.flowfb = flowsw_.state() ? 1.0 : 0.0;
    in_.fanrpm = fanRpm_;
    in_.ftap = ftap_;

    out_ = app_.step(in_);

    hal_.writePin(DigitalOut::GasValve, out_.seq.gas > 0);
    hal_.writePin(DigitalOut::Ignitor, out_.seq.ignitor > 0);
    hal_.writePin(DigitalOut::Pump, out_.seq.pump > 0);
    hal_.setPwm(PwmChannel::Pump, static_cast<uint16_t>(std::lround(out_.pumpspd * 1000.0)));
    hal_.writePin(DigitalOut::ValveDhw, out_.mode.vcmd >= 0.5);
}

void BoilerController::tick() {
    if (ms_ % kIoPeriodMs == 0) ioTask();
    if (ms_ % kAppPeriodMs == 0) appTask();
    ++ms_;
    hal_.kickWatchdog();
}

}  // namespace boiler
