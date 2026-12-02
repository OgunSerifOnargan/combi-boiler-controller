% case_robustness.m
% Case study 4: robustness of the heating and hot water control against plant uncertainty, present gains and
% the gains found by case_tuning.m. Seven plant parameters vary by +/-30 % at the same time (Latin hypercube,
% 24 plants, fixed seed): Chx, Crad, mdot, Krad, UAh, Gphe, tauntc.
% Checked per plant and gain set: CH cold start 20 -> 60 degC (settling, overshoot), CH setpoint step
% 50 -> 65 degC (settling, overshoot), DHW tap 8 -> 10 L/min (time to 44.9 degC, overshoot, dip), faults.
% A gain set is accepted when the requirement limits hold on every plant (REQ-CH-001/002/005, DHW-002/003/004).

S = load(fullfile('docs', 'case_tuning.mat'));
G = {'present', S.ch0, S.dhw0; 'retuned', S.ch1, S.dhw1};
names = {'Chx', 'Crad', 'mdot', 'Krad', 'UAh', 'Gphe', 'tauntc'};
N = 24; rng(7);
F = zeros(N, numel(names));
for j = 1:numel(names), F(:, j) = 0.7 + 0.6 * ((randperm(N)' - rand(N, 1)) / N); end   % Latin hypercube 0.7 ... 1.3

M = nan(N, 8, 2);   % settle1 over1 settle2 over2 reach over dip fault
for g = 1:2
    for k = 1:N
        set = @() setparams(F(k, :), names, G{g, 2}, G{g, 3});
        set(); evalin('base', 'tset = 60; tsetinit = 60; tsetfinal = 60; tstep = 200;');
        o = sim('boiler_system', 'StopTime', '1200'); t = o.Tlog.Time; T = squeeze(o.Tlog.Data);
        f1 = max(squeeze(o.Fltlog.Data));
        M(k, 1:2, g) = [settle(t, T, 60, 0), max(T) - 60];
        set(); evalin('base', 'tset = 65; tsetinit = 50; tsetfinal = 65; tstep = 400;');
        o = sim('boiler_system', 'StopTime', '1200'); t = o.Tlog.Time; T = squeeze(o.Tlog.Data); a = t >= 400;
        f2 = max(squeeze(o.Fltlog.Data));
        M(k, 3:4, g) = [settle(t(a), T(a), 65, 400), max(T(a)) - 65];
        set(); evalin('base', 'ttapon = 300; ftapset = 8; tflowstep = 420; dflow = 2; ttapoff = 600;');
        o = sim('boiler_system', 'StopTime', '600'); t = o.Tdhwlog.Time; T = squeeze(o.Tdhwlog.Data);
        pre = t >= 300 & t < 420; post = t >= 420; i = find(pre & T >= 44.9, 1);
        if isempty(i), r = Inf; else, r = t(i) - 300; end
        M(k, 5:8, g) = [r, max(T(pre)) - 45, 45 - min(T(post)), max([f1 f2 max(squeeze(o.Fltlog.Data))])];
        fprintf('%-7s plant %2d: CH settle %5.1f s over %5.2f K | step %5.1f s over %5.2f K | DHW %5.1f s over %5.2f K dip %4.2f K | fault %d\n', ...
            G{g, 1}, k, M(k, :, g));
    end
end
lim = [400 0.5 200 0.5 40 1.0 2.0 0];
for g = 1:2
    viol = sum(M(:, :, g) > lim, 1);
    fprintf('\n%s gains: %d of %d plants meet every limit; worst: CH settle %.0f s, CH over %.2f K, step %.0f s, step over %.2f K, DHW %.1f s, over %.2f K, dip %.2f K, faults %d\n', ...
        G{g, 1}, sum(all(M(:, :, g) <= lim, 2)), N, max(M(:, :, g)));
    fprintf('  violations per KPI: %s\n', mat2str(viol));
end
save(fullfile('docs', 'case_robustness.mat'), 'M', 'F', 'names', 'G', 'lim');

function setparams(f, names, ch, dhw)
evalin('base', 'init_params;');
for j = 1:numel(names), assignin('base', names{j}, f(j) * evalin('base', names{j})); end
evalin('base', 'ndeb = round(tdeb/Tsch);');
assignin('base', 'Kpch', ch(1)); assignin('base', 'Kich', ch(2));
assignin('base', 'Kpdhw', dhw(1)); assignin('base', 'Kidhw', dhw(2));
end

function ts = settle(t, T, sp, t0)
k = find(abs(T - sp) > 1.0, 1, 'last');
if isempty(k), ts = 0; elseif k == numel(T), ts = Inf; else, ts = t(k) - t0; end
end
