// test_signal_layer.cpp
// Signal layer (NTC, pressure, debounce, pulse rates, fan speed control) and the firmware core
// (BoilerController: HAL + signal layer + App) in a software-in-the-loop test with the fake hardware SimHal.
#include <gtest/gtest.h>

#include <cmath>

#include "boiler_controller.hpp"
#include "sim_hal.hpp"

using namespace boiler;

namespace {

// raw ADC value of the NTC divider for a temperature (same B equation as the table)
uint16_t ntcRaw(double T) {
    const double R = 10000.0 * std::exp(3977.0 * (1.0 / (T + 273.15) - 1.0 / 298.15));
    return static_cast<uint16_t>(std::lround(4095.0 * R / (R + 10000.0)));
}
// raw ADC value of the pressure sensor
uint16_t pressRaw(double bar) { return static_cast<uint16_t>(std::lround((0.10 + 0.80 * bar / 4.0) * 4095.0)); }

}  // namespace

// ---------------------------------------------------------------- conversions
TEST(SignalLayer, NtcTableMatchesTheSensorEquation) {
    for (double T = -30.0; T <= 130.0; T += 2.5) {
        EXPECT_NEAR(NtcConverter::toCelsius(ntcRaw(T)), T, 0.3) << T;   // table error + 1 LSB
    }
}

TEST(SignalLayer, NtcOpenAndShortGiveOutOfRangeValues) {
    EXPECT_EQ(NtcConverter::toCelsius(4095), NtcConverter::kOpen);   // open: the divider pulls up
    EXPECT_EQ(NtcConverter::toCelsius(0), NtcConverter::kShort);     // short to ground
    EXPECT_LT(NtcConverter::kOpen, -20.0);                           // below Tsmin of the burner sequence
    EXPECT_GT(NtcConverter::kShort, 130.0);                          // above Tsmax
}

TEST(SignalLayer, PressureSensorAndBrokenWire) {
    bool fault = true;
    EXPECT_NEAR(PressureConverter::toBar(pressRaw(1.5), &fault), 1.5, 0.01);
    EXPECT_FALSE(fault);
    EXPECT_EQ(PressureConverter::toBar(0, &fault), 0.0);     // broken wire: 0 bar, burner blocked
    EXPECT_TRUE(fault);
    EXPECT_EQ(PressureConverter::toBar(4095, &fault), 0.0);  // short to supply
    EXPECT_TRUE(fault);
}

TEST(SignalLayer, DebounceIgnoresShortGlitches) {
    Debouncer d(3);
    EXPECT_FALSE(d.step(true));
    EXPECT_FALSE(d.step(true));
    EXPECT_FALSE(d.step(false));   // glitch: counter restarts
    EXPECT_FALSE(d.step(true));
    EXPECT_FALSE(d.step(true));
    EXPECT_TRUE(d.step(true));     // third equal sample
}

TEST(SignalLayer, PulseRateFromAWrappingCounter) {
    PulseRate<50> r(0.01);
    uint32_t c = 0xFFFFFF00u;                     // close to the wrap
    for (int k = 0; k < 200; ++k) { c += 1; r.step(c); }   // 1 pulse per 10 ms = 100 Hz
    EXPECT_NEAR(r.rate(), 100.0, 1e-9);
    for (int k = 0; k < 60; ++k) r.step(c);       // signal stops
    EXPECT_EQ(r.rate(), 0.0);
}

TEST(SignalLayer, FanSpeedFollowsTheTarget) {
    FanControl fc;
    double rpm = 0.0;
    for (int k = 0; k < 500; ++k) {               // 5 s, fan: 7000 rpm at 100 %, time constant 1 s
        const uint16_t duty = fc.step(true, 0.0, rpm);
        rpm += (7.0 * duty - rpm) * (1.0 - std::exp(-0.01 / 1.0));
    }
    EXPECT_NEAR(rpm, 3000.0, 30.0);               // purge speed
    for (int k = 0; k < 500; ++k) {
        const uint16_t duty = fc.step(true, 24000.0, rpm);
        rpm += (7.0 * duty - rpm) * (1.0 - std::exp(-0.01 / 1.0));
    }
    EXPECT_NEAR(rpm, 6000.0, 60.0);               // full power
    EXPECT_EQ(fc.step(false, 0.0, rpm), 0);       // fan off
}

// ---------------------------------------------------------------- software in the loop
namespace {

// Minimal board and boiler around the firmware: fan with tach pulses, flame follows the gas valve,
// the flow switch follows the pump, temperatures are set by the test.
struct Rig {
    SimHal hal;
    BoilerController ctl{hal};
    double rpm = 0.0, pulseFrac = 0.0, flowFrac = 0.0;
    double ftap = 0.0;                 // L/min of the hot water tap
    bool flameEnabled = true;

