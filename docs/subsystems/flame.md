# Flame

*Flame signal for the burner sequence, with fault injection.*

[← all subsystems](README.md) · [design overview](../design.md) · Simulink path: `boiler_system/Plant Model/flame`

![Flame](../img/flame.png)

## Description

`flame = (gas of the previous sample AND flameenable) OR falseflame`. The one-sample delay means the chart has to prove the flame like a real controller (and avoids an algebraic loop). Step blocks: `flameenable` goes to 0 at `tflamefail` (no flame / flame loss), `falseflame` goes to 1 at `tfalseflame` (flame signal with the gas closed).

## Inputs and outputs

| port | unit | meaning |
|---|---|---|
| **inputs** | | |
| `gas` | 0/1 | gas valve command |
| **outputs** | | |
| `flame` | 0/1 | flame signal |

## Parameters (`model/init_params.m`)

| name | value | comment |
|---|---|---|
| `Tsch` | `0.1` | s, controller sample time |
| `tfalseflame` | `1e9` | s, time a flame signal appears although the gas valve is closed (false flame, fault 5) |
| `tflamefail` | `1e9` | s, time the flame signal drops to 0 (0 = no flame from the start, ignition failure) |

## Verification

- Requirements and tests: REQ-BS ignition, flame loss and false flame (`test_burner_sequence.m`) · [requirements](../../requirements/REQUIREMENTS.md)
- C++: input `flameok` of `boiler::BurnerSequence`

## Limitations

Ideal flame sensor, no ignition delay.
