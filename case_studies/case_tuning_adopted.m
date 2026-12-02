% case_tuning_adopted.m
% Case study 3/4: KPIs of the adopted gains (CH: robust compromise from case_robustness_chscan.m, a = 0.25,
% rounded; DHW: optimiser result, rounded), stored next to the present and optimised ones.
S = load(fullfile('docs', 'case_tuning.mat'));
ch2 = [3400 7.3]; dhw2 = [1270 230];
mch2 = tuning_ch_metrics(ch2); mdhw2 = tuning_dhw_metrics(dhw2);
fprintf('adopted CH  Kp %g Ki %g: settle %.1f s over %.2f K, step %.1f s over %.2f K, sserr %.3f K, low load dev %.2f K, %d starts/h\n', ...
    ch2, mch2.settle1, mch2.over1, mch2.settle2, mch2.over2, mch2.sserr, mch2.dev3, mch2.starts3);
fprintf('adopted DHW Kp %g Ki %g: reach %.1f s over %.2f K dip %.2f K, cold start %.1f s over %.2f K\n', ...
    dhw2, mdhw2.reach1, mdhw2.over1, mdhw2.dip1, mdhw2.reach2, mdhw2.over2);
save(fullfile('docs', 'case_tuning.mat'), '-struct', 'S');
save(fullfile('docs', 'case_tuning.mat'), 'ch2', 'dhw2', 'mch2', 'mdhw2', '-append');
plot_case_tuning;
