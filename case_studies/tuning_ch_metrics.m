% tuning_ch_metrics.m
% KPIs of the heating loop for the gains K = [Kpch Kich] (used by case_tuning.m and case_tuning_adopted.m).
function m = tuning_ch_metrics(K)
% cold start 20 -> 60 degC
evalin('base', 'init_params;');
assignin('base', 'Kpch', K(1)); assignin('base', 'Kich', K(2));
evalin('base', 'tset = 60; tsetinit = 60; tsetfinal = 60; tstep = 200;');
o = sim('boiler_system', 'StopTime', '1200');
t = o.Tlog.Time; T = squeeze(o.Tlog.Data);
m.t1 = t; m.T1 = T;
m.settle1 = settle(t, T, 60, 0);
m.over1 = max(T) - 60;
m.sserr = abs(T(end) - 60);
m.itae1 = trapz(t, t .* abs(T - 60));
% setpoint step 50 -> 65 degC at 400 s
evalin('base', 'init_params;');
assignin('base', 'Kpch', K(1)); assignin('base', 'Kich', K(2));
evalin('base', 'tset = 65; tsetinit = 50; tsetfinal = 65; tstep = 400;');
o = sim('boiler_system', 'StopTime', '1200');
t = o.Tlog.Time; T = squeeze(o.Tlog.Data); a = t >= 400;
m.t2 = t; m.T2 = T;
m.settle2 = settle(t(a), T(a), 65, 400);
m.over2 = max(T(a)) - 65;
m.itae2 = trapz(t(a), (t(a) - 400) .* abs(T(a) - 65));
% low load 35 degC
evalin('base', 'init_params;');
assignin('base', 'Kpch', K(1)); assignin('base', 'Kich', K(2));
evalin('base', 'tset = 35; tsetinit = 35; tsetfinal = 35;');
o = sim('boiler_system', 'StopTime', '3600');
t = o.Tlog.Time; T = squeeze(o.Tlog.Data); Q = squeeze(o.Qlog.Data); late = t >= 600;
m.dev3 = max(abs(T(late) - 35));
m.starts3 = sum(diff([0; double(Q > 0)]) == 1);
m.iae3 = trapz(t(late), abs(T(late) - 35));
end


function ts = settle(t, T, sp, t0)
k = find(abs(T - sp) > 1.0, 1, 'last');
if isempty(k), ts = 0; elseif k == numel(T), ts = Inf; else, ts = t(k) - t0; end
end

