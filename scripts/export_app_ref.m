% export_app_ref.m
% Exports reference data of the whole control software (subsystem "Control Software" of boiler_system.slx) for the
% C++ back-to-back test of boiler::App. For every scenario the inputs and outputs of the subsystem are logged at
% the control sample time and written to cpp/refdata/app_<scenario>.csv, the parameters to app_<scenario>_params.csv.
% Temporary To Workspace blocks are added on the top level and removed again at the end (also after an error).

mdl  = 'boiler_system';
blk  = [mdl '/Control Software'];
outdir = fullfile(pwd, 'cpp', 'refdata');
if ~exist(outdir, 'dir'), mkdir(outdir); end

init_params;
load_system(mdl);

% port names of the subsystem, in port order
inB  = find_system(blk, 'SearchDepth', 1, 'BlockType', 'Inport');
outB = find_system(blk, 'SearchDepth', 1, 'BlockType', 'Outport');
[~, i1] = sort(cellfun(@(b) str2double(get_param(b, 'Port')), inB));  inN  = get_param(inB(i1), 'Name')';
[~, i2] = sort(cellfun(@(b) str2double(get_param(b, 'Port')), outB)); outN = get_param(outB(i2), 'Name')';
fprintf('inputs : %s\noutputs: %s\n', strjoin(inN, ', '), strjoin(outN, ', '));

ph  = get_param(blk, 'PortHandles');
pos = get_param(blk, 'Position');
tmpBlocks = {}; tmpLines = [];
sig = [inN, outN];
for k = 1:numel(sig)
    tw = [mdl '/tmp_app_' sig{k}];
    add_block('simulink/Sinks/To Workspace', tw, 'VariableName', ['app_' sig{k}], ...
        'SaveFormat', 'Timeseries', 'SampleTime', '0.1', ...
        'Position', [pos(1)-300, pos(2)+30*k, pos(1)-240, pos(2)+20+30*k]);
    tmpBlocks{end+1} = tw; %#ok<AGROW>
    twp = get_param(tw, 'PortHandles');
    if k <= numel(inN)
        src = get_param(get_param(ph.Inport(k), 'Line'), 'SrcPortHandle');
    else
        src = ph.Outport(k - numel(inN));
    end
    tmpLines(end+1) = add_line(mdl, src, twp.Inport(1)); %#ok<AGROW>
end
cleanup = onCleanup(@() local_cleanup(tmpLines, tmpBlocks));

% parameters of the control software (arrays are written as name1, name2, ...)
pnames = {'Tsch','Qmin','Qmax','hcmode','Tflowmin','Tflowmax','hcx','hcy','Troomset','Kpr','Kir','Ktr','Tsr', ...
          'Kpch','Kich','Ktch','Honch','Hoffch','Kpdhw','Kidhw','Ktdhw','Hon','Hoff','flowon','flowoff','ffon','cpw','Tin', ...
          'Tsumoff','Tsumon','dTthoff','dTthon','pumpctl','pumpmod','pmin','dTpump','Kppump','Kipump','Tkeepon','Tkeepoff','tpulse','Tfron','Tfroff','tas','tasrun', ...
          'tprepurge','tflame','tignsafety','nmax','tpostpurge','tminoff','tminon','Tstb','Tlimit','dTmax','Tsmin','Tsmax', ...
          'ndeb','nrstmax','rpmok','pstopmin','pstartmin','pstopmax','pstartmax','dTpl','tpumpoverrun','tpomin','dTpo','nflowwarn'};

% scenarios: name, setup code, stop time
sc = {
  'chnormal',   '',                                                                              900
  'chstep',     'tsetinit=50; tsetfinal=65; tstep=300;',                                         700
  'chpumpctl',  'pumpctl=1; tsetinit=35; tsetfinal=35;',                                         800
  'choff',      'tchen=400; chenend=0;',                                                          800
  'dhwtap',     'ttapon=300; ftapset=8; tflowstep=420; dflow=2; ttapoff=600;',                   800
  'dhwonly',    'chen=0; chenend=0; ttapon=300; ttapoff=600;',                                   700
  'dhwoff',     'dhwen=0; dhwenend=0; ttapon=300;',                                              600
  'dhwlowload', 'chen=0; chenend=0; Tin=25; Tdhwset=35; Tdhwsetend=35; ttapon=300; ftapset=2.5;', 700
  'summer',     'hcmode=2; Toutdoor=22; Toutamp=0;',                                             300
  'curve',      'hcmode=2; Toutdoor=-5; Toutamp=0;',                                             900
  'room',       'hcmode=3; Tamb=23; Toutdoor=5; Toutamp=0;',                                    1500
  'frost',      'chen=0; chenend=0; dhwen=0; dhwenend=0; Tamb=3; Toutdoor=-10; Toutamp=0;',      600
  'antiseize',  'chen=0; chenend=0; tas=300; nas=round(tas/Tsch);',                              700
  'flameloss',  'tflamefail=300;',                                                                420
  'comfort',    'chen=0; chenend=0; dhwcomfort=0; dhwcomfortend=0; ttapon=1800; ttapoff=1900;',  2400
  'ecodemand',  'chen=0; chenend=0; dhwcomfort=2; dhwcomfortend=2; ttapon=300; ttapoff=302; tflowstep=900; dflow=8;', 1200
  'pumpmod',    'pumpmod=1; tsetinit=35; tsetfinal=35; ttapon=600; ttapoff=700;',                 900
  'pumpdt',     'pumpmod=2; dTpump=5; hcmode=2; Toutdoor=0; Toutamp=0; ttapon=1500; ttapoff=1600;',   2400
};

try
for s = 1:size(sc, 1)
    init_params;
    eval(sc{s, 2});
    out = sim(mdl, 'StopTime', num2str(sc{s, 3}));
    n = inf; cols = cell(1, numel(sig));
    for k = 1:numel(sig)
        ts = out.get(['app_' sig{k}]);
        cols{k} = double(squeeze(ts.Data(:)));
        n = min(n, numel(cols{k}));
        t = ts.Time(:);
    end
    M = zeros(n, numel(sig) + 1);
    M(:, 1) = t(1:n);
    for k = 1:numel(sig), M(:, k+1) = cols{k}(1:n); end

    f = fopen(fullfile(outdir, ['app_' sc{s,1} '.csv']), 'w');
    fprintf(f, 'time,%s\n', strjoin(sig, ','));
    fprintf(f, [repmat('%.12g,', 1, numel(sig)) '%.12g\n'], M.');
    fclose(f);

    f = fopen(fullfile(outdir, ['app_' sc{s,1} '_params.csv']), 'w');
    for k = 1:numel(pnames)
        v = evalin('base', pnames{k});
        if isscalar(v)
            fprintf(f, '%s,%.12g\n', pnames{k}, v);
        else
            for j = 1:numel(v), fprintf(f, '%s%d,%.12g\n', pnames{k}, j, v(j)); end
        end
    end
    fclose(f);
    fprintf('%-11s %6d samples written\n', sc{s,1}, n);
end
catch ME
    local_cleanup(tmpLines, tmpBlocks);
    clear cleanup
    rethrow(ME);
end
init_params;
clear cleanup

function local_cleanup(lines, blocks)
for k = 1:numel(lines)
    try, delete_line(lines(k)); catch, end
end
for k = 1:numel(blocks)
    try, delete_block(blocks{k}); catch, end
end
end
