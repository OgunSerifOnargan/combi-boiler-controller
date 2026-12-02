# Case studies

Six simulation studies with the complete model. Every number comes from a script in the repository; plant values are assumptions (marked in `init_params.m`).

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
| water run off per day, near / far | 16.1 / 27.4 L | 20.3 / 30.7 L | 17.2 / 27.6 L (incl. 0.5 L of demand pulses) |
| burner starts per day | 44 | 16 | 16 |

**Findings.**
- Comfort saves about 4 L of water and 40 s of waiting per day (tap near the boiler) for 11 % more gas and almost three times the burner starts. *Eco + demand* gets most of that (3.1 L, 27 s) for 2 % more gas: the preheat happens only when it is needed. The water of the demand pulses (2 s at 8 L/min before each shower, 0.5 L a day) is counted as run off; the minute between pulse and shower is not counted as waiting (the user chooses it).
- The middle chart answers the user's question "I open the tap, after how many seconds does hot water come?" with one controlled experiment (`case_dhw_wait.m`: the boiler stood idle for 3 h, the tap is opened at 6 L/min): hot water (40 °C) comes after 22 s (comfort), 36 s (eco) or 24 s (eco + demand) at the tap next to the boiler, and after 41 / 56 / 44 s in the distant bathroom. The time depends a little on the tap flow (the cold water in the pipe has to run out first: 2 L take 20 s at 6 L/min). Eco + demand helps exactly where the user gives the signal (before the showers) and nowhere else, which is why it costs so little gas. Every draw of the day:

  The waiting time of every draw of the simulated day (flows and idle times differ from draw to draw):

  | draw | near: comfort / eco / eco + demand | far: comfort / eco / eco + demand |
  |---|---|---|
  | 07:00 shower 8 L/min | 28 / 39 / 27 s | 43 / 54 / 42 s |
  | 07:30 hand wash 4 L/min, 30 s | 11 / 11 / 11 s | not hot within the draw |
  | 08:00 hand wash | 13 / 13 / 13 s | not hot within the draw |
  | 12:30 dishes 6 L/min | 22 / 33 / 33 s | 41 / 53 / 53 s |
  | 15:00 hand wash | 20 / 28 / 28 s | not hot within the draw |
  | 18:00 hand wash | 20 / 29 / 29 s | not hot within the draw |
  | 19:00 dishes | 24 / 23 / 23 s | 42 / 40 / 40 s |
  | 21:30 shower | 26 / 31 / 16 s | 40 / 46 / 31 s |

- Even in comfort mode the shower waits 26 ... 28 s at the near tap. A real comfort combi gives hot water within a few seconds; in the model the plate heat exchanger transfer `Gphe` is conservative and the 0.5 L pipe has to warm up first (see the limitations), so the absolute times are long, while the differences between the settings are the result of this study.
- The pipe dominates at a distant tap: with 2 L of pipe a short hand wash at 4 L/min never gets 40 °C within 30 s, whatever the setting. Comfort keeps only the boiler warm, not the pipe.
- A design decision found on the way: the 3-way valve rests at DHW when no heating is wanted. Before, the valve went back to CH after every draw and the pump overrun pushed the hot primary water into the radiators: the same day cost 4.78 kWh in eco and 7.21 kWh in comfort, against 4.50 and 5.03 kWh with the DHW rest position (both measured with the gains before case study 3).
- Also found: a preheat with a hot plate heat exchanger and cold primary water makes the return warmer than the flow, which the plausibility check took for a sensor fault (lockout). The check now runs only in CH mode (REQ-BS-031).

**Limits.** The loss values and the pipe are assumptions; they change the size of the differences, not their order. No hot water circulation (not used with combis), constant mains temperature, one draw profile.

<a id="cs2"></a>

### 2. Modulating pump over a whole winter day (`case_modpump.m`, `test_pump.m`, REQ-PM-005)

**Question.** What does a pump that slows down (Bosch service function 3-d1: output proportional to the heat output, or a controller on the flow-return difference) change over a real day: heat-up, comfort, gas, pump electricity, starts?

**Method.** Winter day, outdoor 0 °C. The house and all water start at 10 °C (the boiler was off for a long time); room compensation heats to 21 °C; 12 h. Strategies: full speed (`pumpmod` 0), proportional to the burner power (1), flow-return difference 10 K (2). Heat-up = until the room reaches 20.5 °C; steady operation = last 4 h. Pump power 3 W + 42 W × speed² (assumption, see case study 6); water flow = speed × 15 L/min.

![Modulating pump over a winter day](case_modpump.png)

