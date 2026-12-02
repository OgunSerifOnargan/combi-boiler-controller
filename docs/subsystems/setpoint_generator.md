# Setpoint Generator

*Chooses the flow temperature setpoint by one of three methods (installer setting `hcmode`).*

[← all subsystems](README.md) · [design overview](../design.md) · Simulink path: `boiler_system/Control Software/Setpoint Generator`

![Setpoint Generator](../img/setpoint_generator.png)

## Description

- **hcmode 1, fixed setpoint:** the setpoint from the user panel (`tsetch`) is used directly.
- **hcmode 2, weather compensation:** a heating curve (1-D lookup table `hcx` → `hcy`) turns the outdoor temperature into a flow setpoint: colder outside, hotter flow.
- **hcmode 3, room compensation:** the heating curve plus a room PI controller (`Kpr`, `Kir`) that corrects the flow setpoint by the room error (`Troomset − Troom`); the PI runs at `Tsr` and has tracking anti-windup against the setpoint limits.
- The result is limited to `Tflowmin` ... `Tflowmax` (30 ... 75 °C).

Design choice: the room PI only shifts the curve instead of replacing it, so the curve gives a good first guess and the room loop only removes the remaining error (a slow loop: the house has a time constant of about 3 h).

## Inputs and outputs

| port | unit | meaning |
|---|---|---|
| **inputs** | | |
| `Toutdoor` | °C | outdoor temperature |
| `Troom` | °C | room temperature |
| `tsetch` | °C | heating setpoint from the user panel |
| **outputs** | | |
| `Tset` | °C | flow temperature setpoint |

## Parameters (`model/init_params.m`)

| name | value | comment |
|---|---|---|
| `Kir` | `0.002` | K/(K s), room PI integral gain |
| `Kpr` | `10` | K/K, room PI proportional gain (flow K per room K) |
| `Ktr` | `0.5` | tracking (anti-windup) coefficient of the room PI |
| `Tflowmax` | `75` | degC, upper limit of the flow temperature setpoint |
| `Tflowmin` | `30` | degC, lower limit of the flow temperature setpoint |
| `Troomset` | `21` | degC, room temperature setpoint |
| `Tsr` | `1` | s, room PI sample time |
| `hcmode` | `1` | 1 = fixed setpoint (step block) |
| `hcx` | `[-15 -5 5 15 20]` | degC, outdoor temperature breakpoints |
| `hcy` | `[75 62 49 36 30]` | degC, flow temperature setpoints |

## Verification

- Requirements and tests: REQ-HC-001 ... 004 (`test_hc.m`), REQ-RM-001 ... 003 (`test_room.m`), REQ-CH-005 (`test_ch_step.m`) · [requirements](../../requirements/REQUIREMENTS.md)
- C++: `boiler::SetpointGenerator` (`cpp/include/controllers.hpp`), back-to-back scenarios `curve`, `room`

## Limitations

No user shift of the heating curve. The room PI is slow on purpose; a cold house takes hours to reach the setpoint.
