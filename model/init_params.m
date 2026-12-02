% init_params.m
% Single parameter file for the whole repo.
% Run it before opening or running boiler_system.slx or dhwplant.slx.

%% ===== common =====
Qmax      = 24000;   % W, maximum burner power (24 kW)
turndown  = 10;      % burner turndown ratio (1:10)
Qmin      = Qmax/turndown;   % W, minimum burner power when burning (2.4 kW)

%% ===== burner: gas power and efficiency (Burner subsystem in boiler_system.slx) =====
% datasheet Bosch Condens 7000i W 24 kW: gas input max 24.6 kW, efficiency 0.975 at 80/60, about 1.02 at 50/30 (Hi)
etanom     = 0.975;  % -, efficiency the controller assumes (80/60 operating point), Qgas = Qreq/etanom
Qgasmax    = 24600;  % W, maximum gas power (24.6 kW, datasheet)
etax       = [30 55 80];        % degC, return temperature breakpoints
etay       = [1.02 0.975 0.975];% -, efficiency: 0.975 above the dew point (about 55 degC), rises to 1.02 at 30 degC (condensing), assumption between the datasheet points

%% ===== burner sequence and protection (BurnerSequence chart in boiler_system.slx) =====
% all times and limits are assumptions (typical orders of magnitude), not from the datasheet
tprepurge    = 5;     % s, pre-purge: fan runs, gas closed
tflame       = 1;     % s, time until the flame signal is proven after ignition
tignsafety   = 3;     % s, ignition safety time: gas closes if no flame by then
nmax         = 3;     % -, ignition attempts before lockout (fault 3)
tpostpurge   = 10;    % s, post-purge: fan runs, gas closed
tminoff      = 60;    % s, anti-cycling: minimum time between burner stop and next start
tminon       = 30;    % s, minimum burn time after a start
chen         = 1;     % -, CH enable (user setting, User Panel step chen_step), 1 = heating on, 0 = off (mode manager Standby)
tpumpoverrun = 120;   % s, maximum pump overrun after the burner stopped (Bosch 3-d6 default 2 min)
tpomin       = 60;    % s, minimum pump overrun (carries the residual heat of the heat exchanger away)
dTpo         = 3;     % K, the overrun ends early (after tpomin) when Tflow - Tret < dTpo for ndeb samples
nflowwarn    = 3;     % -, no-flow events while the pump runs with the burner off (overrun) since power-up, from this count on warning 11
Tstb         = 95;    % degC, over-temperature limit: lockout (fault 1)
Tlimit       = 90;    % degC, soft limit: burner power is reduced above this flow temperature
dTmax        = 30;    % K, maximum flow-return temperature difference, power is limited above it
Tsmin        = -20;   % degC, sensor reading below this is treated as a sensor fault (fault 2)
Tsmax        = 130;   % degC, sensor reading above this is treated as a sensor fault (fault 2)
tdeb         = 1;     % s, debounce time: over-temperature and sensor faults must persist this long before lockout
nrstmax      = 3;     % -, number of resets accepted since power-up, after that the lockout is permanent

% inputs from the outside world, used for fault injection in tests (1e9 s = never happens)
tflamefail   = 1e9;   % s, time the flame signal drops to 0 (0 = no flame from the start, ignition failure)
trst         = 1e9;   % s, time the reset input goes to 1
tfalseflame  = 1e9;   % s, time a flame signal appears although the gas valve is closed (false flame, fault 5)
tstbopen     = 1e9;   % s, time the contact of the hardware limiter (STB) opens (tripped, fault 8), 1e9 = never happens

% sensor plausibility (fault 9)
dTpl         = 5;     % K, in Run the flow temperature may be at most this much below the return temperature
tfault       = 1e9;   % s, time an offset is added to the Tflow reading of the chart, 1e9 = never happens
dfault       = -40;   % K, size of that offset

% pump (Pump subsystem)
tpumpfail    = 1e9;   % s, time the pump fails (stops), 1e9 = never happens
pumpglitch   = [0 1; 1e9 1];   % [s, -] pump health table (From Workspace pump_glitch, held, no interpolation): 1 = ok, 0 = no flow; default always ok
rstperiod    = 1e9;   % s, period of the reset pulses (1e9 = a single level that stays at 1)
rstpw        = 10;    % %, width of a reset pulse in percent of rstperiod

