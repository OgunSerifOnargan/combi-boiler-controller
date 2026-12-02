# User Panel (test harness)

*The settings of the boiler's user panel as test inputs.*

[← all subsystems](README.md) · [design overview](../design.md) · Simulink path: `boiler_system/User Panel`

![User Panel (test harness)](../img/user_panel.png)

## Description

Step blocks for heating on/off (`chen`), hot water on/off (`dhwen`), heating setpoint (`tsetch`), hot water setpoint (`Tdhwset`) and the eco button (`dhwcomfort`), each with a start value, an end value and a step time. On the board these come from the display board ([hardware interface](../hardware_interface.md)).

## Inputs and outputs

| port | unit | meaning |
|---|---|---|
| **outputs** | | |
| `chen` | 0/1 | heating enabled on the panel |
| `dhwen` | 0/1 | hot water enabled on the panel |
| `tsetch` | °C | heating setpoint from the user panel |
| `Tdhwset` | °C | hot water setpoint from the user panel |
| `dhwcomfort` | 0/1/2 | hot water setting (0 comfort, 1 eco, 2 eco + demand) |

## Parameters (`model/init_params.m`)

| name | value | comment |
|---|---|---|
| `Tdhwset` | `45` | degC, hot water setpoint |
| `Tdhwsetend` | `Tdhwset` | degC, hot water setpoint after tdhwset (Tdhwset itself is defined in the DHW section) |
| `chen` | `1` | -, CH enable (user setting, User Panel step chen_step), 1 = heating on, 0 = off (mode manager Standby) |
| `chenend` | `chen` | -, CH enable after tchen |
| `dhwcomfort` | `1` | -, 0 = comfort (keep the plate heat exchanger warm), 1 = eco (default here), 2 = eco + demand signal (user panel step dhwcomfort_step) |
| `dhwcomfortend` | `dhwcomfort` | -, setting after tdhwcomfort |
| `dhwen` | `1` | -, DHW enable (user setting, 1 = hot water on) |
| `dhwenend` | `dhwen` | -, DHW enable after tdhwen |
| `tchen` | `1e9` | s, time the CH switch changes |
| `tdhwcomfort` | `1e9` | s, time the comfort/eco setting changes |
| `tdhwen` | `1e9` | s, time the DHW switch changes |
| `tdhwset` | `1e9` | s, time the hot water setpoint changes |
| `tsetfinal` | `60` | degC, setpoint after the step |
| `tsetinit` | `60` | degC, setpoint before the step |
| `tstep` | `200` | s, time of the step |

## Verification

- Requirements and tests: REQ-MM (`test_mode.m`) · [requirements](../../requirements/REQUIREMENTS.md)
- C++: `PanelSettings` (`cpp/include/hal.hpp`), input validation `boiler::sanitize` (REQ-IN)
