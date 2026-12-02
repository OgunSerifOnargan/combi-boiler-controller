# Hydronic boiler controller

[![CI](https://github.com/OgunSerifOnargan/hydronic-boiler-controller/actions/workflows/ci.yml/badge.svg)](https://github.com/OgunSerifOnargan/hydronic-boiler-controller/actions/workflows/ci.yml)
![requirements](https://img.shields.io/badge/requirements-87%2F87%20tested-2ea44f)
![coverage](https://img.shields.io/badge/line%20coverage-99%25-2ea44f)
![C++17](https://img.shields.io/badge/C%2B%2B-17-00599C)
![firmware](https://img.shields.io/badge/STM32G474-12.8%20KB%20flash-03234B)
![Simulink](https://img.shields.io/badge/MATLAB-Simulink%20%2F%20Stateflow-e16737)

> **Note to the reader.** This is the complete control software of a gas combi boiler (central heating and instantaneous hot water), built model-first in Simulink/Stateflow and ported by hand to C++17 that compiles unchanged for an STM32 microcontroller. If you have two minutes, look at the [architecture](#architecture), the [verification chain](#how-it-is-verified) and the [case studies](#case-studies). Everything below is checked automatically on every push. Values that are not from a datasheet are marked as assumptions, and the firmware has not run on a real board.

**Contents:** [Architecture](#architecture) · [In numbers](#in-numbers) · [Done](#done) · [Further work](#further-work) · [How it is verified](#how-it-is-verified) · [Two control layers](#two-control-layers) · [Case studies](#case-studies) · [Firmware](#firmware-and-hardware) · [Run it](#run-it) · [Repository map](#repository-map) · [Limitations](#limitations)

## Architecture

![Architecture](docs/architecture.svg)

The flow temperature setpoint comes from one of three methods, chosen by the installer: a [fixed setpoint, weather compensation (heating curve from the outdoor temperature) or room compensation (room temperature controller)](docs/design.md#setpoint-modes). Details: [docs/design.md](docs/design.md) (overview) · [docs/subsystems](docs/subsystems/README.md) (one page per Simulink subsystem: diagram, description, ports, parameters, tests).

## In numbers

| | |
|---|---|
| **87** requirements with IDs | every one checked by at least one test ([traceability matrix](requirements/traceability.md)) |
| **238 642** samples, **42** scenarios | C++ and Simulink give identical outputs in every sample ([back-to-back](docs/verification.md)) |
| **1 000 000** random samples | the safety rules hold in every one (fuzz test: gas only in ignition/run, all off in lockout, ...) |
| **99 %** line coverage | of the C++ control software, plus cppcheck and clang-tidy in CI |
| **12.8 KB** flash, **3.0 KB** RAM | firmware image for an STM32G474 (Cortex-M4F), built in CI from the same sources as the PC tests. Small enough for much cheaper chips such as a Cortex-M0+ or a PIC32 ([estimate and options](docs/firmware.md#optimisation)) |
| **6** case studies | [1 Comfort vs. eco hot water](docs/case_studies.md#cs1) (energy, comfort) · [2 Modulating pump](docs/case_studies.md#cs2) (energy) · [3 PI controller retuning](docs/case_studies.md#cs3) (performance) · [4 Robustness on 24 virtual boilers](docs/case_studies.md#cs4) (stability) · [5 Burner starts at low load](docs/case_studies.md#cs5) (component life) · [6 Pump speed rule](docs/case_studies.md#cs6) (energy) |

## Done

- **Heating** with three setpoint methods (fixed, weather compensation, room compensation), PI control with anti-windup
- **Hot water** with priority over heating, 3-way valve, PI with flow feed-forward, comfort / eco / eco + demand like the eco button of real combis
- **Protection functions:** frost protection, pump and valve anti-seizing, pump overrun, 11 fault codes with lockout and reset limit
- **Whole control software in C++17**, identical to the Simulink model sample by sample, plus signal layer, scheduler and STM32 firmware
- **Verification:** 87 requirements, MIL tests, unit, fuzz and back-to-back tests, 99 % coverage, CI on every push

<details>
<summary><b>▼ Show everything that is done (grouped, 23 items): click here</b></summary>

#### Application functions ([design](docs/design.md))
- Heating setpoint: fixed setpoint, weather compensation (heating curve with outdoor sensor), room compensation (room PI cascade)
- Heating demand per method: always on, summer switch (off at 20 °C outdoor, on at 18 °C), room thermostat contact
- Heating PI with tracking anti-windup, burner on/off hysteresis, anti-cycling time
- Hot water PI with flow feed-forward; hot water has absolute priority; two heat exchangers in series modelled
- [Mode manager](docs/design.md#mode-manager): Standby, CH, DHW, **frost protection** (pump and burner at low flow temperature), **anti-seizing** (pump and 3-way valve moved after 24 h idle), **preheat** (comfort / eco / eco + demand)
- 3-way valve rests at the hot water side, so the heat stays in the boiler when no heating is wanted (found in case study 1)
- Pump: temperature-dependent overrun (60 ... 120 s), intelligent shutdown (Bosch 3-d2), [speed rules](docs/design.md#modulating-pump): proportional to the burner power (Bosch 3-d1) or flow-return difference control, full speed at minimum burner power

#### Safety layer ([burner sequence](docs/design.md#burner-sequence))
- Pre-purge, ignition with flame proving, run, post-purge, wait, lockout
- Faults: over-temperature, sensor range, ignition failure, flame loss, false flame, fan, water pressure (self-clearing), safety limiter STB, sensor plausibility, no circulation, no-flow warning
- 1 s debounce, reset only on a rising edge, at most 3 resets, input validation (setpoint limits against scalding, fail-safe values for broken sensors and NaN)

#### Plant model (Simulink)
- Burner with fan, flame and efficiency against return temperature; primary heat exchanger; NTC sensors with lag and ADC step
- Radiators with thermostatic radiator valves, bypass, house with 2 h time constant and a daily outdoor cycle
- Plate heat exchanger, pipe to the tap (5 segments), tap profile of one day, standby heat losses
- Fault injection: sensor offset, pump failure and glitches, water pressure loss, STB, flame failure, false flame

##### 6. Which pump speed rule saves the most electricity? *(energy)* · [details](docs/case_studies.md#cs6)

The pump speed can follow the burner power, or a controller can hold the temperature difference between flow and return at a target (ΔT). We compared six rules with the room held at 21 °C in every run, so that comfort is equal, on a spring and a winter day.

![Case study 6](docs/case_pump.png)

**Result:** in winter a speed rule cuts the pump electricity by about 80 % (1080 → 219 Wh a day) with the same room temperature, gas and burner starts; in spring by about 40 %. Pump power is modelled conservatively as 3 W + 42 W × speed² (assumption; the ideal speed³ law would give 94 %). A ΔT target of 10 K with a 30 % minimum speed is the best rule; below 10 K the target is reached only at high flow. The lumped radiator model cannot show the extra condensing gain of a colder return; this is stated as a limit.

## Firmware and hardware ([firmware](docs/firmware.md), [hardware interface](docs/hardware_interface.md))
- Hardware abstraction layer with a fake (PC) and a register-level STM32G474 implementation
- Signal layer: NTC table with open/short detection, pressure sensor, debounce, pulse rates (fan tach, flow turbine), fan speed PI
- Scheduler: 1 ms tick, 10 ms I/O task, 100 ms application task; startup code, linker script, firmware image built in CI
- Pin map of a reference board, [FMEA-lite with 28 failure modes](docs/hardware_interface.md#fmea) including what is not detected

#### Verification ([verification](docs/verification.md))
- 87 requirements with IDs and reasons for every limit; [traceability matrix](requirements/traceability.md) generated and checked in CI
- MIL tests in MATLAB for every requirement; back-to-back C++ against Simulink (42 scenarios)
- 117 GoogleTest tests: unit, boundary values, input validation, 1 000 000-sample fuzz test of the safety rules, software-in-the-loop on fake hardware
- CI: release build, AddressSanitizer/UBSan build, coverage, cppcheck, clang-tidy, firmware build
- [Six case studies](docs/case_studies.md) with scripts and figures

</details>
<hr>

## Further work

Planned, not done. The five most important:

- Run the firmware on a real board; protocol to the display board
- Smaller and cheaper controller: `float` or fixed-point arithmetic, Cortex-M0+ or PIC target ([options](docs/firmware.md#optimisation))
- Pump dry-run protection and detection of a stuck 3-way valve
- Adaptive or scheduled heating gains for large plant spreads ([case study 4](docs/case_studies.md#cs4))
- Start-up and periodic self-tests of the safety software (CPU, RAM, flash CRC, clock: "class B" tests)

<details>
<summary><b>▼ Show all further work (grouped, 27 items): click here</b></summary>

#### Safety and diagnostics
- Pump dry-run protection (no pump start at low water pressure)
- Detection of a stuck 3-way valve (hot water temperature does not rise in DHW mode)
- Sensor plausibility also in hot water mode, and for small drifts and the return sensor
- Flow check during the pump overrun after a lockout
- Time windows for the reset counter and the no-flow warning (now counted since power-up)
- STB derived from the true water temperature instead of an injected signal
- Glitch injection in the Simulink model (short glitches are tested in C++ only)

#### Control and comfort
- Adaptive or scheduled heating gains for large plant spreads ([case study 4](docs/case_studies.md#cs4))
- Smooth hand-over from hot water back to heating (heating PI windup, hot primary water to the radiators)
- Windup handling during the burner start sequence
- User shift of the heating curve; rate limiter on the power request
- Comfort hold band relative to the hot water setpoint (now fixed 40 / 45 °C)
- Frost protection also from the outdoor or room temperature

#### Plant model fidelity
- Radiator with several segments, so that a lower pump flow gives a colder return and more condensing ([case study 6](docs/case_studies.md#cs6))
- Metal node of the heat exchanger (residual heat after the burn), realistic plate heat exchanger transfer (`Gphe` is conservative)
- Pressure physics of the water circuit (now flow ∝ pump speed, an assumption), so that a pressure-controlled pump (constant or proportional head as the TRVs close) can be modelled; partly blocked circuit, air in the pump
- Multi-zone house, hydraulic balancing, solar and internal gains
- Mains temperature sensor and varying inlet temperature

#### Firmware and hardware
- Run on a real board, measure the worst-case execution time of each task
- `float` instead of `double` (hardware FPU), checked against Simulink with a tolerance
- Cortex-M0+ (e.g. STM32G0) or PIC32 target; C port for dsPIC33 or PIC18 ([estimates](docs/firmware.md#optimisation))
- Fixed-point arithmetic (best done with Simulink Fixed-Point Designer)
- HAL by templates instead of virtual functions; LTO and `-Os` tuning
- Start-up and periodic self-tests ("class B"); fault history in non-volatile memory
- Flow estimated from the speed and power feedback of the pump (no flow sensor), for circulation and dry-run checks
- Protocol to the display board

#### Process
- Check against the standards (EN 298, IEC 60730 and others are not verified here)
- Hardware-in-the-loop test with the plant model in real time

Full list of known limitations: [docs/limitations.md](docs/limitations.md)

</details>
<hr>

## How it is verified

![Verification flow](docs/verification_flow.svg)

Details: [docs/verification.md](docs/verification.md) (test strategy and all results) · [requirements](requirements/REQUIREMENTS.md) · [traceability](requirements/traceability.md)

## Two control layers

The **mode manager** decides what the boiler does: heat the house, make hot water, protect against frost, move the pump and valve after a long idle time. The **burner sequence** decides whether the burner may run at all and stops it on any fault. Both are Stateflow charts in the model and classes in C++.

| Application layer: [mode manager](docs/design.md#mode-manager) | Safety layer: [burner sequence](docs/design.md#burner-sequence) |
|---|---|
| ![Mode manager](docs/mode_manager.svg) | ![Burner sequence](docs/burner_sequence.svg) |

## Case studies

Each study asks one question an engineer would ask about a real boiler, answers it with simulations of the complete model and ends with a decision. Short version here; method, all numbers and assumptions behind the links.

### 1. Hot water: comfort or eco? *(energy, comfort)* · [details](docs/case_studies.md#cs1)

Combi boilers have an eco button. **Comfort** keeps the boiler hot all day, so hot water comes quickly but gas is burnt even when nobody taps. **Eco** heats only when a tap opens. **Eco + demand** is eco, but a short open-and-close of the tap one minute before a shower starts the heating in advance. We simulated one summer day with 8 draws for each setting, once for a tap next to the boiler and once for a bathroom 15 m away.

![Case study 1](docs/case_dhw_comfort.png)

**Result:** comfort costs 11 % more gas than eco and saves about 4 L of water and 40 s of waiting a day. Eco + demand gives most of that saving (3 L, 27 s, counting the water of the demand pulses) for only 2 % more gas, because it preheats exactly before the showers. Middle chart: seconds from opening the tap until hot water comes, 22 / 36 / 24 s at a tap next to the boiler.

> **Note on the absolute times.** A real comfort combi gives hot water at a tap next to it within a few seconds; the model needs about 22 s. The transfer of the plate heat exchanger (`Gphe`) is chosen conservatively and the water in the pipe has to warm up first, so the absolute waiting times are too long. The result of this study is the difference between the settings, not the absolute seconds. For the distant bathroom the pipe dominates: no setting makes hot water arrive quickly there. On the way we found that letting the 3-way valve rest at the hot water side saves up to 30 % of the hot water gas.

### 2. Modulating pump: what happens over a whole winter day? *(energy)* · [details](docs/case_studies.md#cs2)

The house and the water start cold (10 °C, the boiler was off), outdoor 0 °C, the room controller heats to 21 °C. Three pump strategies: full speed, speed proportional to the burner power (Bosch 3-d1) and a controller that holds a 10 K difference between flow and return.

![Case study 2](docs/case_modpump.png)

| | full speed | proportional | ΔT 10 K |
|---|---|---|---|
| heat-up to 20.5 °C | 3.9 h | 3.9 h | 4.1 h |
| pump electricity, 12 h | 540 Wh | 142 Wh (−74 %) | 129 Wh (−76 %) |
| gas, steady operation (last 4 h) | 16.54 kWh | 16.56 kWh | 16.56 kWh |
| gas, whole 12 h | 54.62 kWh | 54.55 kWh | 54.55 kWh |
| burner starts / pump starts | 1 / 1 | 1 / 1 | 1 / 1 |

**Result:** the slower pumps use about 75 % less electricity with the same comfort and gas (gas compared over equal time windows); the heat-up takes only minutes longer. To give the same heat with less water, the controller raises the flow temperature (66 ... 67 °C instead of 61 °C). The heat-up is limited by what the radiators give off at the highest flow temperature, not by the burner: after the first minutes it needs only about 5 ... 6 kW. Pump power is modelled conservatively (3 W + 42 W × speed², assumption).

### 3. Retuning the PI controllers *(performance)* · [details](docs/case_studies.md#cs3)

The controller gains were set by hand early in the project; the model has grown since. An optimiser searched for better gains on the same test scenarios. The hot water controller gained the most: with the old gains a summer cold start never settled (the tap water swung between 37 and 48 °C); with the new gains it settles within a minute.

![Case study 3](docs/case_tuning.png)

### 4. Does the controller still work on a different boiler? *(stability)* · [details](docs/case_studies.md#cs4)

A model is never exact, and real boilers and houses differ from each other. We built **24 virtual boilers**, each with seven plant values (heat exchanger size, water flow, radiator size, house insulation, sensor speed, ...) changed at random by up to ±30 %, and ran the same heating tests on all of them with four different sets of controller gains.

![Case study 4](docs/case_robustness.png)

**Result:** the fastest gains from case study 3 overshoot on many virtual boilers, the old hand-tuned gains are too slow on six. A compromise was adopted: 18 of 24 boilers meet every limit, none is too slow; the price is a larger worst overshoot (1.3 K instead of 0.8 K). The remaining six are extreme corners (several values near ±30 % at once); a product would need adaptive gains or tighter tolerances for them.

### 5. Fewer burner starts at low load *(component life)* · [details](docs/case_studies.md#cs5)

Every burner start wears the ignition electrode, gas valve and fan. In spring and autumn the house needs less heat than the smallest burner flame gives, so the burner must switch on and off. We changed one setting at a time and counted the starts per day.

![Case study 5](docs/case_cycling.png)

**Result:** a longer anti-cycling time does nothing here, a wider hysteresis halves the starts, and a burner that can turn down further (1:20) removes the cycling completely. The first version of the modulating pump (case study 2) made it much worse: 416 starts a day, because at minimum flow the small water volume in the boiler reached the switch-off temperature within seconds. **Fixed:** the pump now runs at full speed while the burner is at its minimum power, so the radiators take the surplus heat. Starts fell to 112 a day, the same as with a constant-speed pump (116; the difference is one start in the evaluated window).

## Firmware and hardware

The control software (`boiler::App`) runs inside `BoilerController`: a 1 ms tick, a 10 ms I/O task (ADC averaging, debounce, pulse rates, fan speed PI) and a 100 ms application task. The signal layer converts NTC and pressure readings (with open/short and broken-wire detection), debounces the inputs and measures the fan speed and the hot water flow. The STM32G474 target has a register-level HAL, a C++ startup and a linker script; CI builds the image.

Details: [docs/firmware.md](docs/firmware.md) (incl. [options for a cheaper microcontroller, also PIC](docs/firmware.md#optimisation)) · [docs/hardware_interface.md](docs/hardware_interface.md) (signals, [pin map](docs/hardware_interface.md#pinmap), [FMEA](docs/hardware_interface.md#fmea))

## Run it

### 1. Get the code

Install [git](https://git-scm.com/downloads), then in a terminal:

```bash
git clone https://github.com/OgunSerifOnargan/hydronic-boiler-controller.git
cd hydronic-boiler-controller
```

### 2. C++ tests (no MATLAB needed)

Install CMake (3.16 or newer) and a C++17 compiler:

| System | Command |
|---|---|
| macOS | `xcode-select --install` and `brew install cmake` |
| Ubuntu / Debian | `sudo apt install build-essential cmake git` |
| Windows | Visual Studio 2022 with "Desktop development with C++" (includes CMake); run the commands below in the "Developer PowerShell" |

Then, in the repository folder (GoogleTest is downloaded automatically; the Simulink reference data is in `cpp/refdata/`):

```bash
cmake -S cpp -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

### 3. Simulink model and MATLAB tests

Needs MATLAB R2026b with Simulink and Stateflow. Open MATLAB, set the current folder to the repository folder, then type in the Command Window:

```matlab
setup                    % once per session: adds model/, tests/, case_studies/, scripts/ to the path
init_params              % loads all parameters; run it again before simulating the model by hand
open_system('boiler_system')   % optional: look at the model
```

Then run any of the tests below (copy one line, or several). Each prints `PASS` or `FAIL` per requirement and can be run in any order.

```matlab
test_burner_sequence     % burner sequence and all protection functions with fault injection (REQ-BS)
test_ch_basic            % heating: cold start to a fixed setpoint, settling, overshoot (REQ-CH-001...004)
test_ch_step             % heating: setpoint step (REQ-CH-005)
test_ch_low              % heating at low load: burner cycling, minimum power (REQ-CH-006...008)
test_hc                  % weather compensation: heating curve against outdoor temperature (REQ-HC)
test_room                % room compensation: room temperature over 24 h (REQ-RM)
test_dhw                 % hot water: time to temperature, tap flow steps, priority over heating (REQ-DHW)
test_burner              % burner gas interface (REQ-BR)
test_valve               % 3-way valve and plate heat exchanger (REQ-VL)
test_mode                % mode manager: modes, frost protection, anti-seizing, comfort / eco (REQ-MM)
test_pump                % pump speed rules: proportional, delta-T, low-load rule (REQ-PM)
test_trv                 % thermostatic radiator valves as a disturbance (REQ-TRV)
```

Case studies (long simulations; each writes its figure to `docs/`):

```matlab
case_dhw_comfort         % 1: comfort / eco / eco + demand over one day (about 30 min)
case_dhw_wait            % 1: seconds until hot water after opening the tap, per setting
case_modpump             % 2: pump strategies over a winter day from a cold house (3 runs of 12 h)
case_tuning              % 3: optimiser for the PI gains (long: many simulations)
case_tuning_adopted      % 3: evaluates the adopted gains
case_robustness          % 4: 24 virtual boilers with +/-30 % plant values
case_robustness_chscan   % 4: heating gains between the old and the optimised set
case_cycling             % 5: burner starts at low load (8 settings, 8 h each)
case_pump                % 6: pump speed rules at equal comfort (12 runs of 10 h)
```

The reference data for the C++ back-to-back tests is regenerated with `export_ref` and `export_app_ref`.

## Repository map

| Path | Content |
|---|---|
| `setup.m` | adds the MATLAB folders to the path |
| `model/` | Simulink model `boiler_system.slx` (test harness, control software, plant); `Controller.slx`, the heating PI as a referenced model (Model Reference block `Control Software/Controller`, so it can be tested and generated on its own); all parameters in `init_params.m` |
| `tests/` | MIL tests, one `report('REQ-...')` per requirement |
| `case_studies/` | case study scripts and their figures |
| `scripts/` | `export_ref.m`, `export_app_ref.m`: reference data for the C++ back-to-back tests |
| `cpp/include`, `cpp/src` | C++17 control software, signal layer, `BoilerController` |
| `cpp/tests` | unit, fuzz, boundary, SIL and back-to-back tests (GoogleTest) |
| `cpp/target/stm32g474` | register-level HAL, startup, linker script, firmware build |
| `requirements/` | requirements and the generated traceability matrix |
| `docs/` | design, verification, case studies, firmware, hardware interface, limitations, figures; `docs/subsystems/`: one page per subsystem |
| `tools/` | `traceability.py` (requirement matrix), `subsystem_docs.py` + `dump_subsystems.m` (subsystem pages) |
| `.github/workflows/ci.yml` | CI (release, sanitizers, firmware, quality) |

## Limitations

The most important ones; the full list is in [docs/limitations.md](docs/limitations.md).

- The firmware has not run on a real board; the pin map and register values follow the reference manual.
- Plant and house values are lumped estimates and assumptions, not measurements.
- No fixed set of heating gains meets every limit on all ±30 % virtual boilers ([case study 4](docs/case_studies.md#cs4)).
- The plausibility check is not active in hot water mode; a stuck 3-way valve is not detected.
- No standard compliance is claimed (EN 298, IEC 60730 and others are not verified).
