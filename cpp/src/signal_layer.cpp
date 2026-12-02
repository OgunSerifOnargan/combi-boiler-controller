#include "signal_layer.hpp"

#include <cmath>

#include "control_blocks.hpp"

namespace boiler {

namespace {
// raw ADC value of the NTC divider at -40, -35, ..., 150 degC (10k, B3977, 10k pull-up, 12 bit), falling
constexpr int kNtcFirst = -40;
constexpr int kNtcStep = 5;
constexpr double kNtcRaw[] = {
    3998.0, 3957.6, 3904.0, 3834.1, 3745.3, 3634.9, 3501.1, 3343.3, 3162.2, 2960.5, 2742.2, 2513.1, 2279.4,
    2047.5, 1823.2, 1611.1, 1414.8, 1236.1, 1075.8, 933.8, 809.2, 700.6, 606.6, 525.6, 455.8, 395.9,
    344.5, 300.4, 262.5, 229.9, 201.9, 177.7, 156.8, 138.8, 123.1, 109.5, 97.6, 87.2, 78.1};
constexpr std::size_t kNtcN = sizeof(kNtcRaw) / sizeof(kNtcRaw[0]);
}  // namespace

double NtcConverter::toCelsius(uint16_t raw) {
    if (raw >= kRawOpen) return kOpen;
    if (raw <= kRawShort) return kShort;
    const double r = raw;
    // the table falls with the temperature; outside it extrapolate with the end segment
    std::size_t i = 0;
    if (r >= kNtcRaw[0]) i = 0;
    else if (r <= kNtcRaw[kNtcN - 1]) i = kNtcN - 2;
    else { while (i + 1 < kNtcN - 1 && r < kNtcRaw[i + 1]) ++i; }
    const double t0 = kNtcFirst + static_cast<double>(i) * kNtcStep;
    return t0 + kNtcStep * (r - kNtcRaw[i]) / (kNtcRaw[i + 1] - kNtcRaw[i]);
}

double PressureConverter::toBar(uint16_t raw, bool* sensorFault) {
    const double frac = raw / 4095.0;
    const bool bad = frac < 0.05 || frac > 0.95;
    if (sensorFault != nullptr) { *sensorFault = bad; }
    if (bad) return 0.0;                                   // fail-safe: no pressure -> burner blocked
    return clamp((frac - 0.10) / 0.80 * 4.0, 0.0, 4.0);
}

uint16_t FanControl::step(bool fanOn, double Qout, double rpm) {
    if (!fanOn) { integ_ = 0.0; target_ = 0.0; return 0; }
    if (Qout > 0.0) {
        const double f = clamp((Qout - p_.Qmin) / (p_.Qmax - p_.Qmin), 0.0, 1.0);
        target_ = p_.rpmRunMin + f * (p_.rpmRunMax - p_.rpmRunMin);
    } else {
        target_ = p_.rpmPurge;
    }
    const double e = target_ - rpm;
    const double u = p_.Kp * e + integ_;
    const double duty = clamp(u, 0.0, 1000.0);
    // integrate only while not saturated in the direction of the error (conditional anti-windup)
    if (!((u >= 1000.0 && e > 0) || (u <= 0.0 && e < 0))) integ_ += p_.Ki * e * p_.Ts;
    return static_cast<uint16_t>(std::lround(duty));
}

}  // namespace boiler
