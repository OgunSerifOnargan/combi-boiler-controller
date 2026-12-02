#!/usr/bin/env python3
"""Writes docs/subsystems/*.md: one page per Simulink subsystem in a fixed format
(title, purpose, diagram, description, inputs/outputs, parameters, verification, limitations).

Ports and parameter names come from a dump of the model (tools/subsystem_ports.txt, written by
tools/dump_subsystems.m); parameter values and comments are read from model/init_params.m.
The descriptions below are written by hand."""
import pathlib
import re

ROOT = pathlib.Path(__file__).resolve().parent.parent
OUT = ROOT / "docs" / "subsystems"

# ---------------------------------------------------------------- parameters from init_params.m
PARAMS = {}
for line in (ROOT / "model" / "init_params.m").read_text().splitlines():
    m = re.match(r"^\s*([A-Za-z]\w*)\s*=\s*(.+?);\s*%\s*(.*)$", line)
    if m and m.group(1) not in PARAMS:
        val = m.group(2).strip()
        if len(val) > 34:
            val = val[:31] + "..."
        PARAMS[m.group(1)] = (val, m.group(3).strip())

# ---------------------------------------------------------------- ports and parameters from the model dump
DUMP = {}
cur = None
for line in (ROOT / "tools" / "subsystem_ports.txt").read_text().splitlines():
    if line.startswith("### "):
        cur = line[4:].split(" | ")[0].strip()
        DUMP[cur] = {"in": [], "out": [], "params": []}
    elif cur and line.startswith("IN: "):
        DUMP[cur]["in"] = [x.strip() for x in line[4:].split(",") if x.strip()]
    elif cur and line.startswith("OUT: "):
        DUMP[cur]["out"] = [x.strip() for x in line[5:].split(",") if x.strip()]
    elif cur and line.startswith("BLOCKS: "):
        blk = re.findall(r"([\w ]+)\((Inport|Outport)\)", line[8:])
        if not DUMP[cur]["in"]:
            DUMP[cur]["in"] = [n.strip() for n, t in blk if t == "Inport"]
        if not DUMP[cur]["out"]:
            DUMP[cur]["out"] = [n.strip() for n, t in blk if t == "Outport"]
    elif cur and line.startswith("PARAMS: "):
        DUMP[cur]["params"] = [x.strip() for x in line[8:].split(",") if x.strip()]

