% test_pump.m
% MIL test: modulating pump (PumpSpeed block, Bosch service function 3-d1), REQ-PM-001 ... REQ-PM-005.
% pumpmod = 0: full speed when the pump runs; pumpmod = 1: speed proportional to the burner power in CH mode.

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
ch = m == 1 & p > 0 & t > 1;
e2 = max(abs(s(ch) - expect(ch)));
off = ch & Qg == 0;
report('REQ-PM-002', e2 < 1e-3 && all(s(off) == pmin) && min(s(ch)) >= pmin && max(s(ch)) <= 1, ...
    sprintf('pumpmod = 1, CH mode: speed = pmin + (1 - pmin) * power fraction (max error %.1e), %d samples with the burner off at pmin = %.1f', e2, sum(off), pmin));
dhw = m == 2;
report('REQ-PM-003', any(dhw) && all(s(dhw) == 1), sprintf('pumpmod = 1, DHW mode: full speed in all %d samples', sum(dhw)));
report('REQ-PM-004', max(g(o.Fltlog)) == 0 && all(g(o.Stlog) ~= 6), ...
    sprintf('pumpmod = 1: no circulation fault at minimum speed (max fault %d, no lockout)', max(g(o.Fltlog))));

% ===== REQ-PM-005: benefit at part load (heating curve, outdoor 10 degC, 2 h, evaluated after 30 min) =====
R = zeros(2, 4);
for pm = [0 1]
    init_params; pumpmod = pm; hcmode = 2; Toutdoor = 10; Toutamp = 0;
    o = sim('boiler_system', 'StopTime', '7200');
    w = @(x) x.Time >= 1800;
    Tr = g(o.Tretlog); Qh = g(o.Qheatlog); Qg = g(o.Qgaslog); s = g(o.Pumpspdlog);
    R(pm + 1, :) = [mean(Tr(w(o.Tretlog))), ...
        trapz(o.Qheatlog.Time(w(o.Qheatlog)), Qh(w(o.Qheatlog))) / trapz(o.Qgaslog.Time(w(o.Qgaslog)), Qg(w(o.Qgaslog))), ...
        trapz(o.Pumpspdlog.Time(w(o.Pumpspdlog)), Ppump * s(w(o.Pumpspdlog)).^3) / 3600, max(g(o.Fltlog))];
end
fprintf('info  [part load] full speed: Tret %.2f degC, efficiency %.4f, pump %.1f Wh; modulating: Tret %.2f degC, efficiency %.4f, pump %.1f Wh\n', ...
    R(1, 1), R(1, 2), R(1, 3), R(2, 1), R(2, 2), R(2, 3));
report('REQ-PM-005', R(1, 1) - R(2, 1) >= 1.0 && R(2, 2) >= R(1, 2) && R(2, 3) <= 0.5 * R(1, 3) && all(R(:, 4) == 0), ...
    sprintf('modulating pump: return %.2f K lower, efficiency +%.2f %%, pump energy %.0f %% lower (pump power ~ speed^3, assumption)', ...
    R(1, 1) - R(2, 1), 100 * (R(2, 2) - R(1, 2)), 100 * (1 - R(2, 3) / R(1, 3))));
fprintf('\n');

function report(id, ok, text)
if ok, s = 'PASS'; else, s = 'FAIL'; end
fprintf('%s  %s  %s\n', s, id, text);
end
