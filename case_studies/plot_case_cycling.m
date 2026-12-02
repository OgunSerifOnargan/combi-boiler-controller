% plot_case_cycling.m
% Figure of case study 5 from docs/case_cycling.mat: burner starts per day and flow temperature swing per setting.
S = load(fullfile('docs', 'case_cycling.mat'));
n = numel(S.names);
fig = figure('Visible', 'off', 'Position', [100 100 1150 430], 'Color', 'w');
try, theme(fig, 'light'); catch, end
subplot(1, 2, 1); barh(S.R(:, 1)); set(gca, 'YDir', 'reverse', 'YTick', 1:n, 'YTickLabel', S.names, 'FontSize', 9);
xlabel('burner starts per day'); grid on; title('Low load (outdoor 14 \circC): burner starts');
for k = 1:n, text(S.R(k, 1) + 5, k, sprintf('%.0f', S.R(k, 1)), 'FontSize', 9); end
xlim([0, 1.15 * max(S.R(:, 1))]);
subplot(1, 2, 2); barh(S.R(:, 2)); set(gca, 'YDir', 'reverse', 'YTick', 1:n, 'YTickLabel', []);
xlabel('flow temperature swing (K)'); grid on; title('Flow temperature swing');
for k = 1:n, text(S.R(k, 2) + 0.15, k, sprintf('%.1f', S.R(k, 2)), 'FontSize', 9); end
xlim([0, 1.2 * max(S.R(:, 2))]);
exportgraphics(fig, fullfile('docs', 'case_cycling.png'), 'Resolution', 150);
close(fig);
