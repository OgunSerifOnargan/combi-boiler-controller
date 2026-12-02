function dump_subsystems()
% dump_subsystems.m  Writes tools/subsystem_ports.txt (ports, blocks, parameters of every subsystem) and
% tools/subsystem_code/*.m (code of the MATLAB Function blocks) for tools/subsystem_docs.py.
% Read-only on the model. Run from the repository root after setup.
evalin('base', 'init_params');
load_system('boiler_system'); load_system('Controller');
vars = evalin('base', 'who');
S = find_system('boiler_system', 'LookUnderMasks', 'none', 'BlockType', 'SubSystem');
fid = fopen(fullfile('tools', 'subsystem_ports.txt'), 'w');
for i = 1:numel(S)
    s = S{i};
    if contains(s, 'PID Controller'), continue; end
    blks = find_system(s, 'SearchDepth', 1, 'LookUnderMasks', 'all');
    blks = blks(2:end);
    ins = find_system(s, 'SearchDepth', 1, 'BlockType', 'Inport'); outs = find_system(s, 'SearchDepth', 1, 'BlockType', 'Outport');
    used = {};
    for b = blks'
        dp = get_param(b{1}, 'DialogParameters');
        if isstruct(dp)
            for f = fieldnames(dp)'
                try, v = get_param(b{1}, f{1}); catch, continue; end
                if ischar(v)
                    tok = regexp(v, '[A-Za-z_]\w*', 'match');
                    used = [used, tok(ismember(tok, vars))]; %#ok<AGROW>
                end
            end
        end
    end
    sf = '';
    try, if ~strcmp(get_param(s, 'SFBlockType'), 'NONE'), sf = get_param(s, 'SFBlockType'); end, catch, end
    fprintf(fid, '### %s | sf=%s | atomic=%s\n', s, sf, get_param(s, 'TreatAsAtomicUnit'));
    fprintf(fid, 'IN: %s\nOUT: %s\n', strjoin(get_param(ins, 'Name')', ', '), strjoin(get_param(outs, 'Name')', ', '));
    bt = cellfun(@(b) sprintf('%s(%s)', get_param(b, 'Name'), get_param(b, 'BlockType')), blks, 'UniformOutput', false);
    fprintf(fid, 'BLOCKS: %s\nPARAMS: %s\n\n', strjoin(strrep(bt', newline, ' '), ', '), strjoin(unique(used), ', '));
end
fprintf(fid, '### Controller | sf= | atomic=model\nIN: Tset, Tsens\nOUT: Qreq\nBLOCKS: (see Controller.slx)\nPARAMS: Kpch, Kich, Ktch, Honch, Hoffch, Qmin, Qmax, Tsch\n\n');
fclose(fid);
for b = {'boiler_system/Control Software/PumpSpeed', 'boiler_system/Plant Model/Pipe/pipe_deriv'}
    em = sfroot().find('-isa', 'Stateflow.EMChart', 'Path', b{1});
    [~, n] = fileparts(strrep(b{1}, ' ', '_'));
    f = fopen(fullfile('tools', 'subsystem_code', [n '.m']), 'w'); fprintf(f, '%s', em.Script); fclose(f);
end
end
