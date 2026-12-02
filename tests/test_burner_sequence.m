% test_burner_sequence.m
% MIL test: burner sequence and protection (BurnerSequence chart), REQ-BS-001 ... REQ-BS-030
% Faults are injected through the flame model (tflamefail: no flame, tfalseflame: false flame), the fan model (tfanfail: fan stops), the water pressure (tpfail, pfail), the hardware limiter (tstbopen), a wrong Tflow reading (tfault, dfault), the pump health (tpumpfail, pumpglitch)
% and the reset pulses (trst, rstperiod, rstpw)
% and through temporary changes of Tstb, Tsmax, Hoffch, Honch, tminon and the reset pulse parameters.
% init_params is run before every scenario, so every scenario starts from the defaults.
% Pump command: Pumplog (0 = off, 1 = on). pumpctl = 0 (default): in CH mode the mode manager requests the pump all the time;
% the scenarios that test the demand and overrun logic set pumpctl = 1 (pump only with the burner request and the overrun).
% Pump overrun: at least tpomin (60 s), then it ends when Tflow - Tret < dTpo (3 K) for 1 s, at most tpumpoverrun (120 s);
% after a lockout with fault 1, 2, 8 or 9 always the full tpumpoverrun.
% State numbers (Stlog): 0 Idle, 1 PrePurge, 2 Ignition, 3 Run, 4 PostPurge, 5 Wait, 6 Lockout.
% Fault numbers (Fltlog): 0 none, 1 over-temperature, 2 sensor fault, 3 ignition failure, 4 flame loss, 5 false flame, 6 fan fault, 7 water pressure (not latching: the fault goes away when the pressure is back), 8 hardware limiter (STB) tripped, 9 sensor plausibility (Tflow far below Tret in Run), 10 no circulation (pump commanded on, no flow feedback), 11 warning: repeated no-flow while the pump runs with the burner off (not latching the burner, counted since power-up).

TOL = 0.25;     % s, timing tolerance (two chart samples)

