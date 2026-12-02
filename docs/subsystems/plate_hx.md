# PlateHX (plate heat exchanger, hot water)

*Heats the tap water from the primary water.*

[← all subsystems](README.md) · [design overview](../design.md) · Simulink path: `boiler_system/Plant Model/Plant/PlateHX`

![PlateHX (plate heat exchanger, hot water)](../img/plant_platehx.png)

## Description

- Heat through the plate heat exchanger: `Gphe · (Tf − Tdhw)`, scaled with the pump flow and the valve position (only primary water that goes to the hot water side transfers heat).
- Hot water node: `Cdhw · dTdhw/dt = Qphe − Qtap − UAphe · (Tdhw − Tboiler)` with the tap load `Qtap = cpw · ftap/60 · (Tdhw − Tin)` and a standby loss (`UAphe` = 0.5 W/K).
- `Tpo`: primary water leaving the plate heat exchanger, goes to [ReturnMix](returnmix.md).

## Inputs and outputs

| port | unit | meaning |
|---|---|---|
| **inputs** | | |
| `Tf` | °C | temperature of the primary heat exchanger (boiler flow) |
| `pump` | 0 ... 1 | pump flow fraction |
| `v` | 0 ... 1 | 3-way valve position (0 heating, 1 hot water) |
| `ftap` | L/min | tap flow |
| **outputs** | | |
| `Qphe` | W | heat through the plate heat exchanger |
| `Tpo` | °C | primary water leaving the plate heat exchanger |
| `Tdhw` | °C | hot water temperature (plate heat exchanger) |

## Parameters (`model/init_params.m`)

| name | value | comment |
|---|---|---|
| `Cdhw` | `4000` | J/K, tap water side of the plate heat exchanger (water + plates), assumption |
| `Gphe` | `900` | W/K, heat transfer of the plate heat exchanger (must stay below mdot*cpw = 1046 W/K) |
| `Tamb` | `20` | degC, initial room temperature and initial water temperature |
| `Tboiler` | `20` | degC, temperature around the boiler |
| `Tin` | `15` | degC, mains water temperature |
| `UAphe` | `0.5` | W/K, plate heat exchanger to the surroundings |
| `cpw` | `4186` | J/(kg K), specific heat of water |
| `mdot` | `0.25` | kg/s, heating water mass flow of the pump (15 L/min), assumption |

## Verification

- Requirements and tests: REQ-VL-001 ... 005 (`test_valve.m`), REQ-DHW (`test_dhw.m`) · [requirements](../../requirements/REQUIREMENTS.md)

## Limitations

Single node, constant `Gphe` = 900 W/K (conservative, so hot water comes somewhat slower than in a real combi).
