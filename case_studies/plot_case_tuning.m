% plot_case_tuning.m
% Figure of case study 3 (PI retuning) from docs/case_tuning.mat: responses with the present and the adopted gains.
S = load(fullfile('docs', 'case_tuning.mat'));
fig = figure('Visible', 'off', 'Position', [100 100 1150 650], 'Color', 'w');
try, theme(fig, 'light'); catch, end
c0 = [0.55 0.55 0.55]; c1 = [0.00 0.45 0.74];
subplot(2, 2, 1); plot(S.mch0.t1, S.mch0.T1, 'Color', c0, 'LineWidth', 1.2); hold on; plot(S.mch2.t1, S.mch2.T1, 'Color', c1, 'LineWidth', 1.4);
yline(60, ':'); xlim([0 800]); grid on; ylabel('\circC'); title('CH: cold start 20 \rightarrow 60 \circC (flow)');
legend('present gains', 'adopted gains', 'Location', 'southeast');
subplot(2, 2, 2); plot(S.mch0.t2, S.mch0.T2, 'Color', c0, 'LineWidth', 1.2); hold on; plot(S.mch2.t2, S.mch2.T2, 'Color', c1, 'LineWidth', 1.4);
yline(65, ':'); xlim([350 800]); grid on; title('CH: setpoint step 50 \rightarrow 65 \circC');
subplot(2, 2, 3); plot(S.mdhw0.t1, S.mdhw0.T1, 'Color', c0, 'LineWidth', 1.2); hold on; plot(S.mdhw2.t1, S.mdhw2.T1, 'Color', c1, 'LineWidth', 1.4);
yline(45, ':'); xlim([290 600]); grid on; xlabel('s'); ylabel('\circC'); title('DHW: tap 8 L/min, step to 10 L/min at 420 s');
subplot(2, 2, 4); plot(S.mdhw0.t2, S.mdhw0.T2, 'Color', c0, 'LineWidth', 1.2); hold on; plot(S.mdhw2.t2, S.mdhw2.T2, 'Color', c1, 'LineWidth', 1.4);
yline(45, ':'); xlim([290 500]); grid on; xlabel('s'); title('DHW: summer cold start, tap 8 L/min');
exportgraphics(fig, fullfile('docs', 'case_tuning.png'), 'Resolution', 150);
close(fig);
