# Burner

*Turns the power request into gas power and heat into the water.*

[← all subsystems](README.md) · [design overview](../design.md) · Simulink path: `boiler_system/Plant Model/Burner`

![Burner](../img/burner.png)

## Description

- Gas power `Qgas = Qreq / etanom`, limited to `Qgasmax` (24.6 kW, datasheet value of a 24 kW condensing boiler).
- Heat into the water `Qheat = Qgas · η(Tret)`: the efficiency comes from a lookup table on the return temperature (`etax`, `etay`): 0.975 above the dew point (about 55 °C), rising to 1.02 at 30 °C (condensing, related to the lower heating value).

## Inputs and outputs

| port | unit | meaning |
|---|---|---|
| **inputs** | | |
| `Qreq` | W | power request |
| `Tret` | °C | return temperature |
| **outputs** | | |
| `Qheat` | W | heat into the water |
| `Qgas` | W | gas power (fuel input) |

## Parameters (`model/init_params.m`)

| name | value | comment |
|---|---|---|
| `Qgasmax` | `24600` | W, maximum gas power (24.6 kW, datasheet) |
| `etanom` | `0.975` | -, efficiency the controller assumes (80/60 operating point), Qgas = Qreq/etanom |
| `etax` | `[30 55 80]` | degC, return temperature breakpoints |
| `etay` | `[1.02 0.975 0.975]` | -, efficiency: 0.975 above the dew point (about 55 degC), rises to 1.02 at 30 degC (condensing), assumption between the datasheet points |

## Verification

- Requirements and tests: REQ-BR-001, REQ-BR-002 (`test_burner.m`) · [requirements](../../requirements/REQUIREMENTS.md)
- C++: `boiler::gasPower`, `boiler::heatPower` (`cpp/include/burner.hpp`)

## Limitations

Efficiency between the datasheet points is an assumption; no burner dynamics.
