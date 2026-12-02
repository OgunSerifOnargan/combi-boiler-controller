% test_mode.m
% MIL test: mode manager (ModeManager chart in boiler_system.slx), REQ-MM-001 ... REQ-MM-007.
% Modes (modelog): 0 Standby, 1 CH, 2 DHW, 3 Frost, 4 AntiSeize.
% User panel (Step blocks): chen, dhwen; heating demand chdem from CHDemand (hcmode 1/2/3).

fprintf('\n');
g = @(x, t) interp1(x.Time, double(squeeze(x.Data(:, 1))), t, 'previous');

% ===== REQ-MM-001: default settings: CH mode from the first sample, the burner gets the CH request =====
init_params;
o = sim('boiler_system', 'StopTime', '200');
m = squeeze(o.modelog.Data);
vCH = max(squeeze(o.vlog.Data));
report('REQ-MM-001', all(m == 1), sprintf('chen = 1, dhwen = 1, tap closed: mode 1 (CH) in %d of %d samples', sum(m == 1), numel(m)));

% ===== REQ-MM-002: DHW priority: tap open in CH mode -> DHW within 0.2 s, valve to DHW in tvalve; back to CH =====
init_params; ttapon = 300; ttapoff = 600;
o = sim('boiler_system', 'StopTime', '700');
tm = o.modelog.Time; m = round(squeeze(o.modelog.Data));
t2 = tm(find(tm >= 300 & m == 2, 1));
t1 = tm(find(tm >= 600 & m == 1, 1));
tv = o.vlog.Time; v = squeeze(o.vlog.Data);
tv1 = tv(find(tv >= 300 & v >= 1 - 1e-9, 1));
tv0 = tv(find(tv >= 600 & v <= 1e-9, 1));
ok = (t2 - 300 <= 0.2) && (t1 - 600 <= 0.2) && abs(tv1 - t2 - tvalve) <= 0.2 && abs(tv0 - t1 - tvalve) <= 0.2 ...
     && g(o.Fltlog, 700) == 0;
report('REQ-MM-002', ok, sprintf(['tap 300 ... 600 s: DHW after %.1f s, valve at DHW after %.1f s more; ' ...
    'CH again after %.1f s, valve back after %.1f s more (tvalve %.0f s), no fault'], t2 - 300, tv1 - t2, t1 - 600, tv0 - t1, tvalve));

% ===== REQ-MM-003: CH off (chen = 0): Standby, no burner, no pump; hot water still works =====
init_params; chen = 0; chenend = 0; ttapon = 300; ttapoff = 600;
o = sim('boiler_system', 'StopTime', '700');
tm = o.modelog.Time; m = round(squeeze(o.modelog.Data));
tq = o.Qgaslog.Time; q = squeeze(o.Qgaslog.Data);
tp = o.Pumplog.Time; p = squeeze(o.Pumplog.Data);
pre = tq < 300; preP = tp < 300;
tD = o.Tdhwlog.Time; D = squeeze(o.Tdhwlog.Data);
iD = find(tD >= 300 & D >= Tdhwset - 0.1, 1);
ok = all(m(tm < 300) == 0) && max(q(pre)) == 0 && max(p(preP)) == 0 && ~isempty(iD) && any(m(tm >= 300 & tm < 600) == 2) ...
     && all(m(tm >= 610) == 0);
report('REQ-MM-003', ok, sprintf(['chen = 0: Standby, max gas %.0f W and max pump %.0f before the tap; tap at 300 s: DHW, ' ...
    '44.9 degC after %.1f s; Standby after the tap'], max(q(pre)), max(p(preP)), tD(iD) - 300));

