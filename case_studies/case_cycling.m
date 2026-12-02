% case_cycling.m
% Case study 5: burner starts against comfort at low load (durability of ignition electrode, gas valve, fan and
% heat exchanger; every start also has higher emissions than steady burning).
% Spring day: heating curve (hcmode 2), outdoor 14 degC constant, house loss about 1.3 kW, below the minimum
% burner power Qmin = 2.4 kW, so the burner has to cycle. 8 h simulated, the first 2 h are not evaluated.
% One setting is changed at a time against the baseline, then a combination:
%   anti-cycling time tminoff, burner hysteresis Hon/Hoff, minimum power Qmin (turndown 1:10 -> 1:20),
%   modulating pump, a lower heating curve.
% KPIs (per day, scaled from the 6 h evaluated): burner starts, flow temperature swing, room temperature range,
% gas. Durability: years until an assumed rated number of ignition cycles NIGN (assumption, order of magnitude;
% real values come from the component supplier) if every heating day (DAYS per year, assumption) were like this one.

NIGN = 250e3;   % ignition cycles, assumption
DAYS = 200;     % heating days per year, assumption
T_STOP = 8 * 3600; T_EVAL = 2 * 3600;

V = {
 'baseline (tminoff 60 s, +/-3 K, Qmin 2.4 kW)', ''
 'anti-cycling 180 s',                          'tminoff = 180;'
 'anti-cycling 300 s',                          'tminoff = 300;'
 'hysteresis +/-5 K',                           'Honch = 5; Hoffch = 5;'
 'Qmin 1.2 kW (turndown 1:20)',                 'Qmin = Qmax/20; Qmindhw = Qmin;'
 'modulating pump',                             'pumpmod = 1;'
 'heating curve 5 K lower',                     'hcy = hcy - 5;'
 'combined: 180 s, Qmin 1.2 kW, mod. pump',     'tminoff = 180; Qmin = Qmax/20; Qmindhw = Qmin; pumpmod = 1;'
};
n = size(V, 1);
R = zeros(n, 6);   % starts/day, flow swing K, room min, room max, gas kWh/day, on-time %
for k = 1:n
    init_params;
    hcmode = 2; Toutdoor = 14; Toutamp = 0;
    eval(V{k, 2});
    o = sim('boiler_system', 'StopTime', num2str(T_STOP));
    tq = o.Qgaslog.Time; q = squeeze(o.Qgaslog.Data); w = tq >= T_EVAL;
    starts = sum(diff(double(q(w) > 0)) == 1);
    scale = 24 * 3600 / (T_STOP - T_EVAL);
    tf = o.Tlog.Time; Tf = squeeze(o.Tlog.Data); wf = tf >= T_EVAL;
    tr = o.Trlog.Time; Tr = squeeze(o.Trlog.Data); wr = tr >= T_EVAL;
    R(k, :) = [starts * scale, max(Tf(wf)) - min(Tf(wf)), min(Tr(wr)), max(Tr(wr)), ...
               trapz(tq(w), q(w)) / 3.6e6 * scale, 100 * mean(q(w) > 0)];
    fprintf('%-46s starts/day %5.0f | flow swing %5.1f K | room %.2f ... %.2f degC | gas %.1f kWh/day | burner on %4.1f %% | fault %d\n', ...
        V{k, 1}, R(k, 1), R(k, 2), R(k, 3), R(k, 4), R(k, 5), R(k, 6), max(squeeze(o.Fltlog.Data)));
end
yrs = NIGN ./ (R(:, 1) * DAYS);
fprintf('\nyears until %d ignition cycles at %d such days per year (assumptions):\n', NIGN, DAYS);
for k = 1:n, fprintf('  %-46s %6.1f years\n', V{k, 1}, yrs(k)); end
names = V(:, 1);
save(fullfile('docs', 'case_cycling.mat'), 'R', 'names', 'yrs', 'NIGN', 'DAYS');
plot_case_cycling;
