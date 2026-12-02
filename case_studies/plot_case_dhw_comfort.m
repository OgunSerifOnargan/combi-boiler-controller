% plot_case_dhw_comfort.m
% Figure of case study 1 (comfort / eco / eco + demand) from the saved results (docs/case_dhw_comfort.mat,
% written by case_dhw_comfort.m). Written to docs/case_dhw_comfort.png.
% Left: gas per day. Middle: the user's question "I open the tap, after how many seconds does hot water come?",
% for one standard case: the morning shower (8 L/min, the boiler stood idle over the night).
% Right: cold water run off until hot, per day.
S = load(fullfile('docs', 'case_dhw_comfort.mat'));
L = squeeze(sum(S.K.waste, 2)); G = S.K.gas(:, 1);
d0 = find(strcmp(S.draws(:, 4), 'shower'), 1);                 % first shower of the day (07:00)
W = squeeze(S.K.wait(:, d0, :));                                % modes x pipes
names = {'\bfComfort\rm\newline(always hot)', '\bfEco\rm\newline(heats on tap)', '\bfEco + demand\rm\newline(tap pulse)'};
cp = [0.13 0.40 0.67; 0.85 0.45 0.10];
fig = figure('Visible', 'off', 'Position', [100 100 1450 500], 'Color', 'w');
try, theme(fig, 'light'); catch, end
tl = tiledlayout(1, 3, 'TileSpacing', 'loose', 'Padding', 'compact');
title(tl, 'Case study 1: hot water setting on one summer day with 8 draws (lower is better in every chart)', 'FontWeight', 'bold', 'FontSize', 14);

nexttile; b = bar(G, 0.5, 'FaceColor', [0.45 0.45 0.45]); lab(b, '%.2f kWh');
style(gca, names, 'kWh per day', 'Cost: gas for hot water per day', 1.25 * max(G));

nexttile; b = bar(W, 'grouped'); for i = 1:2, b(i).FaceColor = cp(i, :); end; lab(b, '%.0f s');
style(gca, names, 'seconds after opening the tap', {'Comfort: seconds until 40 °C water comes out', '(morning shower, 8 L/min, boiler idle overnight)'}, 1.35 * max(W(:)));
legend({'tap next to the boiler (0.5 L of pipe)', 'bathroom about 15 m away (2 L of pipe)'}, 'Location', 'northwest', 'Box', 'off');

nexttile; b = bar(L, 'grouped'); for i = 1:2, b(i).FaceColor = cp(i, :); end; lab(b, '%.1f L');
style(gca, names, 'litres per day', 'Waste: cold water run off until hot, per day', 1.35 * max(L(:)));
exportgraphics(fig, fullfile('docs', 'case_dhw_comfort.png'), 'Resolution', 140);
close(fig);

function style(ax, names, yl, tt, ymax)
set(ax, 'XTick', 1:numel(names), 'XTickLabel', names, 'TickLabelInterpreter', 'tex', 'FontSize', 10, 'TickLength', [0 0], 'XTickLabelRotation', 0);
ylabel(yl); title(tt, 'FontSize', 12); ylim([0 ymax]); grid on; box off
end
function lab(b, fmt)
for i = 1:numel(b)
    text(b(i).XEndPoints, b(i).YEndPoints, compose(fmt, b(i).YData), 'HorizontalAlignment', 'center', 'VerticalAlignment', 'bottom', 'FontSize', 9.5);
end
end
