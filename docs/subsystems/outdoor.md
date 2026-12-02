# Outdoor

*Outdoor temperature over the day.*

[← all subsystems](README.md) · [design overview](../design.md) · Simulink path: `boiler_system/Plant Model/Outdoor`

![Outdoor](../img/outdoor.png)

## Description

`Toutdoor + Toutamp · sin(...)`: a mean value and one sine per day (`Toutamp` = 0 gives a constant outdoor temperature, used by most tests and case studies).

## Inputs and outputs

| port | unit | meaning |
|---|---|---|
| **outputs** | | |
| `Toutdoor` | °C | outdoor temperature |

## Parameters (`model/init_params.m`)

| name | value | comment |
|---|---|---|
| `Toutamp` | `0` | degC, daily swing amplitude (0 = constant) |
| `Toutdoor` | `5` | degC, daily mean outdoor temperature |

## Verification

- Requirements and tests: REQ-HC (`test_hc.m`) · [requirements](../../requirements/REQUIREMENTS.md)

## Limitations

No weather data.
