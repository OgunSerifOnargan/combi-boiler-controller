# PrimaryHX (primary heat exchanger)

*Temperature of the boiler water (the flow temperature).*

[← all subsystems](README.md) · [design overview](../design.md) · Simulink path: `boiler_system/Plant Model/Plant/PrimaryHX`

![PrimaryHX (primary heat exchanger)](../img/plant_primaryhx.png)

## Description

One thermal node: `Chx · dTf/dt = Qheat − Qch − Qphe − UAhx · (Tf − Tboiler)`. Heat comes from the burner and goes to the heating circuit, to the plate heat exchanger and as standby loss to the casing (`UAhx` = 1 W/K, `Tboiler` = 20 °C). `Chx` = 10 kJ/K (water and metal).

## Inputs and outputs

| port | unit | meaning |
|---|---|---|
| **inputs** | | |
| `Qphe` | W | heat through the plate heat exchanger |
| `Qheat` | W | heat into the water |
| `Qch` | W | heat carried to the heating circuit |
| **outputs** | | |
| `Tf` | °C | temperature of the primary heat exchanger (boiler flow) |

## Parameters (`model/init_params.m`)

| name | value | comment |
|---|---|---|
| `Chx` | `10000` | J/K, thermal capacity of the boiler heat exchanger (water + metal), assumption |
| `Tamb` | `20` | degC, initial room temperature and initial water temperature |
| `Tboiler` | `20` | degC, temperature around the boiler |
| `UAhx` | `1.0` | W/K, primary heat exchanger and casing to the surroundings |

## Verification

- Requirements and tests: REQ-CH (`test_ch_*.m`), REQ-VL (`test_valve.m`) · [requirements](../../requirements/REQUIREMENTS.md)

## Limitations

One node: no separate metal mass, so the residual heat after a burn is not modelled.