    Rig() {
        setTemps(40.0);
        hal.setAdc(AdcChannel::WaterPressure, pressRaw(1.5));
        PanelSettings p; p.chEnable = true; p.dhwEnable = true; p.chSetpoint = 60.0f; p.dhwSetpoint = 45.0f;
        hal.setPanel(p);
    }
    void setTemps(double T) {
        for (auto ch : {AdcChannel::FlowNtc, AdcChannel::FlowSafetyNtc, AdcChannel::DhwNtc}) hal.setAdc(ch, ntcRaw(T));
        hal.setAdc(AdcChannel::ReturnNtc, ntcRaw(T - 10.0));
        hal.setAdc(AdcChannel::OutdoorNtc, ntcRaw(5.0));
        hal.setAdc(AdcChannel::RoomNtc, ntcRaw(20.0));
    }
    void runMs(int ms) {
        for (int i = 0; i < ms; ++i) {
            ctl.tick();
            const double duty = hal.pwm(PwmChannel::Fan) / 1000.0;
            rpm += (7000.0 * duty - rpm) * (1.0 - std::exp(-0.001 / 1.0));
            pulseFrac += rpm / 60.0 * 2.0 * 0.001;                    // 2 pulses per revolution
            const auto n = static_cast<uint32_t>(pulseFrac); pulseFrac -= n;
            hal.addPulses(PulseIn::FanTach, n);
            flowFrac += ftap / 60.0 * 450.0 * 0.001;                  // 450 pulses per litre
            const auto m = static_cast<uint32_t>(flowFrac); flowFrac -= m;
            hal.addPulses(PulseIn::DhwFlow, m);
            hal.setPin(DigitalIn::Flame, flameEnabled && hal.pin(DigitalOut::GasValve));
            hal.setPin(DigitalIn::FlowSwitch, hal.pin(DigitalOut::Pump));
            hal.advanceMs(1);
        }
    }
    int state() const { return ctl.outputs().seq.stateid; }
};

}  // namespace

TEST(Firmware, PowerUpIsSafeAndTheWatchdogIsKicked) {
    Rig r;
    EXPECT_FALSE(r.hal.pin(DigitalOut::GasValve));
    EXPECT_EQ(r.hal.pwm(PwmChannel::Fan), 0);
    r.runMs(1);
    EXPECT_EQ(r.state(), 0);                       // Idle after the first app task
    EXPECT_FALSE(r.hal.pin(DigitalOut::GasValve));
    r.runMs(999);
    EXPECT_EQ(r.hal.watchdogKicks(), 1000u);
}

TEST(Firmware, NormalStartThroughTheWholeChain) {
    Rig r;
    r.runMs(15000);
    EXPECT_EQ(r.state(), 3);                       // Run: purge, fan check by tach, ignition, flame proven
    EXPECT_TRUE(r.hal.pin(DigitalOut::GasValve));
    EXPECT_FALSE(r.hal.pin(DigitalOut::Ignitor));
    EXPECT_TRUE(r.hal.pin(DigitalOut::Pump));
    EXPECT_FALSE(r.hal.pin(DigitalOut::ValveDhw));
    EXPECT_EQ(r.ctl.outputs().seq.fault, 0);
    EXPECT_GT(r.ctl.fanRpm(), 2700.0);             // run speed range
    EXPECT_NEAR(r.ctl.inputs().Tsens, 40.0, 0.3);  // NTC chain
    EXPECT_NEAR(r.ctl.inputs().pwater, 1.5, 0.02);
}

TEST(Firmware, OpenSafetyNtcLocksOut) {
    Rig r;
    r.runMs(15000);
    ASSERT_EQ(r.state(), 3);
    r.hal.setAdc(AdcChannel::FlowSafetyNtc, 4095);  // wire breaks
    r.runMs(1500);
    EXPECT_EQ(r.state(), 6);
    EXPECT_EQ(r.ctl.outputs().seq.fault, FaultSensor);
    EXPECT_FALSE(r.hal.pin(DigitalOut::GasValve));
}

TEST(Firmware, StbContactLocksOutAtOnce) {
    Rig r;
    r.runMs(15000);
    r.hal.setPin(DigitalIn::StbOpen, true);
    r.runMs(200);                                   // 30 ms debounce + up to 100 ms to the next app task
    EXPECT_EQ(r.state(), 6);
    EXPECT_EQ(r.ctl.outputs().seq.fault, FaultStb);
    EXPECT_FALSE(r.hal.pin(DigitalOut::GasValve));
}

TEST(Firmware, BrokenPressureSensorBlocksTheBurner) {
    Rig r;
    r.hal.setAdc(AdcChannel::WaterPressure, 0);
    r.runMs(5000);
    EXPECT_TRUE(r.ctl.pressureSensorFault());
    EXPECT_EQ(r.ctl.outputs().seq.fault, FaultPressure);
    EXPECT_EQ(r.state(), 0);
    EXPECT_FALSE(r.hal.pin(DigitalOut::GasValve));
}

TEST(Firmware, TapFlowSwitchesTheValveToHotWater) {
    Rig r;
    r.runMs(15000);
    r.ftap = 10.0;
    r.runMs(2000);
    EXPECT_NEAR(r.ctl.inputs().ftap, 10.0, 0.3);   // turbine pulses -> L/min
    EXPECT_EQ(r.ctl.outputs().mode.mode, 2.0);      // DHW mode
    EXPECT_TRUE(r.hal.pin(DigitalOut::ValveDhw));
    r.ftap = 0.0;
    r.runMs(2000);
    EXPECT_EQ(r.ctl.outputs().mode.mode, 1.0);
    EXPECT_FALSE(r.hal.pin(DigitalOut::ValveDhw));
}

TEST(Firmware, NoFlameMeansLockoutAfterThreeAttempts) {
    Rig r;
    r.flameEnabled = false;
    r.runMs(60000);
    EXPECT_EQ(r.state(), 6);
    EXPECT_EQ(r.ctl.outputs().seq.fault, FaultIgnition);
    EXPECT_FALSE(r.hal.pin(DigitalOut::GasValve));
}
