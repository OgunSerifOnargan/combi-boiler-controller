# Requirements

All requirements are verified by automated model-in-the-loop (MIL) tests. Run `init_params` once, then run the test script named in the last column. Each test prints `PASS` or `FAIL` per requirement ID.

Common assumptions: maximum burner power Qmax = 24 kW, turndown 1:10 (minimum burner power Qmin = 2.4 kW), controller sample time Ts = 0.1 s. The temperature the controller sees is the sensor reading (first order lag 5 s, resolution 0.1 K).

## Heating circuit (CH)

Two-node plant: heat exchanger water Chx = 10 kJ/K and radiator Crad = 100 kJ/K, water mass flow 0.25, radiator power law with Krad = 35.2 and exponent 1.3 (assumptions, see README). The room is a dynamic house model (Croom = 2 MJ/K, UAh = 190 W/K, outdoor temperature 5 °C) with an initial room temperature of 20 °C; it moves only slowly during the short tests. Controller: PI, Kp = 3000, Ki = 6.

Settling is judged with a band (the flow temperature stays inside +/-1 K of the setpoint from the settling time on). The time at which the reading first touches 59.9 °C is only printed as information, because it depends on the sensor lag and quantisation.

| ID | Requirement | Test |
|---|---|---|
| REQ-CH-001 | From a cold start (20 °C) the flow temperature stays inside +/-1 K of the setpoint (60 °C) from a time of at most 400 s on. The time includes the burner start sequence of about 6 s. | test_ch_basic.m |
| REQ-CH-002 | Overshoot over the setpoint is less than 0.5 K. | test_ch_basic.m |
| REQ-CH-003 | Steady-state error is less than 0.1 K. | test_ch_basic.m |
| REQ-CH-004 | Heater power stays within 0 ... 24 kW. | test_ch_basic.m |
| REQ-CH-005 | After a setpoint step from 50 °C to 65 °C the flow temperature stays inside +/-1 K of 65 °C from at most 200 s after the step on, overshoot less than 0.5 K, heater power at most 24 kW. | test_ch_step.m |
| REQ-CH-006 | At low load (required power below Qmin: flow temperature setpoint 35 °C in a room of 20 °C, about 1.1 kW needed) the temperature stays within +/-3.5 K of the setpoint after 600 s. The request is switched off at setpoint + 3 K and on again at setpoint - 3 K. | test_ch_low.m |
| REQ-CH-007 | Burner power is either 0 W or at least Qmin. | test_ch_low.m |
| REQ-CH-008 | At low load the burner starts at most 25 times per hour. | test_ch_low.m |

## Setpoint modes and heating curve (HC)

The flow temperature setpoint is selected by the parameter `hcmode`: 1 = fixed setpoint, 2 = heating curve, 3 = room temperature control (see RM). The curve looks up the flow temperature from the outdoor temperature (table with linear interpolation, end values held outside the table) and limits it to Tflowmin ... Tflowmax. The HC tests run with `hcmode = 2`.

| ID | Requirement | Test |
|---|---|---|
| REQ-HC-001 | With the heating curve enabled, the flow temperature setpoint follows the curve (linear interpolation between breakpoints): the steady-state flow temperature equals the curve value within 0.1 K (outdoor -15, -5, 0, +5 °C). | test_hc.m |
| REQ-HC-002 | Outside the table range the end value is held (no extrapolation): outdoor -25 °C gives the value at the lowest breakpoint. | test_hc.m |
| REQ-HC-003 | The curve is well-formed: breakpoints strictly increasing, flow temperature non-increasing with rising outdoor temperature. | test_hc.m |
| REQ-HC-004 | The flow temperature setpoint is limited to Tflowmin ... Tflowmax regardless of the curve values. | test_hc.m |

## Room temperature control (RM)

Mode 3 (`hcmode = 3`): cascade of the heating curve (feed-forward) and a room PI. Scenario: room setpoint 21 °C, initial room temperature 21 °C, outdoor temperature 5 °C with a daily swing of +/-4 °C (maximum at 15:00), simulated time 24 h, evaluation after the first 2 h.

| ID | Requirement | Test |
|---|---|---|
| REQ-RM-001 | With the nominal house (UAh = 190 W/K) the room temperature stays within 0.3 K of the room setpoint over the 24 h scenario. | test_room.m |
| REQ-RM-002 | With a house that loses 30 % more heat (UAh x 1.3) the room temperature stays within 0.8 K of the room setpoint. | test_room.m |
| REQ-RM-003 | In the nominal 24 h scenario the burner starts at most 20 times. | test_room.m |