%% scenario 1: normal start sequence (REQ-BS-001)
init_params; tset = 60; tsetinit = 60; tsetfinal = 60;
out = sim('boiler_system','StopTime','30');
[tc, sc] = changes(out.Stlog);
d_pre = NaN; d_ign = NaN; ok = false;
if numel(sc) >= 4
    d_pre = tc(3) - tc(2);
    d_ign = tc(4) - tc(3);
    ok = isequal(sc(1:4).', [0 1 2 3]) && abs(d_pre - tprepurge) <= TOL && abs(d_ign - tflame) <= TOL;
end
report('REQ-BS-001', ok, sprintf('start order Idle > PrePurge > Ignition > Run, pre-purge %.1f s (%.0f), flame proving %.1f s (%.0f)', ...
    d_pre, tprepurge, d_ign, tflame));

%% scenario 2: no flame from the start, ignition failure (REQ-BS-002)
init_params; tset = 60; tsetinit = 60; tsetfinal = 60;
tflamefail = 0;
out = sim('boiler_system','StopTime','40');
[tc, sc] = changes(out.Stlog);
fl = squeeze(out.Fltlog.Data);
n_ign = sum(sc == 2);
gas = max(squeeze(out.Qgaslog.Data));
ok = isequal(sc.', [0 1 2 1 2 1 2 6]) && fl(end) == 3 && n_ign == nmax && gas <= 1;
report('REQ-BS-002', ok, sprintf('%d ignition attempts (max %d), then lockout, fault = %d (expected 3), gas = %.0f W', ...
    n_ign, nmax, fl(end), gas));

%% scenario 3: flame lost while running (REQ-BS-003)
init_params; tset = 60; tsetinit = 60; tsetfinal = 60;
tflamefail = 300;
out = sim('boiler_system','StopTime','330');
t_lock = first_time(out.Stlog, 6);
fl = squeeze(out.Fltlog.Data);
tg = out.Qgaslog.Time; qg = squeeze(out.Qgaslog.Data);
gas_after = max([0; qg(tg >= t_lock + 0.5)]);
ok = ~isnan(t_lock) && (t_lock - tflamefail) <= 1 && fl(end) == 4 && gas_after <= 1;
report('REQ-BS-003', ok, sprintf('flame lost at %d s, lockout after %.2f s (max 1 s), fault = %d (expected 4), gas after lockout = %.0f W', ...
    tflamefail, t_lock - tflamefail, fl(end), gas_after));

%% scenario 4 and 5: fast cycling, anti-cycling and minimum burn time (REQ-BS-004, REQ-BS-005)
init_params; tset = 35; tsetinit = 35; tsetfinal = 35;
Hoffch = 0.5; Honch = 0.5;       % narrow hysteresis: the controller asks for a start very often
tminon = 100;                    % longer than the natural burn time (about 45 s) so the hold is active
out = sim('boiler_system','StopTime','1200');
[tc, sc] = changes(out.Stlog);
gaps = []; ondur = [];
for j = 2:numel(sc)
    if sc(j) == 4 && sc(j-1) == 3                 % Run ended, gas closed
        ondur(end+1) = tc(j) - tc(j-1);           %#ok<AGROW>
        nxt = find(sc(j+1:end) == 2, 1);          % next time the gas valve opens
        if ~isempty(nxt), gaps(end+1) = tc(j+nxt) - tc(j); end   %#ok<AGROW>
    end
end
ok4 = numel(gaps) >= 2 && all(gaps >= tminoff - TOL);
ok5 = numel(ondur) >= 2 && all(ondur >= tminon - TOL);
report('REQ-BS-004', ok4, sprintf('gas stays closed at least %d s between burns: shortest %.1f s over %d cycles', ...
    tminoff, min([gaps Inf]), numel(gaps)));
report('REQ-BS-005', ok5, sprintf('burn time at least %d s: shortest %.1f s over %d burns', ...
    tminon, min([ondur Inf]), numel(ondur)));

%% scenario 6: over-temperature limit lowered to 50 degC (REQ-BS-006)
init_params; tset = 60; tsetinit = 60; tsetfinal = 60;
Tstb = 50;
out = sim('boiler_system','StopTime','600');
t_lock = first_time(out.Stlog, 6);
fl = squeeze(out.Fltlog.Data);
tg = out.Qgaslog.Time; qg = squeeze(out.Qgaslog.Data);
gas_after = max([0; qg(tg >= t_lock + 0.5)]);
ok = ~isnan(t_lock) && fl(end) == 1 && gas_after <= 1;
report('REQ-BS-006', ok, sprintf('over-temperature (limit %d degC) lockout at %.1f s, fault = %d (expected 1), gas after lockout = %.0f W', ...
    Tstb, t_lock, fl(end), gas_after));

%% scenario 7: sensor reading above its valid range (REQ-BS-007)
init_params; tset = 60; tsetinit = 60; tsetfinal = 60;
Tsmax = 40;                      % valid range lowered, the flow temperature leaves it while heating up
out = sim('boiler_system','StopTime','600');
t_lock = first_time(out.Stlog, 6);
fl = squeeze(out.Fltlog.Data);
tg = out.Qgaslog.Time; qg = squeeze(out.Qgaslog.Data);
gas_after = max([0; qg(tg >= t_lock + 0.5)]);
ok = ~isnan(t_lock) && fl(end) == 2 && gas_after <= 1;
report('REQ-BS-007', ok, sprintf('sensor fault (valid up to %d degC) lockout at %.1f s, fault = %d (expected 2), gas after lockout = %.0f W', ...
    Tsmax, t_lock, fl(end), gas_after));

%% scenario 8: reset leaves the lockout (REQ-BS-008)
init_params; tset = 60; tsetinit = 60; tsetfinal = 60;
tflamefail = 300; trst = 330;
out = sim('boiler_system','StopTime','340');
t = out.Stlog.Time; s = squeeze(out.Stlog.Data);
t_lock = first_time(out.Stlog, 6);
k_exit = find(t >= trst & s ~= 6, 1);
if isempty(k_exit), t_exit = NaN; else, t_exit = t(k_exit); end
ok = ~isnan(t_lock) && ~isnan(t_exit) && (t_exit - trst) <= 0.5;
report('REQ-BS-008', ok, sprintf('locked at %.1f s, reset at %d s, lockout left after %.2f s (max 0.5 s)', ...
    t_lock, trst, t_exit - trst));

%% scenario 9: a reset input that is already 1 does not release the lockout (REQ-BS-010)
init_params; tset = 60; tsetinit = 60; tsetfinal = 60;
tflamefail = 300; trst = 0;      % reset input is 1 from the start (stuck button), flame lost at 300 s
out = sim('boiler_system','StopTime','340');
t = out.Stlog.Time; s = squeeze(out.Stlog.Data);
t_lock = first_time(out.Stlog, 6);
ok = ~isnan(t_lock) && all(s(t >= t_lock) == 6);
report('REQ-BS-010', ok, sprintf('reset input held at 1: locked at %.1f s and still locked at %d s (reset acts on the rising edge only)', ...
    t_lock, 340));

%% scenario 10: at most nrstmax resets, then the lockout is permanent (REQ-BS-011)
init_params; tset = 60; tsetinit = 60; tsetfinal = 60;
tflamefail = 0;                  % no flame at all: every start ends in lockout (fault 3)
trst = 30; rstperiod = 20; rstpw = 10;     % 2 s reset pulse every 20 s from 30 s on
out = sim('boiler_system','StopTime','300');
[tc, sc] = changes(out.Stlog);
resets = sum(sc(1:end-1) == 6 & sc(2:end) ~= 6);
fl = squeeze(out.Fltlog.Data);
ok = (resets == nrstmax) && sc(end) == 6 && fl(end) == 3;
report('REQ-BS-011', ok, sprintf('%d resets accepted (max %d), then permanent lockout, final state %d, fault = %d (expected 3)', ...
    resets, nrstmax, sc(end), fl(end)));

%% scenario 11: flame signal before the gas valve opens (REQ-BS-012)
init_params; tset = 60; tsetinit = 60; tsetfinal = 60;
tfalseflame = 0;                 % flame signal present from the start although the gas is closed
out = sim('boiler_system','StopTime','30');
[tc, sc] = changes(out.Stlog);
fl = squeeze(out.Fltlog.Data);
gas = max(squeeze(out.Qgaslog.Data));
ok = isequal(sc.', [0 1 6]) && fl(end) == 5 && gas <= 1;
report('REQ-BS-012', ok, sprintf('false flame: states %s, fault = %d (expected 5), gas = %.0f W (never opened)', ...
    mat2str(sc.'), fl(end), gas));

%% scenario 12: fan does not run, checked at the end of the pre-purge (REQ-BS-013)
init_params; tset = 60; tsetinit = 60; tsetfinal = 60;
tfanfail = 0;                    % fan speed stays at 0 although the fan is commanded on
out = sim('boiler_system','StopTime','30');
[tc, sc] = changes(out.Stlog);
fl = squeeze(out.Fltlog.Data);
gas = max(squeeze(out.Qgaslog.Data));
ok = isequal(sc.', [0 1 6]) && fl(end) == 6 && gas <= 1;
report('REQ-BS-013', ok, sprintf('fan stopped: states %s, fault = %d (expected 6), gas = %.0f W (never opened)', ...
    mat2str(sc.'), fl(end), gas));

%% scenario 13: fan stops while the burner is running (REQ-BS-014)
init_params; tset = 60; tsetinit = 60; tsetfinal = 60;
tfanfail = 100;                  % fan stops at 100 s, the burner is in Run
out = sim('boiler_system','StopTime','130');
t_lock = first_time(out.Stlog, 6);
fl = squeeze(out.Fltlog.Data);
tg = out.Qgaslog.Time; qg = squeeze(out.Qgaslog.Data);
gas_after = max([0; qg(tg >= t_lock + 0.5)]);
ok = ~isnan(t_lock) && (t_lock - tfanfail) <= 2 && fl(end) == 6 && gas_after <= 1;
report('REQ-BS-014', ok, sprintf('fan stops at %d s, lockout after %.2f s (max 2 s, debounce 1 s), fault = %d (expected 6), gas after lockout = %.0f W', ...
    tfanfail, t_lock - tfanfail, fl(end), gas_after));

%% scenario 14: flame signal while the burner is idle and the gas is closed (REQ-BS-015)
init_params; tset = 20; tsetinit = 20; tsetfinal = 20;   % no heat demand: the burner stays in Idle
tfalseflame = 50;                % flame signal appears at 50 s
out = sim('boiler_system','StopTime','100');
[tc, sc] = changes(out.Stlog);
t_lock = first_time(out.Stlog, 6);
fl = squeeze(out.Fltlog.Data);
gas = max(squeeze(out.Qgaslog.Data));
ok = isequal(sc.', [0 6]) && (t_lock - tfalseflame) <= 2 && fl(end) == 5 && gas <= 1;
report('REQ-BS-015', ok, sprintf('false flame in Idle at %d s: states %s, lockout after %.2f s (max 2 s), fault = %d (expected 5), gas = %.0f W', ...
    tfalseflame, mat2str(sc.'), t_lock - tfalseflame, fl(end), gas));

%% scenario 15: water pressure too low from the start, the burner must not start (REQ-BS-016)
init_params; tset = 60; tsetinit = 60; tsetfinal = 60;
tpfail = 0; pfail = 0.3;         % leak: 0.3 bar from the start (limit pstopmin = 0.5 bar)
out = sim('boiler_system','StopTime','30');
[tc, sc] = changes(out.Stlog);
fl = squeeze(out.Fltlog.Data);
gas = max(squeeze(out.Qgaslog.Data));
ok = isequal(sc.', 0) && fl(end) == 7 && gas <= 1;
report('REQ-BS-016', ok, sprintf('low pressure (%.1f bar) from the start: states %s (stays Idle), fault = %d (expected 7), gas = %.0f W', ...
    pfail, mat2str(sc.'), fl(end), gas));

%% scenario 16 and 17: water pressure leaves the allowed range while the burner runs (REQ-BS-017, REQ-BS-018)
cases = {'REQ-BS-017', 0.3, 'too low'; 'REQ-BS-018', 3.0, 'too high'};
for c = 1:size(cases, 1)
    init_params; tset = 60; tsetinit = 60; tsetfinal = 60;
    tpfail = 100; pfail = cases{c, 2};
    out = sim('boiler_system','StopTime','130');
    t_stop = first_time(out.Stlog, 4);                  % Run ends: PostPurge closes the gas
    s = squeeze(out.Stlog.Data);
    fl = squeeze(out.Fltlog.Data);
    tg = out.Qgaslog.Time; qg = squeeze(out.Qgaslog.Data);
    gas_after = max([0; qg(tg >= t_stop + 0.5)]);
    ok = ~isnan(t_stop) && (t_stop - tpfail) >= 0.8 && (t_stop - tpfail) <= 1.5 && all(s ~= 6) && fl(end) == 7 && gas_after <= 1;
    report(cases{c, 1}, ok, sprintf('pressure %s (%.1f bar) at %d s: burner stopped after %.2f s (debounce 1 s), no lockout, fault = %d (expected 7), gas after stop = %.0f W', ...
        cases{c, 3}, pfail, tpfail, t_stop - tpfail, fl(end), gas_after));
end

%% scenario 18: the hardware limiter (STB) opens while the burner runs (REQ-BS-019)
init_params; tset = 60; tsetinit = 60; tsetfinal = 60;
tstbopen = 100;
out = sim('boiler_system','StopTime','130');
t_lock = first_time(out.Stlog, 6);
fl = squeeze(out.Fltlog.Data);
tg = out.Qgaslog.Time; qg = squeeze(out.Qgaslog.Data);
gas_after = max([0; qg(tg >= t_lock + 0.5)]);
ok = ~isnan(t_lock) && (t_lock - tstbopen) <= 0.2 && fl(end) == 8 && gas_after <= 1;
report('REQ-BS-019', ok, sprintf('STB opens at %d s, lockout after %.2f s (max 0.2 s), fault = %d (expected 8), gas after lockout = %.0f W', ...
    tstbopen, t_lock - tstbopen, fl(end), gas_after));

%% scenario 19: a reset does not release the lockout while the STB is still tripped (REQ-BS-020)
init_params; tset = 60; tsetinit = 60; tsetfinal = 60;
tstbopen = 100; trst = 130;      % reset input goes to 1 at 130 s, the STB stays open
out = sim('boiler_system','StopTime','160');
t = out.Stlog.Time; s = squeeze(out.Stlog.Data);
t_lock = first_time(out.Stlog, 6);
ok = ~isnan(t_lock) && all(s(t >= t_lock) == 6);
report('REQ-BS-020', ok, sprintf('locked at %.1f s by the STB, reset at %d s while the STB is open: still locked at %d s', ...
    t_lock, trst, 160));
%% scenario 20: Tflow reading falls far below the return temperature in Run (REQ-BS-021)
init_params; tset = 60; tsetinit = 60; tsetfinal = 60;
tfault = 100;                    % from 100 s the chart reads Tflow + dfault (-40 K), the real water temperature is not changed
out = sim('boiler_system','StopTime','130');
t_lock = first_time(out.Stlog, 6);
fl = squeeze(out.Fltlog.Data);
tg = out.Qgaslog.Time; qg = squeeze(out.Qgaslog.Data);
gas_after = max([0; qg(tg >= t_lock + 0.5)]);
ok = ~isnan(t_lock) && (t_lock - tfault) <= 2 && fl(end) == 9 && gas_after <= 1;
report('REQ-BS-021', ok, sprintf('Tflow reads %d K too low from %d s, lockout after %.2f s (max 2 s, debounce 1 s), fault = %d (expected 9), gas after lockout = %.0f W', ...
    dfault, tfault, t_lock - tfault, fl(end), gas_after));

%% scenario 21: the pump is off at the start and runs with the heat request (REQ-BS-022)
init_params; tset = 60; tsetinit = 60; tsetfinal = 60; pumpctl = 1;
out = sim('boiler_system','StopTime','30');
s = squeeze(out.Stlog.Data); p = squeeze(out.Pumplog.Data);
n = min(numel(s), numel(p)); s = s(1:n); p = p(1:n);
act = s >= 1 & s <= 3;                      % PrePurge, Ignition, Run
ok = p(1) == 0 && any(act) && all(p(act) == 1);
report('REQ-BS-022', ok, sprintf('pump off at the start (%d), on in all %d samples of PrePurge, Ignition and Run (%d of %d on)', ...
    p(1), nnz(act), nnz(p(act) == 1), nnz(act)));

%% scenario 22: the overrun ends after the minimum time when the heat is gone (REQ-BS-023)
% a) normal burner stop: setpoint 35 degC, CH off, the first burn ends at about 553 s (PostPurge); Tflow - Tret is already
%    below 3 K at minimum power, so the overrun ends at tpomin.
% b) lockout with a fault that does not need the full time (flame loss, fault 4): the dT rule applies as well.
cases = { 'burner stop',         35, 1e9, 'PostPurge', 4, 800
          'lockout fault 4',     60, 300, 'Lockout',   6, 520 };
ok = true; txt = '';
for c = 1:size(cases, 1)
    init_params; tset = cases{c, 2}; tsetinit = tset; tsetfinal = tset; pumpctl = 1;
    tflamefail = cases{c, 3};        % flame lost at 300 s in case b (the heat request stays)
    out = sim('boiler_system','StopTime',num2str(cases{c, 6}));
    t0 = first_time(out.Stlog, cases{c, 5});
    [t_off, p_before] = overrun_end(out.Pumplog, t0, tpomin);
    okc = ~isnan(t0) && ~isnan(t_off) && abs((t_off - t0) - tpomin) <= TOL && p_before == 1;
    ok = ok && okc;
    txt = [txt sprintf('%s: %s at %.1f s, pump off after %.1f s; ', cases{c, 1}, cases{c, 4}, t0, t_off - t0)]; %#ok<AGROW>
end
report('REQ-BS-023', ok, sprintf('%s(expected tpomin = %d s, pump on before)', txt, tpomin));

%% scenario 23: the pump fails while the burner runs, no circulation (REQ-BS-024)
init_params; tset = 60; tsetinit = 60; tsetfinal = 60;
tpumpfail = 100;                 % pump health goes to 0 at 100 s: commanded on, but no flow
out = sim('boiler_system','StopTime','130');
t_lock = first_time(out.Stlog, 6);
fl = squeeze(out.Fltlog.Data);
tg = out.Qgaslog.Time; qg = squeeze(out.Qgaslog.Data);
gas_after = max([0; qg(tg >= t_lock + 0.5)]);
ok = ~isnan(t_lock) && (t_lock - tpumpfail) <= 2 && fl(end) == 10 && gas_after <= 1;
report('REQ-BS-024', ok, sprintf('pump fails at %d s, lockout after %.2f s (max 2 s, debounce 1 s), fault = %d (expected 10), gas after lockout = %.0f W', ...
    tpumpfail, t_lock - tpumpfail, fl(end), gas_after));

%% scenario 24: the pump is dead from the start, no circulation before ignition (REQ-BS-025)
init_params; tset = 60; tsetinit = 60; tsetfinal = 60;
tpumpfail = 0;
out = sim('boiler_system','StopTime','30');
[tc, sc] = changes(out.Stlog);
fl = squeeze(out.Fltlog.Data);
gas = max(squeeze(out.Qgaslog.Data));
ok = isequal(sc.', [0 1 6]) && fl(end) == 10 && gas <= 1;
report('REQ-BS-025', ok, sprintf('pump dead from the start: states [%s], fault = %d (expected 10), gas = %.0f W (never opened)', ...
    num2str(sc.'), fl(end), gas));

%% scenario 25 and 26: short pump failures during the overrun (burner off), warning 11 (REQ-BS-026, REQ-BS-027)
% Setpoint 35 degC, intelligent pump (pumpctl = 1): the first burn ends at about 553 s, then PostPurge/Wait with the pump overrun.
% The pump health table pumpglitch (From Workspace pump_glitch) stops the pump for 2 s at 560, 570 and 580 s.
% Each 2 s period is one no-flow event (1 s debounce). Two events: no warning; three events: warning 11.
glitch3 = [0 1; 560 0; 562 1; 570 0; 572 1; 580 0; 582 1];
cases = { 'REQ-BS-026', glitch3(1:5, :), 0       % two no-flow periods (560, 570 s): below nflowwarn = 3, no warning
          'REQ-BS-027', glitch3,         11 };   % three no-flow periods: warning 11 from the third event on
for c = 1:size(cases, 1)
    init_params; tset = 35; tsetinit = 35; tsetfinal = 35; pumpctl = 1;   % intelligent pump: the pump runs only with the request and for the overrun
    pumpglitch = cases{c, 2};
    out = sim('boiler_system','StopTime','620');
    t = out.Stlog.Time; s = squeeze(out.Stlog.Data); fl = squeeze(out.Fltlog.Data);
    tg0 = pumpglitch(2, 1); tgl = pumpglitch(end-1, 1);                 % first and last no-flow start
    s_g = s(t >= tg0 & t < tgl + 2);                                    % states during the no-flow periods
    k11 = find(fl == 11, 1);
    t11 = NaN; if ~isempty(k11), t11 = t(k11) - tgl; end                % delay from the last no-flow start
    gas_after = max([0; squeeze(out.Qgaslog.Data(out.Qgaslog.Time >= tg0))]);
    nper = (size(pumpglitch, 1) - 1) / 2;
    ok = all(s_g == 4 | s_g == 5) && all(s ~= 6) && fl(end) == cases{c, 3} && gas_after <= 1;
    if cases{c, 3} == 11, ok = ok && t11 >= 1 && t11 <= 2; else, ok = ok && isnan(t11); end
    report(cases{c, 1}, ok, sprintf('%d no-flow periods of 2 s from %d s in the overrun (states %s), nflowwarn = %d: no lockout, fault = %d (expected %d), warning %.2f s after the last period started, gas = %.0f W', ...
        nper, tg0, mat2str(unique(s_g).'), nflowwarn, fl(end), cases{c, 3}, t11, gas_after));
end

%% scenario 27: CH enabled, the pump runs all the time in Operation, also without a heat request (REQ-BS-028)
% Setpoint 35 degC: the first burn ends at about 553 s, the overrun alone would end at about 613 s.
% With pumpctl = 0 the pump must still run after that (Wait/Idle), so the sensor sees circulating water.
init_params; tset = 35; tsetinit = 35; tsetfinal = 35; pumpctl = 0;
out = sim('boiler_system','StopTime','900');
t = out.Stlog.Time; s = squeeze(out.Stlog.Data); p = squeeze(out.Pumplog.Data);
n = min(numel(s), numel(p)); t = t(1:n); s = s(1:n); p = p(1:n);
off = s == 0 | s == 4 | s == 5;                         % burner off: Idle, PostPurge, Wait
late = t > 750;                                         % after the end of the overrun
ok = p(1) == 0 && all(p(2:end) == 1) && nnz(off & late) > 0 && all(s ~= 6);
report('REQ-BS-028', ok, sprintf('pumpctl = 0: pump on in %d of %d samples after the first, %d samples with the burner off after 750 s (overrun over), pump on in all of them', ...
    nnz(p(2:end) == 1), n - 1, nnz(off & late)));

%% scenario 28: the overrun runs the maximum time while Tflow - Tret stays high (REQ-BS-029)
% Setpoint 35 degC, CH off, burn ends at about 558 s (with the standby losses). From 560 s the Tflow reading of the chart is 10 K too high
% (fault injection tfault, dfault = +10 K): Tflow - Tret stays above dTpo, so the overrun runs to tpumpoverrun.
init_params; tset = 35; tsetinit = 35; tsetfinal = 35; pumpctl = 1;
tfault = 560; dfault = 10;
out = sim('boiler_system','StopTime','720');
t0 = first_time(out.Stlog, 4);
[t_off, p_before] = overrun_end(out.Pumplog, t0, tpumpoverrun);
fl = squeeze(out.Fltlog.Data); s = squeeze(out.Stlog.Data);
ok = ~isnan(t0) && t0 < tfault && ~isnan(t_off) && abs((t_off - t0) - tpumpoverrun) <= TOL && p_before == 1 && all(s ~= 6) && all(fl == 0);
report('REQ-BS-029', ok, sprintf('Tflow reading +%d K from %d s: PostPurge at %.1f s, pump off after %.1f s (expected tpumpoverrun = %d s), no fault', ...
    dfault, tfault, t0, t_off - t0, tpumpoverrun));

%% scenario 29: after a lockout with fault 1, 2, 8 or 9 the overrun always runs the full time (REQ-BS-030)
% STB opens at 100 s (fault 8): Tflow - Tret falls below dTpo like in REQ-BS-023 b, but the pump must run tpumpoverrun.
init_params; tset = 60; tsetinit = 60; tsetfinal = 60; pumpctl = 1;
tstbopen = 100;
out = sim('boiler_system','StopTime','300');
t_lock = first_time(out.Stlog, 6);
[t_off, p_before] = overrun_end(out.Pumplog, t_lock, tpumpoverrun);
fl = squeeze(out.Fltlog.Data);
ok = ~isnan(t_lock) && ~isnan(t_off) && abs((t_off - t_lock) - tpumpoverrun) <= TOL && p_before == 1 && fl(end) == 8;
report('REQ-BS-030', ok, sprintf('STB lockout (fault %d) at %.1f s: pump off after %.1f s (expected tpumpoverrun = %d s, no early stop)', ...
    fl(end), t_lock, t_off - t_lock, tpumpoverrun));

fprintf('\n');

function [tc, sc] = changes(ts)
% times and values of the logged state at every change
t = ts.Time; s = squeeze(ts.Data);
idx = [1; find(diff(s) ~= 0) + 1];
tc = t(idx); sc = s(idx);
tc = tc(:); sc = sc(:);
end

function [t_off, p_before] = overrun_end(pl, t0, texp)
% first time the pump command is 0 after t0 (NaN if never), and the pump command 1 s before the expected end
tp = pl.Time; p = squeeze(pl.Data);
k = find(tp >= t0 & p == 0, 1);
t_off = NaN; if ~isempty(k), t_off = tp(k); end
p_before = p(find(tp >= t0 + texp - 1, 1));
end

function t0 = first_time(ts, value)
% first time the logged signal has the given value, NaN if it never does
s = squeeze(ts.Data);
k = find(s == value, 1);
if isempty(k), t0 = NaN; else, t0 = ts.Time(k); end
end

function report(id, ok, text)
if ok
    s = 'PASS';
else
    s = 'FAIL';
end
fprintf('%s  %s  %s\n', s, id, text);
end
