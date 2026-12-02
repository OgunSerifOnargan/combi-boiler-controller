# PumpSpeed (MATLAB Function)

*Sets the pump speed (flow) from the pump command of the burner sequence.*

[← all subsystems](README.md) · [design overview](../design.md) · Simulink path: `boiler_system/Control Software/PumpSpeed`

```matlab
function pumpspd = PumpSpeed(pump, Qout, dhwmode, Tflow, Tret, pumpmod, pmin, Qmin, Qmax, dTpump, Kppump, Kipump, Tsch)
% Pump speed (fraction of the full flow) from the pump command of the burner sequence.
% pumpmod 0: full speed when on.
% pumpmod 1 (Bosch 3-d1): CH mode, speed proportional to the burner power (pmin at Qmin, 1 at Qmax).
% pumpmod 2: CH mode, PI on the flow-return difference: keeps Tflow - Tret near dTpump
%            (slower when the difference is small, faster when it is large).
% Modes 1 and 2: full speed while the burner runs at its minimum power (the radiators take the surplus,
% the burn lasts longer, fewer burner starts; case study 5). DHW mode: full speed.
% The PI state I tracks the speed whenever another rule sets it (bumpless), 1 when the pump is off.
persistent I
if isempty(I)
    I = 1;
end
if pump <= 0
    pumpspd = 0;
    I = 1;
elseif pumpmod == 0 || dhwmode > 0 || (Qout > 0 && Qout <= Qmin)
    pumpspd = 1;
    I = 1;
elseif pumpmod == 1
    f = min(max((Qout - Qmin) / (Qmax - Qmin), 0), 1);
    pumpspd = pmin + (1 - pmin) * f;
    I = pumpspd;
else
    e = (Tflow - Tret) - dTpump;
    pumpspd = min(max(Kppump * e + I, pmin), 1);
    I = min(max(I + Kipump * Tsch * e, pmin), 1);
end
```

## Description

- `pumpmod` 0: full speed when the pump runs.
- `pumpmod` 1 (Bosch 3-d1): CH mode, speed proportional to the burner power (`pmin` at `Qmin`, 1 at `Qmax`).
- `pumpmod` 2: CH mode, a PI controller (`Kppump`, `Kipump`) holds the flow-return difference near `dTpump`.
- Modes 1 and 2: full speed while the burner is at its minimum power (fewer burner starts, [case study 5](../case_studies.md#cs5)); full speed in hot water mode.
- The PI state tracks the speed set by any other rule (bumpless). Discrete at `Tsch`.

Results: [case studies 2 and 6](../case_studies.md#cs2).

## Inputs and outputs

| port | unit | meaning |
|---|---|---|
| **inputs** | | |
| `pump` | 0/1 | pump command of the burner sequence |
| `Qout` | W | burner power command of the burner sequence |
| `dhwmode` | 0/1 | hot water mode active (also preheat) |
| `Tflow` | °C | flow temperature reading (safety NTC, with injected fault offset) |
| `Tret` | °C | return temperature reading |
| **outputs** | | |
| `pumpspd` | 0 ... 1 | pump speed (fraction of the full flow) |

## Parameters (`model/init_params.m`)

| name | value | comment |
|---|---|---|
| `Kipump` | `0.002` | 1/(K s), pumpmod 2: integral gain of the pump speed PI |
| `Kppump` | `0.02` | 1/K, pumpmod 2: proportional gain of the pump speed PI |
| `Qmax` | `24000` | W, maximum burner power (24 kW) |
| `Qmin` | `Qmax/turndown` | W, minimum burner power when burning (2.4 kW) |
| `Tsch` | `0.1` | s, controller sample time |
| `dTpump` | `15` | K, pumpmod 2: flow-return difference the pump speed PI holds, assumption (case study 6) |
| `pmin` | `0.4` | -, minimum pump speed (fraction of the full flow), assumption (Bosch 3-d3/3-d4 set the limits) |
| `pumpmod` | `0` | -, 0 = pump at full speed when on, 1 = speed proportional to the burner power in CH mode, 2 = delta-T control in CH mode |

## Verification

- Requirements and tests: REQ-PM-001 ... 007 (`test_pump.m`) · [requirements](../../requirements/REQUIREMENTS.md)
- C++: `boiler::PumpSpeed` (`cpp/include/controllers.hpp`), back-to-back scenarios `pumpmod`, `pumpdt`

## Limitations

Flow is assumed proportional to the speed (no hydraulic pressure model).