# ---------------------------------------------------------------- signal meanings (name -> unit, meaning)
SIG = {
    "Qreq": ("W", "power request"), "Qout": ("W", "burner power command of the burner sequence"),
    "Qheat": ("W", "heat into the water"), "Qgas": ("W", "gas power (fuel input)"),
    "Tflow": ("°C", "flow temperature reading (safety NTC, with injected fault offset)"),
    "Tret": ("°C", "return temperature"), "Tretmeas": ("°C", "return temperature reading (return NTC)"),
    "Tsens": ("°C", "temperature reading of the sensor"), "Tmeas": ("°C", "true water temperature at the sensor"),
    "Tf": ("°C", "temperature of the primary heat exchanger (boiler flow)"), "Tr": ("°C", "radiator water temperature"),
    "Tpo": ("°C", "primary water leaving the plate heat exchanger"), "Tdhw": ("°C", "hot water temperature (plate heat exchanger)"),
    "Ttap": ("°C", "water temperature at the tap"), "Troom": ("°C", "room temperature"), "Toutdoor": ("°C", "outdoor temperature"),
    "Tset": ("°C", "flow temperature setpoint"), "tsetch": ("°C", "heating setpoint from the user panel"),
    "Tdhwset": ("°C", "hot water setpoint from the user panel"), "Tdhwset ": ("°C", "hot water setpoint"),
    "Tmean": ("°C", "mean radiator temperature"), "Tin1": ("°C", "water entering the pipe (hot water outlet)"),
    "T": ("°C", "segment temperatures of the pipe (state vector)"),
    "ftap": ("L/min", "tap flow"), "flowfb": ("0/1", "flow feedback (flow switch), one sample delayed"),
    "flowfrac": ("0 ... 1", "water flow as a fraction of the full flow"),
    "pump": ("0/1 or 0 ... 1", "pump command / pump flow fraction"), "pump_cmd": ("0 ... 1", "pump speed command"),
    "pumpspd": ("0 ... 1", "pump speed (fraction of the full flow)"), "pumpreq": ("0/1", "pump request of the mode manager"),
    "vcmd": ("0 ... 1", "3-way valve command (0 heating, 1 hot water)"), "v": ("0 ... 1", "3-way valve position (0 heating, 1 hot water)"),
    "one_minus_v": ("0 ... 1", "share of the primary flow that goes to the heating circuit"),
    "opening": ("0 ... 1", "TRV opening"), "trv": ("0 ... 1", "TRV opening (0 closed, 1 open)"),
    "dT": ("K", "flow minus radiator temperature / derivative of the pipe segments"),
    "Qch": ("W", "heat carried to the heating circuit"), "Qrad": ("W", "heat given off by the radiators to the room"),
    "Qphe": ("W", "heat through the plate heat exchanger"), "Qdhw": ("W", "power request of the hot water controller"),
    "Qch ": ("W", "power request of the heating controller"),
    "fan": ("0/1", "fan command"), "fanrpm": ("rpm", "fan speed"), "gas": ("0/1", "gas valve command"),
    "ignitor": ("0/1", "ignitor command"), "flame": ("0/1", "flame signal"), "flameok": ("0/1", "flame signal"),
    "fault": ("code", "fault code (0 none, 1 ... 11)"), "stateid": ("code", "burner sequence state (0 Idle ... 6 Lockout)"),
    "rst": ("0/1", "reset button"), "pwater": ("bar", "water pressure"), "stb": ("0/1", "safety limiter (STB) open"),
    "dhwmode": ("0/1", "hot water mode active (also preheat)"), "mode": ("code", "mode (0 Standby, 1 CH, 2 DHW, 3 Frost, 4 AntiSeize, 5 Preheat)"),
    "chen": ("0/1", "heating enabled on the panel"), "dhwen": ("0/1", "hot water enabled on the panel"),
    "chdem": ("0/1", "heating demand"), "dhwcomfort": ("0/1/2", "hot water setting (0 comfort, 1 eco, 2 eco + demand)"),
    "Tout": ("°C", "water leaving the pipe at the tap"),
}

# ---------------------------------------------------------------- pages (written by hand)
P = {}


def page(key, path, title, purpose, img, desc, req="", cpp="", limits="", code=None):
    P[key] = dict(path=path, title=title, purpose=purpose, img=img, desc=desc, req=req, cpp=cpp, limits=limits, code=code)


CS = "boiler_system/Control Software"
PM = "boiler_system/Plant Model"

page("setpoint_generator", f"{CS}/Setpoint Generator", "Setpoint Generator",
     "Chooses the flow temperature setpoint by one of three methods (installer setting `hcmode`).",
     "setpoint_generator.png",
     """- **hcmode 1, fixed setpoint:** the setpoint from the user panel (`tsetch`) is used directly.
- **hcmode 2, weather compensation:** a heating curve (1-D lookup table `hcx` → `hcy`) turns the outdoor temperature into a flow setpoint: colder outside, hotter flow.
- **hcmode 3, room compensation:** the heating curve plus a room PI controller (`Kpr`, `Kir`) that corrects the flow setpoint by the room error (`Troomset − Troom`); the PI runs at `Tsr` and has tracking anti-windup against the setpoint limits.
- The result is limited to `Tflowmin` ... `Tflowmax` (30 ... 75 °C).

Design choice: the room PI only shifts the curve instead of replacing it, so the curve gives a good first guess and the room loop only removes the remaining error (a slow loop: the house has a time constant of about 3 h).""",
     req="REQ-HC-001 ... 004 (`test_hc.m`), REQ-RM-001 ... 003 (`test_room.m`), REQ-CH-005 (`test_ch_step.m`)",
     cpp="`boiler::SetpointGenerator` (`cpp/include/controllers.hpp`), back-to-back scenarios `curve`, `room`",
     limits="No user shift of the heating curve. The room PI is slow on purpose; a cold house takes hours to reach the setpoint.")

