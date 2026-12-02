# CHDemand (heating demand)

*Decides whether the house wants heat at all, depending on the setpoint method.*

[← all subsystems](README.md) · [design overview](../design.md) · Simulink path: `boiler_system/Control Software/CHDemand`

![CHDemand (heating demand)](../img/ch_demand.png)

## Description

- **hcmode 1:** always 1 (fixed setpoint: the pump and the heating run whenever heating is enabled).
- **hcmode 2, summer switch:** relay on the outdoor temperature: demand off at `Tsumoff` = 20 °C, on again at `Tsumon` = 18 °C.
- **hcmode 3, room thermostat:** relay on the room temperature: off at `Troomset + dTthoff` (+1.0 K), on at `Troomset + dTthon` (+0.5 K), like the contact of a room thermostat.

The mode manager combines this with the panel switch: heating is active when `chen` AND `chdem`.

## Inputs and outputs

| port | unit | meaning |
|---|---|---|
| **inputs** | | |
| `Toutdoor` | °C | outdoor temperature |
| `Troom` | °C | room temperature |
| **outputs** | | |
| `chdem` | 0/1 | heating demand |

## Parameters (`model/init_params.m`)

| name | value | comment |
|---|---|---|
| `Troomset` | `21` | degC, room temperature setpoint |
| `Tsumoff` | `20` | degC, hcmode 2: no heating demand at or above this outdoor temperature (summer) |
| `Tsumon` | `18` | degC, hcmode 2: heating demand again at or below this outdoor temperature |
| `dTthoff` | `1.0` | K, hcmode 3 (Thermostat): contact opens when the room is Troomset + dTthoff or warmer |
| `dTthon` | `0.5` | K, hcmode 3 (Thermostat): contact closes again at Troomset + dTthon or colder |
| `hcmode` | `1` | 1 = fixed setpoint (step block) |

## Verification

- Requirements and tests: REQ-MM-006, REQ-MM-007 (`test_mode.m`) · [requirements](../../requirements/REQUIREMENTS.md)
- C++: `boiler::ChDemand` (`cpp/include/controllers.hpp`)

## Limitations

Thresholds are assumptions.
