function test_add_docker_path()
%TEST_ADD_DOCKER_PATH Verify Docker defaults and explicit PATH configuration.
%
% Copyright (c) International Color Consortium.
% BSD 3-Clause License. See LICENSE.md for details.

  original_path = getenv('PATH');
  original_local_app_data = getenv('LOCALAPPDATA');
  original_program_files = getenv('ProgramFiles');
  restore_path = onCleanup(@() restore_environment(original_path, ...
    original_local_app_data, original_program_files));
  docker_dir = tempname;
  mkdir(docker_dir);
  remove_dir = onCleanup(@() rmdir(docker_dir, 's'));

  if ispc()
    executable = fullfile(docker_dir, 'docker.exe');
  else
    executable = fullfile(docker_dir, 'docker');
  end
  file = fopen(executable, 'wb');
  assert(file >= 0, 'Unable to create the Docker executable fixture.');
  fclose(file);

  selected = add_docker_path(docker_dir);
  assert(strcmp(selected, docker_dir), ...
    'The helper should return the selected Docker directory.');
  entries = regexp(getenv('PATH'), pathsep, 'split');
  assert(strcmpi(entries{1}, docker_dir), ...
    'The selected Docker directory should be first on PATH.');

  selected = add_docker_path(docker_dir);
  entries = regexp(getenv('PATH'), pathsep, 'split');
  assert(sum(strcmpi(entries, docker_dir)) == 1, ...
    'Repeated calls must not duplicate the Docker directory.');

  invalid_failed = false;
  try
    add_docker_path(char('first', 'second'));
  catch e
    invalid_failed = strcmp(e.identifier, 'iccdev:dockerPathRequired');
  end
  assert(invalid_failed, ...
    'Multi-row character arrays must be rejected.');

  assert_rejection(@() add_docker_path(fullfile(docker_dir, 'missing')), ...
    'iccdev:dockerPathNotFound');
  empty_dir = fullfile(docker_dir, 'without-cli');
  mkdir(empty_dir);
  assert_rejection(@() add_docker_path(empty_dir), ...
    'iccdev:dockerExecutableNotFound');

  if ispc()
    local_root = fullfile(docker_dir, 'per-user');
    program_root = fullfile(docker_dir, 'all-users');
    setenv('LOCALAPPDATA', local_root);
    setenv('ProgramFiles', program_root);
    assert_rejection(@() add_docker_path(), 'iccdev:dockerPathRequired');

    local_default = fullfile(local_root, 'Programs', 'DockerDesktop', 'resources', 'bin');
    program_default = fullfile(program_root, 'Docker', 'Docker', 'resources', 'bin');
    mkdir(local_default);
    mkdir(program_default);
    assert_rejection(@() add_docker_path(), 'iccdev:dockerPathRequired');

    create_fixture(fullfile(program_default, 'docker.exe'));
    selected = add_docker_path();
    assert(strcmp(selected, program_default), ...
      'The all-users default must work when no per-user CLI is installed.');

    create_fixture(fullfile(local_default, 'docker.exe'));
    selected = add_docker_path();
    assert(strcmp(selected, local_default), ...
      'An installed per-user CLI must take precedence over the all-users default.');
    selected = add_docker_path();
    entries = regexp(getenv('PATH'), pathsep, 'split');
    assert(sum(strcmpi(entries, local_default)) == 1, ...
      'Repeated default calls must not duplicate the Docker directory.');

    selected = add_docker_path(docker_dir);
    assert(strcmp(selected, docker_dir), ...
      'An explicit custom directory must be preserved.');
    output = evalc('add_docker_path();');
    assert(~isempty(strfind(output, 'Configured for this MATLAB session.')) && ... %#ok<STREMP>
      ~isempty(strfind(output, 'docker version')) && ... %#ok<STREMP>
      ~isempty(strfind(output, 'run_docker_qa();')), ... %#ok<STREMP>
      'Right-click Run must report the selected directory and next steps.');

    setenv('LOCALAPPDATA', '');
    selected = add_docker_path();
    assert(strcmp(selected, program_default), ...
      'An empty LOCALAPPDATA must not create a relative default directory.');
    setenv('ProgramFiles', '');
    assert_rejection(@() add_docker_path(), 'iccdev:dockerPathRequired');
  else
    assert_rejection(@() add_docker_path(), 'iccdev:dockerPathRequired');
  end

  first_dir = fullfile(tempdir, 'iccdev-path-first');
  second_dir = fullfile(tempdir, 'iccdev-path-second');
  entries = iccdev.qa.path_entries([pathsep first_dir pathsep '.' pathsep ...
    'relative' pathsep pathsep second_dir pathsep]);
  assert(isequal(entries, {first_dir, second_dir}), ...
    'Empty and relative PATH entries must be removed before tool discovery.');
  assert(~iccdev.qa.path_contains({'CaseSensitive'}, 'casesensitive', false), ...
    'Case-sensitive filesystems must preserve distinct PATH entries.');
  assert(iccdev.qa.path_contains({'CaseInsensitive'}, 'caseinsensitive', true), ...
    'Windows PATH comparisons should ignore case.');

  clear remove_dir restore_path;
  fprintf('Docker PATH helper tests passed.\n');
end

function assert_rejection(invoke, expected_id)
  before = getenv('PATH');
  error_id = '';
  message = '';
  try
    invoke();
  catch e
    error_id = e.identifier;
    message = e.message;
  end
  assert(strcmp(error_id, expected_id), ...
    'Expected %s, received %s.', expected_id, error_id);
  assert(strcmp(getenv('PATH'), before), ...
    'Rejected Docker paths must leave PATH unchanged.');
  markers = {'Docker Desktop', 'docker_cli_directory = uigetdir(', ...
    'system(''docker version'')', 'run_docker_qa();', 'current MATLAB session'};
  if ispc()
    markers = [markers, {'add_docker_path();', 'LOCALAPPDATA', 'ProgramFiles'}];
  end
  for i = 1:numel(markers)
    assert(~isempty(strfind(message, markers{i})), ... %#ok<STREMP>
      'Docker recovery instructions omitted: %s', markers{i});
  end
end

function create_fixture(path)
  file = fopen(path, 'wb');
  assert(file >= 0, 'Unable to create the Docker executable fixture.');
  fclose(file);
end

function restore_environment(path, local_app_data, program_files)
  setenv('PATH', path);
  setenv('LOCALAPPDATA', local_app_data);
  setenv('ProgramFiles', program_files);
end
