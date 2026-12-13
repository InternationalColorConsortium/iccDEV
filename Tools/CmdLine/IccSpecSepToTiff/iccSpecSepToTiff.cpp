/*
    File:       iccSpecSepToTiff.cpp

    Contains:   Console app to concatenate several separated spectral tiff
                files into a single tiff file optionally including an
                embedded profile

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
#include <filesystem>
#include <iostream>
#include <vector>
#include <memory>
#include <limits>
#include <new>
#include <random>
#include <string>
#include <system_error>
#if !defined(_WIN32)
#include <fcntl.h>
#include <unistd.h>
#endif
#include "IccCmm.h"
#include "IccUtil.h"
#include "IccDefs.h"
#include "IccApplyBPC.h"
#include "TiffImg.h"
#include "IccCmdLineUtil.h"
#include "IccSameFile.h"
#include "IccProfLibVer.h"
#include "IccTiffTelemetry.h"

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

  fprintf(stream, "iccSpecSepToTiff built with IccProfLib version " ICCPROFLIBVER "\n");
  fprintf(stream, "libtiff: %s\n\n", icTiffRuntimeVersion().c_str());
  fprintf(stream, "Usage:\n");
  fprintf(stream, "  %s {--ifd N} {--tiles WIDTH HEIGHT} {--bigtiff} output compress sep infile_prefix start end incr [profile]\n", safeName.c_str());
  fprintf(stream, "  %s -h | --help\n", safeName.c_str());
  fprintf(stream, "  %s --version\n\n", safeName.c_str());
  fprintf(stream, "  Conversion options may appear before or after positional arguments; help/version must be used alone.\n");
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
  fprintf(stream, "  Every input must be a matching single-channel grayscale TIFF.\n");
  fprintf(stream, "  Inputs may be stripped or tiled; tiled samples support 8, 16, or 32 bits.\n");
  fprintf(stream, "  --tiles dimensions must be positive multiples of 16; default output is stripped.\n");
  fprintf(stream, "  --bigtiff selects BigTIFF output; default output is classic TIFF.\n");
  fprintf(stream, "  --ifd N selects one main-chain IFD (0..4095) in every input; default is 0.\n");
  fprintf(stream, "  Other main IFDs and SubIFDs are not included in the output.\n");
  fprintf(stream, "  An optional profile must be conformant and match SamplesPerPixel.\n\n");

  fprintf(stream, "Limits:\n");
  fprintf(stream, "  SamplesPerPixel is limited to 65535 channels by the TIFF field.\n");
  fprintf(stream, "  ICC profile data is limited to 4294967295 bytes.\n");
  fprintf(stream, "  TIFF width and height are limited to 32-bit unsigned values.\n");
  fprintf(stream, "  LZW output supports 8, 16, or 32 bits per sample.\n");
  fprintf(stream, "  Inputs stay open concurrently; the OS open-file limit may be lower.\n\n");
#ifdef ICCDEV_TELEMETRY
  CIccTiffTelemetry::Help(stream);
#endif
}

//===================================================

static void PrintVersion()
{
  printf("iccSpecSepToTiff " ICCPROFLIBVER "\n");
  printf("libtiff: %s\n", icTiffRuntimeVersion().c_str());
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
                                               size_t nSamples,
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

  char colorSpace[64];
  char pcs[64];
  char spectralPcs[64];

  sigToText(header.colorSpace, colorSpace, sizeof(colorSpace));
  sigToText(header.pcs, pcs, sizeof(pcs));
  sigToText(header.spectralPCS, spectralPcs, sizeof(spectralPcs));

  // TIFF samples describe the profile's A-side data colour space, not its PCS.
  icUInt32Number dataSamples = icGetSpaceSamples((icColorSpaceSignature)header.colorSpace);
  if (!dataSamples || dataSamples != nSamples) {
    fprintf(stderr, "Profile %s data color-space samples (%u, %s) do not match TIFF SamplesPerPixel (%zu).\n",
            icSanitizeConsoleText(profilePath).c_str(),
            (unsigned int)dataSamples, colorSpace, nSamples);
    return false;
  }

  formatAcceptedSummary(acceptedSummary,
                        "ICC profile accepted: %s, status=conformant, data=%s, PCS=%s, spectralPCS=%s, TIFFSamples=%zu",
                        icSanitizeConsoleText(profilePath).c_str(), colorSpace, pcs, spectralPcs, nSamples);
  return true;
}

static bool readValidateProfile(const char *profilePath,
                                size_t nSamples,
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

  if (!validateProfileSampleCompatibility(profileForSamples, nSamples, profilePath,
                                          acceptedSummary))
    return false;

  dataSpace = (icColorSpaceSignature)profileForSamples->m_Header.colorSpace;
  return true;
}

//===================================================

// Write inside a new sibling directory so TIFFOpen(..., "w") cannot truncate a
// previous result.  Creating the directory is exclusive; its child name is
// unique to this run, and the final rename stays on the destination volume.
static bool createStagedOutputPath(const char *requested, std::filesystem::path &directory,
                                   std::filesystem::path &staged)
{
  const std::filesystem::path output(requested);
  const std::filesystem::path parent = output.has_parent_path() ? output.parent_path() : ".";
#if defined(_WIN32)
  // create_directory is exclusive; use an unpredictable name so another user
  // cannot readily insert a file into the new directory before TIFFOpen.
  std::random_device random;
  const uint64_t nonce = (static_cast<uint64_t>(random()) << 32) | random();
  for (unsigned int attempt = 0; attempt < 100; ++attempt) {
    const auto candidate = parent / (".iccdev-specsep-" + std::to_string(nonce) +
                                     "-" + std::to_string(attempt));
    std::error_code error;
    if (std::filesystem::create_directory(candidate, error)) {
      directory = candidate;
      staged = directory / "output.tif";
      return true;
    }
    if (error && error != std::errc::file_exists)
      return false;
  }
  return false;
#else
  // mkdtemp atomically creates the sibling directory with mode 0700.
  const std::string pattern = (parent / ".iccdev-specsep-XXXXXX").string();
  std::vector<char> name(pattern.begin(), pattern.end());
  name.push_back('\0');
  if (!mkdtemp(name.data()))
    return false;
  directory = name.data();
  staged = directory / "output.tif";
  return true;
#endif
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
  const int minargs = 8; // argc = 8 without profile, 9 with profile
#ifdef ICCDEV_TELEMETRY
  CIccTiffTelemetry telemetry;
#else
  for (int arg = 1; arg < argc; ++arg) {
    if (icRejectTiffTelemetryOption(argv[arg]))
      return -1;
  }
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
    PrintVersion();
    return 0;
  }
  unsigned int tileWidth = 0, tileHeight = 0;
  unsigned int inputIfd = 0;
  bool hasIfdOption = false;
  bool bigTiff = false;
  std::vector<char*> positional;
  if (argc)
    positional.push_back(argv[0]);
  int arg = 1;
  while (arg < argc) {
#ifdef ICCDEV_TELEMETRY
    int telemetryResult = telemetry.ParseOption(arg, argc, argv);
    if (telemetryResult < 0)
      return -1;
    if (telemetryResult > 0) {
      arg++;
      continue;
    }
#endif
    if (!strcmp(argv[arg], "--ifd")) {
      if (hasIfdOption || arg + 1 >= argc ||
          !parseIfdArg(argv[arg + 1], inputIfd)) {
        fprintf(stderr, "Invalid --ifd index (expected 0..4095)\n");
        return -1;
      }
      hasIfdOption = true;
      ++arg;
    }
    else if (!strcmp(argv[arg], "--tiles")) {
      int w = 0, h = 0;
      if (tileWidth || arg + 2 >= argc ||
          !parseIntArg(argv[arg + 1], w) || !parseIntArg(argv[arg + 2], h) ||
          w <= 0 || h <= 0 || w % 16 || h % 16) {
        fprintf(stderr, "Invalid --tiles dimensions (expected positive multiples of 16)\n");
        return -1;
      }
      tileWidth = static_cast<unsigned int>(w);
      tileHeight = static_cast<unsigned int>(h);
      arg += 2;
    }
    else if (!strcmp(argv[arg], "--bigtiff")) {
      if (bigTiff) {
        fprintf(stderr, "Duplicate --bigtiff option\n");
        return -1;
      }
      bigTiff = true;
    }
    else if (!strcmp(argv[arg], "--help") || !strcmp(argv[arg], "-h") ||
             !strcmp(argv[arg], "--version")) {
      fprintf(stderr, "%s must be used alone\n", argv[arg]);
      return EXIT_FAILURE;
    }
    else if (argv[arg][0] == '-' && argv[arg][1] == '-') {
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
    // -h/--help above is the only route to Usage() on stdout.  Preserve the
    // legacy -1 return (process status 255) for this positional-error path.
    if (argc < minargs)
      fprintf(stderr, "Missing arguments: expected 7 or 8, received %d.\n",
              argc > 0 ? argc - 1 : 0);
    else
      fprintf(stderr, "Unexpected extra argument: %s\n",
              icSanitizeConsoleText(argv[9]).c_str());

    // argc==0 is legal for execve, and Usage() runs strrchr() on the name before
    // anything else can reject it, so substitute the tool's own name there.
    Usage(stderr, argc > 0 ? argv[0] : "iccSpecSepToTiff");
    return -1;
  }

  bool bCompress = false;
  bool bSep = false;

  if (!parseBoolArg(argv[2], bCompress) || !parseBoolArg(argv[3], bSep)) {
    fprintf(stderr, "Invalid boolean value for compress or sep: %s, %s\n",
            icSanitizeConsoleText(argv[2]).c_str(),
            icSanitizeConsoleText(argv[3]).c_str());
    return -1;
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
    return -1;
  }

  if (step == 0) {
    fprintf(stderr, "Error: increment cannot be zero.\n");
    return -1;  // Exit the program with an error code
  }

  // we do allow end < start, when step is negative
  long long range = (long long)end - (long long)start;

  if ( ((range < 0) && (step > 0))
    || ((range > 0) && (step < 0)) ) {
    fprintf(stderr, "Bad steps values would overflow: %d, %d, %d\n", start, end, step);
    return -1;
  }

  long long absRange = range < 0 ? -range : range;
  long long absStep = step < 0 ? -(long long)step : (long long)step;

  if (absRange % absStep) {
    fprintf(stderr, "Invalid channel range specified: increment does not land on end: %d, %d, %d\n",
            start, end, step);
    return -1;
  }

  size_t nSamples = (size_t)(absRange / absStep) + 1;

  if (nSamples < 1 ||
      nSamples > (size_t)std::numeric_limits<icUInt16Number>::max()) {
    fprintf(stderr, "Invalid sample count specified: %d, %d, %d\n", start, end, step);
    return -1;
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
      return -1;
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
    return -1;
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

  // Each tiled input keeps one decoded tile band until the conversion ends.
  // Give Open() the remaining budget for a stable input path and reject a band
  // that exceeds it. A path replaced between metadata and pixel opens can
  // briefly allocate against stale layout information before the post-open
  // layout check rejects it; same-handle preflight is follow-up work.
  // The default remains 256 MiB; trusted large conversions can
  // deliberately raise the shared budget with ICCDEV_TIFF_MAX_DECODE_MIB.
  unsigned int maxInputTileBandBytes = 0;
  if (!CTiffImg::GetDefaultDecodeBufferLimit(maxInputTileBandBytes)) {
    fprintf(stderr, "Invalid ICCDEV_TIFF_MAX_DECODE_MIB value\n");
    return -1;
  }
  unsigned int remainingInputTileBandBytes = maxInputTileBandBytes;

  // open ALL input files
  std::vector<CTiffImg> infile;
  try {
    infile.resize(nSamples);
  }
  catch (const std::bad_alloc &) {
    fprintf(stderr, "Unable to allocate input state for %zu channels.\n", nSamples);
    return -1;
  }

  for (size_t i=0; i<nSamples; i++) {
    long long channelNum = (long long)start + (long long)i * (long long)step;
    std::string filename = std::string(argv[4]) + std::to_string(channelNum);
    // #2692: every separation is still open and unread when outfile.Create()
    // truncates argv[1] below, so an output naming one of them faulted inside
    // libtiff on the first read.  Checked per channel, since the names are only
    // built here.
    if (icOutputIsInput(argv[1], filename.c_str()))
      return -1;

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
      return -1;
    }
    const unsigned int mainIfdCount = metadata.GetDirectoryCount();
    if (!mainIfdCount) {
      fprintf(stderr,
              "Cannot inventory main TIFF IFDs in %s (malformed chain or more than 4096 IFDs)\n",
              icSanitizeConsoleText(filename).c_str());
#ifdef ICCDEV_TELEMETRY
      failTelemetry("input_ifd_inventory_failed", "inventory_input_ifds");
#endif
      return -1;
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
      return -1;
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
      return -1;
    }
    const unsigned int inputDecodeBufferBytes =
      inputIsTiled ? remainingInputTileBandBytes : maxInputTileBandBytes;
    if (!infile[i].Open(filename.c_str(), false, inputIfd,
                        inputDecodeBufferBytes)) {
      fprintf(stderr, "Cannot open input %s at main IFD %u for pixels\n",
              icSanitizeConsoleText(filename).c_str(), inputIfd);
#ifdef ICCDEV_TELEMETRY
      failTelemetry("input_ifd_pixel_open_failed", "open_input_pixels");
#endif
      return -1;
    }
    const unsigned int tileBandSize = infile[i].GetTileBandSize();
    if (infile[i].IsTiled() != inputIsTiled ||
        tileBandSize > remainingInputTileBandBytes) {
      fprintf(stderr, "Input %s changed TIFF storage layout during open\n",
              icSanitizeConsoleText(filename).c_str());
#ifdef ICCDEV_TELEMETRY
      failTelemetry("input_layout_changed", "open_input_pixels");
#endif
      return -1;
    }
    remainingInputTileBandBytes -= tileBandSize;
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
      return -1;
    }

    const unsigned int photometric = infile[i].GetTiffPhotometric();
    if (photometric == PHOTOMETRIC_PALETTE) {
      fprintf(stderr, "input %s is a palette based file\n",
              icSanitizeConsoleText(filename).c_str());
      return -1;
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
      return -1;
    }

    // The resolution unit belongs in this check alongside the resolution values it
    // qualifies: 300 pixels/inch and 300 pixels/cm are the same two numbers describing
    // images of different physical size, so comparing only GetXRes()/GetYRes() accepted
    // a channel set that does not actually share a format (#2220).
    if (i && (infile[i].GetWidth() != infile[0].GetWidth() ||
      infile[i].GetHeight() != infile[0].GetHeight() ||
      infile[i].GetBitsPerSample() != infile[0].GetBitsPerSample() ||
      infile[i].GetTiffPhotometric() != infile[0].GetTiffPhotometric() ||
      infile[i].GetXRes() != infile[0].GetXRes() ||
      infile[i].GetYRes() != infile[0].GetYRes() ||
      infile[i].GetResolutionUnit() != infile[0].GetResolutionUnit())) {
        fprintf(stderr, "input %s does not have same format as other files\n",
                icSanitizeConsoleText(filename).c_str());
        return -1;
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

  size_t bytePerLine = f->GetBytesPerLine();
  
  bool invert = false;
  if (f->GetTiffPhotometric() == PHOTOMETRIC_MINISWHITE)
    invert = true;
  else if (f->GetTiffPhotometric() != PHOTOMETRIC_MINISBLACK) {
    fprintf(stderr, "Input photometric interpretation must be MinIsWhite or MinIsBlack\n");
    return -1;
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
    return -1;
  }

  if (f->GetBitsPerSample() % 8) {
    fprintf(stderr, "Input bits per sample must be byte aligned: %u\n", f->GetBitsPerSample());
    return -1;
  }

  size_t bytesPerSample = f->GetBitsPerSample()/8;
  size_t inputSize = 0;
  size_t outSize = 0;
  size_t outWidthSize = 0;

  if (!checkedSizeProduct(bytePerLine, nSamples, inputSize) ||
      !checkedSizeProduct(f->GetWidth(), bytesPerSample, outWidthSize) ||
      !checkedSizeProduct(outWidthSize, nSamples, outSize)) {
    fprintf(stderr, "Image row size is too large\n");
    return -1;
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
    return -1;
  }
  icUInt8Number *inbuf = inbufffer.get();
  icUInt8Number *outbuf = outbuffer.get();

#ifdef ICCDEV_TELEMETRY
  if (telemetryActive) {
    std::string geometry =
      "\"width\":" + std::to_string(f->GetWidth()) +
      ",\"height\":" + std::to_string(f->GetHeight()) +
      ",\"bits_per_sample\":" + std::to_string(f->GetBitsPerSample()) +
      ",\"samples_per_pixel\":" + std::to_string(nSamples) +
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
      return -1;
  }
#endif

  float xRes = f->GetXRes();
  float yRes = f->GetYRes();

  if (xRes<1)
    xRes = 72;
  if (yRes<1)
    yRes = 72;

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
    if (!readValidateProfile(argv[8], nSamples, destProfile, destProfileLength,
                             dataSpace, acceptedProfileSummary))
      return -1;
  }

#ifdef ICCDEV_TELEMETRY
  if (telemetryActive)
    openProfileMilliseconds = CIccTiffTelemetry::Since(openProfileStart);
  if (telemetryActive)
    telemetry.SetStage("create_output");
#endif

  CTiffImg outfile;
  unsigned int photo = PHOTO_MINISBLACK;
  unsigned int nExtraSamples = nSamples > 1 ? (unsigned int)nSamples - 1 : 0;
  if (dataSpace == icSigRgbData || dataSpace == icSigCmykData) {
    photo = dataSpace == icSigRgbData ? PHOTO_RGB : PHOTO_SEPARATED;
    nExtraSamples = 0;
  }

  // xRes/yRes above are copied straight from the input, so the input's unit has to be
  // carried across with them.  Leaving it to default meant a centimetre-based source
  // produced an output with no RESOLUTIONUNIT tag at all, which every reader takes as
  // inches -- the same numbers, a physical size 2.54x off (#2220).
  //
  // #2692: the optional profile in argv[8] is an input as well.
  if (argc > 8 && icOutputIsInput(argv[1], argv[8]))
    return -1;

  // The requested destination keeps Create()'s regular-file/no-symlink policy.
  // The staged child is written separately, so any later failure leaves the
  // requested file untouched, whether it existed or not.
  if (!canReplaceRequestedOutput(argv[1])) {
    fprintf(stderr, "Unable to create %s (output must be a writable regular non-symlink file)\n",
            icSanitizeConsoleText(argv[1]).c_str());
#ifdef ICCDEV_TELEMETRY
    failTelemetry("output_create_failed", "create_output");
#endif
    return -1;
  }
  std::filesystem::path stageDirectory, stagedOutput;
  if (!createStagedOutputPath(argv[1], stageDirectory, stagedOutput)) {
    fprintf(stderr, "Unable to stage output for %s\n", icSanitizeConsoleText(argv[1]).c_str());
#ifdef ICCDEV_TELEMETRY
    failTelemetry("output_stage_failed", "create_output");
#endif
    return -1;
  }
  if (!outfile.Create(stagedOutput.string().c_str(), f->GetWidth(), f->GetHeight(), f->GetBitsPerSample(), photo,
                     (unsigned int)nSamples, nExtraSamples, xRes, yRes, bCompress, bSep,
                     f->GetResolutionUnit(), tileWidth, tileHeight, bigTiff)) {
    fprintf(stderr, "Unable to create %s\n", icSanitizeConsoleText(argv[1]).c_str());
    discardStagedOutput(outfile, stagedOutput, stageDirectory);
#ifdef ICCDEV_TELEMETRY
    failTelemetry("output_create_failed", "create_output");
#endif
    return -1;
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
      return -1;
    }
  }

#ifdef ICCDEV_TELEMETRY
  if (telemetryActive)
    telemetry.SetStage("read_pack_write");
#endif
  for (unsigned int i=0; i<f->GetHeight(); i++) {
    icUInt8Number *sptr, *tptr;
#ifdef ICCDEV_TELEMETRY
    double readStart = telemetryActive ? CIccTiffTelemetry::Now() : 0.0;
#endif
    for (size_t j=0; j<nSamples; j++) {
      sptr = inbuf + j*bytePerLine;
      if (!infile[j].ReadLine(sptr)) {
        fprintf(stderr, "Error reading line %u of file %zu\n", i, j);
#ifdef ICCDEV_TELEMETRY
        if (telemetryActive) {
          readMilliseconds += CIccTiffTelemetry::Since(readStart);
          failTelemetry("input_read_failed", "read_channel_rows");
        }
#endif
        discardStagedOutput(outfile, stagedOutput, stageDirectory);
        return -1;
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
      fprintf(stderr, "Error writing line %u to %s\n", i,
              icSanitizeConsoleText(argv[1]).c_str());
#ifdef ICCDEV_TELEMETRY
      if (telemetryActive) {
        writeMilliseconds += CIccTiffTelemetry::Since(writeStart);
        failTelemetry("output_write_failed", "write_row");
      }
#endif
      discardStagedOutput(outfile, stagedOutput, stageDirectory);
      return -1;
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
    return -1;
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
      return -1;
    }
  }
  if ((argc > 8 && icOutputIsInput(argv[1], argv[8])) ||
      !commitStagedOutput(stagedOutput, argv[1])) {
    fprintf(stderr, "Unable to commit output %s\n", icSanitizeConsoleText(argv[1]).c_str());
    discardStagedOutput(outfile, stagedOutput, stageDirectory);
#ifdef ICCDEV_TELEMETRY
    failTelemetry("output_commit_failed", "commit_output");
#endif
    return -1;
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
      ",\"bits_per_sample\":" + std::to_string(f->GetBitsPerSample()) +
      ",\"samples_per_pixel\":" + std::to_string(nSamples) +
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
      return -1;
  }
#endif

  if (!acceptedProfileSummary.empty())
    printf("%s\n", acceptedProfileSummary.c_str());

  printf("Output:            %s\n", icSanitizeConsoleText(argv[1]).c_str());
  printf("Size:              %u x %u pixels\n", f->GetWidth(), f->GetHeight());
  printf("BitsPerSample:     %u\n", f->GetBitsPerSample());
  printf("SamplesPerPixel:   %zu\n", nSamples);
  printf("Planar:            %s\n", bSep ? "separate" : "interleaved");
  printf("Compression:       %s\n", bCompress ? "LZW" : "none");
  printf("Profile:           %s\n", destProfile ? "embedded" : "none");
  printf("Image successfully written!\n");

  // buffers and input files closed by destructors
  return 0;
}
