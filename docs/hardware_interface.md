# Hardware interface and failure analysis

This document describes how the control software in this repository would sit on real hardware, which hardware failures it detects today, and which it does not. It is written for the application layer only. Pin assignments, ADC resolutions, bus protocols and certification limits are product specific and are **assumptions** here; they must be taken from the hardware specification and the applicable standards of a real product.

## 1. Layering

```
 +---------------------------------------------------------------+
 |  Application software (this repository)                       |
 |  setpoint, PI controller, burner sequence, protection         |
 |  works in physical units: degC, W, L/min, 0/1 commands        |
 +------------------------------+--------------------------------+
                                |  signal interface (Inputs / Outputs structs)
 +------------------------------+--------------------------------+
 |  Hardware abstraction / drivers (not in this repository)      |
 |  ADC + NTC linearisation, GPIO, PWM/fan driver, tach capture, |
 |  flame signal conditioning, valve driver, watchdog, buses     |
 +------------------------------+--------------------------------+
 |  Hardware: NTCs, flame electrode, gas valve, fan, ignitor,    |
 |  pump, pressure switch, flow sensor, user interface           |
 +---------------------------------------------------------------+
```

The C++ class `boiler::BurnerSequence` has no hardware access. It only sees `Inputs{Qreq, Tflow, Tret, flameok, rst, fanrpm, pwater, stb, flowfb, pumpreq, dhwmode}` and returns `Outputs{Qout, fan, gas, ignitor, fault, stateid, pump}` once per call to `step()` (0.1 s). The driver layer converts raw values into these signals and the outputs into pin levels. This keeps the logic testable on a PC (unit tests, back-to-back with Simulink) and the hardware dependent code small.

## 2. Signals

| Signal in the model | Typical hardware (assumption) | What the driver layer must provide |
|---|---|---|
| `pump` | Output to a pump driver (relay, triac or PWM for a modulating pump, assumption); here a 0/1 command; on with the pump request of the mode manager (`pumpreq`), the heat request and the overrun | Safe default when the processor resets, switch-off delay |
| `flowfb` | Flow switch (reed contact or paddle, digital input), a flow sensor (Hall turbine, pulse frequency) or the speed/power feedback of a modulating pump (PWM feedback); assumption, depends on the product | Conversion to 0/1 (or a flow fraction 0 ... 1, threshold 0.5 in the chart), debounce/filtering, a broken wire must read as "no flow" (fail-safe). In the model: pump command times pump health, delayed by one sample |
| `stb` | Contact of the hardware limiter (STB, opens when tripped), digital input | Debounce/filtering of the input and inversion so that 1 = tripped |
| `pwater` | Pressure sensor, usually ratiometric 0.5 ... 4.5 V, ADC (assumption) | Conversion to bar, filtering, detection of a broken sensor wire (voltage outside the valid range) |
| `Tflow`, `Tret` | NTC in a voltage divider, ADC | Raw value to temperature by table/Steinhart-Hart, filtering, detection of open circuit and short circuit as out-of-range (the model checks `Tsmin` ... `Tsmax`) |
| `flameok` | Flame ionisation electrode with a rectification circuit, or a flame sensor module | Threshold and debounce of the ionisation current; software must not see the raw current |
| `gas` | Output to a gas valve driver (usually two valves in series) | Safe default level when the processor resets (valve closed), no dependence on a single pin if the product requires redundancy |
| `fan` | PWM or on/off to a fan driver | Speed control, tach input capture |
| `ignitor` | Spark/hot-surface ignitor output | Safe default off |
| `Qout` | Modulation of the gas valve or fan speed | Mapping of power to actuator (characteristic curve of the burner) |
| `rst` | Reset button or bus command | Debounce of the button, one level per call |
| `v` (`vcmd`, from the mode manager) | Motorised 3-way diverter valve (synchronous motor or stepper, end positions; assumption), travel about 6 s | Output to the motor driver, safe default position after a processor reset (product decision), no position feedback assumed: the position is estimated from the travel time |
| `ftap` | Hot water flow sensor (Hall turbine, pulse frequency proportional to the flow) or a flow switch (reed contact), assumption | Pulse counting and conversion to L/min (like a fan tach), filtering; a broken wire reads as "no flow" (no hot water, safe) |
| `Tdhw` | NTC at the hot water outlet of the plate heat exchanger, ADC | Same conversion and range check as `Tflow` |

