# House Model

*Room temperature of the house.*

[← all subsystems](README.md) · [design overview](../design.md) · Simulink path: `boiler_system/Plant Model/House Model`

![House Model](../img/house_model.png)

## Description

One node: `Croom · dTroom/dt = Qrad − UAh · (Troom − Toutdoor)`, `Croom` = 2 MJ/K, `UAh` = 190 W/K (time constant about 3 h, heat loss about 4 kW at 0 °C outdoor).

## Inputs and outputs

| port | unit | meaning |
|---|---|---|
| **inputs** | | |
| `Toutdoor` | °C | outdoor temperature |
| `Qrad` | W | heat from the radiators |
| **outputs** | | |
| `Troom` | °C | room temperature |

## Parameters (`model/init_params.m`)

| name | value | comment |
|---|---|---|
| `Croom` | `2e6` | J/K, thermal capacity of the house (time constant Croom/UAh about 3 h) |
| `Tamb` | `20` | degC, initial room temperature and initial water temperature |
| `UAh` | `190` | W/K, house heat loss to outside |

## Verification

- Requirements and tests: REQ-RM (`test_room.m`) · [requirements](../../requirements/REQUIREMENTS.md)

## Limitations

Single zone, no solar or internal gains.
