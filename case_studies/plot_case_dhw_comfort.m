% plot_case_dhw_comfort.m
% Figure of case study 1 (comfort / eco / eco + demand) from the saved results (docs/case_dhw_comfort.mat,
% written by case_dhw_comfort.m). Written to docs/case_dhw_comfort.png.
% Top: gas and water run off per day. Bottom: waiting time of every single draw (what the user feels),
% for the tap next to the boiler and the distant bathroom; "not hot" = 40 degC not reached during the draw.
S = load(fullfile('docs', 'case_dhw_comfort.mat'));
L = squeeze(sum(S.K.waste, 2)); G = S.K.gas(:, 1);
names = {'\bfComfort\rm\newline(always hot)', '\bfEco\rm\newline(heats on tap)', '\bfEco + demand\rm\newline(tap pulse)'};
c = [0.55 0.30 0.62; 0.20 0.58 0.58; 0.35 0.62 0.30];   % modes (other colours than the pipes)
cp = [0.13 0.40 0.67; 0.85 0.45 0.10];                    % pipes
nd = size(S.draws, 1);
dl = cell(1, nd);
for d = 1:nd
    h = floor(S.draws{d, 1}); m = round(60 * (S.draws{d, 1} - h));
    dl{d} = sprintf('%02d:%02d\\newline%s', h, m, strrep(S.draws{d, 4}, 'hand wash', 'hands'));
end
fig = figure('Visible', 'off', 'Position', [100 100 1450 900], 'Color', 'w');
try, theme(fig, 'light'); catch, end
tl = tiledlayout(2, 2, 'TileSpacing', 'loose', 'Padding', 'compact');
title(tl, 'Case study 1: hot water setting on one summer day with 8 draws (lower is better in every chart)', 'FontWeight', 'bold', 'FontSize', 14);

nexttile; b = bar(G, 0.5, 'FaceColor', [0.45 0.45 0.45]); lab(b, '%.2f kWh');
style(gca, names, 'kWh per day', 'Cost: gas for hot water per day', 1.25 * max(G));
nexttile; b = bar(L, 'grouped'); for i = 1:2, b(i).FaceColor = cp(i, :); end; lab(b, '%.1f L');
style(gca, names, 'litres per day', 'Waste: cold water run off until hot, per day', 1.3 * max(L(:)));
legend({'tap next to the boiler (0.5 L of pipe)', 'bathroom about 15 m away (2 L of pipe)'}, 'Location', 'northwest', 'Box', 'off');
pipes = {'tap next to the boiler (0.5 L of pipe)', 'bathroom about 15 m away (2 L of pipe)'};
for j = 1:2
    nexttile; W = squeeze(S.K.wait(:, :, j))';           % draws x modes
    never = W >= 60 * [S.draws{:, 2}]' - 0.05;          % 40 degC not reached before the draw ended
    Wp = W; Wp(never) = NaN;
    b = bar(Wp, 'grouped'); for i = 1:3, b(i).FaceColor = c(i, :); end
    for i = 1:3
        ok = ~never(:, i);
        text(b(i).XEndPoints(ok), b(i).YEndPoints(ok), compose('%.0f', W(ok, i)), 'HorizontalAlignment', 'center', 'VerticalAlignment', 'bottom', 'FontSize', 8);
    end
    for d = find(all(never, 2))'
        text(d, 3, sprintf('not hot\\newlinewithin the\\newline%.0f s draw', 60 * S.draws{d, 2}), 'HorizontalAlignment', 'center', 'VerticalAlignment', 'bottom', 'FontSize', 8, 'Color', [0.35 0.35 0.35]);
    end
    set(gca, 'XTick', 1:nd, 'XTickLabel', dl, 'TickLabelInterpreter', 'tex', 'XTickLabelRotation', 0, 'FontSize', 9, 'TickLength', [0 0]);
    ylabel('seconds'); ylim([0 70]); grid on; box off
    title(sprintf('Waiting until 40 °C, every draw: %s', pipes{j}), 'FontSize', 11.5);
    if j == 1, legend({'comfort', 'eco', 'eco + demand'}, 'Location', 'northwest', 'Orientation', 'horizontal', 'Box', 'off'); end
end
exportgraphics(fig, fullfile('docs', 'case_dhw_comfort.png'), 'Resolution', 140);
close(fig);

function style(ax, names, yl, tt, ymax)
set(ax, 'XTick', 1:numel(names), 'XTickLabel', names, 'TickLabelInterpreter', 'tex', 'FontSize', 10, 'TickLength', [0 0], 'XTickLabelRotation', 0);
ylabel(yl); title(tt, 'FontSize', 12); ylim([0 ymax]); grid on; box off
end
function lab(b, fmt)
for i = 1:numel(b)
    text(b(i).XEndPoints, b(i).YEndPoints, compose(fmt, b(i).YData), 'HorizontalAlignment', 'center', 'VerticalAlignment', 'bottom', 'FontSize', 9);
end
end