% ===== REQ-MM-004: DHW off (dhwen = 0): an open tap does not change the mode, the tap water is not heated =====
init_params; dhwen = 0; dhwenend = 0; ttapon = 300; ttapoff = 1e9;
o = sim('boiler_system', 'StopTime', '600');
m = round(squeeze(o.modelog.Data)); v = squeeze(o.vlog.Data); D = squeeze(o.Tdhwlog.Data);
ok = all(m == 1) && max(v) == 0 && max(D) <= Tamb + 1e-6;
report('REQ-MM-004', ok, sprintf('dhwen = 0, tap open from 300 s: mode always 1 (CH), valve max %.2f, Tdhw max %.2f degC', max(v), max(D)));

% ===== REQ-MM-005: heating curve mode: no heating demand in summer (outdoor >= Tsumoff) =====
init_params; hcmode = 2; Toutdoor = 22; Toutamp = 0;
o = sim('boiler_system', 'StopTime', '300');
m1 = round(squeeze(o.modelog.Data)); q1 = max(squeeze(o.Qgaslog.Data));
init_params; hcmode = 2; Toutdoor = 10; Toutamp = 0;
o = sim('boiler_system', 'StopTime', '300');
m2 = round(squeeze(o.modelog.Data));
ok = all(m1 == 0) && q1 == 0 && all(m2 == 1);
report('REQ-MM-005', ok, sprintf('hcmode 2: outdoor 22 degC -> Standby (max gas %.0f W); outdoor 10 degC -> CH', q1));

% ===== REQ-MM-006: room thermostat (hcmode 3): no demand while the room is warm, demand again below Troomset + dTthon =====
init_params; hcmode = 3; Tamb = 23; Toutdoor = 5; Toutamp = 0;
o = sim('boiler_system', 'StopTime', '1500');
tm = o.modelog.Time; m = round(squeeze(o.modelog.Data));
tr = o.Trlog.Time; Tr = squeeze(o.Trlog.Data);
iC = find(m == 1, 1);
Troom_at = interp1(tr, Tr, tm(iC));
ok = m(1) == 0 && ~isempty(iC) && Troom_at <= Troomset + dTthon + 0.05 && Troom_at >= Troomset + dTthon - 0.2;
report('REQ-MM-006', ok, sprintf('hcmode 3, room starts at 23 degC: Standby, CH at %.0f s with the room at %.2f degC (contact closes at %.1f degC)', ...
    tm(iC), Troom_at, Troomset + dTthon));

% ===== REQ-MM-007: frost protection with CH and DHW off =====
init_params; chen = 0; chenend = 0; dhwen = 0; dhwenend = 0; Tamb = 3; Toutdoor = -10; Toutamp = 0;
o = sim('boiler_system', 'StopTime', '600');
tm = o.modelog.Time; m = round(squeeze(o.modelog.Data));
iF = find(m == 3, 1); iS = find(tm > tm(iF) & m == 0, 1);
TfS = g(o.Tlog, tm(iS));
ok = ~isempty(iF) && tm(iF) <= 0.2 && ~isempty(iS) && TfS >= Tfroff - 0.5 && max(squeeze(o.Qgaslog.Data)) > 0;
report('REQ-MM-007', ok, sprintf('chen = dhwen = 0, water at 3 degC: Frost at %.1f s (burner on), Standby at %.0f s with Tflow %.1f degC (end at %d degC reading)', ...
    tm(iF), tm(iS), TfS, Tfroff));

% ===== REQ-MM-008: anti-seizing after a long time without pump operation (time scaled: tas = 300 s) =====
init_params; chen = 0; chenend = 0; tas = 300; nas = round(tas/Tsch);
o = sim('boiler_system', 'StopTime', '700');
tm = o.modelog.Time; m = round(squeeze(o.modelog.Data));
iA = find(m == 4, 1); iE = find(tm > tm(iA) & m ~= 4, 1);
tp = o.Pumplog.Time; p = squeeze(o.Pumplog.Data);
pumpOn = all(p(tp > tm(iA) + 0.2 & tp < tm(iE) - 0.2) == 1);
vv = squeeze(o.vlog.Data); vmin = min(vv(o.vlog.Time > 10)); vend = g(o.vlog, 700);   % valve rests at DHW (1)
ok = ~isempty(iA) && abs(tm(iA) - tas) <= 0.15 && abs(tm(iE) - tm(iA) - tasrun) <= 0.2 && pumpOn && vmin == 0 && vend == 1 ...
     && sum(diff(double(m == 4)) == 1) == 2;
