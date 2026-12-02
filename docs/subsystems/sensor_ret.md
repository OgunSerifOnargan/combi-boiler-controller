# SensorRet (return NTC)

*The return temperature reading.*

[← all subsystems](README.md) · [design overview](../design.md) · Simulink path: `boiler_system/Plant Model/SensorRet`

![SensorRet (return NTC)](../img/sensor_ret.png)

## Description

Same model as the flow sensor (lag `tauntc`, quantisation `qntc`). The plausibility check and the pump ΔT control use this reading; it was added after closed TRVs caused a false plausibility fault with the ideal return value.

## Inputs and outputs

| port | unit | meaning |
|---|---|---|
| **inputs** | | |
| `Tmeas` | °C | true water temperature at the sensor |
| **outputs** | | |
| `Tsens` | °C | temperature reading of the sensor |

## Parameters (`model/init_params.m`)

| name | value | comment |
|---|---|---|
| `Tamb` | `20` | degC, initial room temperature and initial water temperature |
| `qntc` | `0.1` | K, resolution of the temperature reading (ADC step), assumption |
| `tauntc` | `5` | s, thermal time constant of the sensor, assumption (datasheets: 1.5 ... 8 s) |

## Verification

- Requirements and tests: REQ-BS-031, REQ-PM-007 · [requirements](../../requirements/REQUIREMENTS.md)
