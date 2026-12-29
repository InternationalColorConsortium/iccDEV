function output = invoke_native_cli(build_dir, name, args, expected)
%INVOKE_NATIVE_CLI Capture diagnostics from the selected native MATLAB QA build.
%
% Copyright (c) International Color Consortium.
% BSD 3-Clause License. See LICENSE.md for details.

  % Select only this build. Pass the argument vector directly, without a shell.
  if ispc()
    tool = fullfile(build_dir, 'bin', 'Release', [name '.exe']);
  else
    tool = fullfile(build_dir, 'Tools', ['I' name(2:end)], name);
  end
  assert(isfile(tool), 'Missing native tool %s', tool);
  command = java.util.ArrayList();
  command.add(java.lang.String(tool));
  for i = 1:numel(args)
    command.add(java.lang.String(args{i}));
  end
  builder = java.lang.ProcessBuilder(command);
  if isunix() && ~ismac()
    env = builder.environment();
    env.put('LD_LIBRARY_PATH', iccdev.qa.native_library_path( ...
      getenv('LD_LIBRARY_PATH'), fileparts(tool)));
  end
  builder.redirectErrorStream(true);
  process = builder.start();
  reader = java.util.Scanner(process.getInputStream());
  cleanup = onCleanup(@() reader.close());
  reader.useDelimiter('\A');
  output = '';
  if reader.hasNext()
    output = char(reader.next());
  end
  clear cleanup;
  status = process.waitFor();
  if isunix() && expected == -1
    expected = 255;
  end
  assert(status == expected, '%s returned %d, expected %d.\n%s', name, status, expected, output);
end
