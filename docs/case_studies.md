# Case studies

Five simulation studies with the complete model. Every number comes from a script in the repository; plant values are assumptions (marked in `init_params.m`).

[← back to the README](../README.md)



<a id="cs1"></a>

### 1. Hot water comfort versus energy (`case_dhw_comfort.m`)

**Question.** Bosch combis have an eco button (Condens 5000 W installation manual 6 720 644 143, section 8.9): in *comfort* mode "the appliance is held constantly at the set temperature ... hot water is available almost instantaneously at the tap ... the appliance will switch on at intervals, even if no hot water is being drawn"; in *eco* mode "the water is not heated up until a hot water tap is turned on"; with a *demand signal*, "briefly turning a hot water tap on and then off signals demand ... The demand signal enables gas and water savings." What do the three settings cost and what do they give?

**Method.** One summer day (heating off, outdoor 20 °C), eight draws (two showers of 5 min at 8 L/min, dishes, hand washing; inspired by the idea of the EU tapping cycles, not a standard cycle). The model has standby losses of the primary and the plate heat exchanger (about 12 + 25 W at 45 °C) and a pipe to the tap with 5 segments (water transport, wall heat capacity, heat loss), simulated for a tap next to the boiler (0.5 L, about 4 m of 15 mm copper) and a distant bathroom (2 L, about 15 m). In eco + demand mode the user opens the tap for 2 s one minute before each shower. KPIs: time until 40 °C at the tap, water run off until then, gas per day, burner starts.

![Case study comfort / eco](case_dhw_comfort.png)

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

<a id="cs2"></a>

### 2. Modulating pump (`test_pump.m`, REQ-PM-005)

**Question.** What does Bosch service function 3-d1 (pump output proportional to the heat output) bring at part load? **Method.** Heating curve, outdoor 10 °C, 2 h, full speed against modulating (minimum 40 %). **Result.** Return temperature 2.3 K lower (39.2 instead of 41.5 °C), burner efficiency +0.43 % (more condensation), pump electrical energy 93 % lower (assumption: power ~ speed³). The room ends about 0.2 K cooler, so gas is not compared directly.

<a id="cs3"></a>

### 3. Retuning the PI controllers (`case_tuning.m`, `case_tuning_adopted.m`)

**Question.** The gains of the heating and the hot water PI were chosen by hand early in the project; the plant has grown since (standby losses, TRVs, modulating pump, return NTC, plate heat exchanger in series with the primary heat exchanger). How much better can the same controllers do?

**Method.** Simulation-based optimisation (Nelder-Mead on log Kp, log Ki): the cost is the sum of the ITAE of each scenario, normalised by the present gains, plus a penalty of 10 for every violated requirement. Heating: cold start 20 → 60 °C, setpoint step 50 → 65 °C, low load at 35 °C. Hot water: winter tap 8 → 10 L/min, summer cold start. The room PI is not retuned (0.16 K against 0.3 K; every evaluation would be a 24 h run). The optimiser result is adopted only after the robustness check of case study 4.

![PI retuning](case_tuning.png)

| | present | optimiser | **adopted** | limit |
|---|---|---|---|---|
| CH gains Kp / Ki | 3000 / 6.0 | 4753 / 13.3 | **3400 / 7.3** | |
| CH cold start: settling | 367 s | 266 s | **349 s** | 400 s |
| CH setpoint step: settling / overshoot | 148 s / 0.16 K | 87 s / 0.50 K | **133 s / 0.16 K** | 200 s / 0.5 K |
| DHW gains Kp / Ki | 600 / 60 | 1273 / 232 | **1270 / 230** | |
| DHW winter: time to 44.9 °C / overshoot / dip | 33.5 s / 0.49 K / 1.78 K | 23.7 s / 0.61 K / 1.63 K | **24.1 s / 0.58 K / 1.63 K** | 40 s / 1.0 K / 2.0 K |
| DHW summer cold start: overshoot | 3.0 K, sustained on/off oscillation 37 ... 48 °C | 2.0 K, settles | **2.0 K, settles** | |

**Findings.** The hot water loop gains the most: with the old gains a summer cold start never settled (the burner hysteresis cycled the tap water between 37 and 48 °C, bottom right in the figure); the new gains settle in about one minute and reach 44.9 °C 9 s earlier in winter. For the heating loop the optimiser was too aggressive for an uncertain plant (case study 4), so a compromise a quarter of the way (in log scale) was adopted: settling 5 % and 10 % faster with the old overshoot.

<a id="cs4"></a>

### 4. Robustness against plant uncertainty (`case_robustness.m`, `case_robustness_chscan.m`)

**Question.** Do the requirements still hold when the plant differs from the model? **Method.** Seven parameters at once within ±30 % (Latin hypercube, 24 plants, fixed seed): heat exchanger and radiator capacity, water flow, radiator coefficient, house loss, plate heat exchanger transfer, sensor lag. On every plant: heating cold start and setpoint step, hot water tap with flow step. Then the heating gains are scanned between the present and the optimised set.

| heating gains (Kp / Ki) | plants meeting every heating limit | settling limit missed | overshoot ≥ 0.5 K (worst) |
|---|---|---|---|
| present (3000 / 6.0) | 15 / 24 | 6 | 4 (0.78 K) |
| **adopted (3400 / 7.3)** | **18 / 24** | **0** | 6 (1.30 K) |
| half way (3776 / 8.9) | 17 / 24 | 0 | 7 (1.78 K) |
| optimiser (4753 / 13.3) | 15 / 24 | 0 | 9 (2.56 K) |

![Robustness](case_robustness.png)

Hot water with the optimised gains: time limit missed on 0 plants (present gains: 4), flow-step dip limit missed on 3 (present: 7), overshoot limit on 5 in both. No fault on any plant. **Finding:** no fixed gain set meets every limit on all 24 plants; the remaining misses are corner combinations (several parameters near ±30 % at once, e.g. a small heat exchanger with a slow sensor). A product would need adaptive or scheduled gains for such spreads, or tighter tolerances; this is listed under the limitations.

<a id="cs5"></a>

### 5. Burner starts against comfort at low load (`case_cycling.m`)

**Question.** Every burner start wears the ignition electrode, the gas valve and the fan, stresses the heat exchanger thermally and causes a short emission peak. At low load (spring, autumn) the house needs less than the minimum burner power, so the burner must cycle. Which setting reduces the starts, and what does it cost?

**Method.** Heating curve, outdoor 14 °C, house loss about 1.3 kW against `Qmin` = 2.4 kW; 8 h simulated, the last 6 h evaluated and scaled to a day. One setting changed at a time, then a combination. Durability as "years until 250 000 ignition cycles at 200 such days per year"; both numbers are assumptions for illustration, real ratings come from the component supplier.

![Burner starts at low load](case_cycling.png)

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
