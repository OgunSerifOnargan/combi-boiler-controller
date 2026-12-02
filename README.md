# Combi boiler controller

[![CI](https://github.com/OgunSerifOnargan/combi-boiler-controller/actions/workflows/ci.yml/badge.svg)](https://github.com/OgunSerifOnargan/combi-boiler-controller/actions/workflows/ci.yml)
![requirements](https://img.shields.io/badge/requirements-85%2F85%20tested-2ea44f)
![coverage](https://img.shields.io/badge/line%20coverage-99%25-2ea44f)
![C++17](https://img.shields.io/badge/C%2B%2B-17-00599C)
![firmware](https://img.shields.io/badge/STM32G474-12.8%20KB%20flash-03234B)
![Simulink](https://img.shields.io/badge/MATLAB-Simulink%20%2F%20Stateflow-e16737)

> **Note to the reader.** This is the complete control software of a gas combi boiler (heating and instantaneous hot water), built model-first in Simulink/Stateflow and ported by hand to C++17 that compiles unchanged for an STM32 microcontroller. If you have two minutes, look at the [architecture](#architecture), the [verification chain](#how-it-is-verified) and the [case studies](#case-studies). Everything below is checked automatically on every push. Values that are not from a datasheet are marked as assumptions, and the firmware has not run on a real board.

**Contents:** [Architecture](#architecture) · [In numbers](#in-numbers) · [Done and further work](#done-and-further-work) · [How it is verified](#how-it-is-verified) · [Two control layers](#two-control-layers) · [Case studies](#case-studies) · [Firmware](#firmware-and-hardware) · [Run it](#run-it) · [Repository map](#repository-map) · [Limitations](#limitations)

## Architecture

![Architecture](docs/architecture.svg)

## In numbers

| | |
|---|---|
| **85** requirements with IDs | every one checked by at least one test ([traceability matrix](requirements/traceability.md)) |
| **214 641** samples, **41** scenarios | C++ and Simulink give identical outputs in every sample (back-to-back) |
| **1 000 000** random samples | the safety rules hold in every one (fuzz test: gas only in ignition/run, all off in lockout, ...) |
| **99 %** line coverage | of the C++ control software, plus cppcheck and clang-tidy in CI |
| **12.8 KB** flash, **3.0 KB** RAM | firmware image for an STM32G474, built in CI from the same sources as the PC tests |
| **5** case studies | energy, comfort, controller tuning, robustness, burner starts |

## Done and further work

**✅ Done**

- Simulink/Stateflow model of the boiler and the house: burner, primary and plate heat exchanger, 3-way valve, radiators with TRVs, pipe to the tap, sensors
- Two control layers: mode manager (heating, hot water priority, frost, anti-seizing, comfort/eco) and burner sequence (purge, ignition, flame supervision, 11 fault codes)
- Whole control software in C++17, identical to the model sample by sample
- Signal layer, 1 ms scheduler and register-level HAL for an STM32G474; firmware built in CI
- 85 requirements, MIL tests, unit, fuzz, boundary and back-to-back tests, 99 % coverage

<details>
<summary><b>Show all done items (14 more)</b></summary>

- Heating control: fixed setpoint, heating curve, room cascade; PI with anti-windup and burner hysteresis
- Hot water control: PI with flow feed-forward, two heat exchangers in series
- Protection: over-temperature, sensor range and plausibility, STB, water pressure with hysteresis, circulation check, fan check, false flame, reset limit
- Pump: temperature-dependent overrun (60 ... 120 s), intelligent shutdown (Bosch 3-d2), modulating pump (Bosch 3-d1)
- 3-way valve that rests at DHW, so the heat stays in the boiler when no heating is wanted
- Hot water comfort / eco / eco + demand signal, as on the eco button of Bosch combis
- Room thermostat and summer switch as heating demand
- Standby heat losses, pipe to the tap with 5 segments, one-day tapping profile
- Input validation: setpoint limits (scalding), fail-safe values for NaN and broken sensors
- Requirement traceability matrix, generated and checked in CI
- Software-in-the-loop tests of the whole firmware chain on fake hardware
- Five case studies with scripts and figures
- FMEA-lite with 28 failure modes, including what is not detected
- Model split into test harness, control software (the MCU code) and plant

</details>

**🔭 Further work**

- Run the firmware on a real board; display board protocol
- `float` or fixed-point arithmetic and a Cortex-M0+ (or PIC) target for a cheaper controller ([options](docs/firmware.md))
- Adaptive or scheduled heating gains for large plant spreads ([case study 4](docs/case_studies.md))
- Start-up and periodic self-tests of the safety software ("class B")
- Dry-run protection of the pump and detection of a stuck 3-way valve

<details>
<summary><b>Show all further work (8 more)</b></summary>

- Minimum pump speed at low load (the modulating pump increases burner starts there, [case study 5](docs/case_studies.md))
- Comfort hold band relative to the hot water setpoint
- Faster plate heat exchanger model (`Gphe` is conservative)
- Time windows for the reset counter and the no-flow warning
- Flow check during the overrun after a lockout
- Glitch injection in the Simulink model (short glitches are tested in C++ only)
- User shift of the heating curve, rate limiter on the power request
- Multi-zone house, hydraulic balancing, hot water circulation

Full list: [docs/limitations.md](docs/limitations.md)

</details>

## How it is verified

![Verification flow](docs/verification_flow.svg)

Details: [docs/verification.md](docs/verification.md) (test strategy and all results) · [requirements](requirements/REQUIREMENTS.md) · [traceability](requirements/traceability.md)

## Two control layers

The **mode manager** decides what the boiler does; the **burner sequence** decides whether the burner may run. Both are Stateflow charts in the model and classes in C++.

| Application layer: mode manager | Safety layer: burner sequence |
|---|---|
| ![Mode manager](docs/mode_manager.svg) | ![Burner sequence](docs/burner_sequence.svg) |

Details: [docs/design.md](docs/design.md) (model, plant, controllers, all diagrams)

## Case studies

| | |
|---|---|
| **1. Comfort vs. eco hot water.** Comfort costs 11 % more gas for 4 L less water and 40 s less waiting a day; *eco + demand signal* gets most of that for 2 %. Resting the 3-way valve at DHW saved up to 30 % gas. ![](docs/case_dhw_comfort.png) | **3. Retuning the PI controllers.** The old hot water gains made a summer cold start oscillate between 37 and 48 °C; the new ones settle in a minute and reach 45 °C 9 s faster. ![](docs/case_tuning.png) |
| **4. Robustness, 24 plants with ±30 % parameters.** The optimiser's heating gains were too aggressive on uncertain plants; a robust compromise was adopted (15 → 18 of 24 plants within every limit). | **5. Burner starts vs. comfort.** At low load the anti-cycling time does nothing; a 1:20 burner turndown removes cycling completely, while a modulating pump alone quadruples the starts. ![](docs/case_cycling.png) |
| **2. Modulating pump.** Return 2.3 K colder, efficiency +0.43 %, pump energy −93 % at part load. | |

Details, methods and assumptions: [docs/case_studies.md](docs/case_studies.md)

## Firmware and hardware

The control software (`boiler::App`) runs inside `BoilerController`: a 1 ms tick, a 10 ms I/O task (ADC averaging, debounce, pulse rates, fan speed PI) and a 100 ms application task. The signal layer converts NTC and pressure readings (with open/short and broken-wire detection), debounces the inputs and measures the fan speed and the hot water flow. The STM32G474 target has a register-level HAL, a C++ startup and a linker script; CI builds the image.

Details: [docs/firmware.md](docs/firmware.md) (incl. options for a cheaper microcontroller, also PIC) · [docs/hardware_interface.md](docs/hardware_interface.md) (signals, pin map, FMEA)

## Run it

MATLAB R2026b with Simulink and Stateflow, repository folder as the current folder:

```matlab
init_params; testseq      % one test file; all: test_ch_basic, test_ch_step, test_ch_low, test_hc, test_room,
                          % testdhw, testburner, test_valve, test_mode, test_pump, test_trv
case_dhw_comfort          % a case study (about 30 min)
```

C++ (CMake 3.16+, any C++17 compiler; no MATLAB needed, the reference data is in `cpp/refdata/`):

```bash
cmake -S cpp -B build && cmake --build build && ctest --test-dir build --output-on-failure
```

## Repository map

| Path | Content |
|---|---|
| `isitici.slx`, `Controller.slx`, `init_params.m` | Simulink model (test harness, control software, plant) and all parameters |
| `test*.m` | MIL tests, one `report('REQ-...')` per requirement |
| `case_*.m`, `plot_case_*.m` | case studies and their figures |
| `export_ref.m`, `export_app_ref.m` | reference data for the C++ back-to-back tests |
| `cpp/include`, `cpp/src` | C++17 control software, signal layer, `BoilerController` |
| `cpp/tests` | unit, fuzz, boundary, SIL and back-to-back tests (GoogleTest) |
| `cpp/target/stm32g474` | register-level HAL, startup, linker script, firmware build |
| `requirements/` | requirements and the generated traceability matrix |
| `docs/` | design, verification, case studies, firmware, hardware interface, limitations, figures |
| `tools/traceability.py`, `.github/workflows/ci.yml` | traceability check, CI (release, sanitizers, firmware, quality) |

## Limitations

The most important ones; the full list is in [docs/limitations.md](docs/limitations.md).

- The firmware has not run on a real board; the pin map and register values follow the reference manual.
- Plant and house values are lumped estimates and assumptions, not measurements.
- No fixed set of heating gains meets every limit on all ±30 % plant corners (case study 4).
- The plausibility check is not active in hot water mode; a stuck 3-way valve is not detected.
- No standard compliance is claimed (EN 298, IEC 60730 and others are not verified).
