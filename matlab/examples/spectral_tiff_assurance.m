%SPECTRAL_TIFF_ASSURANCE Compare MATLAB pixels and ICC bytes with iccDEV TIFF tools.
% Set ICCDEV_BUILD_DIR to a matching native build. Leave it unset in a
% release bundle to use the tools beside the fixtures.
% Requires MATLAB R2016b or later with Java enabled.
% This checks lossless transport of the bundled 81-band sample and a small
% conformant bi-spectral ICC.2 fixture. It does not perform an ICC-managed
% spectral-to-display transform or certify radiometry. The source MetaCow
% credit strip is part of its pixels; the synthetic bi-spectral TIFF is clean.
%
% Copyright (c) International Color Consortium.
% BSD 3-Clause License. See LICENSE.md for details.

repo_root = fileparts(fileparts(fileparts(mfilename('fullpath'))));
assert(usejava('jvm'), 'iccdev:spectralJvmUnavailable', ...
  ['The native TIFF tools need Java, but usejava(''jvm'') is false. ' ...
   'Install a supported JRE and select it with jenv; see matlab/README.md.']);

% Release bundles keep most fixtures at the root and a subset under Testing.
cow_path = fullfile('hybrid', 'Data', 'smCows380_5_780.tif');
data_root = fullfile(repo_root, 'Testing');
build_dir = getenv('ICCDEV_BUILD_DIR');
if exist(fullfile(data_root, cow_path), 'file') ~= 2
  data_root = repo_root;
  if isempty(build_dir)
    build_dir = repo_root;
  end
end
source_file = fullfile(data_root, cow_path);
assert(exist(source_file, 'file') == 2, ...
  'Cannot find %s under %s or its Testing directory.', cow_path, repo_root);
assert(~isempty(build_dir) && exist(build_dir, 'dir') == 7, ...
  'Set ICCDEV_BUILD_DIR to the matching native iccDEV build directory.');

if ispc()
  tool_dir = fullfile(build_dir, 'bin', 'Release');
  dump_tool = fullfile(tool_dir, 'iccTiffDump.exe');
  sep_tool = fullfile(tool_dir, 'iccSpecSepToTiff.exe');
else
  dump_tool = fullfile(build_dir, 'Tools', 'IccTiffDump', 'iccTiffDump');
  sep_tool = fullfile(build_dir, 'Tools', 'IccSpecSepToTiff', ...
    'iccSpecSepToTiff');
end
if exist(dump_tool, 'file') ~= 2 || exist(sep_tool, 'file') ~= 2
  suffix = '';
  if ispc()
    suffix = '.exe';
  end
  dump_tool = fullfile(build_dir, ['iccTiffDump' suffix]);
  sep_tool = fullfile(build_dir, ['iccSpecSepToTiff' suffix]);
end
assert(exist(dump_tool, 'file') == 2 && exist(sep_tool, 'file') == 2, ...
  'Build or install iccTiffDump and iccSpecSepToTiff under %s.', build_dir);
split_help = spectral_run_tool('iccdev:spectralHelpFailed', ...
  {sep_tool, '--help'});
if ~contains(split_help, '--split')
  error('iccdev:spectralToolRevisionMismatch', ...
    '%s lacks --split support. Set ICCDEV_BUILD_DIR to a matching build.', ...
    sep_tool);
end

source_cube = imread(source_file);
assert(isa(source_cube, 'uint16') && isequal(size(source_cube), [420 600 81]), ...
  'The bundled source must decode as 420-by-600-by-81 uint16 pixels.');
source_icc = spectral_icc_tag(source_file);
assert(numel(source_icc) == 2352, ...
  'The bundled source must have its complete 2352-byte ICC profile.');

