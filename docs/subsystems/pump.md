# pump (circulation pump and flow switch)

*Water flow of the pump and the flow feedback.*

[← all subsystems](README.md) · [design overview](../design.md) · Simulink path: `boiler_system/Plant Model/pump`

![pump (circulation pump and flow switch)](../img/pump.png)

## Description

`flowfrac = pump_cmd · pump_health · pump_glitch`: the speed command times a Step block `pump_health` (pump dies at `tpumpfail`) and a From Workspace table `pumpglitch` (short stops). `flowfb` is the sign of the same product through a Unit Delay (`Tsch`): a flow switch that only says "water flows", one sample late (avoids an algebraic loop and matches the C++ code).

## Inputs and outputs

| port | unit | meaning |
|---|---|---|
| **inputs** | | |
| `pump_cmd` | 0 ... 1 | pump speed command |
| **outputs** | | |
| `flowfrac` | 0 ... 1 | water flow as a fraction of the full flow |
| `flowfb` | 0/1 | flow feedback (flow switch), one sample delayed |

## Parameters (`model/init_params.m`)

| name | value | comment |
|---|---|---|
| `Tsch` | `0.1` | s, controller sample time |
| `pumpglitch` | `[0 1; 1e9 1]` | [s, -] pump health table (From Workspace pump_glitch, held, no interpolation): 1 = ok, 0 = no flow; default always ok |
| `tpumpfail` | `1e9` | s, time the pump fails (stops), 1e9 = never happens |

## Verification

- Requirements and tests: REQ-BS-024 ... 027 (circulation, `test_burner_sequence.m`), REQ-PM-004 · [requirements](../../requirements/REQUIREMENTS.md)
- C++: input `flowfb` of `boiler::BurnerSequence`

## Limitations

Only a fully stopped pump is modelled; no partly blocked circuit, no air.