## 3. Failure analysis (FMEA-lite)

Columns: what fails, what the application sees, what the software does today, and the status. "Tested" means a test in `testseq.m` and/or `cpp/tests` exists. "Open" means not implemented; these are known gaps, not oversights.

| # | Failure | What the application sees | Reaction today | Status |
|---|---|---|---|---|
| 1 | Flow NTC open circuit (reads far too cold or out of range) | `Tflow` outside `Tsmin` ... `Tsmax` | Debounce 1 s, lockout with fault 2, gas closed | Tested (REQ-BS-007, back-to-back `sensorrng`) |
| 2 | Flow NTC short circuit (reads far too hot or out of range) | `Tflow` outside range or above `Tstb` | Lockout with fault 2 or 1 | Tested (REQ-BS-006/007) |
| 3 | Flow NTC drifts (reads wrong but plausible) | Plausible `Tflow` | A drift that leads to overheating is stopped by the STB input (fault 8). A reading far below the return temperature in Run is caught by the plausibility check (fault 9, REQ-BS-021). A small drift (below 5 K) stays undetected | Partly covered |
| 4 | Short glitch on the sensor (EMI, loose contact) | Single sample out of range | Ignored if shorter than the debounce time (1 s) | Tested (C++ unit tests); not yet injected in Simulink |
| 5 | Overheating (no heat removal, controller error) | `Tflow > Tstb` = 95 °C | Lockout with fault 1 after debounce. Based on the controlled sensor, so a single sensor error can hide it. The independent hardware limiter input locks out with fault 8 in the same sample | Tested (REQ-BS-006, 019) |
| 6 | Ignition fails (no gas, ignitor or valve defect) | `flameok` stays 0 after the ignition safety time | 3 attempts with pre-purge, then lockout with fault 3 | Tested (REQ-BS-002) |
| 7 | Flame lost while running (draught, gas supply, electrode) | `flameok` goes 0 in Run | Lockout with fault 4, gas closed in the same sample | Tested (REQ-BS-003). A real unit would often retry once before lockout (assumption, product decision) |
| 8 | Flame signal without gas (valve leaking, electrode shorted, sensor fault) | `flameok = 1` in Idle, PrePurge, PostPurge or Wait | No ignition, lockout with fault 5 after the 1 s debounce | Tested (REQ-BS-012, REQ-BS-015) |
| 9 | Gas valve stuck closed | Looks like an ignition failure (no flame) | Lockout with fault 3 after 3 attempts. The cause cannot be told apart | Covered indirectly; no valve feedback (not usual in a domestic boiler) |
| 10 | Gas valve stuck open (does not close on command) | Flame stays on after the gas command is off | Detected through the flame signal in PostPurge and Wait (as #8), lockout with fault 5. A valve that leaks without burning is not seen (needs valve proving, usually not present in a domestic boiler) | Partly covered |
| 11 | Fan does not run or runs too slow | `fanrpm` below `rpmok` | No ignition if it is too slow at the end of the pre-purge, lockout with fault 6 after 1 s of low speed during Ignition, Run and PostPurge | Tested (REQ-BS-013, 014) |
| 12 | Fan runs when it should not | No signal | Not detected | Open |
| 13 | Ignitor defect | Looks like an ignition failure (no flame) | Lockout with fault 3 after 3 attempts | Covered indirectly |
| 14 | Gas pressure too low or gas supply interrupted | Would be a pressure switch input | No input exists in the model (such a switch is not usual in a domestic boiler). Today: flame loss or ignition failure | Not planned |
| 15 | No water circulation (pump failure, closed valves, blocked) | `flowfb` < 0.5 while the pump is commanded on; flow temperature rises fast, return temperature stays low | Pump commanded on in PrePurge, Ignition or Run without flow feedback for 1 s: lockout with fault 10, the gas does not open (dead pump found in the pre-purge) or is closed within 1.1 s. `dTmax` = 30 K and the over-temperature lockout and STB remain as further barriers. With the burner off (overrun) no flow is not a lockout: from the 3rd no-flow event since power-up the fault output shows the warning 11 (service hint). Only a pump that stops completely is modelled; reduced flow is not detected | Tested (REQ-BS-024 ... 027); partly blocked circuit open |
| 16 | Stuck reset button | `rst` = 1 permanently | Lockout is not released; only a rising edge counts | Tested (REQ-BS-010) |
| 17 | Repeated resets of a persistent fault | Many reset edges | At most 3 resets since power-up, then permanent lockout until power cycle | Tested (REQ-BS-011); no time window yet |
| 18 | Processor reset or program hang | Not visible to the application | Needs hardware watchdog and safe output default in the driver layer. Not part of this repository | Out of scope here |
| 19 | Frost (very low outdoor or water temperature) | `Tflow` low | No frost protection implemented | Open |
| 20 | Communication loss to the room unit or bus | Not modelled | No bus model in this repository | Out of scope here |
| 21 | Water pressure too low (leak, not refilled) | `pwater` below `pstopmin` (0.5 bar) | Burner does not start, a running burner is shut down within 1 s, fault output 7, restart when the pressure is above 0.8 bar again (hysteresis) | Tested (REQ-BS-016, 017) |
| 22 | Water pressure too high (overpressure, expansion vessel defect) | `pwater` above `pstopmax` (2.8 bar, below the safety valve at about 3 bar) | Same reaction, restart below 2.5 bar | Tested (REQ-BS-018) |
| 23 | Pressure sensor failure (broken wire, wrong value) | Out of range or stuck value | Not detected: a stuck plausible value is trusted, a broken wire must be caught by the driver layer | Open |
| 24 | Hardware limiter (STB) trips | `stb` = 1 | Lockout with fault 8 in the same sample from any state. A reset is ignored while the STB is open; after it has closed a new reset edge releases the lockout | Tested (REQ-BS-019, 020) |
| 25 | Flow NTC reads far too low while the burner runs | In Run: `Tflow < Tret - dTpl` (5 K) for 1 s | Lockout with fault 9. Tested with an offset of -40 K on the reading; smaller drifts are not detected | Tested (REQ-BS-021) |
| 26 | Pump stops too early after the burn (residual heat of the heat exchanger boils the standing water, over-temperature or STB trip on the next check) | Small `Tflow - Tret` at the stop (at minimum power about 2.3 K) although the metal is still hot | The overrun runs at least 60 s before the flow-return difference may end it (< 3 K for 1 s), at most 120 s; after faults 1, 2, 8, 9 always 120 s. The residual heat itself is not modelled (no metal node in the plant) | Tested (REQ-BS-023, 029, 030) |
| 27 | 3-way valve stuck (motor, gear or jammed by scale) | Hot water requested but the tap water does not heat up, or the radiators heat up during hot water | Not detected yet (possible: plausibility of `Tdhw` against the mode). The anti-seizing run moves the valve after 24 h without pump operation (REQ-MM-008), which reduces the risk of a valve stuck by scale | Open |
| 28 | Water in the boiler freezes (boiler off in winter, house unheated) | Flow reading <= 5 °C in Standby | Frost mode: pump on, burner at minimum until 15 °C (REQ-MM-007); works with CH and DHW switched off, not when the appliance has no power | Tested (REQ-MM-007) |

## 4. Where this would go next

In order of value for a gas burner control (my assessment, not a product requirement):

1. Done: fan speed monitoring (fault 6) and the flame check in all states without gas.
2. Done: water pressure input (blocking, not latching), STB input, the plausibility check of `Tflow` against `Tret` (fault 9) and the pump command with a temperature-dependent overrun (60 ... 120 s), the flow feedback with a circulation check (fault 10) and the overrun no-flow warning (11). Next: dry-run protection of the pump.
3. Independent over-temperature input (second sensor or limiter) so that #3 and #5 do not depend on one NTC.
4. Frost protection, time window for the reset counter, detection of reduced flow.

Valve feedback, valve proving and a gas pressure switch are usually found on larger burners (valve proving systems fall under EN 1643); I do not expect them in a domestic combi boiler and have not modelled them.

## 5. Standards (to be verified for a real product)

Gas burner controls and automatic burner control systems are covered by product standards such as EN 298 (automatic burner control systems) and, for the software of household appliances with safety functions, IEC 60730-1 / IEC 60730-2-5 (software classes, e.g. class B). I have not checked clause numbers or classification for any specific appliance; a real design would take the required safety integrity, fault reaction times and test requirements from the applicable edition of these standards and from the company's own process. This repository does not claim compliance.
