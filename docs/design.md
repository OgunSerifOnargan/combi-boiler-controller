# Design of the model and the control software

How the Simulink model and the control software are built: signal flow, plant, controllers, the two Stateflow charts.

[← back to the README](../README.md) · [one page per subsystem](subsystems/README.md)

## Design overview

### Signal flow of the heating circuit (`boiler_system.slx`)

![Top level of boiler_system.slx](img/toplevel.png)

`Outdoor` and `Setpoint Generator` produce the flow temperature setpoint `tset`. A zero-order hold (Ts = 0.1 s) feeds the `Controller`, which requests burner power for heating (`Qch`). The `DHWController` requests power for hot water (`Qdhw`). The `ModeManager` chart (application layer) picks the mode and passes one request on as `Qreq`, sets the 3-way valve and requests the pump. The `BurnerSequence` chart (safety layer) decides whether the burner may run and passes `Qreq` through as `Qout` only in state Run. The `Burner` subsystem turns it into gas power `Qgas` and heat power `Qheat`. The `Plant` returns the flow temperature (through the `Sensor`) and the return temperature `Tret`. The `House Model` returns the room temperature `Troom` to the plant and to the setpoint generator.

```
tset -> Controller -> Qch -> ModeManager -> Qreq -> BurnerSequence -> Qout -> Burner -> Qheat -> Plant -> Tflow -> Sensor -> Controller / BurnerSequence
                                  ^  flame, reset            ^ Tret <-----------------+
```

<a id="plant"></a>

### Plant (two nodes)

The plant has two thermal nodes: the heat exchanger water (`Chx` = 10 kJ/K) and the radiator (`Crad` = 100 kJ/K), connected by a water mass flow `mdot` = 0.25. The radiator emits heat with a power law, `Krad` = 35.2 and exponent `nrad` = 1.3 (the usual radiator exponent for standard radiators; treat the exact values as assumptions and not as measured data). The return temperature `Tret` is an output of the plant and drives the efficiency of the burner.

<a id="valve"></a>

### 3-way diverter valve and plate heat exchanger (`boiler_system.slx`)

A combi boiler has one burner and one primary heat exchanger. A motorised 3-way diverter valve sends the primary water either to the radiators (`v` = 0, heating) or to the primary side of a brazed plate heat exchanger (`v` = 1, hot water); the tap water flows through the other side of the plates and never mixes with the heating water.

- `Valve`: the command `vcmd` of the mode manager passes a rate limiter (discrete, Ts = 0.1 s), so the valve needs `tvalve` = 6 s from one end to the other (assumption). While it moves, the flow is split.
- `Tap`: tap flow `ftap` in L/min (open at `ttapon`, closed at `ttapoff`, `ftapset` = 10 L/min).
- Plant: radiator branch `Qch = pump (1 - v) mdot cp (Tf - Tr)`; plate heat exchanger `Qphe = pump v Gphe (Tf - Tdhw)` with `Gphe` = 900 W/K (assumption, below `mdot cp` = 1046 W/K); primary node `Chx dTf/dt = Qheat - Qch - Qphe`; tap water node `Cdhw dTdhw/dt = Qphe - ftap cp/60 (Tdhw - Tin)`.
![Plant](img/plant.png)

- Structure inside `Plant`: four subsystems that match the physical parts, `PrimaryHX` (node `Tf`), `HeatingCircuit` (radiator branch and node `Tr`), `PlateHX` (plate heat exchanger and node `Tdhw`) and `ReturnMix` (boiler return).
- Return temperature to the boiler (chart and burner efficiency): mix of the radiator return and the primary outlet of the plate heat exchanger, `Tpo = Tf - Gphe/(mdot cp) (Tf - Tdhw)`, `Tret = Tr + v (Tpo - Tr)`.

### Temperature sensor

First order lag (NTC, `tauntc` = 5 s, implemented as a State-Space block so that the initial state is the start temperature `Tamb`) and quantisation (`qntc` = 0.1 K). Controller and burner protection both use the sensor reading, not the true temperature. Consequence: the 5 s lag is visible in the protection timing (see REQ-BS-006).

### Controller

