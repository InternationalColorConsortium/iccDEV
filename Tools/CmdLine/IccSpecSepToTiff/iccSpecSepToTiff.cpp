/*
    File:       iccSpecSepToTiff.cpp

    Contains:   Console app to assemble spectral TIFF bands or split a
                multi-sample TIFF into individual grayscale band files.

    Version:    V1

    Copyright:  (c) see below
*/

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
////////////////////////////////////////////////////////////////////// 
// HISTORY:
//
// -Initial implementation by Max Derhak 12-7-2013
//
//////////////////////////////////////////////////////////////////////


#include <cstdlib>
#include <cerrno>
#include <climits>
#include <cstdint>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <algorithm>
#include <exception>
#include <filesystem>
#include <iostream>
#include <vector>
#include <memory>
#include <limits>
#include <new>
#include <string>
#include <system_error>
#if !defined(_WIN32)
#include <fcntl.h>
#include <unistd.h>
#endif
#include "IccSpecSepStaging.h"
#include "IccCmm.h"
#include "IccUtil.h"
#include "IccDefs.h"
#include "IccApplyBPC.h"
#include "TiffImg.h"
#include "IccCmdLineUtil.h"
#include "IccSameFile.h"
#include "IccProfLibVer.h"
#include "IccTiffTelemetry.h"
#include "IccSpecSepSplit.h"

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#ifdef max
#undef max
#endif
#ifdef min
#undef min
#endif
#endif

//===================================================

static void PrintVersion(FILE *stream)
{
  fprintf(stream, "iccSpecSepToTiff built with IccProfLib version " ICCPROFLIBVER "\n");
  fputs("Copyright (c) 2003-2026 International Color Consortium.\n", stream);
  icPrintTiffRuntimeNotice(stream);
}

static void Usage(FILE *stream, const char *name)
{
  // remove path before command name
  const char *strippedName = strrchr( name, '/' );      // Unix/MacOS
  if (strippedName == NULL) {
    strippedName = strrchr( name, '\\' );    // Windows
    if (strippedName == NULL)
      strippedName = name;
  }
  else
    ++strippedName;

  // argv[0] is attacker-controlled in the same way every other argument is, so it
  // gets the same escaping the sibling TIFF tool applies before echoing a name.
  std::string safeName = icSanitizeConsoleText(strippedName);

  PrintVersion(stream);
  fputc('\n', stream);
  fprintf(stream, "Usage:\n");
  fprintf(stream, "  %s {--ifd N} {--tiles WIDTH HEIGHT} {--bigtiff} {--photometric rgb} {--extra-sample TYPE} output compress sep infile_prefix start end incr [profile]\n", safeName.c_str());
#ifdef ICCDEV_TELEMETRY
  fprintf(stream, "  %s --split [--ifd N|--all-ifds|--ifd-range FIRST:LAST] [--telemetry=off|human|jsonl] [--telemetry-file FILE] input new_directory\n",
          safeName.c_str());
#else
  fprintf(stream, "  %s --split [--ifd N|--all-ifds|--ifd-range FIRST:LAST] input new_directory\n", safeName.c_str());
#endif
  fprintf(stream, "  %s -h | --help\n", safeName.c_str());
  fprintf(stream, "  %s --version\n\n", safeName.c_str());
  fprintf(stream, "  Run --split --help for band extraction. Assembly options may appear before or after positional arguments.\n");
  fprintf(stream, "  Use -- to treat later tokens as literal positional paths.\n");
  fprintf(stream, "Combine single-channel spectral TIFF files into one multi-sample TIFF.\n\n");

  fprintf(stream, "Arguments:\n");
  fprintf(stream, "  output         TIFF file to create\n");                                     // argv[1]
  fprintf(stream, "  compress       0 for no compression, 1 for LZW\n");                         // argv[2]
  fprintf(stream, "  sep            0 for interleaved samples, 1 for separate planes\n");        // argv[3]
  fprintf(stream, "  infile_prefix  Literal prefix; the channel number is appended\n");          // argv[4]
  fprintf(stream, "  start          First channel number\n");                                    // argv[5]
  fprintf(stream, "  end            Last channel number, inclusive\n");                          // argv[6]
  fprintf(stream, "  incr           Nonzero channel increment\n");                               // argv[7]
  fprintf(stream, "  profile        Optional ICC profile to validate and embed\n\n");            // argv[8]

  fprintf(stream, "Rules:\n");
  fprintf(stream, "  compress and sep accept only 0 or 1.\n");
  fprintf(stream, "  start, end, and incr accept plain decimal integers.\n");
  fprintf(stream, "  The range must land exactly on end and may descend with a negative incr.\n");
  fprintf(stream, "  infile_prefix is not a printf format string.\n");
  fprintf(stream, "  Every assembly input must be a matching single-channel grayscale TIFF.\n");
  fprintf(stream, "  Inputs may be stripped or tiled; explicit RGB accepts unsigned/signed 8/16/32/64-bit and IEEE-float 16/32/64-bit samples.\n");
  fprintf(stream, "  Explicit RGB preserves Orientation and tiled ImageDepth in stored raster order.\n");
  fprintf(stream, "  --tiles dimensions must be positive multiples of 16; volume output defaults to 16x16 tiles.\n");
  fprintf(stream, "  --bigtiff selects BigTIFF output; volume output uses BigTIFF automatically.\n");
  fprintf(stream, "  --photometric rgb writes raw R/G/B samples as RGB without requiring a profile.\n");
  fprintf(stream, "  --extra-sample TYPE describes each trailing RGB plane: unspecified, associated-alpha, or unassociated-alpha.\n");
  fprintf(stream, "  Explicit RGB requires three MinIsBlack color inputs plus one MinIsBlack input per extra sample.\n");
  fprintf(stream, "  Associated alpha requires already-premultiplied RGB values; no conversion is performed.\n");
  fprintf(stream, "  --ifd N selects one main-chain IFD (0..4095) in every input; default is 0.\n");
  fprintf(stream, "  Other main IFDs and SubIFDs are not included in the output.\n");
  fprintf(stream, "  An optional profile must be conformant and match the color samples (three for explicit RGB).\n\n");

  fprintf(stream, "Limits:\n");
  fprintf(stream, "  Assembly supports up to 65535 channels in the TIFF SamplesPerPixel field.\n");
  fprintf(stream, "  ICC profile data is limited to 4294967295 bytes.\n");
  fprintf(stream, "  TIFF width and height are limited to 32-bit unsigned values.\n");
  fprintf(stream, "  LZW output supports 8, 16, or 32 bits per sample, plus 64-bit explicit RGB samples.\n");
  fprintf(stream, "  Inputs stay open concurrently; the OS open-file limit may be lower.\n\n");
#ifdef ICCDEV_TELEMETRY
  CIccTiffTelemetry::Help(stream);
#endif
}

//===================================================

static bool parseIntArg(const char *text, int &value)
{
  if (!text || !text[0])
    return false;

  const char *digits = text;
  if (*digits == '-') {
    ++digits;
    if (!*digits)
      return false;
  }

  for (const char *p = digits; *p; ++p) {
    if (*p < '0' || *p > '9')
      return false;
  }

  char *end = NULL;
  errno = 0;
  long parsed = strtol(text, &end, 10);

  if (errno || *end || parsed < INT_MIN || parsed > INT_MAX)
    return false;

  value = (int)parsed;
  return true;
}

static bool parseBoolArg(const char *text, bool &value)
{
  if (!strcmp(text, "0")) {
    value = false;
    return true;
  }

  if (!strcmp(text, "1")) {
    value = true;
    return true;
  }

  return false;
}

static bool parseIfdArg(const char *text, unsigned int &value)
{
  if (!text || !*text)
    return false;
  for (const char *p = text; *p; ++p) {
    if (*p < '0' || *p > '9')
      return false;
  }
  char *end = NULL;
  errno = 0;
  const unsigned long parsed = strtoul(text, &end, 10);
  if (errno || !end || *end || parsed > 4095)
    return false;
  value = static_cast<unsigned int>(parsed);
  return true;
}

static bool parseIfdRangeArg(const char *text, unsigned int &first, unsigned int &last)
{
  if (!text)
    return false;
  const char *colon = strchr(text, ':');
  if (!colon || colon == text || !colon[1] || strchr(colon + 1, ':'))
    return false;
  const auto parsePart = [](const char *begin, const char *end, unsigned int &value) {
    value = 0;
    if (begin == end)
      return false;
    for (const char *p = begin; p != end; ++p) {
      if (*p < '0' || *p > '9')
        return false;
      const unsigned int digit = static_cast<unsigned int>(*p - '0');
      if (value > (4095u - digit) / 10u)
        return false;
      value = value * 10u + digit;
    }
    return true;
  };
  return parsePart(text, colon, first) &&
         parsePart(colon + 1, colon + strlen(colon), last) && first <= last;
}

static bool parseExtraSampleArg(const char *text, icUInt16Number &value)
{
  if (!strcmp(text, "unspecified"))
    value = EXTRASAMPLE_UNSPECIFIED;
  else if (!strcmp(text, "associated-alpha"))
    value = EXTRASAMPLE_ASSOCALPHA;
  else if (!strcmp(text, "unassociated-alpha"))
    value = EXTRASAMPLE_UNASSALPHA;
  else
    return false;
  return true;
}

static const char *extraSampleName(icUInt16Number value)
{
  switch (value) {
  case EXTRASAMPLE_UNSPECIFIED: return "unspecified";
  case EXTRASAMPLE_ASSOCALPHA: return "associated-alpha";
  case EXTRASAMPLE_UNASSALPHA: return "unassociated-alpha";
  default: return "unknown";
  }
}

