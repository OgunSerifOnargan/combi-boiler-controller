# Combi boiler controller

[![C++ tests](https://github.com/OgunSerifOnargan/combi-boiler-controller/actions/workflows/ci.yml/badge.svg)](https://github.com/OgunSerifOnargan/combi-boiler-controller/actions/workflows/ci.yml)

Control software for a gas combi boiler (heating and instantaneous hot water): a Simulink/Stateflow model with a
physical plant, requirement-based tests, and a C++17 port of the safety logic that is checked sample by sample against
the model. Built by hand as a learning and portfolio project; the scope is the control software, not the hardware.

![Architecture](docs/architecture.svg)

**At a glance**

- **Two layers like a real boiler controller:** a *mode manager* decides what the boiler does (Standby, heating, hot water with priority, frost protection, anti-seizing of pump and valve); a *burner sequence* decides whether the burner may run (purge, ignition with 3 attempts, flame supervision, 11 fault codes, debounce, reset limit, pump overrun).
- **A plant that behaves like a boiler:** burner with 1:10 modulation and condensing efficiency, primary heat exchanger, 3-way diverter valve with travel time, radiators and a house with a 2 h time constant, plate heat exchanger for hot water, NTC sensor lag and ADC resolution.
- **Requirements first:** 67 requirements with IDs (`requirements/REQUIREMENTS.md`), each with a MIL test that prints PASS/FAIL. Faults (flame loss, fan stop, STB, low pressure, pump failure, sensor errors) are injected and the reaction is measured.
- **C++17 port of the whole control software** (`boiler::App`: application and safety layer; no dynamic memory, no exceptions, `-Werror`), GoogleTest unit tests and **back-to-back tests** against Simulink: 24 burner sequence scenarios (65 424 samples) and 15 scenarios of the whole control software (113 215 samples), every output identical. CI with a release and an ASan/UBSan build.
- **Ready for a microcontroller:** signal layer (NTC table, pressure sensor, debounce, pulse counting, fan speed control), 1 ms / 10 ms / 100 ms scheduling, watchdog, and a register-level HAL for an STM32G474; CI builds the firmware image (12.8 KB flash) from the same sources as the PC tests. Software-in-the-loop tests run the whole chain on the PC.
- **Hardware awareness:** signal table, reference pin map and an FMEA-lite with 28 failure modes, including what is *not* detected (`docs/hardware_interface.md`).
- **Honest about limits:** values that are not from a datasheet are marked as assumptions; known limitations are listed at the end.

Tools: MATLAB/Simulink/Stateflow R2026b, C++17, CMake, GoogleTest, GitHub Actions.

## Repository content

| File | Purpose |
|---|---|
| `init_params.m` | Single parameter file for all models and tests |
| `isitici.slx` | Heating circuit: outdoor temperature, setpoint generator (3 modes), controller, burner sequence chart, flame model (`Flame` subsystem), burner, thermal plant (two nodes plus the plate heat exchanger of the hot water), 3-way diverter valve (`Valve`), tap (`Tap`), mode manager chart (`ModeManager`), hot water controller (`DHWController`), user panel (`User Panel`), heating demand (`CHDemand`), temperature sensor, house model |
| `Controller.slx` | Heating controller (model reference) |
| `test_ch_basic.m` | MIL test, heating, REQ-CH-001 ... 004 |
| `test_ch_step.m` | MIL test, heating setpoint step, REQ-CH-005 |
| `test_ch_low.m` | MIL test, heating at low load, REQ-CH-006 ... 008 |
| `test_hc.m` | MIL test, heating curve, REQ-HC-001 ... 004 |
| `test_room.m` | MIL test, room temperature control over 24 h, REQ-RM-001 ... 003 |
| `testdhw.m` | MIL test, domestic hot water through the mode manager, REQ-DHW-001 ... 007 |
| `test_pump.m` | MIL test, modulating pump (Bosch 3-d1), REQ-PM-001 ... 005 |
| `test_trv.m` | MIL test, thermostatic radiator valves as a disturbance, REQ-TRV-001 ... 004 |
| `test_mode.m` | MIL test, mode manager (Standby, CH, DHW priority, frost protection, anti-seizing, heating demand), REQ-MM-001 ... 008 |
| `testburner.m` | MIL test, burner gas interface, REQ-BR-001 ... 002 |
| `test_valve.m` | MIL test, 3-way diverter valve and plate heat exchanger, REQ-VL-001 ... 005 |
| `testseq.m` | MIL test, burner sequence and protection with fault injection, REQ-BS-001 ... 008, 010 ... 030 |
| `case_dhw_comfort.m`, `plot_case_dhw_comfort.m` | Case study 1: hot water comfort / eco / eco + demand over one day (6 simulations of 24 h), figure in `docs/` |
| `export_ref.m` | Logs the chart inputs and outputs of the Simulink model in 24 scenarios to `cpp/refdata/` |
| `cpp/` | C++17 implementation of the burner sequence and the burner gas calculation, unit tests and back-to-back test (GoogleTest, CMake). `cpp/include/hal.hpp` and `cpp/sim/sim_hal.hpp`: hardware abstraction interface and fake hardware for tests |
| `.github/workflows/ci.yml` | Continuous integration: build and test, once as release and once with AddressSanitizer and UBSan |
| `requirements/REQUIREMENTS.md` | Requirements with IDs |
| `docs/` | Diagram images of the models |
| `docs/hardware_interface.md` | Hardware interface, signal conditioning, failure analysis (FMEA-lite): what is detected, what is not |

## How to run

Requirements: MATLAB and Simulink with Stateflow (R2026b; the chart in `isitici.slx` needs Stateflow). Everything is typed in the MATLAB Command Window, with the repository folder as the current folder.

```matlab
init_params          % define all parameters in the base workspace
test_ch_basic        % heating, steady setpoint
test_ch_step         % heating, setpoint step
test_ch_low          % heating, low load
test_hc              % heating curve
test_room            % room temperature control, 24 h
testdhw              % domestic hot water
testburner           % burner gas interface
test_valve           % 3-way valve and plate heat exchanger
test_mode            % mode manager
test_pump            % modulating pump
test_trv             % thermostatic radiator valves
case_dhw_comfort     % case study 1 (about 30 min)
testseq              % burner sequence and protection (fault injection)
```

Each test prints `PASS` or `FAIL` per requirement. The tests call `init_params` themselves and then override the scenario values, so they can be run in any order. After a test, run `init_params` again before simulating a model by hand.

### C++ tests

```bash
cmake -S cpp -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

Requirements: CMake 3.16 or newer and a C++17 compiler. GoogleTest is downloaded by CMake. No MATLAB is needed for the C++ tests; the Simulink reference data is stored in `cpp/refdata/`.

## Design overview

### Signal flow of the heating circuit (`isitici.slx`)

![Top level of isitici.slx](docs/toplevel.png)

`Outdoor` and `Setpoint Generator` produce the flow temperature setpoint `tset`. A zero-order hold (Ts = 0.1 s) feeds the `Controller`, which requests burner power for heating (`Qch`). The `DHWController` requests power for hot water (`Qdhw`). The `ModeManager` chart (application layer) picks the mode and passes one request on as `Qreq`, sets the 3-way valve and requests the pump. The `BurnerSequence` chart (safety layer) decides whether the burner may run and passes `Qreq` through as `Qout` only in state Run. The `Burner` subsystem turns it into gas power `Qgas` and heat power `Qheat`. The `Plant` returns the flow temperature (through the `Sensor`) and the return temperature `Tret`. The `House Model` returns the room temperature `Troom` to the plant and to the setpoint generator.

```
tset -> Controller -> Qch -> ModeManager -> Qreq -> BurnerSequence -> Qout -> Burner -> Qheat -> Plant -> Tflow -> Sensor -> Controller / BurnerSequence
                                  ^  flame, reset            ^ Tret <-----------------+
```

### Plant (two nodes)

The plant has two thermal nodes: the heat exchanger water (`Chx` = 10 kJ/K) and the radiator (`Crad` = 100 kJ/K), connected by a water mass flow `mdot` = 0.25. The radiator emits heat with a power law, `Krad` = 35.2 and exponent `nrad` = 1.3 (the usual radiator exponent for standard radiators; treat the exact values as assumptions and not as measured data). The return temperature `Tret` is an output of the plant and drives the efficiency of the burner.

### 3-way diverter valve and plate heat exchanger (`isitici.slx`)

A combi boiler has one burner and one primary heat exchanger. A motorised 3-way diverter valve sends the primary water either to the radiators (`v` = 0, heating) or to the primary side of a brazed plate heat exchanger (`v` = 1, hot water); the tap water flows through the other side of the plates and never mixes with the heating water.

- `Valve`: the command `vcmd` of the mode manager passes a rate limiter (discrete, Ts = 0.1 s), so the valve needs `tvalve` = 6 s from one end to the other (assumption). While it moves, the flow is split.
- `Tap`: tap flow `ftap` in L/min (open at `ttapon`, closed at `ttapoff`, `ftapset` = 10 L/min).
- Plant: radiator branch `Qch = pump (1 - v) mdot cp (Tf - Tr)`; plate heat exchanger `Qphe = pump v Gphe (Tf - Tdhw)` with `Gphe` = 900 W/K (assumption, below `mdot cp` = 1046 W/K); primary node `Chx dTf/dt = Qheat - Qch - Qphe`; tap water node `Cdhw dTdhw/dt = Qphe - ftap cp/60 (Tdhw - Tin)`.
![Plant](docs/plant.png)

- Structure inside `Plant`: four subsystems that match the physical parts, `PrimaryHX` (node `Tf`), `HeatingCircuit` (radiator branch and node `Tr`), `PlateHX` (plate heat exchanger and node `Tdhw`) and `ReturnMix` (boiler return).
- Return temperature to the boiler (chart and burner efficiency): mix of the radiator return and the primary outlet of the plate heat exchanger, `Tpo = Tf - Gphe/(mdot cp) (Tf - Tdhw)`, `Tret = Tr + v (Tpo - Tr)`.

### Temperature sensor

First order lag (NTC, `tauntc` = 5 s, implemented as a State-Space block so that the initial state is the start temperature `Tamb`) and quantisation (`qntc` = 0.1 K). Controller and burner protection both use the sensor reading, not the true temperature. Consequence: the 5 s lag is visible in the protection timing (see REQ-BS-006).

### Controller

Discrete PI (`Kpch` = 3000, `Kich` = 6, Ts = 0.1 s) with external saturation `Qmin ... Qmax` and tracking anti-windup (`Ktch` = 0.005). The output is a request `Qreq`; whether and how it is executed is decided by the burner sequence. If the required power is below `Qmin`, the request is cycled by a hysteresis relay (off at setpoint + 3 K, on at setpoint - 3 K), and the PI integrator is reset while the request is off.

### Burner (`Burner` subsystem)

Gas power `Qgas = Qreq / etanom` limited to `0 ... Qgasmax` (24.6 kW), with `etanom` = 0.975. Heat power `Qheat = eta(Tret) * Qgas`, where `eta` is a 1-D lookup of the efficiency over the return temperature: 1.02 at 30 °C, 0.975 at 55 °C and 80 °C (end values held). The points at 80 °C and about 30 °C come from typical datasheet values for condensing boilers (80/60 and 50/30 operation); the value at 55 °C is an interpolation assumption.

### Burner sequence and protection (`BurnerSequence`, Stateflow)

![Burner sequence chart](docs/burner_sequence.svg)

The picture above is the design view; the actual Stateflow chart with all labels is in `docs/burner_sequence_chart.png`.

The picture is the design diagram of the chart (drawn from the implemented states and transitions; the Stateflow editor itself needs a Stateflow licence to open). The chart runs at Ts = 0.1 s, uses temporal logic (`after(n, sec)`) and has these states:

| State | Behaviour |
|---|---|
| Idle | everything off, waits for `Qreq > 0` and a water pressure inside the allowed band |
| PrePurge | fan on for `tprepurge` = 5 s. At the end the flame signal must be absent (otherwise fault 5) and the fan must run at `rpmok` or faster (otherwise fault 6), then ignition. If the water pressure is lost the chart goes back to Idle |
| Ignition | gas and ignitor on, flame proving `tflame` = 1 s, at most `nmax` = 3 attempts, each `tignsafety` = 3 s. If the water pressure is lost the gas is closed (PostPurge) |
| Run | the only state with gas. `Qout = Qreq`, derated above `Tlimit` = 90 °C, reduced to `Qmin` if flow minus return exceeds `dTmax` = 30 K. Runs at least `tminon` = 30 s, except when the water pressure is lost: then it ends at once (PostPurge) |
| PostPurge | gas off, fan on for `tpostpurge` = 10 s |
| Wait | anti-cycling hold of `tminoff` = 60 s |
| Lockout | all outputs off until a valid reset (see below). Outside the `Operation` superstate |

Faults: 1 over-temperature (`Tflow > Tstb` = 95 °C), 2 sensor out of range (`Tsmin` = -20 ... `Tsmax` = 130 °C), 3 ignition failure (three failed attempts), 4 flame lost during Run, 5 false flame (flame signal although the gas valve is closed), 6 fan fault (fan speed below `rpmok` = 2400 rpm), 7 water pressure outside the allowed band (not latching), 8 hardware limiter (STB) tripped, 9 sensor plausibility (in Run the flow temperature is more than `dTpl` = 5 K below the return temperature), 10 no circulation (the pump is commanded on in PrePurge, Ignition or Run but the flow feedback shows no flow), 11 warning only: repeated no-flow while the pump runs with the burner off (does not lock). The over-temperature, sensor, fan and false flame transitions start at the border of the superstate `Operation`, so they act from every state of it ("any state").

Fault management:

- **Debounce:** the over-temperature and sensor conditions have to persist for `tdeb` = 1 s (`ndeb` = 10 samples, counters `nOT`, `nSR` in the `during` action of `Operation`) before the chart locks out. A shorter glitch is ignored and a gap restarts the counter.
- **False flame:** a flame signal where the gas valve is closed (leaking valve, wrong sensor signal) leads to Lockout with fault 5. It is checked in Idle, PrePurge, PostPurge and Wait with the same debounce (`nFF`); at the end of the pre-purge the chart also checks it before it opens the gas. The flame signal of the previous burn disappears within one sample after the valve closes, so the debounce does not trip in PostPurge.
- **Fan monitoring:** the fan speed `fanrpm` (the driver layer turns the tach pulses into rpm) must be at least `rpmok` = 80 % of `rpmnom` at the end of the pre-purge, otherwise the gas is not opened (fault 6). While the gas is open or in the post-purge (Ignition, Run, PostPurge) a speed below `rpmok` for `tdeb` = 1 s (`nFan`) locks the chart with fault 6. PrePurge is not monitored continuously, because the fan is still accelerating there.
- **Water pressure:** the pressure `pwater` (bar, converted by the driver layer) must stay inside the band `pstopmin` = 0.5 ... `pstopmax` = 2.8 bar. Outside it for `tdeb` = 1 s (`nP`) the flag `pok` goes to 0: the burner does not start (Idle), a start in the pre-purge is cancelled, and a burner that is running is shut down at once (PostPurge, gas closed, even before `tminon`). `pok` returns to 1 only inside the narrower start band `pstartmin` = 0.8 ... `pstartmax` = 2.5 bar (hysteresis). This is a blocking condition, not a lockout: output `fault` shows 7 while the pressure is not ok and goes back to 0 with it, no reset is needed (a user refills the circuit). The values are assumptions for a sealed heating circuit with a safety valve at about 3 bar, not product data.
- **Hardware limiter (STB):** the contact of the independent hardware limiter is an input of the chart (`stb`, 1 = tripped). It locks the chart at once (fault 8, from every state, no debounce) and, in contrast to the other faults, a reset is ignored while the STB is still open: the lockout is released only by a rising edge of the reset input after the STB has closed. This is the path that does not depend on the NTC, so a sensor error that hides an over-temperature is still caught.
- **Pump command:** the pump runs when the mode manager requests it (`pumpreq`), with the heat request (`Qreq > 0`) and for the overrun. In CH mode the mode manager requests the pump all the time when `pumpctl` = 0 (default): the flow sensor sits in the boiler, so without circulation it only sees the water standing in the boiler and would miss that the radiators have cooled down. With `pumpctl` = 1 (like the Bosch service setting 3-d2, "intelligent shutdown") the pump runs only with the heat request and for the overrun after the gas was closed: at least `tpomin` = 60 s (carries the residual heat of the heat exchanger away), then until `Tflow - Tret` < `dTpo` = 3 K for 1 s, at most `tpumpoverrun` = 120 s. At minimum power the flow-return difference is already about 2.3 K when the gas closes (2.4 kW at 0.25 kg/s), so without the minimum time the pump would stop at once. After a lockout the pump runs the overrun as well (Lockout ignores `pumpreq`); after the faults 1, 2, 8 and 9 always the full 120 s, because the temperature reading is not trusted or the heat must go.
- **DHW mode (`dhwmode` input):** while the mode manager is in DHW mode the anti-cycling wait (`tminoff`) and the minimum burn time (`tminon`) are skipped: the tap water has almost no storage, so the burner must follow the tap at once. The post-purge stays.
- **No circulation:** the `Pump` subsystem returns a flow feedback `flowfb` (pump command times pump health, delayed by one chart sample like a real flow sensor reading; 1 = water flows). If the pump is commanded on in PrePurge, Ignition or Run and `flowfb` < 0.5 for `tdeb` = 1 s (`nFl`), the chart locks with fault 10. The check compares the feedback with the pump command of the previous sample, so the one-sample delay after switching the pump on does not count. It is not checked in PostPurge, Wait and Idle: the burner is off there and the pump only runs the overrun. A dead pump is found before the gas opens (in the pre-purge); a pump that fails while burning stops the burner within 1.1 s.
- **No flow during the pump overrun (warning 11):** with the burner off (Idle, PostPurge, Wait) a missing flow is not dangerous, so it does not lock. No flow for `tdeb` = 1 s (`nFo`) counts as one event (`nFoev`), once per no-flow period. From the `nflowwarn` = 3rd event since power-up the fault output shows 11 (a service hint: the pump stops now and then). The burner keeps working; a pump that is really dead is stopped by fault 10 at the next start. The water pressure fault 7 has priority on the output, and a lockout shows its own code. The event count is cleared only by a power cycle, not by a reset (like `nrst`). The `Operation` entry also writes `pump = 0` (the overrun ends there anyway), so after a reset the pump stops in the same sample.
- **Reset:** the reset acts on a rising edge only (`rst > 0 && rstprev <= 0`), so a reset input that is stuck at 1 does not release the lockout. At most `nrstmax` = 3 resets are accepted since power-up (counter `nrst`, not reset by the chart); after that the lockout is permanent.

Fan model: the fan speed follows the fan command of the chart (`fan` = 1 gives `rpmnom` = 3000 rpm) with a first order lag (`tauf` = 1 s, assumption). The Step block `fanhealth` goes to 0 at `tfanfail` (fan blocked or driver failure) and the speed falls to 0. The speed is an input of the chart (`fanrpm`). All values are assumptions of typical orders of magnitude.

Water pressure model: the Step block `pwater` gives `pnom` = 1.5 bar and changes to `pfail` at `tpfail` (0.3 bar = leak, 3.0 bar = overpressure). The sensor itself is not modelled (ideal, no noise).

STB model: the Step block `stb` goes from 0 to 1 at `tstbopen`. In reality the STB opens by itself at a fixed temperature of the water; here the trip is injected as a signal and not derived from the true temperature.

Flame model (`Flame` subsystem in `isitici.slx`): the flame signal that the chart sees is `flameok = (gas of the previous sample AND flame enable) OR false flame`. The gas output of the chart is only a command; the flame appears one sample after the valve command (the delay also avoids an algebraic loop), so the chart has to prove the flame like a real controller. Fault injection: the Step block `flameenable` goes to 0 at `tflamefail` (the flame never lights or goes out), the Step block `falseflame` goes to 1 at `tfalseflame` (flame signal although the gas valve is closed). The reset `rst` is a Pulse Generator (first pulse at `trst`, period `rstperiod`, width `rstpw` percent; by default one pulse that stays at 1).

### Setpoint modes (`hcmode`)

The flow temperature setpoint is selected by `hcmode` through a multiport switch:

1. **Fixed setpoint**: a step block (`tsetinit`, `tsetfinal`, `tstep`).
2. **Heating curve**: the flow temperature is looked up from the outdoor temperature (`hcx`, `hcy`, linear interpolation, end values held outside the table) and limited to `Tflowmin ... Tflowmax`. The curve is a feed-forward element.
3. **Room temperature control**: cascade. The curve is the feed-forward part and a slow room PI (`Kpr`, `Kir`, `Ktr`, Ts = 1 s) corrects it from the room temperature error, with tracking anti-windup on the limit.

In mode 2 the room drifts when the house is leakier than the curve assumes. In mode 3 the PI removes most of that error.

### House model and outdoor temperature

`Croom dTroom/dt = UA (T - Troom) - UAh (Troom - Toutdoor)`, `Croom` = 2 MJ/K, `UAh` = 190 W/K (time constant about 2 h). Outdoor temperature: `Toutdoor + Toutamp * sin(2 pi (t - 9 h) / 24 h)`, maximum at 15:00.

### Mode manager (`ModeManager`, Stateflow, application layer)

The mode manager sits above the burner sequence: it decides what the boiler does, the burner sequence decides whether the burner may run.

| Mode | When | Valve | Pump request | Burner request `Qreq` |
|---|---|---|---|---|
| 0 Standby | no demand | DHW (rest position: the heat left in the boiler stays there instead of going to the radiators) | 0 | 0 |
| 1 CH | `chen` and `chdem` | CH | 1 (`pumpctl` = 0) or 0 (`pumpctl` = 1) | `Qch` (heating controller) |
| 2 DHW | `dhwen` and tap flow >= 2.5 L/min, from every mode (priority); ends below 2.0 L/min | DHW | 1 | `Qdhw` (hot water controller) |
| 3 Frost | Standby and flow reading <= 5 °C, ends at >= 15 °C | CH | 1 | `Qmin` |
| 4 AntiSeize | Standby and no pump operation for 24 h | CH (moves there and back to the rest position) | 1 for 20 s | 0 |
| 5 Preheat | comfort setting and Tdhw <= 40 °C (from Standby or CH), or eco + demand signal (tap opened shorter than 5 s); ends at Tdhw >= 45 °C | DHW | 1 | `Qmin` |

Frost protection, anti-seizing and hot water also work with the heating switched off (`chen` = 0). Inputs: `User Panel` (Step blocks `chen`, `dhwen`, CH setpoint `tsetch`, hot water setpoint `Tdhwset`, eco button `dhwcomfort`: 0 comfort, 1 eco (default here; the Bosch factory setting is comfort), 2 eco + demand signal) and `CHDemand`: `chdem` is 1 in `hcmode` 1, a summer switch on the outdoor temperature in `hcmode` 2 (no demand at >= 20 °C, demand again at <= 18 °C) and a room thermostat contact in `hcmode` 3 (opens at `Troomset` + 1.0 K, closes at + 0.5 K). The chart is executed at initialization, so with the default settings it is in CH mode from the first sample and all older tests give the same results. Frost, anti-seizing and summer values are assumptions; Bosch boilers have these functions, the exact values are not in the manual.

### Thermostatic radiator valves (`TRV`, `RadiatorFlow` in `HeatingCircuit`)

The TRV sits in the radiator branch (it throttles the water), its sensor reads the room temperature. The house is a single zone, so one lumped proportional TRV stands for all valves: fully open at `Ttrvset - xptrv`, closed at `Ttrvset` (`xptrv` = 2 K, typical value, assumption; `Ttrvset` = 100 °C = no TRV, default). The radiator flow share is `phi = pump speed x (1 - v) x TRV opening`; it sets the heat taken from the boiler and the mean radiator temperature `Tr + phi (Tf - Tr)/2` (without flow the radiators only give off their stored heat). An automatic bypass is assumed: the pump keeps running and the water that does not pass the radiators returns at the flow temperature, `Tret = Tr + (1 - opening)(Tf - Tr)`. The return temperature reaches the control software through its own NTC model (`SensorRet`, same lag and resolution as the flow sensor); the burner efficiency uses the true value.

Result (fixed flow setpoint 60 °C, outdoor 5 °C, 4 h): without TRVs the room overheats to 23.2 °C, with the TRVs set to 21 °C it stays at 20.5 °C; the return temperature rises from 56.5 to 57.2 °C (bypass water, less condensation). With the TRVs closed the boiler keeps running without a fault; before the return NTC model existed, this case tripped a false plausibility lockout (fault 9: the lagged flow reading against an instant return value).

### Modulating pump (`PumpSpeed`, Bosch service function 3-d1)

With `pumpmod` = 1 the pump speed in CH mode follows the burner power: `pmin` (0.4, assumption) at `Qmin` and while the burner is off, full speed at `Qmax`; in DHW mode always full speed. With `pumpmod` = 0 (default) the pump runs at full speed when it is on. The water flow in the plant is proportional to the speed; the flow feedback of the chart only says "the pump runs and water flows" (a flow switch closes already at the minimum speed), so the circulation check (fault 10) is not affected. Result at part load (heating curve, outdoor 10 °C, 2 h): return temperature 2.3 K lower (39.2 instead of 41.5 °C), burner efficiency +0.43 % (more condensation), pump electrical energy 93 % lower (power ~ speed³, assumption). The room ends about 0.2 K cooler, so the gas figures are not compared directly.

### Domestic hot water (`DHWController`, `isitici.slx`)

- Plant: tap water side of the plate heat exchanger (`Cdhw`), heated through the primary heat exchanger (see the 3-way valve section above).
- Controller (discrete, Ts = 0.1 s): PI (Kp = 600, Ki = 60, retuned for the two heat exchangers in series) plus flow-proportional feed-forward `cp/60 * ftap * (Tdhwset - Tin)`, output limited to `Qmin ... Qmax`, tracking anti-windup (Kt = 3); burner off at setpoint + 3 K and on again at setpoint - 3 K; flow relay 2.5 / 2.0 L/min.
- The requirements REQ-DHW-002 ... 004 were re-baselined when hot water moved from the earlier single-node model into `isitici.slx` (see `requirements/REQUIREMENTS.md`).

### Minimum modulation

Burner power is either 0 or between `Qmin = Qmax / turndown` and `Qmax` (default turndown 1:10, Qmax = 24 kW).

## C++ implementation and back-to-back test

The whole control software (the `Control Software` subsystem of `isitici.slx`) is re-implemented by hand in C++17: `boiler::App` (`cpp/include/app.hpp`) runs the setpoint generator, the heating and hot water controllers, the heating demand and the mode manager (application layer, `controllers.hpp`, `control_blocks.hpp`, `mode_manager.hpp`) and the burner sequence (safety layer, `burner_sequence.hpp`) once per 0.1 s sample: sensor readings and user settings in, actuator commands out. The code has no dynamic memory, no exceptions and no dependencies; `after(n, sec)` of the charts is a tick counter compared with n / Ts, so there is no floating point drift. The library is compiled with `-Wall -Wextra -Wpedantic -Werror`. `AppInputs` has two flow temperatures, `Tflow` for the safety layer and `Tsens` for control (many boilers use a separate safety NTC; in the model the fault injection acts on the safety reading only).

How it is checked:

1. **Unit tests** (`cpp/tests/test_burner_sequence.cpp`): the scenarios of `testseq.m` and `testburner.m` (REQ-BS-001 ... 030, REQ-BR-001 ... 002), plus the debounce (REQ-BS-009), the edge-triggered reset and the reset limit (REQ-BS-010, 011), the false flame (REQ-BS-012, REQ-BS-015), the fan monitoring (REQ-BS-013, 014), the water pressure (REQ-BS-016 ... 018, hysteresis and recovery, short dips), the hardware limiter (REQ-BS-019, 020), the sensor plausibility check (REQ-BS-021, small differences and other states are ignored, a short dip is debounced), the pump (REQ-BS-022, 023, 029, 030: pump runs with the request; overrun ends after 60 s when the flow-return difference is small, a short dip is debounced, the stop is latched; 120 s with a large difference and after a lockout with fault 1 or 8), the circulation check (REQ-BS-024, 025: pump fails in Run, pump dead from the start, a short flow dip, no flow during the overrun and the first sample after switch-on are ignored), the overrun warning (REQ-BS-026, 027: three events give warning 11, a long no-flow period counts once, a short dip not at all, no lockout, the burner still starts, the warning survives a reset, the pressure fault has priority) and the power limits in state Run (upper and lower limit, derating above `Tlimit`, reduction at a large flow-return difference).
2. **Back-to-back test** (`cpp/tests/test_back_to_back.cpp`): `export_ref.m` runs the Simulink model in 24 scenarios (normal start, ignition failure, flame loss with reset, fast cycling, over-temperature, sensor range, stuck reset input, reset limit, false flame, fan stopped at the start, fan stopped in Run, flame in Idle, water pressure low from the start, low in Run, high in Run, STB opens in Run, reset while the STB is open, flow reading 40 K too low in Run, pump fails in Run, pump dead from the start, pump fails in the overrun, overrun at the maximum time, overrun after a flame-loss lockout and after an STB lockout) and logs the inputs and outputs of the chart at every sample. The C++ chart gets the same inputs and must produce the same outputs (state, fault, fan, gas, ignitor, power, pump) in every sample. All 24 scenarios match over more than 65000 samples.
3. **Back-to-back test of the whole control software** (`cpp/tests/test_app_back_to_back.cpp`): `export_app_ref.m` logs the inputs and outputs of the `Control Software` subsystem in 15 scenarios (heating, setpoint step, intelligent pump, modulating pump, heating switched off, hot water with a flow step, hot water only, hot water disabled, hot water at low load, summer switch, heating curve, room thermostat, frost protection, anti-seizing, flame loss). `boiler::App` must give the same power request, mode, valve command, hot water request and burner sequence outputs in every sample (power within 1e-6 relative). All 15 scenarios match over 113 215 samples.
4. **CI** (`.github/workflows/ci.yml`): on every push, build and run all tests, once as a normal build and once with AddressSanitizer and UndefinedBehaviorSanitizer.

If the model is changed, run `export_ref.m` and `export_app_ref.m` again, adapt the C++ code and run the tests. The back-to-back test shows immediately where the two implementations differ.

Scope and limits of the C++ part:

- The whole control software is ported; the plant stays a simulation model. The burner gas calculation (`burner.hpp`) is a plant-side helper.
- The code is tested on a PC (Linux and macOS) and cross-compiled for the STM32G474 in CI; it has not run on a real board. The inputs and outputs of `step()` are plain numbers. `cpp/include/hal.hpp` defines the hardware abstraction interface (ADC, pins, PWM, tach, time) and `cpp/sim/sim_hal.hpp` a fake implementation for tests; the application is not connected to it yet and there is no driver layer for a real microcontroller. See `docs/hardware_interface.md`.
- The reference data comes from this model; it proves that the C++ code behaves like the chart, not that the chart is right. That is the job of the requirement tests above.

## Case studies

Simulation studies with the complete model; every number below comes from a script in the repository. Plant values are assumptions (marked in `init_params.m`).

### 1. Hot water comfort versus energy (`case_dhw_comfort.m`)

**Question.** Bosch combis have an eco button (Condens 5000 W installation manual 6 720 644 143, section 8.9): in *comfort* mode "the appliance is held constantly at the set temperature ... hot water is available almost instantaneously at the tap ... the appliance will switch on at intervals, even if no hot water is being drawn"; in *eco* mode "the water is not heated up until a hot water tap is turned on"; with a *demand signal*, "briefly turning a hot water tap on and then off signals demand ... The demand signal enables gas and water savings." What do the three settings cost and what do they give?

**Method.** One summer day (heating off, outdoor 20 °C), eight draws (two showers of 5 min at 8 L/min, dishes, hand washing; inspired by the idea of the EU tapping cycles, not a standard cycle). The model has standby losses of the primary and the plate heat exchanger (about 12 + 25 W at 45 °C) and a pipe to the tap with 5 segments (water transport, wall heat capacity, heat loss), simulated for a tap next to the boiler (0.5 L, about 4 m of 15 mm copper) and a distant bathroom (2 L, about 15 m). In eco + demand mode the user opens the tap for 2 s one minute before each shower. KPIs: time until 40 °C at the tap, water run off until then, gas per day, burner starts.

![Case study comfort / eco](docs/case_dhw_comfort.png)

| | comfort | eco | eco + demand |
|---|---|---|---|
| gas per day (hot water only) | 5.20 kWh (+11 %) | 4.69 kWh | 4.79 kWh (+2 %) |
| waiting per day, tap near / far | 165 / 286 s | 207 / 313 s | 180 / 286 s |
| water run off per day, near / far | 16.1 / 27.4 L | 20.3 / 30.7 L | 16.7 / 27.0 L |
| burner starts per day | 44 | 16 | 16 |

**Findings.**
- Comfort saves about 4 L of water and 40 s of waiting per day (tap near the boiler) for 11 % more gas and almost three times the burner starts. *Eco + demand* gets most of that (3.6 L, 27 s) for 2 % more gas: the preheat happens only when it is needed.
- The pipe dominates at a distant tap: with 2 L of pipe a short hand wash at 4 L/min never gets 40 °C within 30 s, whatever the setting. Comfort keeps only the boiler warm, not the pipe.
- A design decision found on the way: the 3-way valve rests at DHW when no heating is wanted. Before, the valve went back to CH after every draw and the pump overrun pushed the hot primary water into the radiators: the same day cost 4.78 kWh in eco and 7.21 kWh in comfort, against 4.50 and 5.03 kWh with the DHW rest position (both measured with the gains before case study 3).
- Also found: a preheat with a hot plate heat exchanger and cold primary water makes the return warmer than the flow, which the plausibility check took for a sensor fault (lockout). The check now runs only in CH mode (REQ-BS-031).

**Limits.** The loss values and the pipe are assumptions; they change the size of the differences, not their order. No hot water circulation (not used with combis), constant mains temperature, one draw profile.

### 2. Modulating pump (`test_pump.m`, REQ-PM-005)

**Question.** What does Bosch service function 3-d1 (pump output proportional to the heat output) bring at part load? **Method.** Heating curve, outdoor 10 °C, 2 h, full speed against modulating (minimum 40 %). **Result.** Return temperature 2.3 K lower (39.2 instead of 41.5 °C), burner efficiency +0.43 % (more condensation), pump electrical energy 93 % lower (assumption: power ~ speed³). The room ends about 0.2 K cooler, so gas is not compared directly.

### 3. Retuning the PI controllers (`case_tuning.m`, `case_tuning_adopted.m`)

**Question.** The gains of the heating and the hot water PI were chosen by hand early in the project; the plant has grown since (standby losses, TRVs, modulating pump, return NTC, plate heat exchanger in series with the primary heat exchanger). How much better can the same controllers do?

**Method.** Simulation-based optimisation (Nelder-Mead on log Kp, log Ki): the cost is the sum of the ITAE of each scenario, normalised by the present gains, plus a penalty of 10 for every violated requirement. Heating: cold start 20 → 60 °C, setpoint step 50 → 65 °C, low load at 35 °C. Hot water: winter tap 8 → 10 L/min, summer cold start. The room PI is not retuned (0.16 K against 0.3 K; every evaluation would be a 24 h run). The optimiser result is adopted only after the robustness check of case study 4.

![PI retuning](docs/case_tuning.png)

| | present | optimiser | **adopted** | limit |
|---|---|---|---|---|
| CH gains Kp / Ki | 3000 / 6.0 | 4753 / 13.3 | **3400 / 7.3** | |
| CH cold start: settling | 367 s | 266 s | **349 s** | 400 s |
| CH setpoint step: settling / overshoot | 148 s / 0.16 K | 87 s / 0.50 K | **133 s / 0.16 K** | 200 s / 0.5 K |
| DHW gains Kp / Ki | 600 / 60 | 1273 / 232 | **1270 / 230** | |
| DHW winter: time to 44.9 °C / overshoot / dip | 33.5 s / 0.49 K / 1.78 K | 23.7 s / 0.61 K / 1.63 K | **24.1 s / 0.58 K / 1.63 K** | 40 s / 1.0 K / 2.0 K |
| DHW summer cold start: overshoot | 3.0 K, sustained on/off oscillation 37 ... 48 °C | 2.0 K, settles | **2.0 K, settles** | |

**Findings.** The hot water loop gains the most: with the old gains a summer cold start never settled (the burner hysteresis cycled the tap water between 37 and 48 °C, bottom right in the figure); the new gains settle in about one minute and reach 44.9 °C 9 s earlier in winter. For the heating loop the optimiser was too aggressive for an uncertain plant (case study 4), so a compromise a quarter of the way (in log scale) was adopted: settling 5 % and 10 % faster with the old overshoot.

### 4. Robustness against plant uncertainty (`case_robustness.m`, `case_robustness_chscan.m`)

**Question.** Do the requirements still hold when the plant differs from the model? **Method.** Seven parameters at once within ±30 % (Latin hypercube, 24 plants, fixed seed): heat exchanger and radiator capacity, water flow, radiator coefficient, house loss, plate heat exchanger transfer, sensor lag. On every plant: heating cold start and setpoint step, hot water tap with flow step. Then the heating gains are scanned between the present and the optimised set.

| heating gains (Kp / Ki) | plants meeting every heating limit | settling limit missed | overshoot ≥ 0.5 K (worst) |
|---|---|---|---|
| present (3000 / 6.0) | 15 / 24 | 6 | 4 (0.78 K) |
| **adopted (3400 / 7.3)** | **18 / 24** | **0** | 6 (1.30 K) |
| half way (3776 / 8.9) | 17 / 24 | 0 | 7 (1.78 K) |
| optimiser (4753 / 13.3) | 15 / 24 | 0 | 9 (2.56 K) |

Hot water with the optimised gains: time limit missed on 0 plants (present gains: 4), flow-step dip limit missed on 3 (present: 7), overshoot limit on 5 in both. No fault on any plant. **Finding:** no fixed gain set meets every limit on all 24 plants; the remaining misses are corner combinations (several parameters near ±30 % at once, e.g. a small heat exchanger with a slow sensor). A product would need adaptive or scheduled gains for such spreads, or tighter tolerances; this is listed under the limitations.

### 5. Burner starts against comfort at low load (`case_cycling.m`)

**Question.** Every burner start wears the ignition electrode, the gas valve and the fan, stresses the heat exchanger thermally and causes a short emission peak. At low load (spring, autumn) the house needs less than the minimum burner power, so the burner must cycle. Which setting reduces the starts, and what does it cost?

**Method.** Heating curve, outdoor 14 °C, house loss about 1.3 kW against `Qmin` = 2.4 kW; 8 h simulated, the last 6 h evaluated and scaled to a day. One setting changed at a time, then a combination. Durability as "years until 250 000 ignition cycles at 200 such days per year"; both numbers are assumptions for illustration, real ratings come from the component supplier.

![Burner starts at low load](docs/case_cycling.png)

| setting | starts per day | flow swing | room | gas per day | years to 250 000 starts |
|---|---|---|---|---|---|
| baseline (anti-cycling 60 s, ±3 K, Qmin 2.4 kW) | 116 | 6.2 K | 20.5 ... 20.8 °C | 31.2 kWh | 10.8 |
| anti-cycling 180 s or 300 s | 116 | 6.2 K | same | 31.2 kWh | 10.8 |
| burner hysteresis ±5 K | 60 | 10.1 K | 20.6 ... 20.9 °C | 31.7 kWh | 20.8 |
| Qmin 1.2 kW (turndown 1:20) | 0 | 0.0 K | 20.5 ... 20.8 °C | 31.3 kWh | no cycling |
| modulating pump | 416 | 6.2 K | 20.1 ... 20.2 °C | 28.1 kWh | 3.0 |
| heating curve 5 K lower | 112 | 6.1 K | 19.0 ... 19.3 °C | 22.5 kWh | 11.2 |
| 180 s + Qmin 1.2 kW + modulating pump | 0 | 0.3 K | 20.2 ... 20.4 °C | 29.5 kWh | no cycling |

**Findings.**
- The anti-cycling time does nothing here: each off period already lasts about 6 minutes, longer than even 300 s. It only helps when the off times are short (narrow hysteresis, small water volume).
- A wider hysteresis halves the starts but widens the flow temperature swing from 6 to 10 K; the heavy house hides that (the room range hardly changes).
- The real lever is the burner turndown: with 1:20 the burner modulates down to the load and does not cycle at all.
- The modulating pump alone makes cycling much worse (416 starts): at minimum flow the small water volume in the boiler heats up to the switch-off limit within seconds. It saves pump energy and gas (case study 2) but should be combined with a lower minimum power or a minimum pump speed at low load. Combined with turndown 1:20 it gives no cycling and the lowest gas of the comfortable settings.
- Hot water comfort mode is the other big source of starts (case study 1: 44 against 16 per day).

## Firmware for a microcontroller (STM32G474)

The control software runs unchanged on a Cortex-M4F. `cpp/target/stm32g474` holds the target-specific part only: a
register-level HAL (`target_hal.cpp`, no vendor library), the reset handler and vector table in C++ (`startup.cpp`),
the linker script and `main.cpp`, which runs `BoilerController::tick()` on every SysTick (1 ms). The signal layer
(`signal_layer.hpp`) converts NTC and pressure readings (with open/short and broken-wire detection), debounces the
inputs, measures the fan speed and the hot water flow from pulse counters and controls the premix fan speed.
CI builds the image with `arm-none-eabi-gcc` (`-Os -fno-exceptions -fno-rtti -Werror`): about 12.8 KB flash and
3.0 KB RAM. The pin map and the register values follow the reference manual but are not verified on a real board.
See `docs/hardware_interface.md`.

```
cmake -S cpp/target/stm32g474 -B build-fw -DCMAKE_TOOLCHAIN_FILE=cpp/target/stm32g474/arm-none-eabi.cmake
cmake --build build-fw          # boiler_fw.elf, boiler_fw.bin
```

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
| Modulating pump (pumpmod = 1, part load) | speed = pmin + (1 - pmin) × power fraction (error 4e-4), pmin with the burner off, full speed in DHW mode, no circulation fault; return 2.29 K lower, efficiency +0.43 %, pump energy -93 % |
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

## Further optimisation: smaller code, cheaper microcontroller (not implemented)

The firmware uses about 12.8 KB flash and 3.0 KB RAM on the STM32G474 (Cortex-M4F, 512 KB / 128 KB), so most of the chip is unused. In a product the controller board is a cost item, and the choice of the microcontroller is set mainly by the peripherals: 7 ADC channels, 2 counter/timer inputs (fan tach, flow turbine), 2 PWM outputs (fan, pump), 8 GPIO, one UART to the display board, a watchdog. Options, measured where stated, otherwise estimates:

**Code**

| Option | Effect | Effort / risk |
|---|---|---|
| `double` -> `float` through one type alias (`using real = float`) | the M4F FPU computes `float` in hardware (`double` is emulated in software today); smaller and faster on every core | the back-to-back test against the `double` Simulink model needs a tolerance; the deviation of the PI integrators and counters has to be measured |
| Fixed-point arithmetic (Q15/Q16) | fastest and smallest on cores without FPU | large; in industry usually generated with Simulink Fixed-Point Designer rather than written by hand |
| HAL by templates instead of virtual functions (static dispatch) | no vtables, no indirect calls | medium; the PC tests keep working with a template fake |
| LTO, `-Os` tuning, no libm (`lround` replaced) | typically 10 ... 30 % less flash | small |
| Worst-case execution time of the 1 ms / 10 ms / 100 ms tasks | measured numbers instead of the estimate below 1 % CPU | DWT cycle counter on the target; without a board only an estimate (e.g. QEMU) |

**Hardware** (estimates; only the STM32G474 build is real)

| Microcontroller family | Fit for this code | Notes |
|---|---|---|
| Cortex-M4F (STM32G474, today) | yes, unchanged | far larger than needed |
| Cortex-M0+ (e.g. STM32G0, 64 KB / 8 ... 36 KB) | yes; best with `float` | same peripherals, much cheaper; only a new `TargetHal` |
| PIC32 (32-bit MIPS, C++ with XC32) | yes, unchanged | only a new `TargetHal` |
| dsPIC33 (16-bit with DSP, C only) | yes after a port to C | the DSP suits fixed-point PI controllers; common in appliances and motor control |
| PIC18-Q (8-bit, up to 128 KB / 8 KB, C only) | yes after a port to C and `float` or fixed-point | RAM fits (about 3 KB today, about half with `float`); estimated 10 ... 20 % CPU load |
| PIC16 (8-bit, up to 4 KB RAM) | not in practice | would need a fixed-point rewrite |

The code is written for such a port: no heap, no exceptions, no RTTI, almost no templates (only `PulseRate`) and from the standard library only `clamp`, `lround` and `fill`, so a C port is mechanical (classes to structs and functions). A product would in addition need the start-up and periodic self-tests of the safety software (CPU, RAM, flash CRC, clock, often called "class B" tests); microcontroller vendors provide libraries for them. No compliance is claimed here.

## Known limitations

- **Settling margin of REQ-CH-001:** the flow temperature is inside the +/-1 K band after 365.5 s against a limit of 400 s (margin about 35 s). The time includes the 6 s start sequence and a slow tail of the PI controller. The original "first time at 59.9 °C" criterion is not used: it was 929.7 s, because the sensor lag and quantisation make the reading touch 59.9 °C late. It is printed as information only.
- **Steady-state error and quantisation:** REQ-CH-003 passes with 0.050 K against 0.1 K; the sensor resolution is 0.1 K, so the limit cannot be tightened much.
- **Start sequence delay:** a request is executed after about 6 s (pre-purge and flame proving). The PI keeps integrating during the start sequence and the Wait state (no windup handling for the sequence yet).
- **Protection uses the sensor reading:** the over-temperature limit sees the temperature with the 5 s lag of the sensor and the 1 s debounce (lockout at 59.0 s although the true temperature crossed 50 °C at about 52.7 s). A real safety limiter would use an independent sensor: the STB input (fault 8) is that independent path, but here it is injected as a signal and not derived from the true temperature.
- **Pump has no dry-run protection yet:** the pump command ignores the water pressure; with low water pressure (fault 7) a heat request still starts the pump. A stopped pump is detected by the flow feedback (fault 10) while the burner purges, ignites or runs; during the overrun repeated no-flow only gives warning 11. No flow during the overrun after a lockout is not checked (the Lockout state is outside `Operation`).
- **Overrun warning count has no time window:** the no-flow events are counted since power-up (Simulink shows three 2 s pump stops with the `pumpglitch` table; the 5 s period and the 0.5 s dip are covered by the C++ unit tests). A real product would probably age the count or store it in the fault history (assumption).
- **Flow feedback is a model signal:** `flowfb` is the pump command times the health signals (a step and the `pumpglitch` table), so it only covers a pump that stops completely. A partly blocked circuit (reduced flow above the 0.5 threshold), closed radiator valves and air in the pump are not modelled. A real product would use a flow switch, a flow sensor or the speed/power feedback of a modulating pump (assumption);
- **Pump control is simple:** in CH mode with `pumpctl` = 0 the pump runs all the time (no modulating pump yet); with `pumpctl` = 1 it runs with the heat request (`Qreq > 0`) and for the overrun (60 ... 120 s, ends at a flow-return difference below 3 K). The plant has no separate metal node of the heat exchanger, so the residual heat after the burn (the reason for the 60 s minimum) is not modelled: in the model the difference falls below 3 K within seconds and the overrun normally ends at 60 s. 60 s and 3 K are assumptions; the 120 s maximum is taken from the default of a real boiler (3-d6). A reset after a lockout ends the overrun at once.
- **Plausibility check is coarse:** it only catches a flow reading more than 5 K below the return temperature while the burner runs. A smaller drift, or a drift of the return sensor, is not detected. The sensor error is injected as an offset on the reading of the chart (`tfault`, `dfault`); the real water temperature is not changed.
- **Debounce is not tested in Simulink with a glitch:** the Simulink tests only check the 1 s delay of a lasting fault; the ignoring of short glitches is covered by the C++ unit tests (there is no glitch injection in the model yet).
- **Reset counter without a time window:** the `nrstmax` = 3 resets are counted since power-up. A real device would also reset the counter after a period without faults.
- **Flame signal and reset are test inputs:** there is no flame sensor model. Faults are injected by Step blocks.
- **Simplified flame model:** the flame appears one sample (0.1 s) after the gas command and goes out one sample after the gas is closed, the flame sensor is ideal. No valve opening and closing time and no ignition delay. No valve feedback, valve proving (leak test) or gas pressure switch: these are usually found on larger burners and are not expected in a domestic combi boiler (see `docs/hardware_interface.md`), so a missing flame is the only evidence that the valve or the ignitor failed. The fan model is simple (first order, stuck fan only, no tach quantisation).
- **Not implemented:** user shift on the heating curve, rate limiter on the power request. Frost protection uses the flow reading only (no outdoor or room frost limit) and is not active in CH or DHW mode (there the boiler heats anyway). Anti-seizing counts the idle time only in Standby. A stuck 3-way valve is not detected.
- **Stateflow trial:** the chart was built with a trial licence; `docs/burner_sequence.svg` is the design diagram of the chart, `docs/burner_sequence_chart.png` the printed chart.
- Robustness against +/-30 % radiator parameters is not verified yet (only +30 % `UAh` of the house is, in `test_room.m`).
- **Plate heat exchanger:** the tap is a test input (Step blocks), the hot water temperature is taken without a sensor model. The plate heat exchanger is a single node with a constant transfer coefficient `Gphe` (no flow dependence, no scaling); the pipe to the tap and its dead volume are not modelled.
- DHW: no flow sensor error or noise model, no hot water circulation, constant mains temperature (no inlet sensor). The plausibility check (fault 9) is not active in DHW mode and during a preheat (the return comes from the plate heat exchanger there), so a drifting flow sensor is only detected in CH mode. The plate heat exchanger transfer `Gphe` = 900 W/K is conservative, so hot water comes somewhat slower than in a real combi. The PI is tuned for 8 L/min; after a cold start the overshoot reaches about 3 K, at low load the temperature swings +/-3.5 K (minimum power above the need). The feed-forward uses the hot water setpoint input, but the mains temperature `Tin` is a fixed parameter (no inlet sensor). When the tap closes after a long draw the primary water is hot (about 68 °C) and goes to the radiators; the heating controller then waits until the flow has cooled below its setpoint.
- The outdoor temperature is a single sine per day; the room model has one lumped capacity and no solar or internal gains.
- Plant and house parameters are lumped estimates and not measured on real hardware. The house is a single zone with one lumped TRV; the bypass is ideal (no pipe delay) and there is no hydraulic balancing between radiators.

## Planned

static analysis (clang-tidy, MISRA-style rules); user shift on the heating curve; comfort hold band relative to the hot water setpoint (now fixed 40 / 45 °C).
