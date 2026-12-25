function test_destination_bpc()
%TEST_DESTINATION_BPC Check the near-linear destination black fit (#3257).
%
% Copyright (c) International Color Consortium.
% BSD 3-Clause License. See LICENSE.md for details.

  root = fileparts(fileparts(fileparts(mfilename('fullpath'))));
  src = fullfile(root, 'Testing', 'sRGB_v4_ICC_preference.icc');
  % This checked-in profile is byte-identical to the v2CmykLut16 XML build.
  dst = fullfile(root, '.github', 'ci', 'test-data', ...
    'issue-3144-specsep-cmyk', 'profile.icc');
  options = {'intent', iccdev.RenderingIntent.RelativeColorimetric, ...
    'interp', iccdev.Interpolation.Tetrahedral, 'useBPC', true};
  cmm = iccdev.IccCmm();
  cleanup = onCleanup(@() cmm.close()); %#ok<NASGU>
  assert(cmm.attach(src, options{:}) == 0, 'Cannot attach %s.', src);
  assert(cmm.attach(dst, options{:}) == 0, 'Cannot attach %s.', dst);
  cmm.begin();

  % Testing/JsonCli/cli-float.txt, iccApplyNamedCmm 3:10 1, intents 41/41.
  % The fitted intercept is zero. The old root shifted red's Y by 8.76e-6.
  rgb = [0.5 0.5 0.5; 1 0 0; 0 0 1];
  expected = [
    0.4999917150 0.5000205636 0.5000225902 0.4681874514
    0.1843163371 0.7610745430 0.7730560303 0.4592154324
    0.3644986451 0.8134292364 0.0623842478 0.7054979801
  ];
  actual = cmm.apply(rgb);
  assert(isequal(size(actual), size(expected)) && all(isfinite(actual(:))), ...
    'Expected three finite CMYK rows.');
  max_error = max(abs(actual(:) - expected(:)));
  assert(max_error <= 1e-6, 'Destination BPC max error %.9g exceeds 1e-6.', max_error);
  fprintf('Destination BPC (#3257) passed, max CMYK error %.9g.\n', max_error);
end