page("controller", "Controller", "Controller (heating PI, `Controller.slx`)",
     "Turns the flow temperature error into a burner power request for heating.",
     "controller.png",
     """Referenced model (`Controller.slx`, Model Reference block `Control Software/Controller`), so it can be tested and generated on its own.
- PI controller (`Kpch`, `Kich`) on `Tset − Tsens` with tracking anti-windup (`Ktch`) against the power limits.
- Output limited to `Qmin` ... `Qmax`; the burner cannot run below `Qmin` (turndown 1:10).
- Relay with hysteresis (`Honch`, `Hoffch` = ±3 K): the request switches off when the flow is 3 K above the setpoint and on again 3 K below. This is the burner on/off logic at low load, when the house needs less than `Qmin`.
- Zero-order hold at `Tsch` = 0.1 s (the control software sample time).

The gains were retuned in [case study 3](../case_studies.md#cs3) and checked on 24 virtual boilers in [case study 4](../case_studies.md#cs4).""",
     req="REQ-CH-001 ... 008 (`test_ch_basic.m`, `test_ch_step.m`, `test_ch_low.m`)",
     cpp="`boiler::ChController` (`cpp/include/controllers.hpp`)",
     limits="Fixed gains; on the ±30 % plant corners the overshoot can exceed 0.5 K ([case study 4](../case_studies.md#cs4)).")

page("dhw_controller", f"{CS}/DHWController", "DHWController (hot water)",
     "Computes the burner power for instantaneous hot water at the tap.",
     "dhw_controller.png",
     """- **Feed-forward:** the power the tap water needs, `cpw · ftap/60 · (Tdhwset − Tin)`, so the burner reacts at once to a tap opening or a flow change (`ffon` switches it on).
- **PI** (`Kpdhw`, `Kidhw`, anti-windup `Ktdhw`) on `Tdhwset − Tdhw` removes the remaining error.
- **Flow relay** (`flowon` 2.5 / `flowoff` 2.0 L/min): the controller only requests power while water is drawn.
- **Temperature relay** (`Hon`, `Hoff` = ±3 K): at a very small draw the minimum power is too much, so the burner switches on and off.
- Output limited to `Qmindhw` ... `Qmaxdhw`. Atomic subsystem at `Tsch` (a continuous relay here made the variable-step solver stall).""",
     req="REQ-DHW-001 ... 010 (`test_dhw.m`)",
     cpp="`boiler::DhwController` (`cpp/include/controllers.hpp`)",
     limits="The mains temperature `Tin` is a parameter (no inlet sensor). Tuned for 8 L/min.")

page("ch_demand", f"{CS}/CHDemand", "CHDemand (heating demand)",
     "Decides whether the house wants heat at all, depending on the setpoint method.",
     "ch_demand.png",
     """- **hcmode 1:** always 1 (fixed setpoint: the pump and the heating run whenever heating is enabled).
- **hcmode 2, summer switch:** relay on the outdoor temperature: demand off at `Tsumoff` = 20 °C, on again at `Tsumon` = 18 °C.
- **hcmode 3, room thermostat:** relay on the room temperature: off at `Troomset + dTthoff` (+1.0 K), on at `Troomset + dTthon` (+0.5 K), like the contact of a room thermostat.

The mode manager combines this with the panel switch: heating is active when `chen` AND `chdem`.""",
     req="REQ-MM-006, REQ-MM-007 (`test_mode.m`)",
     cpp="`boiler::ChDemand` (`cpp/include/controllers.hpp`)",
     limits="Thresholds are assumptions.")

