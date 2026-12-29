function test_profile_fields(build_dir)
%TEST_PROFILE_FIELDS Compare ICC binary fields, native validation and the MEX.
%
% Copyright (c) International Color Consortium.
% BSD 3-Clause License. See LICENSE.md for details.

  root = fileparts(fileparts(fileparts(mfilename('fullpath'))));
  source = fileread(fullfile(root, 'Testing', 'Format', 'format-feature-coverage.xml'));
  work = tempname();
  mkdir(work);
  cleanup = onCleanup(@() rmdir(work, 's'));
  xml = fullfile(work, 'display.xml');
  icc = fullfile(work, 'display.icc');

  % ICC.1:2022 7.2.15 Table 23 and ICC.2:2023 7.2.17 Table 20.
  % Read the actual big-endian words independently of the MEX decoder.
  names = {'Perceptual', 'Media-relative colorimetric', 'Saturation', ...
           'ICC-absolute colorimetric'};
  d50 = [0.9642 1.0000 0.8249];
  nominal = round(d50 * 2^16);
  assert(isequal(nominal, [63190 65536 54061]));
  for intent = 0:3
    text = strrep(source, names{4}, names{intent + 1});
    write_utf8(xml, text);
    invoke(build_dir, 'iccFromXml', {xml, icc}, 0);
    [words, white] = read_display(icc);
    assert(isequal(words, [intent nominal]), 'Incorrect intent or PCS illuminant.');
    profile = iccdev.IccProfile(icc);
    h = profile.header();
    profile.close();
    assert(h.renderingIntent == intent);
    assert(isequal([h.illuminantX h.illuminantY h.illuminantZ], nominal / 2^16));
    report = invoke(build_dir, 'iccDumpProfile', {'-v', '1', icc}, 0);
    assert(contains(report, 'Profile is valid for version 4.40'), '%s', report);
  end

  % ICC.1:2022 4.6, 7.2.16 and 9.2.36. Test both ends of each
  % four-decimal interval and the adjacent failing 15.16 encodings.
  % This changes the display wtpt, leaving the header illuminant alone.
  lo = ceil((d50 - 0.00005) * 2^16);
  hi = floor((d50 + 0.00005) * 2^16);
  assert(isequal(lo, [63187 65533 54058]) && isequal(hi, [63193 65539 54063]));
  assert(prod(hi - lo + 1) == 294);
  for channel = 1:3
    for value = [lo(channel)-1 lo(channel) hi(channel) hi(channel)+1]
      xyz = nominal;
      xyz(channel) = value;
      write_words(icc, white, xyz);
      valid = all(round(xyz / 2^16, 4) == d50);
      report = invoke(build_dir, 'iccDumpProfile', {'-v', '1', icc}, double(~valid));
      assert(contains(report, 'Expected one D50 XYZ value') == ~valid, '%s', report);
    end
  end
  write_words(icc, white, nominal);

  % ICC.1:2022 7.2.11 and ICC.2:2023 7.2.13. Bit 15 is reserved,
  % bits 16 and 31 are outside the ICC half of the field.
  for bit = [15 16 31]
    write_words(icc, 44, 2^bit);
    report = invoke(build_dir, 'iccDumpProfile', {'-v', '1', icc}, double(bit == 15));
    assert(contains(report, 'Vendor-specific profile flags (bits 16-31)') == ...
      (bit >= 16), '%s', report);
    assert(contains(report, 'Reserved profile flags (bits 2-15)') == ...
      (bit == 15), '%s', report);
  end
  write_words(icc, 44, 0);

  % Include a legal low word with a nonzero high word and the high bit set.
  for intent = [4 65537 2^31 2^32-1]
    write_words(icc, 64, intent);
    report = invoke(build_dir, 'iccDumpProfile', {'-v', '1', icc}, -1);
    diagnostic = sprintf('Unknown Intent ''%.0f'': Unknown rendering intent!', intent);
    assert(contains(report, diagnostic), '%s', report);
  end
  fprintf('ICC header, rendering intents and display white point checks passed.\n');
end

function write_utf8(path, text)
  bytes = unicode2native(text, 'UTF-8');
  f = fopen(path, 'wb');
  assert(f >= 0, 'Unable to create XML fixture: %s', path);
  cleanup = onCleanup(@() fclose(f));
  assert(fwrite(f, bytes, 'uint8') == numel(bytes), ...
    'Unable to write complete XML fixture: %s', path);
  clear cleanup;
end

function [words, white] = read_display(path)
  f = fopen(path, 'rb', 'ieee-be');
  cleanup = onCleanup(@() fclose(f));
  assert(fseek(f, 64, 'bof') == 0);
  words = [fread(f, 1, 'uint32') fread(f, 3, 'int32')'];
  % ICC.1:2022 7.3. Resolve wtpt by signature, never by fixture offset.
  assert(fseek(f, 128, 'bof') == 0);
  count = fread(f, 1, 'uint32');
  tags = fread(f, [3 count], 'uint32');
  entry = tags(:, tags(1,:) == hex2dec('77747074'));
  assert(size(entry, 2) == 1 && entry(3) == 20);
  assert(fseek(f, entry(2), 'bof') == 0);
  assert(strcmp(fread(f, 4, '*char')', 'XYZ '));
  white = entry(2) + 8;
  assert(fseek(f, white, 'bof') == 0);
  assert(isequal(fread(f, 3, 'int32')', words(2:4)));
end

function write_words(path, offset, values)
  f = fopen(path, 'r+', 'ieee-be');
  cleanup = onCleanup(@() fclose(f));
  % Clear the optional ID after changing the original profile (7.2.18).
  assert(fseek(f, 84, 'bof') == 0);
  assert(fwrite(f, zeros(1, 16), 'uint8') == 16);
  assert(fseek(f, offset, 'bof') == 0);
  assert(fwrite(f, values, 'uint32') == numel(values));
end

function output = invoke(build_dir, name, args, expected)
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
  reader.useDelimiter('\A');
  output = '';
  if reader.hasNext()
    output = char(reader.next());
  end
  reader.close();
  status = process.waitFor();
  if isunix() && expected == -1
    expected = 255;
  end
  assert(status == expected, '%s returned %d, expected %d.\n%s', name, status, expected, output);
end