Discrete PI (`Kpch` = 3000, `Kich` = 6, Ts = 0.1 s) with external saturation `Qmin ... Qmax` and tracking anti-windup (`Ktch` = 0.005). The output is a request `Qreq`; whether and how it is executed is decided by the burner sequence. If the required power is below `Qmin`, the request is cycled by a hysteresis relay (off at setpoint + 3 K, on at setpoint - 3 K), and the PI integrator is reset while the request is off.

### Burner (`Burner` subsystem)

Gas power `Qgas = Qreq / etanom` limited to `0 ... Qgasmax` (24.6 kW), with `etanom` = 0.975. Heat power `Qheat = eta(Tret) * Qgas`, where `eta` is a 1-D lookup of the efficiency over the return temperature: 1.02 at 30 °C, 0.975 at 55 °C and 80 °C (end values held). The points at 80 °C and about 30 °C come from typical datasheet values for condensing boilers (80/60 and 50/30 operation); the value at 55 °C is an interpolation assumption.

<a id="burner-sequence"></a>

### Burner sequence and protection (`BurnerSequence`, Stateflow)

![Burner sequence chart](burner_sequence.svg)

The picture above is the design view; the actual Stateflow chart with all labels: [img/chart_burnersequence.png](img/chart_burnersequence.png).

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

Flame model (`Flame` subsystem in `boiler_system.slx`): the flame signal that the chart sees is `flameok = (gas of the previous sample AND flame enable) OR false flame`. The gas output of the chart is only a command; the flame appears one sample after the valve command (the delay also avoids an algebraic loop), so the chart has to prove the flame like a real controller. Fault injection: the Step block `flameenable` goes to 0 at `tflamefail` (the flame never lights or goes out), the Step block `falseflame` goes to 1 at `tfalseflame` (flame signal although the gas valve is closed). The reset `rst` is a Pulse Generator (first pulse at `trst`, period `rstperiod`, width `rstpw` percent; by default one pulse that stays at 1).

<a id="setpoint-modes"></a>

### Setpoint modes (`hcmode`)

The flow temperature setpoint is selected by `hcmode` through a multiport switch:

1. **Fixed setpoint**: a step block (`tsetinit`, `tsetfinal`, `tstep`).
2. **Heating curve**: the flow temperature is looked up from the outdoor temperature (`hcx`, `hcy`, linear interpolation, end values held outside the table) and limited to `Tflowmin ... Tflowmax`. The curve is a feed-forward element.
3. **Room temperature control**: cascade. The curve is the feed-forward part and a slow room PI (`Kpr`, `Kir`, `Ktr`, Ts = 1 s) corrects it from the room temperature error, with tracking anti-windup on the limit.

In mode 2 the room drifts when the house is leakier than the curve assumes. In mode 3 the PI removes most of that error.

### House model and outdoor temperature

`Croom dTroom/dt = UA (T - Troom) - UAh (Troom - Toutdoor)`, `Croom` = 2 MJ/K, `UAh` = 190 W/K (time constant about 2 h). Outdoor temperature: `Toutdoor + Toutamp * sin(2 pi (t - 9 h) / 24 h)`, maximum at 15:00.

<a id="mode-manager"></a>

### Mode manager (`ModeManager`, Stateflow, application layer)

![Mode manager](mode_manager.svg)

The Stateflow chart with all labels: [img/chart_modemanager.png](img/chart_modemanager.png).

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

<a id="trv"></a>

### Thermostatic radiator valves (`TRV`, `RadiatorFlow` in `HeatingCircuit`)

The TRV sits in the radiator branch (it throttles the water), its sensor reads the room temperature. The house is a single zone, so one lumped proportional TRV stands for all valves: fully open at `Ttrvset - xptrv`, closed at `Ttrvset` (`xptrv` = 2 K, typical value, assumption; `Ttrvset` = 100 °C = no TRV, default). The radiator flow share is `phi = pump speed x (1 - v) x TRV opening`; it sets the heat taken from the boiler and the mean radiator temperature `Tr + phi (Tf - Tr)/2` (without flow the radiators only give off their stored heat). An automatic bypass is assumed: the pump keeps running and the water that does not pass the radiators returns at the flow temperature, `Tret = Tr + (1 - opening)(Tf - Tr)`. The return temperature reaches the control software through its own NTC model (`SensorRet`, same lag and resolution as the flow sensor); the burner efficiency uses the true value.

