// signal_layer.hpp
// Signal layer: converts raw hardware values (ADC counts, pin levels, pulse counters) into the engineering
// units the control software works with, and the commands of the control software back into pin levels and
// PWM duties. Platform independent, tested on the PC. All values are assumptions for a typical boiler board
// unless a comment names a source.
#pragma once

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <cstdint>

namespace boiler {

// ---------------------------------------------------------------------------------------------------------------
// NTC temperature sensor: 10 kOhm at 25 degC, B = 3977 K (typical boiler NTC, assumption), in a divider with a
// 10 kOhm pull-up to 3.3 V, NTC to ground, 12 bit ADC: raw = 4095 * R_ntc / (R_ntc + 10k).
// Conversion by a 5 K table with linear interpolation (max. error 0.19 K against the B equation).
// An open sensor reads near 4095, a short near 0: both return a value outside the valid range of the burner
// sequence (Tsmin ... Tsmax), so the safety layer locks out with fault 2 after its debounce time.
class NtcConverter {
public:
    static constexpr double kOpen  = -50.0;    // degC returned for an open circuit (below Tsmin = -20)
    static constexpr double kShort = 200.0;    // degC returned for a short circuit (above Tsmax = 130)
    static constexpr uint16_t kRawOpen  = 4060; // raw above: open circuit (about -49 degC: no real reading)
    static constexpr uint16_t kRawShort = 40;   // raw below: short circuit (about 190 degC: no real reading)
    static double toCelsius(uint16_t raw);
};

// ---------------------------------------------------------------------------------------------------------------
// Ratiometric water pressure sensor 0.5 ... 4.5 V for 0 ... 4 bar at 5 V supply, divided to the 3.3 V ADC range
// (assumption): raw 10 % ... 90 % of full scale = 0 ... 4 bar. Outside 5 % ... 95 %: broken wire or short; the
// signal layer then reports 0 bar, which blocks the burner (fault 7, fail-safe) and sets the sensor fault flag.
class PressureConverter {
public:
    static double toBar(uint16_t raw, bool* sensorFault = nullptr);
};

// ---------------------------------------------------------------------------------------------------------------
// Debounce of a digital input: the output follows the input only after n equal samples in a row.
class Debouncer {
public:
    explicit Debouncer(uint8_t n, bool initial = false) : n_(n), state_(initial) {}
    bool step(bool raw) {
        if (raw == state_) { count_ = 0; return state_; }
        if (++count_ >= n_) { state_ = raw; count_ = 0; }
        return state_;
    }
    bool state() const { return state_; }
private:
    uint8_t n_;
    uint8_t count_ = 0;
    bool state_;
};

// ---------------------------------------------------------------------------------------------------------------
// Rate of a pulse input from a free-running hardware counter, over a sliding window of N task periods.
// rate() returns pulses per second; a stopped signal gives 0 after one window.
template <std::size_t N>
class PulseRate {
public:
    explicit PulseRate(double taskPeriodS) : period_(taskPeriodS) {}
    void step(uint32_t counter) {
        if (!started_) { std::fill(std::begin(hist_), std::end(hist_), counter); started_ = true; }
        hist_[pos_] = counter;
        pos_ = (pos_ + 1) % (N + 1);
        const uint32_t oldest = hist_[pos_];          // N periods ago (ring of N + 1 values)
        rate_ = static_cast<double>(counter - oldest) / (period_ * static_cast<double>(N));   // unsigned: wrap is fine
    }
    double rate() const { return rate_; }
private:
    double period_;
    uint32_t hist_[N + 1] = {};
    std::size_t pos_ = 0;
    bool started_ = false;
    double rate_ = 0.0;
};

// ---------------------------------------------------------------------------------------------------------------
// Premix fan: the fan speed sets the burner power (the pneumatic gas valve follows the air flow).
//   purge, ignition and post-purge: rpmPurge; Run: rpmRunMin ... rpmRunMax, linear in the power request.
// The speed is controlled by a PI on the tachometer reading, output PWM duty in permille.
// The run range starts above the fan check limit of the burner sequence (rpmok = 2400 rpm).
struct FanParams {
    double rpmPurge  = 3000.0;   // rpm, purge and ignition (rpmnom of the model)
    double rpmRunMin = 2700.0;   // rpm at Qmin (assumption)
    double rpmRunMax = 6000.0;   // rpm at Qmax (assumption)
    double Qmin = 2400.0, Qmax = 24000.0;   // W
    double Kp = 0.3;             // permille per rpm (fan: about 7 rpm per permille, time constant 1 s)
    double Ki = 0.3;             // permille per (rpm s), integral time = fan time constant
    double Ts = 0.01;            // s, fan task period
    double pulsesPerRev = 2.0;   // tach pulses per revolution
};

class FanControl {
public:
    explicit FanControl(const FanParams& p = FanParams()) : p_(p) {}
    // fanOn: fan command of the burner sequence; Qout: power released in Run (0 outside Run); rpm: measured
    uint16_t step(bool fanOn, double Qout, double rpm);
    double target() const { return target_; }
private:
    FanParams p_;
    double integ_ = 0.0;
    double target_ = 0.0;
};

// ---------------------------------------------------------------------------------------------------------------
// Hot water flow turbine (Hall sensor), pulses per litre (assumption, typical 400 ... 600).
struct FlowParams {
    double pulsesPerLitre = 450.0;
};

}  // namespace boiler