## Domestic hot water (DHW)

Flow-through (instantaneous) model without storage: heat exchanger water capacity Cdhw = 4 kJ/K, mains water 15 °C, setpoint 45 °C, cold start at 20 °C.

| ID | Requirement | Test |
|---|---|---|
| REQ-DHW-001 | Below the flow threshold (2.0 L/min) the burner power is 0 W. The burner request switches on at 2.5 L/min and off at 2.0 L/min (hysteresis). | testdhw.m |
| REQ-DHW-002 | After the tap opens (8 L/min) the outlet temperature reaches 44.9 °C within 40 s. | testdhw.m |
| REQ-DHW-003 | Overshoot after the tap opens is less than 0.5 K. | testdhw.m |
| REQ-DHW-004 | When the flow increases from 8 to 10 L/min the temperature dip is at most 2.5 K without feed-forward and at most 0.5 K with feed-forward. | testdhw.m |
| REQ-DHW-005 | Burner power never exceeds 24 kW. | testdhw.m |
| REQ-DHW-006 | At low load (required power below Qmin, e.g. mains 25 °C, setpoint 35 °C, 2.5 L/min) the outlet temperature stays within +/-3.5 K of the setpoint after 40 s. The burner is switched off at setpoint + 3 K and on again at setpoint - 3 K. | testdhw.m |
| REQ-DHW-007 | Burner power is either 0 W or at least Qmin. | testdhw.m |

## 3-way diverter valve and plate heat exchanger (VL)

Plant in `isitici.slx`: one primary heat exchanger, a motorised 3-way valve (`v` = 0 heating, 1 hot water, travel time `tvalve` = 6 s, assumption) and a plate heat exchanger (`Gphe` = 900 W/K, assumption). Test inputs: valve command `vcmd` at `tvcmd`, tap 10 L/min. Heating controller in fixed-setpoint mode.

| ID | Requirement | Test |
|---|---|---|
| REQ-VL-001 | The valve moves from heating to hot water in `tvalve` (+/- 0.2 s), monotonically, and its position stays within 0 ... 1. | test_valve.m |
| REQ-VL-002 | With the valve on hot water and the tap open, the tap water temperature matches the steady-state formula `(Gphe Tf + mtap cp Tin)/(Gphe + mtap cp)` within 0.1 K. | test_valve.m |
| REQ-VL-003 | With the valve on hot water, the return temperature of the boiler equals the primary outlet temperature of the plate heat exchanger `Tpo = Tf - Gphe/(mdot cp)(Tf - Tdhw)` within 0.01 K. | test_valve.m |
| REQ-VL-004 | With the valve on hot water, the burner heat equals the heat carried away by the tap water plus the heat stored in the two nodes within 1 % (no heat to the radiators). | test_valve.m |
| REQ-VL-005 | With the valve on heating, an open tap does not heat the tap water (it falls to the mains temperature). | test_valve.m |

## Burner interface (BR)

Gas power Qgas = Qreq / etanom (etanom = 0.975), limited to Qgasmax = 24.6 kW. Heat power Qheat = eta(Tret) * Qgas with eta from a lookup over the return temperature (1.02 at 30 °C, 0.975 at 55 °C and 80 °C). Tolerance of the gas power check: 1 W.

| ID | Requirement | Test |
|---|---|---|
| REQ-BR-001 | In state Run the gas power equals Qreq / etanom, limited to Qgasmax, within 1 W (full load and low load scenario). | testburner.m |
| REQ-BR-002 | Outside state Run (Idle, PrePurge, Ignition, PostPurge, Wait, Lockout) the gas power is 0 W (at most 1 W), and the gas power never exceeds Qgasmax. | testburner.m |

## Burner sequence and protection (BS)

