function pumpspd = PumpSpeed(pump, Qout, dhwmode, Tflow, Tret, pumpmod, pmin, Qmin, Qmax, dTpump, Kppump, Kipump, Tsch)
% Pump speed (fraction of the full flow) from the pump command of the burner sequence.
% pumpmod 0: full speed when on.
% pumpmod 1 (Bosch 3-d1): CH mode, speed proportional to the burner power (pmin at Qmin, 1 at Qmax).
% pumpmod 2: CH mode, PI on the flow-return difference: keeps Tflow - Tret near dTpump
%            (slower when the difference is small, faster when it is large).
% Modes 1 and 2: full speed while the burner runs at its minimum power (the radiators take the surplus,
% the burn lasts longer, fewer burner starts; case study 5). DHW mode: full speed.
% The PI state I tracks the speed whenever another rule sets it (bumpless), 1 when the pump is off.
persistent I
if isempty(I)
    I = 1;
end
if pump <= 0
    pumpspd = 0;
    I = 1;
elseif pumpmod == 0 || dhwmode > 0 || (Qout > 0 && Qout <= Qmin)
    pumpspd = 1;
    I = 1;
elseif pumpmod == 1
    f = min(max((Qout - Qmin) / (Qmax - Qmin), 0), 1);
    pumpspd = pmin + (1 - pmin) * f;
    I = pumpspd;
else
    e = (Tflow - Tret) - dTpump;
    pumpspd = min(max(Kppump * e + I, pmin), 1);
    I = min(max(I + Kipump * Tsch * e, pmin), 1);
end
