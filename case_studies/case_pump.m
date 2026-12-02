% case_pump.m
% Case study 6: how far can the pump energy go down without losing comfort or burner efficiency?
% The pump speed (flow) is chosen by a rule in the control software (PumpSpeed block):
%   pumpmod 0 full speed, 1 proportional to the burner power (Bosch 3-d1), 2 PI on the flow-return
%   difference (target dTpump). Modes 1 and 2 run at full speed while the burner is at minimum power.
% Room compensation (hcmode 3) keeps the room at its setpoint in every run, so the energy numbers are compared
% at equal comfort (with the heating curve alone a lower flow would only make the house colder).
% Two days: spring (outdoor 14 degC, load below the minimum burner power) and winter (0 degC).
% 10 h simulated, the last 6 h evaluated and scaled to a day. Pump power = Ppump0 + (Ppump - Ppump0) * speed^npump (3 W + 42 W x speed^2, conservative assumption).
T_STOP = 10 * 3600; T_EVAL = 4 * 3600;
V = {
 'full speed',               'pumpmod = 0;'
 'proportional to power',    'pumpmod = 1;'
 'delta-T 5 K',              'pumpmod = 2; dTpump = 5;'
 'delta-T 10 K',             'pumpmod = 2; dTpump = 10;'
 'delta-T 15 K',             'pumpmod = 2; dTpump = 15;'
 'delta-T 10 K, min 30 %',   'pumpmod = 2; dTpump = 10; pmin = 0.3;'
};
Tout = [14 0];
n = size(V, 1);
R = nan(n, 8, numel(Tout));   % pump Wh/day, gas kWh/day, room min, room max, mean Tret, efficiency, starts/day, fault
for d = 1:numel(Tout)
    for k = 1:n
        init_params; hcmode = 3; Toutdoor = Tout(d); Toutamp = 0;
        eval(V{k, 2});
        o = sim('boiler_system', 'StopTime', num2str(T_STOP));
        g = @(x) squeeze(x.Data); w = @(x) x.Time >= T_EVAL; sc = 24 * 3600 / (T_STOP - T_EVAL);
        s = g(o.Pumpspdlog); q = g(o.Qgaslog); qh = g(o.Qheatlog); tr = g(o.Trlog); tret = g(o.Tretlog);
        ws = w(o.Pumpspdlog); wq = w(o.Qgaslog); wh = w(o.Qheatlog);
        R(k, :, d) = [trapz(o.Pumpspdlog.Time(ws), pumppower(s(ws))) / 3600 * sc, ...
                      trapz(o.Qgaslog.Time(wq), q(wq)) / 3.6e6 * sc, min(tr(w(o.Trlog))), max(tr(w(o.Trlog))), ...
                      mean(tret(w(o.Tretlog))), trapz(o.Qheatlog.Time(wh), qh(wh)) / trapz(o.Qgaslog.Time(wq), q(wq)), ...
                      sum(diff(double(q(wq) > 0)) == 1) * sc, max(g(o.Fltlog))];
        fprintf('%2d degC  %-24s pump %5.0f Wh/day | gas %5.1f kWh/day | room %.2f ... %.2f degC | Tret %.1f degC | efficiency %.4f | starts %4.0f/day | fault %d\n', ...
            Tout(d), V{k, 1}, R(k, :, d));
    end
end
names = V(:, 1);
save(fullfile('docs', 'case_pump.mat'), 'R', 'names', 'Tout');
plot_case_pump;