Stateflow chart `BurnerSequence`, sample time 0.1 s. Parameters: prepurge 5 s, flame proving 1 s, ignition safety time 3 s, at most 3 ignition attempts, postpurge 10 s, minimum off time 60 s, minimum on time 30 s, over-temperature limit Tstb = 95 °C, valid sensor range -20 ... 130 °C, fault debounce time 1 s (10 samples), at most 3 resets (`nrstmax`), the fan counts as running at 2400 rpm or more (`rpmok`, 80 % of the nominal 3000 rpm), water pressure band 0.5 ... 2.8 bar for the burner to run (stop limits `pstopmin`, `pstopmax`), release inside 0.8 ... 2.5 bar (`pstartmin`, `pstartmax`). Faults are injected by the flame signal (`tflamefail`, `tfalseflame`), the fan (`tfanfail`), the water pressure (`tpfail`, `pfail`), the hardware limiter (`tstbopen`), the pump (`tpumpfail`, used by the pump model), an offset on the flow temperature reading of the chart (`tfault` = time, `dfault` = size in K), the reset pulses (`trst`, `rstperiod`, `rstpw`) and by changing parameters for the scenario. Timing tolerance: 0.25 s (two samples).

The flame signal is simulated by a flame model: `flameok = (gas of the previous sample AND flame enable) OR false flame`. Faults are injected with `tflamefail` (the flame never lights or goes out) and `tfalseflame` (flame signal although the gas valve is closed).

The fan speed follows the fan command with a first order lag (3000 rpm, time constant 1 s, assumptions). The fault `tfanfail` sets the target speed to 0 from that time on. The speed is an input of the chart (`fanrpm`).

The water pressure is 1.5 bar (`pnom`) and changes to `pfail` at `tpfail` (0.3 bar = leak, 3.0 bar = overpressure). It is an input of the chart (`pwater`, in bar, as the driver layer delivers it). Pressure outside the allowed band is a blocking condition, not a lockout: fault output 7 while it lasts.

The contact of the hardware limiter (STB) is an input of the chart (`stb`, 1 = tripped). It is 0 until `tstbopen`, then 1.

No-flow events with the burner off are counted since power-up; from `nflowwarn` = 3 events on the fault output shows the warning 11.

The pump command depends on the user setting `chen` (CH enable, chart parameter, default 1). The pump model (`Pump` subsystem) multiplies the pump command with two health signals: a step from 1 to 0 at `tpumpfail` (pump stops for good) and the table `pumpglitch` (From Workspace `pump_glitch`, held values, no interpolation; 0 = short no-flow periods, default always 1). The product is the flow factor of the plant and, delayed by one chart sample (Unit Delay), the flow feedback `flowfb` of the chart (1 = water flows, threshold 0.5).

The flow temperature that the chart reads is the true sensor value plus an offset: 0 until `tfault`, then `dfault` (-40 K). The real water temperature is not changed; the offset simulates a sensor that reads wrong. The plausibility threshold is `dTpl` = 5 K.

