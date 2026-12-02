% test_pump.m
% MIL test: pump speed strategies (PumpSpeed block), REQ-PM-001 ... REQ-PM-007.
% pumpmod = 0: full speed when the pump runs; 1: speed proportional to the burner power in CH mode (Bosch 3-d1);
% 2: delta-T control in CH mode. Modes 1 and 2: full speed while the burner runs at minimum power.

fprintf('\n');
g = @(x) squeeze(x.Data);

% ===== REQ-PM-001: pumpmod = 0 keeps the old behaviour (speed = pump command) =====
init_params; tsetinit = 35; tsetfinal = 35;
o = sim('boiler_system', 'StopTime', '900');
d = max(abs(g(o.Pumpspdlog) - g(o.Pumplog)));
report('REQ-PM-001', d == 0, sprintf('pumpmod = 0: speed equals the on/off pump command in every sample (max difference %g)', d));

% ===== REQ-PM-002 / 003 / 004: pumpmod = 1, CH at low load, a tap draw in between =====
init_params; pumpmod = 1; tsetinit = 35; tsetfinal = 35; ttapon = 600; ttapoff = 700;
o = sim('boiler_system', 'StopTime', '900');
t = o.Pumpspdlog.Time; s = g(o.Pumpspdlog); p = g(o.Pumplog);
m = interp1(o.modelog.Time, g(o.modelog), t, 'previous');
% Qout of the chart is not logged: rebuild it from the gas power (Qgas = Qout/etanom in Run, limited)
Qg = interp1(o.Qgaslog.Time, g(o.Qgaslog), t, 'previous');
Qout = min(Qg * etanom, Qmax);
expect = (p > 0) .* (pmin + (1 - pmin) * min(max((Qout - Qmin) / (Qmax - Qmin), 0), 1));
% low-load rule: full speed at minimum power. Qout is rebuilt from the gas power with about 1 W of error, so
% within 1 W of Qmin both rules are accepted.
prop = expect;
expect(p > 0 & Qout > 0 & Qout <= Qmin - 1) = 1;
edge = p > 0 & abs(Qout - Qmin) < 1;
ch = m == 1 & p > 0 & t > 1;
err = abs(s - expect); err(edge) = min(abs(s(edge) - prop(edge)), abs(s(edge) - 1));
e2 = max(err(ch));
off = ch & Qg == 0;
report('REQ-PM-002', e2 < 1e-3 && all(s(off) == pmin) && min(s(ch)) >= pmin && max(s(ch)) <= 1, ...
    sprintf('pumpmod = 1, CH mode: speed = pmin + (1 - pmin) * power fraction, 1 at minimum power (max error %.1e), %d samples with the burner off at pmin = %.1f', e2, sum(off), pmin));
dhw = m == 2;
report('REQ-PM-003', any(dhw) && all(s(dhw) == 1), sprintf('pumpmod = 1, DHW mode: full speed in all %d samples', sum(dhw)));
report('REQ-PM-004', max(g(o.Fltlog)) == 0 && all(g(o.Stlog) ~= 6), ...
    sprintf('pumpmod = 1: no circulation fault at minimum speed (max fault %d, no lockout)', max(g(o.Fltlog))));

% ===== REQ-PM-005: benefit at equal comfort. Room compensation (hcmode 3) holds the room in both runs, so the
% pump energy is compared for the same delivered heat (with the heating curve alone a lower flow only makes the
% house colder). Outdoor 0 degC, load about 4 kW > Qmin (the burner modulates), 6 h, evaluated after 2 h. =====
R = zeros(2, 5);
for pm = [0 1]
    init_params; pumpmod = pm; hcmode = 3; Toutdoor = 0; Toutamp = 0;
    o = sim('boiler_system', 'StopTime', '21600');
    w = @(x) x.Time >= 7200;
    Tr = g(o.Trlog); Qg = g(o.Qgaslog); s = g(o.Pumpspdlog);
    R(pm + 1, :) = [mean(Tr(w(o.Trlog))), trapz(o.Qgaslog.Time(w(o.Qgaslog)), Qg(w(o.Qgaslog))) / 3.6e6, ...
        trapz(o.Pumpspdlog.Time(w(o.Pumpspdlog)), pumppower(s(w(o.Pumpspdlog)))) / 3600, max(g(o.Fltlog)), mean(g(o.Tretlog))];
end
fprintf('info  [equal comfort] full speed: room %.2f degC, gas %.2f kWh, pump %.1f Wh, Tret %.1f degC; modulating: room %.2f degC, gas %.2f kWh, pump %.1f Wh, Tret %.1f degC\n', ...
    R(1, [1 2 3 5]), R(2, [1 2 3 5]));
report('REQ-PM-005', R(2, 3) <= 0.5 * R(1, 3) && abs(R(2, 1) - R(1, 1)) <= 0.2 && abs(R(2, 2) / R(1, 2) - 1) <= 0.01 && all(R(:, 4) == 0), ...
    sprintf('modulating pump at equal comfort: pump energy %.0f %% lower, room %+.2f K, gas %+.2f %% (pump power 3 W + 42 W x speed^2, assumption)', ...
    100 * (1 - R(2, 3) / R(1, 3)), R(2, 1) - R(1, 1), 100 * (R(2, 2) / R(1, 2) - 1)));

% ===== REQ-PM-006: low-load rule, no more burner starts than at full speed (heating curve, outdoor 14 degC) =====
st = zeros(1, 3);
for pm = 0:2
    init_params; pumpmod = pm; hcmode = 2; Toutdoor = 14; Toutamp = 0;
    o = sim('boiler_system', 'StopTime', '10800');
    q = g(o.Qgaslog); w = o.Qgaslog.Time >= 3600;
    st(pm + 1) = sum(diff(double(q(w) > 0)) == 1);
end
report('REQ-PM-006', st(2) <= 1.1 * st(1) && st(3) <= 1.1 * st(1), ...
    sprintf('low load, 2 h: burner starts full speed %d, proportional %d, delta-T %d (limit +10 %% of full speed)', st(1), st(2), st(3)));

% ===== REQ-PM-007: delta-T control holds the flow-return difference =====
init_params; pumpmod = 2; dTpump = 5; hcmode = 2; Toutdoor = -5; Toutamp = 0;
o = sim('boiler_system', 'StopTime', '7200');
t = o.Pumpspdlog.Time; s = g(o.Pumpspdlog);
dT = interp1(o.Tlog.Time, g(o.Tlog), t, 'previous') - interp1(o.Tretlog.Time, g(o.Tretlog), t, 'previous');
act = t >= 3600 & s > pmin & s < 1;                          % PI active and not saturated
e7 = mean(dT(act)) - dTpump;
report('REQ-PM-007', nnz(act) > 0.5 * nnz(t >= 3600) && abs(e7) <= 1.0 && max(g(o.Fltlog)) == 0, ...
    sprintf('pumpmod = 2, dTpump = %g K, outdoor -5 degC: PI active in %.0f %% of the last hour, mean difference %.2f K (target +/- 1 K), speed %.2f ... %.2f', ...
    dTpump, 100 * nnz(act) / nnz(t >= 3600), mean(dT(act)), min(s(t >= 3600)), max(s(t >= 3600))));
fprintf('\n');

function report(id, ok, text)
if ok, s = 'PASS'; else, s = 'FAIL'; end
fprintf('%s  %s  %s\n', s, id, text);
end