page("mode_manager", f"{CS}/ModeManager", "ModeManager (Stateflow chart)",
     "The application layer: decides what the boiler does (heat the house, make hot water, protect).",
     "chart_modemanager.png",
     """States: **0 Standby**, **1 CH** (heating), **2 DHW** (hot water, priority from every state), **3 Frost** (flow reading ≤ `Tfron` 5 °C: pump on, burner at `Qmin` until `Tfroff` 15 °C), **4 AntiSeize** (after 24 h without a pump run: pump for `tasrun` 20 s and the 3-way valve moved), **5 Preheat** (comfort / eco + demand: keeps the plate heat exchanger between `Tkeepon` 40 and `Tkeepoff` 45 °C).

Outputs: the power request (`Qch`, `Qdhw`, `Qmin` or 0), the 3-way valve command (rests at the hot water side in Standby, so the heat stays in the boiler), the pump request (`pumpctl`: continuous or only with demand) and `dhwmode` (the burner sequence skips the anti-cycling times for hot water).

A design view of the chart: [mode_manager.svg](../mode_manager.svg). Discrete at `Tsch`, executed at initialisation.""",
     req="REQ-MM-001 ... 012 (`test_mode.m`)",
     cpp="`boiler::ModeManager` (`cpp/include/mode_manager.hpp`, `cpp/src/mode_manager.cpp`), back-to-back against the whole control software",
     limits="Frost protection uses the flow reading only. Anti-seizing counts the idle time in Standby only.")

page("burner_sequence", f"{CS}/BurnerSequence", "BurnerSequence (Stateflow chart)",
     "The safety layer: may the burner run? Start sequence, flame supervision, protection, lockout.",
     "chart_burnersequence.png",
     """States: **0 Idle**, **1 PrePurge** (fan, gas closed, `tprepurge`), **2 Ignition** (gas and ignitor, flame must be proven within `tignsafety`, up to `nmax` attempts), **3 Run**, **4 PostPurge**, **5 Wait** (anti-cycling `tminoff`), **6 Lockout** (outside the superstate `Operation`: only a reset leaves it).

Protection, checked first in every sample, each debounced by `ndeb` samples (1 s): over-temperature (1), sensor range (2), ignition failure (3), flame loss (4), false flame (5), fan (6), water pressure (7, clears itself), STB (8, immediate), plausibility `Tflow < Tret − dTpl` in CH mode (9), no circulation (10), and warning 11 (no flow during the overrun). Resets only on a rising edge, at most `nrstmax` = 3. Pump: `pumpreq` OR power request OR overrun (60 ... 120 s, ends early when `Tflow − Tret < dTpo`).

A design view of the chart: [burner_sequence.svg](../burner_sequence.svg).""",
     req="REQ-BS-001 ... 031 (`test_burner_sequence.m`, fault injection)",
     cpp="`boiler::BurnerSequence` (`cpp/include/burner_sequence.hpp`), back-to-back 24 scenarios, fuzz test of the safety rules",
     limits="Protection works on sensor readings with their lag; plausibility only catches errors ≥ 5 K; see [limitations](../limitations.md).")

page("pump_speed", f"{CS}/PumpSpeed", "PumpSpeed (MATLAB Function)",
     "Sets the pump speed (flow) from the pump command of the burner sequence.",
     None,
     """- `pumpmod` 0: full speed when the pump runs.
- `pumpmod` 1 (Bosch 3-d1): CH mode, speed proportional to the burner power (`pmin` at `Qmin`, 1 at `Qmax`).
- `pumpmod` 2: CH mode, a PI controller (`Kppump`, `Kipump`) holds the flow-return difference near `dTpump`.
- Modes 1 and 2: full speed while the burner is at its minimum power (fewer burner starts, [case study 5](../case_studies.md#cs5)); full speed in hot water mode.
- The PI state tracks the speed set by any other rule (bumpless). Discrete at `Tsch`.

Results: [case studies 2 and 6](../case_studies.md#cs2).""",
     req="REQ-PM-001 ... 007 (`test_pump.m`)",
     cpp="`boiler::PumpSpeed` (`cpp/include/controllers.hpp`), back-to-back scenarios `pumpmod`, `pumpdt`",
     limits="Flow is assumed proportional to the speed (no hydraulic pressure model).",
     code="PumpSpeed.m")