static bool supportedExplicitRgbSample(unsigned int format, unsigned int bits)
{
  switch (format) {
  case SAMPLEFORMAT_UINT:
  case SAMPLEFORMAT_INT:
    return bits == 8 || bits == 16 || bits == 32 || bits == 64;
  case SAMPLEFORMAT_IEEEFP:
    return bits == 16 || bits == 32 || bits == 64;
  default:
    return false;
  }
}

// ImageJ repeats these two private-tag warnings each time libtiff opens an
// IFD. A multi-IFD split can therefore produce thousands of identical lines.
// Scope the handler to that mode and forward every other diagnostic unchanged.
class CScopedImageJWarningAggregation {
public:
  CScopedImageJWarningAggregation()
  {
    s_tag50838 = 0;
    s_tag50839 = 0;
    s_previous = TIFFSetWarningHandler(HandleWarning);
  }

  ~CScopedImageJWarningAggregation()
  {
    TIFFSetWarningHandler(s_previous);
    if (s_tag50838 || s_tag50839)
      fprintf(stderr,
              "libtiff: suppressed %llu repeated ImageJ private-tag warnings "
              "(50838: %llu, 50839: %llu); these metadata tags were not interpreted\n",
              static_cast<unsigned long long>(s_tag50838 + s_tag50839),
              static_cast<unsigned long long>(s_tag50838),
              static_cast<unsigned long long>(s_tag50839));
    s_previous = nullptr;
  }

private:
  static void HandleWarning(const char *module, const char *format, va_list args)
  {
    char message[256];
    va_list copy;
    va_copy(copy, args);
    const int length = vsnprintf(message, sizeof(message), format, copy);
    va_end(copy);
    if (module && !strcmp(module, "TIFFReadDirectory") &&
        length >= 0 && static_cast<size_t>(length) < sizeof(message)) {
      if (!strcmp(message, "Unknown field with tag 50838 (0xc696) encountered")) {
        ++s_tag50838;
        return;
      }
      if (!strcmp(message, "Unknown field with tag 50839 (0xc697) encountered")) {
        ++s_tag50839;
        return;
      }
    }
    if (s_previous)
      s_previous(module, format, args);
  }

  static TIFFErrorHandler s_previous;
  static uint64_t s_tag50838;
  static uint64_t s_tag50839;
};

TIFFErrorHandler CScopedImageJWarningAggregation::s_previous = nullptr;
uint64_t CScopedImageJWarningAggregation::s_tag50838 = 0;
uint64_t CScopedImageJWarningAggregation::s_tag50839 = 0;

static int splitCommand(int argc, char *argv[])
{
#ifdef ICCDEV_TELEMETRY
  const char *syntax = "Usage: iccSpecSepToTiff --split [--ifd N|--all-ifds|--ifd-range FIRST:LAST] "
                       "[--telemetry=off|human|jsonl] [--telemetry-file FILE] "
                       "input new_directory\n";
#else
  const char *syntax = "Usage: iccSpecSepToTiff --split [--ifd N|--all-ifds|--ifd-range FIRST:LAST] input new_directory\n";
#endif
  if (argc == 3 && (!strcmp(argv[2], "-h") || !strcmp(argv[2], "--help"))) {
    PrintVersion(stdout);
    fputc('\n', stdout);
    fputs(syntax, stdout);
    fputs("Extract 1 to 256 byte-aligned integer or IEEE-float samples into numbered grayscale TIFFs.\n"
          "Input must be MinIsBlack or RGB with at least three samples.\n"
          "RGB band_1/2/3 hold raw R/G/B values; later bands hold declared ExtraSamples.\n"
          "RGB extras require one valid ExtraSamples value per trailing sample.\n"
          "Orientation and tiled ImageDepth are preserved without colour or alpha math.\n"
          "The destination must be new. band_1 contains the first stored sample.\n"
          "Use --ifd N for one zero-based main IFD (default 0), with band_N files.\n"
          "--all-ifds or --ifd-range FIRST:LAST writes ifd_0000/band_N children.\n"
          "These options select main IFDs, not ImageJ C/Z/T axes or SubIFDs.\n"
          "Use iccTiffDump to extract the source ICC profile for reassembly.\n", stdout);
#ifdef ICCDEV_TELEMETRY
    CIccTiffTelemetry::Help(stdout);
    fputs("  Telemetry is available only when splitting one IFD.\n", stdout);
#endif
    return 0;
  }

#ifdef ICCDEV_TELEMETRY
  CIccTiffTelemetry telemetry;
#endif
  const char *paths[2] = {};
  unsigned int nPaths = 0, inputIfd = 0, rangeFirst = 0, rangeLast = 0;
  bool hasIfd = false, allIfds = false, hasRange = false, options = true;
#ifdef ICCDEV_TELEMETRY
  bool telemetryRequested = false;
#endif
  int nextArg = 2;
  // Parse split-only options before opening the source. A standalone "--"
  // lets a positional path begin with a dash without becoming an option.
  while (nextArg < argc) {
#ifdef ICCDEV_TELEMETRY
    if (options) {
      const char *telemetryToken = argv[nextArg];
      const int telemetryResult = telemetry.ParseOption(nextArg, argc, argv);
      if (telemetryResult < 0)
        return EXIT_FAILURE;
      if (telemetryResult > 0) {
        telemetryRequested = telemetryRequested || telemetry.Active() ||
                             !strcmp(telemetryToken, "--telemetry-file");
        ++nextArg;
        continue;
      }
    }
#endif
    const char *token = argv[nextArg++];
    if (options && !strcmp(token, "--")) {
      options = false;
    }
    else if (options && !strcmp(token, "--ifd")) {
      if (hasIfd || allIfds || hasRange || nextArg == argc ||
          !parseIfdArg(argv[nextArg], inputIfd)) {
        fputs("--ifd requires one index in 0..4095 and cannot be combined with other IFD selectors\n", stderr);
        return EXIT_FAILURE;
      }
      ++nextArg;
      hasIfd = true;
    }
    else if (options && !strcmp(token, "--all-ifds")) {
      if (hasIfd || allIfds || hasRange) {
        fputs("--all-ifds cannot be combined with another IFD selector\n", stderr);
        return EXIT_FAILURE;
      }
      allIfds = true;
    }
    else if (options && !strcmp(token, "--ifd-range")) {
      if (hasIfd || allIfds || hasRange || nextArg == argc ||
          !parseIfdRangeArg(argv[nextArg], rangeFirst, rangeLast)) {
        fputs("--ifd-range requires FIRST:LAST within 0..4095, FIRST <= LAST, and no other IFD selector\n", stderr);
        return EXIT_FAILURE;
      }
      ++nextArg;
      hasRange = true;
    }
#ifndef ICCDEV_TELEMETRY
    else if (options && icRejectTiffTelemetryOption(token)) {
      return EXIT_FAILURE;
    }
#endif
    else if (options && token[0] == '-') {
      fprintf(stderr, "Unknown --split option: %s\n", icSanitizeConsoleText(token).c_str());
      return EXIT_FAILURE;
    }
    else if (!*token || nPaths == 2) {
      PrintVersion(stderr);
      fputc('\n', stderr);
      fputs(syntax, stderr);
      return EXIT_FAILURE;
    }
    else
      paths[nPaths++] = token;
  }
  if (nPaths != 2) {
    PrintVersion(stderr);
    fputc('\n', stderr);
    fputs(syntax, stderr);
    return EXIT_FAILURE;
  }

  const bool multiIfd = allIfds || hasRange;
#ifdef ICCDEV_TELEMETRY
  if (multiIfd && telemetryRequested) {
    fputs("Telemetry is not supported with --all-ifds or --ifd-range\n", stderr);
    return EXIT_FAILURE;
  }
#endif

  // Start telemetry only after both paths are known, so its protection covers
  // the input and destination before splitTiffBands creates any band files.
  try {
    if (multiIfd) {
      CScopedImageJWarningAggregation imageJWarnings;
      unsigned int bufferLimit = 0;
      if (!CTiffImg::GetDefaultDecodeBufferLimit(bufferLimit)) {
        fputs("Invalid ICCDEV_TIFF_MAX_DECODE_MIB value\n", stderr);
        return EXIT_FAILURE;
      }
      CTiffImg inventory;
      if (!inventory.Open(paths[0], true, 0, bufferLimit)) {
        fprintf(stderr, "Cannot open TIFF %s for main IFD inventory\n",
                icSanitizeConsoleText(paths[0]).c_str());
        return EXIT_FAILURE;
      }
      const unsigned int ifdCount = inventory.GetDirectoryCount();
      inventory.Close();
      if (!ifdCount) {
        fputs("Cannot inventory main IFDs (malformed chain or more than 4096 directories)\n", stderr);
        return EXIT_FAILURE;
      }
      const unsigned int first = allIfds ? 0 : rangeFirst;
      const unsigned int last = allIfds ? ifdCount - 1 : rangeLast;
      if (last >= ifdCount) {
        fprintf(stderr, "Requested IFD range %u:%u exceeds %u main IFDs\n",
                first, last, ifdCount);
        return EXIT_FAILURE;
      }
      CSpecSepBandDirectory directory;
      if (!directory.Create(paths[1]))
        return EXIT_FAILURE;
      for (unsigned int i = first; i <= last; ++i) {
        if (!directory.BeginIfd(i)) {
          fprintf(stderr, "Cannot stage main IFD %u in %s\n",
                  i, icSanitizeConsoleText(paths[1]).c_str());
          return EXIT_FAILURE;
        }
        const int result = splitTiffBands(paths[0], paths[1], i, nullptr,
                                          ifdCount, &directory);
        directory.EndIfd();
        if (result != EXIT_SUCCESS)
          return result;
      }
      if (!directory.Publish())
        return EXIT_FAILURE;
      printf("Split main IFDs %u:%u (%u of %u) into nested band directories: %s\n",
             first, last, last - first + 1, ifdCount,
             icSanitizeConsoleText(paths[1]).c_str());
      return EXIT_SUCCESS;
    }
#ifdef ICCDEV_TELEMETRY
    const std::vector<std::string> protectedPaths = {paths[0], paths[1]};
    const std::string startFields =
      std::string("\"mode\":\"split\",\"tool_version\":") +
      CIccTiffTelemetry::JsonString(ICCPROFLIBVER) +
      ",\"library_versions\":{\"IccProfLib\":" +
      CIccTiffTelemetry::JsonString(ICCPROFLIBVER) +
      ",\"libtiff\":" +
      CIccTiffTelemetry::JsonString(icTiffRuntimeVersion()) + "}" +
      ",\"input_ifd\":" + std::to_string(inputIfd) +
      ",\"input_ifd_provenance\":\"" +
      (hasIfd ? "explicit" : "default") + "\"";
    if (!telemetry.Start("iccSpecSepToTiff", protectedPaths, startFields))
      return EXIT_FAILURE;
    return splitTiffBands(paths[0], paths[1], inputIfd, &telemetry);
#else
    return splitTiffBands(paths[0], paths[1], inputIfd, nullptr);
#endif
  }
  catch (const std::exception &error) {
    fprintf(stderr, "Unable to split TIFF: %s\n", icSanitizeConsoleText(error.what()).c_str());
    return EXIT_FAILURE;
  }
}

