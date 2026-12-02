# Tap (test harness)

*Hot water draw for the tests.*

[← all subsystems](README.md) · [design overview](../design.md) · Simulink path: `boiler_system/Tap`

![Tap (test harness)](../img/tap.png)

## Description

Steps `tap_on` / `tap_off` (flow `ftapset`), a flow step `tap_step` (`dflow` at `tflowstep`) and a day profile `tap_profile` (From Workspace table `tapprofile`, used by the case studies).

## Inputs and outputs

| port | unit | meaning |
|---|---|---|
| **outputs** | | |
| `ftap` | L/min | tap flow |

## Parameters (`model/init_params.m`)

| name | value | comment |
|---|---|---|
| `dflow` | `0` | L/min, change of the tap flow at tflowstep |
| `ftapset` | `10` | L/min, tap flow while the tap is open |
| `tapprofile` | `[0 0; 1e9 0]` | [s, L/min] tap flow table (From Workspace tap_profile in Tap, held, no interpolation); default: no draw |
| `tflowstep` | `1e9` | s, time the tap flow changes by dflow (Step block tap_step in Tap), 1e9 = never |
| `ttapoff` | `1e9` | s, time the tap closes again (1e9 = never) |
| `ttapon` | `1e9` | s, time the tap opens (1e9 = never) |

## Verification

- Requirements and tests: REQ-DHW, REQ-MM (`test_dhw.m`, `test_mode.m`) · [requirements](../../requirements/REQUIREMENTS.md)
