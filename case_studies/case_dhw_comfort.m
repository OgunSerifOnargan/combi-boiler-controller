% case_dhw_comfort.m
% Case study: hot water comfort versus energy. One summer day (heating off, hot water only) with a tapping
% profile, simulated with the three settings of the eco button (Bosch Condens 5000 W installation manual,
% 6 720 644 143, section 8.9):
%   comfort       "The appliance is held constantly at the set temperature ... will switch on at intervals,
%                  even if no hot water is being drawn."          -> preheat of the plate heat exchanger (Tkeepon/off)
%   eco           "The water is not heated up until a hot water tap is turned on."
%   eco + demand  "Briefly turning a hot water tap on and then off signals demand ..." -> a 2 s tap opening
%                  one minute before the two showers
% KPIs per draw: waiting time until 40 degC at the tap (Ttap, Pipe model: Npipe segments with water transport
% and heat loss, so a pipe still warm from an earlier draw shortens the wait) and the water run off meanwhile,
% for two pipe volumes (0.5 L: tap next to the boiler, about 4 m of 15 mm copper; 2 L: distant bathroom,
% about 15 m), plus the gas energy and the burner starts of the day (6 simulations of 24 h).
% The profile is inspired by the idea of the EU tapping cycles (several draws of different size over a day);
% it is not a standard tapping cycle and no compliance is claimed. All plant values are model assumptions.

Vpipes = [0.5 2.0];   % L, water in the pipe from the boiler to the tap: near tap, distant bathroom (assumption)
Tuse  = 40;       % degC, "hot water has arrived" at the tap
% draws: start [h], duration [min], flow [L/min], name
draws = {
     7.00, 5.0, 8, 'shower'
     7.50, 0.5, 4, 'hand wash'
     8.00, 0.5, 4, 'hand wash'
    12.50, 3.0, 6, 'dishes'
    15.00, 0.5, 4, 'hand wash'
    18.00, 0.5, 4, 'hand wash'
    19.00, 3.0, 6, 'dishes'
    21.50, 5.0, 8, 'shower'
};
nd = size(draws, 1);
modes = {'comfort', 0; 'eco', 1; 'eco + demand', 2};
T_STOP = 24 * 3600;

np = numel(Vpipes);
K = struct('wait', zeros(3, nd, np), 'waste', zeros(3, nd, np), 'gas', zeros(3, np), 'starts', zeros(3, np), 'fault', zeros(3, np));
for j = 1:np
for k = 1:3
    % tap flow table [s, L/min], held between the rows
    tp = [0 0];
    for d = 1:nd
        t0 = draws{d, 1} * 3600;
        if modes{k, 2} == 2 && strcmp(draws{d, 4}, 'shower')
            tp = [tp; t0 - 60, 8; t0 - 58, 0];          %#ok<AGROW> demand signal: 2 s opening one minute before
        end
        tp = [tp; t0, draws{d, 3}; t0 + 60 * draws{d, 2}, 0]; %#ok<AGROW>
    end
    tp = [tp; T_STOP + 1, 0]; %#ok<AGROW>

    init_params;
    chen = 0; chenend = 0;                      % summer: heating off, hot water only
    Toutdoor = 20; Toutamp = 0;                 % summer day (the house stays warm, the primary water does not cool down)
    dhwcomfort = modes{k, 2}; dhwcomfortend = dhwcomfort;
    tapprofile = tp;
    Vpipe = Vpipes(j);
    o = sim('boiler_system', 'StopTime', num2str(T_STOP));

    tT = o.Ttaplog.Time; Tt = squeeze(o.Ttaplog.Data);
    tq = o.Qgaslog.Time; q = squeeze(o.Qgaslog.Data);
    for d = 1:nd
        t0 = draws{d, 1} * 3600; t1 = t0 + 60 * draws{d, 2}; f = draws{d, 3};
        i = find(tT >= t0 & tT <= t1 & Tt >= Tuse, 1);
        if isempty(i), w = t1 - t0; else, w = tT(i) - t0; end
        K.wait(k, d, j) = w;
        K.waste(k, d, j) = f / 60 * w;
        if modes{k, 2} == 2 && strcmp(draws{d, 4}, 'shower')
            K.waste(k, d, j) = K.waste(k, d, j) + 8 * 2 / 60;   % the 2 s demand pulse at 8 L/min is water run off too
        end
    end
    K.gas(k, j) = trapz(tq, q) / 3.6e6;
    K.starts(k, j) = sum(diff(double(q > 0)) == 1);
    K.fault(k, j) = max(squeeze(o.Fltlog.Data));
    fprintf('pipe %.1f L %-13s gas %.3f kWh/day, %d burner starts, max fault %d, waiting %.0f s, %.1f L run off (day total)\n', ...
        Vpipes(j), modes{k, 1}, K.gas(k, j), K.starts(k, j), K.fault(k, j), sum(K.wait(k, :, j)), sum(K.waste(k, :, j)));
end
end

% ---- table per draw ----
for j = 1:np
    fprintf('\npipe %.1f L\n%-6s %-10s %5s | %-21s | %-21s | %-21s\n', Vpipes(j), 'time', 'draw', 'L/min', 'comfort wait/water', 'eco wait/water', 'eco+demand wait/water');
    for d = 1:nd
        fprintf('%5.2fh %-10s %5d |', draws{d, 1}, draws{d, 4}, draws{d, 3});
        for k = 1:3, fprintf(' %6.1f s / %5.2f L   |', K.wait(k, d, j), K.waste(k, d, j)); end
        fprintf('\n');
    end
end

save(fullfile('docs', 'case_dhw_comfort.mat'), 'K', 'draws', 'modes', 'Vpipes', 'Tuse');
plot_case_dhw_comfort;
fprintf('\nFigure written to docs/case_dhw_comfort.png\n');