static bool checkedSizeProduct(size_t a, size_t b, size_t &result)
{
  if (a && b > std::numeric_limits<size_t>::max() / a)
    return false;

  result = a * b;
  return true;
}

#ifdef ICCDEV_TELEMETRY
template<typename T>
static bool addTelemetryCount(unsigned long long &counter, T amount)
{
  const unsigned long long value = static_cast<unsigned long long>(amount);
  if (value > std::numeric_limits<unsigned long long>::max() - counter)
    return false;

  counter += value;
  return true;
}
#endif

static const char *validateStatusName(icValidateStatus status)
{
  switch (status) {
  case icValidateOK:
    return "OK";
  case icValidateWarning:
    return "Warning";
  case icValidateNonCompliant:
    return "NonCompliant";
  case icValidateCriticalError:
    return "CriticalError";
  default:
    return "Unknown";
  }
}

static void printFirstValidationLine(const std::string &report)
{
  if (report.empty())
    return;

  size_t end = report.find('\n');
  std::string line = report.substr(0, end == std::string::npos ? report.size() : end);
  if (!line.empty())
    fprintf(stderr, "Profile validation detail: %s\n",
            icSanitizeConsoleText(line).c_str());
}

// Renders the accepted-profile line into a string instead of printing it, so
// main() can hold it back until the conversion has actually succeeded.  Kept as
// a printf-style formatter rather than a stream so the two call sites below use
// the exact format strings they printed before, and the attribute keeps the
// compiler checking them.
#if defined(__GNUC__) || defined(__clang__)
__attribute__((format(printf, 2, 3)))
#endif
static void formatAcceptedSummary(std::string &out, const char *format, ...)
{
  va_list args;
  va_start(args, format);
  int needed = vsnprintf(NULL, 0, format, args);
  va_end(args);

  if (needed < 0) {
    out.clear();
    return;
  }

  std::vector<char> buffer((size_t)needed + 1);
  va_start(args, format);
  int written = vsnprintf(buffer.data(), buffer.size(), format, args);
  va_end(args);

  if (written != needed) {
    out.clear();
    return;
  }

  out.assign(buffer.data());
}

static void sigToText(icUInt32Number sig, char *buf, size_t bufSize)
{
  if (!buf || !bufSize)
    return;

  buf[0] = '\0';
  icGetColorSigStr(buf, bufSize, sig);
}

static bool validateProfileSampleCompatibility(const CIccProfile *profile,
                                               size_t tiffSamples,
                                               size_t colorSamples,
                                               bool requireRgb,
                                               const char *profilePath,
                                               std::string &acceptedSummary)
{
  if (!profile)
    return false;

  const icHeader &header = profile->m_Header;
  if (header.deviceClass == icSigLinkClass) {
    fprintf(stderr, "Profile %s is a DeviceLink profile and cannot be embedded in a TIFF image.\n",
            icSanitizeConsoleText(profilePath).c_str());
    return false;
  }
  if (header.deviceClass == icSigAbstractClass) {
    fprintf(stderr, "Profile %s is an Abstract profile and cannot be embedded in a TIFF image.\n",
            icSanitizeConsoleText(profilePath).c_str());
    return false;
  }
  if (header.deviceClass == icSigNamedColorClass) {
    fprintf(stderr, "Profile %s is a NamedColor list and cannot describe TIFF pixel samples.\n",
            icSanitizeConsoleText(profilePath).c_str());
    return false;
  }

  char colorSpace[64];
  char pcs[64];
  char spectralPcs[64];

  sigToText(header.colorSpace, colorSpace, sizeof(colorSpace));
  sigToText(header.pcs, pcs, sizeof(pcs));
  sigToText(header.spectralPCS, spectralPcs, sizeof(spectralPcs));

  // TIFF samples describe the profile's A-side data colour space, not its PCS.
  icUInt32Number dataSamples = icGetSpaceSamples((icColorSpaceSignature)header.colorSpace);
  if (requireRgb && header.colorSpace != icSigRgbData) {
    fprintf(stderr, "Profile %s data color space must be RGB for --photometric rgb; got %s.\n",
            icSanitizeConsoleText(profilePath).c_str(), colorSpace);
    return false;
  }
  if (!dataSamples || dataSamples != colorSamples) {
    if (colorSamples == tiffSamples)
      fprintf(stderr, "Profile %s data color-space samples (%u, %s) do not match TIFF SamplesPerPixel (%zu).\n",
              icSanitizeConsoleText(profilePath).c_str(),
              (unsigned int)dataSamples, colorSpace, tiffSamples);
    else
      fprintf(stderr, "Profile %s data color-space samples (%u, %s) do not match TIFF color samples (%zu of %zu SamplesPerPixel).\n",
              icSanitizeConsoleText(profilePath).c_str(),
              (unsigned int)dataSamples, colorSpace, colorSamples, tiffSamples);
    return false;
  }

  if (colorSamples == tiffSamples)
    formatAcceptedSummary(acceptedSummary,
                          "ICC profile accepted: %s, status=conformant, data=%s, PCS=%s, spectralPCS=%s, TIFFSamples=%zu",
                          icSanitizeConsoleText(profilePath).c_str(), colorSpace, pcs, spectralPcs, tiffSamples);
  else
    formatAcceptedSummary(acceptedSummary,
                          "ICC profile accepted: %s, status=conformant, data=%s, PCS=%s, spectralPCS=%s, TIFFSamples=%zu, colorSamples=%zu",
                          icSanitizeConsoleText(profilePath).c_str(), colorSpace, pcs, spectralPcs,
                          tiffSamples, colorSamples);
  return true;
}

static bool readValidateProfile(const char *profilePath,
                                size_t tiffSamples, size_t colorSamples, bool requireRgb,
                                std::unique_ptr<unsigned char[]> &destProfile,
                                size_t &destProfileLength,
                                icColorSpaceSignature &dataSpace,
                                std::string &acceptedSummary)
{
  destProfile.reset();
  destProfileLength = 0;
  acceptedSummary.clear();

  CIccFileIO io;
  if (!io.Open(profilePath, "rb")) {
    fprintf(stderr, "Cannot open profile %s\n",
            icSanitizeConsoleText(profilePath).c_str());
    return false;
  }

  destProfileLength = io.GetLength();
  if (!destProfileLength) {
    io.Close();
    fprintf(stderr, "Profile %s is empty; refusing to embed zero-length ICC data.\n",
            icSanitizeConsoleText(profilePath).c_str());
    return false;
  }

  if (destProfileLength > (size_t)std::numeric_limits<icUInt32Number>::max()) {
    io.Close();
    fprintf(stderr, "Profile %s is too large to embed in TIFF ICCProfile tag: %zu bytes\n",
            icSanitizeConsoleText(profilePath).c_str(), destProfileLength);
    return false;
  }

  destProfile.reset(new (std::nothrow) unsigned char[destProfileLength]);
  if (!destProfile) {
    io.Close();
    fprintf(stderr, "Unable to allocate %zu bytes for profile %s.\n",
            destProfileLength, icSanitizeConsoleText(profilePath).c_str());
    return false;
  }

  if (io.Read8(destProfile.get(), destProfileLength) != destProfileLength) {
    io.Close();
    fprintf(stderr, "Cannot read complete profile %s\n",
            icSanitizeConsoleText(profilePath).c_str());
    return false;
  }
  io.Close();

  std::string validateReport;
  icValidateStatus validateStatus = icValidateOK;
  std::unique_ptr<CIccProfile> profile(ValidateIccProfile(destProfile.get(),
                                                         (icUInt32Number)destProfileLength,
                                                         validateReport,
                                                         validateStatus));
  if (!profile) {
    fprintf(stderr, "Cannot parse profile %s as an ICC profile.\n",
            icSanitizeConsoleText(profilePath).c_str());
    printFirstValidationLine(validateReport);
    return false;
  }

  if (validateStatus >= icValidateNonCompliant) {
    fprintf(stderr, "Profile %s failed ICC validation: %s.\n",
            icSanitizeConsoleText(profilePath).c_str(),
            validateStatusName(validateStatus));
    printFirstValidationLine(validateReport);
    return false;
  }

  std::unique_ptr<CIccProfile> compatibilityProfile(OpenIccProfile(destProfile.get(),
                                                                  (icUInt32Number)destProfileLength,
                                                                  true));
  const CIccProfile *profileForSamples = profile.get();
  if (compatibilityProfile &&
      compatibilityProfile->m_Header.spectralPCS != icSigNoSpectralData) {
    profileForSamples = compatibilityProfile.get();
  }

  if (!validateProfileSampleCompatibility(profileForSamples, tiffSamples,
                                          colorSamples, requireRgb, profilePath,
                                          acceptedSummary))
    return false;

  dataSpace = (icColorSpaceSignature)profileForSamples->m_Header.colorSpace;
  icColorSpaceSignature parent = profileForSamples->GetParentColorSpace();
  unsigned int parentSamples = icGetSpaceSamples(parent);
  if (parentSamples && parentSamples <= tiffSamples)
    dataSpace = parent;
  return true;
}

