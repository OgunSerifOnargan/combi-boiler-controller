# Verification

Requirement-based tests in MATLAB, the C++ port with its unit, fuzz and back-to-back tests, and the current results.

[← back to the README](../README.md)

![Verification flow](verification_flow.svg)

## C++ implementation and back-to-back test

The whole control software (the `Control Software` subsystem of `boiler_system.slx`) is re-implemented by hand in C++17: `boiler::App` (`cpp/include/app.hpp`) runs the setpoint generator, the heating and hot water controllers, the heating demand and the mode manager (application layer, `controllers.hpp`, `control_blocks.hpp`, `mode_manager.hpp`) and the burner sequence (safety layer, `burner_sequence.hpp`) once per 0.1 s sample: sensor readings and user settings in, actuator commands out. The code has no dynamic memory, no exceptions and no dependencies; `after(n, sec)` of the charts is a tick counter compared with n / Ts, so there is no floating point drift. The library is compiled with `-Wall -Wextra -Wpedantic -Werror`. `AppInputs` has two flow temperatures, `Tflow` for the safety layer and `Tsens` for control (many boilers use a separate safety NTC; in the model the fault injection acts on the safety reading only).

How it is checked:

1. **Unit tests** (`cpp/tests/test_burner_sequence.cpp`): the scenarios of `test_burner_sequence.m` and `test_burner.m` (REQ-BS-001 ... 030, REQ-BR-001 ... 002), plus the debounce (REQ-BS-009), the edge-triggered reset and the reset limit (REQ-BS-010, 011), the false flame (REQ-BS-012, REQ-BS-015), the fan monitoring (REQ-BS-013, 014), the water pressure (REQ-BS-016 ... 018, hysteresis and recovery, short dips), the hardware limiter (REQ-BS-019, 020), the sensor plausibility check (REQ-BS-021, small differences and other states are ignored, a short dip is debounced), the pump (REQ-BS-022, 023, 029, 030: pump runs with the request; overrun ends after 60 s when the flow-return difference is small, a short dip is debounced, the stop is latched; 120 s with a large difference and after a lockout with fault 1 or 8), the circulation check (REQ-BS-024, 025: pump fails in Run, pump dead from the start, a short flow dip, no flow during the overrun and the first sample after switch-on are ignored), the overrun warning (REQ-BS-026, 027: three events give warning 11, a long no-flow period counts once, a short dip not at all, no lockout, the burner still starts, the warning survives a reset, the pressure fault has priority) and the power limits in state Run (upper and lower limit, derating above `Tlimit`, reduction at a large flow-return difference).
2. **Back-to-back test** (`cpp/tests/test_back_to_back.cpp`): `export_ref.m` runs the Simulink model in 24 scenarios (normal start, ignition failure, flame loss with reset, fast cycling, over-temperature, sensor range, stuck reset input, reset limit, false flame, fan stopped at the start, fan stopped in Run, flame in Idle, water pressure low from the start, low in Run, high in Run, STB opens in Run, reset while the STB is open, flow reading 40 K too low in Run, pump fails in Run, pump dead from the start, pump fails in the overrun, overrun at the maximum time, overrun after a flame-loss lockout and after an STB lockout) and logs the inputs and outputs of the chart at every sample. The C++ chart gets the same inputs and must produce the same outputs (state, fault, fan, gas, ignitor, power, pump) in every sample. All 24 scenarios match over more than 65000 samples.
3. **Back-to-back test of the whole control software** (`cpp/tests/test_app_back_to_back.cpp`): `export_app_ref.m` logs the inputs and outputs of the `Control Software` subsystem in 18 scenarios (heating, setpoint step, intelligent pump, modulating pump, pump with delta-T control, heating switched off, hot water with a flow step, hot water only, hot water disabled, hot water at low load, summer switch, heating curve, room thermostat, frost protection, anti-seizing, flame loss, comfort preheat, eco with demand signal). `boiler::App` must give the same power request, mode, valve command, hot water request and burner sequence outputs in every sample (power within 1e-6 relative). All 18 scenarios match over 173 218 samples.
4. **CI** (`.github/workflows/ci.yml`): on every push, build and run all tests, once as a normal build and once with AddressSanitizer and UndefinedBehaviorSanitizer.

If the model is changed, run `export_ref.m` and `export_app_ref.m` again, adapt the C++ code and run the tests. The back-to-back test shows immediately where the two implementations differ.

Scope and limits of the C++ part:

