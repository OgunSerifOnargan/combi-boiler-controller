# Fan

*Speed of the combustion fan as the burner sequence sees it.*

[← all subsystems](README.md) · [design overview](../design.md) · Simulink path: `boiler_system/Plant Model/Fan`

![Fan](../img/fan.png)

## Description

First-order response (`tauf` = 1 s) to the fan command, scaled to `rpmnom` (3000 rpm); a Step block `fanhealth` stops the fan at `tfanfail` to test fault 6 (`rpmok` = 2400 rpm).

## Inputs and outputs

| port | unit | meaning |
|---|---|---|
| **inputs** | | |
| `fan` | 0/1 | fan command |
| **outputs** | | |
| `fanrpm` | rpm | fan speed |

## Parameters (`model/init_params.m`)

| name | value | comment |
|---|---|---|
| `rpmnom` | `3000` | rpm, fan speed when the fan command is on (pre-purge, ignition, run, post-purge) |
| `tauf` | `1.0` | s, time constant of the fan speed (first order) |
| `tfanfail` | `1e9` | s, time the fan stops (blocked or driver failure), 1e9 = never happens |

## Verification

- Requirements and tests: REQ-BS fan fault (`test_burner_sequence.m`) · [requirements](../../requirements/REQUIREMENTS.md)
- C++: fan speed control in the signal layer (`FanControl`, `cpp/include/signal_layer.hpp`)

## Limitations

Stuck fan only; no tach quantisation.