%% ===== fan (Fan subsystem in boiler_system.slx) =====
% premix burner fan with its own driver electronics and tach output. All values are assumptions (typical orders of magnitude).
rpmnom       = 3000;  % rpm, fan speed when the fan command is on (pre-purge, ignition, run, post-purge)
tauf         = 1.0;   % s, time constant of the fan speed (first order)
tfanfail     = 1e9;   % s, time the fan stops (blocked or driver failure), 1e9 = never happens
rpmok        = 0.8*rpmnom;  % rpm, the fan counts as running at or above this speed (80 % of nominal), used by the BurnerSequence chart

%% ===== water pressure (Step block pwater in boiler_system.slx) =====
% heating circuit water pressure as the driver layer delivers it (sensor signal already converted to bar).
% All values are assumptions (typical orders of magnitude for a sealed heating circuit, safety valve at about 3 bar).
pnom         = 1.5;   % bar, normal water pressure of the circuit
pfail        = 0.3;   % bar, pressure after the fault (0.3 = leak, 3.0 = overpressure), fault injection
tpfail       = 1e9;   % s, time the pressure changes to pfail, 1e9 = never happens
pstopmin     = 0.5;   % bar, below this pressure the burner must not run (used by the BurnerSequence chart)
pstartmin    = 0.8;   % bar, the burner may run again above this pressure (hysteresis against the lower limit)
pstopmax     = 2.8;   % bar, above this pressure the burner must not run (below the safety valve)
pstartmax    = 2.5;   % bar, the burner may run again below this pressure (hysteresis against the upper limit)

%% ===== heating circuit (boiler_system.slx, Controller.slx) =====
% plant v2: two-node model (boiler heat exchanger Tf, radiator circuit Tr)
Chx        = 10000;  % J/K, thermal capacity of the boiler heat exchanger (water + metal), assumption
Crad       = 100000; % J/K, thermal capacity of the radiators and pipes (about 24 L water), assumption
mdot       = 0.25;   % kg/s, heating water mass flow of the pump (15 L/min), assumption
Krad       = 35.2;   % W/K^nrad, radiator heat emission coefficient (sized for 4 kW at mean 58 degC / room 20 degC)
nrad       = 1.3;    % radiator exponent (typical 1.2 ... 1.4)
Tamb       = 20;     % degC, initial room temperature and initial water temperature

% flow temperature sensor (NTC, between Plant and Controller)
tauntc     = 5;      % s, thermal time constant of the sensor, assumption (datasheets: 1.5 ... 8 s)
qntc       = 0.1;    % K, resolution of the temperature reading (ADC step), assumption

% legacy plant v1 values (not used by plant v2, kept until test_ch_low is updated)
C          = 20000;  % J/K, v1 lumped capacity
UA         = 100;    % W/K, v1 radiator coefficient
T_amb      = 20;     % degC, legacy duplicate of Tamb

% setpoint scenario (Step block in boiler_system.slx, mode 1)
tset       = 60;     % degC, nominal setpoint
tsetinit   = 60;     % degC, setpoint before the step
tsetfinal  = 60;     % degC, setpoint after the step
tstep      = 200;    % s, time of the step

% controller (PID block in Controller.slx)
Kpch       = 3400;   % W/K, proportional gain (case study 3/4, 2026-12-02: retuned, robust compromise; was 3000)
Kich       = 7.3;    % W/(K s), integral gain (case study 3/4; was 6)
Ktch       = 0.005;  % tracking (anti-windup) coefficient
Tsch       = 0.1;    % s, controller sample time
ndeb       = round(tdeb/Tsch);   % -, debounce time in chart samples (chart parameter)
npumpoverrun = round(tpumpoverrun/Tsch);   % -, maximum pump overrun time in chart samples (chart parameter)
npomin       = round(tpomin/Tsch);         % -, minimum pump overrun time in chart samples (chart parameter)

% burner shutoff hysteresis (low load)
Hoffch     = 3;      % K, burner off when T >= setpoint + Hoffch
Honch      = 3;      % K, burner on again when T <= setpoint - Honch

%% ===== setpoint mode =====
hcmode     = 1;      % 1 = fixed setpoint (step block)
                     % 2 = heating curve (outdoor temperature)
                     % 3 = room temperature control (curve + room PI)

% outdoor temperature (Clock + Fcn): Toutdoor + Toutamp*sin(...)
Toutdoor   = 5;      % degC, daily mean outdoor temperature
Toutamp    = 0;      % degC, daily swing amplitude (0 = constant)

% heating curve (mode 2 and feed-forward of mode 3)
hcx        = [-15 -5 5 15 20];   % degC, outdoor temperature breakpoints
hcy        = [75 62 49 36 30];   % degC, flow temperature setpoints
Tflowmin   = 30;     % degC, lower limit of the flow temperature setpoint
Tflowmax   = 75;     % degC, upper limit of the flow temperature setpoint

