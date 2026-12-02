% plot_case_modpump.m
% Figure of case study 2 from docs/case_modpump.mat (case_modpump.m). Written to docs/case_modpump.png.
S = load(fullfile('docs', 'case_modpump.mat')); D = S.D;
c0 = [0.55 0.55 0.55]; c1 = [0.13 0.40 0.67]; h = @(t) t / 3600;
fig = figure('Visible', 'off', 'Position', [100 100 1450 460], 'Color', 'w');
try, theme(fig, 'light'); catch, end
tl = tiledlayout(1, 3, 'TileSpacing', 'loose', 'Padding', 'compact');
title(tl, 'Case study 2: modulating pump against full speed, winter day (0 °C), room held at 21 °C', 'FontWeight', 'bold', 'FontSize', 14);
nexttile; hold on
stairs(h(D.p0.ts), D.p0.s, 'Color', c0, 'LineWidth', 1.5); stairs(h(D.p1.ts), D.p1.s, 'Color', c1, 'LineWidth', 1.2);
ylim([0 1.1]); xlim([0 h(S.T_STOP)]); xlabel('time (h)'); ylabel('speed (fraction of full flow)');
title('Pump speed: slows down with the burner power'); grid on; box off
legend({'full speed', 'modulating (Bosch 3-d1)'}, 'Location', 'southeast', 'Box', 'off');
nexttile; hold on
E0 = cumtrapz(D.p0.ts, D.p0.P) / 3600; E1 = cumtrapz(D.p1.ts, D.p1.P) / 3600;
plot(h(D.p0.ts), E0, 'Color', c0, 'LineWidth', 2); plot(h(D.p1.ts), E1, 'Color', c1, 'LineWidth', 2);
text(h(D.p0.ts(end)), E0(end), sprintf(' %.0f Wh', E0(end)), 'Color', c0, 'VerticalAlignment', 'bottom', 'HorizontalAlignment', 'right', 'FontWeight', 'bold');
text(h(D.p1.ts(end)), E1(end), sprintf(' %.0f Wh (-%.0f %%)', E1(end), 100 * (1 - E1(end) / E0(end))), 'Color', c1, 'VerticalAlignment', 'bottom', 'HorizontalAlignment', 'right', 'FontWeight', 'bold');
xlim([0 h(S.T_STOP)]); ylim([0 1.15 * E0(end)]); xlabel('time (h)'); ylabel('Wh');
title('Pump electricity, summed over time'); grid on; box off
nexttile; hold on
plot(h(D.p0.tr), D.p0.Tr, 'Color', c0, 'LineWidth', 2); plot(h(D.p1.tr), D.p1.Tr, 'Color', c1, 'LineWidth', 1.2);
xlim([0 h(S.T_STOP)]); xlabel('time (h)'); ylabel('°C'); title('Room: same once warm, slower heat-up'); grid on; box off
exportgraphics(fig, fullfile('docs', 'case_modpump.png'), 'Resolution', 150);
close(fig);
