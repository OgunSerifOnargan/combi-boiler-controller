# DHWController (hot water)

*Computes the burner power for instantaneous hot water at the tap.*

[← all subsystems](README.md) · [design overview](../design.md) · Simulink path: `boiler_system/Control Software/DHWController`

![DHWController (hot water)](../img/dhw_controller.png)

## Description

- **Feed-forward:** the power the tap water needs, `cpw · ftap/60 · (Tdhwset − Tin)`, so the burner reacts at once to a tap opening or a flow change (`ffon` switches it on).
- **PI** (`Kpdhw`, `Kidhw`, anti-windup `Ktdhw`) on `Tdhwset − Tdhw` removes the remaining error.
- **Flow relay** (`flowon` 2.5 / `flowoff` 2.0 L/min): the controller only requests power while water is drawn.
- **Temperature relay** (`Hon`, `Hoff` = ±3 K): at a very small draw the minimum power is too much, so the burner switches on and off.
- Output limited to `Qmindhw` ... `Qmaxdhw`. Atomic subsystem at `Tsch` (a continuous relay here made the variable-step solver stall).

## Inputs and outputs

| port | unit | meaning |
|---|---|---|
| **inputs** | | |
| `Tdhw` | °C | hot water temperature (plate heat exchanger) |
| `ftap` | L/min | tap flow |
| `Tdhwset` | °C | hot water setpoint from the user panel |
| **outputs** | | |
| `Qdhw` | W | power request of the hot water controller |

## Parameters (`model/init_params.m`)

| name | value | comment |
|---|---|---|
| `Hoff` | `3` | K, burner off at setpoint + Hoff |
| `Hon` | `3` | K, burner on at setpoint - Hon |
| `Kidhw` | `230` | W/(K s), integral gain (case study 3/4; was 60) |
| `Kpdhw` | `1270` | W/K, proportional gain (case study 3/4, 2026-12-02: optimised; was 600) |
| `Ktdhw` | `3` | tracking coefficient |
| `Qmaxdhw` | `Qmax` | W |
| `Qmindhw` | `Qmin` | W |
| `Tin` | `15` | degC, mains water temperature |
| `cpw` | `4186` | J/(kg K), specific heat of water |
| `ffon` | `1` | 1 = flow feed-forward on: ffon*cpw/60*ftap*(Tdhwset - Tin) (block G_ff in DHWController) |
| `flowoff` | `2.0` | L/min, DHW request off |
| `flowon` | `2.5` | L/min, DHW request on (mode manager and DHW controller) |

## Verification

- Requirements and tests: REQ-DHW-001 ... 010 (`test_dhw.m`) · [requirements](../../requirements/REQUIREMENTS.md)
- C++: `boiler::DhwController` (`cpp/include/controllers.hpp`)

## Limitations

The mains temperature `Tin` is a parameter (no inlet sensor). Tuned for 8 L/min.
