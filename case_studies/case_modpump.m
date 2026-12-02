% case_modpump.m
% Case study 2: modulating pump (pumpmod 1, Bosch 3-d1) against full speed, at equal comfort.
% Same scenario as REQ-PM-005: room compensation (hcmode 3) holds the room, outdoor 0 degC (the burner modulates),
% 6 h. Pump power = pumppower(speed) from init_params (3 W + 42 W x speed^2, assumption).
% Writes docs/case_modpump.mat and docs/case_modpump.png.
T_STOP = 6 * 3600; T_EVAL = 2 * 3600;
D = struct();
for pm = [0 1]
    init_params; pumpmod = pm; hcmode = 3; Toutdoor = 0; Toutamp = 0;
    o = sim('boiler_system', 'StopTime', num2str(T_STOP));
    g = @(x) squeeze(x.Data);
    k = sprintf('p%d', pm);
    D.(k).ts = o.Pumpspdlog.Time; D.(k).s = g(o.Pumpspdlog); D.(k).P = pumppower(D.(k).s);
    D.(k).tr = o.Trlog.Time; D.(k).Tr = g(o.Trlog);
    D.(k).tg = o.Qgaslog.Time; D.(k).Qg = g(o.Qgaslog);
    w = D.(k).ts >= T_EVAL; wg = D.(k).tg >= T_EVAL;
    fprintf('pumpmod %d: pump %.1f Wh (last 4 h), gas %.2f kWh, room %.2f degC\n', pm, ...
        trapz(D.(k).ts(w), D.(k).P(w)) / 3600, trapz(D.(k).tg(wg), D.(k).Qg(wg)) / 3.6e6, mean(D.(k).Tr(D.(k).tr >= T_EVAL)));
end
save(fullfile('docs', 'case_modpump.mat'), 'D', 'T_EVAL', 'T_STOP');
plot_case_modpump;