| ID | Requirement | Test |
|---|---|---|
| REQ-BS-001 | A start request runs the sequence Idle, PrePurge, Ignition, Run. Pre-purge lasts 5 s and flame proving 1 s (within 0.25 s). | testseq.m |
| REQ-BS-002 | If no flame is detected, ignition is attempted at most 3 times, then the chart goes to Lockout with fault 3; gas is 0 W throughout. | testseq.m |
| REQ-BS-003 | If the flame is lost in Run, the chart goes to Lockout within 1 s with fault 4 and the gas is closed. | testseq.m |
| REQ-BS-004 | Anti-cycling: after a burn the gas valve stays closed for at least the minimum off time (60 s), even when the controller requests heat again immediately. Scenario: low load with narrow hysteresis (0.5 K) that forces fast cycling. | testseq.m |
| REQ-BS-005 | Minimum burn time: a burn lasts at least `tminon`. The scenario sets `tminon` to 100 s, longer than the natural burn time of about 45 s, so the hold is active. | testseq.m |
| REQ-BS-006 | If the flow temperature exceeds the limit Tstb for the debounce time (1 s), the chart goes to Lockout with fault 1 and the gas is closed. Scenario: Tstb lowered to 50 °C. The decision is based on the sensor reading. | testseq.m |
| REQ-BS-007 | If the flow temperature reading leaves the valid range for the debounce time (1 s), the chart goes to Lockout with fault 2 and the gas is closed. Scenario: Tsmax lowered to 40 °C. | testseq.m |
| REQ-BS-008 | A reset (rising edge of `rst`) leaves Lockout within 0.5 s. | testseq.m |
| REQ-BS-009 | A fault condition of over-temperature or sensor range that lasts less than the debounce time (1 s) does not lock the chart; a lasting one locks after the debounce time. | `cpp/tests/test_burner_sequence.cpp` (short glitch), testseq.m REQ-BS-006/007 (delay of a lasting fault) |
| REQ-BS-010 | A reset input that is already 1 when the lockout starts (stuck button) does not release the lockout; only a rising edge does. | testseq.m, `cpp/tests/test_burner_sequence.cpp` |
| REQ-BS-011 | At most 3 resets are accepted since power-up (`nrstmax`); after that the lockout is permanent. Scenario: ignition failure every time, reset pulse every 20 s. | testseq.m, `cpp/tests/test_burner_sequence.cpp` |
| REQ-BS-012 | False flame: if the flame signal is present at the end of the pre-purge (gas valve closed), the gas valve is not opened and the chart goes to Lockout with fault 5. Scenario: flame signal from the start. | testseq.m, `cpp/tests/test_burner_sequence.cpp` |
| REQ-BS-013 | Fan check before ignition: if the fan speed is below `rpmok` at the end of the pre-purge, the gas valve is not opened and the chart goes to Lockout with fault 6. Scenario: fan stopped from the start. | testseq.m, `cpp/tests/test_burner_sequence.cpp`, back-to-back `fanstop` |
| REQ-BS-014 | Fan monitoring during the burn: if the fan speed is below `rpmok` for the debounce time (1 s) in Ignition, Run or PostPurge, the chart goes to Lockout with fault 6 and the gas is closed (within 2 s of the fan stopping). A shorter dip is ignored. | testseq.m, `cpp/tests/test_burner_sequence.cpp` (incl. the short dip), back-to-back `fanrun` |
| REQ-BS-015 | A flame signal with the gas closed in Idle, PrePurge, PostPurge or Wait for the debounce time leads to Lockout with fault 5 (within 2 s). Scenario: no heat demand, flame signal from 50 s. | testseq.m, `cpp/tests/test_burner_sequence.cpp`, back-to-back `flameidle` |
| REQ-BS-016 | Water pressure below `pstopmin` from the start: the burner does not start, the chart stays in Idle, fault output 7, gas never opened. | testseq.m, `cpp/tests/test_burner_sequence.cpp`, back-to-back `presslow0` |
| REQ-BS-017 | Water pressure drops below `pstopmin` while the burner runs: the gas is closed (PostPurge) within the debounce time (1 s, accepted window 0.8 ... 1.5 s), no lockout, fault output 7. A dip shorter than the debounce time is ignored (C++ unit test). | testseq.m, `cpp/tests/test_burner_sequence.cpp`, back-to-back `presslowrun` |
| REQ-BS-018 | Water pressure rises above `pstopmax` while the burner runs: same reaction as REQ-BS-017. The burner starts again only when the pressure is back inside the start band (hysteresis, C++ unit test `PressureHysteresisAndRecovery`) and the fault output returns to 0. | testseq.m, `cpp/tests/test_burner_sequence.cpp`, back-to-back `presshighrun` |
| REQ-BS-019 | The hardware limiter (STB) trips (`stb` = 1): the chart goes to Lockout with fault 8 in the same sample (at most 0.2 s), from every state, and the gas is closed. | testseq.m, `cpp/tests/test_burner_sequence.cpp` (also in Idle), back-to-back `stbopen` |
| REQ-BS-020 | A reset does not release the lockout while the STB is still tripped. After the STB has closed, a new rising edge of the reset input releases it (C++ unit test). | testseq.m (reset while open), `cpp/tests/test_burner_sequence.cpp`, back-to-back `stbreset` |
| REQ-BS-021 | In state Run the flow temperature reads more than `dTpl` (5 K) below the return temperature for the debounce time (1 s): the chart goes to Lockout with fault 9 (at most 2 s) and the gas is closed. A difference of 3 K, other states than Run and a dip shorter than the debounce time do not trigger it (C++ unit tests). | testseq.m (offset -40 K at 100 s), `cpp/tests/test_burner_sequence.cpp`, back-to-back `tflowfault` |
| REQ-BS-022 | With CH off (`chen` = 0) the pump is off at the start. It runs with the heat request (`Qreq` > 0) and always in PrePurge, Ignition and Run. | testseq.m, `cpp/tests/test_burner_sequence.cpp`, back-to-back (pump compared in every sample) |
| REQ-BS-023 | After the gas was closed (PostPurge, with CH off) or after a lockout (independent of `chen`) the pump keeps running for at least `tpomin` (60 s), then it stops as soon as `Tflow - Tret` has been below `dTpo` (3 K) for the debounce time (1 s); the stop is latched (a later rise of the difference does not restart the overrun). A dip shorter than the debounce time is ignored. After a lockout the heat request does not extend the overrun; this rule applies after the faults 3, 4, 5, 6 and 10. Accepted 0.25 s. | testseq.m (burner stop at 35 °C and lockout by flame loss: pump off after 60.0 s), `cpp/tests/test_burner_sequence.cpp`, back-to-back `pumpoverrun`, `flameoverrun` |
| REQ-BS-024 | The pump is commanded on in PrePurge, Ignition or Run but the flow feedback shows no flow (`flowfb` < 0.5) for the debounce time (1 s): the chart goes to Lockout with fault 10 (at most 2 s after the pump stopped) and the gas is closed. A flow dip shorter than the debounce time, no flow while the pump only runs the overrun (PostPurge, Wait, Idle) and the first sample after the pump is switched on do not trigger it (C++ unit tests). | testseq.m (pump fails at 100 s), `cpp/tests/test_burner_sequence.cpp`, back-to-back `pumpfailrun` |
| REQ-BS-025 | The pump does not deliver flow from the start: the chart goes to Lockout with fault 10 during the pre-purge (states Idle, PrePurge, Lockout) and the gas valve is never opened. | testseq.m, `cpp/tests/test_burner_sequence.cpp`, back-to-back `pumpdead` |
| REQ-BS-026 | While the pump runs with the burner off (Idle, PostPurge, Wait: overrun) no flow for the debounce time (1 s) is counted as one no-flow event, once per no-flow period. It never leads to a lockout. Fewer than `nflowwarn` (3) events give no warning; a shorter dip is not counted (C++ unit tests). | testseq.m (two 2 s no-flow periods at 560 and 570 s in the overrun: no warning), `cpp/tests/test_burner_sequence.cpp` |
| REQ-BS-027 | From the `nflowwarn`-th event since power-up on, the fault output shows the warning 11 (within 2 s of the event's no-flow start) while the burner keeps working. The water pressure fault 7 has priority, a lockout shows its own code, and a reset does not clear the event count (C++ unit tests). | testseq.m (three 2 s no-flow periods at 560, 570, 580 s: warning 11 after 1.10 s), `cpp/tests/test_burner_sequence.cpp`, back-to-back `pumpoverrun` |
| REQ-BS-028 | With CH enabled (`chen` = 1, default) the pump runs in every state of `Operation` (Idle, PrePurge, Ignition, Run, PostPurge, Wait) from the second sample on, also without a heat request and after the overrun time, so the flow sensor sees circulating water. | testseq.m, `cpp/tests/test_burner_sequence.cpp`, back-to-back (all scenarios except `pumpoverrun` run with `chen` = 1) |
| REQ-BS-029 | While `Tflow - Tret` stays at or above `dTpo` the overrun ends after the maximum time `tpumpoverrun` (120 s, default of service function 3-d6 in the Bosch Condens 8300i W installation manual), accepted 0.25 s, without a fault. | testseq.m (Tflow reading +10 K from 555 s: pump off after 120.0 s), `cpp/tests/test_burner_sequence.cpp`, back-to-back `overrunmax` |
| REQ-BS-030 | After a lockout with fault 1 (over-temperature), 2 (sensor range), 8 (STB) or 9 (plausibility) the overrun always runs the full `tpumpoverrun` (120 s), also when `Tflow - Tret` is small: the temperature reading is not trusted or the heat must be carried away. | testseq.m (STB at 100 s: pump off after 120.0 s), `cpp/tests/test_burner_sequence.cpp` (faults 1, 4, 8), back-to-back `stboverrun` |

## Not covered yet

Frost protection, partly blocked circulation (reduced flow), no-flow detection during the overrun after a lockout, a time window for the no-flow event count, dry-run protection of the pump, reset counter with a time window, plausibility check of the return sensor and of small drifts, glitch injection in the Simulink model. Valve feedback, valve proving and a gas pressure switch are not planned for a domestic combi boiler (see `docs/hardware_interface.md`). See the "Known limitations" section in the README.
