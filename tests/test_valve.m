% test_valve.m
% MIL test: 3-way diverter valve and plate heat exchanger (DHW) in boiler_system.slx, REQ-VL-001 ... REQ-VL-005.
% The tap is a test input (Tap subsystem); the mode manager switches the valve to DHW when the tap opens
% (dhwen = 1) and the DHW controller drives the burner. chen = 1, pumpctl = 0 (pump always on).

% --- parameters (all from init_params.m) ---
init_params;

% --- requirement thresholds ---
TRAVEL_TOL  = 0.2;    % s, valve travel time tolerance (REQ-VL-001)
TDHW_TOL    = 0.1;    % K, Tdhw against the steady-state formula (REQ-VL-002)
TRET_TOL    = 0.01;   % K, Tret against Tpo (REQ-VL-003)
ENERGY_TOL  = 0.01;   % -, relative energy balance error (REQ-VL-004)

T_SW   = 300;   % s, valve command to DHW and tap opens
T_STOP = 900;   % s

fprintf('\n');

% ===== scenario 1: tap opens at 300 s (10 L/min), the mode manager moves the valve to DHW =====
ttapon = T_SW;  ttapoff = 1e9;
out = sim('boiler_system', 'StopTime', num2str(T_STOP));
tv  = out.vlog.Time;     v    = squeeze(out.vlog.Data);
tT  = out.Tlog.Time;     Tf   = squeeze(out.Tlog.Data);
tD  = out.Tdhwlog.Time;  Tdhw = squeeze(out.Tdhwlog.Data);
tR  = out.Tretlog.Time;  Tret = squeeze(out.Tretlog.Data);
tQ  = out.Qheatlog.Time; Qh   = squeeze(out.Qheatlog.Data);
tF  = out.ftaplog.Time;  ftap = squeeze(out.ftaplog.Data);

% REQ-VL-001: the valve moves from CH to DHW in tvalve
i0 = find(v > 1e-9, 1);
i1 = find(v >= 1 - 1e-9, 1);
ttravel = tv(i1) - tv(i0 - 1);
mono = all(diff(v) >= -1e-12) && all(v >= -1e-12 & v <= 1 + 1e-12);
report('REQ-VL-001', abs(ttravel - tvalve) <= TRAVEL_TOL && mono, ...
    sprintf('valve travel CH -> DHW = %.2f s (expected tvalve = %.1f s), monotonic and inside 0...1: %d', ttravel, tvalve, mono));

% REQ-VL-002: plate heat exchanger, Tdhw at the end matches the steady-state formula
mtcp  = ftapset*cpw/60;                         % W/K, tap side
Tf_e  = interp1(tT, Tf, T_STOP);
Td_e  = interp1(tD, Tdhw, T_STOP);
Td_ss = (Gphe*Tf_e + mtcp*Tin) / (Gphe + mtcp);
report('REQ-VL-002', abs(Td_e - Td_ss) <= TDHW_TOL, ...
    sprintf('Tdhw at %d s = %.2f degC, formula (Gphe*Tf + mtap*cp*Tin)/(Gphe + mtap*cp) = %.2f degC with Tf = %.2f degC (tol %.1f K)', ...
    T_STOP, Td_e, Td_ss, Tf_e, TDHW_TOL));

% REQ-VL-003: with v = 1 the boiler return is the primary outlet of the plate heat exchanger
w   = tR >= tv(i1) + 1;
TfR = interp1(tT, Tf, tR(w));
TdR = interp1(tD, Tdhw, tR(w));
Tpo = TfR - Gphe/(mdot*cpw)*(TfR - TdR);
eR  = max(abs(Tret(w) - Tpo));
report('REQ-VL-003', eR <= TRET_TOL, ...
    sprintf('v = 1: max |Tret - Tpo| = %.4f K (tol %.2f K), Tret at %d s = %.2f degC', eR, TRET_TOL, T_STOP, Tret(end)));

% REQ-VL-004: with v = 1 all burner heat goes to the tap water (no heat to the radiators)
ta = 600;  tb = T_STOP;
wq = tQ >= ta & tQ <= tb;
Ein  = trapz(tQ(wq), Qh(wq));
tg   = (ta:0.1:tb)';
Qtap = interp1(tF, ftap, tg, 'previous')*cpw/60 .* (interp1(tD, Tdhw, tg) - Tin);
Eout = trapz(tg, Qtap) + Chx*(interp1(tT, Tf, tb) - interp1(tT, Tf, ta)) + Cdhw*(interp1(tD, Tdhw, tb) - interp1(tD, Tdhw, ta));
eE   = abs(Ein - Eout)/Ein;
report('REQ-VL-004', eE <= ENERGY_TOL, ...
    sprintf('%d ... %d s: burner heat %.2f MJ, tap water + stored %.2f MJ, error %.2f %% (tol %.0f %%)', ...
    ta, tb, Ein/1e6, Eout/1e6, 100*eE, 100*ENERGY_TOL));

% ===== scenario 2: DHW disabled (dhwen = 0), the valve stays on CH, tap opens: no heat through the plate heat exchanger =====
init_params;
dhwen = 0;  dhwenend = 0;  ttapon = T_SW;  ttapoff = 1e9;
out = sim('boiler_system', 'StopTime', num2str(T_STOP));
Tdhw2 = squeeze(out.Tdhwlog.Data);
report('REQ-VL-005', abs(Tdhw2(end) - Tin) <= TDHW_TOL && max(Tdhw2) <= Tamb + 1e-6, ...
    sprintf('v = 0, tap open: Tdhw at %d s = %.2f degC (mains Tin = %.1f degC), max %.2f degC (no heating)', ...
    T_STOP, Tdhw2(end), Tin, max(Tdhw2)));
fprintf('\n');

function report(id, ok, text)
if ok
    s = 'PASS';
else
    s = 'FAIL';
end
fprintf('%s  %s  %s\n', s, id, text);
end
