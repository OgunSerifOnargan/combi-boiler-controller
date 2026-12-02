% plot_case_dhw_comfort.m
% Figure of case study 1 (comfort / eco / eco + demand) from the saved results (docs/case_dhw_comfort.mat,
% written by case_dhw_comfort.m). Written to docs/case_dhw_comfort.png.
S = load(fullfile('docs', 'case_dhw_comfort.mat'));
W = squeeze(sum(S.K.wait, 2)); L = squeeze(sum(S.K.waste, 2)); G = S.K.gas(:, 1);   % 3 modes x pipes
names = {'\bfComfort\rm\newline(always hot)', '\bfEco\rm\newline(heats on tap)', '\bfEco + demand\rm\newline(tap pulse)'};
c = [0.13 0.40 0.67; 0.85 0.45 0.10]; cg = [0.45 0.45 0.45];
fig = figure('Visible', 'off', 'Position', [100 100 1350 470], 'Color', 'w');
try, theme(fig, 'light'); catch, end
tl = tiledlayout(1, 3, 'TileSpacing', 'loose', 'Padding', 'compact');
title(tl, 'Case study 1: hot water setting on one summer day with 8 draws (lower is better in every chart)', 'FontWeight', 'bold', 'FontSize', 14);

nexttile; b = bar(G, 0.55, 'FaceColor', cg); lab(b, '%.2f kWh');
style(names, 'kWh per day', 'Cost: gas for hot water', 1.25 * max(G));
nexttile; b = bar(W, 'grouped'); col(b, c); lab(b, '%.0f s');
style(names, 'seconds per day', 'Comfort: waiting until 40 °C at the tap', 1.3 * max(W(:)));
legend({'tap next to the boiler (0.5 L of pipe)', 'bathroom about 15 m away (2 L of pipe)'}, 'Location', 'northoutside', 'Box', 'off');
nexttile; b = bar(L, 'grouped'); col(b, c); lab(b, '%.1f L');
style(names, 'litres per day', 'Waste: cold water run off until hot', 1.3 * max(L(:)));
legend({'tap next to the boiler', 'bathroom'}, 'Location', 'northoutside', 'Box', 'off');
exportgraphics(fig, fullfile('docs', 'case_dhw_comfort.png'), 'Resolution', 150);
close(fig);

function style(names, yl, tt, ymax)
set(gca, 'XTick', 1:numel(names), 'XTickLabel', names, 'TickLabelInterpreter', 'tex', 'FontSize', 10, 'TickLength', [0 0], 'XTickLabelRotation', 0); ylabel(yl); title(tt, 'FontSize', 12);
ylim([0 ymax]); grid on; box off
end
function col(b, c)
for i = 1:numel(b), b(i).FaceColor = c(i, :); end
end
function lab(b, fmt)
for i = 1:numel(b)
    text(b(i).XEndPoints, b(i).YEndPoints, compose(fmt, b(i).YData), 'HorizontalAlignment', 'center', ...
        'VerticalAlignment', 'bottom', 'FontSize', 9);
end
end
