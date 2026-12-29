function docker_dir = add_docker_path(docker_dir)
%ADD_DOCKER_PATH Configure the Docker CLI directory for this MATLAB session.
%
%   docker_dir = add_docker_path()
%   docker_dir = add_docker_path(docker_dir)
%
% On Windows, a bare call (including right-click Run) checks the per-user
% Docker Desktop installation first, then the all-users installation.
% Supply the directory explicitly for a custom installation or other OS.
% This helper does not run Docker or start the MATLAB QA suite.
%
% Copyright (c) International Color Consortium.
% BSD 3-Clause License. See LICENSE.md for details.

  if nargin == 0
    docker_dir = '';
    if ispc()
      candidates = windows_docker_directories();
      for i = 1:numel(candidates)
        if exist(fullfile(candidates{i}, 'docker.exe'), 'file') == 2
          docker_dir = candidates{i};
          break;
        end
      end
    end
    if isempty(docker_dir)
      error('iccdev:dockerPathRequired', ...
        'No Docker CLI was found in the default locations.\n\n%s', ...
        docker_path_instructions());
    end
  end

  if ~is_text_scalar(docker_dir)
    error('iccdev:dockerPathRequired', ...
      'Provide one Docker CLI directory as a character vector or string scalar.\n\n%s', ...
      docker_path_instructions());
  end

  docker_dir = char(docker_dir);
  [exists, attributes] = fileattrib(docker_dir); %#ok<FILEATTRIB>
  if ~exists || ~attributes.directory
    error('iccdev:dockerPathNotFound', ...
      'Docker CLI directory not found: %s\n\n%s', docker_dir, ...
      docker_path_instructions());
  end
  docker_dir = attributes.Name;

  if ispc()
    executable = fullfile(docker_dir, 'docker.exe');
  else
    executable = fullfile(docker_dir, 'docker');
  end
  if exist(executable, 'file') ~= 2
    error('iccdev:dockerExecutableNotFound', ...
      'Docker executable not found under %s.\n\n%s', docker_dir, ...
      docker_path_instructions());
  end

  current_path = getenv('PATH');
  entries = iccdev.qa.path_entries(current_path);
  if ~iccdev.qa.path_contains(entries, docker_dir)
    setenv('PATH', [docker_dir pathsep current_path]);
  end
  if nargout == 0
    fprintf(['Docker CLI directory: %s\nConfigured for this MATLAB session.\n' ...
      'Start Docker Desktop with Linux containers, then verify:\n' ...
      '  [status, output] = system(''docker version''); disp(output);\n' ...
      'When status is 0, run: run_docker_qa();\n'], docker_dir);
  end
end

function directories = windows_docker_directories()
  directories = {};
  local_app_data = getenv('LOCALAPPDATA');
  program_files = getenv('ProgramFiles');
  if ~isempty(local_app_data)
    directories{end + 1} = fullfile(local_app_data, 'Programs', ...
      'DockerDesktop', 'resources', 'bin');
  end
  if ~isempty(program_files)
    directories{end + 1} = fullfile(program_files, 'Docker', ...
      'Docker', 'resources', 'bin');
  end
end

function instructions = docker_path_instructions()
  defaults = '';
  if ispc()
    defaults = sprintf([ ...
      '3. For a standard Windows installation, run add_docker_path();\n' ...
      '   Per-user default:\n' ...
      '   add_docker_path(fullfile(getenv(''LOCALAPPDATA''), ''Programs'', ''DockerDesktop'', ''resources'', ''bin''));\n' ...
      '   All-users default:\n' ...
      '   add_docker_path(fullfile(getenv(''ProgramFiles''), ''Docker'', ''Docker'', ''resources'', ''bin''));\n']);
  end
  instructions = sprintf([ ...
    'Docker setup for MATLAB:\n' ...
    '1. Install Docker Desktop if needed: https://docs.docker.com/desktop/setup/install/\n' ...
    '2. Start Docker Desktop and select Linux containers.\n' ...
    '%s' ...
    'Custom location (choose the folder containing docker.exe on Windows or docker elsewhere):\n' ...
    '  docker_cli_directory = uigetdir('''', ''Select the Docker CLI directory'');\n' ...
    '  if ~isequal(docker_cli_directory, 0), add_docker_path(docker_cli_directory); end\n' ...
    'Verify the CLI and running daemon:\n' ...
    '  [status, output] = system(''docker version''); disp(output);\n' ...
    '  assert(status == 0, ''Start Docker Desktop and retry docker version.'');\n' ...
    'Then run iccDEV Docker QA:\n' ...
    '  run_docker_qa();\n' ...
    'PATH changes apply only to the current MATLAB session.'], defaults);
end

function valid = is_text_scalar(value)
  valid = (ischar(value) && (isempty(value) || size(value, 1) == 1)) || ...
    (isa(value, 'string') && isscalar(value));
end
