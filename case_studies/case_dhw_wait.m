% case_dhw_wait.m
% Case study 1, the user's question: "I open the hot water tap. After how many seconds does hot water come?"
% One controlled experiment per setting: summer, heating off, the boiler has stood idle for 3 h, then the tap is
% opened at 6 L/min for 3 min. Measured: time from opening the tap until the water at the tap reaches 40 degC.
% Eco + demand: the user opens the tap for 2 s one minute before (the demand signal of this setting).
% Tap next to the boiler (0.5 L of pipe) and a distant bathroom (2 L). Writes docs/case_dhw_wait.mat.
T_OPEN = 3 * 3600; FLOW = 6; DUR = 180; Tuse = 40;
modes = {'comfort', 0; 'eco', 1; 'eco + demand', 2}; Vpipes = [0.5 2.0];
Wt = nan(3, numel(Vpipes));
for j = 1:numel(Vpipes)
    for k = 1:3
        tp = [0 0];
        if modes{k, 2} == 2, tp = [tp; T_OPEN - 60, 8; T_OPEN - 58, 0]; end %#ok<AGROW>
        tp = [tp; T_OPEN, FLOW; T_OPEN + DUR, 0; T_OPEN + DUR + 10, 0]; %#ok<AGROW>
        init_params;
        chen = 0; chenend = 0; Toutdoor = 20; Toutamp = 0;
        dhwcomfort = modes{k, 2}; dhwcomfortend = dhwcomfort; tapprofile = tp; Vpipe = Vpipes(j);
        o = sim('boiler_system', 'StopTime', num2str(T_OPEN + DUR));
        t = o.Ttaplog.Time; T = squeeze(o.Ttaplog.Data);
        i = find(t >= T_OPEN & T >= Tuse, 1);
        if ~isempty(i), Wt(k, j) = t(i) - T_OPEN; end
        fprintf('pipe %.1f L  %-13s hot water (40 degC) %.1f s after opening the tap, fault %d\n', Vpipes(j), modes{k, 1}, Wt(k, j), max(squeeze(o.Fltlog.Data)));
    end
end
save(fullfile('docs', 'case_dhw_wait.mat'), 'Wt', 'modes', 'Vpipes', 'FLOW', 'T_OPEN', 'Tuse');
