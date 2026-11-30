// burner.hpp
// Gas power and efficiency of the burner (Simulink subsystem "Burner").
#pragma once

#include <algorithm>

namespace boiler {

struct BurnerParams {
    double etanom  = 0.975;    // nominal efficiency (gas power = request / etanom)
    double Qgasmax = 24600.0;  // W, maximum gas power
};

// Gas power for a power request: Qgas = Qreq / etanom, limited to 0 ... Qgasmax
inline double gasPower(double Qreq, const BurnerParams& p = BurnerParams()) {
    return std::min(std::max(Qreq / p.etanom, 0.0), p.Qgasmax);
}

// Efficiency over the return temperature: 1.02 at 30 degC, 0.975 at 55 and 80 degC,
// linear in between, end values held (assumption between the datasheet points).
inline double efficiency(double Tret) {
    const double x[3] = {30.0, 55.0, 80.0};
    const double y[3] = {1.02, 0.975, 0.975};
    if (Tret <= x[0]) return y[0];
    if (Tret >= x[2]) return y[2];
    for (int i = 0; i < 2; ++i) {
        if (Tret <= x[i + 1]) return y[i] + (y[i + 1] - y[i]) * (Tret - x[i]) / (x[i + 1] - x[i]);
    }
    return y[2];
}

// Heat power delivered to the water
inline double heatPower(double Qgas, double Tret) { return efficiency(Tret) * Qgas; }

}  // namespace boiler