report('REQ-MM-008', ok, sprintf('Standby, tas = %d s: AntiSeize at %.1f s for %.1f s, pump on: %d, valve from the rest position (DHW) to %.2f and back to %.2f; %d runs in 700 s', ...
    tas, tm(iA), tm(iE) - tm(iA), pumpOn, vmin, vend, sum(diff(double(m == 4)) == 1)));

% ===== REQ-MM-012: valve rest position DHW in Standby, CH in CH mode (data of the MM-001 and MM-008 runs) =====
vS = vv(o.vlog.Time > 10 & o.vlog.Time < tas - 1);          % Standby before the anti-seizing run
report('REQ-MM-012', all(vS == 1) && vend == 1 && vCH == 0, ...
    sprintf('valve in Standby (heating off) %.2f ... %.2f (rest position DHW = 1), in CH mode max %.2f', min(vS), max(vS), vCH));

% ===== REQ-MM-009: comfort (eco button off): the plate heat exchanger is kept warm without a tap =====
init_params; chen = 0; chenend = 0; dhwcomfort = 0; dhwcomfortend = 0;
o = sim('boiler_system', 'StopTime', '10800');
tm = o.modelog.Time; m = round(squeeze(o.modelog.Data));
tD = o.Tdhwlog.Time; D = squeeze(o.Tdhwlog.Data);
i5 = find(m == 5, 1); e5 = find(tm > tm(i5) & m ~= 5, 1);
starts5 = sum(diff(double(m == 5)) == 1);
Dmin = min(D(tD > tm(e5)));
report('REQ-MM-009', ~isempty(i5) && tm(i5) <= 0.2 && interp1(tD, D, tm(e5)) >= Tkeepoff - 0.2 && Dmin >= Tkeepon - 0.5 && starts5 >= 2, ...
    sprintf('comfort, no tap: Preheat at %.1f s until %.0f s (Tdhw %.1f degC), Tdhw stays >= %.1f degC, %d preheats in 3 h', ...
    tm(i5), tm(e5), interp1(tD, D, tm(e5)), Dmin, starts5));

% ===== REQ-MM-010: eco with demand signal: a short tap opening starts one preheat =====
init_params; chen = 0; chenend = 0; dhwcomfort = 2; dhwcomfortend = 2; ttapon = 300; ttapoff = 302;
o = sim('boiler_system', 'StopTime', '900');
tm = o.modelog.Time; m = round(squeeze(o.modelog.Data));
tD = o.Tdhwlog.Time; D = squeeze(o.Tdhwlog.Data);
i5 = find(m == 5, 1); e5 = find(tm > tm(i5) & m ~= 5, 1);
report('REQ-MM-010', ~isempty(i5) && tm(i5) > 300 && tm(i5) < 303 && interp1(tD, D, tm(e5)) >= Tkeepoff - 0.2 && sum(diff(double(m == 5)) == 1) == 1, ...
    sprintf('eco + demand, tap open 300 ... 302 s: Preheat at %.1f s, ends at %.0f s with Tdhw %.1f degC, one preheat', ...
    tm(i5), tm(e5), interp1(tD, D, tm(e5))));

% ===== REQ-MM-011: eco (default): no preheat =====
init_params; chen = 0; chenend = 0; ttapon = 300; ttapoff = 302;
o = sim('boiler_system', 'StopTime', '900');
m = round(squeeze(o.modelog.Data));
report('REQ-MM-011', ~any(m == 5), sprintf('eco: no Preheat in 900 s, also not after a short tap opening (modes seen: %s)', mat2str(unique(m)')));
fprintf('\n');

function report(id, ok, text)
if ok
    s = 'PASS';
else
    s = 'FAIL';
end
fprintf('%s  %s  %s\n', s, id, text);
end
