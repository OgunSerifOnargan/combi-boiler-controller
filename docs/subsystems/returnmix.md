# ReturnMix

*Return temperature to the boiler, mixed from the two branches of the 3-way valve.*

[← all subsystems](README.md) · [design overview](../design.md) · Simulink path: `boiler_system/Plant Model/Plant/ReturnMix`

![ReturnMix](../img/plant_returnmix.png)

## Description

`Tret = Tr + v · (Tpo − Tr)`: the heating return for `v` = 0, the plate heat exchanger outlet for `v` = 1, mixed while the valve moves.

## Inputs and outputs

| port | unit | meaning |
|---|---|---|
| **inputs** | | |
| `v` | 0 ... 1 | 3-way valve position (0 heating, 1 hot water) |
| `Tr` | °C | radiator water temperature |
| `Tpo` | °C | primary water leaving the plate heat exchanger |
| **outputs** | | |
| `Tret` | °C | return temperature |

## Verification

- Requirements and tests: REQ-VL (`test_valve.m`) · [requirements](../../requirements/REQUIREMENTS.md)
