function [status, standard_output, error_output] = run_native_process(command)
%RUN_NATIVE_PROCESS Run a native executable with literal arguments.
%   [STATUS, STDOUT, STDERR] = iccdev.qa.run_native_process(COMMAND) accepts
%   a cell vector containing the executable followed by its arguments.
%   Windows MATLAB uses .NET. Unix uses the system shell with every argument
%   quoted literally; command elements are never interpreted as shell syntax.
%
% Copyright (c) International Color Consortium.
% BSD 3-Clause License. See LICENSE.md for details.

  if nargin ~= 1 || ~iscell(command) || isempty(command) || ~isvector(command)
    error('iccdev:nativeCommandRequired', ...
      ['Provide a cell vector containing the executable followed by its arguments.\n' ...
       'Windows example (find Docker on PATH):\n' ...
       '  [status, output, diagnostics] = iccdev.qa.run_native_process({fullfile(getenv(''SystemRoot''), ''System32'', ''where.exe''), ''docker.exe''});\n' ...
       'POSIX example:\n' ...
       '  [status, output, diagnostics] = iccdev.qa.run_native_process({''/bin/echo'', ''iccDEV''});']);
  end
  for i = 1:numel(command)
    value = command{i};
    if ~((ischar(value) && (isempty(value) || size(value, 1) == 1)) || ...
        (isa(value, 'string') && isscalar(value)))
      error('iccdev:nativeInvalidCommand', ...
        'The executable and each argument must be a character vector or string scalar.');
    end
    command{i} = char(value);
    if any(command{i} == char(0))
      error('iccdev:nativeInvalidCommand', ...
        'The executable and arguments must not contain null characters.');
    end
  end
  if isempty(command{1})
    error('iccdev:nativeInvalidCommand', 'The executable must not be empty.');
  end
  [exists, attributes] = fileattrib(command{1}); %#ok<FILEATTRIB>
  if ~exists || ~isscalar(attributes) || attributes.directory
    error('iccdev:nativeExecutableNotFound', ...
      'Native executable not found: %s', command{1});
  end
  command{1} = attributes.Name;

  if ~ispc()
    output_path = tempname;
    error_path = [output_path '.err'];
    cleanup = onCleanup(@() delete_output_files(output_path, error_path));
    prefix = 'exec ';
    if ~ismac()
      library_path = iccdev.qa.native_library_path( ...
        getenv('LD_LIBRARY_PATH'), fileparts(command{1}));
      prefix = ['LD_LIBRARY_PATH=' quote_posix_argument(library_path) ' exec '];
    end
    if ~exist('OCTAVE_VERSION', 'builtin')
      original_shell = getenv('MATLAB_SHELL');
      restore_shell = onCleanup(@() setenv('MATLAB_SHELL', original_shell));
      setenv('MATLAB_SHELL', '/bin/sh');
    end
    tokens = cellfun(@quote_posix_argument, command, 'UniformOutput', false);
    status = system([prefix strjoin(tokens, ' ') ' < /dev/null > ' ...
      quote_posix_argument(output_path) ' 2> ' quote_posix_argument(error_path)]);
    standard_output = normalize_stdout(read_utf8_file(output_path));
    error_output = read_utf8_file(error_path);
    clear cleanup;
    return;
  end

  if exist('OCTAVE_VERSION', 'builtin') || ~NET.isNETSupported()
    error('iccdev:nativeProcessUnavailable', ...
      ['Native Windows processes require MATLAB with .NET support. ' ...
       'Use GNU Octave on Linux or macOS for native tool integration.']);
  end

  arguments = cellfun(@quote_windows_argument, command(2:end), ...
    'UniformOutput', false);
  start_info = System.Diagnostics.ProcessStartInfo();
  start_info.FileName = command{1};
  start_info.WorkingDirectory = pwd;
  start_info.Arguments = strjoin(arguments, ' ');
  start_info.UseShellExecute = false;
  start_info.CreateNoWindow = true;
  start_info.RedirectStandardOutput = true;
  start_info.RedirectStandardError = true;
  start_info.StandardOutputEncoding = System.Text.UTF8Encoding(false);
  start_info.StandardErrorEncoding = System.Text.UTF8Encoding(false);

  process = System.Diagnostics.Process();
  cleanup = onCleanup(@() dispose_process(process));
  process.StartInfo = start_info;
  if ~process.Start()
    error('iccdev:nativeProcessStartFailed', ...
      'Unable to start the native executable: %s', command{1});
  end
  output_task = process.StandardOutput.ReadToEndAsync();
  error_task = process.StandardError.ReadToEndAsync();
  process.WaitForExit();
  standard_output = normalize_stdout(char(output_task.Result));
  error_output = char(error_task.Result);
  status = double(process.ExitCode);
  clear cleanup;
end

function text = normalize_stdout(text)
  % Preserve the LF-separated text expected by the native tool callers.
  text = strrep(text, char([13 10]), char(10));
  text = strrep(text, char(13), char(10));
  if ~isempty(text) && text(end) == char(10)
    text(end) = [];
  end
end

function quoted = quote_posix_argument(argument)
  quote = char(39);
  quoted = [quote strrep(argument, quote, [quote '"' quote '"' quote]) quote];
end

function text = read_utf8_file(path)
  handle = fopen(path, 'rb');
  if handle < 0
    error('iccdev:nativeOutputUnavailable', ...
      'Unable to read native command diagnostics: %s', path);
  end
  cleanup = onCleanup(@() fclose(handle));
  bytes = fread(handle, Inf, '*uint8');
  text = native2unicode(reshape(bytes, 1, []), 'UTF-8');
end

function delete_output_files(output_path, error_path)
  paths = {output_path, error_path};
  for i = 1:numel(paths)
    if exist(paths{i}, 'file') == 2
      delete(paths{i});
    end
  end
end

function quoted = quote_windows_argument(argument)
  % Windows CRT rules: double backslashes before a closing quote, and use
  % 2*n+1 backslashes before a literal quote following n backslashes.
  quoted = '"';
  backslashes = 0;
  for i = 1:numel(argument)
    if argument(i) == '\'
      backslashes = backslashes + 1;
    elseif argument(i) == '"'
      quoted = [quoted repmat('\', 1, 2 * backslashes + 1) '"']; %#ok<AGROW>
      backslashes = 0;
    else
      quoted = [quoted repmat('\', 1, backslashes) argument(i)]; %#ok<AGROW>
      backslashes = 0;
    end
  end
  quoted = [quoted repmat('\', 1, 2 * backslashes) '"'];
end

function dispose_process(process)
  try
    if ~process.HasExited
      process.Kill();
      process.WaitForExit();
    end
  catch
    % A process that failed to start has no exit state.
  end
  process.Dispose();
end
