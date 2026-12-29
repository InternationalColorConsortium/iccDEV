function test_apply_rates(build_dir)
%TEST_APPLY_RATES Verify #3317 throughput on a build with telemetry enabled.
%
% Copyright (c) International Color Consortium.
% BSD 3-Clause License. See LICENSE.md for details.

  root = fileparts(fileparts(fileparts(mfilename('fullpath'))));
  testing = fullfile(root, 'Testing');
  source = fullfile(testing, 'ApplyDataFiles', 'test-profiles', 'sRGB_D65_MAT.icc');
  target = fullfile(testing, 'sRGB_v4_ICC_preference.icc');
  records = fullfile(testing, 'JsonCli', 'cli-float.txt');
  image = fullfile(testing, 'JsonCli', 'rgb-4x4-8bit.tif');
  work = tempname();
  mkdir(work);
  cleanup = onCleanup(@() rmdir(work, 's'));

  check_rate(build_dir, 'iccApplyNamedCmm', {records, '3', '1', target, '1'}, ...
    'input_records=3 ', 3, 'records');
  check_rate(build_dir, 'iccApplySearch', ...
    {records, '3', '1', source, '1', source, '1', '-INIT', '1'}, ...
    'completed records=3 ', 3, 'records');
  check_rate(build_dir, 'iccApplyProfiles', ...
    {image, fullfile(work, 'result.tif'), '1', '0', '0', '0', '1', source, '1', target, '1'}, ...
    'completed_pixels=16 total_pixels=16 ', 4^2, 'pixels');
  check_rate(build_dir, 'iccApplyToLink', ...
    {fullfile(work, 'link.icc'), '0', '3', '0', 'QA', '0', '1', '1', '0', source, '1', target, '1'}, ...
    'grid_nodes=27 ', 3^3, 'nodes');
end

function check_rate(build_dir, tool, args, marker, count, unit)
  report = invoke_native_cli(build_dir, tool, [{'--telemetry=human'}, args], 0);
  pattern = [tool ': completed [^\r\n]* elapsed_ms=(\d+\.\d{6}) ' ...
    'throughput_' unit '_per_second=(\d+\.\d{3})(?=\s|$)'];
  result = regexp(report, pattern, 'tokens');
  assert(isscalar(result) && contains(report, marker), ...
    'Expected %d %s and fractional millisecond telemetry from %s.\n%s', ...
    count, unit, tool, report);
  ms = str2double(result{1}{1});
  rate = str2double(result{1}{2});
  % The CLI rounds time to 0.000001 ms and throughput to 0.001 units/s.
  % Bound both half-unit errors without assuming a particular machine speed.
  tolerance = 0.0005 * ms + 0.0000005 * (rate + 0.0005);
  assert(ms > 0 && rate > 0 && abs(rate * ms - count * 1000) <= tolerance, ...
    '%s rate does not match the measured interval.\n%s', tool, report);
  fprintf('%s measured %.6f ms, %.3f %s/s for %d %s.\n', tool, ms, rate, unit, count, unit);
end
