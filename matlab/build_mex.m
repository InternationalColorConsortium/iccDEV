function build_mex(varargin)
%BUILD_MEX Build the icc_mex MEX gateway for MATLAB/Octave.
%
%   build_mex()                         % auto-detect build dir
%   build_mex('BuildDir', '/path/to')   % explicit build directory
%   build_mex('Debug', true)            % debug build
%
% Requirements:
%   - MATLAB with MEX compiler configured, or GNU Octave with mkoctfile
%   - IccProfLib2 built (static or shared library)
%   - C++17 compiler
%
% Copyright (c) International Color Consortium.
% BSD 3-Clause License. See LICENSE.md for details.

  p = inputParser;
  addParameter(p, 'BuildDir', '', @is_text_scalar);
  addParameter(p, 'Debug', false, ...
    @(value) islogical(value) && isscalar(value));
  parse(p, varargin{:});

  thisDir  = fileparts(mfilename('fullpath'));
  repoRoot = fileparts(thisDir);
  mexSrc   = fullfile(thisDir, 'mex', 'icc_mex.cpp');
  inclDir  = fullfile(repoRoot, 'IccProfLib');

  % Find build directory
  defaultBuildDir = fullfile(repoRoot, 'Build');
  if ispc()
    defaultBuildDir = fullfile(repoRoot, 'msvc');
  end
  buildDir = char(p.Results.BuildDir);
  if isempty(buildDir)
    buildDir = getenv('ICCDEV_BUILD_DIR');
  end
  if isempty(buildDir)
    buildDir = defaultBuildDir;
  end

  % Search for library. Normal MATLAB/Octave builds must not link debug CRT
  % artifacts; pass 'Debug', true when intentionally using debug libraries.
  releaseLibNames = {
    'IccProfLib2-static'
    'IccProfLib2'
  };
  debugLibNames = {
    'IccProfLib2-staticd'
    'IccProfLib2d'
  };
  releaseSearchDirs = {
    buildDir
    fullfile(buildDir, 'IccProfLib')
    fullfile(buildDir, 'lib')
    fullfile(buildDir, 'Release')
    fullfile(buildDir, 'IccProfLib', 'Release')
  };
  debugSearchDirs = {
    fullfile(buildDir, 'Debug')
    fullfile(buildDir, 'IccProfLib', 'Debug')
    buildDir
    fullfile(buildDir, 'IccProfLib')
  };
  if p.Results.Debug
    libNames = [debugLibNames; releaseLibNames];
    searchDirs = [debugSearchDirs; releaseSearchDirs];
  else
    libNames = releaseLibNames;
    searchDirs = releaseSearchDirs;
  end

  libDir = '';
  libName = '';
  for i = 1:numel(searchDirs)
    d = searchDirs{i};
    for n = 1:numel(libNames)
      candidateLibName = libNames{n};
      if ispc()
        candidates = {fullfile(d, [candidateLibName '.lib']), ...
                      fullfile(d, ['lib' candidateLibName '.a'])};
      else
        candidates = {fullfile(d, ['lib' candidateLibName '.a']), ...
                      fullfile(d, [candidateLibName '.a']), ...
                      fullfile(d, ['lib' candidateLibName '.so']), ...
                      fullfile(d, ['lib' candidateLibName '.dylib'])};
      end
      for j = 1:numel(candidates)
        if exist(candidates{j}, 'file')
          libDir = d;
          libName = candidateLibName;
          break;
        end
      end
      if ~isempty(libDir), break; end
    end
    if ~isempty(libDir), break; end
  end

  if isempty(libDir)
    if ~p.Results.Debug && has_library(debugSearchDirs, debugLibNames)
      error('iccdev:debugLibForReleaseMex', ...
        ['Found only Debug IccProfLib2 libraries. Build a Release iccDEV tree, ' ...
         'or call build_mex(''Debug'', true) with a compatible debug MATLAB/Octave runtime.']);
    end
    if ispc()
      buildInstructions = sprintf([ ...
        'In PowerShell, with CMake on PATH and VCPKG_ROOT set to your vcpkg checkout:\n' ...
        '  Set-Location -LiteralPath ''%s''\n' ...
        '  cmake --preset vs2022-x64 -S Build/Cmake -B msvc\n' ...
        '  cmake --build msvc --config Release --target IccProfLib2-static --parallel\n'], ...
        strrep(repoRoot, '''', ''''''));
    else
      quote = char(39);
      shellRepo = [quote strrep(repoRoot, quote, [quote '"' quote '"' quote]) quote];
      buildInstructions = sprintf([ ...
        'In a terminal with CMake and the native build dependencies installed:\n' ...
        '  cd %s\n' ...
        '  cmake -S Build/Cmake -B Build -DCMAKE_BUILD_TYPE=Release\n' ...
        '  cmake --build Build --config Release --target IccProfLib2-static --parallel\n'], ...
        shellRepo);
    end
    error('iccdev:libNotFound', ...
      ['Cannot find an IccProfLib2 static/shared library.\n' ...
       'Searched build root: %s\n\n' ...
       'build_mex requires an existing native library; it builds only the MEX gateway.\n' ...
       'To create a standard Release build:\n%s\n' ...
       'For compiler, CMake and dependency setup, see:\n  %s\n\n' ...
       'Then run these commands in MATLAB:\n' ...
       '  setenv(''ICCDEV_BUILD_DIR'', ''%s'');\n' ...
       '  build_mex;\n' ...
       'If already built elsewhere, use that build root in setenv, or call:\n' ...
       '  build_mex(''BuildDir'', ''%s'');\n' ...
       'ICCDEV_BUILD_DIR set with MATLAB setenv applies only to this session.'], ...
      buildDir, buildInstructions, fullfile(repoRoot, 'docs', 'matlab-bindings.md'), ...
      strrep(defaultBuildDir, '''', ''''''), strrep(defaultBuildDir, '''', ''''''));
  end

  fprintf('Building icc_mex:\n');
  fprintf('  Source:  %s\n', mexSrc);
  fprintf('  Include: %s\n', inclDir);
  fprintf('  Library: %s in %s\n', libName, libDir);

  [dependencyArgs, runtimeFiles] = find_optional_dependencies( ...
    buildDir, libName, p.Results.Debug);
  for i = 1:numel(dependencyArgs)
    fprintf('  Dependency: %s\n', dependencyArgs{i});
  end

  % Build MEX arguments
  if exist('OCTAVE_VERSION', 'builtin')
    cxxFlags = {'-std=c++17'};
  elseif ispc()
    % MATLAB loads its bundled MSVCP140.dll, which can predate the
    % MSVC 17.10 constexpr std::mutex layout used by newer compilers.
    cxxFlags = {['COMPFLAGS=$COMPFLAGS /std:c++17 /EHsc ' ...
      '/D_DISABLE_CONSTEXPR_MUTEX_CONSTRUCTOR']};
  elseif ismac()
    cxxFlags = {'CXXFLAGS=$CXXFLAGS -std=c++17'};
    cachePath = fullfile(buildDir, 'CMakeCache.txt');
    if exist(cachePath, 'file')
      target = regexp(fileread(cachePath), ...
        '(?m)^CMAKE_OSX_DEPLOYMENT_TARGET:[^=\r\n]*=([^\r\n]*)', ...
        'tokens', 'once');
      if ~isempty(target) && ~isempty(strtrim(target{1}))
        deploymentTarget = strtrim(target{1});
        if isempty(regexp(deploymentTarget, '^\d+(\.\d+){0,2}$', 'once'))
          error('iccdev:invalidDeploymentTarget', ...
            'Invalid CMAKE_OSX_DEPLOYMENT_TARGET in %s.', cachePath);
        end
        fprintf('  macOS deployment target: %s\n', deploymentTarget);
        targetFlag = [' -mmacosx-version-min=' deploymentTarget];
        cxxFlags{1} = [cxxFlags{1} targetFlag];
        cxxFlags{end+1} = ['LDFLAGS=$LDFLAGS' targetFlag];
      end
    end
  else
    cxxFlags = {'CXXFLAGS=$CXXFLAGS -std=c++17', ...
      'LDFLAGS=$LDFLAGS -static-libstdc++'};
  end

  if p.Results.Debug
    cxxFlags{end+1} = '-g';
  end

  if exist('OCTAVE_VERSION', 'builtin')
    % Octave: place MEX alongside +iccdev/ directory (private/ not resolved)
    outDir = thisDir;
  else
    % MATLAB: place in +iccdev/private for proper namespace scoping
    outDir = fullfile(thisDir, '+iccdev', 'private');
  end
  if ~exist(outDir, 'dir')
    mkdir(outDir);
  end

  libraryArgs = [{['-L' libDir]}, {['-l' libName]}, dependencyArgs];
  if ~exist('OCTAVE_VERSION', 'builtin') && ~ispc() && ~ismac()
    % MATLAB preloads its bundled libstdc++, which can predate the host
    % compiler's GLIBCXX symbol versions. The stock LINKLIBS names
    % -lstdc++ explicitly, which overrides -static-libstdc++. Replace
    % LINKLIBS with the iccDEV and MATLAB libraries only; mex appends -L/-l
    % arguments to LINKLIBS, so they must be part of the override. The mex
    % version script exports only mexFunction, keeping the static C++
    % runtime private to the gateway.
    matlabLibDir = fullfile(matlabroot(), 'bin', computer('arch'));
    cxxFlags{end+1} = ['LINKLIBS=' strjoin(cellfun(@quote_link_arg, ...
      libraryArgs, 'UniformOutput', false), ' ') ...
      sprintf(' -Wl,--as-needed -Wl,-rpath-link,"%s" -L"%s" -lmx -lmex -lmat -lm', ...
      matlabLibDir, matlabLibDir)];
    libraryArgs = {};
  end

  commonArgs = [
    cxxFlags, ...
    {['-I' inclDir]}, ...
    libraryArgs
  ];

  fprintf('  Output:  %s\n', outDir);

  if exist('OCTAVE_VERSION', 'builtin')
    outFile = fullfile(outDir, ['icc_mex.' mexext()]);
    args = [commonArgs, {'-o', outFile}, {mexSrc}];
    fprintf('  mkoctfile --mex %s\n', strjoin(args, ' '));
    mkoctfile('--mex', args{:});
  else
    args = [commonArgs, {'-outdir', outDir}, {mexSrc}];
    fprintf('  mex %s\n', strjoin(args, ' '));
    mex(args{:});
    if ~ispc() && ~ismac()
      verify_private_cxx_runtime(fullfile(outDir, ['icc_mex.' mexext()]));
    end
  end

  for i = 1:numel(runtimeFiles)
    copyfile(runtimeFiles{i}, outDir, 'f');
    fprintf('  Runtime: %s\n', runtimeFiles{i});
  end

  fprintf('Build complete. Run these commands in MATLAB:\n');
  fprintf('  addpath(''%s'');\n', strrep(thisDir, '''', ''''''));
  fprintf('  cmm = iccdev.IccCmm();\n');
  fprintf('  assert(cmm.is_valid());\n');
  fprintf('  cmm.close();\n');
end

function arg = quote_link_arg(arg)
  if strncmp(arg, '-L', 2)
    arg = ['-L"' arg(3:end) '"'];
  end
end

function verify_private_cxx_runtime(mexFile)
  [status, output] = system(sprintf('readelf -d "%s"', mexFile));
  if status ~= 0
    error('iccdev:mexRuntimeCheckFailed', ...
      'Unable to inspect %s with readelf:\n%s', mexFile, output);
  end
  if ~isempty(strfind(output, 'libstdc++')) %#ok<STREMP>
    error('iccdev:sharedLibstdcxx', ...
      ['%s depends on the shared libstdc++, which MATLAB replaces with ' ...
       'its bundled runtime. Link it with -static-libstdc++.'], mexFile);
  end
  fprintf('  Runtime: libstdc++ linked privately\n');
end

function [linkArgs, runtimeFiles] = find_optional_dependencies( ...
    buildDir, libName, debugBuild)
  linkArgs = {};
  runtimeFiles = {};

  if isempty(strfind(libName, '-static')) %#ok<STREMP>
    return;
  end

  cachePath = fullfile(buildDir, 'CMakeCache.txt');
  if ~exist(cachePath, 'file')
    return;
  end

  cacheText = fileread(cachePath);
  if isempty(regexp(cacheText, '(?m)^ICC_USE_ZLIB:BOOL=ON\s*$', 'once'))
    return;
  end

  if ~ispc()
    linkArgs = {'-lz'};
    return;
  end

  triplet = 'x64-windows';
  tripletMatch = regexp(cacheText, ...
    '(?m)^VCPKG_TARGET_TRIPLET:[^=]*=([^\r\n]+)\s*$', 'tokens', 'once');
  if ~isempty(tripletMatch)
    triplet = strtrim(tripletMatch{1});
  end
  cachedInstalledRoot = '';
  installedMatch = regexp(cacheText, ...
    '(?m)^VCPKG_INSTALLED_DIR:[^=]*=([^\r\n]+)\s*$', 'tokens', 'once');
  if ~isempty(installedMatch)
    cachedInstalledRoot = strtrim(installedMatch{1});
  end
  installedRoot = iccdev.qa.select_vcpkg_installed_root( ...
    buildDir, cachedInstalledRoot, triplet);
  tripletRoot = fullfile(installedRoot, triplet);
  staticTriplet = ~isempty(strfind(triplet, '-static')); %#ok<STREMP>
  if debugBuild
    libraryCandidates = {
      fullfile(tripletRoot, 'debug', 'lib', 'libzd.lib')
      fullfile(tripletRoot, 'debug', 'lib', 'libzsd.lib')
      fullfile(tripletRoot, 'debug', 'lib', 'zd.lib')
      fullfile(tripletRoot, 'debug', 'lib', 'zsd.lib')
      fullfile(tripletRoot, 'debug', 'lib', 'zlibd.lib')
      fullfile(tripletRoot, 'debug', 'lib', 'zlibstaticd.lib')
    };
    runtimeCandidates = {
      fullfile(tripletRoot, 'debug', 'bin', 'libzd.dll')
      fullfile(tripletRoot, 'debug', 'bin', 'zd.dll')
      fullfile(tripletRoot, 'debug', 'bin', 'z.dll')
      fullfile(tripletRoot, 'debug', 'bin', 'zlibd1.dll')
    };
  else
    libraryCandidates = {
      fullfile(tripletRoot, 'lib', 'libz.lib')
      fullfile(tripletRoot, 'lib', 'libzs.lib')
      fullfile(tripletRoot, 'lib', 'z.lib')
      fullfile(tripletRoot, 'lib', 'zs.lib')
      fullfile(tripletRoot, 'lib', 'zlib.lib')
      fullfile(tripletRoot, 'lib', 'zlibstatic.lib')
    };
    runtimeCandidates = {
      fullfile(tripletRoot, 'bin', 'libz.dll')
      fullfile(tripletRoot, 'bin', 'z.dll')
      fullfile(tripletRoot, 'bin', 'zlib1.dll')
    };
  end

  zlibLibrary = first_existing_file(libraryCandidates);
  if isempty(zlibLibrary)
    error('iccdev:zlibNotFound', ...
      ['IccProfLib2-static was built with ICC_USE_ZLIB=ON, but its zlib ' ...
       'import library was not found under %s.'], tripletRoot);
  end
  linkArgs = {zlibLibrary};

  zlibRuntime = first_existing_file(runtimeCandidates);
  if ~isempty(zlibRuntime)
    runtimeFiles = {zlibRuntime};
  elseif ~staticTriplet
    error('iccdev:zlibRuntimeNotFound', ...
      ['The dynamic vcpkg triplet %s requires a zlib runtime DLL, but no ' ...
       'supported DLL name was found under %s.'], triplet, tripletRoot);
  end
end

function path = first_existing_file(candidates)
  path = '';
  for i = 1:numel(candidates)
    if exist(candidates{i}, 'file')
      path = candidates{i};
      return;
    end
  end
end

function found = has_library(searchDirs, libNames)
  found = false;
  for i = 1:numel(searchDirs)
    d = searchDirs{i};
    for n = 1:numel(libNames)
      candidateLibName = libNames{n};
      if ispc()
        candidates = {fullfile(d, [candidateLibName '.lib']), ...
                      fullfile(d, ['lib' candidateLibName '.a'])};
      else
        candidates = {fullfile(d, ['lib' candidateLibName '.a']), ...
                      fullfile(d, [candidateLibName '.a']), ...
                      fullfile(d, ['lib' candidateLibName '.so']), ...
                      fullfile(d, ['lib' candidateLibName '.dylib'])};
      end
      for j = 1:numel(candidates)
        if exist(candidates{j}, 'file')
          found = true;
          return;
        end
      end
    end
  end
end

function valid = is_text_scalar(value)
  valid = (ischar(value) && (isempty(value) || size(value, 1) == 1)) || ...
    (isa(value, 'string') && isscalar(value));
end
