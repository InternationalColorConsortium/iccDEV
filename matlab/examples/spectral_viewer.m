%% spectral_viewer.m - Explore the checked-in 81-band cow TIFF
%
% Optional desktop example for MATLAB R2025a+ with the Hyperspectral Imaging
% Library for Image Processing Toolbox. Open this file in desktop MATLAB and
% press Run; the script locates its repository regardless of the working dir.
%
% Copyright (c) International Color Consortium.
% BSD 3-Clause License. See LICENSE.md for details.

thisDir = fileparts(mfilename('fullpath'));
repoRoot = fileparts(fileparts(thisDir));
imagePath = fullfile(repoRoot, 'Testing', 'hybrid', 'Data', ...
  'smCows380_5_780.tif');
assert(exist(imagePath, 'file') == 2, 'iccdev:spectralImageMissing', ...
  'The checked-in spectral cow TIFF is missing: %s', imagePath);
assert(exist('imhypercube', 'file') ~= 0 && ...
  exist('hyperspectralViewer', 'file') ~= 0, ...
  'iccdev:spectralViewerUnavailable', ...
  ['Install the Hyperspectral Imaging Library for Image Processing Toolbox ' ...
   'and use MATLAB R2025a or later.']);

sourcePixels = imread(imagePath);
assert(isequal(size(sourcePixels), [420 600 81]) && ...
  isa(sourcePixels, 'uint16'), 'iccdev:spectralImageShape', ...
  'Expected a 420-by-600-by-81 uint16 spectral TIFF.');

% These labels are supplied to MATLAB; the TIFF import does not infer them.
wavelengths = (380:5:780)';
assert(numel(wavelengths) == size(sourcePixels, 3), ...
  'iccdev:spectralBandWavelengthMismatch', ...
  'Provide one wavelength label for each TIFF sample band.');
hcube = imhypercube(imagePath, wavelengths);
assert(isequal(hcube.Wavelength(:), wavelengths), ...
  'iccdev:spectralWavelengths', ...
  'The supplied 380:5:780 wavelength labels were not retained.');
assert(isequal(gather(hcube), sourcePixels), ...
  'iccdev:spectralPixels', ...
  'The hypercube pixels differ from the source TIFF pixels.');

fprintf('Verified 420-by-600-by-81 uint16 TIFF pixels in MATLAB.\n');
fprintf('Wavelength labels 380:5:780 nm were supplied explicitly.\n');
fprintf('The source image has a MetaCow attribution strip baked into its pixels.\n');
fprintf('Viewer false color is a band preview, not an ICC color transform.\n');

if usejava('desktop')
  hyperspectralViewer(hcube);
else
  fprintf('Desktop viewer skipped in batch mode; run this script in desktop MATLAB to open it.\n');
end