page("burner", f"{PM}/Burner", "Burner",
     "Turns the power request into gas power and heat into the water.",
     "burner.png",
     """- Gas power `Qgas = Qreq / etanom`, limited to `Qgasmax` (24.6 kW, datasheet value of a 24 kW condensing boiler).
- Heat into the water `Qheat = Qgas · η(Tret)`: the efficiency comes from a lookup table on the return temperature (`etax`, `etay`): 0.975 above the dew point (about 55 °C), rising to 1.02 at 30 °C (condensing, related to the lower heating value).""",
     req="REQ-BR-001, REQ-BR-002 (`test_burner.m`)", cpp="`boiler::gasPower`, `boiler::heatPower` (`cpp/include/burner.hpp`)",
     limits="Efficiency between the datasheet points is an assumption; no burner dynamics.")

page("fan", f"{PM}/Fan", "Fan",
     "Speed of the combustion fan as the burner sequence sees it.",
     "fan.png",
     """First-order response (`tauf` = 1 s) to the fan command, scaled to `rpmnom` (3000 rpm); a Step block `fanhealth` stops the fan at `tfanfail` to test fault 6 (`rpmok` = 2400 rpm).""",
     req="REQ-BS fan fault (`test_burner_sequence.m`)", cpp="fan speed control in the signal layer (`FanControl`, `cpp/include/signal_layer.hpp`)",
     limits="Stuck fan only; no tach quantisation.")

page("flame", f"{PM}/flame", "Flame",
     "Flame signal for the burner sequence, with fault injection.",
     "flame.png",
     """`flame = (gas of the previous sample AND flameenable) OR falseflame`. The one-sample delay means the chart has to prove the flame like a real controller (and avoids an algebraic loop). Step blocks: `flameenable` goes to 0 at `tflamefail` (no flame / flame loss), `falseflame` goes to 1 at `tfalseflame` (flame signal with the gas closed).""",
     req="REQ-BS ignition, flame loss and false flame (`test_burner_sequence.m`)", cpp="input `flameok` of `boiler::BurnerSequence`",
     limits="Ideal flame sensor, no ignition delay.")

page("pump", f"{PM}/pump", "pump (circulation pump and flow switch)",
     "Water flow of the pump and the flow feedback.",
     "pump.png",
     """`flowfrac = pump_cmd · pump_health · pump_glitch`: the speed command times a Step block `pump_health` (pump dies at `tpumpfail`) and a From Workspace table `pumpglitch` (short stops). `flowfb` is the sign of the same product through a Unit Delay (`Tsch`): a flow switch that only says "water flows", one sample late (avoids an algebraic loop and matches the C++ code).""",
     req="REQ-BS-024 ... 027 (circulation, `test_burner_sequence.m`), REQ-PM-004", cpp="input `flowfb` of `boiler::BurnerSequence`",
     limits="Only a fully stopped pump is modelled; no partly blocked circuit, no air.")

page("primary_hx", f"{PM}/Plant/PrimaryHX", "PrimaryHX (primary heat exchanger)",
     "Temperature of the boiler water (the flow temperature).",
     "plant_primaryhx.png",
     """One thermal node: `Chx · dTf/dt = Qheat − Qch − Qphe − UAhx · (Tf − Tboiler)`. Heat comes from the burner and goes to the heating circuit, to the plate heat exchanger and as standby loss to the casing (`UAhx` = 1 W/K, `Tboiler` = 20 °C). `Chx` = 10 kJ/K (water and metal).""",
     req="REQ-CH (`test_ch_*.m`), REQ-VL (`test_valve.m`)", limits="One node: no separate metal mass, so the residual heat after a burn is not modelled.")

