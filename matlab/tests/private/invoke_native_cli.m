function output = invoke_native_cli(build_dir, name, args, expected)
%INVOKE_NATIVE_CLI Capture diagnostics from the selected native MATLAB QA build.
%
% Copyright (c) International Color Consortium.
% BSD 3-Clause License. See LICENSE.md for details.

  % Select only this build and pass literal arguments to the shared launcher.
  if ispc()
    tool = fullfile(build_dir, 'bin', 'Release', [name '.exe']);
  else
    tool = fullfile(build_dir, 'Tools', ['I' name(2:end)], name);
  end
  assert(isfile(tool), 'Missing native tool %s', tool);
  [status, standard_output, error_output] = ...
    iccdev.qa.run_native_process([{tool}, reshape(args, 1, [])]);
  output = sprintf('%s\n%s', standard_output, error_output);
  if isunix() && expected == -1
    expected = 255;
  end
  assert(status == expected, '%s returned %d, expected %d.\n%s', name, status, expected, output);
end