| | full speed | proportional (3-d1) | ΔT 10 K |
|---|---|---|---|
| heat-up to 20.5 °C | 3.87 h | 3.94 h | 4.05 h |
| pump electricity during the heat-up | 174 Wh | 50 Wh | 52 Wh |
| gas in the first 4.05 h (same window for all) | 21.63 kWh | 21.50 kWh | 21.48 kWh |
| pump electricity, steady (last 4 h) | 180 Wh | 45 Wh | 39 Wh |
| gas, steady (last 4 h) | 16.54 kWh | 16.56 kWh | 16.56 kWh |
| pump electricity, whole 12 h | 540 Wh | 142 Wh (−74 %) | 129 Wh (−76 %) |
| gas, whole 12 h | 54.62 kWh | 54.55 kWh | 54.55 kWh |
| burner starts / pump starts in 12 h | 1 / 1 | 1 / 1 | 1 / 1 |

**Findings.**
- The slower pumps save about 75 % of the pump electricity with the same comfort and gas in steady operation. The heat-up takes 4 ... 11 minutes longer; the gas over the same time window is the same (−0.1 ... −0.7 %), over the whole 12 h too. (Gas is compared over equal windows: "until 20.5 °C" would give the slower heat-up a longer window and a false extra gas use.)
- With less water the same heat needs a hotter flow: the room controller raises the flow temperature from 61 to 66 ... 67 °C. In this model the return stays at 57 °C because the radiator is one lumped node (case study 6); in a real radiator the return would be colder and the boiler would condense more.
- The flow settles near 6 ... 7 L/min; the ΔT controller sits at its minimum speed (40 %, 6 L/min), so a lower minimum would save more (case study 6). During the heat-up the ΔT controller shows one small overshoot (speed 0.59 → 0.63 around minute 12) when the burner power falls and the radiators warm at the same time; it settles without oscillation.
- The heat-up is limited by what the radiators can give off at the highest flow temperature (about 73 °C, limit `Tflowmax` 75 °C), not by the burner: the burner runs at full power for a few minutes only, then 5 ... 6 kW are enough. In this cold winter case the burner never cycles and the pump runs continuously (one start each), so the speed rule has no effect on starts here; at low load it matters (case study 5).

**Correction of an earlier version.** The first version of this study ran with the heating curve at 10 °C and reported a return temperature 2.3 K lower and +0.43 % efficiency. The room ended cooler in that run: the lower flow delivered less heat, so the colder return was not a saving. That version also used power ~ speed³ for the pump.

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

**Trade-off of the adopted gains:** no plant is too slow any more, but the worst overshoot grows from 0.78 to 1.30 K (on a plant with several parameters near the ±30 % corners). The adopted set was chosen for the most plants within every limit; a product team might weigh overshoot higher.

Hot water with the optimised gains (the adopted hot water gains 1270 / 230 are practically the optimised ones): time limit missed on 0 plants (present gains: 4), flow-step dip limit missed on 3 (present: 7), overshoot limit on 5 in both. No fault on any plant. **Finding:** no fixed gain set meets every limit on all 24 plants; the remaining misses are corner combinations (several parameters near ±30 % at once, e.g. a small heat exchanger with a slow sensor). A product would need adaptive or scheduled gains for such spreads, or tighter tolerances; this is listed under the limitations.

<a id="cs5"></a>

### 5. Burner starts against comfort at low load (`case_cycling.m`)

**Question.** Every burner start wears the ignition electrode, the gas valve and the fan, stresses the heat exchanger thermally and causes a short emission peak. At low load (spring, autumn) the house needs less than the minimum burner power, so the burner must cycle. Which setting reduces the starts, and what does it cost?

**Method.** Heating curve, outdoor 14 °C, house loss about 1.3 kW against `Qmin` = 2.4 kW; 8 h simulated, the last 6 h evaluated and scaled to a day (one start in the window counts as 4 per day, so differences of 4 are within one start). One setting changed at a time, then a combination. Durability as "years until 250 000 ignition cycles at 200 such days per year"; both numbers are assumptions for illustration, real ratings come from the component supplier.

![Burner starts at low load](case_cycling.png)

| setting | starts per day | flow swing | room | gas per day | years to 250 000 starts |
|---|---|---|---|---|---|
| baseline (anti-cycling 60 s, ±3 K, Qmin 2.4 kW) | 116 | 6.2 K | 20.5 ... 20.8 °C | 31.2 kWh | 10.8 |
| anti-cycling 180 s or 300 s | 116 | 6.2 K | same | 31.2 kWh | 10.8 |
| burner hysteresis ±5 K | 60 | 10.1 K | 20.6 ... 20.9 °C | 31.7 kWh | 20.8 |
| Qmin 1.2 kW (turndown 1:20) | 0 | 0.0 K | 20.5 ... 20.8 °C | 31.3 kWh | no cycling |
| modulating pump (with the low-load rule) | 112 | 6.2 K | 20.5 ... 20.8 °C | 31.2 kWh | 11.2 |
| modulating pump, first version (no low-load rule) | 416 | 6.2 K | 20.1 ... 20.2 °C | 28.1 kWh | 3.0 |
| heating curve 5 K lower | 112 | 6.1 K | 19.0 ... 19.3 °C | 22.5 kWh | 11.2 |
| 180 s + Qmin 1.2 kW + modulating pump | 0 | 0.1 K | 20.4 ... 20.7 °C | 30.9 kWh | no cycling |