page("heating_circuit", f"{PM}/Plant/HeatingCircuit", "HeatingCircuit (radiators)",
     "The radiators: heat from the boiler water to the room, return temperature of the circuit.",
     "plant_heatingcircuit.png",
     """- Radiator water node: `Crad · dTr/dt = Qch − Qrad`.
- Heat to the room: `Qrad = Krad · (Tmean − Troom)^nrad` with the radiator exponent `nrad` = 1.3 (sized for 4 kW at 58 °C mean).
- [RadiatorFlow](radiatorflow.md) gives the heat carried in (`Qch`) and the mean temperature, [TRV](trv.md) the valve opening.
- Bypass: the return of the circuit is `Tr + (1 − opening) · (Tf − Tr)`: when the TRVs close, the water goes back unused.""",
     req="REQ-TRV-001 ... 004 (`test_trv.m`), REQ-RM (`test_room.m`)",
     limits="One lumped radiator node: the return equals the radiator temperature, so a lower flow does not lower the return at equal comfort ([case study 6](../case_studies.md#cs6)). Single zone, no hydraulic balancing.")

page("radiatorflow", f"{PM}/Plant/HeatingCircuit/RadiatorFlow", "RadiatorFlow",
     "Heat carried by the water into the radiators and their mean temperature.",
     "plant_radiatorflow.png",
     """`phi = pump · (1 − v) · opening` (pump speed, share of the flow that goes to heating, TRV opening); `Qch = phi · mdot · cpw · (Tf − Tr)`; `Tmean = Tr + 0.5 · phi · (Tf − Tr)`.""",
     req="REQ-TRV (`test_trv.m`)", limits="Flow proportional to the pump speed and the valve position (no pressure model).")

page("trv", f"{PM}/Plant/HeatingCircuit/TRV", "TRV (thermostatic radiator valves)",
     "All radiator valves of the house as one proportional valve.",
     "plant_trv.png",
     """`opening = clamp((Ttrvset − Troom) / xptrv, trvmin, 1)`: fully open 2 K (`xptrv`) below the TRV setting, closed at the setting. Default `Ttrvset` = 100 °C, i.e. no TRVs.""",
     req="REQ-TRV-001 ... 004 (`test_trv.m`)", limits="One lumped valve for the whole house.")

page("plate_hx", f"{PM}/Plant/PlateHX", "PlateHX (plate heat exchanger, hot water)",
     "Heats the tap water from the primary water.",
     "plant_platehx.png",
     """- Heat through the plate heat exchanger: `Gphe · (Tf − Tdhw)`, scaled with the pump flow and the valve position (only primary water that goes to the hot water side transfers heat).
- Hot water node: `Cdhw · dTdhw/dt = Qphe − Qtap − UAphe · (Tdhw − Tboiler)` with the tap load `Qtap = cpw · ftap/60 · (Tdhw − Tin)` and a standby loss (`UAphe` = 0.5 W/K).
- `Tpo`: primary water leaving the plate heat exchanger, goes to [ReturnMix](returnmix.md).""",
     req="REQ-VL-001 ... 005 (`test_valve.m`), REQ-DHW (`test_dhw.m`)",
     limits="Single node, constant `Gphe` = 900 W/K (conservative, so hot water comes somewhat slower than in a real combi).")

page("returnmix", f"{PM}/Plant/ReturnMix", "ReturnMix",
     "Return temperature to the boiler, mixed from the two branches of the 3-way valve.",
     "plant_returnmix.png",
     """`Tret = Tr + v · (Tpo − Tr)`: the heating return for `v` = 0, the plate heat exchanger outlet for `v` = 1, mixed while the valve moves.""",
     req="REQ-VL (`test_valve.m`)")

page("valve", f"{PM}/Valve", "Valve (3-way diverter valve)",
     "Position of the 3-way valve with its travel time.",
     "valve.png",
     """Rate limiter ±1/`tvalve` per second (`tvalve` = 6 s from end to end). Atomic at `Tsch` (a continuous rate limiter made the variable-step solver stall).""",
     req="REQ-VL-001 (`test_valve.m`)", limits="No stuck-valve fault injection; a stuck valve is not detected.")