Result (fixed flow setpoint 60 °C, outdoor 5 °C, 4 h): without TRVs the room overheats to 23.2 °C, with the TRVs set to 21 °C it stays at 20.5 °C; the return temperature rises from 56.5 to 57.2 °C (bypass water, less condensation). With the TRVs closed the boiler keeps running without a fault; before the return NTC model existed, this case tripped a false plausibility lockout (fault 9: the lagged flow reading against an instant return value).

<a id="modulating-pump"></a>

### Pump speed (`PumpSpeed`, Bosch service function 3-d1)

The MATLAB Function `PumpSpeed` (inputs pump command, `Qout`, `dhwmode`, `Tflow`, `Tret`; discrete at `Tsch`) sets the pump speed as a fraction of the full flow; the water flow in the plant is proportional to it (assumption: no hydraulic pressure model).
- `pumpmod` = 0 (default): full speed when the pump runs.
- `pumpmod` = 1: CH mode, proportional to the burner power: `pmin` (0.4, assumption) at `Qmin` and while the burner is off (overrun), full speed at `Qmax`.
- `pumpmod` = 2: CH mode, a PI controller (`Kppump`, `Kipump`) sets the speed between `pmin` and 1 so that `Tflow - Tret` approaches `dTpump`; its state tracks the speed whenever another rule sets it (bumpless).
- Modes 1 and 2 run at full speed while the burner runs at its minimum power (REQ-PM-006): the radiators take the surplus and the burn lasts longer (case study 5: 112 instead of 416 starts per day).
- DHW mode: always full speed.

The flow feedback of the chart only says "the pump runs and water flows" (a flow switch closes already at the minimum speed), so the circulation check (fault 10) is not affected. Results: [case study 2 and 6](case_studies.md#cs6).

<a id="dhw"></a>

### Domestic hot water (`DHWController`, `boiler_system.slx`)

- Plant: tap water side of the plate heat exchanger (`Cdhw`), heated through the primary heat exchanger (see the 3-way valve section above).
- Controller (discrete, Ts = 0.1 s): PI (Kp = 600, Ki = 60, retuned for the two heat exchangers in series) plus flow-proportional feed-forward `cp/60 * ftap * (Tdhwset - Tin)`, output limited to `Qmin ... Qmax`, tracking anti-windup (Kt = 3); burner off at setpoint + 3 K and on again at setpoint - 3 K; flow relay 2.5 / 2.0 L/min.
- The requirements REQ-DHW-002 ... 004 were re-baselined when hot water moved from the earlier single-node model into `boiler_system.slx` (see [REQUIREMENTS.md](../requirements/REQUIREMENTS.md)).

### Minimum modulation

Burner power is either 0 or between `Qmin = Qmax / turndown` and `Qmax` (default turndown 1:10, Qmax = 24 kW).

<a id="diagrams"></a>

### Diagrams of the model

| | |
|---|---|
| Top level: test harness, control software, plant | [img/toplevel.png](img/toplevel.png) |
| Control software (the code that runs on the microcontroller) | [img/control_software.png](img/control_software.png) |
| Plant model / water circuit | [img/plant_model.png](img/plant_model.png), [img/plant.png](img/plant.png) |
| Primary heat exchanger, heating circuit, TRV, radiator flow, plate heat exchanger, return mix | [primaryhx](img/plant_primaryhx.png), [heatingcircuit](img/plant_heatingcircuit.png), [trv](img/plant_trv.png), [radiatorflow](img/plant_radiatorflow.png), [platehx](img/plant_platehx.png), [returnmix](img/plant_returnmix.png) |
| Pipe to the tap, tap, valve, user panel | [pipe](img/pipe.png), [tap](img/tap.png), [valve](img/valve.png), [user panel](img/user_panel.png) |
| Controllers, heating demand, setpoint generator | [heating PI](img/controller.png), [hot water PI](img/dhw_controller.png), [demand](img/ch_demand.png), [setpoint](img/setpoint_generator.png) |
