% case_tuning.m
% Case study 3: retuning of the heating (CH) PI and the hot water (DHW) PI on the current plant.
% The gains were chosen by hand at the start of the project; the plant has changed since (standby losses,
% TRVs, modulating pump, return NTC, plate heat exchanger in series with the primary heat exchanger).
% Method: simulation-based optimisation (Nelder-Mead, fminsearch) of log(Kp), log(Ki) for each loop.
%   cost = sum of the ITAE of each scenario, normalised by the ITAE of the present gains
%          + 10 for every violated requirement (penalty)
%   CH  scenarios: cold start 20 -> 60 degC (REQ-CH-001/002/003), setpoint step 50 -> 65 degC (REQ-CH-005),
%                  low load at 35 degC (REQ-CH-006/008)
%   DHW scenarios: winter, tap 8 L/min with a step to 10 L/min (REQ-DHW-002/003/004),
%                  summer cold start (CH off), tap 8 L/min
% The room PI is not retuned: it meets REQ-RM-001 with a large margin (0.16 K of 0.3 K) and every
% evaluation would need a 24 h simulation.
% Results: docs/case_tuning.mat, figure docs/case_tuning.png (plot_case_tuning.m). The gains are not
% changed here; adopting them is a separate step after the robustness check (case_robustness.m).

opts = optimset('Display', 'iter', 'MaxFunEvals', 45, 'TolX', 0.02, 'TolFun', 0.005);

init_params;
ch0 = [Kpch Kich]; dhw0 = [Kpdhw Kidhw];

% ---- CH loop ----
mch0 = tuning_ch_metrics(ch0);
fch = @(x) ch_cost(exp(x), mch0);
xch = fminsearch(fch, log(ch0), opts);
ch1 = exp(xch); mch1 = tuning_ch_metrics(ch1);

% ---- DHW loop ----
mdhw0 = tuning_dhw_metrics(dhw0);
fdhw = @(x) dhw_cost(exp(x), mdhw0);
xdhw = fminsearch(fdhw, log(dhw0), opts);
dhw1 = exp(xdhw); mdhw1 = tuning_dhw_metrics(dhw1);

fprintf('\nCH  gains: Kp %.0f -> %.0f W/K, Ki %.2f -> %.2f W/(K s)\n', ch0(1), ch1(1), ch0(2), ch1(2));
print_ch(mch0, mch1);
fprintf('\nDHW gains: Kp %.0f -> %.0f W/K, Ki %.1f -> %.1f W/(K s)\n', dhw0(1), dhw1(1), dhw0(2), dhw1(2));
print_dhw(mdhw0, mdhw1);
save(fullfile('docs', 'case_tuning.mat'), 'ch0', 'ch1', 'mch0', 'mch1', 'dhw0', 'dhw1', 'mdhw0', 'mdhw1');
plot_case_tuning;

% =====================================================================================================
function J = ch_cost(K, m0)
m = tuning_ch_metrics(K);
viol = (m.settle1 > 400) + (m.over1 >= 0.5) + (m.sserr >= 0.1) + (m.settle2 > 200) + (m.over2 >= 0.5) ...
     + (m.dev3 > 3.5) + (m.starts3 > 6);
J = m.itae1 / m0.itae1 + m.itae2 / m0.itae2 + 0.5 * m.iae3 / m0.iae3 + 10 * viol;
fprintf('  CH  Kp %7.1f Ki %6.3f: settle %5.1f / %5.1f s, over %5.2f / %5.2f K, low load dev %.2f K, %d starts -> J %.3f\n', ...
    K(1), K(2), m.settle1, m.settle2, m.over1, m.over2, m.dev3, m.starts3, J);
end

function J = dhw_cost(K, m0)
m = tuning_dhw_metrics(K);
viol = (m.reach1 > 40) + (m.over1 > 1.0) + (m.dip1 > 2.0);
J = m.itae1 / m0.itae1 + m.itae2 / m0.itae2 + 10 * viol;
fprintf('  DHW Kp %7.1f Ki %6.2f: reach %5.1f s (cold %5.1f s), over %5.2f K (cold %5.2f K), dip %.2f K -> J %.3f\n', ...
    K(1), K(2), m.reach1, m.reach2, m.over1, m.over2, m.dip1, J);
end

function print_ch(a, b)
fprintf('  %-34s %10s %10s\n', '', 'present', 'retuned');
fprintf('  %-34s %10.1f %10.1f\n', 'cold start: settling time (s)', a.settle1, b.settle1);
fprintf('  %-34s %10.2f %10.2f\n', 'cold start: overshoot (K)', a.over1, b.over1);
fprintf('  %-34s %10.3f %10.3f\n', 'steady-state error (K)', a.sserr, b.sserr);
fprintf('  %-34s %10.1f %10.1f\n', 'step 50->65: settling time (s)', a.settle2, b.settle2);
fprintf('  %-34s %10.2f %10.2f\n', 'step 50->65: overshoot (K)', a.over2, b.over2);
fprintf('  %-34s %10.2f %10.2f\n', 'low load: max deviation (K)', a.dev3, b.dev3);
fprintf('  %-34s %10d %10d\n', 'low load: burner starts per hour', a.starts3, b.starts3);
end

function print_dhw(a, b)
fprintf('  %-34s %10s %10s\n', '', 'present', 'retuned');
fprintf('  %-34s %10.1f %10.1f\n', 'winter: time to 44.9 degC (s)', a.reach1, b.reach1);
fprintf('  %-34s %10.2f %10.2f\n', 'winter: overshoot (K)', a.over1, b.over1);
fprintf('  %-34s %10.2f %10.2f\n', 'winter: dip at 8->10 L/min (K)', a.dip1, b.dip1);
fprintf('  %-34s %10.1f %10.1f\n', 'summer cold start: time (s)', a.reach2, b.reach2);
fprintf('  %-34s %10.2f %10.2f\n', 'summer cold start: overshoot (K)', a.over2, b.over2);
end
