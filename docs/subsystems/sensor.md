# Sensor (flow NTC)

*The flow temperature reading as the control software sees it.*

[← all subsystems](README.md) · [design overview](../design.md) · Simulink path: `boiler_system/Plant Model/Sensor`

![Sensor (flow NTC)](../img/sensor.png)

## Description

First-order lag (`tauntc` = 5 s) and quantisation (`qntc` = 0.1 K) of the true temperature. The real NTC curve, ADC and broken-wire checks are in the C++ signal layer.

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

- Requirements and tests: REQ-CH-003 (resolution) · [requirements](../../requirements/REQUIREMENTS.md)
- C++: `NtcConverter` (`cpp/include/signal_layer.hpp`)

## Limitations

No noise, no drift.
