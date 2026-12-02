# ModeManager (Stateflow chart)

*The application layer: decides what the boiler does (heat the house, make hot water, protect).*

[← all subsystems](README.md) · [design overview](../design.md) · Simulink path: `boiler_system/Control Software/ModeManager`

![ModeManager (Stateflow chart)](../img/chart_modemanager.png)

## Description

States: **0 Standby**, **1 CH** (heating), **2 DHW** (hot water, priority from every state), **3 Frost** (flow reading ≤ `Tfron` 5 °C: pump on, burner at `Qmin` until `Tfroff` 15 °C), **4 AntiSeize** (after 24 h without a pump run: pump for `tasrun` 20 s and the 3-way valve moved), **5 Preheat** (comfort / eco + demand: keeps the plate heat exchanger between `Tkeepon` 40 and `Tkeepoff` 45 °C).

Outputs: the power request (`Qch`, `Qdhw`, `Qmin` or 0), the 3-way valve command (rests at the hot water side in Standby, so the heat stays in the boiler), the pump request (`pumpctl`: continuous or only with demand) and `dhwmode` (the burner sequence skips the anti-cycling times for hot water).

A design view of the chart: [mode_manager.svg](../mode_manager.svg). Discrete at `Tsch`, executed at initialisation.

## Inputs and outputs

| port | unit | meaning |
|---|---|---|
| **inputs** | | |
| `ftap` | L/min | tap flow |
| `Qch` | W | power request of the heating controller |
| `Qdhw` | W | power request of the hot water controller |
| `chen` | 0/1 | heating enabled on the panel |
| `dhwen` | 0/1 | hot water enabled on the panel |
| `chdem` | 0/1 | heating demand |
| `Tflow` | °C | flow temperature reading |
| `Tdhw` | °C | hot water temperature (plate heat exchanger) |
| `dhwcomfort` | 0/1/2 | hot water setting (0 comfort, 1 eco, 2 eco + demand) |
| **outputs** | | |
| `Qreq` | W | power request |
| `vcmd` | 0 ... 1 | 3-way valve command (0 heating, 1 hot water) |
| `pumpreq` | 0/1 | pump request of the mode manager |
| `mode` | code | mode (0 Standby, 1 CH, 2 DHW, 3 Frost, 4 AntiSeize, 5 Preheat) |
| `dhwmode` | 0/1 | hot water mode active (also preheat) |

## Parameters (`model/init_params.m`)

| name | value | comment |
|---|---|---|
| `Qmin` | `Qmax/turndown` | W, minimum burner power when burning (2.4 kW) |
| `Tfroff` | `15` | degC, frost protection ends at or above this flow temperature reading |
| `Tfron` | `5` | degC, frost protection starts (Standby) at or below this flow temperature reading |
| `Tkeepoff` | `45` | degC, preheat ends at or above this hot water temperature (= Tdhwset, assumption) |
| `Tkeepon` | `40` | degC, comfort: preheat starts at or below this hot water temperature (assumption) |
| `flowoff` | `2.0` | L/min, DHW request off |
| `flowon` | `2.5` | L/min, DHW request on (mode manager and DHW controller) |
| `nas` | `round(tas/Tsch)` | -, anti-seizing idle time in chart samples (chart parameter) |
| `pumpctl` | `0` | -, pump in CH mode: 0 = runs all the time, 1 = only with burner request and overrun (Bosch 3-d2 "intelligent shutdown") |
| `tasrun` | `20` | s, anti-seizing run time (pump on, valve to DHW and back) |
| `tpulse` | `5` | s, eco + demand: a tap opening shorter than this is a demand signal (assumption) |

## Verification

- Requirements and tests: REQ-MM-001 ... 012 (`test_mode.m`) · [requirements](../../requirements/REQUIREMENTS.md)
- C++: `boiler::ModeManager` (`cpp/include/mode_manager.hpp`, `cpp/src/mode_manager.cpp`), back-to-back against the whole control software

## Limitations

Frost protection uses the flow reading only. Anti-seizing counts the idle time in Standby only.
