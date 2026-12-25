/*
 * Copyright (c) International Color Consortium.
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 *
 *     1. Redistributions of source code must retain the above copyright notice,
 *        this list of conditions and the following disclaimer.
 *
 *     2. Redistributions in binary form must reproduce the above copyright
 *        notice, this list of conditions and the following disclaimer in the
 *        documentation and/or other materials provided with the distribution.
 *
 *     3. Neither the name of International Color Consortium (ICC) nor the names of
 *        its contributors may be used to endorse or promote products derived from
 *        this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND
 * ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
 * WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER OR CONTRIBUTORS BE LIABLE FOR
 * ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
 * (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
 * LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON
 * ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
 * SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "IccSpecSepSplit.h"
#include "IccSpecSepStaging.h"
#include "IccFileUtil.h"
#include "IccTiffTelemetry.h"
#include "TiffImg.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#ifdef USEICCDEVNAMESPACE
using iccDEV::CTiffImg;
#endif

static void setSplitStage(CIccTiffTelemetry *telemetry, const char *stage)
{
#ifdef ICCDEV_TELEMETRY
  if (telemetry && telemetry->Active())
    telemetry->SetStage(stage);
#else
  (void)telemetry;
  (void)stage;
#endif
}

static int splitFailure(CIccTiffTelemetry *telemetry, const char *reason,
                        const char *stage, unsigned int inputIfd,
                        unsigned int bands, uint64_t completedRows,
                        uint64_t totalRows)
{
  setSplitStage(telemetry, stage);
#ifdef ICCDEV_TELEMETRY
  if (telemetry && telemetry->Active()) {
    const std::string fields =
      "\"status\":\"tool_failure\",\"reason\":" + CIccTiffTelemetry::JsonString(reason) +
      ",\"stage\":" + CIccTiffTelemetry::JsonString(stage) +
      ",\"input_ifd\":" + std::to_string(inputIfd) +
      ",\"bands\":" + (bands ? std::to_string(bands) : "null") +
      ",\"completed_rows\":" + std::to_string(completedRows) +
      ",\"total_rows\":" + (totalRows ? std::to_string(totalRows) : "null");
    telemetry->Emit("run_failed", fields);
  }
#else
  (void)reason;
  (void)inputIfd;
  (void)bands;
  (void)completedRows;
  (void)totalRows;
#endif
  return EXIT_FAILURE;
}

static bool hasValidRgbExtraSamples(CTiffImg &image)
{
  const unsigned int samples = image.GetSamples();
  if (samples < 3)
    return false;

  const unsigned int extras = samples - 3;
  if (!extras)
    return !image.HasStoredExtraSamples();

  // libtiff may repair an inconsistent ExtraSamples count in memory. Check the
  // selected IFD's stored count and values before creating any band writers.
  if (!image.HasStoredExtraSamples() || !image.HasStoredExtraSamplesCount() ||
      image.GetStoredExtraSamplesCount() != extras ||
      !image.HasStoredExtraSamplesValues())
    return false;

  const auto &values = image.GetStoredExtraSamplesValues();
  if (values.size() != extras)
    return false;

  unsigned int alphaCount = 0;
  for (const auto value : values) {
    if (value == EXTRASAMPLE_ASSOCALPHA || value == EXTRASAMPLE_UNASSALPHA) {
      if (++alphaCount > 1)
        return false;
    }
    else if (value != EXTRASAMPLE_UNSPECIFIED)
      return false;
  }
  return true;
}

static bool hasSupportedSplitSamples(CTiffImg &image)
{
  const unsigned int bits = image.GetBitsPerSample();
  switch (image.GetSampleFormat()) {
  case SAMPLEFORMAT_UINT:
  case SAMPLEFORMAT_INT:
    return bits == 8 || bits == 16 || bits == 32 || bits == 64;
  case SAMPLEFORMAT_IEEEFP:
    return bits == 16 || bits == 32 || bits == 64;
  default:
    return false;
  }
}

static bool hasSupportedSplitLayout(CTiffImg &image)
{
  const unsigned int photometric = image.GetTiffPhotometric();
  const bool supportedPhotometric =
    photometric == PHOTOMETRIC_MINISBLACK ||
    (photometric == PHOTOMETRIC_RGB && hasValidRgbExtraSamples(image));
  return supportedPhotometric &&
         hasSupportedSplitSamples(image) &&
         image.GetOrientation() >= ORIENTATION_TOPLEFT &&
         image.GetOrientation() <= ORIENTATION_LEFTBOT &&
         image.GetImageDepth() != 0 &&
         (image.GetImageDepth() == 1 || image.IsTiled());
}

static void reportUnsupportedSplitLayout(CTiffImg &image, unsigned int inputIfd,
                                         const char *input)
{
  const std::string storedCount = image.HasStoredExtraSamplesCount()
                                    ? std::to_string(image.GetStoredExtraSamplesCount())
                                    : "unavailable";
  fprintf(stderr, "Main IFD %u requires byte-aligned integer or IEEE-float MinIsBlack samples "
          "or RGB with R/G/B plus one valid ExtraSamples value per trailing sample "
          "(at most one alpha); volumes must be tiled; got PhotometricInterpretation=%u, SamplesPerPixel=%u, "
          "ExtraSamplesTag=%s, StoredExtraSamplesCount=%s, ExtraSamplesValuesKnown=%s, "
          "SampleFormat=%u, BitsPerSample=%u, Orientation=%u, ImageDepth=%u, Tiled=%s, input=%s\n",
          inputIfd, static_cast<unsigned int>(image.GetTiffPhotometric()),
          image.GetSamples(), image.HasStoredExtraSamples() ? "yes" : "no",
          storedCount.c_str(), image.HasStoredExtraSamplesValues() ? "yes" : "no",
          image.GetSampleFormat(), image.GetBitsPerSample(), image.GetOrientation(),
          image.GetImageDepth(), image.IsTiled() ? "yes" : "no",
          icSanitizeConsoleText(input).c_str());
}

int splitTiffBands(const char *input, const char *outputDirectory,
                   unsigned int inputIfd, CIccTiffTelemetry *telemetry,
                   unsigned int knownIfdCount,
                   CSpecSepBandDirectory *stagedDirectory)
{
  setSplitStage(telemetry, "validate_environment");
  unsigned int bufferLimit;
  if (!CTiffImg::GetDefaultDecodeBufferLimit(bufferLimit)) {
    fputs("Invalid ICCDEV_TIFF_MAX_DECODE_MIB value\n", stderr);
    return splitFailure(telemetry, "invalid_decode_limit", "validate_environment",
                        inputIfd, 0, 0, 0);
  }

  setSplitStage(telemetry, "open_input");
  CTiffImg source;
  if (!source.Open(input, false, inputIfd, bufferLimit, true)) {
    // The shared decoder rejects these layouts before split can inspect them.
    // Probe metadata only on failure so supported inputs are opened once.
    CTiffImg metadata;
    if (metadata.Open(input, true, inputIfd, bufferLimit) &&
        !hasSupportedSplitLayout(metadata)) {
      reportUnsupportedSplitLayout(metadata, inputIfd, input);
      return splitFailure(telemetry, "unsupported_input_layout", "validate_input",
                          inputIfd, metadata.GetSamples(), 0, metadata.GetHeight());
    }
    fprintf(stderr, "Cannot open or prepare TIFF %s at main IFD %u\n",
            icSanitizeConsoleText(input).c_str(), inputIfd);
    return splitFailure(telemetry, "input_open_failed", "open_input",
                        inputIfd, 0, 0, 0);
  }
  setSplitStage(telemetry, "validate_input");
  TIFF *inputTiff = source.GetTiffHandle();
  setSplitStage(telemetry, "inventory_ifds");
  const unsigned int ifdCount = knownIfdCount ? knownIfdCount :
    ((!inputIfd && TIFFLastDirectory(inputTiff)) ? 1 : source.GetDirectoryCount());
  if (!ifdCount) {
    fprintf(stderr, "Unable to inventory the main IFDs in %s (malformed chain or more than 4096 directories)\n",
            icSanitizeConsoleText(input).c_str());
    return splitFailure(telemetry, "ifd_inventory_failed", "inventory_ifds",
                        inputIfd, 0, 0, 0);
  }

  setSplitStage(telemetry, "validate_input");
  const unsigned int bands = source.GetSamples();
  const unsigned int depth = source.GetBitsPerSample();
  const unsigned int width = source.GetWidth();
  const unsigned int height = source.GetHeight();
  const unsigned int imageDepth = source.GetImageDepth();
  const uint64_t totalRows = static_cast<uint64_t>(height) * imageDepth;
  const bool rgbChannels = source.GetTiffPhotometric() == PHOTOMETRIC_RGB;
  if (!hasSupportedSplitLayout(source)) {
    reportUnsupportedSplitLayout(source, inputIfd, input);
    return splitFailure(telemetry, "unsupported_input_layout", "validate_input",
                        inputIfd, bands, 0, totalRows);
  }
  if (!bands || bands > 256) {
    fprintf(stderr, "Main IFD %u has %u samples; split supports 1 to 256 band writers\n",
            inputIfd, bands);
    return splitFailure(telemetry, "unsupported_band_count", "validate_input",
                        inputIfd, bands, 0, totalRows);
  }

  const unsigned int sampleBytes = depth / 8;
  const uint64_t bandRowBytes = static_cast<uint64_t>(width) * sampleBytes;
  const uint64_t sourceRowBytes = bandRowBytes * bands;
  // One shared output row, a decoded input row, and per-band writer buffers.
  // Volumes use 16x16x1 output tiles; budget the full tile row. Flat bands are
  // written in the strips Create() lays out, about 8 KiB of rows each. Both
  // layouts also need 64-bit offset and byte-count arrays per strip or tile.
  const uint64_t tilesAcross = (static_cast<uint64_t>(width) + 15) / 16;
  const uint64_t tilesDown = (static_cast<uint64_t>(height) + 15) / 16;
  const uint64_t writerBase = imageDepth > 1
    ? std::max<uint64_t>(8192, tilesAcross * 16 * 16 * sampleBytes)
    : std::max<uint64_t>(8192, bandRowBytes);
  const unsigned int rowsPerStrip = imageDepth > 1
    ? 0u : CTiffImg::DefaultRowsPerStrip(width, depth, 1, height);
  const uint64_t stripCount = rowsPerStrip
    ? (static_cast<uint64_t>(height) + rowsPerStrip - 1) / rowsPerStrip : 0;
  const uint64_t tableEntriesPerSlice = imageDepth > 1 ? tilesAcross * tilesDown : stripCount;
  if (sourceRowBytes != source.GetBytesPerLine()) {
    fprintf(stderr, "Main IFD %u decoded row size does not match its sample layout "
            "(expected %llu bytes, decoder reports %u bytes)\n",
            inputIfd, static_cast<unsigned long long>(sourceRowBytes),
            source.GetBytesPerLine());
    return splitFailure(telemetry, "input_row_size_mismatch", "validate_input",
                        inputIfd, bands, 0, totalRows);
  }
  const uint64_t baseBytes = sourceRowBytes + bandRowBytes + writerBase * bands;
  if (baseBytes > bufferLimit ||
      tableEntriesPerSlice > (bufferLimit - baseBytes) /
                               (2 * sizeof(uint64_t) * bands) / imageDepth) {
    fprintf(stderr, "Main IFD %u split buffers exceed the configured %u-byte limit "
            "(%u x %u x %u, %u bands, %u bits)\n",
            inputIfd, bufferLimit, width, height, imageDepth, bands, depth);
    return splitFailure(telemetry, "split_buffer_limit_exceeded", "validate_input",
                        inputIfd, bands, 0, totalRows);
  }

#ifdef ICCDEV_TELEMETRY
  if (telemetry && telemetry->Active()) {
    const std::string geometry =
      "\"mode\":\"split\",\"width\":" + std::to_string(width) +
      ",\"height\":" + std::to_string(height) +
      ",\"image_depth\":" + std::to_string(imageDepth) +
      ",\"total_rows\":" + std::to_string(totalRows) +
      ",\"bits_per_sample\":" + std::to_string(depth) +
      ",\"sample_format\":" + std::to_string(source.GetSampleFormat()) +
      ",\"orientation\":" + std::to_string(source.GetOrientation()) +
      ",\"samples_per_pixel\":" + std::to_string(bands) +
      ",\"input_photometric\":" + std::to_string(source.GetTiffPhotometric()) +
      ",\"input_sample_kind\":\"" + (rgbChannels ? "rgb_channels" : "raw_samples") + "\"" +
      ",\"input_ifd\":" + std::to_string(inputIfd) +
      ",\"main_ifds_discovered\":" + std::to_string(ifdCount) +
      ",\"output_band_count\":" + std::to_string(bands);
    if (!telemetry->Emit("geometry_ready", geometry))
      return splitFailure(telemetry, "telemetry_write_failed", "validate_input",
                          inputIfd, bands, 0, totalRows);
  }
#endif

  // Classic TIFF stores a 32-bit offset and byte count for every strip. Reserve
  // space for the header, IFD and resolution rationals as well. Division avoids
  // overflowing the address calculation for wide, tall TIFF/BigTIFF inputs.
  const uint64_t classicOverhead = 4096u + 2 * sizeof(uint32_t) * stripCount;
  const bool bigTiff = imageDepth > 1 ||
                       classicOverhead >= UINT32_MAX ||
                       totalRows > (UINT32_MAX - classicOverhead) / bandRowBytes;

  // Open() has already normalized absent or non-positive resolutions to 96
  // and defaulted an absent unit to inches. Use those same values here.
  const float xRes = source.GetXRes();
  const float yRes = source.GetYRes();
  const unsigned int unit = source.GetResolutionUnit();

  const std::string safeOutput = icSanitizeConsoleText(outputDirectory);
  setSplitStage(telemetry, "create_bands");
  CSpecSepBandDirectory ownedDirectory;
  CSpecSepBandDirectory &directory = stagedDirectory ? *stagedDirectory : ownedDirectory;
  if (!stagedDirectory && !directory.Create(outputDirectory))
    return splitFailure(telemetry, "output_directory_create_failed", "create_bands",
                        inputIfd, bands, 0, totalRows);
  std::vector<std::unique_ptr<CTiffImg>> writers;
  writers.reserve(bands);
  for (unsigned int b = 0; b < bands; b++)
    writers.emplace_back(std::make_unique<CTiffImg>());
  for (unsigned int b = 0; b < bands; b++) {
    std::string path;
    TIFF *staged = directory.OpenBand(b + 1, bigTiff, path);
    if (!staged || !writers[b]->Create(path.c_str(), width, height, depth,
                                     PHOTO_MINISBLACK, 1, 0, xRes, yRes, false,
                                     false, unit, imageDepth > 1 ? 16u : 0u,
                                     imageDepth > 1 ? 16u : 0u, bigTiff, 0, staged,
                                     nullptr, source.GetSampleFormat(),
                                     source.GetOrientation(), imageDepth)) {
      fprintf(stderr, "Unable to create band_%u for main IFD %u\n", b + 1, inputIfd);
      return splitFailure(telemetry, "band_create_failed", "create_bands",
                          inputIfd, bands, 0, totalRows);
    }
  }

  std::vector<unsigned char> row(static_cast<size_t>(sourceRowBytes));
  std::vector<unsigned char> bandRow(static_cast<size_t>(bandRowBytes));
  const size_t pixelStride = static_cast<size_t>(sampleBytes) * bands;
#ifdef ICCDEV_TELEMETRY
  unsigned int lastProgressMilestone = 0;
#endif
  for (uint64_t line = 0; line < totalRows; line++) {
    const unsigned int y = static_cast<unsigned int>(line % height);
    const unsigned int z = static_cast<unsigned int>(line / height);
    setSplitStage(telemetry, "read_input");
    if (!source.ReadLine(row.data())) {
      fprintf(stderr, "Cannot read main IFD %u at slice %u, row %u (zero-based)\n",
              inputIfd, z, y);
      return splitFailure(telemetry, "input_read_failed", "read_input",
                          inputIfd, bands, line, totalRows);
    }
    setSplitStage(telemetry, "write_bands");
    for (unsigned int b = 0; b < bands; b++) {
      const size_t sampleOffset = static_cast<size_t>(b) * sampleBytes;
      for (size_t x = 0; x < width; x++)
        memcpy(bandRow.data() + x * sampleBytes,
               row.data() + x * pixelStride + sampleOffset, sampleBytes);
      if (!writers[b]->WriteLine(bandRow.data())) {
        fprintf(stderr, "Cannot write band_%u at slice %u, row %u (zero-based) for main IFD %u\n",
                b + 1, z, y, inputIfd);
        return splitFailure(telemetry, "band_write_failed", "write_bands",
                            inputIfd, bands, line, totalRows);
      }
    }
#ifdef ICCDEV_TELEMETRY
    if (telemetry && telemetry->Active()) {
      const uint64_t completedRows = line + 1;
      const unsigned int milestone =
        static_cast<unsigned int>(completedRows * 10 / totalRows);
      if (completedRows == 1 || milestone > lastProgressMilestone) {
        lastProgressMilestone = milestone;
        const std::string fields =
          "\"mode\":\"split\",\"phase\":\"write_bands\",\"completed_rows\":" +
          std::to_string(completedRows) +
          ",\"total_rows\":" + std::to_string(totalRows) +
          ",\"completed_slices\":" + std::to_string(completedRows / height) +
          ",\"completed_band_rows\":" +
          std::to_string(static_cast<uint64_t>(completedRows) * bands) +
          ",\"total_band_rows\":" +
          std::to_string(totalRows * bands) +
          ",\"percent_rows\":" +
          CIccTiffTelemetry::Number(100.0 * completedRows / totalRows);
        if (!telemetry->Emit("progress", fields))
          return splitFailure(telemetry, "telemetry_write_failed", "write_bands",
                              inputIfd, bands, completedRows, totalRows);
      }
    }
#endif
  }

  setSplitStage(telemetry, "finalize_bands");
  for (unsigned int b = 0; b < bands; b++) {
    if (!writers[b]->Close()) {
      fprintf(stderr, "Unable to finalize band_%u for main IFD %u\n", b + 1, inputIfd);
      return splitFailure(telemetry, "band_finalize_failed", "finalize_bands",
                          inputIfd, bands, totalRows, totalRows);
    }
  }
  setSplitStage(telemetry, "publish_output");
  if (!stagedDirectory && !directory.Publish())
    return splitFailure(telemetry, "output_publish_failed", "publish_output",
                        inputIfd, bands, totalRows, totalRows);

#ifdef ICCDEV_TELEMETRY
  if (telemetry && telemetry->Active()) {
    telemetry->SetStage("emit_completion");
    const std::string completed =
      "\"mode\":\"split\",\"width\":" + std::to_string(width) +
      ",\"height\":" + std::to_string(height) +
      ",\"image_depth\":" + std::to_string(imageDepth) +
      ",\"bits_per_sample\":" + std::to_string(depth) +
      ",\"sample_format\":" + std::to_string(source.GetSampleFormat()) +
      ",\"orientation\":" + std::to_string(source.GetOrientation()) +
      ",\"bands\":" + std::to_string(bands) +
      ",\"input_photometric\":" + std::to_string(source.GetTiffPhotometric()) +
      ",\"input_sample_kind\":\"" + (rgbChannels ? "rgb_channels" : "raw_samples") + "\"" +
      ",\"input_ifd\":" + std::to_string(inputIfd) +
      ",\"main_ifds_discovered\":" + std::to_string(ifdCount) +
      ",\"completed_rows\":" + std::to_string(totalRows) +
      ",\"completed_band_rows\":" +
      std::to_string(totalRows * bands);
    if (!telemetry->Finish(completed))
      return EXIT_FAILURE;
  }
#endif

  if (stagedDirectory)
    return EXIT_SUCCESS;

  const std::string dimensions = std::to_string(width) + " x " +
    std::to_string(height) + (imageDepth > 1 ? " x " + std::to_string(imageDepth) : "");
  if (rgbChannels)
    printf("Split main IFD %u (%u main IFD%s) into %u grayscale RGB sample planes "
           "(R, G, B%s), %s, %u bits per sample: %s\n",
           inputIfd, ifdCount, ifdCount == 1 ? "" : "s", bands,
           bands > 3 ? ", then ExtraSamples in stored order" : "",
           dimensions.c_str(), depth, safeOutput.c_str());
  else
    printf("Split main IFD %u (%u main IFD%s) into %u grayscale band%s, %s, %u bits per sample: %s\n",
           inputIfd, ifdCount, ifdCount == 1 ? "" : "s", bands, bands == 1 ? "" : "s",
           dimensions.c_str(), depth, safeOutput.c_str());
  return EXIT_SUCCESS;
}
