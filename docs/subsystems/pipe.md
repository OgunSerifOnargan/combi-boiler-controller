# Pipe (hot water pipe to the tap)

*Temperature at the tap after the pipe from the boiler.*

[← all subsystems](README.md) · [design overview](../design.md) · Simulink path: `boiler_system/Plant Model/Pipe`

![Pipe (hot water pipe to the tap)](../img/pipe.png)

```matlab
function [dT, Tout] = pipe_deriv(T, Tin1, ftap, cpipe, cpw, Vpipe, Npipe, UApipe, Tboiler)
% Pipe from the boiler to the tap, Npipe lumped segments (T = segment temperatures, degC).
% Water flows from segment 1 to Npipe; every segment loses heat to Tboiler. Tout = water at the tap.
Cseg  = cpipe * cpw * Vpipe / Npipe;      % J/K, water and wall of one segment
UAseg = UApipe / Npipe;                   % W/K
mcp   = max(ftap, 0) / 60 * cpw;          % W/K, water flow (1 L = 1 kg)
Tup   = [Tin1; T(1:end-1)];               % temperature flowing into each segment
dT    = (mcp * (Tup - T) - UAseg * (T - Tboiler)) / Cseg;
Tout  = T(end);
```

## Description

`Npipe` = 5 segments, each with water and wall heat capacity (`cpipe`) and a heat loss to `Tboiler` (`UApipe`); the water moves from segment to segment with the tap flow. A warm pipe from an earlier draw shortens the next wait. Used in [case study 1](../case_studies.md#cs1) with 0.5 L (tap next to the boiler) and 2 L (bathroom).

## Inputs and outputs

| port | unit | meaning |
|---|---|---|
| **inputs** | | |
| `Tdhw` | °C | hot water temperature (plate heat exchanger) |
| `ftap` | L/min | tap flow |
| **outputs** | | |
| `Ttap` | °C | water temperature at the tap |

## Parameters (`model/init_params.m`)

| name | value | comment |
|---|---|---|
| `Npipe` | `5` | -, number of segments |
| `Tboiler` | `20` | degC, temperature around the boiler |

## Verification

- Requirements and tests: case study 1 (`case_dhw_comfort.m`, `case_dhw_wait.m`) · [requirements](../../requirements/REQUIREMENTS.md)

## Limitations

Lumped segments; volume and losses are assumptions.
