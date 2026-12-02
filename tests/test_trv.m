% test_trv.m
% MIL test: thermostatic radiator valves (TRV subsystem in HeatingCircuit) as a disturbance for the boiler control,
% REQ-TRV-001 ... REQ-TRV-004. One lumped proportional TRV for the single-zone house (fully open at
% Ttrvset - xptrv, closed at Ttrvset); an automatic bypass keeps the pump flow, only the radiator share drops.
% Scenario: fixed flow setpoint 60 degC (hcmode 1), outdoor 5 degC, 4 h; the house would overheat without TRVs.

fprintf('\n');
g = @(x) squeeze(x.Data);
T_STOP = 14400;
SCN = {'none', 100; 'trv21', 21; 'closed', -10};   % -10 degC: the TRVs stay closed (the room never gets that cold)
R = struct();
for k = 1:size(SCN, 1)
    init_params; Toutdoor = 5; Toutamp = 0; Ttrvset = SCN{k, 2};
    o = sim('boiler_system', 'StopTime', num2str(T_STOP));
    r.room = g(o.Trlog); r.troom = o.Trlog.Time;
    r.Tf = g(o.Tlog); r.tf = o.Tlog.Time;
    r.Tret = interp1(o.Tretlog.Time, g(o.Tretlog), r.tf);
    q = g(o.Qgaslog) > 0; tq = o.Qgaslog.Time;
    r.starts = sum(diff(double(q(tq >= 3600))) == 1);
    r.fault = max(g(o.Fltlog)); r.lockout = any(g(o.Stlog) == 6);
    R.(SCN{k, 1}) = r;
end

% REQ-TRV-001: the TRVs limit the room temperature (without them the room overheats)
a = R.none; b = R.trv21;
report('REQ-TRV-001', a.room(end) > 22.5 && b.room(end) <= 21.0 && b.room(end) >= 21.0 - xptrv && max(b.room) <= 21.0 + 0.05, ...
    sprintf('room after 4 h: %.2f degC without TRVs, %.2f degC with TRVs set to 21 degC (P-band %.0f K, max %.2f degC)', ...
    a.room(end), b.room(end), xptrv, max(b.room)));

% REQ-TRV-002: with closed TRVs the boiler return is the bypass water (flow temperature), not the cold radiators
c = R.closed; w = c.tf >= 600;
e = max(abs(c.Tret(w) - c.Tf(w)));
report('REQ-TRV-002', e <= 0.2, sprintf('TRVs closed: |Tret - Tflow| <= %.3f K after 600 s (bypass return)', e));

% REQ-TRV-003: no fault and no lockout with partly or fully closed TRVs
ok = all([R.none.fault, R.trv21.fault, R.closed.fault] == 0) && ~any([R.none.lockout, R.trv21.lockout, R.closed.lockout]);
report('REQ-TRV-003', ok, sprintf('no fault, no lockout: without TRVs, TRVs at 21 degC, TRVs closed (burner starts in the last 3 h: %d, %d, %d)', ...
    R.none.starts, R.trv21.starts, R.closed.starts));

% REQ-TRV-004: without radiator flow the radiators only give off the heat stored in them: the room cools like an
% unheated house, Troom = Tout + (Tamb - Tout) exp(-t / (Croom/UAh)), within 0.5 K
tau = Croom / UAh;
Tfree = Toutdoor + (Tamb - Toutdoor) * exp(-T_STOP / tau);
report('REQ-TRV-004', abs(c.room(end) - Tfree) <= 0.5 && c.room(end) >= Tfree, ...
    sprintf('TRVs closed: room %.2f degC after 4 h, unheated house %.2f degC (difference = heat stored in the radiators)', c.room(end), Tfree));
fprintf('info  mean return 1 ... 4 h: %.1f degC without TRVs, %.1f degC with TRVs at 21 degC (bypass water raises it)\n\n', ...
    mean(R.none.Tret(R.none.tf >= 3600)), mean(R.trv21.Tret(R.trv21.tf >= 3600)));

function report(id, ok, text)
if ok, s = 'PASS'; else, s = 'FAIL'; end
fprintf('%s  %s  %s\n', s, id, text);
end
