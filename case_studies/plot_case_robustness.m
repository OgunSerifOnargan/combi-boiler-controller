% plot_case_robustness.m
% Figure of case study 4 (robustness) from docs/case_robustness_chscan.mat (case_robustness_chscan.m).
% For each set of heating gains: how many of the 24 virtual boilers (plant parameters +/-30 %) meet every
% heating limit, and the worst overshoot. Written to docs/case_robustness.png.
R = load(fullfile('docs', 'case_robustness_chscan.mat'));
idx = [1 2 3 5];                                    % present, adopted, half way, optimiser
names = {'\bfbefore\rm\newline(hand-tuned)', '\bfadopted\rm\newline(compromise)', '\bfhalf way\rm', '\bfoptimiser\rm\newline(fastest)'};
ok = zeros(1, 4); slow = ok; over = ok; worst = ok;
for i = 1:4
    q = squeeze(R.Q(idx(i), :, :));
    ok(i) = sum(all([q(:,1) <= 400, q(:,2) < 0.5, q(:,3) <= 200, q(:,4) < 0.5], 2));
    slow(i) = sum(q(:,1) > 400 | q(:,3) > 200); over(i) = sum(q(:,2) >= 0.5 | q(:,4) >= 0.5);
    worst(i) = max([q(:,2); q(:,4)]);
end
N = size(R.Q, 2);
fig = figure('Visible', 'off', 'Position', [100 100 1250 430], 'Color', 'w');
try, theme(fig, 'light'); catch, end
tl = tiledlayout(1, 2, 'TileSpacing', 'loose', 'Padding', 'compact');
title(tl, sprintf('Case study 4: the same heating controller on %d virtual boilers, each with 7 plant values changed by up to \\pm30 %%', N), 'FontWeight', 'bold', 'FontSize', 13);
nexttile; b = bar(ok, 0.55, 'FaceColor', [0.18 0.55 0.30]); hold on
text(b.XEndPoints, b.YEndPoints, compose('%d of %d', ok', N), 'HorizontalAlignment', 'center', 'VerticalAlignment', 'bottom');
set(gca, 'XTick', 1:4, 'XTickLabel', names, 'TickLabelInterpreter', 'tex', 'TickLength', [0 0]); ylim([0 N + 3]); yline(N, '--', 'all boilers', 'LabelHorizontalAlignment', 'left');
ylabel('virtual boilers'); title('Boilers that meet every heating limit (higher is better)'); grid on; box off
nexttile; b = bar([slow; over]', 'grouped'); b(1).FaceColor = [0.85 0.45 0.10]; b(2).FaceColor = [0.70 0.15 0.15];
for i = 1:2, text(b(i).XEndPoints, b(i).YEndPoints, string(b(i).YData), 'HorizontalAlignment', 'center', 'VerticalAlignment', 'bottom'); end
set(gca, 'XTick', 1:4, 'XTickLabel', names, 'TickLabelInterpreter', 'tex', 'TickLength', [0 0]); ylim([0 max([slow over]) + 3]); ylabel('virtual boilers');
title('Why they fail (lower is better)'); grid on; box off
legend({'too slow (settling limit)', 'overshoot of 0.5 K or more'}, 'Location', 'northwest', 'Box', 'off');
exportgraphics(fig, fullfile('docs', 'case_robustness.png'), 'Resolution', 150);
close(fig);
fprintf('ok %s | slow %s | over %s | worst %s\n', mat2str(ok), mat2str(slow), mat2str(over), mat2str(worst, 3));
