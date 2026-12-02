% case_robustness_chscan.m
% Part of case study 4: CH gains between the present and the retuned set (log scale, a = 0 ... 1) on the same
% 24 plants as case_robustness.m. Looks for the gains with the best settling times that keep the overshoot of
% the cold start and the setpoint step below 0.5 K on the plants.
S = load(fullfile('docs', 'case_tuning.mat')); R = load(fullfile('docs', 'case_robustness.mat'));
A = [0 0.25 0.5 0.75 1.0]; N = size(R.F, 1);
Q = nan(numel(A), N, 4);   % settle1 over1 settle2 over2
for ia = 1:numel(A)
    K = exp((1 - A(ia)) * log(S.ch0) + A(ia) * log(S.ch1));
    for k = 1:N
        setp(R.F(k, :), R.names, K); evalin('base', 'tset = 60; tsetinit = 60; tsetfinal = 60; tstep = 200;');
        o = sim('boiler_system', 'StopTime', '1200'); t = o.Tlog.Time; T = squeeze(o.Tlog.Data);
        Q(ia, k, 1:2) = [settle(t, T, 60, 0), max(T) - 60];
        setp(R.F(k, :), R.names, K); evalin('base', 'tset = 65; tsetinit = 50; tsetfinal = 65; tstep = 400;');
        o = sim('boiler_system', 'StopTime', '1200'); t = o.Tlog.Time; T = squeeze(o.Tlog.Data); a = t >= 400;
        Q(ia, k, 3:4) = [settle(t(a), T(a), 65, 400), max(T(a)) - 65];
    end
    q = squeeze(Q(ia, :, :));
    fprintf('a = %.2f  Kp %6.0f Ki %6.2f: plants ok %2d/%d | worst settle %5.0f / %5.0f s | worst over %.2f / %.2f K | settle > limit %d, over >= 0.5 K %d\n', ...
        A(ia), K(1), K(2), sum(all([q(:,1) <= 400, q(:,2) < 0.5, q(:,3) <= 200, q(:,4) < 0.5], 2)), N, max(q(:,1)), max(q(:,3)), max(q(:,2)), max(q(:,4)), ...
        sum(q(:,1) > 400 | q(:,3) > 200), sum(q(:,2) >= 0.5 | q(:,4) >= 0.5));
end
save(fullfile('docs', 'case_robustness_chscan.mat'), 'A', 'Q');

function setp(f, names, K)
evalin('base', 'init_params;');
for j = 1:numel(names), assignin('base', names{j}, f(j) * evalin('base', names{j})); end
assignin('base', 'Kpch', K(1)); assignin('base', 'Kich', K(2));
end
function ts = settle(t, T, sp, t0)
k = find(abs(T - sp) > 1.0, 1, 'last');
if isempty(k), ts = 0; elseif k == numel(T), ts = Inf; else, ts = t(k) - t0; end
end