page("pipe", f"{PM}/Pipe", "Pipe (hot water pipe to the tap)",
     "Temperature at the tap after the pipe from the boiler.",
     "pipe.png",
     """`Npipe` = 5 segments, each with water and wall heat capacity (`cpipe`) and a heat loss to `Tboiler` (`UApipe`); the water moves from segment to segment with the tap flow. A warm pipe from an earlier draw shortens the next wait. Used in [case study 1](../case_studies.md#cs1) with 0.5 L (tap next to the boiler) and 2 L (bathroom).""",
     req="case study 1 (`case_dhw_comfort.m`, `case_dhw_wait.m`)", limits="Lumped segments; volume and losses are assumptions.",
     code="pipe_deriv.m")

page("sensor", f"{PM}/Sensor", "Sensor (flow NTC)",
     "The flow temperature reading as the control software sees it.",
     "sensor.png",
     """First-order lag (`tauntc` = 5 s) and quantisation (`qntc` = 0.1 K) of the true temperature. The real NTC curve, ADC and broken-wire checks are in the C++ signal layer.""",
     req="REQ-CH-003 (resolution)", cpp="`NtcConverter` (`cpp/include/signal_layer.hpp`)", limits="No noise, no drift.")

page("sensor_ret", f"{PM}/SensorRet", "SensorRet (return NTC)",
     "The return temperature reading.",
     "sensor_ret.png",
     """Same model as the flow sensor (lag `tauntc`, quantisation `qntc`). The plausibility check and the pump ΔT control use this reading; it was added after closed TRVs caused a false plausibility fault with the ideal return value.""",
     req="REQ-BS-031, REQ-PM-007")

page("house_model", f"{PM}/House Model", "House Model",
     "Room temperature of the house.",
     "house_model.png",
     """One node: `Croom · dTroom/dt = Qrad − UAh · (Troom − Toutdoor)`, `Croom` = 2 MJ/K, `UAh` = 190 W/K (time constant about 3 h, heat loss about 4 kW at 0 °C outdoor).""",
     req="REQ-RM (`test_room.m`)", limits="Single zone, no solar or internal gains.")

page("outdoor", f"{PM}/Outdoor", "Outdoor",
     "Outdoor temperature over the day.",
     "outdoor.png",
     """`Toutdoor + Toutamp · sin(...)`: a mean value and one sine per day (`Toutamp` = 0 gives a constant outdoor temperature, used by most tests and case studies).""",
     req="REQ-HC (`test_hc.m`)", limits="No weather data.")

page("tap", "boiler_system/Tap", "Tap (test harness)",
     "Hot water draw for the tests.",
     "tap.png",
     """Steps `tap_on` / `tap_off` (flow `ftapset`), a flow step `tap_step` (`dflow` at `tflowstep`) and a day profile `tap_profile` (From Workspace table `tapprofile`, used by the case studies).""",
     req="REQ-DHW, REQ-MM (`test_dhw.m`, `test_mode.m`)")

page("user_panel", "boiler_system/User Panel", "User Panel (test harness)",
     "The settings of the boiler's user panel as test inputs.",
     "user_panel.png",
     """Step blocks for heating on/off (`chen`), hot water on/off (`dhwen`), heating setpoint (`tsetch`), hot water setpoint (`Tdhwset`) and the eco button (`dhwcomfort`), each with a start value, an end value and a step time. On the board these come from the display board ([hardware interface](../hardware_interface.md)).""",
     req="REQ-MM (`test_mode.m`)", cpp="`PanelSettings` (`cpp/include/hal.hpp`), input validation `boiler::sanitize` (REQ-IN)")

ORDER = [("Control software (runs on the microcontroller)", ["setpoint_generator", "controller", "dhw_controller", "ch_demand", "mode_manager", "burner_sequence", "pump_speed"]),
         ("Plant model: boiler", ["burner", "fan", "flame", "pump", "primary_hx", "plate_hx", "returnmix", "valve", "sensor", "sensor_ret"]),
         ("Plant model: heating circuit and house", ["heating_circuit", "radiatorflow", "trv", "house_model", "outdoor"]),
         ("Plant model: hot water to the tap", ["pipe"]),
         ("Test harness", ["tap", "user_panel"])]

