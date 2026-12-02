% test_dhw.m
% MIL test: domestic hot water in boiler_system.slx (mode manager, DHW controller, plate heat exchanger),
% REQ-DHW-001 ... REQ-DHW-007. The tap is a test input (Tap subsystem: ttapon, ftapset, flow step tflowstep/dflow).
% Winter case: CH on (chen = 1), the primary water is warm when the tap opens.
% Limits re-baselined on 2026-12-02 when DHW moved from the single-node dhwplant.slx into boiler_system.slx: the heat now
% passes the primary heat exchanger (Chx) and the plate heat exchanger, which delays it by about Chx/Gphe = 11 s.
% Old limits: overshoot 0.5 K, dip 2.5 K (FF off) / 0.5 K (FF on), time to 44.9 C 40 s with and without FF.

fprintf('\n');

% --- requirement thresholds ---
T_REACH_MAX   = 40;     % s after the tap opens, feed-forward on (REQ-DHW-002; without feed-forward: info only)
OVERSHOOT_MAX = 1.0;    % K (REQ-DHW-003)
DIP_MAX_NOFF  = 3.0;    % K, feed-forward off (REQ-DHW-004)
DIP_MAX_FF    = 2.0;    % K, feed-forward on (REQ-DHW-004)
BAND_MAX      = 4.0;    % K, low-load band (REQ-DHW-006): 3 K hysteresis + about 0.5 K undershoot during the 6 s start sequence
T_ON   = 300;           % s, tap opens
T_STEP = 420;           % s, flow 8 -> 10 L/min
T_STOP = 600;           % s

% ===== test 1: flow below the threshold: no DHW mode, no burner (CH off) =====
init_params; chen = 0; chenend = 0; ttapon = T_ON; ftapset = 1.5;
o = sim('boiler_system', 'StopTime', '500');
m = round(squeeze(o.modelog.Data)); q = squeeze(o.Qgaslog.Data);
report('REQ-DHW-001', ~any(m == 2) && max(q) == 0, ...
    sprintf('flow %.1f L/min < %.1f: DHW mode never entered, max gas = %.0f W (must be 0)', ftapset, flowoff, max(q)));
fprintf('\n');

% ===== test 2: normal flow, feed-forward off and on =====
for ff = [0 1]
    init_params; ffon = ff; ttapon = T_ON; ftapset = 8; tflowstep = T_STEP; dflow = 2;
    o = sim('boiler_system', 'StopTime', num2str(T_STOP));
    t = o.Tdhwlog.Time; T = squeeze(o.Tdhwlog.Data);
    tq = o.Qlog.Time; Q = squeeze(o.Qlog.Data); mq = interp1(o.modelog.Time, squeeze(o.modelog.Data), tq, 'previous');
    pre = t >= T_ON & t < T_STEP; post = t >= T_STEP;
    idx = find(pre & T >= Tdhwset - 0.1, 1);
    if isempty(idx), t_reach = Inf; else, t_reach = t(idx) - T_ON; end
    overshoot = max(T(pre)) - Tdhwset;
    dip = Tdhwset - min(T(post));
    wq = mq == 2;
    q_hi = max(Q(wq));
    q_bad = any(Q(wq) > 1e-6 & Q(wq) < Qmin - 1e-6);
    if ff == 1, dipmax = DIP_MAX_FF; else, dipmax = DIP_MAX_NOFF; end
    tag = sprintf('[ff=%d]', ff);
    if ff == 1
        report('REQ-DHW-002', t_reach <= T_REACH_MAX, sprintf('%s 8 L/min, time to 44.9 C = %.1f s (max %d s)', tag, t_reach, T_REACH_MAX));
    else
        fprintf('info  REQ-DHW-002  %s 8 L/min, time to 44.9 C = %.1f s (no limit without feed-forward)\n', tag, t_reach);
    end
    report('REQ-DHW-003', overshoot <= OVERSHOOT_MAX, sprintf('%s overshoot = %.3f K (max %.1f K)', tag, overshoot, OVERSHOOT_MAX));
    report('REQ-DHW-004', dip < dipmax, sprintf('%s dip after the 8 -> 10 L/min step = %.2f K (max %.1f K)', tag, dip, dipmax));
    report('REQ-DHW-005', q_hi <= Qmax + 1e-6, sprintf('%s peak request in DHW mode = %.0f W (max %d W)', tag, q_hi, Qmax));
    report('REQ-DHW-007', ~q_bad, sprintf('%s request in DHW mode is 0 or >= %.0f W', tag, Qmin));
    fprintf('\n');
end

% ===== test 3: summer, low load (need < Qmin): mains 25 degC, setpoint 35 degC, 2.5 L/min, CH off =====
init_params; chen = 0; chenend = 0; Tin = 25; Tdhwset = 35; Tdhwsetend = 35; ttapon = T_ON; ftapset = 2.5;
o = sim('boiler_system', 'StopTime', '700');
t = o.Tdhwlog.Time; T = squeeze(o.Tdhwlog.Data);
tq = o.Qlog.Time; Q = squeeze(o.Qlog.Data);
w = t >= T_ON + 60;
band = max(abs(T(w) - Tdhwset));
q_bad = any(Q > 1e-6 & Q < Qmin - 1e-6);
starts = sum(diff(double(squeeze(o.Qgaslog.Data) > 0)) == 1);
fprintf('info  [summer] need = %.0f W, Qmin = %.0f W, Tdhw after 60 s = %.2f ... %.2f C, %d burner starts\n', ...
    ftapset/60*cpw*(Tdhwset - Tin), Qmin, min(T(w)), max(T(w)), starts);
report('REQ-DHW-006', band <= BAND_MAX, sprintf('[summer] Tdhw within +/-%.1f K of the setpoint after 60 s: max deviation = %.2f K', BAND_MAX, band));
report('REQ-DHW-007', ~q_bad, sprintf('[summer] request is 0 or >= %.0f W', Qmin));

% ===== info: cold start (CH off, primary water at room temperature) =====
init_params; chen = 0; chenend = 0; ttapon = T_ON; ftapset = 8;
o = sim('boiler_system', 'StopTime', '450');
t = o.Tdhwlog.Time; T = squeeze(o.Tdhwlog.Data);
idx = find(t >= T_ON & T >= Tdhwset - 0.1, 1);
fprintf('info  [cold start, CH off] 8 L/min: 44.9 C after %.1f s, overshoot %.2f K\n\n', t(idx) - T_ON, max(T(t >= T_ON)) - Tdhwset);

function report(id, ok, text)
if ok
    s = 'PASS';
else
    s = 'FAIL';
end
fprintf('%s  %s  %s\n', s, id, text);
end
