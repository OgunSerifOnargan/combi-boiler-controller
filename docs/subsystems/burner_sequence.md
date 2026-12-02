# BurnerSequence (Stateflow chart)

*The safety layer: may the burner run? Start sequence, flame supervision, protection, lockout.*

[← all subsystems](README.md) · [design overview](../design.md) · Simulink path: `boiler_system/Control Software/BurnerSequence`

![BurnerSequence (Stateflow chart)](../img/chart_burnersequence.png)

## Description

States: **0 Idle**, **1 PrePurge** (fan, gas closed, `tprepurge`), **2 Ignition** (gas and ignitor, flame must be proven within `tignsafety`, up to `nmax` attempts), **3 Run**, **4 PostPurge**, **5 Wait** (anti-cycling `tminoff`), **6 Lockout** (outside the superstate `Operation`: only a reset leaves it).

Protection, checked first in every sample, each debounced by `ndeb` samples (1 s): over-temperature (1), sensor range (2), ignition failure (3), flame loss (4), false flame (5), fan (6), water pressure (7, clears itself), STB (8, immediate), plausibility `Tflow < Tret − dTpl` in CH mode (9), no circulation (10), and warning 11 (no flow during the overrun). Resets only on a rising edge, at most `nrstmax` = 3. Pump: `pumpreq` OR power request OR overrun (60 ... 120 s, ends early when `Tflow − Tret < dTpo`).

A design view of the chart: [burner_sequence.svg](../burner_sequence.svg).

## Inputs and outputs

| port | unit | meaning |
|---|---|---|
| **inputs** | | |
| `Qreq` | W | power request of the mode manager |
| `Tflow` | °C | flow temperature reading (safety NTC, with injected fault offset) |
| `Tret` | °C | return temperature |
| `flameok` | 0/1 | flame signal |
| `rst` | 0/1 | reset button |
| `fanrpm` | rpm | fan speed |
| `pwater` | bar | water pressure |
| `stb` | 0/1 | safety limiter (STB) open |
| `flowfb` | 0/1 | flow feedback (flow switch), one sample delayed |
| `pumpreq` | 0/1 | pump request of the mode manager |
| `dhwmode` | 0/1 | hot water mode active (also preheat) |
| **outputs** | | |
| `Qout` | W | burner power command of the burner sequence |
| `fan` | 0/1 | fan command |
| `gas` | 0/1 | gas valve command |
| `ignitor` | 0/1 | ignitor command |
| `fault` | code | fault code (0 none, 1 ... 11) |
| `stateid` | code | burner sequence state (0 Idle ... 6 Lockout) |
| `pump` | 0/1 | pump command |

## Parameters (`model/init_params.m`)

| name | value | comment |
|---|---|---|
| `Qmax` | `24000` | W, maximum burner power (24 kW) |
| `Qmin` | `Qmax/turndown` | W, minimum burner power when burning (2.4 kW) |
| `Tlimit` | `90` | degC, soft limit: burner power is reduced above this flow temperature |
| `Tsmax` | `130` | degC, sensor reading above this is treated as a sensor fault (fault 2) |
| `Tsmin` | `-20` | degC, sensor reading below this is treated as a sensor fault (fault 2) |
| `Tstb` | `95` | degC, over-temperature limit: lockout (fault 1) |
| `dTmax` | `30` | K, maximum flow-return temperature difference, power is limited above it |
| `dTpl` | `5` | K, in Run the flow temperature may be at most this much below the return temperature |
| `dTpo` | `3` | K, the overrun ends early (after tpomin) when Tflow - Tret < dTpo for ndeb samples |
| `ndeb` | `round(tdeb/Tsch)` | -, debounce time in chart samples (chart parameter) |
| `nflowwarn` | `3` | -, no-flow events while the pump runs with the burner off (overrun) since power-up, from this count on warning 11 |
| `nmax` | `3` | -, ignition attempts before lockout (fault 3) |
| `npomin` | `round(tpomin/Tsch)` | -, minimum pump overrun time in chart samples (chart parameter) |
| `npumpoverrun` | `round(tpumpoverrun/Tsch)` | -, maximum pump overrun time in chart samples (chart parameter) |
| `nrstmax` | `3` | -, number of resets accepted since power-up, after that the lockout is permanent |
| `pstartmax` | `2.5` | bar, the burner may run again below this pressure (hysteresis against the upper limit) |
| `pstartmin` | `0.8` | bar, the burner may run again above this pressure (hysteresis against the lower limit) |
| `pstopmax` | `2.8` | bar, above this pressure the burner must not run (below the safety valve) |
| `pstopmin` | `0.5` | bar, below this pressure the burner must not run (used by the BurnerSequence chart) |
| `rpmok` | `0.8*rpmnom` | rpm, the fan counts as running at or above this speed (80 % of nominal), used by the BurnerSequence chart |
| `tflame` | `1` | s, time until the flame signal is proven after ignition |
| `tignsafety` | `3` | s, ignition safety time: gas closes if no flame by then |
| `tminoff` | `60` | s, anti-cycling: minimum time between burner stop and next start |
| `tminon` | `30` | s, minimum burn time after a start |
| `tpostpurge` | `10` | s, post-purge: fan runs, gas closed |
| `tprepurge` | `5` | s, pre-purge: fan runs, gas closed |

## Verification

- Requirements and tests: REQ-BS-001 ... 031 (`test_burner_sequence.m`, fault injection) · [requirements](../../requirements/REQUIREMENTS.md)
- C++: `boiler::BurnerSequence` (`cpp/include/burner_sequence.hpp`), back-to-back 24 scenarios, fuzz test of the safety rules

## Limitations

Protection works on sensor readings with their lag; plausibility only catches errors ≥ 5 K; see [limitations](../limitations.md).
