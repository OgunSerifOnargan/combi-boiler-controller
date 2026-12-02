// test_hal.cpp
// Tests of the fake hardware (SimHal) and of using it through the Hal interface.
#include <gtest/gtest.h>
#include "sim_hal.hpp"

using namespace boiler;

// Code that only knows the interface, like the controller.
static void switchGasOn(Hal& hal) { hal.writePin(DigitalOut::GasValve, true); }

TEST(Hal, PowerUpStateIsSafe) {
    SimHal hal;
    EXPECT_FALSE(hal.pin(DigitalOut::GasValve));
    EXPECT_FALSE(hal.pin(DigitalOut::Ignitor));
    EXPECT_FALSE(hal.pin(DigitalOut::Pump));
    EXPECT_FALSE(hal.pin(DigitalOut::ValveDhw));
    EXPECT_EQ(hal.pwm(PwmChannel::Fan), 0);
    EXPECT_EQ(hal.readPulseCount(PulseIn::FanTach), 0u);
    EXPECT_EQ(hal.nowMs(), 0u);
    EXPECT_FALSE(hal.readPanel().chEnable);
}

TEST(Hal, OutputsAreWrittenThroughTheInterface) {
    SimHal sim;
    Hal& hal = sim;                       // the controller only sees this
    switchGasOn(hal);
    EXPECT_TRUE(sim.pin(DigitalOut::GasValve));
    EXPECT_FALSE(sim.pin(DigitalOut::Ignitor));   // other outputs untouched
}

TEST(Hal, InputsComeFromTheTest) {
    SimHal sim;
    Hal& hal = sim;
    sim.setAdc(AdcChannel::FlowNtc, 2048);
    sim.setPin(DigitalIn::Flame, true);
    sim.addPulses(PulseIn::FanTach, 100);
    EXPECT_EQ(hal.readAdc(AdcChannel::FlowNtc), 2048);
    EXPECT_EQ(hal.readAdc(AdcChannel::ReturnNtc), 0);   // other channel untouched
    EXPECT_TRUE(hal.readPin(DigitalIn::Flame));
    EXPECT_FALSE(hal.readPin(DigitalIn::Reset));
    EXPECT_EQ(hal.readPulseCount(PulseIn::FanTach), 100u);
    EXPECT_EQ(hal.readPulseCount(PulseIn::DhwFlow), 0u);
}

TEST(Hal, ValuesAreLimitedLikeRealHardware) {
    SimHal sim;
    Hal& hal = sim;
    sim.setAdc(AdcChannel::FlowNtc, 60000);          // a 12 bit converter cannot return this
    hal.setPwm(PwmChannel::Fan, 5000);               // duty above 100 %
    EXPECT_EQ(hal.readAdc(AdcChannel::FlowNtc), 4095);
    EXPECT_EQ(sim.pwm(PwmChannel::Fan), 1000);
}

TEST(Hal, PulseCounterWrapsLikeHardware) {
    SimHal sim;
    sim.addPulses(PulseIn::DhwFlow, 0xFFFFFFFFu);
    sim.addPulses(PulseIn::DhwFlow, 3);
    EXPECT_EQ(sim.readPulseCount(PulseIn::DhwFlow), 2u);
}

TEST(Hal, TimeAdvancesOnlyWhenTheTestSaysSo) {
    SimHal sim;
    Hal& hal = sim;
    EXPECT_EQ(hal.nowMs(), 0u);
    sim.advanceMs(100);
    sim.advanceMs(100);
    EXPECT_EQ(hal.nowMs(), 200u);
}
