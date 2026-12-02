# RadiatorFlow

*Heat carried by the water into the radiators and their mean temperature.*

[← all subsystems](README.md) · [design overview](../design.md) · Simulink path: `boiler_system/Plant Model/Plant/HeatingCircuit/RadiatorFlow`

![RadiatorFlow](../img/plant_radiatorflow.png)

## Description

`phi = pump · (1 − v) · opening` (pump speed, share of the flow that goes to heating, TRV opening); `Qch = phi · mdot · cpw · (Tf − Tr)`; `Tmean = Tr + 0.5 · phi · (Tf − Tr)`.

## Inputs and outputs

| port | unit | meaning |
|---|---|---|
| **inputs** | | |
| `pump` | 0 ... 1 | pump flow fraction |
| `dT` | K | flow minus radiator temperature / derivative of the pipe segments |
| `one_minus_v` | 0 ... 1 | share of the primary flow that goes to the heating circuit |
| `Tr` | °C | radiator water temperature |
| `opening` | 0 ... 1 | TRV opening |
| **outputs** | | |
| `Qch` | W | heat carried to the heating circuit |
| `Tmean` | °C | mean radiator temperature |

## Parameters (`model/init_params.m`)

| name | value | comment |
|---|---|---|
| `cpw` | `4186` | J/(kg K), specific heat of water |
| `mdot` | `0.25` | kg/s, heating water mass flow of the pump (15 L/min), assumption |

## Verification

- Requirements and tests: REQ-TRV (`test_trv.m`) · [requirements](../../requirements/REQUIREMENTS.md)

## Limitations

Flow proportional to the pump speed and the valve position (no pressure model).
