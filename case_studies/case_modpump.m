% case_modpump.m
% Case study 2: pump speed strategies over a whole winter day, from a cold house to steady operation.
% Scenario: outdoor 0 degC, house and water start at 10 degC (boiler off for a long time), room setpoint 21 degC
% with room compensation (hcmode 3), 12 h. Strategies: full speed (pumpmod 0), proportional to the burner power
% (pumpmod 1, Bosch 3-d1), delta-T control 10 K (pumpmod 2).
% KPIs per phase: heat-up (0 h until the room reaches 20.5 degC) and steady operation (last 4 h): time to 20.5 degC,
% pump energy, gas, burner starts, pump starts. Pump power = pumppower(speed) from init_params
% (3 W + 42 W x speed^2, assumption). Water flow = speed x mdot (15 L/min at full speed).
% Writes docs/case_modpump.mat and docs/case_modpump.png.
T_STOP = 12 * 3600; T_STEADY = 8 * 3600;
V = {'full speed', 'pumpmod = 0;'; 'proportional (Bosch 3-d1)', 'pumpmod = 1;'; 'delta-T 10 K', 'pumpmod = 2; dTpump = 10;'};
D = cell(size(V, 1), 1); K = nan(size(V, 1), 9);
for k = 1:size(V, 1)
    init_params; hcmode = 3; Toutdoor = 0; Toutamp = 0; Tamb = 10; T_amb = 10;
    eval(V{k, 2});
    o = sim('boiler_system', 'StopTime', num2str(T_STOP));
    g = @(x) squeeze(x.Data);
    d.ts = o.Pumpspdlog.Time; d.s = g(o.Pumpspdlog); d.P = pumppower(d.s); d.flow = d.s * mdot * 60;
    d.tr = o.Trlog.Time; d.Troom = g(o.Trlog);
    d.tf = o.Tlog.Time; d.Tflow = g(o.Tlog); d.tt = o.Tretlog.Time; d.Tret = g(o.Tretlog);
    d.tq = o.Qheatlog.Time; d.Qheat = g(o.Qheatlog); d.tg = o.Qgaslog.Time; d.Qgas = g(o.Qgaslog);
    D{k} = d;
    i = find(d.Troom >= 20.5, 1); if isempty(i), tup = Inf; else, tup = d.tr(i); end
    E = @(t, y, a, b) trapz(t(t >= a & t <= b), y(t >= a & t <= b)) / 3600;
    starts = @(t, y, a, b) sum(diff(double(y(t >= a & t <= b) > 0)) == 1);
    K(k, :) = [tup / 3600, E(d.ts, d.P, 0, tup), E(d.tg, d.Qgas, 0, tup) / 1000, starts(d.tg, d.Qgas, 0, tup), ...
               E(d.ts, d.P, T_STEADY, T_STOP), E(d.tg, d.Qgas, T_STEADY, T_STOP) / 1000, starts(d.tg, d.Qgas, T_STEADY, T_STOP), ...
               starts(d.ts, d.s, 0, T_STOP), max(g(o.Fltlog))];
    fprintf(['%-26s heat-up to 20.5 degC %.2f h: pump %.0f Wh, gas %.1f kWh, burner starts %d | ' ...
             'steady (last 4 h): pump %.0f Wh, gas %.2f kWh, burner starts %d | pump starts %d | fault %d\n'], V{k, 1}, K(k, :));
end
names = V(:, 1);
save(fullfile('docs', 'case_modpump.mat'), 'D', 'K', 'names', 'T_STOP', 'T_STEADY');
plot_case_modpump;
