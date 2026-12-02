// control_blocks.hpp
// Small building blocks that mirror the Simulink library blocks used in the control software:
// Relay (hysteresis), discrete PI with tracking and external reset (Discrete PID Controller block,
// Forward Euler, parallel form, D = 0), saturation and a 1-D table with linear interpolation.
// No heap, no exceptions; every block keeps its own state.
#pragma once

#include <algorithm>
#include <cstddef>

namespace boiler {

inline double clamp(double x, double lo, double hi) { return std::min(std::max(x, lo), hi); }

// Simulink Relay: switches on when u >= on, off when u <= off, keeps its state in between.
// Starts in the off state (Simulink default "initial output: off").
class Relay {
public:
    Relay(double on, double off) : on_(on), off_(off) {}
    bool step(double u) {
        if (u >= on_) state_ = true;
        else if (u <= off_) state_ = false;
        return state_;
    }
    bool state() const { return state_; }
    void setThresholds(double on, double off) { on_ = on; off_ = off; }
private:
    double on_, off_;
    bool state_ = false;
};

// Discrete PI, Forward Euler integrator, tracking anti-windup and level reset, like the Simulink
// Discrete PID Controller block with: Controller PI (or PID with D = 0), Integrator method Forward Euler,
// tracking mode on, external reset "level", no output limit inside the block.
//   u[k]   = Kp e[k] + x[k]                (x = integrator state; x = 0 while reset is active)
//   x[k+1] = x[k] + Ts (Ki e[k] + Kt (tr[k] - u[k]))
// The tracking signal tr is the limited value that was actually applied (back-calculation).
class DiscretePi {
public:
    DiscretePi(double Kp, double Ki, double Kt, double Ts) : Kp_(Kp), Ki_(Ki), Kt_(Kt), Ts_(Ts) {}

    // output for this sample (call before update)
    double output(double e, bool reset) {
        if (reset) x_ = 0.0;
        return Kp_ * e + x_;
    }
    // integrator update with the tracking signal of this sample
    void update(double e, double u, double tr, bool reset) {
        if (reset) { x_ = 0.0; return; }
        x_ += Ts_ * (Ki_ * e + Kt_ * (tr - u));
    }
    double state() const { return x_; }
private:
    double Kp_, Ki_, Kt_, Ts_;
    double x_ = 0.0;
};

// 1-D table, linear interpolation, linear extrapolation outside (Simulink "Linear point-slope", "Linear")
template <std::size_t N>
double interp1(const double (&x)[N], const double (&y)[N], double u) {
    static_assert(N >= 2, "table needs two points");
    std::size_t i = 0;
    if (u <= x[0]) i = 0;
    else if (u >= x[N - 1]) i = N - 2;
    else { while (i + 1 < N - 1 && u > x[i + 1]) ++i; }
    return y[i] + (y[i + 1] - y[i]) * (u - x[i]) / (x[i + 1] - x[i]);
}

}  // namespace boiler
