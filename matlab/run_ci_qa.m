function summary = run_ci_qa()
%RUN_CI_QA Run focused native MATLAB QA without release packaging.
%   Set ICCDEV_BUILD_DIR to the Release native build before calling.
%   Docker interoperability has a separate CI job and is the only allowed
%   unavailable group in the comprehensive suite.
%
% Copyright (c) International Color Consortium.
% BSD 3-Clause License. See LICENSE.md for details.

  matlab_dir = fileparts(mfilename('fullpath'));
  build_dir = getenv('ICCDEV_BUILD_DIR');
  assert(~isempty(build_dir) && exist(build_dir, 'dir') == 7, ...
    'iccdev:ciBuildMissing', 'Set ICCDEV_BUILD_DIR to the native build.');
  if ispc() && ~exist('OCTAVE_VERSION', 'builtin')
    assert(NET.isNETSupported(), 'iccdev:ciDotNetRequired', ...
      'Native Windows MATLAB tool wrappers require .NET support.');
  end
  assert(exist(fullfile(matlab_dir, '+iccdev', 'private', ...
    ['icc_mex.' mexext()]), 'file') == 3, ...
    'iccdev:ciMexMissing', 'Build the platform-native private MEX gateway.');
  addpath(matlab_dir);
  addpath(fullfile(matlab_dir, 'tests'));

  test_heif_dump_native(build_dir);
  test_profile_fields(build_dir);
  test_luminance_normalization();
  test_add_docker_path();
  test_plot();
  summary = run_local_qa();
  assert(summary.failed == 0, 'iccdev:ciTestFailed', ...
    'Native MATLAB QA must report zero failures.');
  if summary.skipped > 0
    assert(summary.skipped == 1 && isscalar(summary.skippedGroups) && ...
      strncmp(summary.skippedGroups{1}, 'Docker interoperability (', ...
      numel('Docker interoperability (')), ...
      'iccdev:ciUnexpectedSkip', ...
      'Only the separately tested Docker interoperability group may skip.');
  end
  run(fullfile(matlab_dir, 'examples', 'read_profile.m'));
  run(fullfile(matlab_dir, 'examples', 'color_transform.m'));
  fprintf('Native MATLAB CI QA passed on %s with %s.\n', computer(), mexext());
end
