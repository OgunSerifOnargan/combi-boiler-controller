% plot_case_dhw_comfort.m
% Figure of the comfort / eco case study from the saved results (docs/case_dhw_comfort.mat, written by
% case_dhw_comfort.m). Light theme, written to docs/case_dhw_comfort.png.
S = load(fullfile('docs', 'case_dhw_comfort.mat'));
names = S.modes(:, 1)';
W = squeeze(sum(S.K.wait, 2)); L = squeeze(sum(S.K.waste, 2));     % 3 modes x pipes
fig = figure('Visible', 'off', 'Position', [100 100 1150 380], 'Color', 'w');
try, theme(fig, 'light'); catch, end
lbl = arrayfun(@(v) sprintf('pipe %.1f L', v), S.Vpipes, 'UniformOutput', false);
subplot(1, 3, 1); bar(W); set(gca, 'XTickLabel', names); ylabel('s'); title('Waiting for 40 \circC at the tap (day)'); grid on
ylim([0, 1.25 * max(W(:))]); legend(lbl, 'Location', 'north', 'Orientation', 'horizontal');
subplot(1, 3, 2); bar(L); ylim([0, 1.25 * max(L(:))]); set(gca, 'XTickLabel', names); ylabel('L'); title('Water run off until hot (day)'); grid on
subplot(1, 3, 3); bar(S.K.gas(:, 1)); set(gca, 'XTickLabel', names); ylabel('kWh'); title('Gas per day (hot water only)'); grid on
ylim([0, 1.15 * max(S.K.gas(:))]);
exportgraphics(fig, fullfile('docs', 'case_dhw_comfort.png'), 'Resolution', 150);
close(fig);
