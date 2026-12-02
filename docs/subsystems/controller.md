# Controller (heating PI, `Controller.slx`)

*Turns the flow temperature error into a burner power request for heating.*

[← all subsystems](README.md) · [design overview](../design.md) · Simulink path: `Controller`

![Controller (heating PI, `Controller.slx`)](../img/controller.png)

## Description

Referenced model (`Controller.slx`, Model Reference block `Control Software/Controller`), so it can be tested and generated on its own.
- PI controller (`Kpch`, `Kich`) on `Tset − Tsens` with tracking anti-windup (`Ktch`) against the power limits.
- Output limited to `Qmin` ... `Qmax`; the burner cannot run below `Qmin` (turndown 1:10).
- Relay with hysteresis (`Honch`, `Hoffch` = ±3 K): the request switches off when the flow is 3 K above the setpoint and on again 3 K below. This is the burner on/off logic at low load, when the house needs less than `Qmin`.
- Zero-order hold at `Tsch` = 0.1 s (the control software sample time).

The gains were retuned in [case study 3](../case_studies.md#cs3) and checked on 24 virtual boilers in [case study 4](../case_studies.md#cs4).

## Inputs and outputs

| port | unit | meaning |
|---|---|---|
| **inputs** | | |
| `Tset` | °C | flow temperature setpoint |
| `Tsens` | °C | temperature reading of the sensor |
| **outputs** | | |
| `Qreq` | W | power request |

## Parameters (`model/init_params.m`)

| name | value | comment |
|---|---|---|
| `Kpch` | `3400` | W/K, proportional gain (case study 3/4, 2026-12-02: retuned, robust compromise; was 3000) |
| `Kich` | `7.3` | W/(K s), integral gain (case study 3/4; was 6) |
| `Ktch` | `0.005` | tracking (anti-windup) coefficient |
| `Honch` | `3` | K, burner on again when T <= setpoint - Honch |
| `Hoffch` | `3` | K, burner off when T >= setpoint + Hoffch |
| `Qmin` | `Qmax/turndown` | W, minimum burner power when burning (2.4 kW) |
| `Qmax` | `24000` | W, maximum burner power (24 kW) |
| `Tsch` | `0.1` | s, controller sample time |

## Verification

- Requirements and tests: REQ-CH-001 ... 008 (`test_ch_basic.m`, `test_ch_step.m`, `test_ch_low.m`) · [requirements](../../requirements/REQUIREMENTS.md)
- C++: `boiler::ChController` (`cpp/include/controllers.hpp`)

## Limitations

Fixed gains; on the ±30 % plant corners the overshoot can exceed 0.5 K ([case study 4](../case_studies.md#cs4)).
