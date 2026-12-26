function result = check_hdr_carrier_3217(profile_path)
%CHECK_HDR_CARRIER_3217 Evaluate the static LUTs in the issue 3217 profile.
%   result = iccdev.qa.check_hdr_carrier_3217(profile_path)
%   Supply the extracted ICC file or the profile rebuilt from the issue XML.
%   This double-precision calculation needs neither a MEX nor a native CMM.
%   Returns the Q1 round-trip metrics and Q3 step and curvature metrics.
%   Agreement with reference metrics is distinct from passing PAWG Q1.
%
% Copyright (c) International Color Consortium.
% BSD 3-Clause License. See LICENSE.md for details.

  if nargin < 1
    error('iccdev:hdrCarrierRequired', ...
      ['Extract the ICC profile with iccPngDump, then run ' ...
       'result = iccdev.qa.check_hdr_carrier_3217(profile_path);']);
  end
  fid = fopen(profile_path, 'rb');
  if fid < 0
    error('iccdev:hdrCarrierNotFound', 'Cannot open the extracted ICC profile: %s', profile_path);
  end
  cleanup = onCleanup(@() fclose(fid));
  % Both layouts are under 27 KiB. Bound reads even for a misplaced PNG.
  bytes = fread(fid, 65537, 'uint8=>double')';
  require(numel(bytes) >= 132 && numel(bytes) <= 65536 && ...
    u32(bytes(1:4)) == numel(bytes) && bytes(9) == 4 && ...
    isequal(char(bytes(13:24)), 'mntrRGB XYZ ') && ...
    isequal(char(bytes(37:40)), 'acsp'), 'v4 RGB display profile with XYZ PCS');
  count = u32(bytes(129:132));
  require(132 + 12 * count <= numel(bytes), 'tag directory');
  entries = reshape(bytes(133:132 + 12 * count), 12, [])';
  cicp = tag(bytes, entries, 'cicp', 'cicp');
  require(isequal(cicp(9:end), [12 16 0 1]), 'Display P3 / PQ coding');
  tag(bytes, entries, 'HAGC', 'hagc');
  tag(bytes, entries, 'hdgm', 'gmap');
  forward = read_lut(tag(bytes, entries, 'A2B0', 'mAB '), true);
  reverse = read_lut(tag(bytes, entries, 'B2A0', 'mBA '), false);

  rgb = double(iccdev.qa.bounded_grid(3, 9));
  lab = zeros(size(rgb, 1), 3, 3);
  for pass = 1:3
    pcs = forward_pcs(forward, rgb);
    lab(:, :, pass) = iccdev.qa.pcs_to_lab(pcs, iccdev.ColorSpace.XYZ);
    if pass < 3
      x = apply_matrix(pcs, reverse.matrix);
      % ICC.1:2022 Table 68, type 1. The reverse CLUT is identity.
      p = reverse.params;
      m = max(0, x .* p(2, :) + p(3, :)) .^ p(1, :);
      rgb = curves(reverse.samples, min(1, m));
    end
  end
  first = iccdev.qa.delta_e_2000(lab(:, :, 1), lab(:, :, 2));
  second = iccdev.qa.delta_e_2000(lab(:, :, 2), lab(:, :, 3));
  result = struct('samples', numel(first), 'firstAverage', mean(first), ...
    'firstMaximum', max(first), 'secondAverage', mean(second), ...
    'secondMaximum', max(second));

  % Q3 uses 65 points on each path. Never take a step between paths.
  ramp = (0:64)' / 64;
  paths = 0.5 * ones(65, 3, 4);
  paths(:, :, 1) = repmat(ramp, 1, 3);
  steps = zeros(64, 4);
  for k = 1:3
    paths(:, k, k + 1) = ramp;
  end
  for k = 1:4
    pcs = forward_pcs(forward, paths(:, :, k));
    path_lab = iccdev.qa.pcs_to_lab(pcs, iccdev.ColorSpace.XYZ);
    steps(:, k) = iccdev.qa.delta_e_2000(path_lab(1:end-1, :), path_lab(2:end, :));
  end
  result.smoothness = struct('samples', numel(steps), 'averageStep', mean(steps(:)), ...
    'maximumStep', max(steps(:)), 'maximumCurvature', max(max(abs(diff(steps)))));
end