**Findings.**
- The anti-cycling time does nothing here: each off period already lasts about 6 minutes, longer than even 300 s. It only helps when the off times are short (narrow hysteresis, small water volume).
- A wider hysteresis halves the starts but widens the flow temperature swing from 6 to 10 K; the heavy house hides that (the room range hardly changes).
- The real lever is the burner turndown: with 1:20 the burner modulates down to the load and does not cycle at all.
- The first version of the modulating pump made cycling much worse (416 starts, 3 years to the assumed ignition rating): the burner at minimum power gives more heat than the house needs, and at minimum flow the small water volume in the boiler reached the switch-off temperature within seconds. Its lower gas (28.1 kWh) only came from a cooler room. **Fix (REQ-PM-006):** while the burner runs at minimum power the pump runs at full speed, so the radiators take the surplus and the burn lasts longer. Result: 112 starts, the same as at constant full speed (116; one start in the evaluated 6 h counts as 4 per day, so the difference is within one start), with the same comfort and gas. The pump still slows down when the burner modulates and when it is off (case study 6).
- Hot water comfort mode is the other big source of starts (case study 1: 44 against 16 per day).

<a id="cs6"></a>

### 6. Pump energy: which speed rule? (`case_pump.m`)

**Question.** The circulation pump runs most of the year. How much of its electricity can a speed rule save without losing comfort, gas efficiency or burner life? **Rules** (`pumpmod`, in the control software block `PumpSpeed`):
- 0: full speed whenever the pump runs;
- 1: speed proportional to the burner power (Bosch 3-d1);
- 2: a PI controller sets the speed so that the flow-return difference approaches a target `dTpump` (slower when the difference is small);
- rules 1 and 2 run at full speed while the burner is at its minimum power (case study 5).

**Method.** Room compensation holds the room at 21 °C in every run, so every number is compared at equal comfort (with the heating curve alone a lower flow only makes the house colder, which looks like a gas saving but is not). Spring (outdoor 14 °C, the load is below the minimum burner power) and winter (0 °C, the burner modulates); 10 h simulated, the last 6 h scaled to a day; pump power = 3 W + 42 W × speed² (assumption: 45 W at full speed and about 3 W at the lowest speed, like the catalogue range of high-efficiency circulators; the ideal affinity law would give speed³, but motor and electronics losses grow at low speed, so the square is a conservative choice; an earlier version with speed³ showed −94 %).

![Pump speed rule](case_pump.png)

| rule | pump, spring | pump, winter | gas against full speed | burner starts, spring |
|---|---|---|---|---|
| full speed | 1080 Wh/day | 1080 Wh/day | | 120 |
| proportional to power | 668 | 272 | +0.3 / +0.2 % | 116 |
| ΔT 5 K | 695 | 659 | +0.5 / +0.1 % | 112 |
| ΔT 10 K | 680 | 233 | +1.2 / +0.2 % | 116 |
| ΔT 15 K | 673 | 233 | +0.8 / +0.2 % | 116 |
| **ΔT 10 K, minimum speed 30 %** | **644** | **219** | +0.3 / +0.2 % | 112 |

**Findings.**
- In winter every modulating rule except ΔT 5 K cuts the pump electricity by 75 ... 80 % (1080 → 219 ... 272 Wh/day). Over a heating season of 200 days (assumption) that is about 90 kWh if every day were like the spring day and about 170 kWh if every day were like the winter day. In spring the saving is about 40 %: while the burner is on it runs at minimum power, so the low-load rule keeps the pump at full speed. The size of the saving depends mostly on the pump power model (with the ideal speed³ law it would be 94 %); the order of the rules does not.
- ΔT 5 K is too small a target in winter: the difference is reached only at high flow. Targets of 10 ... 15 K give the same result: the speed then sits at its minimum, which becomes the real limit (30 % instead of 40 % saves a further 14 ... 36 Wh/day). How low it may go depends on the flow switch and on the radiators that must still get water; 30 % is an assumption.
- Comfort and burner starts are unchanged (112 ... 120 starts: one start in the evaluated 6 h counts as 4 per day). Gas changes by at most +1.2 % (spring, ΔT 10 K, about 0.4 kWh/day), of the same order as the electricity saved; the starts in that window differ by one or two, which changes the gas a little, so a part of this is the evaluation window and not the rule.
- **The return temperature does not change** (57.1 °C in winter for every rule), so there is no extra condensing gain. This is a limit of the model, not a physical result: the radiator is one lumped node and the return equals its temperature, which is set by the heat the radiator must give off. In a real radiator the water cools along the way, and at lower flow it leaves colder. A radiator model with several segments (like the pipe to the tap) would show this; it is listed as further work.
- Recommended setting: ΔT 10 K with the lowest minimum speed the hydraulics allow. The model default stays at full speed (`pumpmod` = 0) so that all other tests keep their reference; in a product the speed rule is an installer setting.
