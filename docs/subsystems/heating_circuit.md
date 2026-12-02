# HeatingCircuit (radiators)

*The radiators: heat from the boiler water to the room, return temperature of the circuit.*

[← all subsystems](README.md) · [design overview](../design.md) · Simulink path: `boiler_system/Plant Model/Plant/HeatingCircuit`

![HeatingCircuit (radiators)](../img/plant_heatingcircuit.png)

## Description

- Radiator water node: `Crad · dTr/dt = Qch − Qrad`.
- Heat to the room: `Qrad = Krad · (Tmean − Troom)^nrad` with the radiator exponent `nrad` = 1.3 (sized for 4 kW at 58 °C mean).
- [RadiatorFlow](radiatorflow.md) gives the heat carried in (`Qch`) and the mean temperature, [TRV](trv.md) the valve opening.
- Bypass: the return of the circuit is `Tr + (1 − opening) · (Tf − Tr)`: when the TRVs close, the water goes back unused.

## Inputs and outputs

| port | unit | meaning |
|---|---|---|
| **inputs** | | |
| `Tf` | °C | temperature of the primary heat exchanger (boiler flow) |
| `pump` | 0 ... 1 | pump flow fraction |
| `v` | 0 ... 1 | 3-way valve position (0 heating, 1 hot water) |
| `Troom` | °C | room temperature |
| **outputs** | | |
| `Qch` | W | heat carried to the heating circuit |
| `Qrad` | W | heat given off by the radiators to the room |
| `Tr` | °C | radiator water temperature |

## Parameters (`model/init_params.m`)

| name | value | comment |
|---|---|---|
| `Crad` | `100000` | J/K, thermal capacity of the radiators and pipes (about 24 L water), assumption |
| `Krad` | `35.2` | W/K^nrad, radiator heat emission coefficient (sized for 4 kW at mean 58 degC / room 20 degC) |
| `Tamb` | `20` | degC, initial room temperature and initial water temperature |
| `nrad` | `1.3` | radiator exponent (typical 1.2 ... 1.4) |

## Verification

- Requirements and tests: REQ-TRV-001 ... 004 (`test_trv.m`), REQ-RM (`test_room.m`) · [requirements](../../requirements/REQUIREMENTS.md)

## Limitations

One lumped radiator node: the return equals the radiator temperature, so a lower flow does not lower the return at equal comfort ([case study 6](../case_studies.md#cs6)). Single zone, no hydraulic balancing.
