% setup.m  Add the repository folders to the MATLAB path.
% Run once per MATLAB session with the repository root as the current folder:
%   >> setup
% All scripts read and write paths relative to the repository root (docs/, cpp/refdata/).
root = fileparts(mfilename('fullpath'));
addpath(fullfile(root, 'model'), fullfile(root, 'tests'), ...
        fullfile(root, 'case_studies'), fullfile(root, 'scripts'));
cd(root);
% Keep Simulink build artefacts (slprj, .slxc) out of the source folders.
cache = fullfile(root, 'build', 'simulink');
Simulink.fileGenControl('set', 'CacheFolder', cache, 'CodeGenFolder', cache, 'createDir', true);
fprintf('Paths set. Next: init_params, then a test, e.g. test_burner_sequence\n');
