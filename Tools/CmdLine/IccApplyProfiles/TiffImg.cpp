/*
    File:       TiffImg.cpp

    Contains:   Implementation of the CTiffImg class.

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
// -Initial implementation by Max Derhak 5-15-2003
//
//////////////////////////////////////////////////////////////////////

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cerrno>
#include <algorithm>
#include <memory>
#include <new>
#include <limits>
#include <climits>   // INT64_MAX, for the raw IFD offset bound
#include "TiffImg.h"
#include "IccFileUtil.h"  // icSanitizeConsoleText - #2406
#include <cstdarg>

// #2406: libtiff routes every diagnostic through a handler that prints the
// "module" string and the formatted message straight to stderr.  Every
// TIFFError() call in this file passes the FILE PATH as that module string, and
// libtiff raises its own "TIFFOpen: <path>: No such file or directory." the same
// way -- so a path carrying ESC reproduced CSI/OSC payloads on the terminal.
// Sanitizing the argument at each call site would have left libtiff's internal
// message raw; the handler is the one place both meet.
//
// The format mirrors libtiff's own unix handlers exactly ("module: ", the
// message, then ".\n", with "Warning, " prefixed for warnings), so output is
// unchanged for the ASCII paths every existing test uses -- only control and
// non-ASCII bytes render differently, which is the defect.
//
// Installed for every consumer of this file rather than in one tool's main():
// iccApplyProfiles, iccSpecSepToTiff and iccTiffDump all compile TiffImg.cpp and
// all three leaked through these same sites.
static void icTiffSanitizedErrorHandler(const char* module, const char* fmt, va_list ap)
{
  char msg[1024];
  vsnprintf(msg, sizeof(msg), fmt, ap);
  if (module != NULL)
    fprintf(stderr, "%s: ", icSanitizeConsoleText(module).c_str());
  fprintf(stderr, "%s.\n", icSanitizeConsoleText(msg).c_str());
}

static void icTiffSanitizedWarningHandler(const char* module, const char* fmt, va_list ap)
{
  char msg[1024];
  vsnprintf(msg, sizeof(msg), fmt, ap);
  if (module != NULL)
    fprintf(stderr, "%s: ", icSanitizeConsoleText(module).c_str());
  fprintf(stderr, "Warning, %s.\n", icSanitizeConsoleText(msg).c_str());
}

namespace {
// A file-scope object so the handlers are in place before main() runs, whichever
// of the three tools is linking this file.  TIFFSetErrorHandler is a plain
// function-pointer assignment, so there is no static-initialisation-order
// dependency here.
struct IccTiffSanitizedHandlers {
  IccTiffSanitizedHandlers()
  {
    TIFFSetErrorHandler(icTiffSanitizedErrorHandler);
    TIFFSetWarningHandler(icTiffSanitizedWarningHandler);
  }
};
const IccTiffSanitizedHandlers g_icTiffSanitizedHandlers;
}

// The output-destination check below needs GetFileAttributesA() on Windows and
// lstat()/errno on POSIX (#2242).  <windows.h> is pulled in here, in the shared
// TU, rather than in either tool: iccSpecSepToTiff and iccApplyProfiles both
// reach the destination through this file's CTiffImg::Create(), so a tool-local
// copy would harden one caller and leave the other.
//
// NOMINMAX alone is NOT sufficient here, and getting this wrong breaks the
// build rather than the behaviour.  <windows.h> defines min()/max() as
// function-like macros, and this TU already used three names they capture --
// kMaxTiffSamples and checkedUInt32's std::numeric_limits<>::max() below, and
// the std::max() in Open()'s strip sizing.  The guard only suppresses them if
// it is seen before the FIRST inclusion of <windows.h>, and that can arrive
// transitively through "TiffImg.h" above, at which point the #define lands too
// late and the include guard makes our own #include a no-op.  MSVC then reports
// C4003 "not enough arguments for function-like macro invocation 'max'" plus
// C2589/C2059 at each of the three sites.  Undefining the macros after the
// include is what actually guarantees it -- the same belt-and-braces pairing
// used at IccXML/IccLibXML/IccUtilXml.cpp:75-88, which needs it for the same
// reason.  (IccProfLib/IccTagBasic.cpp:1669 solves the same collision the other
// way, by writing the call as "(std::numeric_limits<T>::max)()".)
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
#else
#include <sys/stat.h>
#endif


#if false && defined(_DEBUG)
#undef THIS_FILE
static char THIS_FILE[]=__FILE__;
#define new DEBUG_NEW
#endif

// Wrap this translation unit in the iccDEV namespace under the library-wide
// USEICCDEVNAMESPACE convention (see IccArrayFactory.cpp / IccTagFactory.cpp,
// and the sibling guard in IccTagEmbedIcc.cpp / IccTagJson.cpp). This localizes
// the file-local anonymous namespace below (the #1204 bounds-checking helpers
// kMaxTiffSamples / checkedUInt32 / calcBytesPerLine / canCreateRegularOutput)
// so it documents as iccDEV::anonymous_namespace{TiffImg.cpp} instead of a
// top-level anonymous_namespace{} (issue #1428). The macro is off in the default
// build, so this is compiled away there and only the Doxygen pass / namespace-
// enabled builds see the wrapper; behaviour and linkage are unchanged either way
// (the helpers keep internal linkage from the anonymous namespace regardless).
#ifdef USEICCDEVNAMESPACE
namespace iccDEV {
#endif

std::string icTiffRuntimeVersion()
{
  const char *version = TIFFGetVersion();
  if (!version)
    return "unknown";
  const char *end = version;
  while (*end && *end != '\r' && *end != '\n')
    ++end;
  return std::string(version, end);
}

void icPrintTiffRuntimeNotice(FILE *stream)
{
  const char *notice = TIFFGetVersion();
  if (!notice) {
    fputs("libtiff: unknown\n", stream);
    return;
  }
  fputs(notice, stream);
  const size_t length = strlen(notice);
  if (!length || notice[length - 1] != '\n')
    fputc('\n', stream);
}

unsigned int icTiffOutputPhoto(icColorSpaceSignature space)
{
  switch (space) {
  case icSigRgbData:
    return PHOTO_RGB;
  case icSigCmykData:
    return PHOTO_SEPARATED;
  case icSigLabData:
    return PHOTO_ICCLAB;
  default:
    // A band count alone does not establish RGB primaries or printing inks.
    return PHOTO_MINISBLACK;
  }
}

namespace {

const icUInt16Number kMaxTiffSamples = std::numeric_limits<icUInt16Number>::max();

bool checkedUInt32(icUInt64Number value, unsigned int &result)
{
  if (value > static_cast<icUInt64Number>(std::numeric_limits<unsigned int>::max()))
    return false;

  result = static_cast<unsigned int>(value);
  return true;
}

bool checkedUInt32Product(unsigned int a, unsigned int b, unsigned int &result)
{
  return checkedUInt32(static_cast<icUInt64Number>(a) * b, result);
}

const unsigned int kDefaultTiffDecodeBufferBytes = std::numeric_limits<unsigned int>::max();
// libtiff's STRIP_SIZE_DEFAULT: the strip size DefaultRowsPerStrip() aims for.
const uint64_t kDefaultStripBytes = 8192;
// Without a full depth-group cache, each source tile is decoded once per Z
// slice. Keep that fallback a small constant factor of the output size.
const unsigned int kMaxUncachedDepthTileSlices = 8;
const char *const kTiffDecodeBufferEnv = "ICCDEV_TIFF_MAX_DECODE_MIB";

// A zero API argument means no policy cap beyond the 32-bit buffer interface.
// Callers that need a smaller containment budget can pass an exact byte limit;
// command-line invocations can select the same policy through the environment.
bool resolveDecodeBufferLimit(unsigned int requested, unsigned int &resolved)
{
  if (requested) {
    resolved = requested;
    return true;
  }

  const char *value = std::getenv(kTiffDecodeBufferEnv);
  if (!value) {
    resolved = kDefaultTiffDecodeBufferBytes;
    return true;
  }
  if (!*value)
    return false;
  for (const char *p = value; *p; ++p) {
    if (*p < '0' || *p > '9')
      return false;
  }

  errno = 0;
  char *end = NULL;
  const unsigned long long mib = std::strtoull(value, &end, 10);
  if (errno == ERANGE || !end || *end || !mib ||
      mib > std::numeric_limits<unsigned int>::max() / (1024u * 1024u))
    return false;
  return checkedUInt32(mib * 1024ull * 1024ull, resolved);
}

#if defined(_WIN32)
// Win32 resolves the reserved DOS device names (CON, PRN, AUX, NUL, COM1-9,
// LPT1-9) anywhere on a path, with any extension and with trailing spaces
// ignored -- "NUL", "NUL.tif" and "dir\\NUL " all open the null device rather
// than creating a file.  GetFileAttributesA() reports INVALID_FILE_ATTRIBUTES
// for them, which the caller below would otherwise read as "nothing there yet,
// go ahead", so the name has to be rejected before the attribute query.  This
// is the Windows counterpart of the POSIX S_ISREG() arm refusing /dev/null.
bool isWindowsDevicePath(const char *path)
{
  const char *name = path;

  // "C:NUL" is drive-*relative*: it names NUL in the current directory of drive
  // C:, and Win32 resolves it to the null device just as "NUL" does.  The
  // basename scan below stops at ':', so with the drive prefix left on, the
  // scan ends at length 1 and the device name is never compared -- the path
  // would be approved and written to the null device.  Strip the prefix first.
  if (name[0] && name[1] == ':' &&
      ((name[0] >= 'A' && name[0] <= 'Z') || (name[0] >= 'a' && name[0] <= 'z')))
    name += 2;

  for (const char *p = name; *p; p++) {
    if (*p == '\\' || *p == '/')
      name = p + 1;
  }

  size_t length = 0;
  while (name[length] && name[length] != '.' && name[length] != ':')
    length++;
  while (length && name[length - 1] == ' ')
    length--;

  switch (length) {
  case 3:
    return (_strnicmp(name, "CON", 3) == 0 ||
            _strnicmp(name, "PRN", 3) == 0 ||
            _strnicmp(name, "AUX", 3) == 0 ||
            _strnicmp(name, "NUL", 3) == 0);
  case 4:
    return name[3] >= '1' && name[3] <= '9' &&
           (_strnicmp(name, "COM", 3) == 0 ||
            _strnicmp(name, "LPT", 3) == 0);
  // CONIN$/CONOUT$ are reserved console devices too, and match neither of the
  // length-3/4 forms above.
  case 6:
    return _strnicmp(name, "CONIN$", 6) == 0;
  case 7:
    return _strnicmp(name, "CONOUT$", 7) == 0;
  default:
    return false;
  }
}
#endif

// Decide whether TIFFOpen(szFname, "w") may be allowed to truncate szFname.
//
// The check already refused a directory, a FIFO and a device, but it used
// stat(), which follows symbolic links -- so a destination that was a symlink
// to a regular file was approved and the *link target* was truncated and
// rewritten (#2242).  lstat() inspects the link itself, so a symlink is no
// longer a regular file and is refused, whether or not its target exists.
//
// Any stat() failure previously meant "permit".  Only ENOENT means the path is
// genuinely free, so that is the only failure that still permits; anything else
// (EACCES, ENOTDIR, ELOOP on an intermediate component) is refused here instead
// of being handed to TIFFOpen().
//
// Scope, measured rather than assumed: relative to the previous behaviour this
// changes symlink destinations only.  Absent, regular, directory, FIFO and
// device destinations all resolve exactly as before.  A *hard* link is still
// accepted -- it is indistinguishable from the regular file it is a name for --
// and the lstat()/TIFFOpen() pair is still two syscalls, so a destination that
// is replaced between them is not covered.  Both limits are recorded in the
// tool Readmes; neither is a regression introduced here.
bool canCreateRegularOutput(const char* szFname, [[maybe_unused]] const wchar_t *widePath=nullptr)
{
  // TIFFOpen() survives a null path (libtiff reports "Bad address"), so this is
  // a diagnostic tidy-up rather than a crash fix: it lets the caller fail with
  // the destination message instead of a libtiff errno string.
  if (!szFname || !szFname[0])
    return false;

#if defined(_WIN32)
  if (isWindowsDevicePath(szFname))
    return false;

  DWORD attributes = widePath ? GetFileAttributesW(widePath) : GetFileAttributesA(szFname);
  if (attributes == INVALID_FILE_ATTRIBUTES) {
    DWORD error = GetLastError();
    return error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND;
  }

  // Refusing every reparse point is too broad.  FILE_ATTRIBUTE_REPARSE_POINT is
  // also set on OneDrive Files On-Demand placeholders (IO_REPARSE_TAG_CLOUD*),
  // Windows dedup stubs (IO_REPARSE_TAG_DEDUP) and WOF-compressed files -- all
  // ordinary files that happen to be backed indirectly, and all of which the
  // tool wrote to happily before this change.  Only *name surrogates*
  // (IO_REPARSE_TAG_SYMLINK and IO_REPARSE_TAG_MOUNT_POINT) redirect the write
  // to another path, which is what #2242 is about, so discriminate on the
  // reparse tag rather than on the attribute bit.  The tag is only reachable
  // through FindFirstFile's dwReserved0; szFname cannot contain a wildcard
  // here, because GetFileAttributes above would have failed with
  // ERROR_INVALID_NAME and returned already.
  if (attributes & FILE_ATTRIBUTE_REPARSE_POINT) {
    WIN32_FIND_DATAA findData;
    WIN32_FIND_DATAW wideData;
    HANDLE hFind = widePath ? FindFirstFileW(widePath, &wideData) : FindFirstFileA(szFname, &findData);
    if (hFind == INVALID_HANDLE_VALUE)
      return false;

    DWORD reparseTag = widePath ? wideData.dwReserved0 : findData.dwReserved0;
    FindClose(hFind);

    if (IsReparseTagNameSurrogate(reparseTag))
      return false;
  }

  return (attributes & (FILE_ATTRIBUTE_DEVICE | FILE_ATTRIBUTE_DIRECTORY)) == 0;
#else
  struct stat st;
  if (lstat(szFname, &st) != 0)
    return errno == ENOENT;

  return S_ISREG(st.st_mode);
#endif
}

TIFF *openTiffPath(const char *name, [[maybe_unused]] const wchar_t *widePath, const char *mode)
{
#ifdef _WIN32
  if (widePath)
    return TIFFOpenW(widePath, mode);
#endif
  return TIFFOpen(name, mode);
}

bool calcBytesPerLine(unsigned int width, unsigned int bitsPerSample,
                      unsigned int samples, unsigned int &bytesPerLine)
{
  if (!width || !bitsPerSample || !samples)
    return false;

  icUInt64Number bitsPerLine = static_cast<icUInt64Number>(width) *
                               bitsPerSample * samples;
  icUInt64Number bytes = bitsPerLine / 8;

  if (bitsPerLine % 8)
    bytes++;

  return checkedUInt32(bytes, bytesPerLine);
}

// The ExtraSamples count and values as the FILE stores them, read straight out
// of the selected IFD.
//
// libtiff cannot answer this.  When the photometric model plus the stored
// ExtraSamples do not account for SamplesPerPixel it repairs the directory in memory
// and overwrites the count IN PLACE, leaving the field marked present, so every
// libtiff getter -- plain or Defaulted -- returns the repaired figure and the stored
// one is gone.  Measured on a 6-sample MinIsBlack file storing ExtraSamples [0]:
// tiffdump shows "ExtraSamples (338) SHORT (3) 1<0>" while tiffinfo and iccTiffDump
// both report 5, so a repaired file and an honest 5-extra file produced byte-identical
// dumps (#2386).
//
// Reading tag 338's own count field is the only way to tell them apart. Its
// SHORT values can be inline or stored at an offset, and libtiff can repair
// the effective tag in memory. Read through the existing TIFF handle's I/O
// callbacks so the stored tag belongs to the same file as the decoded pixels.
//
// Read the selected directory in classic TIFF or BigTIFF without relying on
// libtiff's repaired ExtraSamples count.
//
// The return value is true only when tag 338 was found and its count read.
// presence separates the two false cases: Absent after a complete scan of the
// entries, Unknown when the directory could not be read.  libtiff's own
// field-present bit cannot make that distinction, because it also reports the
// obsolete Matteing tag (32995), which libtiff folds into ExtraSamples.
bool readStoredExtraSamples(TIFF *tif, icUInt16Number &nStored,
                            std::vector<icUInt16Number> &storedValues,
                            bool &valuesKnown,
                            CTiffImg::ExtraSamplesTagPresence &presence,
                            bool &positionRestored,
                            uint64_t directoryOffset)
{
  nStored = 0;
  storedValues.clear();
  valuesKnown = false;
  presence = CTiffImg::ExtraSamplesTagUnknown;
  positionRestored = false;
  if (!tif)
    return false;

  const TIFFReadWriteProc readProc = TIFFGetReadProc(tif);
  const TIFFSeekProc seekProc = TIFFGetSeekProc(tif);
  if (!readProc || !seekProc)
    return false;
  const thandle_t client = TIFFClientdata(tif);
  const toff_t savedOffset = seekProc(client, 0, SEEK_CUR);
  if (savedOffset == static_cast<toff_t>(-1))
    return false;

  const auto finish = [&](bool found) {
    if (seekProc(client, savedOffset, SEEK_SET) != savedOffset) {
      nStored = 0;
      storedValues.clear();
      valuesKnown = false;
      presence = CTiffImg::ExtraSamplesTagUnknown;
      return false;
    }
    positionRestored = true;
    return found;
  };
  const auto seekAbsolute = [seekProc, client](uint64_t offset) {
    return offset <= INT64_MAX &&
           seekProc(client, static_cast<toff_t>(offset), SEEK_SET) ==
             static_cast<toff_t>(offset);
  };
  const auto readExact = [readProc, client](void *buffer, size_t length) {
    if (length > static_cast<size_t>(std::numeric_limits<tmsize_t>::max()))
      return false;
    unsigned char *p = static_cast<unsigned char*>(buffer);
    while (length) {
      const tmsize_t count = readProc(client, p, static_cast<tmsize_t>(length));
      if (count <= 0 || static_cast<size_t>(count) > length)
        return false;
      p += count;
      length -= static_cast<size_t>(count);
    }
    return true;
  };

  unsigned char hdr[8];
  if (!seekAbsolute(0) || !readExact(hdr, sizeof(hdr)))
    return finish(false);

  bool bLittle;
  if (hdr[0] == 'I' && hdr[1] == 'I')
    bLittle = true;
  else if (hdr[0] == 'M' && hdr[1] == 'M')
    bLittle = false;
  else
    return finish(false);

  struct Get {
    bool little;
    icUInt32Number u16(const unsigned char *p) const {
      return little ? (icUInt32Number)(p[0] | (p[1] << 8))
                    : (icUInt32Number)(p[1] | (p[0] << 8));
    }
    icUInt32Number u32(const unsigned char *p) const {
      return little ? ((icUInt32Number)p[0] | ((icUInt32Number)p[1] << 8) |
                       ((icUInt32Number)p[2] << 16) | ((icUInt32Number)p[3] << 24))
                    : ((icUInt32Number)p[3] | ((icUInt32Number)p[2] << 8) |
                       ((icUInt32Number)p[1] << 16) | ((icUInt32Number)p[0] << 24));
    }
    uint64_t u64(const unsigned char *p) const {
      return little ? static_cast<uint64_t>(u32(p)) | (static_cast<uint64_t>(u32(p + 4)) << 32)
                    : static_cast<uint64_t>(u32(p + 4)) | (static_cast<uint64_t>(u32(p)) << 32);
    }
  } get{bLittle};

  const bool big = get.u16(hdr + 2) == 43;
  if (get.u16(hdr + 2) != 42 && (!big || get.u16(hdr + 4) != 8 || get.u16(hdr + 6)))
    return finish(false);

  const uint64_t nIfdOffset = directoryOffset;
  if (nIfdOffset < (big ? 16u : 8u) || !seekAbsolute(nIfdOffset))
    return finish(false);

  unsigned char count[8];
  const size_t countSize = big ? 8 : 2;
  if (!readExact(count, countSize))
    return finish(false);

  const uint64_t nEntries = big ? get.u64(count) : get.u16(count);
  if (nEntries > 65535)
    return finish(false);
  for (uint64_t i = 0; i < nEntries; i++) {
    unsigned char entry[20];
    const size_t entrySize = big ? 20 : 12;
    if (!readExact(entry, entrySize))
      return finish(false);
    if (get.u16(entry) == TIFFTAG_EXTRASAMPLES) {
      presence = CTiffImg::ExtraSamplesTagPresent;
      const uint64_t nCount = big ? get.u64(entry + 4) : get.u32(entry + 4);
      // The count is what is being reported, so it has to fit the field it is
      // compared against; a value this large is a malformed directory either way.
      if (nCount > kMaxTiffSamples)
        return finish(false);
      nStored = (icUInt16Number)nCount;

      // A malformed type or unreadable payload does not erase the count we
      // just recovered. Report values only when their exact bytes are known.
      if (get.u16(entry + 2) == TIFF_SHORT) {
        const size_t nBytes = static_cast<size_t>(nCount) * 2u;
        std::vector<unsigned char> raw;
        try {
          raw.resize(nBytes);
          storedValues.reserve(static_cast<size_t>(nCount));
        }
        catch (const std::bad_alloc &) {
          return finish(true);
        }
        if (nBytes <= (big ? 8u : 4u)) {
          if (nBytes)
            memcpy(raw.data(), entry + (big ? 12 : 8), nBytes);
        }
        else {
          const uint64_t valueOffset = big ? get.u64(entry + 12) : get.u32(entry + 8);
          if (!seekAbsolute(valueOffset) || !readExact(raw.data(), nBytes))
            return finish(true);
        }
        for (size_t j = 0; j < static_cast<size_t>(nCount); j++)
          storedValues.push_back((icUInt16Number)get.u16(raw.data() + j * 2u));
        valuesKnown = true;
      }
      return finish(true);
    }
  }

  presence = CTiffImg::ExtraSamplesTagAbsent;
  return finish(false);
}

bool isValidEncodedTiffExtent(TIFF *tif, uint64_t offset, uint64_t count,
                              uint64_t sourceSize)
{
  // Encoded image data cannot overlap the fixed TIFF header.  Checking only
  // offset + count against the file size admits offsets inside that header;
  // a tiny malformed directory can then request a multi-GiB decoded buffer
  // before libtiff discovers that the encoded bytes are not image data.
  const uint64_t headerSize = tif && TIFFIsBigTIFF(tif) ? 16u : 8u;
  return tif && offset >= headerSize && count &&
         offset <= sourceSize && count <= sourceSize - offset;
}

bool isValidEncodedTiffStrile(TIFF *tif, uint32_t strile)
{
  if (!tif || strile >= TIFFNumberOfStrips(tif))
    return false;

  const TIFFSizeProc sizeProc = TIFFGetSizeProc(tif);
  const uint64_t sourceSize = sizeProc
    ? static_cast<uint64_t>(sizeProc(TIFFClientdata(tif))) : 0;
  int offsetError = 0;
  int countError = 0;
  const uint64_t offset = TIFFGetStrileOffsetWithErr(tif, strile, &offsetError);
  const uint64_t count = TIFFGetStrileByteCountWithErr(tif, strile, &countError);
  return !offsetError && !countError &&
         isValidEncodedTiffExtent(tif, offset, count, sourceSize);
}

// TIFF Technical Note 2 requires each JPEG strip's SOF dimensions to match
// ImageWidth and that strip's logical row count. For compatibility, also
// accept a final strip padded to the full strip height. libtiff warns
// and pads when the JPEG frame is smaller, which lets a tiny malformed stream
// expand into an attacker-selected amount of row processing. Inspect only the
// marker headers through the TIFF handle's existing callbacks; segment payloads
// are skipped by seek, so this adds constant memory and no decoded-size policy.
bool jpegStripDimensionsMatch(TIFF *tif, uint32_t strip,
                              uint32_t expectedWidth,
                              uint32_t expectedHeight)
{
  if (!tif || !expectedWidth || !expectedHeight)
    return false;

  int offsetError = 0;
  int countError = 0;
  const uint64_t offset = TIFFGetStrileOffsetWithErr(tif, strip, &offsetError);
  const uint64_t count = TIFFGetStrileByteCountWithErr(tif, strip, &countError);
  if (offsetError || countError || !offset || count < 4 ||
      offset > INT64_MAX || count > INT64_MAX - offset)
    return false;

  const TIFFReadWriteProc readProc = TIFFGetReadProc(tif);
  const TIFFSeekProc seekProc = TIFFGetSeekProc(tif);
  if (!readProc || !seekProc)
    return false;
  const thandle_t client = TIFFClientdata(tif);
  const toff_t savedOffset = seekProc(client, 0, SEEK_CUR);
  if (savedOffset == static_cast<toff_t>(-1))
    return false;

  // This metadata probe must be transparent to the decoder. Every exit after
  // the saved position is captured restores the shared TIFF handle first.
  const auto finish = [&](bool matches) {
    return seekProc(client, savedOffset, SEEK_SET) == savedOffset && matches;
  };
  const auto seekAbsolute = [seekProc, client](uint64_t position) {
    return position <= INT64_MAX &&
           seekProc(client, static_cast<toff_t>(position), SEEK_SET) ==
             static_cast<toff_t>(position);
  };

  uint64_t cursor = 0;
  // Track reads against the encoded strip length rather than the containing
  // file, so a malformed JPEG segment cannot consume the next TIFF strile.
  const auto readExact = [&](unsigned char *buffer, size_t length) {
    if (cursor > count || length > count - cursor ||
        length > static_cast<size_t>(std::numeric_limits<tmsize_t>::max()))
      return false;
    size_t remaining = length;
    while (remaining) {
      const tmsize_t got = readProc(client, buffer,
                                    static_cast<tmsize_t>(remaining));
      if (got <= 0 || static_cast<size_t>(got) > remaining)
        return false;
      buffer += got;
      remaining -= static_cast<size_t>(got);
      cursor += static_cast<uint64_t>(got);
    }
    return true;
  };
  const auto skip = [&](uint64_t length) {
    if (cursor > count || length > count - cursor)
      return false;
    cursor += length;
    return seekAbsolute(offset + cursor);
  };

  // A TIFF JPEG strip is an independent JPEG interchange stream and must
  // begin with SOI before any marker segments are inspected.
  if (!seekAbsolute(offset))
    return finish(false);
  unsigned char soi[2];
  if (!readExact(soi, sizeof(soi)) || soi[0] != 0xff || soi[1] != 0xd8)
    return finish(false);

  // Walk marker headers only. Variable-size payloads are skipped by seek;
  // no compressed image data is copied or decoded by this validation pass.
  while (cursor < count) {
    unsigned char marker[2];
    if (!readExact(marker, 1) || marker[0] != 0xff)
      return finish(false);
    do {
      if (!readExact(marker + 1, 1))
        return finish(false);
    } while (marker[1] == 0xff);

    const unsigned char code = marker[1];
    // Byte stuffing and scan/end markers are invalid before SOF. Standalone
    // markers carry no length field and can be consumed immediately.
    if (code == 0x00 || code == 0xda || code == 0xd9)
      return finish(false);
    if (code == 0x01 || code == 0xd8 || (code >= 0xd0 && code <= 0xd7))
      continue;

    unsigned char rawLength[2];
    if (!readExact(rawLength, sizeof(rawLength)))
      return finish(false);
    const uint32_t segmentLength =
      (static_cast<uint32_t>(rawLength[0]) << 8) | rawLength[1];
    if (segmentLength < 2)
      return finish(false);

    const bool isSof =
      (code >= 0xc0 && code <= 0xc3) ||
      (code >= 0xc5 && code <= 0xc7) ||
      (code >= 0xc9 && code <= 0xcb) ||
      (code >= 0xcd && code <= 0xcf);
    if (isSof) {
      // SOF stores height then width in big-endian 16-bit fields. Matching
      // both prevents libtiff from padding a smaller JPEG to TIFF geometry.
      if (segmentLength < 8)
        return finish(false);
      unsigned char frame[6];
      if (!readExact(frame, sizeof(frame)))
        return finish(false);
      const uint32_t height =
        (static_cast<uint32_t>(frame[1]) << 8) | frame[2];
      const uint32_t width =
        (static_cast<uint32_t>(frame[3]) << 8) | frame[4];
      if (width != expectedWidth || height < expectedHeight)
        return finish(false);
      if (height == expectedHeight)
        return finish(true);
      // Open() clamps the buffer's row count to ImageLength. Consult the
      // declared value here so a single padded strip works as well.
      uint32_t rowsPerStrip = 0;
      return finish(TIFFGetField(tif, TIFFTAG_ROWSPERSTRIP, &rowsPerStrip) &&
                    height == rowsPerStrip);
    }
    if (!skip(segmentLength - 2u))
      return finish(false);
  }

  return finish(false);
}

}

//////////////////////////////////////////////////////////////////////
// Construction/Destruction
//////////////////////////////////////////////////////////////////////

CTiffImg::CTiffImg()
  : m_hTif(NULL),
    m_bRead(false),
    m_bOutputOpened(false),
    m_nWidth(0),
    m_nHeight(0),
    m_nImageDepth(1),
    m_nBitsPerSample(0),
    m_nBytesPerSample(0),
    m_nPhoto(0),
    m_nSamples(0),
    m_nExtraSamples(0),
    m_bExtraSamplesStored(false),
    m_nEffectiveExtraSamples(0),
    m_nStoredExtraSamplesCount(0),
    m_bStoredExtraSamplesKnown(false),
    m_storedExtraSamplesValues(),
    m_bStoredExtraSamplesValuesKnown(false),
    m_nPlanar(0),
    m_nCompress(0),
    m_nSampleFormat(SAMPLEFORMAT_UINT),
    m_nOrientation(ORIENTATION_TOPLEFT),
    m_nResolutionUnit(RESUNIT_INCH),
    m_fXRes(0.0f),
    m_fYRes(0.0f),
    m_nBytesPerLine(0),
    m_nRowsPerStrip(0),
    m_nStripSize(0),
    m_nStripSamples(0),
    m_nStripsPerSample(0),
    m_nBytesPerStripLine(0),
    m_pStripBuf(NULL),
    m_nCurLine(0),
    m_nCurDepth(0),
    m_nCurStrip(0),
    m_pProfile(NULL),
    m_nProfileLength(0)
{
}

CTiffImg::~CTiffImg()
{
  Close();
}

bool CTiffImg::Close()
{
  bool outputFlushed = true;
  // Close() is both the public reset and the destructor's cleanup (~CTiffImg
  // calls it), and Create()/Open() call it up front to recycle an instance.
  // Previously it released the two heap resources but only zeroed five of the
  // scalar members, leaving the rest (geometry, strip layout, cursors, photo,
  // resolution, profile fields) holding values from the prior image.  A reused
  // object therefore did not return to its freshly-constructed state, so a stale
  // member could leak into the next Open()/Create() if any path read it before
  // re-initializing it.  Align Close() with the constructor: free what is owned,
  // then reset EVERY member to the exact value CTiffImg::CTiffImg() initializes
  // it to, in the same order, so post-Close state is identical to post-ctor and
  // the object is safe to reuse (#1429).

  // Release owned resources first.  m_hTif is the libtiff handle; m_pStripBuf is
  // the only heap buffer this class allocates (in Open()/Create()).  Note
  // m_pProfile/m_nProfileLength are vestigial: GetIccProfile()/SetIccProfile()
  // route the ICC payload through libtiff's own TIFFTAG_ICCPROFILE storage and
  // never assign m_pProfile, so nulling it (below) frees nothing and cannot leak.
  if (m_hTif) {
    if (!m_bRead) {
      // Every row must have been accepted. libtiff flushes only what it was
      // handed, so a separated writer's partial strip (held in m_pStripBuf) and
      // a contiguous writer's missing rows would otherwise close as a short
      // image that reports success.
      outputFlushed = m_nCurLine == m_nHeight && TIFFFlush(m_hTif) != 0;
    }
    TIFFClose(m_hTif);
    m_hTif = NULL;
  }

  if (m_pStripBuf) {
    free(m_pStripBuf);
    m_pStripBuf = NULL;
  }

  // Reset all remaining members to their ctor-initialized values (ctor order).
  //
  // m_bOutputOpened is the one deliberate exception to the #1429 "every member"
  // rule above, and it is an exception because Create() calls Close() itself:
  // both of Create()'s post-TIFFOpen failure arms (the EXTRASAMPLES calloc and
  // the TIFFSetField that follows it) close the handle and return false with a
  // truncated file already on disk.  Clearing the flag here would therefore
  // report "we never opened the output" to the caller in precisely the case
  // where a stub of ours exists to discard.  The flag records the outcome of
  // the last Create()/Open() call rather than the state of the handle, so it is
  // reset by those two entry points instead (#2242).
  m_bRead = false;
  m_bTiled = false;
  m_bMetadataOnly = false;
  m_bAllowRawLayout = false;
  m_nTileWidth = m_nTileHeight = m_nTileSize = m_nTileRowSize = 0;
  m_nTileDepth = 1;
  m_nTilesAcross = m_nTileBandSize = m_nTileBufferLimit = m_nTileBufferBytes = 0;
  m_bDepthTileCache = false;
  m_nWidth = 0;
  m_nHeight = 0;
  m_nImageDepth = 1;
  m_nBitsPerSample = 0;
  m_nBytesPerSample = 0;
  m_nPhoto = 0;
  m_nSamples = 0;
  m_nExtraSamples = 0;
  m_bExtraSamplesStored = false;
  m_extraSamplesTag = ExtraSamplesTagUnknown;
  m_nEffectiveExtraSamples = 0;
  m_nStoredExtraSamplesCount = 0;
  m_bStoredExtraSamplesKnown = false;
  m_storedExtraSamplesValues.clear();
  m_bStoredExtraSamplesValuesKnown = false;
  m_nPlanar = 0;
  m_nCompress = 0;
  m_nSampleFormat = SAMPLEFORMAT_UINT;
  m_nOrientation = ORIENTATION_TOPLEFT;
  m_nResolutionUnit = RESUNIT_INCH;
  m_fXRes = 0.0f;
  m_fYRes = 0.0f;
  m_nBytesPerLine = 0;
  m_nRowsPerStrip = 0;
  m_nStripSize = 0;
  m_nStripSamples = 0;
  m_nStripsPerSample = 0;
  m_nBytesPerStripLine = 0;
  m_nCurLine = 0;
  m_nCurDepth = 0;
  m_nCurStrip = 0;
  m_pProfile = NULL;
  m_nProfileLength = 0;
  return outputFlushed;
}

bool CTiffImg::CanCreateRegularOutput(const char *szFname)
{
  return canCreateRegularOutput(szFname);
}

unsigned int CTiffImg::DefaultRowsPerStrip(unsigned int nWidth, unsigned int nBitsPerSample,
                                           unsigned int nSamplesPerRow, unsigned int nHeight)
{
  // nWidth * nBitsPerSample * nSamplesPerRow stays below 2^64 for every 32-bit
  // width, 16-bit depth and 16-bit sample count.
  const uint64_t rowBits = static_cast<uint64_t>(nWidth) * nBitsPerSample * nSamplesPerRow;
  const uint64_t rowBytes = rowBits / 8 + (rowBits % 8 != 0);
  uint64_t rows = rowBytes ? kDefaultStripBytes / rowBytes : 1;
  if (!rows)
    rows = 1;
  if (rows > nHeight)
    rows = nHeight;
  return static_cast<unsigned int>(rows);
}

bool CTiffImg::FitsPackedStripBuffer(unsigned int width, unsigned int height, unsigned int rows)
{
  if (!width || !height || !rows || rows > 64)
    return false;
  const unsigned int storedRows = std::min(rows, height);
  return storedRows == 1 || width <= (4u * 1024u * 1024u) / (8u * storedRows);
}

bool CTiffImg::Create(const char *szFname, unsigned int nWidth, unsigned int nHeight,
              unsigned int nBPS, unsigned int nPhoto, unsigned int nSamples, unsigned int nExtraSamples,
              float fXRes, float fYRes, bool bCompress, bool bSep,
              unsigned int nResolutionUnit, unsigned int nTileWidth,
              unsigned int nTileHeight, bool bBigTiff,
              unsigned int nMaxDecodeBufferBytes, TIFF *pPreopenedTiff,
              const std::vector<icUInt16Number> *pExtraSampleValues,
              unsigned int nSampleFormat, unsigned int nOrientation,
              unsigned int nImageDepth, unsigned int nStripRows, const wchar_t *widePath)
{
  // A staged caller has already created the file exclusively. Own the handle
  // even if one of the validation returns below rejects the requested layout.
  std::unique_ptr<TIFF, decltype(&TIFFClose)> preopened(pPreopenedTiff, &TIFFClose);
  Close();
  m_bRead = false;
  m_bOutputOpened = pPreopenedTiff != NULL;
  if ((nTileWidth == 0) != (nTileHeight == 0) ||
      (nTileWidth && (nTileWidth % 16 || nTileHeight % 16)) ||
      !nWidth || !nHeight || !nImageDepth ||
      (nImageDepth > 1 && !nTileWidth) ||
      nOrientation < ORIENTATION_TOPLEFT || nOrientation > ORIENTATION_LEFTBOT)
    return false;
  m_bTiled = nTileWidth != 0;
  if (nStripRows > 1 &&
      (m_bTiled || bSep || bCompress || nBPS != 8 || nSamples != 8 || nExtraSamples ||
       !FitsPackedStripBuffer(nWidth, nHeight, nStripRows)))
    return false;
  m_bAllowRawLayout = nSampleFormat != 0 || nOrientation != ORIENTATION_TOPLEFT ||
                      nImageDepth != 1;
  m_nTileWidth = nTileWidth;
  m_nTileHeight = nTileHeight;
  m_nTileDepth = 1;

  // Zero is rejected explicitly: it passes "% 8" and libtiff accepts
  // TIFFSetField(BITSPERSAMPLE, 0) with rc=1, so neither the modulus nor the write
  // status catches it.  The directory was therefore authored with BitsPerSample 0 and
  // only abandoned much further down, once TIFFStripSize() returned 0 ("Computed
  // scanline size is zero") and the "stripSize <= 0" test refused it -- on BOTH the
  // separated and contiguous branches, and note it is that test rather than
  // calcBytesPerLine(), which the contiguous branch never calls.  By then TIFFOpen had
  // created the destination, so a ~140-byte stub was left on disk.  Open() has always
  // refused m_nBitsPerSample == 0 on the way in; this makes Create() symmetric with it
  // and refuses before the destination is touched (#2386).  Neither tool caller can
  // reach it -- their depth comes back out of Open() -- so this guards the public API,
  // as the ResolutionUnit check below does.
  // The TIFF field is 16 bits. Reject an oversized caller value before the
  // assignment below can wrap it into a different, apparently valid depth.
  if (!nBPS || nBPS > std::numeric_limits<icUInt16Number>::max() || nBPS % 8)
    return false;

  if (nSampleFormat &&
      ((nBPS != 8 && nBPS != 16 && nBPS != 32 && nBPS != 64) ||
       (nSampleFormat != SAMPLEFORMAT_UINT && nSampleFormat != SAMPLEFORMAT_INT &&
        nSampleFormat != SAMPLEFORMAT_IEEEFP) ||
       (nSampleFormat == SAMPLEFORMAT_IEEEFP && nBPS < 16)))
    return false;

  if (bCompress && nBPS != 8 && nBPS != 16 && nBPS != 32 &&
      !(nBPS == 64 && nSampleFormat))
    return false;

  if (nSamples == 0 || nSamples > kMaxTiffSamples || nExtraSamples > nSamples)
    return false;

  unsigned int baseSamples = 1;
  switch (nPhoto) {
  case PHOTO_RGB:
  case PHOTO_CIELAB:
  case PHOTO_ICCLAB:
    baseSamples = 3;
    break;
  case PHOTO_SEPARATED:
    baseSamples = 4;
    break;
  case PHOTO_MINISBLACK:
  case PHOTO_MINISWHITE:
    break;
  default:
    return false;
  }
  if (nSamples < baseSamples ||
      (nExtraSamples && nExtraSamples != nSamples - baseSamples))
    return false;
  nExtraSamples = nSamples - baseSamples;

  if (pExtraSampleValues) {
    if (pExtraSampleValues->size() != nExtraSamples)
      return false;
    // A second alpha is ambiguous; mixing associated and unassociated alpha
    // in particular is undefined by TIFF 6.0.
    unsigned int alphaCount = 0;
    for (const icUInt16Number value : *pExtraSampleValues) {
      if (value == EXTRASAMPLE_ASSOCALPHA || value == EXTRASAMPLE_UNASSALPHA) {
        if (++alphaCount > 1)
          return false;
      }
      else if (value != EXTRASAMPLE_UNSPECIFIED)
        return false;
    }
  }
  try {
    m_storedExtraSamplesValues.assign(nExtraSamples, EXTRASAMPLE_UNSPECIFIED);
    if (pExtraSampleValues)
      m_storedExtraSamplesValues = *pExtraSampleValues;
  }
  catch (const std::bad_alloc &) {
    return false;
  }

  // RESUNIT_NONE/INCH/CENTIMETER are the only units TIFF 6.0 defines, so anything else
  // cannot be written faithfully.  Refuse rather than write a file whose stated unit
  // disagrees with what the caller asked for -- silently dropping the request is the
  // very defect #2220 reports.  Neither tool caller can reach this in practice: their
  // unit comes back out of Open(), and libtiff rejects an out-of-range RESOLUTIONUNIT
  // while reading the directory ("Bad value 7 for \"ResolutionUnit\" tag") and leaves
  // the defaulted RESUNIT_INCH in place, so measured input can only yield a legal
  // value.  The guard is for direct callers of this public API.
  if (nResolutionUnit != RESUNIT_NONE && nResolutionUnit != RESUNIT_INCH &&
      nResolutionUnit != RESUNIT_CENTIMETER)
    return false;

  m_nWidth = nWidth;
  m_nHeight = nHeight;
  m_nImageDepth = nImageDepth;
  m_nBitsPerSample = (icUInt16Number)nBPS;
  m_nSamples = (icUInt16Number)nSamples;
  m_nExtraSamples = (icUInt16Number)nExtraSamples;
  m_nRowsPerStrip = 1;
  m_fXRes = fXRes;
  m_fYRes = fYRes;
  m_nPlanar = bSep ? PLANARCONFIG_SEPARATE : PLANARCONFIG_CONTIG;
  m_nCompress = bCompress ? COMPRESSION_LZW : COMPRESSION_NONE;
  m_nSampleFormat = nSampleFormat ? static_cast<icUInt16Number>(nSampleFormat) :
                                   (nBPS >= 32 ? SAMPLEFORMAT_IEEEFP : SAMPLEFORMAT_UINT);
  m_nOrientation = static_cast<icUInt16Number>(nOrientation);
  m_nResolutionUnit = (icUInt16Number)nResolutionUnit;
  
  // fix up some common errors from malformed TIFF files (which could cause errors down the line)
  if (m_fXRes <= 0.0)
    m_fXRes = 96.0;
  if (m_fYRes <= 0.0)
    m_fYRes = 96.0;

  switch(nPhoto) {
  case PHOTO_RGB:
    m_nPhoto = PHOTOMETRIC_RGB;
    break;

  case PHOTO_SEPARATED:
    // Without explicit ink metadata, TIFF defaults to four CMYK inks.
    m_nPhoto = PHOTOMETRIC_SEPARATED;
    break;

  case PHOTO_MINISBLACK:
    m_nPhoto = PHOTOMETRIC_MINISBLACK;
    break;

  case PHOTO_MINISWHITE:
    m_nPhoto = PHOTOMETRIC_MINISWHITE;
    break;

  case PHOTO_CIELAB:
    m_nPhoto = PHOTOMETRIC_CIELAB;
    break;

  case PHOTO_ICCLAB:
    m_nPhoto = PHOTOMETRIC_ICCLAB;
    break;

  default:
    // PHOTO_PALETTE and PHOTO_UNKNOWN are read-side diagnostics, not writable
    // formats. An unrecognized selector would otherwise keep Close()'s zero
    // value, silently writing PHOTOMETRIC_MINISWHITE.
    return false;
  }

  // Reject unsupported or oversized tile layouts before opening a destination
  // that TIFFOpen would truncate, including a pre-existing regular file.
  unsigned int decodeBufferLimit = 0;
  if (m_bTiled && !resolveDecodeBufferLimit(nMaxDecodeBufferBytes, decodeBufferLimit)) {
    TIFFError(szFname, "Invalid ICCDEV_TIFF_MAX_DECODE_MIB value");
    return false;
  }
  if (m_bTiled && !CalcTileLayout(decodeBufferLimit)) {
    TIFFError(szFname, "Invalid TIFF tile layout or tile band exceeds the configured decode-buffer limit");
    return false;
  }

  if (!preopened && !canCreateRegularOutput(szFname, widePath)) {
    TIFFError(szFname,"Output image must be a regular non-symlink file");
    return false;
  }

  // Keep true for an already-opened staged TIFF, and set before the path call:
  // TIFFOpen(..., "w") open()s with
  // O_CREAT|O_TRUNC and only then builds the TIFF structure, so a failure
  // inside libtiff (an allocation failure in TIFFClientOpen) returns NULL with
  // the destination already created and truncated.  Measured with libtiff's
  // internal allocation forced to fail: "TIFFClientOpenExt: Out of memory
  // (TIFF structure)", TIFFOpen NULL, and a 0-byte stub left on disk.  Setting
  // the flag after the null check below would report "we never opened the
  // output" for exactly that stub and leak it past the caller's cleanup.
  m_bOutputOpened = true;

  m_hTif = preopened ? preopened.release() : openTiffPath(szFname, widePath, bBigTiff ? "w8" : "w");
  if (!m_hTif) {
    TIFFError(szFname,"Can not open output image");
    return false;
  }
  // Required directory state, written through a helper that keeps the result.  The
  // EXTRASAMPLES arm below already closed and failed on a rejected write while every
  // other tag here discarded its status, so the writer could believe libtiff had
  // accepted a directory it had refused; this makes the whole block consistent (#2386).
  //
  // No input Create() permits can currently produce a rejection: measured against
  // libtiff 4.5.1 and 4.7.2, every tag below returns 1 for every value that gets past
  // the entry guards, and the one set-time failure available at all -- SamplesPerPixel
  // of 0, "Bad value 0" -- is already refused above.  Codec validity is NOT checked
  // here either way, because libtiff defers it to write time (COMPRESSION 9999 and an
  // unconfigured JBIG both return 1), so this guard is not a substitute for the
  // write-time diagnostics.  It exists so a stricter libtiff fails at the tag that
  // was rejected rather than somewhere downstream.
  //
  // Checked in two stages rather than once at the end: libtiff validates an
  // ExtraSamples count against SamplesPerPixel, so the EXTRASAMPLES arm below must
  // not run on a directory that did not accept SamplesPerPixel -- it would fail for
  // the second reason and report the wrong tag.  The remaining writes are collected
  // and checked together after the last of them.
  //
  // The accumulation is `&=`, never `&&=`/`&&`: it must NOT short-circuit.  Every
  // TIFFSetField below has to run whatever an earlier one returned, because the
  // directory being written is the product of all of them -- switching to a
  // short-circuiting operator would silently stop writing tags after the first
  // rejection and produce a file missing required state rather than an error.
  bool bFieldsSet = true;
  bFieldsSet &= TIFFSetField(m_hTif, TIFFTAG_IMAGEWIDTH, (uint32_t) m_nWidth) == 1;
  bFieldsSet &= TIFFSetField(m_hTif, TIFFTAG_IMAGELENGTH, (uint32_t) m_nHeight) == 1;
  bFieldsSet &= TIFFSetField(m_hTif, TIFFTAG_PHOTOMETRIC, m_nPhoto) == 1;
  bFieldsSet &= TIFFSetField(m_hTif, TIFFTAG_PLANARCONFIG, m_nPlanar) == 1;
  bFieldsSet &= TIFFSetField(m_hTif, TIFFTAG_SAMPLESPERPIXEL, m_nSamples) == 1;
  if (!bFieldsSet) {
    TIFFError(szFname, "Can not set required TIFF directory fields");
    Close();
    return false;
  }
  if (m_nExtraSamples) {
    unsigned short* extrasamplevalues = static_cast<unsigned short*>(calloc(m_nExtraSamples, sizeof(unsigned short)));
    if (!extrasamplevalues) {
      Close();
      return false;
    }
    if (pExtraSampleValues) {
      for (unsigned int i = 0; i < m_nExtraSamples; i++)
        extrasamplevalues[i] = (*pExtraSampleValues)[i];
    }
    int extraStatus = TIFFSetField(m_hTif, TIFFTAG_EXTRASAMPLES, m_nExtraSamples, extrasamplevalues);
    free(extrasamplevalues);
    if (extraStatus != 1) {
      Close();
      return false;
    }
  }
  // Keep the two ExtraSamples observers true for a written image as well as a read
  // one.  Close() resets them and only Open() set them, so a Create()d object
  // reported "tag 338 was not present" while having just written it, contradicting
  // the unconditional promise on HasStoredExtraSamples().  No caller reads them off
  // an output image today; setting them here keeps that from becoming a trap.  This
  // is the one place the write path knows the answer: the tag is written exactly
  // when m_nExtraSamples is nonzero, and nothing repairs a directory we author, so
  // the effective count equals the number of entries written.
  m_bExtraSamplesStored = (m_nExtraSamples != 0);
  m_extraSamplesTag = m_nExtraSamples ? ExtraSamplesTagPresent : ExtraSamplesTagAbsent;
  m_nEffectiveExtraSamples = m_nExtraSamples;
  // The stored-count pair belongs here for the same reason, and leaving it out would
  // have re-opened exactly the trap this block exists to close: a Create()d object
  // would answer HasStoredExtraSamplesCount() == false, which the header defines as
  // "could not determine -- unreadable, non-TIFF, or BigTIFF".  None of those is true
  // of a directory we just authored. Its stored count is already known.
  m_bStoredExtraSamplesKnown = true;
  m_nStoredExtraSamplesCount = m_nExtraSamples;
  m_bStoredExtraSamplesValuesKnown = m_nExtraSamples != 0;
  bFieldsSet &= TIFFSetField(m_hTif, TIFFTAG_BITSPERSAMPLE, m_nBitsPerSample) == 1;
  if (nSampleFormat || m_nBitsPerSample >= 32)
    bFieldsSet &= TIFFSetField(m_hTif, TIFFTAG_SAMPLEFORMAT, m_nSampleFormat) == 1;
  if (m_bTiled) {
    bFieldsSet &= TIFFSetField(m_hTif, TIFFTAG_TILEWIDTH, m_nTileWidth) == 1;
    bFieldsSet &= TIFFSetField(m_hTif, TIFFTAG_TILELENGTH, m_nTileHeight) == 1;
    if (m_nImageDepth > 1) {
      bFieldsSet &= TIFFSetField(m_hTif, TIFFTAG_IMAGEDEPTH, m_nImageDepth) == 1;
      bFieldsSet &= TIFFSetField(m_hTif, TIFFTAG_TILEDEPTH, 1) == 1;
    }
  }
  else {
    // Group rows into strips of about 8 KiB instead of one strip per row, so a
    // narrow, very tall image does not need a strip-offset table much larger
    // than its pixels. DefaultRowsPerStrip() applies libtiff's usual rule
    // directly, which lets iccSpecSepToTiff --split size those tables before
    // the file exists.
    m_nRowsPerStrip = nStripRows ? std::min(nStripRows, m_nHeight) :
      DefaultRowsPerStrip(m_nWidth, m_nBitsPerSample,
                          m_nPlanar == PLANARCONFIG_SEPARATE ? 1u : m_nSamples,
                          m_nHeight);
    bFieldsSet &= m_nRowsPerStrip != 0;
    if (m_nRowsPerStrip)
      bFieldsSet &= TIFFSetField(m_hTif, TIFFTAG_ROWSPERSTRIP, m_nRowsPerStrip) == 1;
  }
  bFieldsSet &= TIFFSetField(m_hTif, TIFFTAG_COMPRESSION, m_nCompress) == 1;
  bFieldsSet &= TIFFSetField(m_hTif, TIFFTAG_ORIENTATION, m_nOrientation) == 1;
  // Written unconditionally, next to the values it qualifies.  libtiff omits the tag
  // unless it is set and readers then fall back to their own default, so an output
  // converted from a centimetre-based source came out silently claiming inches and
  // its physical size shifted by 2.54x (#2220).  Stating the unit even when it is
  // RESUNIT_INCH costs one IFD entry and makes the file say what it means instead of
  // depending on the reader agreeing about the default.
  bFieldsSet &= TIFFSetField(m_hTif, TIFFTAG_RESOLUTIONUNIT, m_nResolutionUnit) == 1;
  // m_fXRes/m_fYRes, not the raw parameters: a non-positive resolution was clamped to
  // 96 above, and writing the unclamped argument put the file at odds with the object
  // that produced it -- GetXRes() answered 96 while the file declared 0.  Harmless
  // while the unit was absent; now that an authoritative RESUNIT_INCH is written beside
  // them, the file would assert "0 pixels per inch".  Same class as #2220 itself, so it
  // is corrected here.  iccSpecSepToTiff and iccApplyProfiles both take normalized
  // resolutions from Open(), so for both m_fXRes == fXRes.
  bFieldsSet &= TIFFSetField(m_hTif, TIFFTAG_XRESOLUTION, m_fXRes) == 1;
  bFieldsSet &= TIFFSetField(m_hTif, TIFFTAG_YRESOLUTION, m_fYRes) == 1;
  if (bCompress) {
    if (m_nSampleFormat == SAMPLEFORMAT_IEEEFP) {
      bFieldsSet &= TIFFSetField(m_hTif, TIFFTAG_PREDICTOR, PREDICTOR_FLOATINGPOINT) == 1;
    }
    else {
      bFieldsSet &= TIFFSetField(m_hTif, TIFFTAG_PREDICTOR, PREDICTOR_HORIZONTAL) == 1;
    }
  }

  if (!bFieldsSet) {
    TIFFError(szFname, "Can not set required TIFF directory fields");
    Close();
    return false;
  }

  m_nCurLine = 0;
  m_nCurStrip = 0;
  
  // we should always calculate this
  m_nBytesPerSample = m_nBitsPerSample / 8;
  if (m_bTiled) {
    if (!SetupTiles(decodeBufferLimit)) {
      TIFFError(szFname, "Invalid TIFF tile layout or tile band exceeds the configured decode-buffer limit");
      Close();
      return false;
    }
    return true;
  }

  if (bSep && m_nSamples>1) {
    m_nStripSamples = m_nSamples;
    if (m_nBitsPerSample % 8) {
      Close();
      return false;
    }

    // TIFFStripSize() returns a signed 64-bit tmsize_t, and the products below are
    // computed from a width that comes straight out of the source image header. Open()
    // already routes the identical arithmetic through calcBytesPerLine()
    // and checkedUInt32(); Create() did the same sums raw, so the write path had no
    // guard where the read path had one.
    //
    // The wrap is reachable rather than theoretical. Create() runs before any pixel data
    // is read by iccApplyProfiles, so a source TIFF only has to *declare* a large
    // ImageWidth -- it needs no matching pixel data on disk. A width of 3e8 with a
    // 20-channel separated destination makes m_nBytesPerLine 6e9, which wraps to ~1.7e9,
    // while the strip allocation below asks for the true 6 GB and *succeeds* under Linux
    // overcommit -- so Create() returned true carrying a bytes-per-line far smaller than
    // a row. The caller then sizes its destination row buffer from exactly that value
    // in iccApplyProfiles and writes a full row through it. The big allocation is
    // therefore not the accidental guard it looks like; measured, unfixed Create()
    // returns true for that shape.
    tmsize_t stripSize = TIFFStripSize(m_hTif);
    tmsize_t scanlineSize = TIFFScanlineSize(m_hTif);
    if (stripSize <= 0 || scanlineSize <= 0 ||
        !checkedUInt32(static_cast<icUInt64Number>(stripSize), m_nStripSize) ||
        !checkedUInt32(static_cast<icUInt64Number>(scanlineSize), m_nBytesPerStripLine)) {
      Close();
      return false;
    }

    if (m_nStripSize < m_nBytesPerStripLine) {
      Close();
      return false;
    }

    // calcBytesPerLine() rather than repeating the product: it is what Open() uses, and
    // with the nBPS % 8 rejection above it computes exactly m_nWidth * m_nBytesPerSample
    // * m_nSamples -- the same number, in 64 bits, refused when it will not fit.
    if (!calcBytesPerLine(m_nWidth, m_nBitsPerSample, m_nSamples, m_nBytesPerLine)) {
      Close();
      return false;
    }

    // Sized in 32 bits and rejected on overflow rather than left to malloc: relying on a
    // >4 GiB request failing is exactly what does not hold under overcommit.
    unsigned int nStripBufSize = 0;
    if (!checkedUInt32Product(m_nStripSize, m_nStripSamples, nStripBufSize)) {
      Close();
      return false;
    }

    m_pStripBuf = static_cast<unsigned char*>(malloc((size_t)nStripBufSize));

    if (m_nRowsPerStrip == 0 || !m_pStripBuf) {
      Close();
      return false;
    }
    m_nStripsPerSample = m_nHeight / m_nRowsPerStrip;
    if (m_nHeight % m_nRowsPerStrip)
      m_nStripsPerSample++;
    unsigned int totalStrips = 0;
    if (!checkedUInt32Product(m_nStripsPerSample, m_nStripSamples, totalStrips) ||
        !totalStrips) {
      Close();
      return false;
    }
  }
  else {
    // Same narrowing as the separated branch above: tmsize_t is signed and 64-bit, so a
    // C cast can both truncate a large strip size and turn a libtiff error return into a
    // very large unsigned one. m_nBytesPerLine feeds the caller's row-buffer allocation,
    // so a wrong value here is the same class of defect on the contiguous path.
    tmsize_t stripSize = TIFFStripSize(m_hTif);
    tmsize_t scanlineSize = TIFFScanlineSize(m_hTif);
    if (stripSize <= 0 || scanlineSize <= 0 ||
        !checkedUInt32(static_cast<icUInt64Number>(stripSize), m_nStripSize) ||
        !checkedUInt32(static_cast<icUInt64Number>(scanlineSize), m_nBytesPerLine)) {
      Close();
      return false;
    }
    m_nStripSamples = 1;
  }

  return true;
}

bool CTiffImg::Open(const char *szFname, bool bMetadataOnly, unsigned int nDirectory,
                    unsigned int nMaxDecodeBufferBytes, bool bAllowRawLayout,
                    unsigned int nRemainingTileBytes, const wchar_t *widePath)
{
  Close();
  m_bRead = true;
  m_bOutputOpened = false;
  m_bMetadataOnly = bMetadataOnly;
  m_bAllowRawLayout = bAllowRawLayout;

  m_hTif = openTiffPath(szFname, widePath, "r");
  if (!m_hTif) {
    TIFFError(szFname,"Can not open input image");
    return false;
  }
  if (nDirectory > std::numeric_limits<tdir_t>::max() ||
      (nDirectory && !TIFFSetDirectory(m_hTif, static_cast<tdir_t>(nDirectory)))) {
    TIFFError(szFname, "Cannot select TIFF directory %u", nDirectory);
    Close();
    return false;
  }
  m_bTiled = TIFFIsTiled(m_hTif) != 0;
  const char *missing = nullptr;
  if (m_bTiled && !TIFFGetField(m_hTif, TIFFTAG_TILEWIDTH, &m_nTileWidth))
    missing = "TileWidth";
  else if (m_bTiled && !TIFFGetField(m_hTif, TIFFTAG_TILELENGTH, &m_nTileHeight))
    missing = "TileLength";
  else if (!TIFFGetField(m_hTif, TIFFTAG_IMAGEWIDTH, &m_nWidth))
    missing = "ImageWidth";
  else if (!TIFFGetField(m_hTif, TIFFTAG_IMAGELENGTH, &m_nHeight))
    missing = "ImageLength";
  else if (!TIFFGetField(m_hTif, TIFFTAG_PHOTOMETRIC, &m_nPhoto))
    missing = "PhotometricInterpretation";
  else if (!(bMetadataOnly ? TIFFGetFieldDefaulted(m_hTif, TIFFTAG_BITSPERSAMPLE, &m_nBitsPerSample) :
                             TIFFGetField(m_hTif, TIFFTAG_BITSPERSAMPLE, &m_nBitsPerSample)))
    missing = "BitsPerSample";
  if (missing) {
    TIFFError(szFname, "Cannot read TIFF IFD %u: missing %s", nDirectory, missing);
    Close();
    return false;
  }

  icUInt16Number *nSampleInfo=NULL;
  TIFFGetFieldDefaulted(m_hTif, TIFFTAG_PLANARCONFIG, &m_nPlanar);
  TIFFGetFieldDefaulted(m_hTif, TIFFTAG_SAMPLESPERPIXEL, &m_nSamples);
  // Keep the plain Get return to distinguish an absent ExtraSamples tag from
  // a present one. The value is libtiff's working count, which can already be
  // repaired in memory when the tag is present; it is not necessarily the
  // count stored in the file. Colour management uses this working split in
  // iccApplyProfiles. Assign zero explicitly when the tag is absent (#2386).
  m_bExtraSamplesStored =
    (TIFFGetField(m_hTif, TIFFTAG_EXTRASAMPLES, &m_nExtraSamples, &nSampleInfo) == 1);
  if (!m_bExtraSamplesStored)
    m_nExtraSamples = 0;

  // The effective count is for reporting. When the photometric model and
  // ExtraSamples do not account for SamplesPerPixel, libtiff may repair it.
  // With an absent tag, plain Get above fails while Defaulted can expose a
  // derived count. With a present tag, even plain Get may expose a repaired
  // count. Keep the effective figure for iccTiffDump and use the raw IFD read
  // below for the stored count.
  m_nEffectiveExtraSamples = m_nExtraSamples;
  {
    icUInt16Number nEffective = 0;
    icUInt16Number *pEffectiveInfo = NULL;
    // m_nSamples is already read above, so the count can be bounded here.  libtiff
    // derives it as SamplesPerPixel minus the photometric model's colour channels
    // and cannot exceed it, but this value is printed rather than validated, and the
    // check below rejects only m_nExtraSamples -- so clamp instead of trusting it.
    if (TIFFGetFieldDefaulted(m_hTif, TIFFTAG_EXTRASAMPLES, &nEffective, &pEffectiveInfo) == 1 &&
        nEffective <= m_nSamples)
      m_nEffectiveExtraSamples = nEffective;
  }

  // The count the file itself stores, which no libtiff getter can report once the
  // directory has been repaired in place.  Read from the IFD so that a repaired file
  // is distinguishable from an honest one: without it a 6-sample MinIsBlack image
  // storing ExtraSamples [0] and one honestly storing five produced identical dumps
  // (#2386).  Failure here means "could not determine", so the flag is what gates
  // reporting -- a 0 count is a legitimate stored value, not a sentinel.
  bool rawPositionRestored = false;
  m_bStoredExtraSamplesKnown =
    readStoredExtraSamples(m_hTif, m_nStoredExtraSamplesCount,
                           m_storedExtraSamplesValues,
                           m_bStoredExtraSamplesValuesKnown,
                           m_extraSamplesTag,
                           rawPositionRestored,
                           TIFFCurrentDirOffset(m_hTif));
  if (!rawPositionRestored) {
    TIFFError(szFname, "Cannot preserve TIFF input position during raw tag read");
    Close();
    return false;
  }
  TIFFGetFieldDefaulted(m_hTif, TIFFTAG_SAMPLEFORMAT, &m_nSampleFormat);
  TIFFGetFieldDefaulted(m_hTif, TIFFTAG_ROWSPERSTRIP, &m_nRowsPerStrip);
  TIFFGetFieldDefaulted(m_hTif, TIFFTAG_ORIENTATION, &m_nOrientation);
  TIFFGetFieldDefaulted(m_hTif, TIFFTAG_IMAGEDEPTH, &m_nImageDepth);
  if (m_bTiled)
    TIFFGetFieldDefaulted(m_hTif, TIFFTAG_TILEDEPTH, &m_nTileDepth);
  // Defaulted rather than plain Get: an absent RESOLUTIONUNIT means inches per TIFF
  // 6.0, and libtiff supplies that, so this yields a usable unit for every input.
  TIFFGetFieldDefaulted(m_hTif, TIFFTAG_RESOLUTIONUNIT, &m_nResolutionUnit);
  TIFFGetField(m_hTif, TIFFTAG_XRESOLUTION, &m_fXRes);
  TIFFGetField(m_hTif, TIFFTAG_YRESOLUTION, &m_fYRes);
  TIFFGetFieldDefaulted(m_hTif, TIFFTAG_COMPRESSION, &m_nCompress);
  if (m_bMetadataOnly) {
    // Reporting must not depend on codec support, orientation or pixel buffers.
    calcBytesPerLine(m_nWidth, m_nBitsPerSample, m_nSamples, m_nBytesPerLine);
    return true;
  }

  // This reader exposes full-resolution device samples. libtiff's default
  // decoded layout for subsampled YCbCr is block-interleaved, so treating it
  // as width * SamplesPerPixel bytes per row fails late for strips or during
  // tile setup. Do not force JPEG RGB conversion here: a caller may
  // have supplied a YCbCr device profile rather than an RGB profile.
  if (m_nPhoto == PHOTOMETRIC_YCBCR) {
    icUInt16Number hSubsample = 0, vSubsample = 0;
    if (!TIFFGetFieldDefaulted(m_hTif, TIFFTAG_YCBCRSUBSAMPLING,
                               &hSubsample, &vSubsample)) {
      TIFFError(szFname, "Cannot determine YCbCr subsampling");
      Close();
      return false;
    }
    if (hSubsample != 1 || vSubsample != 1) {
      TIFFError(szFname,
                "Subsampled YCbCr TIFF (%u x %u) cannot be read as full-resolution device samples",
                hSubsample, vSubsample);
      Close();
      return false;
    }
  }

  unsigned int decodeBufferLimit = 0;
  if (!resolveDecodeBufferLimit(nMaxDecodeBufferBytes, decodeBufferLimit)) {
    TIFFError(szFname, "Invalid ICCDEV_TIFF_MAX_DECODE_MIB value");
    Close();
    return false;
  }
  
  if (m_nWidth == 0 || m_nHeight == 0 || m_nRowsPerStrip == 0 ||
      m_nSamples == 0 || m_nSamples > kMaxTiffSamples ||
      m_nExtraSamples > m_nSamples || m_nBitsPerSample == 0) {
    // Corrupt parameters - can't read the file
    // If the file is uncompressed, we might guess some of the values,
    // but it would take a bit of testing to get right.  Probably not worth it.
    Close();
    return false;
  }
  
  if (m_nRowsPerStrip > m_nHeight)
    m_nRowsPerStrip = m_nHeight;    // best guess, to limit memory allocated

  // The opt-in path exposes decoded numeric samples in stored row order. It
  // does not normalize Orientation; this helper handles Z slices only in tiles.
  const bool validRawSample =
    (m_nBitsPerSample == 8 || m_nBitsPerSample == 16 ||
     m_nBitsPerSample == 32 || m_nBitsPerSample == 64) &&
    (m_nSampleFormat == SAMPLEFORMAT_UINT || m_nSampleFormat == SAMPLEFORMAT_INT ||
     (m_nSampleFormat == SAMPLEFORMAT_IEEEFP && m_nBitsPerSample >= 16));
  const bool validLegacySample =
    (m_nBitsPerSample >= 32 && m_nSampleFormat == SAMPLEFORMAT_IEEEFP) ||
    (m_nBitsPerSample < 32 && m_nSampleFormat == SAMPLEFORMAT_UINT);
  const bool validDepth = m_nImageDepth != 0 && m_nTileDepth != 0;
  const bool validVolumeLayout = m_nImageDepth == 1 ||
                                 (m_bTiled && m_bAllowRawLayout);
  const bool validTileDepth = m_bTiled || m_nTileDepth == 1;
  const bool validGeometry = validDepth && validVolumeLayout && validTileDepth;
  const bool validSample = m_bAllowRawLayout ? validRawSample : validLegacySample;
  const bool validOrientation = m_bAllowRawLayout
    ? (m_nOrientation >= ORIENTATION_TOPLEFT && m_nOrientation <= ORIENTATION_LEFTBOT)
    : m_nOrientation == ORIENTATION_TOPLEFT;
  if (!validGeometry || !validSample || !validOrientation) {
    Close();
    return false;
  }
  // fix up some common errors from malformed TIFF files (which could cause errors down the line)
  if (m_fXRes <= 0.0)
    m_fXRes = 96.0;
  if (m_fYRes <= 0.0)
    m_fYRes = 96.0;
  
  m_nCurStrip=(unsigned int)-1;
  m_nCurLine = 0;
  if (m_bTiled) {
    if (!SetupTiles(decodeBufferLimit, nRemainingTileBytes)) {
      TIFFError(szFname, "Invalid TIFF tile layout or tile band exceeds the configured decode-buffer limit");
      Close();
      return false;
    }
    return true;
  }

  tmsize_t stripSize = TIFFStripSize(m_hTif);
  if (stripSize <= 0 ||
      !checkedUInt32(static_cast<icUInt64Number>(stripSize), m_nStripSize)) {
    Close();
    return false;
  }

  if (m_nSamples>1 && m_nPlanar==PLANARCONFIG_SEPARATE) {
    m_nStripSamples = m_nSamples;
    //Only support bitspersample that fits on byte boundary
    if (m_nBitsPerSample%8) {
      Close();
      return false;
    }
    if (!calcBytesPerLine(m_nWidth, m_nBitsPerSample, m_nSamples, m_nBytesPerLine)) {
      Close();
      return false;
    }
    m_nBytesPerSample = m_nBitsPerSample / 8;
    if (m_nRowsPerStrip == 0 || !checkedUInt32Product(m_nWidth, m_nBytesPerSample, m_nBytesPerStripLine)) {
      Close();
      return false;
    }
    // A TIFF plane may end with a short final strip.  Use overflow-free ceiling
    // division so TIFFComputeStrip()'s sample-plane stride includes that strip.
    // The old floor division was only correct when ImageLength was an exact
    // multiple of RowsPerStrip, and Open() rejected every other separated TIFF.
    m_nStripsPerSample = m_nHeight / m_nRowsPerStrip;
    if (m_nHeight % m_nRowsPerStrip)
      m_nStripsPerSample++;
  }
  else {
    m_nStripSamples = 1;
    if (!calcBytesPerLine(m_nWidth, m_nBitsPerSample, m_nSamples, m_nBytesPerLine)) {
      Close();
      return false;
    }
  }
  
  // Just in case we had to recalc the strip byte count,
  //   it is safer to have the buffer too large than too small.
  // For separated data a strip holds one plane, not a full interleaved row, and
  // the buffer below already multiplies by m_nStripSamples. Using the interleaved
  // width here counted the samples a second time, growing the allocation with the
  // square of SamplesPerPixel; the phantom product also overflowed the 32-bit
  // check and rejected large but valid spectral images (#2228).
  unsigned int minStripSize = 0;
  const unsigned int nMinBytesPerStripLine = m_nStripSamples > 1 ? m_nBytesPerStripLine
                                                                 : m_nBytesPerLine;
  if (!checkedUInt32Product(m_nRowsPerStrip, nMinBytesPerStripLine, minStripSize)) {
    Close();
    return false;
  }
  m_nStripSize = std::max( m_nStripSize, minStripSize );
  
  unsigned int stripBufferSize = 0;
  if (!checkedUInt32Product(m_nStripSize, m_nStripSamples, stripBufferSize)) {
    Close();
    return false;
  }

  // Reject missing or out-of-file encoded data before allocating the decoded
  // strip buffer. A valid highly compressed strip may legitimately expand to
  // several GiB, so decoded size is not a validity test; its encoded extent is.
  TIFFSizeProc sizeProc = TIFFGetSizeProc(m_hTif);
  const uint64_t sourceSize = sizeProc
    ? static_cast<uint64_t>(sizeProc(TIFFClientdata(m_hTif))) : 0;
  const uint64_t stripCount = TIFFNumberOfStrips(m_hTif);
  const unsigned int planes = m_nStripSamples > 1 ? m_nStripSamples : 1;
  if (!sourceSize || !stripCount) {
    Close();
    return false;
  }
  for (unsigned int plane = 0; plane < planes; plane++) {
    const uint64_t strip = m_nStripSamples > 1
      ? static_cast<uint64_t>(plane) * m_nStripsPerSample : 0;
    if (strip >= stripCount || strip > std::numeric_limits<uint32_t>::max()) {
      Close();
      return false;
    }
    int offsetError = 0;
    int countError = 0;
    const uint64_t offset = TIFFGetStrileOffsetWithErr(
      m_hTif, static_cast<uint32_t>(strip), &offsetError);
    const uint64_t count = TIFFGetStrileByteCountWithErr(
      m_hTif, static_cast<uint32_t>(strip), &countError);
    if (offsetError || countError ||
        !isValidEncodedTiffExtent(m_hTif, offset, count, sourceSize)) {
      Close();
      return false;
    }
  }

  // Apply an explicit caller or environment containment budget when present.
  // With the default UINT_MAX value this is only the existing buffer-interface
  // representability check, not an arbitrary TIFF image-size policy.
  if (!stripBufferSize || stripBufferSize > decodeBufferLimit) {
    TIFFError(szFname,
              "Invalid TIFF strip buffer (%u bytes; configured maximum %u bytes)",
              stripBufferSize, decodeBufferLimit);
    Close();
    return false;
  }

  m_pStripBuf = static_cast<unsigned char*>(malloc((size_t)stripBufferSize));

  if (!m_pStripBuf) {
    Close();
    return false;
  }

  return true;
}

bool CTiffImg::GetDefaultDecodeBufferLimit(unsigned int &nBytes)
{
  return resolveDecodeBufferLimit(0, nBytes);
}


bool CTiffImg::ReadLine(unsigned char *pBuf)
{
  if (!m_hTif || !pBuf || m_bMetadataOnly)
    return false;
  if (m_bTiled)
    return m_bRead && m_nCurDepth < m_nImageDepth &&
           m_nCurLine < m_nHeight && ReadTileLine(pBuf);
  if (!m_bRead || m_nCurLine >= m_nHeight || m_nRowsPerStrip == 0 ||
      m_nSamples == 0 || m_nSamples > kMaxTiffSamples ||
      m_nStripSamples == 0 || m_nStripSamples > kMaxTiffSamples)
    return false;

  unsigned int nStrip = m_nCurLine / m_nRowsPerStrip;
  unsigned int nRowOffset = m_nCurLine % m_nRowsPerStrip;

  if (nStrip != m_nCurStrip) {
    // ReadLine copies complete rows from each decoded strip. Only the final
    // strip can contain fewer than RowsPerStrip rows.
    const unsigned int rows = std::min(m_nRowsPerStrip, m_nHeight - m_nCurLine);
    const unsigned int rowBytes = m_nStripSamples > 1 ? m_nBytesPerStripLine : m_nBytesPerLine;
    const uint64_t required = static_cast<uint64_t>(rows) * rowBytes;

    if (m_nStripSamples>1) {
      unsigned int s;
      unsigned char *pos = m_pStripBuf;
      uint64_t nStripOffset = 0;
      for (s=0; s<m_nStripSamples; s++) {
        const uint64_t stripIndex = static_cast<uint64_t>(nStrip) + nStripOffset;
        if (stripIndex > std::numeric_limits<uint32_t>::max())
          return false;
        const uint32_t strip = static_cast<uint32_t>(stripIndex);
        if (!isValidEncodedTiffStrile(m_hTif, strip)) {
          TIFFError("CTiffImg", "Invalid encoded TIFF strip extent");
          return false;
        }
        if (m_nCompress == COMPRESSION_JPEG &&
            !jpegStripDimensionsMatch(m_hTif, strip, m_nWidth, rows)) {
          TIFFError("CTiffImg", "JPEG strip dimensions do not match TIFF layout");
          return false;
        }
        const tmsize_t count = TIFFReadEncodedStrip(m_hTif, strip, pos,
                                                    m_nStripSize);
        if (count < 0 || static_cast<uint64_t>(count) < required) {
          return false;
        }
        nStripOffset += m_nStripsPerSample;
        // Each decoded plane occupies a whole m_nStripSize slot: the deplaning
        // loop below and WriteLine() both stride by m_nStripSize. Advancing by a
        // single row left every plane after the first at the wrong offset, so the
        // deplaned pixels came from unwritten buffer space (#2228).
        pos += m_nStripSize;
      }
    }
    else {
      if (!isValidEncodedTiffStrile(m_hTif, nStrip)) {
        TIFFError("CTiffImg", "Invalid encoded TIFF strip extent");
        return false;
      }
      if (m_nCompress == COMPRESSION_JPEG &&
          !jpegStripDimensionsMatch(m_hTif, nStrip, m_nWidth, rows)) {
        TIFFError("CTiffImg", "JPEG strip dimensions do not match TIFF layout");
        return false;
      }
      const tmsize_t count = TIFFReadEncodedStrip(m_hTif, nStrip, m_pStripBuf, m_nStripSize);
      if (count < 0 || static_cast<uint64_t>(count) < required)
        return false;
    }
    m_nCurStrip = nStrip;
  }

  if (m_nStripSamples>1) { //Sep to contig
    unsigned char *src, *dst;
    src = m_pStripBuf+nRowOffset*m_nBytesPerStripLine;
    dst = pBuf;
    unsigned int w, s;
    for (w=0; w<m_nWidth; w++) {
      unsigned char *pos = src;
      for (s=0; s<m_nSamples; s++) {
        memcpy(dst, pos, m_nBytesPerSample);
        dst += m_nBytesPerSample;
        pos += m_nStripSize;
      }
      src += m_nBytesPerSample;
    }
  }
  else {
    memcpy(pBuf, m_pStripBuf+nRowOffset*m_nBytesPerLine, m_nBytesPerLine);
  }
  m_nCurLine++;

  return true;
}

bool CTiffImg::WriteLine(unsigned char *pBuf)
{
  if (!m_hTif || !pBuf)
    return false;
  if (m_bTiled)
    return !m_bRead && m_nCurDepth < m_nImageDepth &&
           m_nCurLine < m_nHeight && WriteTileLine(pBuf);
  if (m_bRead || m_nCurLine >= m_nHeight ||
      m_nSamples == 0 || m_nSamples > kMaxTiffSamples ||
      m_nStripSamples == 0 || m_nStripSamples > kMaxTiffSamples)
    return false;

  if (m_nStripSamples>1) { //Contig to Sep
    const unsigned int rowOffset = m_nCurLine % m_nRowsPerStrip;
    unsigned char *src = pBuf;
    unsigned char *dst = m_pStripBuf + rowOffset * m_nBytesPerStripLine;
    unsigned int w, s;
    for (w=0; w<m_nWidth; w++) {
      unsigned char *pos = dst;
      for (s=0; s<m_nSamples; s++) {
        memcpy(pos, src, m_nBytesPerSample);
        src += m_nBytesPerSample;
        pos += m_nStripSize;
      }
      dst += m_nBytesPerSample;
    }
    if (rowOffset == m_nRowsPerStrip - 1 || m_nCurLine == m_nHeight - 1) {
      const unsigned int rows = rowOffset + 1;
      unsigned int encodedBytes = 0;
      if (!checkedUInt32Product(rows, m_nBytesPerStripLine, encodedBytes))
        return false;
      src = m_pStripBuf;
      const unsigned int strip = m_nCurLine / m_nRowsPerStrip;
      for (s=0; s<m_nSamples; s++) {
        // libtiff returns the number of bytes accepted, or -1 on error.
        if (TIFFWriteEncodedStrip(m_hTif, strip + s * m_nStripsPerSample,
                                  src, encodedBytes) !=
            static_cast<tmsize_t>(encodedBytes))
          return false;
        src += m_nStripSize;
      }
    }
  }
  // Unlike the encoded-strip call, TIFFWriteScanline() returns the codec's
  // status: 1 on success, but 0 (not just -1) when an encoder or flush fails.
  else if (TIFFWriteScanline(m_hTif, pBuf, m_nCurLine, 0) != 1)
    return false;

  m_nCurLine++;
  m_nCurStrip = m_nCurLine / m_nRowsPerStrip;

  return true;
}

unsigned int CTiffImg::GetDirectoryCount()
{
  if (!m_hTif || !m_bRead)
    return 0;
  const tdir_t selected = TIFFCurrentDirectory(m_hTif);
  if (!TIFFSetDirectory(m_hTif, 0))
    return 0;
  unsigned int count = 1;
  bool valid = true;
  while (!TIFFLastDirectory(m_hTif)) {
    if (count == 4096 || !TIFFReadDirectory(m_hTif)) {
      valid = false;
      break;
    }
    count++;
  }
  if (!TIFFSetDirectory(m_hTif, selected))
    return 0;
  return valid ? count : 0;
}

bool CTiffImg::CalcTileLayout(unsigned int nMaxTileBandBytes)
{
  if (!m_nTileWidth || !m_nTileHeight || !m_nWidth || !m_nHeight || !m_nSamples ||
      !m_nImageDepth || !m_nTileDepth ||
      (m_nBitsPerSample != 8 && m_nBitsPerSample != 16 &&
       m_nBitsPerSample != 32 && !(m_bAllowRawLayout && m_nBitsPerSample == 64)) ||
      (m_nPlanar != PLANARCONFIG_CONTIG && m_nPlanar != PLANARCONFIG_SEPARATE))
    return false;
  m_nBytesPerSample = m_nBitsPerSample / 8;
  if (!calcBytesPerLine(m_nWidth, m_nBitsPerSample, m_nSamples, m_nBytesPerLine))
    return false;
  unsigned int resolvedLimit = 0;
  if (!resolveDecodeBufferLimit(nMaxTileBandBytes, resolvedLimit))
    return false;
  const uint64_t limit = resolvedLimit;
  const uint64_t expectedRow = static_cast<uint64_t>(m_nTileWidth) *
    m_nBytesPerSample * (m_nPlanar == PLANARCONFIG_SEPARATE ? 1 : m_nSamples);
  if (!expectedRow || expectedRow > limit || m_nTileHeight > limit / expectedRow)
    return false;
  const uint64_t tileSliceSize = expectedRow * m_nTileHeight;
  if (m_nTileDepth > limit / tileSliceSize)
    return false;
  const uint64_t tileSize = tileSliceSize * m_nTileDepth;
  if (tileSize > static_cast<uint64_t>(std::numeric_limits<tmsize_t>::max()) ||
      !checkedUInt32(expectedRow, m_nTileRowSize) ||
      !checkedUInt32(tileSize, m_nTileSize))
    return false;
  m_nTilesAcross = m_nWidth / m_nTileWidth + (m_nWidth % m_nTileWidth != 0);
  const unsigned int planes = m_nPlanar == PLANARCONFIG_SEPARATE ? m_nSamples : 1;
  const unsigned int tilesDown = m_nHeight / m_nTileHeight + (m_nHeight % m_nTileHeight != 0);
  const unsigned int tilesDeep = m_nImageDepth / m_nTileDepth +
                                 (m_nImageDepth % m_nTileDepth != 0);
  if (!planes || !tilesDown || !tilesDeep ||
      m_nTilesAcross > static_cast<uint64_t>(std::numeric_limits<ttile_t>::max()) /
                       planes / tilesDown / tilesDeep)
    return false;
  if (m_nTileSize > limit / planes ||
      m_nTilesAcross > limit / planes / m_nTileSize)
    return false;
  const uint64_t bandSize = static_cast<uint64_t>(m_nTileSize) * m_nTilesAcross * planes;
  if (bandSize > limit ||
      !checkedUInt32(bandSize, m_nTileBandSize))
    return false;
  m_nTileBufferLimit = resolvedLimit;
  return true;
}

unsigned int CTiffImg::DepthTileCacheBytes() const
{
  if (!m_bRead || !m_nTileBandSize || m_nImageDepth <= 1 || m_nTileDepth <= 1)
    return 0;
  const unsigned int tileRows = 1 + (m_nHeight - 1) / m_nTileHeight;
  return tileRows <= m_nTileBufferLimit / m_nTileBandSize ? tileRows * m_nTileBandSize : 0;
}

unsigned int CTiffImg::TryCacheDepthTiles(unsigned int availableBytes)
{
  if (m_bDepthTileCache || m_nCurLine || m_nCurDepth || !m_pStripBuf)
    return 0;
  const unsigned int cacheBytes = DepthTileCacheBytes();
  if (cacheBytes <= m_nTileBufferBytes || cacheBytes - m_nTileBufferBytes > availableBytes)
    return 0;

  // A failed expansion leaves the one-band reader usable.
  auto *cache = static_cast<unsigned char*>(realloc(m_pStripBuf, cacheBytes));
  if (!cache)
    return 0;
  const unsigned int added = cacheBytes - m_nTileBufferBytes;
  memset(cache + m_nTileBufferBytes, 0, added);
  m_pStripBuf = cache;
  m_nTileBufferBytes = cacheBytes;
  m_bDepthTileCache = true;
  return added;
}

bool CTiffImg::SetupTiles(unsigned int nMaxTileBandBytes, unsigned int nRemainingTileBytes)
{
  if (!CalcTileLayout(nMaxTileBandBytes))
    return false;
  if (nRemainingTileBytes && m_nTileBandSize > nRemainingTileBytes)
    return false;
  const tmsize_t tileSize = TIFFTileSize(m_hTif);
  const tmsize_t rowSize = TIFFTileRowSize(m_hTif);
  // libtiff may report one Z slice as TIFFTileSize() for TileDepth > 1.
  // TIFFReadFromUserBuffer() can decode the full depth tile into our bounded
  // allocation. Check the reported size without multiplying it unchecked.
  const uint64_t reportedSize = tileSize > 0 ? static_cast<uint64_t>(tileSize) : 0;
  const bool sizeMatches = reportedSize == m_nTileSize ||
    (reportedSize && reportedSize <= UINT64_MAX / m_nTileDepth &&
     reportedSize * m_nTileDepth == m_nTileSize);
  if (tileSize <= 0 || rowSize <= 0 ||
      !sizeMatches ||
      static_cast<uint64_t>(rowSize) != m_nTileRowSize)
    return false; // Subsampled YCbCr is not an interleaved sample row.
  if (!m_nTileBandSize)
    return false;
  if (m_bRead) {
    TIFFSizeProc sizeProc = TIFFGetSizeProc(m_hTif);
    const uint64_t sourceSize = sizeProc
      ? static_cast<uint64_t>(sizeProc(TIFFClientdata(m_hTif))) : 0;
    const uint64_t tileCount = TIFFNumberOfTiles(m_hTif);
    const unsigned int planes = m_nPlanar == PLANARCONFIG_SEPARATE ? m_nSamples : 1;
    if (!sourceSize || !tileCount || !planes)
      return false;

    // The first decoded band is required before ReadLine() can return even one
    // row. Prove that each of its encoded tiles is present in the source before
    // allocating the potentially much larger decoded band. This rejects sparse
    // hostile directories without imposing a decoded-size policy on valid TIFFs.
    for (unsigned int s = 0; s < planes; s++) {
      for (unsigned int t = 0; t < m_nTilesAcross; t++) {
        const unsigned int x = t * m_nTileWidth;
        if (!TIFFCheckTile(m_hTif, x, 0, 0, static_cast<uint16_t>(s)))
          return false;
        const ttile_t index = TIFFComputeTile(m_hTif, x, 0, 0,
                                              static_cast<uint16_t>(s));
        if (index >= tileCount)
          return false;
        int offsetError = 0;
        int countError = 0;
        const uint64_t offset = TIFFGetStrileOffsetWithErr(m_hTif, index,
                                                            &offsetError);
        const uint64_t count = TIFFGetStrileByteCountWithErr(m_hTif, index,
                                                              &countError);
        if (offsetError || countError ||
            !isValidEncodedTiffExtent(m_hTif, offset, count, sourceSize))
          return false;
      }
    }
  }
  // Open shared readers at their minimum size. Only deep tiles need the
  // full cache up front to bound how often each tile is decoded.
  const unsigned int cacheBytes = DepthTileCacheBytes();
  const bool required = m_bRead &&
    std::min(m_nTileDepth, m_nImageDepth) > kMaxUncachedDepthTileSlices;
  if (required && (!cacheBytes || (nRemainingTileBytes && cacheBytes > nRemainingTileBytes))) {
    TIFFError("CTiffImg", "TIFF depth-tile cache exceeds the configured buffer limit");
    return false;
  }
  m_bDepthTileCache = cacheBytes &&
    (!nRemainingTileBytes || required || cacheBytes == m_nTileBandSize);
  const unsigned int bufferBytes = m_bDepthTileCache ? cacheBytes : m_nTileBandSize;
  m_pStripBuf = static_cast<unsigned char*>(calloc(1, bufferBytes));
  if (!m_pStripBuf)
    return false;
  // Record what is really retained: GetTileBandSize() is only the stride, and
  // a depth-tile cache holds one band per tile row.
  m_nTileBufferBytes = bufferBytes;
  return true;
}

bool CTiffImg::ReadTileLine(unsigned char *pBuf)
{
  const unsigned int tileRow = m_nCurLine / m_nTileHeight;
  const unsigned int tileY = tileRow * m_nTileHeight;
  const unsigned int tileZ = m_nCurDepth / m_nTileDepth * m_nTileDepth;
  const unsigned int row = m_nCurLine % m_nTileHeight;
  unsigned char *band = m_pStripBuf +
    (m_bDepthTileCache ? static_cast<size_t>(tileRow) * m_nTileBandSize : 0);
  const size_t depthOffset = static_cast<size_t>(m_nCurDepth % m_nTileDepth) *
                             m_nTileHeight * m_nTileRowSize;
  const unsigned int planes = m_nPlanar == PLANARCONFIG_SEPARATE ? m_nSamples : 1;
  // CalcTileLayout() independently proves that m_nTileSize fits tmsize_t,
  // including on 32-bit targets such as wasm32 (#2919).
  const tmsize_t tileBytes = static_cast<tmsize_t>(m_nTileSize);
  if (!row && (!m_bDepthTileCache || m_nCurDepth % m_nTileDepth == 0)) {
    std::vector<unsigned char> rawTile;
    for (unsigned int s = 0; s < planes; s++) {
      for (unsigned int t = 0; t < m_nTilesAcross; t++) {
        unsigned char *tile = band +
          (static_cast<size_t>(s) * m_nTilesAcross + t) * m_nTileSize;
        if (!TIFFCheckTile(m_hTif, t * m_nTileWidth, tileY, tileZ,
                           static_cast<uint16_t>(s)))
          return false;
        const ttile_t index = TIFFComputeTile(m_hTif, t * m_nTileWidth, tileY, tileZ,
                                             static_cast<uint16_t>(s));
        if (index >= TIFFNumberOfTiles(m_hTif))
          return false;
        if (m_nTileDepth > 1) {
          TIFFSizeProc sizeProc = TIFFGetSizeProc(m_hTif);
          const uint64_t sourceSize = sizeProc
            ? static_cast<uint64_t>(sizeProc(TIFFClientdata(m_hTif))) : 0;
          int offsetError = 0;
          int countError = 0;
          const uint64_t offset = TIFFGetStrileOffsetWithErr(m_hTif, index,
                                                              &offsetError);
          const uint64_t rawCount = TIFFGetStrileByteCountWithErr(m_hTif, index,
                                                                  &countError);
          if (offsetError || countError ||
              !isValidEncodedTiffExtent(m_hTif, offset, rawCount, sourceSize)) {
            TIFFError("CTiffImg", "Invalid encoded TIFF depth tile extent");
            return false;
          }
          const uint64_t rawLimit = std::min({
            static_cast<uint64_t>(m_nTileBufferLimit),
            static_cast<uint64_t>(std::numeric_limits<tmsize_t>::max()),
            static_cast<uint64_t>(rawTile.max_size())
          });
          if (rawCount > rawLimit) {
            TIFFError("CTiffImg", "Encoded TIFF depth tile exceeds the configured buffer limit");
            return false;
          }
          try {
            rawTile.resize(static_cast<size_t>(rawCount));
          }
          catch (const std::bad_alloc &) {
            TIFFError("CTiffImg", "Cannot allocate encoded TIFF depth tile buffer");
            return false;
          }
          const tmsize_t rawBytes = static_cast<tmsize_t>(rawCount);
          if (TIFFReadRawTile(m_hTif, index, rawTile.data(), rawBytes) != rawBytes ||
              TIFFReadFromUserBuffer(m_hTif, index, rawTile.data(), rawBytes,
                                     tile, tileBytes) != 1) {
            TIFFError("CTiffImg", "Cannot decode complete TIFF depth tile");
            return false;
          }
          // The public decoder also performs postdecode byte swapping. Do not
          // swap again for a file whose endian order differs from the host.
        }
        else if (TIFFReadEncodedTile(m_hTif, index, tile, tileBytes) != tileBytes) {
          TIFFError("CTiffImg", "Incomplete decoded TIFF tile");
          return false;
        }
      }
    }
  }
  for (unsigned int t = 0; t < m_nTilesAcross; t++) {
    const unsigned int x = t * m_nTileWidth;
    const unsigned int pixels = std::min(m_nTileWidth, m_nWidth - x);
    for (unsigned int s = 0; s < planes; s++) {
      const unsigned char *src = band +
        (static_cast<size_t>(s) * m_nTilesAcross + t) * m_nTileSize +
        depthOffset + static_cast<size_t>(row) * m_nTileRowSize;
      unsigned char *dst = pBuf + static_cast<size_t>(x) * m_nSamples * m_nBytesPerSample;
      if (planes == 1)
        memcpy(dst, src, static_cast<size_t>(pixels) * m_nSamples * m_nBytesPerSample);
      else {
        for (unsigned int p = 0; p < pixels; p++)
          memcpy(dst + (static_cast<size_t>(p) * m_nSamples + s) * m_nBytesPerSample,
                 src + static_cast<size_t>(p) * m_nBytesPerSample, m_nBytesPerSample);
      }
    }
  }
  m_nCurLine++;
  if (m_nCurLine == m_nHeight && m_nCurDepth + 1 < m_nImageDepth) {
    m_nCurLine = 0;
    m_nCurDepth++;
  }
  return true;
}

bool CTiffImg::WriteTileLine(const unsigned char *pBuf)
{
  const unsigned int row = m_nCurLine % m_nTileHeight;
  const unsigned int tileRow = m_nCurLine / m_nTileHeight;
  const unsigned int planes = m_nPlanar == PLANARCONFIG_SEPARATE ? m_nSamples : 1;
  const tmsize_t tileBytes = static_cast<tmsize_t>(m_nTileSize);
  if (!row)
    memset(m_pStripBuf, 0, m_nTileBandSize);
  for (unsigned int t = 0; t < m_nTilesAcross; t++) {
    const unsigned int x = t * m_nTileWidth;
    const unsigned int pixels = std::min(m_nTileWidth, m_nWidth - x);
    for (unsigned int s = 0; s < planes; s++) {
      unsigned char *dst = m_pStripBuf +
        (static_cast<size_t>(s) * m_nTilesAcross + t) * m_nTileSize +
        static_cast<size_t>(row) * m_nTileRowSize;
      const unsigned char *src = pBuf + static_cast<size_t>(x) * m_nSamples * m_nBytesPerSample;
      if (planes == 1)
        memcpy(dst, src, static_cast<size_t>(pixels) * m_nSamples * m_nBytesPerSample);
      else {
        for (unsigned int p = 0; p < pixels; p++)
          memcpy(dst + static_cast<size_t>(p) * m_nBytesPerSample,
                 src + (static_cast<size_t>(p) * m_nSamples + s) * m_nBytesPerSample,
                 m_nBytesPerSample);
      }
    }
  }
  if (row == m_nTileHeight - 1 || m_nCurLine == m_nHeight - 1) {
    for (unsigned int s = 0; s < planes; s++) {
      for (unsigned int t = 0; t < m_nTilesAcross; t++) {
        unsigned char *tile = m_pStripBuf +
          (static_cast<size_t>(s) * m_nTilesAcross + t) * m_nTileSize;
        const ttile_t index = TIFFComputeTile(m_hTif, t * m_nTileWidth,
          tileRow * m_nTileHeight, m_nCurDepth, static_cast<uint16_t>(s));
        if (TIFFWriteEncodedTile(m_hTif, index, tile, tileBytes) != tileBytes) {
          TIFFError("CTiffImg", "Incomplete encoded TIFF tile");
          return false;
        }
      }
    }
  }
  m_nCurLine++;
  if (m_nCurLine == m_nHeight && m_nCurDepth + 1 < m_nImageDepth) {
    m_nCurLine = 0;
    m_nCurDepth++;
  }
  return true;
}

unsigned int CTiffImg::GetPhoto()
{
  if (m_nPhoto == PHOTOMETRIC_RGB) {
    return PHOTO_RGB;
  }
  else if (m_nPhoto == PHOTOMETRIC_MINISBLACK) {
    return PHOTO_MINISBLACK;
  }
  else if (m_nPhoto == PHOTOMETRIC_MINISWHITE ||
           m_nPhoto==PHOTOMETRIC_SEPARATED) {
    return PHOTO_MINISWHITE;
  }
  else if (m_nPhoto==PHOTOMETRIC_CIELAB)
    return PHOTO_CIELAB;
  else if (m_nPhoto==PHOTOMETRIC_ICCLAB)
    return PHOTO_ICCLAB;
  else if (m_nPhoto==PHOTOMETRIC_PALETTE)
    // Palette TIFFs previously fell through to PHOTO_MINISWHITE and were silently
    // accepted; give them their own value so callers can reject them (#1381).
    return PHOTO_PALETTE;
  else
    // Report unrecognised photometrics as UNKNOWN rather than masking them as
    // PHOTO_MINISWHITE, so callers fail closed on unsupported input (#1380).
    return PHOTO_UNKNOWN;
}


bool CTiffImg::GetIccProfile(unsigned char *&pProfile, unsigned int &nLen)
{
  pProfile = NULL;
  nLen = 0;

  TIFFGetField(m_hTif, TIFFTAG_ICCPROFILE, &nLen, &pProfile);

  return pProfile!=NULL && nLen>0;
}

bool CTiffImg::SetIccProfile(unsigned char *pProfile, unsigned int nLen)
{
  return TIFFSetField(m_hTif, TIFFTAG_ICCPROFILE, nLen, pProfile) == 1;
}

#ifdef USEICCDEVNAMESPACE
} //namespace iccDEV
#endif
