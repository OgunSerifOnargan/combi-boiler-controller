% plot_case_modpump.m
% Figure of case study 2 from docs/case_modpump.mat (case_modpump.m). Written to docs/case_modpump.png.
S = load(fullfile('docs', 'case_modpump.mat'));
c = [0.50 0.50 0.50; 0.13 0.40 0.67; 0.85 0.45 0.10]; lw = [2.2 1.4 1.4]; h = @(t) t / 3600; n = numel(S.D);
fig = figure('Visible', 'off', 'Position', [100 100 1450 800], 'Color', 'w');
try, theme(fig, 'light'); catch, end
tl = tiledlayout(2, 3, 'TileSpacing', 'compact', 'Padding', 'compact');
title(tl, 'Case study 2: pump strategies on a winter day (outdoor 0 °C), cold house 10 °C heated to 21 °C', 'FontWeight', 'bold', 'FontSize', 14);
ax = gobjects(6, 1);
ax(1) = nexttile; hold on; for k = 1:n, plot(h(S.D{k}.tr), S.D{k}.Troom, 'Color', c(k, :), 'LineWidth', lw(k)); end
yline(21, ':', 'setpoint'); ylabel('°C'); title('Room temperature');
legend(S.names, 'Location', 'southeast', 'Box', 'off');
ax(2) = nexttile; hold on
for k = 1:n
    plot(h(S.D{k}.tf), S.D{k}.Tflow, '-', 'Color', c(k, :), 'LineWidth', lw(k));
    plot(h(S.D{k}.tt), S.D{k}.Tret, '--', 'Color', c(k, :), 'LineWidth', lw(k));
end
ylabel('°C'); title('Flow (solid) and return (dashed) temperature');
ax(3) = nexttile; hold on; for k = 1:n, stairs(h(S.D{k}.ts), S.D{k}.flow, 'Color', c(k, :), 'LineWidth', lw(k)); end
ylabel('L/min'); title('Water flow (pump speed × 15 L/min)'); ylim([0 17]);
ax(4) = nexttile; hold on; for k = 1:n, stairs(h(S.D{k}.tq), S.D{k}.Qheat / 1000, 'Color', c(k, :), 'LineWidth', lw(k)); end
ylabel('kW'); title('Burner heat output');
ax(5) = nexttile; hold on; for k = 1:n, stairs(h(S.D{k}.ts), S.D{k}.P, 'Color', c(k, :), 'LineWidth', lw(k)); end
ylabel('W'); title('Pump electrical power (3 W + 42 W × speed², assumption)'); ylim([0 50]);
ax(6) = nexttile; hold on
va = {'bottom', 'bottom', 'top'};
for k = 1:n
    E = cumtrapz(S.D{k}.ts, S.D{k}.P) / 3600;   % Wh
    plot(h(S.D{k}.ts), E, 'Color', c(k, :), 'LineWidth', lw(k));
    text(h(S.D{k}.ts(end)), E(end), sprintf('%.0f Wh ', E(end)), 'Color', c(k, :), 'HorizontalAlignment', 'right', 'VerticalAlignment', va{k}, 'FontWeight', 'bold');
end
ylabel('Wh'); title('Pump electricity, summed over the 12 h');
for i = 1:6
    axes(ax(i)); xlim([0 h(S.T_STOP)]); xlabel('time (h)'); grid on; box off  %#ok<LAXES>
    xregion(0, max(S.K(:, 1)), 'FaceColor', [0.9 0.9 0.9], 'FaceAlpha', 0.4, 'HandleVisibility', 'off');
end
text(ax(1), 0.15, 21.6, 'heat-up', 'Color', [0.4 0.4 0.4]); text(ax(1), max(S.K(:, 1)) + 0.2, 21.6, 'steady operation', 'Color', [0.4 0.4 0.4]);
exportgraphics(fig, fullfile('docs', 'case_modpump.png'), 'Resolution', 140);
close(fig);
