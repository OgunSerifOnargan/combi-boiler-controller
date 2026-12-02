% tuning_dhw_metrics.m
% KPIs of the hot water loop for the gains K = [Kpdhw Kidhw] (used by case_tuning.m and case_tuning_adopted.m).
function m = tuning_dhw_metrics(K)
% winter: CH on, tap 8 L/min at 300 s, step to 10 L/min at 420 s, closed at 600 s
evalin('base', 'init_params;');
assignin('base', 'Kpdhw', K(1)); assignin('base', 'Kidhw', K(2));
evalin('base', 'ttapon = 300; ftapset = 8; tflowstep = 420; dflow = 2; ttapoff = 600;');
o = sim('boiler_system', 'StopTime', '600');
t = o.Tdhwlog.Time; T = squeeze(o.Tdhwlog.Data); set = evalin('base', 'Tdhwset');
pre = t >= 300 & t < 420; post = t >= 420; tap = t >= 300;
m.t1 = t; m.T1 = T;
i = find(pre & T >= set - 0.1, 1); if isempty(i), m.reach1 = Inf; else, m.reach1 = t(i) - 300; end
m.over1 = max(T(pre)) - set;
m.dip1 = set - min(T(post));
m.itae1 = trapz(t(tap), (t(tap) - 300) .* abs(T(tap) - set));
% summer cold start: CH off, tap 8 L/min at 300 s
evalin('base', 'init_params;');
assignin('base', 'Kpdhw', K(1)); assignin('base', 'Kidhw', K(2));
evalin('base', 'chen = 0; chenend = 0; ttapon = 300; ftapset = 8;');
o = sim('boiler_system', 'StopTime', '500');
t = o.Tdhwlog.Time; T = squeeze(o.Tdhwlog.Data); tap = t >= 300;
m.t2 = t; m.T2 = T;
i = find(tap & T >= set - 0.1, 1); if isempty(i), m.reach2 = Inf; else, m.reach2 = t(i) - 300; end
m.over2 = max(T(tap)) - set;
m.itae2 = trapz(t(tap), (t(tap) - 300) .* abs(T(tap) - set));
end

