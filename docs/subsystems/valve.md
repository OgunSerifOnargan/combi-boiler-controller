# Valve (3-way diverter valve)

*Position of the 3-way valve with its travel time.*

[← all subsystems](README.md) · [design overview](../design.md) · Simulink path: `boiler_system/Plant Model/Valve`

![Valve (3-way diverter valve)](../img/valve.png)

## Description

Rate limiter ±1/`tvalve` per second (`tvalve` = 6 s from end to end). Atomic at `Tsch` (a continuous rate limiter made the variable-step solver stall).

## Inputs and outputs

| port | unit | meaning |
|---|---|---|
| **inputs** | | |
| `vcmd` | 0 ... 1 | 3-way valve command (0 heating, 1 hot water) |
| **outputs** | | |
| `v` | 0 ... 1 | 3-way valve position (0 heating, 1 hot water) |

## Parameters (`model/init_params.m`)

| name | value | comment |
|---|---|---|
| `tvalve` | `6` | s, valve travel time from one end to the other (motorised valve) |

## Verification

- Requirements and tests: REQ-VL-001 (`test_valve.m`) · [requirements](../../requirements/REQUIREMENTS.md)

## Limitations

No stuck-valve fault injection; a stuck valve is not detected.