static void discardStagedOutput(CTiffImg &outfile, const std::filesystem::path &staged,
                                const std::filesystem::path &directory)
{
  outfile.Close();
  std::error_code error;
  std::filesystem::remove(staged, error);
  std::filesystem::remove(directory, error);
}

static bool canReplaceRequestedOutput(const char *requested)
{
  if (!CTiffImg::CanCreateRegularOutput(requested))
    return false;

  std::error_code error;
  if (!std::filesystem::exists(requested, error))
    return !error;

  // A rename can replace a read-only file when the containing directory is
  // writable.  The old TIFFOpen(..., "w") required permission to write the
  // existing file, so check that without truncating it before staging/commit.
#if defined(_WIN32)
  HANDLE handle = CreateFileA(requested, GENERIC_WRITE,
                              FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                              NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
  if (handle == INVALID_HANDLE_VALUE)
    return false;
  CloseHandle(handle);
#else
  int fd = open(requested, O_WRONLY | O_NOFOLLOW | O_CLOEXEC);
  if (fd < 0)
    return false;
  close(fd);
#endif
  return true;
}

static bool commitStagedOutput(const std::filesystem::path &staged, const char *requested)
{
  if (!canReplaceRequestedOutput(requested))
    return false;

#if defined(_WIN32)
  return MoveFileExA(staged.string().c_str(), requested,
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
  // Preserve rwx access without applying the old file's special mode bits to a new TIFF.
  std::error_code error;
  const auto status = std::filesystem::status(requested, error);
  if (!error && std::filesystem::exists(status)) {
    std::filesystem::permissions(staged, status.permissions() & std::filesystem::perms::all,
                                 std::filesystem::perm_options::replace, error);
    if (error)
      return false;
  }
  else if (error && error != std::errc::no_such_file_or_directory)
    return false;

  return rename(staged.string().c_str(), requested) == 0;
#endif
}

//===================================================

int main(int argc, char* argv[]) {
  if (argc > 1 && !strcmp(argv[1], "--split"))
    return splitCommand(argc, argv);

  const int minargs = 8; // argc = 8 without profile, 9 with profile
#ifdef ICCDEV_TELEMETRY
  CIccTiffTelemetry telemetry;
#endif

  // An explicit help/version request is the one invocation that is *not* an
  // error, so it prints on stdout and exits 0, matching iccRoundTrip and
  // iccPawgReport.  Everything below keeps the #1514 contract: a malformed
  // invocation reported success to the caller even though nothing was produced,
  // so wrapper scripts/CI could not tell a no-op apart from a real conversion.
  if (argc == 2 && (!strcmp(argv[1], "-h") || !strcmp(argv[1], "--help"))) {
    Usage(stdout, argv[0]);
    return 0;
  }

  if (argc == 2 && !strcmp(argv[1], "--version")) {
    PrintVersion(stdout);
    return 0;
  }
  unsigned int tileWidth = 0, tileHeight = 0;
  unsigned int inputIfd = 0;
  bool hasIfdOption = false;
  bool bigTiff = false;
  bool explicitRgb = false;
  std::vector<icUInt16Number> extraSampleValues;
  std::vector<char*> positional;
  if (argc)
    positional.push_back(argv[0]);
  int arg = 1;
  bool options = true;
  while (arg < argc) {
    if (options && !strcmp(argv[arg], "--")) {
      options = false;
      ++arg;
      continue;
    }
#ifdef ICCDEV_TELEMETRY
    if (options) {
      int telemetryResult = telemetry.ParseOption(arg, argc, argv);
      if (telemetryResult < 0)
        return EXIT_FAILURE;
      if (telemetryResult > 0) {
        ++arg;
        continue;
      }
    }
#else
    if (options && icRejectTiffTelemetryOption(argv[arg]))
      return EXIT_FAILURE;
#endif
    if (options && !strcmp(argv[arg], "--ifd")) {
      if (hasIfdOption || arg + 1 >= argc ||
          !parseIfdArg(argv[arg + 1], inputIfd)) {
        fprintf(stderr, "Invalid --ifd index (expected 0..4095)\n");
        return EXIT_FAILURE;
      }
      hasIfdOption = true;
      ++arg;
    }
    else if (options && !strcmp(argv[arg], "--tiles")) {
      int w = 0, h = 0;
      if (tileWidth || arg + 2 >= argc ||
          !parseIntArg(argv[arg + 1], w) || !parseIntArg(argv[arg + 2], h) ||
          w <= 0 || h <= 0 || w % 16 || h % 16) {
        fprintf(stderr, "Invalid --tiles dimensions (expected positive multiples of 16)\n");
        return EXIT_FAILURE;
      }
      tileWidth = static_cast<unsigned int>(w);
      tileHeight = static_cast<unsigned int>(h);
      arg += 2;
    }
    else if (options && !strcmp(argv[arg], "--bigtiff")) {
      if (bigTiff) {
        fprintf(stderr, "Duplicate --bigtiff option\n");
        return EXIT_FAILURE;
      }
      bigTiff = true;
    }
    else if (options && !strcmp(argv[arg], "--photometric")) {
      if (explicitRgb || arg + 1 >= argc || strcmp(argv[arg + 1], "rgb")) {
        fputs("--photometric accepts one value: rgb\n", stderr);
        return EXIT_FAILURE;
      }
      explicitRgb = true;
      ++arg;
    }
    else if (options && !strcmp(argv[arg], "--extra-sample")) {
      icUInt16Number extraValue = 0;
      if (arg + 1 >= argc || !parseExtraSampleArg(argv[arg + 1], extraValue) ||
          extraSampleValues.size() >= std::numeric_limits<icUInt16Number>::max() - 3u) {
        fputs("--extra-sample requires unspecified, associated-alpha, or unassociated-alpha\n", stderr);
        return EXIT_FAILURE;
      }
      try {
        extraSampleValues.push_back(extraValue);
      }
      catch (const std::bad_alloc &) {
        fputs("Unable to allocate ExtraSamples options\n", stderr);
        return EXIT_FAILURE;
      }
      ++arg;
    }
    else if (options && (!strcmp(argv[arg], "--help") || !strcmp(argv[arg], "-h") ||
                         !strcmp(argv[arg], "--version"))) {
      fprintf(stderr, "%s must be used alone\n", argv[arg]);
      return EXIT_FAILURE;
    }
    else if (options && !strcmp(argv[arg], "--split")) {
      fputs("--split must be the first argument\n", stderr);
      return EXIT_FAILURE;
    }
    else if (options && argv[arg][0] == '-' && argv[arg][1] == '-') {
      fprintf(stderr, "Unknown option: %s\n",
              icSanitizeConsoleText(argv[arg]).c_str());
      return EXIT_FAILURE;
    }
    else
      positional.push_back(argv[arg]);
    arg++;
  }
  argc = static_cast<int>(positional.size());
  argv = positional.data();

  if (argc < minargs || argc > 9) {
    // Say which way the invocation is malformed before the syntax block: a bare
    // Usage() dump left the caller to diff their command against it.  The
    // diagnostic and the usage both go to stderr because this path is a failure;
    // -h/--help above is the only route to Usage() on stdout. This malformed
    // invocation is a graceful failure (status 1).
    if (argc < minargs)
      fprintf(stderr, "Missing arguments: expected 7 or 8, received %d.\n",
              argc > 0 ? argc - 1 : 0);
    else
      fprintf(stderr, "Unexpected extra argument: %s\n",
              icSanitizeConsoleText(argv[9]).c_str());

    // argc==0 is legal for execve, and Usage() runs strrchr() on the name before
    // anything else can reject it, so substitute the tool's own name there.
    Usage(stderr, argc > 0 ? argv[0] : "iccSpecSepToTiff");
    return EXIT_FAILURE;
  }

  bool bCompress = false;
  bool bSep = false;

  if (!parseBoolArg(argv[2], bCompress) || !parseBoolArg(argv[3], bSep)) {
    fprintf(stderr, "Invalid boolean value for compress or sep: %s, %s\n",
            icSanitizeConsoleText(argv[2]).c_str(),
            icSanitizeConsoleText(argv[3]).c_str());
    return EXIT_FAILURE;
  }

  int start = 0;
  int end = 0;
  int step = 0;

  if (!parseIntArg(argv[5], start) ||
      !parseIntArg(argv[6], end) ||
      !parseIntArg(argv[7], step)) {
    fprintf(stderr, "Invalid channel range: %s, %s, %s\n",
            icSanitizeConsoleText(argv[5]).c_str(),
            icSanitizeConsoleText(argv[6]).c_str(),
            icSanitizeConsoleText(argv[7]).c_str());
    return EXIT_FAILURE;
  }

  if (step == 0) {
    fprintf(stderr, "Error: increment cannot be zero.\n");
    return EXIT_FAILURE;
  }

  // we do allow end < start, when step is negative
  long long range = (long long)end - (long long)start;

  if ( ((range < 0) && (step > 0))
    || ((range > 0) && (step < 0)) ) {
    fprintf(stderr, "Bad steps values would overflow: %d, %d, %d\n", start, end, step);
    return EXIT_FAILURE;
  }

  long long absRange = range < 0 ? -range : range;
  long long absStep = step < 0 ? -(long long)step : (long long)step;

  if (absRange % absStep) {
    fprintf(stderr, "Invalid channel range specified: increment does not land on end: %d, %d, %d\n",
            start, end, step);
    return EXIT_FAILURE;
  }

  size_t nSamples = (size_t)(absRange / absStep) + 1;

  if (nSamples < 1 ||
      nSamples > (size_t)std::numeric_limits<icUInt16Number>::max()) {
    fprintf(stderr, "Invalid sample count specified: %d, %d, %d\n", start, end, step);
    return EXIT_FAILURE;
  }

  if (!explicitRgb && !extraSampleValues.empty()) {
    fputs("--extra-sample requires --photometric rgb\n", stderr);
    return EXIT_FAILURE;
  }
  if (explicitRgb && nSamples != 3u + extraSampleValues.size()) {
    fprintf(stderr, "--photometric rgb requires exactly 3 color bands plus %zu declared extra bands; got %zu total bands\n",
            extraSampleValues.size(), nSamples);
    return EXIT_FAILURE;
  }
  const size_t alphaCount =
    static_cast<size_t>(std::count(extraSampleValues.begin(), extraSampleValues.end(),
                                   EXTRASAMPLE_ASSOCALPHA)) +
    static_cast<size_t>(std::count(extraSampleValues.begin(), extraSampleValues.end(),
                                   EXTRASAMPLE_UNASSALPHA));
  if (alphaCount > 1) {
    fputs("RGB ExtraSamples may declare at most one alpha plane\n", stderr);
    return EXIT_FAILURE;
  }

  size_t inputsWithAdditionalMainIfds = 0;
  size_t selectedSubIfdInputs = 0;
  unsigned long long selectedSubIfdCount = 0;
#ifdef ICCDEV_TELEMETRY
  unsigned long long mainIfdsDiscovered = 0;
  unsigned int minMainIfds = std::numeric_limits<unsigned int>::max();
  unsigned int maxMainIfds = 0;
#endif

#ifdef ICCDEV_TELEMETRY
  std::vector<std::string> protectedPaths;
  if (telemetry.Active()) {
    try {
      protectedPaths.reserve(nSamples + (argc > 8 ? 2u : 1u));
      for (size_t i = 0; i < nSamples; ++i) {
        long long channelNum = (long long)start + (long long)i * (long long)step;
        protectedPaths.push_back(std::string(argv[4]) + std::to_string(channelNum));
      }
      protectedPaths.push_back(argv[1]);
      if (argc > 8)
        protectedPaths.push_back(argv[8]);
    }
    catch (const std::bad_alloc &) {
      fprintf(stderr, "Unable to allocate protected path list for telemetry.\n");
      return EXIT_FAILURE;
    }
  }
  if (!telemetry.Start("iccSpecSepToTiff", protectedPaths,
                       std::string("\"tool_version\":") +
                       CIccTiffTelemetry::JsonString(ICCPROFLIBVER) +
                       ",\"library_versions\":{\"IccProfLib\":" +
                       CIccTiffTelemetry::JsonString(ICCPROFLIBVER) +
                       ",\"libtiff\":" +
                       CIccTiffTelemetry::JsonString(icTiffRuntimeVersion()) + "}" +
                       ",\"input_ifd\":" + std::to_string(inputIfd) +
                       ",\"input_ifd_provenance\":\"" +
                       (hasIfdOption ? "explicit" : "default") + "\""))
    return EXIT_FAILURE;
  if (telemetry.Active())
    telemetry.SetStage("open_inputs");
#endif

#ifdef ICCDEV_TELEMETRY
  const bool telemetryActive = telemetry.Active();
  double openProfileStart = telemetryActive ? CIccTiffTelemetry::Now() : 0.0;
  double readMilliseconds = 0.0;
  double packMilliseconds = 0.0;
  double writeMilliseconds = 0.0;
  double finalizeMilliseconds = 0.0;
  double openProfileMilliseconds = 0.0;
  unsigned long long successfulChannelRows = 0;
  unsigned long long logicalInputBytes = 0;
  unsigned long long completedOutputRows = 0;
  unsigned long long completedOutputPixels = 0;
  unsigned long long logicalOutputBytes = 0;
  unsigned long long tiledInputCount = 0;
  unsigned long long bigTiffInputCount = 0;
  bool telemetryCountersValid = true;
  const auto failTelemetry = [&](const char *reason, const char *stage) {
    if (!telemetryActive)
      return;
    telemetry.SetStage(stage);
    const std::string fields =
      "\"status\":\"tool_failure\",\"reason\":" +
      CIccTiffTelemetry::JsonString(reason) +
      ",\"stage\":" + CIccTiffTelemetry::JsonString(stage) +
      ",\"input_ifd\":" + std::to_string(inputIfd) +
      ",\"input_ifd_provenance\":\"" +
      (hasIfdOption ? "explicit" : "default") + "\"" +
      ",\"main_ifds_discovered\":" + std::to_string(mainIfdsDiscovered) +
      ",\"inputs_with_additional_main_ifds\":" +
      std::to_string(inputsWithAdditionalMainIfds) +
      ",\"selected_subifd_count\":" + std::to_string(selectedSubIfdCount) +
      ",\"channel_rows_read\":" +
      (telemetryCountersValid ? std::to_string(successfulChannelRows) : "null") +
      ",\"logical_bytes_read\":" +
      (telemetryCountersValid ? std::to_string(logicalInputBytes) : "null") +
      ",\"rows_written\":" +
      (telemetryCountersValid ? std::to_string(completedOutputRows) : "null") +
      ",\"pixels_written\":" +
      (telemetryCountersValid ? std::to_string(completedOutputPixels) : "null") +
      ",\"logical_bytes_written\":" +
      (telemetryCountersValid ? std::to_string(logicalOutputBytes) : "null") +
      ",\"counters_valid\":" + (telemetryCountersValid ? "true" : "false") +
      ",\"open_profile_ms\":" + CIccTiffTelemetry::Number(openProfileMilliseconds) +
      ",\"read_ms\":" + CIccTiffTelemetry::Number(readMilliseconds) +
      ",\"pack_ms\":" + CIccTiffTelemetry::Number(packMilliseconds) +
      ",\"write_ms\":" + CIccTiffTelemetry::Number(writeMilliseconds) +
      ",\"finalize_ms\":" + CIccTiffTelemetry::Number(finalizeMilliseconds);
    telemetry.Emit("run_failed", fields);
  };
#endif

  // Each tiled input keeps its decoded tile buffer until the conversion ends:
  // one band, or one band per tile row for a depth-tiled volume. Give Open()
  // the remaining budget for a stable input path and reject a buffer
  // that exceeds it. A path replaced between metadata and pixel opens can
  // briefly allocate against stale layout information before the post-open
  // layout check rejects it; same-handle preflight is follow-up work.
  // The default has no policy cap below the 32-bit buffer interface.
  // Deployments can select a smaller shared containment budget with
  // ICCDEV_TIFF_MAX_DECODE_MIB.
  unsigned int maxInputTileBandBytes = 0;
  if (!CTiffImg::GetDefaultDecodeBufferLimit(maxInputTileBandBytes)) {
    fprintf(stderr, "Invalid ICCDEV_TIFF_MAX_DECODE_MIB value\n");
    return EXIT_FAILURE;
  }
  unsigned int remainingInputTileBandBytes = maxInputTileBandBytes;

  // open ALL input files
  std::vector<CTiffImg> infile;
  try {
    infile.resize(nSamples);
  }
  catch (const std::bad_alloc &) {
    fprintf(stderr, "Unable to allocate input state for %zu channels.\n", nSamples);
    return EXIT_FAILURE;
  }

  for (size_t i=0; i<nSamples; i++) {
    long long channelNum = (long long)start + (long long)i * (long long)step;
    std::string filename = std::string(argv[4]) + std::to_string(channelNum);
    // #2692: every separation is still open and unread when outfile.Create()
    // truncates argv[1] below, so an output naming one of them faulted inside
    // libtiff on the first read.  Checked per channel, since the names are only
    // built here.
    if (icOutputIsInput(argv[1], filename.c_str()))
      return EXIT_FAILURE;

    // Select the requested main IFD directly, then inventory the bounded main
    // chain. A valid later IFD must not depend on IFD 0 passing this helper's
    // metadata requirements. The output has one IFD, so other pyramid levels
    // or associated images are not copied.
    CTiffImg metadata;
    if (!metadata.Open(filename.c_str(), true, inputIfd)) {
      fprintf(stderr, "Cannot open input %s at main IFD %u (missing or invalid metadata)\n",
              icSanitizeConsoleText(filename).c_str(), inputIfd);
#ifdef ICCDEV_TELEMETRY
      failTelemetry("input_metadata_open_failed", "inventory_input_ifds");
#endif
      return EXIT_FAILURE;
    }
    const unsigned int mainIfdCount = metadata.GetDirectoryCount();
    if (!mainIfdCount) {
      fprintf(stderr,
              "Cannot inventory main TIFF IFDs in %s (malformed chain or more than 4096 IFDs)\n",
              icSanitizeConsoleText(filename).c_str());
#ifdef ICCDEV_TELEMETRY
      failTelemetry("input_ifd_inventory_failed", "inventory_input_ifds");
#endif
      return EXIT_FAILURE;
    }
#ifdef ICCDEV_TELEMETRY
    mainIfdsDiscovered += mainIfdCount;
    minMainIfds = std::min(minMainIfds, mainIfdCount);
    maxMainIfds = std::max(maxMainIfds, mainIfdCount);
#endif
    if (mainIfdCount > 1)
      ++inputsWithAdditionalMainIfds;
    if (inputIfd >= mainIfdCount) {
      fprintf(stderr, "Input %s has %u main IFDs; --ifd %u is unavailable\n",
              icSanitizeConsoleText(filename).c_str(), mainIfdCount, inputIfd);
#ifdef ICCDEV_TELEMETRY
      failTelemetry("input_ifd_missing", "select_input_ifd");
#endif
      return EXIT_FAILURE;
    }
    uint16_t subIfdCount = 0;
    toff_t *subIfdOffsets = NULL;
    if (TIFFGetField(metadata.GetTiffHandle(), TIFFTAG_SUBIFD,
                     &subIfdCount, &subIfdOffsets) == 1 && subIfdCount) {
      ++selectedSubIfdInputs;
      selectedSubIfdCount += subIfdCount;
    }

    // The aggregate allowance applies only to decoded tile bands. Strip
    // buffers have their own per-image decode limit, as documented, so inspect
    // selected-IFD storage without allocating pixels and choose its budget.
    // This also keeps zero remaining bytes from being mistaken for Open()'s
    // "use the default" sentinel.
    const bool inputIsTiled = metadata.IsTiled();
    metadata.Close();
    if (inputIsTiled && !remainingInputTileBandBytes) {
      fprintf(stderr, "%s: TIFF tile band exceeds the configured decode-buffer limit\n",
              icSanitizeConsoleText(filename).c_str());
      return EXIT_FAILURE;
    }
    const unsigned int inputDecodeBufferBytes =
      inputIsTiled ? remainingInputTileBandBytes : maxInputTileBandBytes;
    if (!infile[i].Open(filename.c_str(), false, inputIfd,
                        inputDecodeBufferBytes, explicitRgb)) {
      fprintf(stderr, "Cannot open input %s at main IFD %u for pixels\n",
              icSanitizeConsoleText(filename).c_str(), inputIfd);
#ifdef ICCDEV_TELEMETRY
      failTelemetry("input_ifd_pixel_open_failed", "open_input_pixels");
#endif
      return EXIT_FAILURE;
    }
    // Charge what the reader actually retains. A tiled volume with TileDepth > 1
    // keeps one decoded band per tile row for its depth group, which is more
    // than the single-band stride GetTileBandSize() reports.
    const unsigned int tileBufferBytes = infile[i].GetTileBufferBytes();
    if (infile[i].IsTiled() != inputIsTiled ||
        tileBufferBytes > remainingInputTileBandBytes) {
      fprintf(stderr, "Input %s changed TIFF storage layout during open\n",
              icSanitizeConsoleText(filename).c_str());
#ifdef ICCDEV_TELEMETRY
      failTelemetry("input_layout_changed", "open_input_pixels");
#endif
      return EXIT_FAILURE;
    }
    remainingInputTileBandBytes -= tileBufferBytes;
#ifdef ICCDEV_TELEMETRY
    if (telemetryActive) {
      telemetryCountersValid =
        addTelemetryCount(tiledInputCount, infile[i].IsTiled() ? 1u : 0u) &&
        telemetryCountersValid;
      telemetryCountersValid =
        addTelemetryCount(bigTiffInputCount, infile[i].IsBigTiff() ? 1u : 0u) &&
        telemetryCountersValid;
    }
#endif

    if (infile[i].GetSamples() != 1) {
      fprintf(stderr, "input %s does not have 1 sample per pixel\n",
              icSanitizeConsoleText(filename).c_str());
      return EXIT_FAILURE;
    }

    const unsigned int photometric = infile[i].GetTiffPhotometric();
    if (explicitRgb &&
        (photometric != PHOTOMETRIC_MINISBLACK ||
         infile[i].HasStoredExtraSamples() ||
         !supportedExplicitRgbSample(infile[i].GetSampleFormat(),
                                     infile[i].GetBitsPerSample()))) {
      fprintf(stderr,
              "Explicit RGB input %s must be one supported byte-aligned integer or IEEE-float MinIsBlack sample without an ExtraSamples tag; "
              "got PhotometricInterpretation=%u, SampleFormat=%u, BitsPerSample=%u, ExtraSamplesTag=%s\n",
              icSanitizeConsoleText(filename).c_str(), photometric,
              infile[i].GetSampleFormat(), infile[i].GetBitsPerSample(),
              infile[i].HasStoredExtraSamples() ? "yes" : "no");
      return EXIT_FAILURE;
    }
    if (photometric == PHOTOMETRIC_PALETTE) {
      fprintf(stderr, "input %s is a palette based file\n",
              icSanitizeConsoleText(filename).c_str());
      return EXIT_FAILURE;
    }
    // GetPhoto() normalizes PHOTOMETRIC_SEPARATED to PHOTO_MINISWHITE for
    // legacy image processing.  That normalization is not an input-format
    // contract: accepting a one-ink separated TIFF here silently inverted its
    // samples and emitted MinIsBlack output.  Validate the raw TIFF value.
    if (photometric != PHOTOMETRIC_MINISBLACK &&
        photometric != PHOTOMETRIC_MINISWHITE) {
      fprintf(stderr,
              "Input photometric interpretation must be MinIsWhite or MinIsBlack: %s\n",
              icSanitizeConsoleText(filename).c_str());
      return EXIT_FAILURE;
    }

    // The resolution unit belongs in this check alongside the resolution values it
    // qualifies: 300 pixels/inch and 300 pixels/cm are the same two numbers describing
    // images of different physical size, so comparing only GetXRes()/GetYRes() accepted
    // a channel set that does not actually share a format (#2220).
    if (i && (infile[i].GetWidth() != infile[0].GetWidth() ||
      infile[i].GetHeight() != infile[0].GetHeight() ||
      infile[i].GetImageDepth() != infile[0].GetImageDepth() ||
      infile[i].GetBitsPerSample() != infile[0].GetBitsPerSample() ||
      infile[i].GetSampleFormat() != infile[0].GetSampleFormat() ||
      infile[i].GetOrientation() != infile[0].GetOrientation() ||
      infile[i].GetTiffPhotometric() != infile[0].GetTiffPhotometric() ||
      infile[i].GetXRes() != infile[0].GetXRes() ||
      infile[i].GetYRes() != infile[0].GetYRes() ||
      infile[i].GetResolutionUnit() != infile[0].GetResolutionUnit())) {
        fprintf(stderr, "input %s does not have same format as other files\n",
                icSanitizeConsoleText(filename).c_str());
        return EXIT_FAILURE;
    }
  }

  if (inputsWithAdditionalMainIfds)
    fprintf(stderr,
            "Warning: %zu input TIFFs have additional main IFDs; main IFD %u selected from each input and other main IFDs will be ignored\n",
            inputsWithAdditionalMainIfds, inputIfd);
  if (selectedSubIfdInputs)
    fprintf(stderr,
            "Warning: %zu selected main IFDs reference %llu SubIFDs; SubIFDs were ignored\n",
            selectedSubIfdInputs, selectedSubIfdCount);
#ifdef ICCDEV_TELEMETRY
  const std::string ifdTelemetryFields =
    ",\"input_ifd\":" + std::to_string(inputIfd) +
    ",\"input_ifd_provenance\":\"" +
    (hasIfdOption ? "explicit" : "default") + "\"" +
    ",\"input_main_ifd_count\":" +
    (minMainIfds == maxMainIfds ? std::to_string(minMainIfds) : "null") +
    ",\"input_main_ifd_count_min\":" + std::to_string(minMainIfds) +
    ",\"input_main_ifd_count_max\":" + std::to_string(maxMainIfds) +
    ",\"main_ifds_discovered\":" + std::to_string(mainIfdsDiscovered) +
    ",\"inputs_with_additional_main_ifds\":" +
    std::to_string(inputsWithAdditionalMainIfds) +
    ",\"selected_subifd_inputs\":" + std::to_string(selectedSubIfdInputs) +
    ",\"selected_subifd_count\":" + std::to_string(selectedSubIfdCount) +
    ",\"directory_visit_scope\":\"selected_processing_ifds\"";
#endif
  
  // all inputs are open now
  
  // use the first input file for error checking and format info
  // since we made sure all inputs match basic format.
  CTiffImg *f = &infile[0];
  const uint64_t totalRows = static_cast<uint64_t>(f->GetHeight()) * f->GetImageDepth();
  if (explicitRgb && f->GetImageDepth() > 1) {
    // libtiff's strip indexing has no z coordinate. A volume output therefore
    // uses tiles even when the caller did not request a particular tile size.
    if (!tileWidth)
      tileWidth = tileHeight = 16;
    bigTiff = true;
  }

  size_t bytePerLine = f->GetBytesPerLine();
  
  bool invert = false;
  if (f->GetTiffPhotometric() == PHOTOMETRIC_MINISWHITE)
    invert = true;
  else if (f->GetTiffPhotometric() != PHOTOMETRIC_MINISBLACK) {
    fprintf(stderr, "Input photometric interpretation must be MinIsWhite or MinIsBlack\n");
    return EXIT_FAILURE;
  }

  // The MinIsWhite inversion below is a per-byte XOR with 0xff, which is only
  // meaningful for integer samples.  Applying it to IEEE floats rewrites the
  // sign and exponent instead of the sample value: 0.25 (0x3E800000) becomes
  // 0xC17FFFFF (-15.999999) and 0.0 becomes a NaN.  The tool nevertheless
  // reported success, so a float MinIsWhite input was silently converted to
  // garbage.  Refuse the combination rather than emit corrupt samples.
  if (invert && f->GetSampleFormat() == SAMPLEFORMAT_IEEEFP) {
    fprintf(stderr, "Floating point MinIsWhite input cannot be inverted: %s\n",
            icSanitizeConsoleText(argv[4]).c_str());
    return EXIT_FAILURE;
  }

  if (f->GetBitsPerSample() % 8) {
    fprintf(stderr, "Input bits per sample must be byte aligned: %u\n", f->GetBitsPerSample());
    return EXIT_FAILURE;
  }

  size_t bytesPerSample = f->GetBitsPerSample()/8;
  size_t inputSize = 0;
  size_t outSize = 0;
  size_t outWidthSize = 0;

  if (!checkedSizeProduct(bytePerLine, nSamples, inputSize) ||
      !checkedSizeProduct(f->GetWidth(), bytesPerSample, outWidthSize) ||
      !checkedSizeProduct(outWidthSize, nSamples, outSize)) {
    fprintf(stderr, "Image row size is too large\n");
    return EXIT_FAILURE;
  }
  
  // use unique_ptr to automatically free the buffers
  // The row buffers are sized from the input geometry, so a small crafted TIFF
  // can request gigabytes: a 250-byte file declaring a 500,000,000-pixel wide
  // float row asks for 2GB here.  Throwing new turned that into an unhandled
  // std::bad_alloc and the tool died with SIGABRT (signal 6) instead of
  // reporting the problem, so allocate without throwing and fail like every
  // other input error.
  std::unique_ptr<icUInt8Number[]> inbufffer( new (std::nothrow) icUInt8Number[ inputSize ] );
  std::unique_ptr<icUInt8Number[]> outbuffer( new (std::nothrow) icUInt8Number[ outSize ] );
  if (!inbufffer || !outbuffer) {
    fprintf(stderr, "Cannot allocate image row buffers of %zu and %zu bytes\n", inputSize, outSize);
    return EXIT_FAILURE;
  }
  icUInt8Number *inbuf = inbufffer.get();
  icUInt8Number *outbuf = outbuffer.get();

#ifdef ICCDEV_TELEMETRY
  if (telemetryActive) {
    std::string geometry =
      "\"width\":" + std::to_string(f->GetWidth()) +
      ",\"height\":" + std::to_string(f->GetHeight()) +
      ",\"image_depth\":" + std::to_string(f->GetImageDepth()) +
      ",\"total_rows\":" + std::to_string(totalRows) +
      ",\"bits_per_sample\":" + std::to_string(f->GetBitsPerSample()) +
      ",\"sample_format\":" + std::to_string(f->GetSampleFormat()) +
      ",\"orientation\":" + std::to_string(f->GetOrientation()) +
      ",\"samples_per_pixel\":" + std::to_string(nSamples) +
      ",\"photometric_request\":" +
      CIccTiffTelemetry::JsonString(explicitRgb ? "rgb" : "auto") +
      ",\"declared_extra_sample_count\":" + std::to_string(extraSampleValues.size()) +
      ifdTelemetryFields +
      ",\"directories_visited\":" + std::to_string(nSamples) +
      ",\"planar\":\"" + (bSep ? "separate" : "interleaved") +
      "\",\"compression\":\"" + (bCompress ? "lzw" : "none") +
      "\",\"input_tiled_count\":" + std::to_string(tiledInputCount) +
      ",\"input_bigtiff_count\":" + std::to_string(bigTiffInputCount) +
      ",\"output_tiled\":" + (tileWidth ? "true" : "false") +
      ",\"output_tile_width\":" + std::to_string(tileWidth) +
      ",\"output_tile_height\":" + std::to_string(tileHeight) +
      ",\"output_bigtiff\":" + (bigTiff ? "true" : "false");
    if (!telemetry.Emit("geometry_ready", geometry))
      return EXIT_FAILURE;
  }
#endif

  // Open() substitutes 96 only for absent or non-positive resolutions. Keep
  // positive fractional values: TIFF with ResolutionUnit=None may use them to
  // describe a relative pixel scale, as in ImageJ microscopy stacks.
  const float xRes = f->GetXRes();
  const float yRes = f->GetYRes();

  // profile pointer lifetime needs to last until output file is written!
  std::unique_ptr<unsigned char[]> destProfile;
  size_t destProfileLength = 0;
  icColorSpaceSignature dataSpace = icSigNoColorData;
  // Held until the output is written: announcing the profile as accepted before
  // Create()/SetIccProfile()/WriteLine() have had their chance to fail left a
  // failed run with output on stdout, so "stdout empty" could not be read as
  // "nothing was produced" -- the very distinction #1514 asked for.
  std::string acceptedProfileSummary;
#ifdef ICCDEV_TELEMETRY
  if (telemetryActive)
    telemetry.SetStage("validate_profile");
#endif
  if (argc>8) {
    if (!readValidateProfile(argv[8], nSamples, explicitRgb ? 3u : nSamples,
                             explicitRgb, destProfile, destProfileLength,
                             dataSpace, acceptedProfileSummary))
      return EXIT_FAILURE;
  }

#ifdef ICCDEV_TELEMETRY
  if (telemetryActive)
    openProfileMilliseconds = CIccTiffTelemetry::Since(openProfileStart);
  if (telemetryActive)
    telemetry.SetStage("create_output");
#endif

  CTiffImg outfile;
  const unsigned int photo = explicitRgb ? PHOTO_RGB : icTiffOutputPhoto(dataSpace);
  const unsigned int baseSamples =
    photo == PHOTO_RGB || photo == PHOTO_CIELAB || photo == PHOTO_ICCLAB ? 3 :
    photo == PHOTO_SEPARATED ? 4 : 1;
  const unsigned int nExtraSamples = nSamples > baseSamples ?
    static_cast<unsigned int>(nSamples - baseSamples) : 0;
  const unsigned int outputPhotometric =
    photo == PHOTO_RGB ? PHOTOMETRIC_RGB :
    photo == PHOTO_SEPARATED ? PHOTOMETRIC_SEPARATED :
    photo == PHOTO_CIELAB ? PHOTOMETRIC_CIELAB :
    photo == PHOTO_ICCLAB ? PHOTOMETRIC_ICCLAB :
    photo == PHOTO_MINISWHITE ? PHOTOMETRIC_MINISWHITE : PHOTOMETRIC_MINISBLACK;

  // xRes/yRes above are copied straight from the input, so the input's unit has to be
  // carried across with them.  Leaving it to default meant a centimetre-based source
  // produced an output with no RESOLUTIONUNIT tag at all, which every reader takes as
  // inches -- the same numbers, a physical size 2.54x off (#2220).
  //
  // #2692: the optional profile in argv[8] is an input as well.
  if (argc > 8 && icOutputIsInput(argv[1], argv[8]))
    return EXIT_FAILURE;

  // The requested destination keeps Create()'s regular-file/no-symlink policy.
  // The staged child is written separately, so any later failure leaves the
  // requested file untouched, whether it existed or not.
  if (!canReplaceRequestedOutput(argv[1])) {
    fprintf(stderr, "Unable to create %s (output must be a writable regular non-symlink file)\n",
            icSanitizeConsoleText(argv[1]).c_str());
#ifdef ICCDEV_TELEMETRY
    failTelemetry("output_create_failed", "create_output");
#endif
    return EXIT_FAILURE;
  }
  std::filesystem::path stageDirectory;
  if (!icSpecSepCreateStagingDirectory(argv[1], stageDirectory)) {
    fprintf(stderr, "Unable to create %s (cannot stage output in its parent directory)\n",
            icSanitizeConsoleText(argv[1]).c_str());
#ifdef ICCDEV_TELEMETRY
    failTelemetry("output_stage_failed", "create_output");
#endif
    return EXIT_FAILURE;
  }
  const std::filesystem::path stagedOutput = stageDirectory / "output.tif";
  if (!outfile.Create(stagedOutput.string().c_str(), f->GetWidth(), f->GetHeight(), f->GetBitsPerSample(), photo,
                     (unsigned int)nSamples, 0, xRes, yRes, bCompress, bSep,
                     f->GetResolutionUnit(), tileWidth, tileHeight, bigTiff,
                     0, NULL, explicitRgb ? &extraSampleValues : NULL,
                     explicitRgb ? f->GetSampleFormat() : 0,
                     explicitRgb ? f->GetOrientation() : ORIENTATION_TOPLEFT,
                     explicitRgb ? f->GetImageDepth() : 1)) {
    fprintf(stderr, "Unable to create %s\n", icSanitizeConsoleText(argv[1]).c_str());
    discardStagedOutput(outfile, stagedOutput, stageDirectory);
#ifdef ICCDEV_TELEMETRY
    failTelemetry("output_create_failed", "create_output");
#endif
    return EXIT_FAILURE;
  }

#ifdef ICCDEV_TELEMETRY
  if (telemetryActive)
    telemetry.SetStage("embed_profile");
#endif
  if (destProfile) {
    if (!outfile.SetIccProfile( destProfile.get(), (unsigned int)destProfileLength )) {
      fprintf(stderr, "Unable to embed ICC profile in %s\n",
              icSanitizeConsoleText(argv[1]).c_str());
      discardStagedOutput(outfile, stagedOutput, stageDirectory);
#ifdef ICCDEV_TELEMETRY
      failTelemetry("profile_embedding_failed", "embed_profile");
#endif
      return EXIT_FAILURE;
    }
  }

#ifdef ICCDEV_TELEMETRY
  if (telemetryActive)
    telemetry.SetStage("read_pack_write");
#endif
  for (uint64_t i = 0; i < totalRows; i++) {
    icUInt8Number *sptr, *tptr;
#ifdef ICCDEV_TELEMETRY
    double readStart = telemetryActive ? CIccTiffTelemetry::Now() : 0.0;
#endif
    for (size_t j=0; j<nSamples; j++) {
      sptr = inbuf + j*bytePerLine;
      if (!infile[j].ReadLine(sptr)) {
        fprintf(stderr, "Error reading slice %llu, row %llu of file %zu\n",
                static_cast<unsigned long long>(i / f->GetHeight()),
                static_cast<unsigned long long>(i % f->GetHeight()), j);
#ifdef ICCDEV_TELEMETRY
        if (telemetryActive) {
          readMilliseconds += CIccTiffTelemetry::Since(readStart);
          failTelemetry("input_read_failed", "read_channel_rows");
        }
#endif
        discardStagedOutput(outfile, stagedOutput, stageDirectory);
        return EXIT_FAILURE;
      }
#ifdef ICCDEV_TELEMETRY
      if (telemetryActive) {
        const bool rowCountOk = addTelemetryCount(successfulChannelRows, 1u);
        const bool byteCountOk = addTelemetryCount(logicalInputBytes, bytePerLine);
        telemetryCountersValid = rowCountOk && byteCountOk && telemetryCountersValid;
      }
#endif
      if (invert) {     // float samples are rejected above, so this XOR only ever sees integer data
        for (size_t k=0; k<bytePerLine; k++) {
          sptr[k] ^= 0xff;
        }
      }
    }
#ifdef ICCDEV_TELEMETRY
    if (telemetryActive) {
      readMilliseconds += CIccTiffTelemetry::Since(readStart);
      telemetry.SetStage("pack_row");
    }
    double packStart = telemetryActive ? CIccTiffTelemetry::Now() : 0.0;
#endif
    tptr = outbuf;
    for (unsigned int k=0; k<f->GetWidth(); k++) {
      for (size_t j=0; j<nSamples; j++) {
        sptr = inbuf + j*bytePerLine + k*bytesPerSample;
        memcpy(tptr, sptr, bytesPerSample);
        tptr += bytesPerSample;
      }
    }
#ifdef ICCDEV_TELEMETRY
    if (telemetryActive) {
      packMilliseconds += CIccTiffTelemetry::Since(packStart);
      telemetry.SetStage("write_row");
    }
    double writeStart = telemetryActive ? CIccTiffTelemetry::Now() : 0.0;
#endif
    if (!outfile.WriteLine(outbuf)) {
      fprintf(stderr, "Error writing slice %llu, row %llu to %s\n",
              static_cast<unsigned long long>(i / f->GetHeight()),
              static_cast<unsigned long long>(i % f->GetHeight()),
              icSanitizeConsoleText(argv[1]).c_str());
#ifdef ICCDEV_TELEMETRY
      if (telemetryActive) {
        writeMilliseconds += CIccTiffTelemetry::Since(writeStart);
        failTelemetry("output_write_failed", "write_row");
      }
#endif
      discardStagedOutput(outfile, stagedOutput, stageDirectory);
      return EXIT_FAILURE;
    }
#ifdef ICCDEV_TELEMETRY
    if (telemetryActive) {
      writeMilliseconds += CIccTiffTelemetry::Since(writeStart);
      const bool rowsOk = addTelemetryCount(completedOutputRows, 1u);
      const bool pixelsOk = addTelemetryCount(completedOutputPixels, f->GetWidth());
      const bool bytesOk = addTelemetryCount(logicalOutputBytes, outSize);
      telemetryCountersValid = rowsOk && pixelsOk && bytesOk && telemetryCountersValid;
    }
#endif
  }
  
#ifdef ICCDEV_TELEMETRY
  if (telemetryActive)
    telemetry.SetStage("finalize_output");
  double finalizeStart = telemetryActive ? CIccTiffTelemetry::Now() : 0.0;
#endif
  // We need to close output first, to use all pointer data before buffers are destructed.
  if (!outfile.Close()) {
    fprintf(stderr, "Unable to finalize %s\n", icSanitizeConsoleText(argv[1]).c_str());
#ifdef ICCDEV_TELEMETRY
    if (telemetryActive) {
      finalizeMilliseconds += CIccTiffTelemetry::Since(finalizeStart);
      failTelemetry("output_finalize_failed", "finalize_output");
    }
#endif
    discardStagedOutput(outfile, stagedOutput, stageDirectory);
    return EXIT_FAILURE;
  }

  // Recheck the requested name before replacement.  The early checks protect
  // every input while it is read; these checks also catch a destination name
  // that changed to an input, profile, or symlink during the conversion.
  for (size_t i = 0; i < nSamples; ++i) {
    const long long channelNum = (long long)start + (long long)i * (long long)step;
    const std::string filename = std::string(argv[4]) + std::to_string(channelNum);
    if (icOutputIsInput(argv[1], filename.c_str())) {
      discardStagedOutput(outfile, stagedOutput, stageDirectory);
#ifdef ICCDEV_TELEMETRY
      failTelemetry("output_commit_failed", "commit_output");
#endif
      return EXIT_FAILURE;
    }
  }
  if ((argc > 8 && icOutputIsInput(argv[1], argv[8])) ||
      !commitStagedOutput(stagedOutput, argv[1])) {
    fprintf(stderr, "Unable to commit output %s\n", icSanitizeConsoleText(argv[1]).c_str());
    discardStagedOutput(outfile, stagedOutput, stageDirectory);
#ifdef ICCDEV_TELEMETRY
    failTelemetry("output_commit_failed", "commit_output");
#endif
    return EXIT_FAILURE;
  }
  std::error_code stageCleanupError;
  std::filesystem::remove(stageDirectory, stageCleanupError);
#ifdef ICCDEV_TELEMETRY
  if (telemetryActive) {
    finalizeMilliseconds += CIccTiffTelemetry::Since(finalizeStart);
    const double loopMilliseconds =
      readMilliseconds + packMilliseconds + writeMilliseconds;
    const std::string completedFields =
      "\"width\":" + std::to_string(f->GetWidth()) +
      ",\"height\":" + std::to_string(f->GetHeight()) +
      ",\"image_depth\":" + std::to_string(f->GetImageDepth()) +
      ",\"bits_per_sample\":" + std::to_string(f->GetBitsPerSample()) +
      ",\"sample_format\":" + std::to_string(f->GetSampleFormat()) +
      ",\"orientation\":" + std::to_string(f->GetOrientation()) +
      ",\"samples_per_pixel\":" + std::to_string(nSamples) +
      ",\"output_photometric\":" + std::to_string(outputPhotometric) +
      ",\"extra_sample_count\":" + std::to_string(nExtraSamples) +
      ",\"planar\":" + CIccTiffTelemetry::JsonString(bSep ? "separate" : "interleaved") +
      ",\"compression\":" + CIccTiffTelemetry::JsonString(bCompress ? "lzw" : "none") +
      ",\"output_tiled\":" + (tileWidth ? "true" : "false") +
      ",\"output_bigtiff\":" + (bigTiff ? "true" : "false") +
      ifdTelemetryFields +
      ",\"directories_visited\":" + std::to_string(nSamples) +
      ",\"rows_written\":" +
      (telemetryCountersValid ? std::to_string(completedOutputRows) : "null") +
      ",\"channel_rows_read\":" +
      (telemetryCountersValid ? std::to_string(successfulChannelRows) : "null") +
      ",\"logical_bytes_read\":" +
      (telemetryCountersValid ? std::to_string(logicalInputBytes) : "null") +
      ",\"logical_bytes_written\":" +
      (telemetryCountersValid ? std::to_string(logicalOutputBytes) : "null") +
      ",\"pixels_written\":" +
      (telemetryCountersValid ? std::to_string(completedOutputPixels) : "null") +
      ",\"counters_valid\":" + (telemetryCountersValid ? "true" : "false") +
      ",\"open_profile_ms\":" + CIccTiffTelemetry::Number(openProfileMilliseconds) +
      ",\"read_ms\":" + CIccTiffTelemetry::Number(readMilliseconds) +
      ",\"pack_ms\":" + CIccTiffTelemetry::Number(packMilliseconds) +
      ",\"write_ms\":" + CIccTiffTelemetry::Number(writeMilliseconds) +
      ",\"finalize_ms\":" + CIccTiffTelemetry::Number(finalizeMilliseconds) +
      ",\"loop_ms\":" + CIccTiffTelemetry::Number(loopMilliseconds) +
      ",\"logical_write_bytes_per_second\":" +
      (telemetryCountersValid && loopMilliseconds > 0.0
        ? CIccTiffTelemetry::Number(
            static_cast<double>(logicalOutputBytes) * 1000.0 / loopMilliseconds)
        : "null");
    if (!telemetry.Finish(completedFields))
      return EXIT_FAILURE;
  }
#endif

  if (!acceptedProfileSummary.empty())
    printf("%s\n", acceptedProfileSummary.c_str());

  printf("Output:            %s\n", icSanitizeConsoleText(argv[1]).c_str());
  printf("Size:              %u x %u pixels\n", f->GetWidth(), f->GetHeight());
  if (f->GetImageDepth() > 1)
    printf("ImageDepth:        %u slices\n", f->GetImageDepth());
  if (explicitRgb)
    printf("SampleFormat:      %u; Orientation: %u\n",
           f->GetSampleFormat(), f->GetOrientation());
  printf("BitsPerSample:     %u\n", f->GetBitsPerSample());
  printf("SamplesPerPixel:   %zu\n", nSamples);
  printf("Photometric:       %s (%u)\n",
         photo == PHOTO_RGB ? "RGB" :
         photo == PHOTO_SEPARATED ? "Separated" :
         photo == PHOTO_CIELAB ? "CIELab" :
         photo == PHOTO_ICCLAB ? "ICCLab" :
         photo == PHOTO_MINISWHITE ? "MinIsWhite" : "MinIsBlack", outputPhotometric);
  printf("ExtraSamples:      %u%s\n", nExtraSamples,
         explicitRgb ? " explicitly declared" :
         nExtraSamples ? " unspecified" : "");
  if (explicitRgb && nExtraSamples) {
    const size_t shown = std::min<size_t>(extraSampleValues.size(), 8u);
    for (size_t i = 0; i < shown; ++i)
      printf("  Extra sample %zu: %s (%u)\n", i + 1,
             extraSampleName(extraSampleValues[i]), extraSampleValues[i]);
    if (shown < extraSampleValues.size())
      printf("  ... %zu more extra samples (inspect output with iccTiffDump)\n",
             extraSampleValues.size() - shown);
  }
  printf("Planar:            %s\n", bSep ? "separate" : "interleaved");
  printf("Compression:       %s\n", bCompress ? "LZW" : "none");
  printf("Profile:           %s\n", destProfile ? "embedded" : "none");
  printf("Image successfully written!\n");

  // buffers and input files closed by destructors
  return 0;
}