# ---------------------------------------------------------------- write
OUT.mkdir(parents=True, exist_ok=True)
CODE = ROOT / "tools" / "subsystem_code"


OVR = {  # meanings that differ per page
    "mode_manager": {"Qch": ("W", "power request of the heating controller"), "Tflow": ("°C", "flow temperature reading")},
    "burner_sequence": {"Qreq": ("W", "power request of the mode manager"), "pump": ("0/1", "pump command")},
    "pump_speed": {"pump": ("0/1", "pump command of the burner sequence"), "Tret": ("°C", "return temperature reading")},
    "ch_demand": {}, "plate_hx": {"pump": ("0 ... 1", "pump flow fraction")}, "radiatorflow": {"pump": ("0 ... 1", "pump flow fraction")},
    "heating_circuit": {"pump": ("0 ... 1", "pump flow fraction")}, "house_model": {"Qrad": ("W", "heat from the radiators")},
    "primary_hx": {"Qch": ("W", "heat carried to the heating circuit")},
}


def table_ports(names, key=""):
    rows = []
    for n in names:
        u, m = OVR.get(key, {}).get(n, SIG.get(n, ("", "")))
        rows.append(f"| `{n}` | {u} | {m} |")
    return "\n".join(rows)


for key, d in P.items():
    dump = DUMP.get(d["path"], {"in": [], "out": [], "params": []})
    md = [f"# {d['title']}", "", f"*{d['purpose']}*", "",
          f"[← all subsystems](README.md) · [design overview](../design.md) · Simulink path: `{d['path']}`", ""]
    if d["img"]:
        md += [f"![{d['title']}](../img/{d['img']})", ""]
    if d["code"]:
        md += ["```matlab", (CODE / d["code"]).read_text().rstrip(), "```", ""]
    md += ["## Description", "", d["desc"], ""]
    if dump["in"] or dump["out"]:
        md += ["## Inputs and outputs", "", "| port | unit | meaning |", "|---|---|---|"]
        if dump["in"]:
            md += ["| **inputs** | | |", table_ports(dump["in"], key)]
        if dump["out"]:
            md += ["| **outputs** | | |", table_ports(dump["out"], key)]
        md += [""]
    ps = [p for p in dump["params"] if p in PARAMS]
    if ps:
        md += ["## Parameters (`model/init_params.m`)", "", "| name | value | comment |", "|---|---|---|"]
        md += [f"| `{p}` | `{PARAMS[p][0]}` | {PARAMS[p][1]} |" for p in ps]
        md += [""]
    if d["req"] or d["cpp"]:
        md += ["## Verification", ""]
        if d["req"]:
            md += [f"- Requirements and tests: {d['req']} · [requirements](../../requirements/REQUIREMENTS.md)"]
        if d["cpp"]:
            md += [f"- C++: {d['cpp']}"]
        md += [""]
    if d["limits"]:
        md += ["## Limitations", "", d["limits"], ""]
    (OUT / f"{key}.md").write_text("\n".join(md))

idx = ["# Subsystems", "",
       "One page per Simulink subsystem, all in the same format: purpose, diagram, description, inputs and outputs, "
       "parameters with their values, verification, limitations. Generated by `tools/subsystem_docs.py` "
       "(ports and parameters from the model, values from `model/init_params.m`, descriptions written by hand).", "",
       "[← back to the README](../../README.md) · [design overview](../design.md)", "",
       "![Top level](../img/toplevel.png)", ""]
for group, keys in ORDER:
    idx += [f"## {group}", "", "| subsystem | purpose |", "|---|---|"]
    idx += [f"| [{P[k]['title']}]({k}.md) | {P[k]['purpose']} |" for k in keys]
    idx += [""]
(OUT / "README.md").write_text("\n".join(idx))
print(f"{len(P)} pages written to {OUT.relative_to(ROOT)}")