function pcs = forward_pcs(forward, rgb)
  % ICC.1:2022 10.12.3 stores the last input channel fastest.
  q = 1 + 12 * curves(forward.samples, rgb);
  v = zeros(size(rgb));
  for k = 1:3
    v(:, k) = interpn(forward.clut(:, :, :, k), q(:, 3), q(:, 2), q(:, 1), 'linear');
  end
  pcs = apply_matrix(v, forward.matrix);
end

function y = curves(samples, x)
  y = zeros(size(x));
  for k = 1:3
    y(:, k) = interp1(0:1023, samples(:, k), 1023 * x(:, k), 'linear');
  end
end

function y = apply_matrix(x, matrix)
  % ICC.1:2022 10.12.5 and 10.13.3 require clipping before the next curves.
  y = min(1, max(0, x * matrix(:, 1:3) + matrix(:, 4)'));
end

function data = tag(bytes, entries, sig, type)
  row = entries(all(entries(:, 1:4) == double(sig), 2), :);
  require(size(row, 1) == 1, sig);
  offset = u32(row(5:8));
  len = u32(row(9:12));
  require(offset >= 132 + numel(entries) && mod(offset, 4) == 0 && ...
    len >= 8 && offset + len <= numel(bytes), sig);
  data = bytes(offset + (1:len));
  require(isequal(char(data(1:4)), type), sig);
end

function lut = read_lut(data, forward)
  % Stage order in the file may differ from the order of evaluation.
  require(numel(data) >= 32 && isequal(data(9:10), [3 3]), 'three-channel LUT');
  offsets = u32(data(13:32));
  if forward
    lengths = [36 48 36 20 + 6 * 13^3 3 * 2060];
  else
    lengths = [36 48 72 20 + 3 * 2^3 3 * 2060];
  end
  [starts, order] = sort(offsets);
  require(starts(1) >= 32 && all(mod(starts, 4) == 0) && ...
    all(starts + lengths(order) <= [starts(2:end) numel(data)]), 'LUT stage offsets');

  identity = repmat([double('curv') zeros(1, 8)], 1, 3);
  require(isequal(data(offsets(1) + (1:36)), identity), 'identity B curves');
  % ICC.1:2022 10.12.5 stores e1:e9 row by row, then offsets e10:e12.
  % Column-major reshape gives [M.' offset] for the row samples in apply_matrix.
  lut.matrix = reshape(fixed(data(offsets(2) + (1:48))), 3, 4);
  grid = data(offsets(4) + (1:20));
  values = data(offsets(4) + (21:lengths(4)));
  if forward
    require(isequal(data(offsets(3) + (1:36)), identity), 'identity M curves');
    require(isequal(grid([1:3 17]), [13 13 13 2]), '16-bit forward CLUT');
    nodes = (256 * values(1:2:end) + values(2:2:end)) / 65535;
    lut.clut = permute(reshape(nodes, 3, 13, 13, 13), [2 3 4 1]);
  else
    require(isequal(grid([1:3 17]), [2 2 2 1]) && ...
      isequal(reshape(values, 3, [])', 255 * double(dec2bin(0:7, 3) - '0')), ...
      'identity reverse CLUT');
    lut.params = zeros(3);
    for k = 1:3
      m = data(offsets(3) + (k - 1) * 24 + (1:24));
      require(isequal(char(m(1:4)), 'para') && isequal(m(9:10), [0 1]), ...
        'type 1 M curves');
      lut.params(:, k) = fixed(m(13:24))';
    end
    require(all(lut.params(1, :) > 0 & lut.params(2, :) > 0), 'positive exponent and scale');
  end
  lut.samples = zeros(1024, 3);
  for k = 1:3
    a = data(offsets(5) + (k - 1) * 2060 + (1:2060));
    require(isequal(char(a(1:4)), 'curv') && u32(a(9:12)) == 1024, ...
      '1024-entry A curves');
    lut.samples(:, k) = (256 * a(13:2:end) + a(14:2:end))' / 65535;
  end
end

function x = u32(bytes)
  x = [2^24 2^16 256 1] * reshape(bytes, 4, []);
end

function x = fixed(bytes)
  x = u32(bytes);
  x = (x - 2^32 * (x >= 2^31)) / 65536;
end

function require(condition, expected)
  if ~condition
    error('iccdev:unsupportedHdrCarrier', ...
      'Expected the issue 3217 ICC profile with %s.', expected);
  end
end