work_dir = tempname();
mkdir(work_dir);
work_cleanup = onCleanup(@() rmdir(work_dir, 's'));
try
  profile_file = fullfile(work_dir, 'source.icc');
  band_dir = fullfile(work_dir, 'bands');
  rebuilt_file = fullfile(work_dir, 'rebuilt.tif');

  dump_report = spectral_run_tool('iccdev:spectralDumpFailed', ...
    {dump_tool, source_file, profile_file});
  assert(~isempty(regexp(dump_report, ...
    'Spectral PCS:\s+0x0051ChannelReflectanceData', 'once')) && ...
    ~isempty(regexp(dump_report, ...
    'Spectral Range:\s+start=380(?:\.0)?nm,\s+end=780(?:\.0)?nm,\s+steps=81', ...
    'once')), ...
    'The embedded ICC spectral PCS/range differs from the expected 81 bands at 380:5:780 nm.');
  assert(isequal(source_icc(:), spectral_file_bytes(profile_file)), ...
    'iccTiffDump extraction changed the embedded ICC bytes.');

  spectral_run_tool('iccdev:spectralSplitFailed', ...
    {sep_tool, '--split', source_file, band_dir});
  for band = 1:81
    band_file = fullfile(band_dir, sprintf('band_%d', band));
    assert(exist(band_file, 'file') == 2, ...
      'The split omitted spectral band %d.', band);
    band_pixels = imread(band_file, 'tiff');
    assert(isequal(band_pixels, source_cube(:, :, band)), ...
      'Split spectral band %d differs from MATLAB source pixels.', band);
  end

  band_prefix = fullfile(band_dir, 'band_');
  spectral_run_tool('iccdev:spectralAssemblyFailed', ...
    {sep_tool, rebuilt_file, '1', '0', band_prefix, '1', '81', '1', profile_file});
  rebuilt_cube = imread(rebuilt_file);
  assert(isequal(rebuilt_cube, source_cube), ...
    'Reassembled TIFF pixels differ from the source across 81 bands.');
  assert(isequal(spectral_icc_tag(rebuilt_file), source_icc), ...
    'Reassembled TIFF changed the embedded ICC profile bytes.');

  % The four-pixel fixture's metadata inventory was reviewed separately.
  bs_source = fullfile(data_root, 'Spectral', 'bispectral', ...
    'gray-bs0004.tif');
  bs_profile = fullfile(data_root, 'Spectral', 'bispectral', ...
    'gray-bs0004.icc');
  assert(isequal(imread(bs_source), uint8([0 64; 128 255])), ...
    'The bi-spectral fixture pixels differ from their expected values.');
  bs_icc = spectral_icc_tag(bs_source);
  assert(isequal(bs_icc, spectral_file_bytes(bs_profile)), ...
    'The bi-spectral TIFF ICC tag differs from its standalone profile.');
  bs_extracted = fullfile(work_dir, 'bs-extracted.icc');
  dump_report = spectral_run_tool('iccdev:bispectralDumpFailed', ...
    {dump_tool, bs_source, bs_extracted});
  assert(contains(dump_report, '0x0004ChannelBiSpectralReflectanceData') && ...
    ~isempty(regexp(dump_report, ...
      '(?m)^ *Spectral Range: *start=400\.0nm, end=700\.0nm, steps=2$', ...
      'once')) && ...
    ~isempty(regexp(dump_report, ...
      '(?m)^ *BiSpectral Range: *start=400\.0nm, end=700\.0nm, steps=2$', ...
      'once')) && ...
    isequal(spectral_file_bytes(bs_extracted), bs_icc), ...
    'The embedded ICC.2 bi-spectral profile was not extracted intact.');

  bs_bands = fullfile(work_dir, 'bs-bands');
  spectral_run_tool('iccdev:bispectralSplitFailed', ...
    {sep_tool, '--split', bs_source, bs_bands});
  assert(isequal(imread(fullfile(bs_bands, 'band_1'), 'tiff'), ...
    uint8([0 64; 128 255])), ...
    'The bi-spectral grayscale band changed during split.');
  bs_rebuilt = fullfile(work_dir, 'bs-rebuilt.tif');
  spectral_run_tool('iccdev:bispectralAssemblyFailed', ...
    {sep_tool, bs_rebuilt, '0', '0', fullfile(bs_bands, 'band_'), ...
     '1', '1', '1', bs_profile});
  assert(isequal(imread(bs_rebuilt), uint8([0 64; 128 255])) && ...
    isequal(spectral_icc_tag(bs_rebuilt), bs_icc), ...
    'Bi-spectral pixels or ICC profile bytes changed during reassembly.');

  fprintf(['Spectral TIFF assurance passed: 81 bands, all 420-by-600 pixels ' ...
    'per band, ICC profile %d bytes preserved.\n'], numel(source_icc));
  fprintf('Bi-spectral TIFF assurance passed: four grayscale pixels and %d ICC.2 bytes preserved.\n', ...
    numel(bs_icc));
  fprintf(['Wavelengths 380:5:780 nm come from the embedded ICC spectral ' ...
    'range; a viewer must be given those labels explicitly.\n']);
catch cause
  clear work_cleanup
  rethrow(cause)
end
clear work_cleanup

function bytes = spectral_icc_tag(path)
  tif = Tiff(path, 'r');
  tif_cleanup = onCleanup(@() close(tif));
  bytes = uint8(getTag(tif, 34675));
  bytes = bytes(:);
end

function bytes = spectral_file_bytes(path)
  handle = fopen(path, 'rb');
  if handle < 0
    error('iccdev:spectralProfileReadFailed', ...
      'Cannot read extracted ICC profile: %s', path);
  end
  file_cleanup = onCleanup(@() fclose(handle));
  bytes = fread(handle, Inf, '*uint8');
end

function report = spectral_run_tool(error_id, args)
  command = javaObject('java.util.ArrayList');
  for i = 1:numel(args)
    command.add(javaObject('java.lang.String', args{i}));
  end
  builder = javaObject('java.lang.ProcessBuilder', command);
  if ~ispc() && ~ismac()
    original_path = path;
    path_cleanup = onCleanup(@() path(original_path));
    addpath(fileparts(fileparts(mfilename('fullpath'))));
    environment = builder.environment();
    environment.put('LD_LIBRARY_PATH', iccdev.qa.native_library_path( ...
      getenv('LD_LIBRARY_PATH'), fileparts(args{1})));
  end
  builder.redirectErrorStream(true);
  try
    process = builder.start();
  catch cause
    error(error_id, 'Unable to start %s: %s', args{1}, cause.message);
  end
  reader = javaObject('java.util.Scanner', process.getInputStream());
  reader_cleanup = onCleanup(@() reader.close());
  lines = {};
  while reader.hasNextLine()
    lines{end+1} = char(reader.nextLine()); %#ok<AGROW>
  end
  status = process.waitFor();
  report = strjoin(lines, newline);
  if status ~= 0
    error(error_id, '%s failed with exit %d:\n%s', args{1}, status, report);
  end
end
