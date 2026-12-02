function [dT, Tout] = pipe_deriv(T, Tin1, ftap, cpipe, cpw, Vpipe, Npipe, UApipe, Tboiler)
% Pipe from the boiler to the tap, Npipe lumped segments (T = segment temperatures, degC).
% Water flows from segment 1 to Npipe; every segment loses heat to Tboiler. Tout = water at the tap.
Cseg  = cpipe * cpw * Vpipe / Npipe;      % J/K, water and wall of one segment
UAseg = UApipe / Npipe;                   % W/K
mcp   = max(ftap, 0) / 60 * cpw;          % W/K, water flow (1 L = 1 kg)
Tup   = [Tin1; T(1:end-1)];               % temperature flowing into each segment
dT    = (mcp * (Tup - T) - UAseg * (T - Tboiler)) / Cseg;
Tout  = T(end);
