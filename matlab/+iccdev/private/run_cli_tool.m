function [standard_output, error_output] = run_cli_tool(tool_name, input_path, arguments, build_dir, explicit_tool, error_prefix)
%RUN_CLI_TOOL Run an iccDEV CLI tool with literal arguments.
%
% Copyright (c) International Color Consortium.
% BSD 3-Clause License. See LICENSE.md for details.

  input_path = canonical_file(input_path, [error_prefix 'InputNotFound'], ...
    [tool_name ' input']);
  tool_path = find_tool(tool_name, build_dir, explicit_tool, error_prefix);

  try
    [status, standard_output, error_output] = ...
      iccdev.qa.run_native_process([{tool_path, input_path}, reshape(arguments, 1, [])]);
  catch e
    error([error_prefix 'ProcessStartFailed'], ...
      'Unable to start %s: %s', tool_name, e.message);
  end

  if status ~= 0
    diagnostics = strtrim(sprintf('%s\n%s', standard_output, error_output));
    error([error_prefix 'CommandFailed'], '%s failed with status %d:\n%s', ...
      tool_name, status, diagnostics);
  end
end

function tool_path = find_tool(tool_name, build_dir, explicit_tool, error_prefix)
  if ~isempty(explicit_tool)
    tool_path = canonical_file(explicit_tool, [error_prefix 'ToolNotFound'], ...
      [tool_name ' executable']);
    return;
  end

  this_dir = fileparts(mfilename('fullpath'));
  repo_root = fileparts(fileparts(fileparts(this_dir)));
  build_dirs = {};
  if ~isempty(build_dir)
    build_dirs{end+1} = build_dir;
  end
  env_build_dir = getenv('ICCDEV_BUILD_DIR');
  if ~isempty(env_build_dir)
    build_dirs{end+1} = env_build_dir;
  end
  build_dirs = [build_dirs(:); {
    fullfile(repo_root, 'msvc')
    fullfile(repo_root, 'out', 'matlab')
    fullfile(repo_root, 'Build', 'Cmake', 'build')
    fullfile(repo_root, 'Build')
  }];

  if ispc()
    executable = [tool_name '.exe'];
    names = {
      fullfile('bin', 'Release', executable)
      fullfile('bin', executable)
      fullfile('Tools', tool_target(tool_name), 'Release', executable)
      fullfile('Tools', tool_target(tool_name), executable)
    };
  else
    executable = tool_name;
    names = {
      fullfile('bin', executable)
      fullfile('Tools', tool_target(tool_name), executable)
    };
  end

  for i = 1:numel(build_dirs)
    for j = 1:numel(names)
      candidate = fullfile(build_dirs{i}, names{j});
      if exist(candidate, 'file') == 2
        tool_path = canonical_file(candidate, [error_prefix 'ToolNotFound'], ...
          [tool_name ' executable']);
        return;
      end
    end
  end

  path_dirs = iccdev.qa.path_entries(getenv('PATH'));
  for i = 1:numel(path_dirs)
    candidate = fullfile(path_dirs{i}, executable);
    if exist(candidate, 'file') == 2
      tool_path = canonical_file(candidate, [error_prefix 'ToolNotFound'], ...
        [tool_name ' executable']);
      return;
    end
  end

  error([error_prefix 'ToolNotFound'], ...
    ['%s was not found. Build %s, set ICCDEV_BUILD_DIR, or pass the ' ...
     'corresponding Tool option.'], tool_name, tool_name);
end

function target = tool_target(tool_name)
  switch tool_name
    case 'iccToJson'
      target = 'IccToJson';
    case 'iccFromJson'
      target = 'IccFromJson';
    case 'iccHeifDump'
      target = 'IccHeifDump';
    otherwise
      error('iccdev:unsupportedTool', 'Unsupported CLI tool: %s', tool_name);
  end
end

function path = canonical_file(path, error_id, description)
  [exists, attributes] = fileattrib(path); %#ok<FILEATTRIB>
  if ~exists || attributes.directory
    error(error_id, '%s not found: %s', description, path);
  end
  path = attributes.Name;
end
