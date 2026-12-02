% plot_case_pump.m
% Figure of case study 6 from docs/case_pump.mat (case_pump.m). Written to docs/case_pump.png.
S = load(fullfile('docs', 'case_pump.mat'));
lbl = {'full\newlinespeed', 'propor-\newlinetional', '\DeltaT 5 K', '\DeltaT 10 K', '\DeltaT 15 K', '\DeltaT 10 K\newlinemin 30 %'};
c = [0.30 0.60 0.35; 0.13 0.40 0.67];
leg = compose('outdoor %d °C', S.Tout);
fig = figure('Visible', 'off', 'Position', [100 100 1450 480], 'Color', 'w');
try, theme(fig, 'light'); catch, end
tl = tiledlayout(1, 3, 'TileSpacing', 'loose', 'Padding', 'compact');
title(tl, 'Case study 6: pump speed rule at equal comfort (room held at 21 °C, spring 14 °C and winter 0 °C)', 'FontWeight', 'bold', 'FontSize', 14);
P = squeeze(S.R(:, 1, :)); Gs = squeeze(S.R(:, 2, :)); G = 100 * (Gs ./ Gs(1, :) - 1); N = squeeze(S.R(:, 7, :));
panel(P, lbl, c, 'Wh per day', 'Pump electricity (lower is better)', '%.0f', [0 1.2 * max(P(:))]);
legend(leg, 'Location', 'northeast', 'Box', 'off');
panel(G, lbl, c, '% against full speed', 'Gas against full speed (at most +1.2 %)', '%+.1f', [-2 2]);
panel(N(:, 1), lbl, c(1, :), 'starts per day', 'Burner starts in spring (no increase)', '%.0f', [0 1.4 * max(N(:, 1))]);
exportgraphics(fig, fullfile('docs', 'case_pump.png'), 'Resolution', 150);
close(fig);

function panel(Y, lbl, c, yl, tt, fmt, yr)
nexttile; b = bar(Y, 'grouped');
for i = 1:numel(b)
    b(i).FaceColor = c(i, :);
    text(b(i).XEndPoints, b(i).YEndPoints, compose(fmt, b(i).YData), 'HorizontalAlignment', 'center', ...
        'VerticalAlignment', 'bottom', 'FontSize', 8.5);
end
set(gca, 'XTick', 1:numel(lbl), 'XTickLabel', lbl, 'TickLabelInterpreter', 'tex', 'XTickLabelRotation', 0, ...
    'FontSize', 9.5, 'TickLength', [0 0]);
ylabel(yl); title(tt, 'FontSize', 11.5); grid on; box off; ylim(yr);
end
