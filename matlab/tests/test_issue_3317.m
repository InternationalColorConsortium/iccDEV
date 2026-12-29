function test_issue_3317(build_dir)
%TEST_ISSUE_3317 Compare MATLAB PRMG statistics with native iccRoundTrip.
%   With the native MEX built, run test_issue_3317(getenv('ICCDEV_BUILD_DIR')).
%
% Copyright (c) International Color Consortium.
% BSD 3-Clause License. See LICENSE.md for details.

  root = fileparts(fileparts(fileparts(mfilename('fullpath'))));
  testing = fullfile(root, 'Testing');
  profile = fullfile(testing, 'Issues', '987', 'Coated_Fogra39L_VIGC_300.icc');
  report = invoke_native_cli(build_dir, 'iccRoundTrip', {profile, '1', '0'}, 0);

  % Use the MEX only for the profile transforms. Select the PRMG samples
  % independently and compute CIE 1976 Delta E in MATLAB.
  lab = iccdev.ColorSpace.Lab;
  transform = iccdev.IccCmm(lab, lab, false);
  cleanup = onCleanup(@() transform.close());
  options = {'intent', 1, 'interp', 0, 'luttype', 9, 'used2b', false};
  assert(transform.attach(profile, options{:}) == 0);
  assert(transform.attach(profile, options{:}) == 0);
  transform.begin();

  pcs = prmg_samples();
  total = size(pcs, 1);
  thresholds = [1 2 3 5 10];
  delta = delta_e(pcs, transform.apply(pcs));
  counts = sum(delta <= thresholds, 1);
  percent = round(100 * counts / total, 1);
  % These are fixture-specific regression values, not ICC acceptance limits.
  assert(total == 198318, 'Table 9 grid selected %d samples.', total);
  assert(isequal(counts, [71014 79461 85652 97553 125876]), ...
    'FOGRA39 PRMG counts changed: %s', mat2str(counts));
  rows = regexp(report, 'DE <=\s*([\d.]+)\s*\(\s*(\d+)\):\s*([\d.]+)%', 'tokens');
  totals = regexp(report, 'Total\s*\(\s*(\d+)\)', 'tokens');
  assert(isscalar(totals) && str2double(totals{1}{1}) == total, ...
    'iccRoundTrip PRMG total differs from MATLAB (%d).\n%s', total, report);
  assert(numel(rows) == numel(thresholds) && ...
    isequal(str2double(vertcat(rows{:})), [thresholds; counts; percent].'), ...
    'iccRoundTrip PRMG thresholds, counts or percentages differ.\n%s', report);
  fprintf('PRMG samples %d, counts %s, percentages %s\n', ...
    total, mat2str(counts), mat2str(percent));

  % The two overall means use a separate device grid. This fixture has
  % 25 A2B1 nodes per axis and iccRoundTrip adds two samples per axis.
  forward = iccdev.IccCmm(iccdev.ColorSpace.CMYK, lab, true);
  close_forward = onCleanup(@() forward.close());
  assert(forward.attach(profile, options{:}) == 0);
  forward.begin();
  initial = forward.apply(iccdev.qa.bounded_grid(4, 27));
  first = transform.apply(initial);
  second = transform.apply(first);
  means = [mean(delta_e(initial, first)), mean(delta_e(first, second))];
  printed = regexp(report, 'Mean DeltaE:\s*([\d.]+)', 'tokens');
  assert(numel(printed) == 2 && isequal(round(means, 2), [0.38 0.32]) && ...
    isequal(str2double([printed{:}]), round(means, 2)), ...
    'FOGRA39 means %s disagree with the reference or CLI.\n%s', mat2str(means), report);
  fprintf('FOGRA39 mean Delta E %.8f and %.8f\n', means);
  clear close_forward cleanup;
end

function d = delta_e(a, b)
  lab = iccdev.ColorSpace.Lab;
  difference = iccdev.qa.pcs_to_lab(a, lab) - iccdev.qa.pcs_to_lab(b, lab);
  d = sqrt(sum(difference.^2, 2));
  assert(all(isfinite(d)), 'Non-finite FOGRA39 Delta E.');
end

function pcs = prmg_samples()
  % ICC.1:2022 section 6.3.3.3, Table 9. Rows are hue 0:10:350.
  % Both zero-chroma endpoints are explicit, including L* = 100.
  lightness = [3.1373 5:5:100];
  boundary = [
      0  11  26  39  52  64  74  83  91  92  91  87  82  75  67  57  47  37  25  13   0
      0  10  24  38  50  62  73  82  90  92  91  87  82  75  67  58  48  37  26  13   0
      0  10  23  37  50  62  73  84  93  94  94  90  85  78  70  60  50  39  27  14   0
      0   9  22  35  48  61  74  86  98 100 101  96  90  83  75  65  54  42  30  15   0
      0   8  21  34  47  60  73  83  93  97 101  99  97  90  83  73  61  47  34  17   0
      0   8  20  32  43  55  66  77  88  95  99 101 100  98  92  85  72  56  40  20   0
      0   7  17  27  37  47  57  67  76  84  91  96 100 102 103  98  90  72  51  26   0
      0   6  16  25  34  43  52  60  68  76  83  90  96 100 104 107 109 100  74  37   0
      0   6  15  23  32  40  48  57  64  71  78  85  91  97 103 107 110 113 110  70   0
      0   6  14  22  30  39  47  55  62  68  75  82  88  95 101 106 112 117 120 123   0
      0   6  14  22  30  38  46  54  61  68  74  81  88  94 100 106 109 112 112  92   0
      0   6  14  22  31  39  47  55  63  69  76  83  89  96 100 103 106 107 102  75   0
      0   6  15  24  32  41  49  58  66  73  80  87  93  98 101 102  99  91  73  50   0
      0   6  16  25  35  44  54  63  72  80  87  93  97 101  99  94  86  73  56  34   0
      0   7  18  28  38  48  57  67  77  86  95  98 101  97  93  85  75  61  44  26   0
      0   7  19  30  40  51  62  72  83  92  97  99  96  91  85  76  66  52  37  22   0
      0   7  20  32  44  56  68  80  92  96  99  97  92  87  79  70  59  46  33  19   0
      0   8  20  32  43  53  64  75  85  91  96  93  89  82  75  65  55  42  30  17   0
      0   8  20  31  41  52  62  72  81  87  92  90  86  79  71  61  52  40  28  15   0
      0   8  20  30  40  50  60  68  76  82  87  85  82  76  69  60  50  39  27  14   0
      0   8  20  30  38  47  56  63  70  76  82  81  77  72  66  58  49  38  27  14   0
      0   8  20  29  37  46  53  60  66  73  79  80  75  70  64  57  49  38  27  14   0
      0   8  20  29  37  45  52  59  65  71  76  75  72  68  63  56  48  38  27  14   0
      0   9  20  29  38  46  53  59  65  70  75  73  71  66  61  54  46  36  26  13   0
      0  10  22  31  40  48  55  61  67  71  74  70  66  61  56  49  41  32  23  12   0
      0  11  24  34  43  51  59  65  70  73  71  68  63  58  52  45  38  30  21  11   0
      0  14  27  38  48  57  64  69  73  73  70  66  61  56  50  43  35  28  20  10   0
      0  17  32  45  55  65  70  75  75  73  70  66  61  55  49  42  34  27  19  10   0
      0  21  42  55  68  75  81  80  79  76  72  67  61  55  49  41  34  26  18   9   0
      0  26  52  68  83  86  89  87  84  80  75  69  63  57  50  42  35  27  18  10   0
      0  25  69  82  95  94  93  91  88  85  79  73  66  59  52  44  36  28  19  10   0
      0  21  51  74  91  97 100  98  95  90  84  77  70  63  55  47  39  30  20  10   0
      0  18  41  62  79  91 102 101  98  95  89  83  76  68  60  51  42  32  22  11   0
      0  16  35  53  71  82  91 100 104 102  98  91  84  76  67  57  47  36  24  12   0
      0  14  31  46  61  73  83  92 101 103  99  95  89  80  71  61  50  38  26  13   0
      0  12  28  42  55  68  77  86  94  96  93  90  85  77  68  58  48  37  25  13   0
  ];
  % #3318. The float grid stops just short of L* 100. Check the reference
  % at the exact endpoints and midway through the final interval at hue 0.
  anchors = interp1(lightness, boundary(1,:), [3.1373 95 97.5 100], 'linear');
  assert(isequal(anchors, [0 13 6.5 0]), 'Incorrect Table 9 chroma endpoints.');
  boundary(end+1,:) = boundary(1,:);  % 360 degrees wraps to 0.
  % Repeated binary32 additions reproduce the CLI sampling positions.
  grid = zeros(101, 1, 'single');
  for k = 2:numel(grid)
    grid(k) = grid(k-1) + single(0.01);
  end
  [u, v] = ndgrid(grid, grid);
  a = double(255 * u(:) - 128);
  b = double(255 * v(:) - 128);
  hue = mod(atan2d(b, a), 360);
  by_hue = interp1(0:10:360, boundary, hue, 'linear');
  limit = interp1(lightness, by_hue.', double(100 * grid), 'linear', -1).';
  [ab, l] = find(hypot(a, b) <= limit);
  pcs = [grid(l), u(ab), v(ab)];
end