- The whole control software is ported; the plant stays a simulation model. The burner gas calculation (`burner.hpp`) is a plant-side helper.
- The code is tested on a PC (Linux and macOS) and cross-compiled for the STM32G474 in CI; it has not run on a real board. The inputs and outputs of `step()` are plain numbers. `cpp/include/hal.hpp` defines the hardware abstraction interface (ADC, pins, PWM, tach, time) and `cpp/sim/sim_hal.hpp` a fake implementation for tests; the application is not connected to it yet and there is no driver layer for a real microcontroller. See [hardware_interface.md](hardware_interface.md).
- The reference data comes from this model; it proves that the C++ code behaves like the chart, not that the chart is right. That is the job of the requirement tests above.

## Test results (current, all PASS)

| Area | Result |
|---|---|
| Heating, 20 -> 60 °C | inside the +/-1 K band from 365.5 s on (limit 400 s), overshoot -0.04 K (none), steady-state error 0.050 K, power 3.7 ... 24 kW |
| Heating, step 50 -> 65 °C | inside the +/-1 K band 147.3 s after the step (limit 200 s), overshoot 0.16 K, peak power 24 kW |
| Heating, low load (setpoint 35 °C, about 1.1 kW needed) | temperature 31.94 ... 38.00 °C, 3.06 K from the setpoint at most, 5 burner starts in the evaluated hour (limit 6) |
| Heating curve | outdoor -15 / -5 / 0 / +5 °C give 74.95 / 61.95 / 55.45 / 49.05 °C (curve 75.00 / 62.00 / 55.50 / 49.00); -25 °C gives 74.95 °C, limit at 75 °C verified |
| Room control, 24 h, outdoor 5 °C +/- 4 °C, setpoint 21 °C | room 20.84 ... 21.16 °C (max error 0.16 K), 4 burner starts in 24 h |
| Room control, house loss +30 % | max room error 0.45 K |
| Room, curve only (mode 2, for comparison) | max room error 1.97 K (nominal house), 4.63 K (house loss +30 %) |
| DHW, tap 8 L/min with CH on, feed-forward on | 44.9 °C in 33.0 s, overshoot 0.50 K, 1.78 K dip at the 8 -> 10 L/min flow step, peak request 24 kW |
| DHW, feed-forward off | 44.9 °C in 57.0 s, overshoot 0.79 K, 2.70 K dip at the flow step |
| DHW, cold start (CH off, primary water at room temperature) | 44.9 °C in 44.8 s, overshoot 3.0 K (information, no requirement) |
| DHW, low load (1.7 kW, summer, CH off) | temperature 31.5 ... 38.0 °C (setpoint 35 °C), 4 burner starts |
| Mode manager, tap opens in CH mode | DHW mode in the same sample, valve at DHW 6 s later; back to CH when the tap closes, valve back in 6 s, no fault |
| Mode manager, CH off | Standby: no gas, no pump; hot water still works |
| Mode manager, DHW off | an open tap does not change the mode, tap water not heated |
| Heating curve mode, outdoor 22 °C / 10 °C | Standby (summer) / CH |
| Room thermostat (hcmode 3), room starts at 23 °C | Standby, CH when the room has cooled to 21.50 °C |
| Frost protection, water at 3 °C, CH and DHW off | Frost mode at once (burner at minimum), Standby at 531 s with the flow reading at 15 °C |
| Anti-seizing (time scaled: 300 s instead of 24 h) | pump on for 20.0 s, valve to DHW and back |
| 3-way valve, command to hot water at 300 s | travel 6.00 s (limit 6 +/- 0.2 s), monotonic, inside 0 ... 1 |
| Plate heat exchanger, valve on hot water, tap 10 L/min, heating controller holds the flow at about 58.5 °C | Tdhw 39.49 °C = steady-state formula (39.49 °C); return temperature = primary outlet of the plate heat exchanger (error 0.0000 K); 600 ... 900 s burner heat 5.08 MJ = tap water + stored heat 5.08 MJ (no heat to the radiators) |
| Tap open with the valve on heating | tap water is not heated, falls to the mains temperature 15.00 °C |
| Pump speed (pumpmod 1 and 2) | speed = pmin + (1 - pmin) × power fraction (error 4e-4), full speed at minimum burner power, pmin with the burner off, full speed in DHW mode, no circulation fault; at equal comfort pump energy -75 % (pump power 3 W + 42 W × speed², assumption), room -0.05 K, gas +0.4 %; low load: 9 starts against 10 at full speed; ΔT control: mean difference 5.00 K for a 5 K target |
| TRVs (fixed setpoint 60 °C, outdoor 5 °C, 4 h) | room 23.24 °C without TRVs, 20.48 °C with TRVs at 21 °C; TRVs closed: return = flow temperature (bypass, 0.000 K), no fault, room 9.07 °C (unheated house 8.82 °C) |
| Burner interface | in Run `Qgas = Qreq/etanom` with 0.000 W deviation (19964 samples), no gas outside Run, peak 24.6 kW |
| Start sequence | pre-purge 5.0 s, flame proving 1.0 s |
| Ignition failure | 3 attempts, then lockout, fault 3, no gas |
| Flame loss at 300 s | lockout in the same sample, fault 4, no gas |
| Anti-cycling (narrow hysteresis forces fast cycling) | gas closed at least 75.1 s between burns (limit 60 s), 5 cycles |
| Minimum burn time (`tminon` set to 100 s for the test) | shortest burn 100.0 s over 5 burns |
| Over-temperature (`Tstb` set to 50 °C) | lockout at 59.0 s (1 s debounce), fault 1, no gas |
| Sensor range (`Tsmax` set to 40 °C) | lockout at 28.8 s (1 s debounce), fault 2, no gas |
| Reset | lockout left in the same sample as the reset (330 s) |
| Reset input stuck at 1 | lockout is not released (rising edge needed) |
| Reset limit (ignition failure every time, reset pulse every 20 s) | 3 resets accepted, then permanent lockout |
| False flame signal before ignition | gas valve never opens, lockout with fault 5 at the end of the pre-purge |
| Fan stopped (speed stays 0) | no ignition, states Idle > PrePurge > Lockout, fault 6, gas never opened |
| Fan stops at 100 s while burning | lockout after 1.30 s (about 0.3 s for the speed to fall below `rpmok` plus the 1 s debounce), fault 6, no gas |
| Flame signal in Idle (gas closed) at 50 s | lockout after 1.00 s, fault 5, no gas |
| Water pressure 0.3 bar from the start | the burner stays in Idle, fault 7, gas never opened |
| Water pressure 0.3 bar (leak) at 100 s while burning | burner stopped after 0.90 s (debounce), no lockout, fault 7, no gas |
| Water pressure 3.0 bar (overpressure) at 100 s while burning | same: stopped after 0.90 s, no lockout, fault 7, no gas |
| Water pressure recovery (C++ unit test) | no start while the pressure is between 0.3 and 0.6 bar, start 0.1 s after 1.5 bar, fault 7 disappears with the pressure |
| STB opens at 100 s while burning | lockout in the same sample, fault 8, no gas |
| Reset while the STB is still open | lockout stays (reset ignored). C++ unit test: after the STB has closed, a new rising edge releases it |
| Flow temperature reads 40 K too low from 100 s (offset on the sensor reading, real water unchanged) | lockout after 1.00 s (debounce), fault 9, no gas |
| Pump with `pumpctl` = 1 (intelligent pump): off at the start, on in PrePurge, Ignition and Run | all samples checked |
| Pump with `pumpctl` = 0 (CH mode, setpoint 35 °C, 900 s) | on in every sample after the first, also in the 150 s with the burner off after the overrun would have ended |
| Burner stop at 35 °C (CH off), gas closed at 552.9 s | flow-return difference 2.3 K at the stop, 0.8 K after 10 s: the pump stops after the minimum overrun, 60.0 s |
| Flame lost at 300 s, lockout (fault 4, heat request stays) | the pump stops after 60.0 s (small flow-return difference) |
| Tflow reading +10 K from 560 s in the overrun | the difference stays above 3 K: the pump stops after the maximum, 120.0 s, no fault |
| STB opens at 100 s, lockout (fault 8) | the pump runs the full 120.0 s although the difference is small |
| Pump fails at 100 s while burning (no flow) | lockout after 1.10 s (0.1 s feedback delay plus 1 s debounce), fault 10, no gas |
| Pump dead from the start | states Idle > PrePurge > Lockout, fault 10, gas never opened |
| Short pump stops (2 s each, `pumpglitch`) at 560, 570, 580 s in the overrun (PostPurge/Wait, setpoint 35 °C) | no lockout, no gas; two events give no warning, the third (`nflowwarn` = 3) gives warning 11 after 1.10 s |
| Overrun warning (C++ unit tests) | three no-flow events give warning 11, a 5 s period counts once, a 0.5 s dip is ignored, the burner still runs, the warning survives a lockout and reset |
| Fault debounce (C++ unit tests) | a 0.5 s over-temperature or sensor glitch is ignored, a 1 s fault locks after 1 s |
