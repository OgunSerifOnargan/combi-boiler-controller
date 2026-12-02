# TRV (thermostatic radiator valves)

*All radiator valves of the house as one proportional valve.*

[← all subsystems](README.md) · [design overview](../design.md) · Simulink path: `boiler_system/Plant Model/Plant/HeatingCircuit/TRV`

![TRV (thermostatic radiator valves)](../img/plant_trv.png)

## Description

`opening = clamp((Ttrvset − Troom) / xptrv, trvmin, 1)`: fully open 2 K (`xptrv`) below the TRV setting, closed at the setting. Default `Ttrvset` = 100 °C, i.e. no TRVs.

## Inputs and outputs

| port | unit | meaning |
|---|---|---|
| **inputs** | | |
| `Troom` | °C | room temperature |
| **outputs** | | |
| `trv` | 0 ... 1 | TRV opening (0 closed, 1 open) |

## Parameters (`model/init_params.m`)

| name | value | comment |
|---|---|---|
| `Ttrvset` | `100` | degC, TRV setting; 100 = no TRV (always fully open, default) |
| `trvmin` | `0` | -, minimum opening (0 = can close completely) |
| `xptrv` | `2` | K, proportional band of the TRV (typical value, assumption) |

## Verification

- Requirements and tests: REQ-TRV-001 ... 004 (`test_trv.m`) · [requirements](../../requirements/REQUIREMENTS.md)

## Limitations

One lumped valve for the whole house.