% room model (always active) and room temperature control (mode 3)
Troomset   = 21;     % degC, room temperature setpoint
UAh        = 190;    % W/K, house heat loss to outside
Croom      = 2e6;    % J/K, thermal capacity of the house (time constant Croom/UAh about 3 h)
Kpr        = 10;     % K/K, room PI proportional gain (flow K per room K)
Kir        = 0.002;  % K/(K s), room PI integral gain
Ktr        = 0.5;    % tracking (anti-windup) coefficient of the room PI
Tsr        = 1;      % s, room PI sample time

%% ===== domestic hot water (DHWController in boiler_system.slx) =====
Cdhw      = 4000;    % J/K, tap water side of the plate heat exchanger (water + plates), assumption
Tin       = 15;      % degC, mains water temperature
cpw       = 4186;    % J/(kg K), specific heat of water
Tdhwset   = 45;      % degC, hot water setpoint
flowon    = 2.5;     % L/min, DHW request on (mode manager and DHW controller)
flowoff   = 2.0;     % L/min, DHW request off
Kpdhw     = 1270;    % W/K, proportional gain (case study 3/4, 2026-12-02: optimised; was 600)
Kidhw     = 230;     % W/(K s), integral gain (case study 3/4; was 60)
Ktdhw     = 3;       % tracking coefficient
ffon      = 1;       % 1 = flow feed-forward on: ffon*cpw/60*ftap*(Tdhwset - Tin) (block G_ff in DHWController)
Qmaxdhw   = Qmax;    % W
Qmindhw   = Qmin;    % W
Hoff      = 3;       % K, burner off at setpoint + Hoff
Hon       = 3;       % K, burner on at setpoint - Hon

%% ===== 3-way diverter valve and plate heat exchanger (boiler_system.slx: Valve, Tap, Plant) =====
% v = 0: primary water to the radiators (CH), v = 1: to the plate heat exchanger (DHW). All values are assumptions.
vcmd      = 0;       % -, valve command after tvcmd (0 = CH, 1 = DHW); before tvcmd the command is 0; later from the mode manager
tvcmd     = 1e9;     % s, time the valve command steps from 0 to vcmd (Step block vcmd_step)
tvalve    = 6;       % s, valve travel time from one end to the other (motorised valve)
Gphe      = 900;     % W/K, heat transfer of the plate heat exchanger (must stay below mdot*cpw = 1046 W/K)
ttapon    = 1e9;     % s, time the tap opens (1e9 = never)
ttapoff   = 1e9;     % s, time the tap closes again (1e9 = never)
ftapset   = 10;      % L/min, tap flow while the tap is open
tflowstep = 1e9;     % s, time the tap flow changes by dflow (Step block tap_step in Tap), 1e9 = never
dflow     = 0;       % L/min, change of the tap flow at tflowstep
tapprofile = [0 0; 1e9 0];   % [s, L/min] tap flow table (From Workspace tap_profile in Tap, held, no interpolation); default: no draw

%% ===== user panel and heating demand (boiler_system.slx: User Panel, CHDemand) =====
% user panel switches (Step blocks): value before and after a switching time, 1e9 = never switched
% chen (CH enable) is defined above (burner sequence section); chenend is its value after tchen
chenend   = chen;    % -, CH enable after tchen
tchen     = 1e9;     % s, time the CH switch changes
dhwen     = 1;       % -, DHW enable (user setting, 1 = hot water on)
dhwenend  = dhwen;   % -, DHW enable after tdhwen
tdhwen    = 1e9;     % s, time the DHW switch changes
Tdhwsetend = Tdhwset; % degC, hot water setpoint after tdhwset (Tdhwset itself is defined in the DHW section)
tdhwset   = 1e9;     % s, time the hot water setpoint changes
% the CH setpoint of hcmode 1 (tsetinit, tsetfinal, tstep) is the Step block tsetch_step in the User Panel
% heating demand chdem (CHDemand subsystem), selected by hcmode; all values are assumptions
Tsumoff   = 20;      % degC, hcmode 2: no heating demand at or above this outdoor temperature (summer)
Tsumon    = 18;      % degC, hcmode 2: heating demand again at or below this outdoor temperature
dTthoff   = 1.0;     % K, hcmode 3 (Thermostat): contact opens when the room is Troomset + dTthoff or warmer
dTthon    = 0.5;     % K, hcmode 3 (Thermostat): contact closes again at Troomset + dTthon or colder

%% ===== mode manager (ModeManager chart in boiler_system.slx) =====
% all values are assumptions (Bosch has frost protection and anti-seizing, the exact values are not in the manual)
pumpctl   = 0;       % -, pump in CH mode: 0 = runs all the time, 1 = only with burner request and overrun (Bosch 3-d2 "intelligent shutdown")
Tfron     = 5;       % degC, frost protection starts (Standby) at or below this flow temperature reading
Tfroff    = 15;      % degC, frost protection ends at or above this flow temperature reading
tas       = 86400;   % s, anti-seizing: pump and 3-way valve are moved after this time without pump operation (24 h)
tasrun    = 20;      % s, anti-seizing run time (pump on, valve to DHW and back)
nas       = round(tas/Tsch);   % -, anti-seizing idle time in chart samples (chart parameter)

%% ===== modulating pump (PumpSpeed block in Control Software) =====
% Bosch service function 3-d1 = 0: pump output proportional to the heat output, between a minimum and the maximum.
pumpmod   = 0;       % -, 0 = pump at full speed when on, 1 = speed proportional to the burner power in CH mode, 2 = delta-T control in CH mode
pmin      = 0.4;     % -, minimum pump speed (fraction of the full flow), assumption (Bosch 3-d3/3-d4 set the limits)
Ppump     = 45;      % W, electrical power of the pump at full speed, assumption (high-efficiency circulator, catalogue range about 3 ... 45 W)
Ppump0    = 3;       % W, fixed part of the pump power while it runs (electronics, motor losses), assumption
npump     = 2;       % -, exponent of the speed-dependent part; the ideal affinity law gives 3, motor and electronics
                     %    losses at low speed make real circulators lower; 2 is chosen as a conservative assumption
pumppower = @(s) (s > 0) .* (Ppump0 + (Ppump - Ppump0) * s.^npump);   % W, electrical power at speed s (0 = off)
dTpump    = 15;      % K, pumpmod 2: flow-return difference the pump speed PI holds, assumption (case study 6)
Kppump    = 0.02;    % 1/K, pumpmod 2: proportional gain of the pump speed PI
Kipump    = 0.002;   % 1/(K s), pumpmod 2: integral gain of the pump speed PI

%% ===== thermostatic radiator valves (HeatingCircuit in Plant Model) =====
% proportional TRV: fully open at Ttrvset - xptrv, closed at Ttrvset (room temperature); one lumped valve for the house.
% An automatic bypass is assumed: when the TRVs close, the pump keeps running, only the radiator share of the flow drops.
Ttrvset   = 100;     % degC, TRV setting; 100 = no TRV (always fully open, default)
xptrv     = 2;       % K, proportional band of the TRV (typical value, assumption)
trvmin    = 0;       % -, minimum opening (0 = can close completely)

%% ===== standby heat losses and hot water comfort (case study comfort / eco) =====
% heat loss of the primary heat exchanger and of the plate heat exchanger to the room where the boiler hangs
% (about 60 W at 60 degC in total; order of magnitude of the standby loss of a wall-hung combi, assumption)
Tboiler   = 20;      % degC, temperature around the boiler
UAhx      = 1.0;     % W/K, primary heat exchanger and casing to the surroundings
UAphe     = 0.5;     % W/K, plate heat exchanger to the surroundings
% hot water comfort mode (ModeManager state Preheat); Bosch: comfort keeps the appliance at the set temperature,
% eco heats only when a tap is opened, eco with a demand signal heats after a short tap opening and closing
dhwcomfort = 1;      % -, 0 = comfort (keep the plate heat exchanger warm), 1 = eco (default here), 2 = eco + demand signal (user panel step dhwcomfort_step)
dhwcomfortend = dhwcomfort;  % -, setting after tdhwcomfort
tdhwcomfort = 1e9;   % s, time the comfort/eco setting changes
Tkeepon   = 40;      % degC, comfort: preheat starts at or below this hot water temperature (assumption)
Tkeepoff  = 45;      % degC, preheat ends at or above this hot water temperature (= Tdhwset, assumption)
tpulse    = 5;       % s, eco + demand: a tap opening shorter than this is a demand signal (assumption)
% pipe from the boiler to the tap (Pipe subsystem in Plant Model): Npipe lumped segments with water transport and heat loss
Vpipe     = 2.0;     % L, water volume of the pipe (2 L: distant bathroom, about 15 m of 15 mm copper; assumption)
Npipe     = 5;       % -, number of segments
cpipe     = 1.25;    % -, heat capacity of pipe + water relative to the water alone (copper wall, assumption)
UApipe    = 3.0;     % W/K, heat loss of the whole pipe (insulated, about 0.2 W/(m K) x 15 m; assumption)
