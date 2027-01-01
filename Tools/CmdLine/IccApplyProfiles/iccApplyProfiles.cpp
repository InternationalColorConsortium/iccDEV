/*
    File:       CmdApplyProfiles.cpp

    Contains:   Console app that applies profiles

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
// -Modification to support iccMAX by Max Derhak in 2014
//
//////////////////////////////////////////////////////////////////////


#include <algorithm>
#include <cstdio>
#include <cstdlib>  // EXIT_FAILURE, used by the argument-contract guards in main()
#include <cerrno>
#include <chrono>
#include <climits>
#include <cstring>  // strcmp, used by the -h/--help contract guard in main()
#include <ctime>
#include <memory>
#include <new>
#include <string>
#include <vector>
#include "IccCmm.h"
#include "IccCmmThread.h"
#include "IccTagBasic.h"
#include "IccTagComposite.h"
#include "IccTagMPE.h"
#include "IccUtil.h"
#include "IccDefs.h"
#include "IccConnect.h"
#include "TiffImg.h"
#include "IccProfLibVer.h"
#include "IccLibConnectVer.h"
#include "IccCmdLineUtil.h"
#ifdef ICCDEV_TELEMETRY
#include "IccApplyTelemetry.h"
#endif
#include "IccSameFile.h"
#if defined(ICCDEV_LOCAL_PACKED_CPU) || defined(ICCDEV_LOCAL_PACKED_GPU)
#define ICCDEV_PACKED_TIFF
#include <filesystem>
#include <system_error>
#endif
// Limit fusion to baseline x86-64 SSE2 builds. The linked CMM's separate
// interpolation and quantization rounding is also checked at runtime.
#if defined(ICCDEV_LOCAL_PACKED_CPU) && (defined(_WIN32) || defined(__linux__)) && \
    defined(__x86_64__) && defined(__SSE2__) && !defined(__AVX__) && !defined(_M_ARM64EC) && \
    !defined(__FAST_MATH__) && !defined(_M_FP_FAST) && \
    (!defined(__FINITE_MATH_ONLY__) || !__FINITE_MATH_ONLY__) && !defined(ICCDEV_TELEMETRY)
#define ICCDEV_FUSED_PACKED_CPU
#include "PackedCpuClut.h"
#endif
#if defined(ICCDEV_FUSED_PACKED_CPU) || defined(ICCDEV_LOCAL_PACKED_GPU)
#include "PackedGpuProfile.h"
#endif
#ifdef ICCDEV_LOCAL_PACKED_GPU
#include "PackedGpu.h"
static constexpr unsigned long kMaxGpuBandRows = 4096;
#ifdef ICCDEV_PACKED_GPU_CUDA
static constexpr char kPackedGpuApi[] = "CUDA";
[[maybe_unused]] static constexpr char kPackedGpuMode[] = "cuda-packed-band";
#else
static constexpr char kPackedGpuApi[] = "OpenCL";
[[maybe_unused]] static constexpr char kPackedGpuMode[] = "opencl-packed-band";
#endif
#endif
#if !defined(_WIN32)
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

static FILE* OpenWriteTextFile(const std::string& path)
{
  // Export config paths are intentional caller-selected output files.

  // codeql[cpp/path-injection]
  return icOpenRegularWriteTextFile(path.c_str());
}

#ifdef ICCDEV_TELEMETRY
enum icTelemetryMode {
  icTelemetryOff,
  icTelemetryHuman,
  icTelemetryJsonl
};

struct CIccApplyTelemetry {
  CIccApplyTelemetry()
    : m_mode(icTelemetryOff), m_file(nullptr), m_sequence(0),
      m_startedEvent(false), m_terminalEvent(false) {}

  ~CIccApplyTelemetry()
  {
    // Once a receipt is armed, every exit leaves exactly one terminal record:
    // a failure between sidecar creation and run_started (profile, connect,
    // or source setup) must not leave an empty JSONL file.
    if (m_humanReceipt && !m_humanTerminal) {
      fprintf(stderr, "[%s] iccApplyProfiles: failed status=tool_failure reason=early_exit\n",
              TimestampUtc().c_str());
    }
    if (m_file && !m_terminalEvent) {
      try {
        Emit("run_failed", {
          {"status", "tool_failure"},
          {"exit_code", -1},
          {"reason", "early_exit"},
          {"completed_pixels", 0}
        });
      }
      catch (...) {
        // An allocation failure may also prevent writing the final receipt.
      }
    }
    if (m_file)
      fclose(m_file);
  }

  bool Open(const std::string& path)
  {
    if (path.empty())
      return false;

    m_file = icOpenNewRegularWriteTextFile(path.c_str());
    if (!m_file) {
      if (errno == EEXIST) {
        fprintf(stderr, "Telemetry file already exists: '%s'\n",
                icSanitizeConsoleText(path.c_str()).c_str());
      }
      else {
        fprintf(stderr, "Unable to create telemetry file '%s'\n",
                icSanitizeConsoleText(path.c_str()).c_str());
      }
      return false;
    }
    return true;
  }

  bool Emit(const char* event, json record)
  {
    if (m_mode != icTelemetryJsonl)
      return true;

    record["schema"] = "iccdev-apply-telemetry/v1";
    record["event"] = event;
    record["sequence"] = ++m_sequence;
    record["timestamp_utc"] = TimestampUtc();
    record["monotonic_elapsed_ms"] = ElapsedMs();

    const std::string line = record.dump();
    if (fwrite(line.data(), 1, line.size(), m_file) != line.size() ||
        fputc('\n', m_file) == EOF || fflush(m_file)) {
      fprintf(stderr, "Unable to write telemetry event '%s'\n", event);
      return false;
    }
    if (!strcmp(event, "run_started"))
      m_startedEvent = true;
    else if (!strcmp(event, "run_completed") || !strcmp(event, "run_failed"))
      m_terminalEvent = true;
    return true;
  }

  double ElapsedMs() const
  {
    return std::chrono::duration<double, std::milli>(
      std::chrono::steady_clock::now() - m_started).count();
  }

  static std::string TimestampUtc()
  {
    const std::time_t now = std::time(nullptr);
    struct tm utc;
#if defined(_WIN32)
    if (gmtime_s(&utc, &now))
      return std::string();
#else
    if (!gmtime_r(&now, &utc))
      return std::string();
#endif
    char text[32];
    if (!strftime(text, sizeof(text), "%Y-%m-%dT%H:%M:%SZ", &utc))
      return std::string();
    return text;
  }

  icTelemetryMode m_mode;
  FILE* m_file;
  unsigned long long m_sequence;
  bool m_startedEvent;
  bool m_terminalEvent;
  bool m_humanReceipt = false;
  bool m_humanTerminal = false;
  std::chrono::steady_clock::time_point m_started = std::chrono::steady_clock::now();
};
#endif

#ifdef ICCDEV_TELEMETRY
static bool ParseUnsignedMilliseconds(const char* value, unsigned long& parsed)
{
  char* end = nullptr;
  errno = 0;
  const unsigned long candidate = strtoul(value, &end, 10);
  if (errno || end == value || *end || !candidate || candidate > 3600000)
    return false;
  parsed = candidate;
  return true;
}
#endif

static bool ParseBandRows(const char* value, unsigned long& parsed, unsigned long maxRows = 64)
{
  char* end = nullptr;
  errno = 0;
  const unsigned long candidate = strtoul(value, &end, 10);
  if (errno || end == value || *end || !candidate || candidate > maxRows ||
      strspn(value, "0123456789") != strlen(value))
    return false;
  parsed = candidate;
  return true;
}

#ifdef ICCDEV_TELEMETRY
static bool OutputPathMustBeNew(const std::string& path, const char* description)
{
#if !defined(_WIN32)
  struct stat fileStatus;
  if (!lstat(path.c_str(), &fileStatus)) {
    fprintf(stderr, "%s already exists: '%s'\n", description,
            icSanitizeConsoleText(path.c_str()).c_str());
    return false;
  }
  if (errno != ENOENT) {
    fprintf(stderr, "Unable to inspect %s '%s'\n", description,
            icSanitizeConsoleText(path.c_str()).c_str());
    return false;
  }
#else
  FILE* existing = fopen(path.c_str(), "rb");
  if (existing) {
    fclose(existing);
    fprintf(stderr, "%s already exists: '%s'\n", description,
            icSanitizeConsoleText(path.c_str()).c_str());
    return false;
  }
#endif
  return true;
}
#endif

static bool GetFloatRowByteCount(unsigned int nWidth, int nSamples, size_t& nBytes)
{
  if (nSamples <= 0)
    return false;

#if defined(__SIZEOF_INT128__)
  __extension__ typedef unsigned __int128 CIccUInt128;
  const CIccUInt128 nByteCount = (CIccUInt128)nWidth *
                                 (CIccUInt128)(unsigned int)nSamples *
                                 (CIccUInt128)sizeof(icFloatNumber);

  if (nByteCount > (CIccUInt128)((size_t)-1))
    return false;

  nBytes = (size_t)nByteCount;
  return true;
#else
  const size_t nMaxSize = (size_t)-1;
  const size_t nWidthSize = (size_t)nWidth;
  const size_t nSampleSize = (size_t)nSamples;

  if (nWidthSize > nMaxSize / nSampleSize)
    return false;

  const size_t nValues = nWidthSize * nSampleSize;
  if (nValues > nMaxSize / sizeof(icFloatNumber))
    return false;

  nBytes = nValues * sizeof(icFloatNumber);
  return true;
#endif
}

static bool AddPixelBufSlack(size_t& nBytes)
{
  const size_t nMaxSize = (size_t)-1;
  const size_t nSlackBytes = 16 * sizeof(icFloatNumber);

  if (nBytes > nMaxSize - nSlackBytes)
    return false;

  nBytes += nSlackBytes;
  return true;
}

static bool MultiplySize(size_t nValue, size_t nCount, size_t& nResult)
{
  if (nCount && nValue > (size_t)-1 / nCount)
    return false;

  nResult = nValue * nCount;
  return true;
}

static icFloatNumber UnitClip(icFloatNumber v)
{
  if (std::isnan(v))
    return 0.0;
  if (std::isinf(v)) {
    if (v < 0.0)
      return 0.0;
    else
      return 1.0;
  }
  if (v < 0.0)
    return 0.0;
  if (v > 1.0)
    return 1.0;
  return v;
}

static icUInt8Number UnitClipToUInt8(icFloatNumber v)
{
  return static_cast<icUInt8Number>(UnitClip(v) * 255.0f + 0.5f);
}

#ifdef ICCDEV_LOCAL_PACKED_CPU
struct PackedCpuBand {
  const unsigned char *m_src;
  unsigned char *m_dst;
  unsigned m_workers;
  bool m_usedAllWorkers;
#ifdef ICCDEV_FUSED_PACKED_CPU
  const PackedCpuClut *m_clut;
#endif

  static const PackedCpuBand &ForWorker(void *data, unsigned index) noexcept {
    auto &band = *static_cast<PackedCpuBand *>(data);
    // Spans are numbered from zero. Only the last configured worker writes
    // this flag, and the caller reads it after all spans have completed.
    if (index + 1 == band.m_workers)
      band.m_usedAllWorkers = true;
    return band;
  }
};

#ifdef ICCDEV_FUSED_PACKED_CPU
static icStatusCMM ApplyPackedClutSpan(CIccApplyCmm &, unsigned index, icUInt32Number first,
                                       icUInt32Number count, void *userData) noexcept {
  const auto &band = PackedCpuBand::ForWorker(userData, index);
  band.m_clut->Apply(band.m_src + static_cast<size_t>(first) * 3,
                     band.m_dst + static_cast<size_t>(first) * 8, count);
  return icCmmStatOk;
}
#endif

static icStatusCMM ApplyPackedCpuSpan(CIccApplyCmm &worker, unsigned index, icUInt32Number first,
                                     icUInt32Number count, void *userData) noexcept {
  const auto &band = PackedCpuBand::ForWorker(userData, index);
  const unsigned char *src = band.m_src + static_cast<size_t>(first) * 3;
  unsigned char *dst = band.m_dst + static_cast<size_t>(first) * 8;
  // Each pool worker reuses its own fixed-size conversion buffers for this span.
  constexpr icUInt32Number chunkSize = 256;
  icFloatNumber input[chunkSize * 3], output[chunkSize * 8];
  while (count) {
    const icUInt32Number chunk = count < chunkSize ? count : chunkSize;
    for (icUInt32Number i = 0; i < chunk * 3; i++)
      input[i] = static_cast<icFloatNumber>(src[i]) / 255.0f;
    const icStatusCMM status = worker.Apply(output, input, chunk);
    if (status != icCmmStatOk)
      return status;
    for (icUInt32Number i = 0; i < chunk * 8; i++)
      dst[i] = UnitClipToUInt8(output[i]);
    src += chunk * 3;
    dst += chunk * 8;
    count -= chunk;
  }
  return icCmmStatOk;
}
#endif

#if defined(ICCDEV_FUSED_PACKED_CPU) || defined(ICCDEV_LOCAL_PACKED_GPU)
enum class PackedBackend { Cpu, Gpu };

static bool NativePackedArithmeticMatches([[maybe_unused]] PackedBackend backend)
{
  CIccCLUT clut(3, 8);
  if (!clut.Init(2) || !clut.Begin())
    return false;
  float *table = clut.GetData(0);
  for (unsigned i = 0; i < 64; i++)
    table[i] = static_cast<float>(i) / 100.0f;
  table[0] = 0x1.fffffep-2f;  // Nearest float below 0.5
  table[1] = 0.5f;
#ifdef ICCDEV_FUSED_PACKED_CPU
  PackedCpuClut fused;
  if (backend == PackedBackend::Cpu)
    fused.Init(table, 2);
#endif

  // Only the Apple arm64 packed kernel explicitly fuses its products.
  // Keep the GPU reference independent of the optional fused CPU worker.
#if defined(__APPLE__) && defined(__aarch64__)
  constexpr icUInt8Number firstByte = 78;
#else
  constexpr icUInt8Number firstByte = 79;
#endif
  // These bytes distinguish unfused interpolation, the opposite order of
  // the first two products, and reciprocal RGB scaling. The last two check
  // the native byte encoder on either side of a rounding boundary.
  const struct {
    volatile icUInt8Number rgb[3];  // Exercise runtime RGB division, as in the TIFF decoder.
    icUInt8Number channel, expected;
  } samples[] = {
    {{109, 164, 26}, 6, firstByte}, {{175, 121, 38}, 2, 83}, {{69, 193, 193}, 2, 73},
    {{0, 0, 0}, 0, 127}, {{0, 0, 0}, 1, 128}
  };
  for (const auto &sample : samples) {
    float src[3], dst[8];
    for (unsigned c = 0; c < 3; c++)
      src[c] = static_cast<float>(sample.rgb[c]) / 255.0f;
    clut.Interp3d(dst, src);
#ifdef ICCDEV_FUSED_PACKED_CPU
    if (backend == PackedBackend::Cpu) {
      const unsigned char rgb[] = {sample.rgb[0], sample.rgb[1], sample.rgb[2]};
      unsigned char packed[8];
      fused.Apply(rgb, packed, 1);
      for (unsigned c = 0; c < 8; ++c) {
        if (UnitClipToUInt8(dst[c]) != packed[c])
          return false;
      }
      continue;
    }
#endif
    if (UnitClipToUInt8(dst[sample.channel]) != sample.expected)
      return false;
  }
  return true;
}
#endif

static icUInt16Number UnitClipToUInt16(icFloatNumber v)
{
  return static_cast<icUInt16Number>(UnitClip(v) * 65535.0f + 0.5f);
}

// ICC.2 clin and ICC.1 clrt both identify colorants in data-channel order.
// Their PCS values can differ between characterizations of the same channels.
static bool ReadColorantNames(CIccProfile& profile, std::vector<std::string>& names)
{
  const unsigned int count = icGetSpaceSamples(profile.m_Header.colorSpace);
  if (profile.IsTagPresent(icSigColorantInfoTag)) {
    auto* info = dynamic_cast<CIccTagArray*>(profile.FindTag(icSigColorantInfoTag));
    if (!info || info->GetTagArrayType() != icSigColorantInfoArray || info->GetSize() != count)
      return false;
    for (unsigned int i = 0; i < count; i++) {
      auto* entry = dynamic_cast<CIccTagStruct*>(info->GetIndex(i));
      std::string name;
      if (!entry || !icGetTagText(entry->FindElem(icSigCinfNameMbr), name) || name.empty())
        return false;
      names.push_back(name);
    }
  }
  else if (profile.IsTagPresent(icSigColorantTableTag)) {
    auto* table = dynamic_cast<CIccTagColorantTable*>(profile.FindTag(icSigColorantTableTag));
    if (!table || table->GetSize() != count)
      return false;
    for (unsigned int i = 0; i < count; i++) {
      const auto& entry = (*table)[i];
      const char* name = reinterpret_cast<const char*>(entry.name);
      const char* end = std::find(name, name + sizeof(entry.name), '\0');
      names.emplace_back(name, end);
    }
  }
  return true;
}

static bool IsFullSpectralEncoding(CIccProfile& profile)
{
  const icHeader& h = profile.m_Header;
  const unsigned int channels = icGetSpaceSamples(h.colorSpace);
  if (!h.spectralPCS || channels != icGetSpaceSamples((icColorSpaceSignature)h.spectralPCS))
    return false;
  if (h.deviceSubClass == icGetSigVal("sref"))
    return true;
  // Legacy full-band fixtures predate the sref subclass and explicitly
  // identify the data vector with the spectral PCS by an identity DToB3.
  auto* tag = dynamic_cast<CIccTagMultiProcessElement*>(profile.FindTag(icSigDToB3Tag));
  return tag && !tag->NumElements() &&
         tag->NumInputChannels() == channels && tag->NumOutputChannels() == channels;
}

static bool SpectralInputMatches(CIccProfile& embedded, CIccProfile& assigned)
{
  const icHeader& image = embedded.m_Header;
  const icHeader& source = assigned.m_Header;
  if (image.colorSpace != source.colorSpace &&
      !(icIsSpaceCLR(image.colorSpace) && icIsSpaceCLR(source.colorSpace) &&
        icGetSpaceSamples(image.colorSpace) == icGetSpaceSamples(source.colorSpace)))
    return false;

  // An abridged six-channel decoder can reconstruct 36 PCS samples. Its
  // output grid is not the sampling grid of the six input channels.
  if (CIccInfo().IsValidSpectralSpace(image.colorSpace)) {
    auto* a = dynamic_cast<CIccTagSpectralRange*>(embedded.FindTag(icSigDeviceSpectralRangeTag));
    auto* b = dynamic_cast<CIccTagSpectralRange*>(assigned.FindTag(icSigDeviceSpectralRangeTag));
    if ((!a && embedded.IsTagPresent(icSigDeviceSpectralRangeTag)) ||
        (!b && assigned.IsTagPresent(icSigDeviceSpectralRangeTag)) ||
        !icSameSpectralRange(a ? a->m_spectralRange : image.spectralRange,
                             b ? b->m_spectralRange : source.spectralRange) ||
        !icSameSpectralRange(a ? a->m_biSpectralRange : image.biSpectralRange,
                             b ? b->m_biSpectralRange : source.biSpectralRange))
      return false;
  }
  else if (!source.spectralPCS ||
           (image.deviceSubClass == icGetSigVal("sref") &&
            icGetSpaceSamples(image.colorSpace) < icGetSpaceSamples((icColorSpaceSignature)image.spectralPCS) &&
            IsFullSpectralEncoding(assigned)) ||
           (IsFullSpectralEncoding(embedded) &&
            (source.spectralPCS != image.spectralPCS ||
             !icSameSpectralRange(source.spectralRange, image.spectralRange) ||
             !icSameSpectralRange(source.biSpectralRange, image.biSpectralRange))))
    return false;
  std::vector<std::string> embeddedNames, assignedNames;
  return ReadColorantNames(embedded, embeddedNames) && ReadColorantNames(assigned, assignedNames) &&
         (embeddedNames.empty() || assignedNames.empty() || embeddedNames == assignedNames);
}

static CIccProfile* AssignedSourceProfile(CIccConnectCmm& connect)
{
  if (auto* search = connect.GetSearchCmm())
    return search->GetSourceProfile();
  CIccThreadedCmm* threaded = connect.GetThreadedCmm();
  CIccCmm* cmm = threaded ? threaded->GetBaseCmm() : connect.GetCmm();
  CIccXform* first = cmm ? cmm->GetFirstXform() : nullptr;
  return first ? first->GetProfilePtr() : nullptr;
}

// An identity MID carries its input channel names in the multiplex type
// array. Four nc channels alone could describe a different set of inks.
static bool IsCmykProcessSelector(CIccProfile* profile)
{
  if (!profile || profile->m_Header.deviceClass != icSigMultiplexIdentificationClass)
    return false;
  auto* map = dynamic_cast<CIccTagMultiProcessElement*>(profile->FindTag(icSigAToM0Tag));
  auto* names = dynamic_cast<CIccTagArray*>(profile->FindTag(icSigMultiplexTypeArrayTag));
  if (!map || map->NumElements() || map->NumInputChannels() != 4 || map->NumOutputChannels() != 4 ||
      !names || names->GetTagArrayType() != icSigUtf8TextTypeArray || names->GetSize() != 4)
    return false;
  static const char* const inks[] = {"Process Cyan", "Process Magenta", "Process Yellow", "Process Black"};
  for (unsigned int i = 0; i < 4; i++) {
    std::string name;
    if (!icGetTagText(names->GetIndex(i), name) || name != inks[i])
      return false;
  }
  return true;
}

// Prints a specific reason and sets reported when one is known; the caller
// prints a generic sample-count diagnostic otherwise.
static bool CheckSourceSamples(CTiffImg& image, CIccConnectCmm& connect,
                               unsigned char* profileBytes, unsigned int profileSize,
                               bool usingEmbedded, bool sourceBase, bool& reported)
{
  reported = false;
  const unsigned int samples = image.GetSamples();
  const icColorSpaceSignature space = connect.GetSourceSpace();
  const unsigned int channels = icGetSpaceSamples(space);
  const unsigned int extras = image.GetExtraSamples();
  const unsigned int photo = image.GetTiffPhotometric();
  const bool monochrome = photo == PHOTOMETRIC_MINISBLACK || photo == PHOTOMETRIC_MINISWHITE;
  if (!channels || channels > samples)
    return false;
  if (sourceBase && (!monochrome || space != icSigGrayData || channels != 1))
    return false;
  bool hasUnspecified = false;
  unsigned int trailingAuxiliaries = 0;

  // libtiff can repair a present tag or expose obsolete Matteing as extras.
  // Only the selected IFD's physical tag can authorize a channel split.
  const auto extraTag = image.GetExtraSamplesTagPresence();
  if (extraTag == CTiffImg::ExtraSamplesTagUnknown ||
      (extraTag == CTiffImg::ExtraSamplesTagAbsent && image.HasStoredExtraSamples()))
    return false;
  if (extraTag == CTiffImg::ExtraSamplesTagPresent) {
    if (!image.HasStoredExtraSamples() || !image.HasStoredExtraSamplesCount() ||
        image.GetStoredExtraSamplesCount() != extras ||
        !image.HasStoredExtraSamplesValues())
      return false;
    const auto& types = image.GetStoredExtraSamplesValues();
    if (types.size() != extras || extras > samples)
      return false;
    for (unsigned int i = 0; i < extras; i++) {
      if (types[i] == EXTRASAMPLE_ASSOCALPHA) {
        reported = true;
        fprintf(stderr, "Associated alpha requires unpremultiplication before color conversion.\n");
        return false;
      }
      if (types[i] != EXTRASAMPLE_UNSPECIFIED && types[i] != EXTRASAMPLE_UNASSALPHA)
        return false;
      if (types[i] != EXTRASAMPLE_UNSPECIFIED && samples - extras + i < channels)
        return false;
      if (types[i] == EXTRASAMPLE_UNSPECIFIED)
        hasUnspecified = true;
      trailingAuxiliaries = types[i] == EXTRASAMPLE_UNASSALPHA ? trailingAuxiliaries + 1 : 0;
    }
  }

  // The embedded header describes this IFD even when a different first
  // profile was assigned explicitly. A hybrid can also identify a base view.
  std::unique_ptr<CIccProfile> embedded;
  if (samples > 1 && profileBytes)
    embedded.reset(OpenIccProfile(profileBytes, profileSize, true));
  if (embedded && ((embedded->m_Header.spectralPCS && icIsSpaceCLR(embedded->m_Header.colorSpace)) ||
                   CIccInfo().IsValidSpectralSpace(embedded->m_Header.colorSpace))) {
    const unsigned int encodedChannels = icGetSpaceSamples(embedded->m_Header.colorSpace);
    if (encodedChannels > samples || samples - encodedChannels > trailingAuxiliaries) {
      reported = true;
      fprintf(stderr, "Embedded spectral encoding describes %u channels in a TIFF with %u samples.\n",
              encodedChannels, samples);
      return false;
    }
    if (space == embedded->GetParentColorSpace() && channels == samples - extras)
      return true;
    if (channels != encodedChannels) {
      reported = true;
      fprintf(stderr, "Spectral TIFF requires a source profile for its %u encoded channels.\n", encodedChannels);
      return false;
    }
    if (channels != samples) {
      reported = true;
      fprintf(stderr, "Cannot preserve trailing alpha during full spectral conversion.\n");
      return false;
    }
    if (!usingEmbedded) {
      CIccProfile* assigned = AssignedSourceProfile(connect);
      if (!assigned || !SpectralInputMatches(*embedded, *assigned)) {
        reported = true;
        fprintf(stderr, "Source profile does not match the embedded spectral encoding.\n");
        return false;
      }
    }
    return true;
  }
  if (!extras)
    return channels == samples;
  if (monochrome) {
    if (channels == samples)
      return true;  // Explicit full-band assignment to an uncharacterized stack.
    if (channels != 1 || space != icSigGrayData || samples - extras != 1)
      return false;
    if (hasUnspecified && !sourceBase && (!embedded || embedded->m_Header.colorSpace != icSigGrayData)) {
      reported = true;
      fprintf(stderr, "Ambiguous grayscale TIFF with unspecified extra samples; use --source-base to select Gray.\n");
      return false;
    }
    return true;
  }
  // A full-channel profile can consume unspecified extras. Validate the TIFF
  // base against the hybrid parent or an embedded base profile. Alpha was
  // excluded as an input above.
  icColorSpaceSignature baseSpace = space;
  if (hasUnspecified && channels == samples && icIsSpaceCLR(space)) {
    // An unprofiled RGB stack can be assigned the same hybrid externally.
    const CIccProfile *hybrid = profileBytes ? embedded.get() : AssignedSourceProfile(connect);
    if (hybrid && space == hybrid->m_Header.colorSpace &&
        hybrid->GetParentColorSpace() != icSigNoColorData)
      baseSpace = hybrid->GetParentColorSpace();
    else if (embedded && !usingEmbedded &&
             icGetSpaceSamples(embedded->m_Header.colorSpace) == samples - extras)
      baseSpace = embedded->m_Header.colorSpace;
  }
  if (icGetSpaceSamples(baseSpace) != samples - extras)
    return false;
  if (photo == PHOTOMETRIC_RGB)
    return baseSpace == icSigRgbData;
  if (photo == PHOTOMETRIC_CIELAB || photo == PHOTOMETRIC_ICCLAB)
    return baseSpace == icSigLabData || baseSpace == icSigXYZData;
  if (photo == PHOTOMETRIC_SEPARATED) {
    uint16_t inkset = INKSET_CMYK;
    TIFFGetFieldDefaulted(image.GetTiffHandle(), TIFFTAG_INKSET, &inkset);
    if (inkset != INKSET_CMYK)
      return icIsSpaceCLR(baseSpace);
    if (baseSpace == icSigCmykData)
      return true;
    return !usingEmbedded && channels == 4 && icIsSpaceCLR(space) &&
           IsCmykProcessSelector(AssignedSourceProfile(connect));
  }
  return true;
}


void Usage(FILE* stream) 
{
  fprintf(stream, "iccApplyProfiles built with IccProfLib version " ICCPROFLIBVER ", IccLibConnect Version " ICCLIBCONNECTVER "\n");
  fprintf(stream, "libtiff: %s\n\n", icTiffRuntimeVersion().c_str());

  fprintf(stream, "Usage: iccApplyProfiles {--quiet} {--threads N} {--ifd N} {--source-base} --cfg config_file\n\n");
  fprintf(stream, "  --version prints tool and linked-library versions only.\n");
#ifdef ICCDEV_TELEMETRY
  fprintf(stream, "  --verbose writes a resolved-operation receipt to stderr.\n");
  fprintf(stream, "  --debug writes verbose receipt plus batch progress to stderr.\n");
#ifdef ICC_APPLY_BATCH_TIMING
  fprintf(stream, "  This build also logs batch start, completion, and elapsed time with --debug.\n");
#endif
  fprintf(stream, "  --telemetry=off|human|jsonl (or --telemetry MODE) selects receipts; off is the default.\n");
  fprintf(stream, "  --telemetry=human writes UTC receipt and progress lines to stderr.\n");
  fprintf(stream, "  --telemetry=jsonl requires --telemetry-file FILE, a new JSONL sidecar path.\n");
  fprintf(stream, "  --telemetry-interval-ms N sets the minimum progress interval (default 1000 ms).\n");
  fprintf(stream, "  --evidence-file writes the final immutable JSON receipt after output close.\n");
  fprintf(stream, "  Legacy --evidence-json remains accepted as an alias for --evidence-file.\n\n");
#endif
  fprintf(stream, "  --quiet suppresses normal progress output.\n");
#ifdef ICCDEV_LOCAL_PACKED_GPU
  fprintf(stream, "  --gpu-packed selects the experimental RGB8 to 8CLR8 %s trilinear device-link path.\n",
          kPackedGpuApi);
  fprintf(stream, "  Use a V5 A2B0 mpet with one uniform 3-to-8 CLUT (iccApplyToLink option 1, range 0..1).\n");
  fprintf(stream, "  GPU band height adapts to TIFF width. Set ICCDEV_GPU_BAND_ROWS (1..%lu) to cap rows per launch.\n",
          kMaxGpuBandRows);
#endif
#ifdef ICCDEV_LOCAL_PACKED_CPU
  fprintf(stream, "  --cpu-packed runs RGB8 to 8CLR8 conversion and standard CMM application on the --threads workers.\n");
#endif
#ifdef ICCDEV_PACKED_TIFF
  fprintf(stream, "  --dst-strip-rows N writes 1..64 rows per strip for packed, uncompressed contiguous 8CLR8 outputs (default 1).\n");
  fprintf(stream, "  --batch-list pairs.json replaces the two positional TIFF paths with up to 256 [input,output] pairs.\n");
  fprintf(stream, "  Batch paths use the current directory. One process handles all pairs with the same profile arguments.\n");
#endif
  fprintf(stream, "  Global options may be combined in any order before --cfg or the alternate-form arguments.\n");
  fprintf(stream, "  Optional: --threads [N] (use 0..%d worker threads; 0=hardware concurrency, 1=single-threaded)\n",
         CIccThreadedCmm::GetMaxThreads());
  fprintf(stream, "  Optional: --ifd N (select main TIFF directory 0..4095; default 0)\n");
  fprintf(stream, "  --source-base selects the Gray base plane of an ambiguous grayscale TIFF with unspecified extra samples.\n");
  fprintf(stream, "  Optional: --cfg config_file (use JSON formatted configuration file to define apply options)\n\n");

  fprintf(stream, "Alt-Usage: iccApplyProfiles {--threads N} {--ifd N} {--source-base} {--exportcfg config_file} src_tiff_file dst_tiff_file dst_sample_encoding dst_compression dst_planar dst_embed_icc interpolation {{-ENV:sig value} profile_file_path rendering_intent {-PCC connection_conditions_path}}\n\n");
  fprintf(stream, "  Optional: --threads [N] (use 0..%d worker threads; 0=hardware concurrency, 1=single-threaded)\n",
         CIccThreadedCmm::GetMaxThreads());
  fprintf(stream, "  Optional: --exportcfg config_file (create config_file based on rest of arguments)\n");
  fprintf(stream, "  Legacy single-dash forms (-threads, -cfg, and -exportcfg) remain accepted.\n\n");
  fprintf(stream, "  For dst_sample_encoding:\n");
  fprintf(stream, "    0 - Same as src\n");
  fprintf(stream, "    1 - icEncode8Bit\n");
  fprintf(stream, "    2 - icEncode16Bit\n");
  fprintf(stream, "    3 - icEncodeFloat\n\n");

  fprintf(stream, "  For dst_compression:\n");
  fprintf(stream, "    0 - No compression\n");
  fprintf(stream, "    1 - LZW compression\n\n");

  fprintf(stream, "  For dst_planar:\n");
  fprintf(stream, "    0 - Contig\n");
  fprintf(stream, "    1 - Separation\n\n");

  fprintf(stream, "  For dst_embed_icc:\n");
  fprintf(stream, "    0 - Do not Embed\n");
  fprintf(stream, "    1 - Embed Last ICC (DeviceLink profiles cannot be embedded)\n\n");

  fprintf(stream, "  For interpolation:\n");
  fprintf(stream, "    0 - Linear\n");
  fprintf(stream, "    1 - Tetrahedral\n\n");

  fprintf(stream, "  For rendering_intent:\n");
  fprintf(stream, "    0 - Perceptual\n");
  fprintf(stream, "    1 - Relative\n");
  fprintf(stream, "    2 - Saturation\n");
  fprintf(stream, "    3 - Absolute\n");
  fprintf(stream, "    10 - Perceptual without D2Bx/B2Dx\n");
  fprintf(stream, "    11 - Relative without D2Bx/B2Dx\n");
  fprintf(stream, "    12 - Saturation without D2Bx/B2Dx\n");
  fprintf(stream, "    13 - Absolute without D2Bx/B2Dx\n");
  fprintf(stream, "    20 - Preview Perceptual\n");
  fprintf(stream, "    21 - Preview Relative\n");
  fprintf(stream, "    22 - Preview Saturation\n");
  fprintf(stream, "    23 - Preview Absolute\n");
  fprintf(stream, "    30 - Gamut\n");
  fprintf(stream, "    33 - Gamut Absolute\n");
  fprintf(stream, "    40 - Perceptual with BPC\n");
  fprintf(stream, "    41 - Relative Colorimetric with BPC\n");
  fprintf(stream, "    42 - Saturation with BPC\n");
  // #2262: the acronym was transposed, B-D-R-F -- ICC.2-2023 9.2.14-17 and
  // 9.2.26-29 spell the tags brdfAToB0Tag..brdfDToB3Tag, and the library's own
  // identifiers already agree (icXformLutBRDFParam, icSigBRDFDToB0Tag,
  // CIccStructBRDF).  The same three lines carry the typo in iccApplyNamedCmm
  // and iccApplyToLink and are corrected there too.
  //
  // The four codes also take a rendering intent in their units digit, which
  // printing them as flat values said they did not: CIccXform::Create() indexes
  // a four-entry tag array with nTagIntent in each of the
  // icXformLutBRDFParam..icXformLutMCS cases, and the decode that feeds it
  // falls through its type switch for 5..8, so "nIntent % 10" reaches the
  // intent unchanged.  80 is qualified because it is the one code where that is
  // only half true: icXformLutMCS offsets by nTagIntent on its MVIS/Output
  // branch (MToS0..3, MToB0..3) but reads a single AToM0Tag for
  // MultiplexIdentification/Input and a single MToA0Tag for MultiplexLink, so
  // 80..83 are indistinguishable in the to-MCS direction.
  //
  // Written in the "NN + Intent" form iccApplyNamedCmm uses for its 10/20/40
  // rows rather than enumerated in this screen's own style:
  // spelling out 50..53, 60..63, 70..73 and 80..83 would add twelve lines to
  // say the same thing, and this way the three tools' BRDF and MCS rows agree
  // line for line -- nothing had ever compared them, which is how the same
  // three transforms came to be named two different ways.
  fprintf(stream, "    50 + Intent - BRDF Parameters\n");
  fprintf(stream, "    60 + Intent - BRDF Direct\n");
  fprintf(stream, "    70 + Intent - BRDF MCS Parameters\n");
  fprintf(stream, "    80 + Intent - MCS connection (Intent applies to MToS/MToB only)\n");
  fprintf(stream, "  +1000 - Use Luminance based PCS adjustment\n");
  fprintf(stream, " +10000 - Use V5 sub-profile if present\n");
}

//===================================================

// Windows batch entries own their UTF-16 names for the duration of RunApply.
// All other invocations continue to use the original narrow command line.
struct NativeImagePaths {
  const wchar_t *input = nullptr;
  const wchar_t *output = nullptr;

  bool OutputExists(const std::string &name) const {
#ifdef _WIN32
    if (output)
      return GetFileAttributesW(output) != INVALID_FILE_ATTRIBUTES;
#endif
    CIccFileIO file;
    return file.Open(name.c_str(), "rb");
  }

  int RemoveOutput(const std::string &name) const {
#ifdef _WIN32
    if (output)
      return _wremove(output);
#endif
    return remove(name.c_str());
  }
};

// #2692: every file a run reads -- the source image, the --cfg document, each
// profile in the chain with its PCC file, and search mode's pccWeights.  An
// output naming any of them destroyed it: the source TIFF is still being read
// when the output is created, and a PCC profile is opened for loading tags
// on demand.
static bool OutputIsAnInput(const char *szOut, const CIccCfgImageApply &cfgApply,
                            const std::string &cfgFile,
                            const CIccCfgProfileArray &profiles,
                            const CIccCfgPccWeightArray &pccWeights,
                            NativeImagePaths native = {})
{
  if (icOutputIsInput(szOut, cfgApply.m_srcImgFile.c_str(), native.output, native.input) ||
      icOutputIsInput(szOut, cfgFile.c_str(), native.output))
    return true;

  for (size_t i = 0; i < profiles.size(); i++) {
    if (profiles[i] &&
        (icOutputIsInput(szOut, profiles[i]->m_iccFile.c_str(), native.output) ||
         icOutputIsInput(szOut, profiles[i]->m_pccFile.c_str(), native.output)))
      return true;
  }
  for (size_t i = 0; i < pccWeights.size(); i++) {
    if (pccWeights[i] && icOutputIsInput(szOut, pccWeights[i]->m_pccPath.c_str(), native.output))
      return true;
  }
  return false;
}

#ifdef ICCDEV_PACKED_TIFF
struct TiffHostPhases {
  using Clock = std::chrono::steady_clock;
  using Ns = std::chrono::nanoseconds;
  bool enabled = false;
#ifdef _WIN32
  LARGE_INTEGER qpcStart{}, qpcEnd{}, qpcFrequency{};
#endif
  Ns tiffOpen{}, tiffRead{}, tiffWrite{}, tiffFinalize{}, profileSetup{}, gpuPrepare{},
     apply{}, packedCpuWorker{}, pixelConvert{}, scalarRow{}, gpuTeardown{};

  struct Span {
    explicit Span(Ns *sum) : elapsed(sum) {
      if (elapsed)
        started = Clock::now();
    }
    ~Span() {
      if (elapsed)
        *elapsed += std::chrono::duration_cast<Ns>(Clock::now() - started);
    }
    Ns *elapsed;
    Clock::time_point started;
  };

  template <typename F>
  auto Measure(Ns &elapsed, F operation) -> decltype(operation()) {
    Span span(enabled ? &elapsed : nullptr);
    return operation();
  }

  void Report(Ns mainTime, unsigned images, int exitCode) const {
    const Ns measured = tiffOpen + tiffRead + tiffWrite + tiffFinalize + profileSetup +
                        gpuPrepare + apply + packedCpuWorker + pixelConvert + scalarRow + gpuTeardown;
    const json fields = {
      {"event", "tiff_host_phases"}, {"images", images}, {"exit_code", exitCode},
#ifdef _WIN32
      {"qpc_start_ticks", qpcStart.QuadPart}, {"qpc_end_ticks", qpcEnd.QuadPart},
      {"qpc_frequency_hz", qpcFrequency.QuadPart},
#endif
      {"main_ns", mainTime.count()}, {"tiff_open_ns", tiffOpen.count()},
      {"tiff_read_ns", tiffRead.count()}, {"tiff_write_ns", tiffWrite.count()},
      {"tiff_finalize_ns", tiffFinalize.count()}, {"profile_setup_ns", profileSetup.count()},
      {"gpu_prepare_ns", gpuPrepare.count()}, {"apply_ns", apply.count()},
      {"packed_cpu_worker_ns", packedCpuWorker.count()},
      {"pixel_convert_ns", pixelConvert.count()}, {"scalar_row_ns", scalarRow.count()},
      {"gpu_teardown_ns", gpuTeardown.count()}, {"other_ns", (mainTime - measured).count()}
    };
    fprintf(stderr, "%s\n", fields.dump().c_str());
  }
};

// Stock builds compile the expressions directly. The experimental binary
// reads the clock only when its process was started with phase timing enabled.
#define ICC_TIFF_MEASURE(field, ...) phases.Measure(phases.field, [&] { return __VA_ARGS__; })
#define ICC_TIFF_SCOPE(field) TiffHostPhases::Span phaseSpan(phases.enabled ? &phases.field : nullptr)
#else
#define ICC_TIFF_MEASURE(field, ...) (__VA_ARGS__)
#define ICC_TIFF_SCOPE(field) ((void)0)
#endif

#ifdef ICCDEV_PACKED_TIFF
struct PackedRun {
#ifdef ICCDEV_LOCAL_PACKED_GPU
  PackedGpu m_gpu;
#endif
  unsigned m_images = 0;
  int m_packedCpuThreads = 0;
  unsigned m_allWorkerImages = 0;
#ifdef ICCDEV_FUSED_PACKED_CPU
  unsigned m_fusedCpuImages = 0;
  bool m_shareFusedWorkers = false;
  std::unique_ptr<CIccConnectCmm> m_workerOwner;
  CIccApplyThreadedCmm *m_fusedWorkers = nullptr;
#endif
};

static int RunApply(int argc, const char** argv, PackedRun &run, TiffHostPhases &phases,
                    NativeImagePaths native = {});

// The batch guard compares each output with many other paths before creating
// any files. Resolve each pathname once, including existing symlink parents.
struct BatchPath {
  std::string m_name;
#ifdef _WIN32
  std::wstring m_wide;
  const wchar_t *WidePath() const { return m_wide.c_str(); }
#else
  const wchar_t *WidePath() const { return nullptr; }
#endif
  std::filesystem::path m_canonical;
  bool m_mayExist;

  explicit BatchPath(const std::filesystem::path &name) : m_name(name.u8string()) {
#ifdef _WIN32
    m_wide = name.native();
#endif
    std::error_code ec;
    m_canonical = std::filesystem::weakly_canonical(name, ec);
    if (ec)
      m_canonical.clear();
    m_mayExist = std::filesystem::exists(name, ec) || ec;
  }

  bool Aliases(const BatchPath &other) const {
    if (!m_canonical.empty() && !other.m_canonical.empty() &&
        icSameOutputPathName(m_canonical, other.m_canonical))
      return true;
    return m_mayExist && other.m_mayExist &&
           icIsSameFile(m_name.c_str(), other.m_name.c_str(), WidePath(), other.WidePath());
  }
};

static int RunBatch(const char *manifest, const std::vector<const char*> &prefix,
                    int count, const char **settings, PackedRun &run, TiffHostPhases &phases)
{
  json pairs;
  // RunApply parses the positional settings exactly as for a single image.
  if (count < 7 || !loadJsonFrom(pairs, manifest) || !pairs.is_array() ||
      pairs.empty() || pairs.size() > 256) {
    fprintf(stderr, "--batch-list requires 1..256 TIFF pairs and positional transform settings\n");
    return EXIT_FAILURE;
  }
  const BatchPath manifestPath(manifest);
  std::vector<std::pair<BatchPath, BatchPath>> files;
  for (const auto &pair : pairs) {
    if (!pair.is_array() || pair.size() != 2 || !pair[0].is_string() || !pair[1].is_string()) {
      fprintf(stderr, "Expected an [input,output] string pair in the batch list\n");
      return EXIT_FAILURE;
    }
    std::filesystem::path paths[2];
    for (int i = 0; i < 2; ++i) {
      const auto &path = pair[i].get_ref<const std::string&>();
      if (path.empty() || path.find('\0') != std::string::npos) {
        fprintf(stderr, "Invalid TIFF pathname in batch list\n");
        return EXIT_FAILURE;
      }
      std::error_code ec;
      // JSON strings are UTF-8, independent of the Windows ANSI code page.
      paths[i] = std::filesystem::absolute(std::filesystem::u8path(path), ec);
      if (ec) {
        fprintf(stderr, "Unable to resolve batch pathname\n");
        return EXIT_FAILURE;
      }
    }
    files.emplace_back(paths[0], paths[1]);
  }

  // A previous image's destination must never replace a later input.
  for (size_t i = 0; i < files.size(); ++i) {
    const BatchPath &out = files[i].second;
    if (out.Aliases(manifestPath)) {
      fprintf(stderr, "Batch output aliases the batch list\n");
      return EXIT_FAILURE;
    }
    for (size_t j = 0; j < files.size(); ++j) {
      if (out.Aliases(files[j].first) ||
          (j < i && out.Aliases(files[j].second))) {
        fprintf(stderr, "Batch output aliases an input or another output\n");
        return EXIT_FAILURE;
      }
    }
  }
#ifdef ICCDEV_FUSED_PACKED_CPU
  run.m_shareFusedWorkers = files.size() > 1;
#endif
  for (size_t i = 0; i < files.size(); ++i) {
    const auto &image = files[i];
#ifdef __APPLE__
    // A case-insensitive or normalizing volume can make distinct spellings
    // aliases only apparent to stat() once the first output has been created.
    for (size_t j = 0; j < i; ++j) {
      if (icIsSameFile(image.second.m_name.c_str(), files[j].second.m_name.c_str())) {
        fprintf(stderr, "Batch output aliases a completed output\n");
        return EXIT_FAILURE;
      }
    }
#endif
    std::vector<const char*> args(prefix);
    args.push_back(image.first.m_name.c_str());
    args.push_back(image.second.m_name.c_str());
    args.insert(args.end(), settings, settings + count);
    const int argc = static_cast<int>(args.size());
    args.push_back(nullptr);
    const int result = RunApply(argc, args.data(), run, phases,
                                {image.first.WidePath(), image.second.WidePath()});
    if (result)
      return result;
  }
  return EXIT_SUCCESS;
}

static int RunApply(int argc, const char** argv, PackedRun &run, TiffHostPhases &phases,
                    NativeImagePaths native)
#else
int main(int argc, const char** argv)
#endif
{
  unsigned long requestedStripRows = 0;
#ifdef ICCDEV_PACKED_TIFF
  const char **original = argv;
  const char **batchOption = nullptr;
#else
  const NativeImagePaths native;
#endif
#ifdef ICCDEV_LOCAL_PACKED_GPU
  bool useGpu = false;
#else
  const bool useGpu = false;
#endif
#ifdef ICCDEV_LOCAL_PACKED_CPU
  bool useCpuPacked = false;
#else
  const bool useCpuPacked = false;
#endif
  int minargs = 2;
  bool bQuiet = false;
  bool sourceBase = false;
#ifdef ICCDEV_TELEMETRY
  bool bVerbose = false;
  bool bDebug = false;
  icTelemetryMode telemetryMode = icTelemetryOff;
  bool telemetryModeSpecified = false;
  std::string telemetryFile;
  std::string evidenceFile;
  unsigned long telemetryIntervalMs = 1000;
#endif
  bool bThreadArg = false;
  int nThreadArg = 0;
  bool bIfdArg = false;
  unsigned int nIfdArg = 0;

  // An explicit help request is the one invocation here that is not an error, so
  // it prints on stdout and exits 0; every malformed form below prints on stderr
  // and fails.  Once both paths print the same screen the stream is the only
  // thing that separates them -- status alone cannot (#1514).
  if (argc == 2 && (!strcmp(argv[1], "-h") || !strcmp(argv[1], "--help"))) {
    Usage(stdout);
    return 0;
  }

  if (argc == 2 && !strcmp(argv[1], "--version")) {
    printf("iccApplyProfiles IccProfLib=" ICCPROFLIBVER
           " IccLibConnect=" ICCLIBCONNECTVER "\n");
    printf("libtiff: %s\n", icTiffRuntimeVersion().c_str());
    return 0;
  }

  while (argc > 1) {
#ifdef ICCDEV_TELEMETRY
    if (!strcmp(argv[1], "--verbose")) {
      bVerbose = true;
    }
    else if (!strcmp(argv[1], "--debug")) {
      bVerbose = true;
      bDebug = true;
    }
#else
    if (!strcmp(argv[1], "--verbose") || !strcmp(argv[1], "--debug") ||
        !strncmp(argv[1], "--telemetry", 11) ||
        !strncmp(argv[1], "--evidence-", 11)) {
      fprintf(stderr, "Telemetry is not built; configure ICCDEV_ENABLE_TELEMETRY=ON\n");
      return EXIT_FAILURE;
    }
#endif
    else if (!strcmp(argv[1], "--quiet")) {
      bQuiet = true;
    }
    else if (!strcmp(argv[1], "--version")) {
      fprintf(stderr, "--version must be the only argument\n");
      return EXIT_FAILURE;
    }
    else if (!strcmp(argv[1], "--source-base")) {
      sourceBase = true;
    }
    else if (!strcmp(argv[1], "--gpu-packed")) {
#ifdef ICCDEV_LOCAL_PACKED_GPU
      useGpu = true;
#else
      fprintf(stderr, "--gpu-packed requires ICCDEV_LOCAL_PACKED_GPU=ON\n");
      return EXIT_FAILURE;
#endif
    }
    else if (!strcmp(argv[1], "--cpu-packed")) {
#ifdef ICCDEV_LOCAL_PACKED_CPU
      useCpuPacked = true;
#else
      fprintf(stderr, "--cpu-packed requires ICCDEV_LOCAL_PACKED_CPU=ON\n");
      return EXIT_FAILURE;
#endif
    }
#ifdef ICCDEV_PACKED_TIFF
    else if (!strcmp(argv[1], "--dst-strip-rows")) {
      if (requestedStripRows || argc < 3 || !ParseBandRows(argv[2], requestedStripRows)) {
        fprintf(stderr, "Expected one --dst-strip-rows with a count from 1 to 64\n");
        return EXIT_FAILURE;
      }
      argv += 2;
      argc -= 2;
      continue;
    }
    else if (!strcmp(argv[1], "--batch-list")) {
      if (batchOption || argc < 3 || !argv[2][0]) {
        fprintf(stderr, "Expected one --batch-list followed by a JSON path\n");
        return EXIT_FAILURE;
      }
      batchOption = argv + 1;
      argv += 2;
      argc -= 2;
      continue;
    }
#else
    else if (!strcmp(argv[1], "--dst-strip-rows") || !strcmp(argv[1], "--batch-list")) {
      fprintf(stderr, "%s requires ICCDEV_LOCAL_PACKED_CPU=ON or ICCDEV_LOCAL_PACKED_GPU=ON\n", argv[1]);
      return EXIT_FAILURE;
    }
#endif
    else if (!strcmp(argv[1], "--ifd")) {
      if (bIfdArg || argc < 3) {
        fprintf(stderr, "Invalid --ifd index (expected 0..4095)\n");
        return EXIT_FAILURE;
      }
      char *end = nullptr;
      errno = 0;
      const unsigned long value = strtoul(argv[2], &end, 10);
      if (argv[2][0] < '0' || argv[2][0] > '9' || !end || *end ||
          errno || value > 4095) {
        fprintf(stderr, "Invalid --ifd index (expected 0..4095)\n");
        return EXIT_FAILURE;
      }
      nIfdArg = static_cast<unsigned int>(value);
      bIfdArg = true;
      argv += 2;
      argc -= 2;
      continue;
    }
    else if (!stricmp(argv[1], "--threads") || !stricmp(argv[1], "-threads")) {
      if (argc < 3) {
        fprintf(stderr, "Missing thread count for --threads\n");
        return EXIT_FAILURE;
      }

      char *end = nullptr;
      errno = 0;
      long parsed = strtol(argv[2], &end, 10);
      if (errno || end == argv[2] || *end || parsed < 0 ||
          parsed > CIccThreadedCmm::GetMaxThreads()) {
        printf("Invalid thread count '%s': expected 0..%d\n",
               icSanitizeConsoleText(argv[2]).c_str(),
               CIccThreadedCmm::GetMaxThreads());
        return EXIT_FAILURE;
      }
      nThreadArg = (int)parsed;
      bThreadArg = true;
      argv += 2;
      argc -= 2;
      continue;
    }
#ifdef ICCDEV_TELEMETRY
    else if (!strcmp(argv[1], "--telemetry") ||
             !strncmp(argv[1], "--telemetry=", 12)) {
      const bool separateMode = !strcmp(argv[1], "--telemetry");
      if (telemetryModeSpecified) {
        fprintf(stderr, "Duplicate --telemetry option\n");
        return EXIT_FAILURE;
      }
      if (separateMode && argc < 3) {
        fprintf(stderr, "Missing mode for --telemetry\n");
        return EXIT_FAILURE;
      }
      const char* mode = separateMode ? argv[2] : argv[1] + 12;
      if (!strcmp(mode, "off"))
        telemetryMode = icTelemetryOff;
      else if (!strcmp(mode, "human"))
        telemetryMode = icTelemetryHuman;
      else if (!strcmp(mode, "jsonl"))
        telemetryMode = icTelemetryJsonl;
      else {
        fprintf(stderr, "Invalid --telemetry mode: expected off, human, or jsonl\n");
        return EXIT_FAILURE;
      }
      telemetryModeSpecified = true;
      const int consumed = separateMode ? 2 : 1;
      argv += consumed;
      argc -= consumed;
      continue;
    }
    else if (!strcmp(argv[1], "--telemetry-file")) {
      if (!telemetryFile.empty() || argc < 3 || !argv[2][0] ||
          !strncmp(argv[2], "--", 2)) {
        fprintf(stderr, "Duplicate or missing --telemetry-file path\n");
        return EXIT_FAILURE;
      }
      telemetryFile = argv[2];
      argv += 2;
      argc -= 2;
      continue;
    }
    else if (!strcmp(argv[1], "--telemetry-interval-ms")) {
      if (argc < 3 || !ParseUnsignedMilliseconds(argv[2], telemetryIntervalMs)) {
        fprintf(stderr, "Invalid --telemetry-interval-ms: expected 1..3600000\n");
        return EXIT_FAILURE;
      }
      argv += 2;
      argc -= 2;
      continue;
    }
    else if (!strcmp(argv[1], "--evidence-file") ||
             !strcmp(argv[1], "--evidence-json")) {
      if (!evidenceFile.empty() || argc < 3 || !argv[2][0] ||
          !strncmp(argv[2], "--", 2)) {
        fprintf(stderr, "Duplicate or missing --evidence-file path\n");
        return EXIT_FAILURE;
      }
      evidenceFile = argv[2];
      argv += 2;
      argc -= 2;
      continue;
    }
#endif
    else {
      break;
    }
    argv++;
    argc--;
  }

#ifdef ICCDEV_TELEMETRY
  // Resolve after parsing so a later --telemetry cannot leave human receipts on.
  if (telemetryMode == icTelemetryHuman)
    bVerbose = true;
  if (telemetryMode == icTelemetryJsonl && telemetryFile.empty()) {
    fprintf(stderr, "--telemetry=jsonl requires --telemetry-file\n");
    return EXIT_FAILURE;
  }
  if (telemetryMode != icTelemetryJsonl && !telemetryFile.empty()) {
    fprintf(stderr, "--telemetry-file requires --telemetry=jsonl\n");
    return EXIT_FAILURE;
  }
#endif

  const bool usePacked = useGpu || useCpuPacked;
  if (useGpu && useCpuPacked) {
    fprintf(stderr, "Choose one of --cpu-packed and --gpu-packed\n");
    return EXIT_FAILURE;
  }
#ifdef ICCDEV_PACKED_TIFF
  if (requestedStripRows && !usePacked) {
    fprintf(stderr, "--dst-strip-rows requires --cpu-packed or --gpu-packed\n");
    return EXIT_FAILURE;
  }
  if (batchOption) {
#ifdef ICCDEV_TELEMETRY
    if (!telemetryFile.empty() || !evidenceFile.empty()) {
      fprintf(stderr, "Per-image telemetry and evidence sidecars require a single-image invocation\n");
      return EXIT_FAILURE;
    }
#endif
    std::vector<const char*> prefix(original, batchOption);
    prefix.insert(prefix.end(), batchOption + 2, argv + 1);
    return RunBatch(batchOption[1], prefix, argc - 1, argv + 1, run, phases);
  }
#endif
  if (argc < minargs) {
    // #2405: this printed the usage screen on stdout and returned success, so a
    // caller could not tell a real apply from a tool that had done nothing at
    // all.  Name which way the invocation is malformed before the syntax block --
    // a bare Usage() dump left the caller to diff their command against it --
    // and fail like the two other Usage() error exits below, which return -1.
    fprintf(stderr, "Missing arguments: expected at least %d, received %d.\n",
            minargs - 1, argc > 0 ? argc - 1 : 0);
    Usage(stderr);
    return -1;
  }

  CIccCfgImageApply cfgApply;
  CIccCfgConnectOptions cfgConnect;
  CIccCfgProfileSequence cfgProfiles;
  // Only populated when connect.useSearch selects the spectral inverse-search
  // CMM.  It is parsed from the "searchApply" block, the same object
  // iccApplySearch reads, and carries the chain plus "initial" and
  // "pccWeights".  In that mode the top-level profileSequence is not consulted,
  // so cfgProfiles stays empty and the chain is read through m_profiles below.
  CIccCfgSearchApply cfgSearch;
  bool embedOptionSpecified = true;  // Required positional argument.
  std::string cfgFile;   // the --cfg document, when there is one

  if (argc > 2 && (!stricmp(argv[1], "--cfg") || !stricmp(argv[1], "-cfg"))) {
    // Usage 1 is exactly "--cfg <path>"; every setting comes from the JSON file, so
    // there is nothing a further argument could mean. Anything beyond argv[2] was
    // silently discarded and the run still reported success, so a caller could not
    // tell an honoured argument list from an ignored one. Same defect and same
    // guard as the sibling tools: iccApplyNamedCmm (#1906) and iccApplySearch
    // (#2075). The argc test above has already established argc >= 3, so argv[2] is
    // readable here and only a longer list can reach this branch. Note argc is the
    // count left after the optional "--threads N" pair above, which is why the
    // comparison is against 3 rather than the process-entry argc.
    if (argc != 3) {
      printf("Unexpected extra arguments for --cfg\n");
      return EXIT_FAILURE;
    }

    cfgFile = argv[2];
    json cfg;
    if (!loadJsonFrom(cfg, argv[2]) || !cfg.is_object()) {
      printf("Unable to read configuration from '%s'\n", icSanitizeConsoleText(argv[2]).c_str());
      return -1;
    }

    if (cfg.find("imageFiles") == cfg.end() || !cfgApply.fromJson(cfg["imageFiles"])) {
      printf("Unable to parse imageFiles configuration from '%s'\n", icSanitizeConsoleText(argv[2]).c_str());
      return -1;
    }
    embedOptionSpecified = cfg["imageFiles"].contains("dstEmbedIcc");
    if (!requestedStripRows)
      requestedStripRows = cfgApply.m_dstStripRows;

    // Parsed ahead of the chain because connect.useSearch decides which factory
    // consumes profileSequence, and which sibling keys are meaningful.
    auto connectOptions = cfg.find("connect");
    if (connectOptions != cfg.end() && !cfgConnect.fromJson(*connectOptions)) {
      printf("Unable to parse connect configuration from '%s'\n", icSanitizeConsoleText(argv[2]).c_str());
      return -1;
    }

    if (cfgConnect.m_bUseSearch) {
      // A search chain lives in "searchApply", exactly as iccApplySearch spells
      // it: profileSequence, initial and pccWeights inside one object.  The
      // block therefore moves between the two tools verbatim, and there is only
      // ever one place the chain is written -- a top-level profileSequence is
      // the forward-mode spelling and is not consulted here.
      if (cfg.find("searchApply") == cfg.end() || !cfgSearch.fromJson(cfg["searchApply"])) {
        printf("Unable to parse searchApply configuration from '%s'\n", icSanitizeConsoleText(argv[2]).c_str());
        return -1;
      }

      // CIccCmmSearch::AddXform only accepts a source, an optional mid, and a
      // destination profile.  Naming the rule here beats the library's
      // downstream status codes: a 4th profile surfaces as an AddXform failure
      // and a single profile as icCmmStatBadXform out of Begin().
      const size_t nSearchProfiles = cfgSearch.m_profiles.size();
      if (nSearchProfiles < 2 || nSearchProfiles > 3) {
        printf("useSearch requires 2 or 3 profiles in profileSequence (found %u)\n",
               (unsigned)nSearchProfiles);
        return -1;
      }

      // A 3-profile search connects source->mid and mid->destination through
      // the weighted PCC set; with none attached Begin() returns
      // icCmmStatBadConnection instead of saying what is missing.
      if (nSearchProfiles == 3 && cfgSearch.m_pccWeights.empty()) {
        printf("useSearch with 3 profiles requires at least one pccWeights entry\n");
        return -1;
      }


      // CIccCmmSearch::AddXform discards its pPcc argument, so a per-stage
      // pccFile is inert everywhere except the last entry, which CreateSearch
      // reads for the initial-destination chain.
      for (size_t nStage = 0; nStage + 1 < nSearchProfiles; nStage++) {
        const CIccCfgProfile* pStage = cfgSearch.m_profiles[nStage].get();
        if (pStage && !pStage->m_pccFile.empty()) {
          fprintf(stderr,
                  "Warning - profileSequence[%u] pccFile is ignored under useSearch; "
                  "use pccWeights instead\n", (unsigned)nStage);
        }
      }
    }
    else {
      // Forward mode: the chain is the top-level profileSequence.
      if (cfg.find("profileSequence") == cfg.end() || !cfgProfiles.fromJson(cfg["profileSequence"])) {
        printf("Unable to parse profileSequence configuration from '%s'\n", icSanitizeConsoleText(argv[2]).c_str());
        return -1;
      }
      // Silently ignoring a searchApply block would let a config that reads
      // like a search chain run as a forward one and still report success.
      if (cfg.find("searchApply") != cfg.end()) {
        printf("'searchApply' requires connect.useSearch to be true\n");
        return -1;
      }
    }
  }
  else {
    std::string exportFile;

    argv++;
    argc--;

    if (argc > 2 && (!stricmp(argv[0], "--exportcfg") || !stricmp(argv[0], "-exportcfg"))) {
      exportFile = argv[1];
      argv += 2;
      argc -= 2;
    }

    int nArg = cfgApply.fromArgs(&argv[0], argc);
    if (!nArg) {
      fprintf(stderr, "Unable to parse configuration arguments\n");
      Usage(stderr);
      return -1;
    }
    argv += nArg;
    argc -= nArg;

    nArg = cfgProfiles.fromArgs(&argv[0], argc);
    if (!nArg) {
      fprintf(stderr, "Unable to parse profile sequence arguments\n");
      Usage(stderr);
      return -1;
    }
    // CIccCfgProfileSequence::fromArgs() consumes the profile group in pairs and
    // stops once fewer than two arguments remain, reporting how many it used. An
    // odd token left at the end was therefore neither consumed nor rejected: the
    // transform ran as though it had not been given and the tool exited 0, so a
    // mistyped trailing path or intent looked like a honoured command line. Two or
    // more leftover tokens already fail, because fromArgs() reads them as a further
    // profile/intent pair and returns 0, which is why only the odd remainder needs
    // this guard (#1674). Compare the consumed count against what was offered
    // rather than advancing argv/argc once more: this is the last use of the
    // argument vector, so the pointer bump that pairs with the count above would be
    // a store no later read could observe (#1958).
    // A trailing "-ENV:sig value" pair is rejected inside fromArgs() because it
    // has no following transform. That #2140 path and the valid leading-ENV
    // control are pinned for normal and search sequences by
    // iccdev.iccconnect-config-parser (#2982).
    if (nArg != argc) {
      printf("Unexpected extra arguments\n");
      return EXIT_FAILURE;
    }

    if (bThreadArg)
      cfgConnect.m_nThreads = nThreadArg;
    if (bIfdArg) {
      cfgApply.m_srcIfd = nIfdArg;
      cfgApply.m_srcIfdSpecified = true;
    }

    if (!exportFile.empty()) {
      cfgApply.m_srcBase = sourceBase;
      cfgApply.m_dstStripRows = static_cast<icUInt8Number>(requestedStripRows);
      if (OutputIsAnInput(exportFile.c_str(), cfgApply, cfgFile,
                          cfgConnect.m_bUseSearch ? cfgSearch.m_profiles : cfgProfiles.m_profiles,
                          cfgSearch.m_pccWeights))
        return -1;
      json cfgJson;
      json applyJson, connectJson, profilesJson;

      cfgApply.toJson(applyJson);
      cfgJson["imageFiles"] = applyJson;

      cfgConnect.toJson(connectJson);
      if (!connectJson.empty())
        cfgJson["connect"] = connectJson;
        
      cfgProfiles.toJson(profilesJson);
      cfgJson["profileSequence"] = profilesJson;

      // JSON text must be UTF-8. Replacing a bad byte, as a report may, would write
      // a configuration that names something else.
      std::string jsonText;
      try {
        jsonText = cfgJson.dump(1);
      }
      catch (const json::exception &) {
        printf("Unable to export config file '%s': a path is not valid UTF-8\n", icSanitizeConsoleText(exportFile.c_str()).c_str());
        return -1;
      }
      FILE* f = OpenWriteTextFile(exportFile);
      if (f) {
        if (fwrite(jsonText.c_str(), 1, jsonText.size(), f) != jsonText.size()) {
          printf("Unable to write complete config file '%s'\n", icSanitizeConsoleText(exportFile.c_str()).c_str());
          fclose(f);
          return -1;
        }
        if (!icFlushAndClose(f)) {
          printf("Unable to close config file '%s'\n", icSanitizeConsoleText(exportFile.c_str()).c_str());
          return -1;
        }
      }
      else {
        printf("Unable to export config file '%s'\n", icSanitizeConsoleText(exportFile.c_str()).c_str());
        return -1;
      }
    }
  }

  if (bThreadArg)
    cfgConnect.m_nThreads = nThreadArg;
  if (bIfdArg) {
    cfgApply.m_srcIfd = nIfdArg;
    cfgApply.m_srcIfdSpecified = true;
  }

#ifdef ICCDEV_TELEMETRY
  const char *ifdProvenance = bIfdArg ? "cli" :
      (cfgApply.m_srcIfdSpecified ? "config" : "default");
  const CIccCfgProfileArray& reportProfiles =
    cfgConnect.m_bUseSearch ? cfgSearch.m_profiles : cfgProfiles.m_profiles;

  if ((!telemetryFile.empty() &&
       OutputIsAnInput(telemetryFile.c_str(), cfgApply, cfgFile, reportProfiles,
                       cfgSearch.m_pccWeights)) ||
      (!evidenceFile.empty() &&
       OutputIsAnInput(evidenceFile.c_str(), cfgApply, cfgFile, reportProfiles,
                       cfgSearch.m_pccWeights)) ||
      (!telemetryFile.empty() &&
       icOutputPathsAlias(telemetryFile.c_str(), cfgApply.m_dstImgFile.c_str())) ||
      (!evidenceFile.empty() &&
       icOutputPathsAlias(evidenceFile.c_str(), cfgApply.m_dstImgFile.c_str())) ||
      (!telemetryFile.empty() && !evidenceFile.empty() &&
       icOutputPathsAlias(telemetryFile.c_str(), evidenceFile.c_str()))) {
    fprintf(stderr, "Telemetry or evidence output aliases an input or another receipt\n");
    return EXIT_FAILURE;
  }
  if ((telemetryMode == icTelemetryJsonl &&
       !OutputPathMustBeNew(telemetryFile, "Telemetry file")) ||
      (!evidenceFile.empty() &&
       !OutputPathMustBeNew(evidenceFile, "Evidence file")))
    return EXIT_FAILURE;

  CIccApplyTelemetry telemetry;
  telemetry.m_mode = telemetryMode;
  telemetry.m_humanReceipt = bVerbose && !bQuiet;
  if (telemetryMode == icTelemetryJsonl &&
      icOutputPathsAlias(telemetryFile.c_str(), cfgApply.m_dstImgFile.c_str())) {
    fprintf(stderr, "Telemetry file aliases transform output\n");
    return EXIT_FAILURE;
  }
#endif

  int i, j, k;
  unsigned int sn, bps, dbps;
  CTiffImg SrcImg, DstImg;
  unsigned char *sptr, *dptr;

  // Inventory the main IFD chain before decoding or opening a destination.
  // SubIFDs are a separate graph and are never indexed by --ifd.
  CTiffImg sourceMetadata;
  if (!ICC_TIFF_MEASURE(tiffOpen, sourceMetadata.Open(cfgApply.m_srcImgFile.c_str(), true,
                                                     cfgApply.m_srcIfd, 0, false, 0, native.input))) {
    fprintf(stderr, "Cannot open main TIFF IFD %u in '%s'\n", cfgApply.m_srcIfd,
            icSanitizeConsoleText(cfgApply.m_srcImgFile).c_str());
    return EXIT_FAILURE;
  }
  const unsigned int inputMainIfdCount = ICC_TIFF_MEASURE(tiffOpen, sourceMetadata.GetDirectoryCount());
  if (!inputMainIfdCount || cfgApply.m_srcIfd >= inputMainIfdCount) {
    fprintf(stderr, "Cannot inventory main TIFF IFDs in '%s' (limit 4096)\n",
            icSanitizeConsoleText(cfgApply.m_srcImgFile).c_str());
    return EXIT_FAILURE;
  }
  icUInt16Number inputSubIfdCount = 0;
  toff_t *inputSubIfdOffsets = nullptr;
  if (TIFFGetField(sourceMetadata.GetTiffHandle(), TIFFTAG_SUBIFD,
                   &inputSubIfdCount, &inputSubIfdOffsets) != 1)
    inputSubIfdCount = 0;
  const unsigned int inputImageDepth = sourceMetadata.GetImageDepth();
  ICC_TIFF_MEASURE(tiffOpen, sourceMetadata.Close());
  if (inputImageDepth > 1) {
    fprintf(stderr, "Source TIFF '%s' main IFD %u is a volume (ImageDepth %u); only 2-D images can be converted.\n",
            icSanitizeConsoleText(cfgApply.m_srcImgFile).c_str(), cfgApply.m_srcIfd,
            inputImageDepth);
    return EXIT_FAILURE;
  }
#ifdef ICCDEV_TELEMETRY
  // A missing or malformed selected IFD must not leave an empty receipt file.
  if (telemetryMode == icTelemetryJsonl && !telemetry.Open(telemetryFile))
    return EXIT_FAILURE;
#endif
  if (inputMainIfdCount > 1 || inputSubIfdCount) {
    fprintf(stderr,
            "Source TIFF: processing main IFD %u of %u; %u other main IFD(s) and %u selected-IFD SubIFD(s) will not be copied.\n",
            cfgApply.m_srcIfd, inputMainIfdCount, inputMainIfdCount - 1,
            static_cast<unsigned int>(inputSubIfdCount));
  }

  //Open source image file and get information from it
  if (!ICC_TIFF_MEASURE(tiffOpen, SrcImg.Open(cfgApply.m_srcImgFile.c_str(), false,
                                             cfgApply.m_srcIfd, 0, false, 0, native.input))) {
    fprintf(stderr, "Cannot open or prepare source TIFF '%s' for pixel processing.\n",
            icSanitizeConsoleText(cfgApply.m_srcImgFile.c_str()).c_str());
    return EXIT_FAILURE;
  }
  sn = SrcImg.GetSamples();
  bps = SrcImg.GetBitsPerSample();

  //Setup source encoding based on bits per sample (bps) in source image
  // really just error checking
  switch(bps) {
    case 8:     // 8 bit uint
      break;
    case 16:    // 16 bit uint
      break;
    case 32:    // 32 bit float
      break;
    default:
      printf("Source bit depth / color data encoding not supported.\n");
      return -1;
  }

  if (cfgApply.m_dstEncoding == icEncodeUnknown) {
    dbps = bps;
  }
  else {
    icFloatColorEncoding destEncoding = cfgApply.m_dstEncoding;
    switch (destEncoding) {
      case icEncode8Bit:
        dbps = 8;
        break;
      case icEncode16Bit:
        dbps = 16;
        break;
      case icEncodeFloat:
        dbps = 32;
        break;
      default:
        printf("Source color data encoding not recognized.\n");
        return -1;
    }
  }
  unsigned char* pSrcProfile;
  unsigned int nSrcProfileLen;
  bool bHasSrcProfile = ICC_TIFF_MEASURE(tiffOpen, SrcImg.GetIccProfile(pSrcProfile, nSrcProfileLen));

  //Retrieve command line arguments
  // "sameAsSource" has to compare the source's tag against the value that means
  // "off", not convert that tag to bool.  COMPRESSION_NONE is 1 and
  // PLANARCONFIG_CONTIG is 1, so GetCompress() and GetPlanar() are nonzero for
  // every TIFF libtiff can open and both tests were constant true: a config
  // asking to copy the source wrote LZW over an uncompressed image and separated
  // planes over a contiguous one.  The request was not merely ignored, it was
  // inverted, and the source's own value was never read.
  //
  // Create() maps these two booleans back onto LZW/NONE and SEPARATE/CONTIG
  // (TiffImg.cpp:443-444), so "compressed" is the most the destination can say:
  // a JPEG or Deflate source copies as compressed and is written as LZW.  That
  // is the existing bool contract, not a new narrowing.
  //
  // bEmbed below is unaffected -- bHasSrcProfile is already a bool.
  bool bCompress = cfgApply.m_dstCompression == icDstBoolFromSrc ? SrcImg.GetCompress() != COMPRESSION_NONE : (cfgApply.m_dstCompression != icDstBoolFalse);
  bool bSeparation = cfgApply.m_dstPlanar == icDstBoolFromSrc ? SrcImg.GetPlanar() == PLANARCONFIG_SEPARATE : (cfgApply.m_dstPlanar != icDstBoolFalse);
  bool bEmbed = cfgApply.m_dstEmbedIcc == icDstBoolFromSrc ? bHasSrcProfile : (cfgApply.m_dstEmbedIcc != icDstBoolFalse);


  // Use embedded ICC from source image when first profile entry has no file path.
  unsigned char* pEmbedded = nullptr;
  unsigned int nEmbeddedLen = 0;
  // Whichever mode built it, this is the chain the run applies: forward mode
  // fills cfgProfiles, search mode fills cfgSearch from the searchApply block.
  const CIccCfgProfileArray& activeProfiles =
    cfgConnect.m_bUseSearch ? cfgSearch.m_profiles : cfgProfiles.m_profiles;

  if (!activeProfiles.empty() && activeProfiles[0]->m_iccFile.empty()) {
    if (!bHasSrcProfile) {
      printf("Source image doesn't have embedded profile!\n");
#ifdef ICCDEV_TELEMETRY
      telemetry.Emit("run_failed", {
        {"status", "tool_failure"},
        {"exit_code", -1},
        {"reason", "source_embedded_profile_missing"}
      });
#endif
      return -1;
    }
    pEmbedded = pSrcProfile;
    nEmbeddedLen = nSrcProfileLen;
  }

  if (usePacked && cfgConnect.m_bUseSearch) {
    fprintf(stderr, "%s requires a standard CMM transform\n", useGpu ? "--gpu-packed" : "--cpu-packed");
#ifdef ICCDEV_TELEMETRY
    telemetry.Emit("run_failed", {
      {"status", "tool_failure"}, {"exit_code", EXIT_FAILURE},
      {"reason", useGpu ? "packed_gpu_search_unsupported" : "packed_cpu_search_unsupported"}
    });
#endif
    return EXIT_FAILURE;
  }
  std::string sConnectError;
  std::unique_ptr<CIccConnectCmm> pConnect(
    ICC_TIFF_MEASURE(profileSetup,
      cfgConnect.m_bUseSearch
        ? CIccConnectCmm::CreateSearch(cfgSearch, pEmbedded, nEmbeddedLen,
                                      cfgConnect.m_nThreads, &sConnectError)
        : CIccConnectCmm::CreateStandard(cfgProfiles, pEmbedded, nEmbeddedLen,
                                        useGpu ? 1 : cfgConnect.m_nThreads, &sConnectError)));

  if (!pConnect) {
    if (!sConnectError.empty())
      printf("Error - %s\n", icSanitizeConsoleText(sConnectError.c_str()).c_str());
    else
      printf("Error - Unable to begin profile application - Possibly invalid or incompatible profiles\n");
    return -1;
  }

  CIccCmm* pTheCmm = pConnect->GetCmm();
  const bool bUseRowApply = usePacked || cfgConnect.m_nThreads != 1;
  const CIccThreadedCmm* pThreadedCmm = pConnect->GetThreadedCmm();
#if defined(ICCDEV_TELEMETRY) || defined(ICCDEV_LOCAL_PACKED_CPU)
  const int effectiveThreads =
    useGpu ? 0 : (pThreadedCmm ? pThreadedCmm->GetNumThreads() : 1);
#endif
#ifdef ICCDEV_TELEMETRY
  const char *executionMode = bUseRowApply ? "threaded-row-batch" : "single-pixel";
  if (useCpuPacked)
    executionMode = "cpu-packed-workers";
#ifdef ICCDEV_LOCAL_PACKED_GPU
  if (useGpu)
    executionMode = kPackedGpuMode;
#endif
  const unsigned int inputWidth = SrcImg.GetWidth();
  const unsigned int inputHeight = SrcImg.GetHeight();

  if (telemetryMode == icTelemetryJsonl) {
    json started = {
      {"tool", "iccApplyProfiles"},
      {"tool_version", ICCPROFLIBVER},
      {"library_versions", {
        {"IccProfLib", ICCPROFLIBVER},
        {"IccLibConnect", ICCLIBCONNECTVER},
        {"libtiff", icTiffRuntimeVersion()}
      }},
      {"config_file", cfgFile.empty() ? json(nullptr) : json(cfgFile)},
      {"input", cfgApply.m_srcImgFile},
      {"input_ifd", cfgApply.m_srcIfd},
      {"input_ifd_provenance", ifdProvenance},
      {"input_main_ifd_count", inputMainIfdCount},
      {"input_subifd_count", inputSubIfdCount},
      {"output", cfgApply.m_dstImgFile},
      {"requested_threads", cfgConnect.m_nThreads},
      {"effective_threads", effectiveThreads},
      {"execution_mode", executionMode}
    };
    if (!telemetry.Emit("run_started", started))
      return EXIT_FAILURE;
  }
  if (bVerbose && !bQuiet) {
    fprintf(stderr, "[%s] iccApplyProfiles: started input=%s input_ifd=%u input_main_ifd_count=%u input_subifd_count=%u output=%s requested_threads=%d effective_threads=%d mode=%s\n",
            CIccApplyTelemetry::TimestampUtc().c_str(),
            icSanitizeConsoleText(cfgApply.m_srcImgFile.c_str()).c_str(),
            cfgApply.m_srcIfd, inputMainIfdCount,
            static_cast<unsigned int>(inputSubIfdCount),
            icSanitizeConsoleText(cfgApply.m_dstImgFile.c_str()).c_str(),
            cfgConnect.m_nThreads,
            effectiveThreads,
            executionMode);
  }
#endif

  //Get and validate the source color space from the Cmm.
  const int nSrcColorSamples = icGetSpaceSamples(pTheCmm->GetSourceSpace());
  const int nSrcSamples = (int)sn;
  bool sourceReasonReported = false;
  if (!CheckSourceSamples(SrcImg, *pConnect, pSrcProfile, nSrcProfileLen, pEmbedded != nullptr,
                          sourceBase || cfgApply.m_srcBase, sourceReasonReported)) {
    if (!sourceReasonReported)
      fprintf(stderr, "Source profile with %d channel(s) is incompatible with TIFF '%s' (%u samples).\n",
              nSrcColorSamples, icSanitizeConsoleText(cfgApply.m_srcImgFile).c_str(), sn);
    return -1;
  }

  //Get and validate the destination color space from the CMM.
  icColorSpaceSignature DestSpaceSig = pTheCmm->GetDestSpace();
  icColorSpaceSignature DestColorSpaceSig = DestSpaceSig;
  int nDestSamples = icGetSpaceSamples(DestSpaceSig);

  // Parent channels describe the device side of a subprofile, never its PCS.
  const CIccCmm *profileCmm = pThreadedCmm ? pThreadedCmm->GetBaseCmm() : pTheCmm;
  if (profileCmm->IsLastOutPut()) {
    icColorSpaceSignature parent = profileCmm->GetLastParentSpace();
    int parentSamples = icGetSpaceSamples(parent);
    if (parentSamples && parentSamples <= nDestSamples)
      DestColorSpaceSig = parent;
  }
  // Keep the existing TIFF encodings for XYZ output and subtractive CMY.
  unsigned int photo = icTiffOutputPhoto(DestColorSpaceSig);
  if (DestColorSpaceSig == icSigXYZData)
    photo = PHOTO_ICCLAB;
  else if (DestColorSpaceSig == icSigCmyData)
    photo = PHOTO_MINISWHITE;

  unsigned long sbpp = (nSrcSamples * bps + 7) / 8;
  unsigned long dbpp = (nDestSamples * dbps  + 7)/ 8;

  // #2692: the output must not be any of this run's inputs, checked before
  // DstImg.Create() truncates it.
  if (OutputIsAnInput(cfgApply.m_dstImgFile.c_str(), cfgApply, cfgFile, activeProfiles,
                      cfgSearch.m_pccWeights, native))
    return -1;

  // #3124: the band-row override was parsed after DstImg.Create(), so an invalid
  // value such as 0 truncated an existing destination TIFF and OutputCleanup then
  // removed it, all for a setting the run never used.  It is configuration, like the
  // checks above, so refuse it while the destination is still untouched.  Only the
  // row-batch path reads it (single-pixel apply ignores the variable).
  unsigned long requestedBandRows = 0;
  if (bUseRowApply) {
    const char* bandRowsEnv = getenv("ICC_APPLY_PROFILES_BAND_ROWS");
    if (bandRowsEnv && *bandRowsEnv && !ParseBandRows(bandRowsEnv, requestedBandRows)) {
      fprintf(stderr, "Invalid ICC_APPLY_PROFILES_BAND_ROWS: expected 1..64\n");
      return EXIT_FAILURE;
    }
  }

  // Check the bytes selected for the TIFF tag before Create() opens the destination.
  std::unique_ptr<icUInt8Number[]> fileProfile;
  unsigned int profileLength = 0;
  if (bEmbed && !activeProfiles.empty()) {
    const std::string &path = activeProfiles.back()->m_iccFile;
    // An empty path selects the source TIFF's profile for the transform.
    // Only a named final profile is copied to the destination.
    const icUInt8Number *bytes = pEmbedded;
    profileLength = nEmbeddedLen;
    if (!path.empty()) {
      CIccFileIO io;
      const size_t size = io.Open(path.c_str(), "rb") ? io.GetLength() : 0;
      if (size < sizeof(icHeader) || size > UINT32_MAX) {
        fprintf(stderr, "Unable to read final ICC profile for embedding.\n");
        return EXIT_FAILURE;
      }
      fileProfile.reset(new (std::nothrow) icUInt8Number[size]);
      if (!fileProfile || io.Read8(fileProfile.get(), size) != size) {
        fprintf(stderr, "Unable to read final ICC profile for embedding.\n");
        return EXIT_FAILURE;
      }
      bytes = fileProfile.get();
      profileLength = static_cast<unsigned int>(size);
    }
    std::unique_ptr<CIccProfile> profile(OpenIccProfile(bytes, profileLength));
    if (!profile) {
      fprintf(stderr, "Invalid final ICC profile for embedding.\n");
      return EXIT_FAILURE;
    }
    // A forward spectral transform may decode an abridged image. Its source
    // profile cannot characterize a raster with a different number of bands.
    if (fileProfile && !profileCmm->IsLastOutPut() &&
        CIccInfo().IsValidSpectralSpace(DestSpaceSig) &&
        icGetSpaceSamples(profile->m_Header.colorSpace) != static_cast<unsigned int>(nDestSamples)) {
      fprintf(stderr, "Cannot embed a %u-channel source profile in %d-channel spectral output.\n",
              static_cast<unsigned int>(icGetSpaceSamples(profile->m_Header.colorSpace)), nDestSamples);
      return EXIT_FAILURE;
    }
    if (profile->m_Header.deviceClass == icSigLinkClass) {
      char dataSpace[32], destSpace[32];
      fprintf(stderr, "Cannot embed final ICC profile (class link, data space %s) as the profile for %s output pixels.\n",
              icGetSigStr(dataSpace, sizeof(dataSpace), profile->m_Header.colorSpace),
              icGetSigStr(destSpace, sizeof(destSpace), DestColorSpaceSig));
      if (embedOptionSpecified && cfgApply.m_dstEmbedIcc == icDstBoolTrue)
        return EXIT_FAILURE;
      bEmbed = false;
    }
  }

  unsigned int nRowsPerApply = 1;
  size_t nSrcFloatRowBytes = 0, nDstFloatRowBytes = 0;
  auto selectBandRows = [&]() -> int {
    if (!GetFloatRowByteCount(SrcImg.GetWidth(), nSrcColorSamples, nSrcFloatRowBytes) ||
        !GetFloatRowByteCount(SrcImg.GetWidth(), nDestSamples, nDstFloatRowBytes) ||
        nSrcFloatRowBytes > (size_t)-1 - nDstFloatRowBytes) {
      printf("Invalid row buffer size!\n");
      return -1;
    }

    // Packed CPU bands hold one byte per sample. Each worker converts a
    // fixed-size chunk to floats independently of the number of band rows.
    const size_t nTargetBatchBytes = 4u * 1024u * 1024u;
    size_t nCombinedRowBytes = nSrcFloatRowBytes + nDstFloatRowBytes;
    if (useCpuPacked)
      nCombinedRowBytes /= sizeof(icFloatNumber);
    size_t nBatchRows = nCombinedRowBytes ? nTargetBatchBytes / nCombinedRowBytes : 1;
    if (nBatchRows < 1)
      nBatchRows = 1;
    unsigned long bandRowCap = 64;
#ifdef ICCDEV_LOCAL_PACKED_CPU
    if (useCpuPacked && SrcImg.GetWidth()) {
      // Fill a 64 Ki-pixel band on narrow rasters to amortize worker wakeups.
      // Wider images retain their original row limit and the 4 MiB bound.
      const unsigned long targetRows = 65536UL / SrcImg.GetWidth();
      if (targetRows > bandRowCap)
        bandRowCap = targetRows < 4096 ? targetRows : 4096;
    }
#endif
#ifdef ICCDEV_LOCAL_PACKED_GPU
    if (useGpu) {
      // Let the byte target above select taller bands for narrow RGB8 images.
      bandRowCap = kMaxGpuBandRows;
      const char* gpuBandRows = getenv("ICCDEV_GPU_BAND_ROWS");
      if (gpuBandRows && *gpuBandRows && !ParseBandRows(gpuBandRows, bandRowCap, kMaxGpuBandRows)) {
        fprintf(stderr, "Invalid ICCDEV_GPU_BAND_ROWS: expected 1..%lu\n", kMaxGpuBandRows);
        return EXIT_FAILURE;
      }
    }
#endif
    if (nBatchRows > bandRowCap)
      nBatchRows = bandRowCap;
    if (requestedBandRows) {
      if (nBatchRows > requestedBandRows)
        nBatchRows = requestedBandRows;
    }
    else if (cfgConnect.m_bUseSearch && nBatchRows > 16) {
      // Search is expensive per pixel. Commit TIFF rows and emit progress
      // between short calls instead of running a whole small image in one call.
      nBatchRows = 16;
    }
    if (SrcImg.GetWidth() && nBatchRows > UINT32_MAX / SrcImg.GetWidth())
      nBatchRows = UINT32_MAX / SrcImg.GetWidth();
    if (!nBatchRows)
      nBatchRows = 1;
    nRowsPerApply = (unsigned int)nBatchRows;
    return 0;
  };

#ifdef ICCDEV_PACKED_TIFF
  std::unique_ptr<unsigned char[]> packedSrc, packedDst;
  size_t packedSrcStride = 0, packedDstStride = 0;
#endif
#if defined(ICCDEV_FUSED_PACKED_CPU) || defined(ICCDEV_LOCAL_PACKED_GPU)
  const auto packedStripLayout = [&]() {
    return SrcImg.GetTiffPhotometric() == PHOTOMETRIC_RGB && sn == 3 && !SrcImg.GetExtraSamples() &&
           bps == 8 && SrcImg.GetSampleFormat() == SAMPLEFORMAT_UINT &&
           !SrcImg.IsTiled() && SrcImg.GetPlanar() == PLANARCONFIG_CONTIG &&
           SrcImg.GetCompress() == COMPRESSION_NONE && SrcImg.GetOrientation() == ORIENTATION_TOPLEFT &&
           !bCompress && !bSeparation && !cfgApply.m_dstTileWidth && !cfgApply.m_dstTileHeight &&
           dbps == 8 && DestSpaceSig == icSig8colorData && DestColorSpaceSig == DestSpaceSig &&
           photo == PHOTO_MINISBLACK;
  };
#endif
#ifdef ICCDEV_LOCAL_PACKED_CPU
  PackedCpuBand packedCpuBand{};
  auto packedCpuSpan = ApplyPackedCpuSpan;
#ifdef ICCDEV_FUSED_PACKED_CPU
  PackedCpuClut fusedClut;
#endif
  CIccApplyCmm *packedApply = nullptr;
  CIccApplyThreadedCmm *packedThreaded = nullptr;
  if (useCpuPacked) {
    if (SrcImg.GetTiffPhotometric() != PHOTOMETRIC_RGB || pTheCmm->GetSourceSpace() != icSigRgbData ||
        sn != 3 || SrcImg.GetExtraSamples() || bps != 8 || SrcImg.GetSampleFormat() != SAMPLEFORMAT_UINT ||
        DestSpaceSig != icSig8colorData || DestColorSpaceSig != DestSpaceSig || nDestSamples != 8 || dbps != 8) {
      fprintf(stderr, "--cpu-packed requires RGB8 input without extra samples and 8CLR8 output\n");
      return EXIT_FAILURE;
    }
    packedApply = pTheCmm->GetApply();
    if (!packedApply) {
      fprintf(stderr, "--cpu-packed requires an initialized standard CMM\n");
      return EXIT_FAILURE;
    }
    packedThreaded = dynamic_cast<CIccApplyThreadedCmm *>(packedApply);
#ifdef ICCDEV_FUSED_PACKED_CPU
    static const bool nativeArithmeticMatches = NativePackedArithmeticMatches(PackedBackend::Cpu);
    PackedGpuTable table{};
    if (nativeArithmeticMatches && (_mm_getcsr() & _MM_ROUND_MASK) == _MM_ROUND_NEAREST &&
        packedStripLayout() &&
        ICC_TIFF_MEASURE(profileSetup, GetPackedGpuTable(*pTheCmm, cfgConnect, cfgProfiles, table))) {
      fusedClut.Init(table.values, table.grid);
      packedCpuBand.m_clut = &fusedClut;
      packedCpuSpan = ApplyPackedClutSpan;
      // This callback uses this image's verified CLUT and ignores the worker's
      // CMM. Other callbacks always use their own current-image worker set.
      if (run.m_fusedWorkers)
        packedThreaded = run.m_fusedWorkers;
    }
    else if (run.m_fusedWorkers) {
      // Release sleeping workers before a fallback creates its own pool.
      run.m_fusedWorkers = nullptr;
      run.m_workerOwner.reset();
    }
#endif
  }
#endif
#ifdef ICCDEV_LOCAL_PACKED_GPU
  std::string gpuError;
  PackedGpuTable table{};
  if (useGpu) {
    if (!packedStripLayout()) {
      fprintf(stderr, "--gpu-packed requires upright, uncompressed, contiguous RGB8 strips and an 8-channel, uncompressed, contiguous uint8 strip output\n");
      return EXIT_FAILURE;
    }
    if (!ICC_TIFF_MEASURE(profileSetup, GetPackedGpuTable(*pTheCmm, cfgConnect, cfgProfiles, table))) {
      fprintf(stderr, "--gpu-packed requires one forward RGB-to-8CLR trilinear DeviceLink with a single "
                      "uniform CLUT in A2B0 mpet. Use iccApplyToLink option 1 (V5), range 0..1.\n");
      return EXIT_FAILURE;
    }
    static const bool nativeArithmeticMatches = NativePackedArithmeticMatches(PackedBackend::Gpu);
    if (!nativeArithmeticMatches) {
      fprintf(stderr, "--gpu-packed requires matching CPU and GPU trilinear rounding. "
                      "Use --threads without --gpu-packed for this CPU build.\n");
      return EXIT_FAILURE;
    }
  }
#endif
  // A saved strip layout also applies when replaying without a packed backend.
  if (requestedStripRows) {
    if (bCompress || bSeparation || cfgApply.m_dstTileWidth || cfgApply.m_dstTileHeight ||
        dbps != 8 || nDestSamples != 8 || DestSpaceSig != icSig8colorData || DestColorSpaceSig != DestSpaceSig) {
      fprintf(stderr, "--dst-strip-rows requires uncompressed, contiguous 8CLR8 strip output\n");
      return EXIT_FAILURE;
    }
    if (!CTiffImg::FitsPackedStripBuffer(SrcImg.GetWidth(), SrcImg.GetHeight(),
                                        static_cast<unsigned int>(requestedStripRows))) {
      fprintf(stderr, "--dst-strip-rows exceeds the 4 MiB output strip buffer limit\n");
      return EXIT_FAILURE;
    }
  }
#ifdef ICCDEV_PACKED_TIFF
  if (usePacked) {
    if (int status = selectBandRows())
      return status;
    const size_t width = SrcImg.GetWidth();
    const size_t rows = nRowsPerApply < SrcImg.GetHeight() ? nRowsPerApply : SrcImg.GetHeight();
    size_t pixels = 0, srcBytes = 0, dstBytes = 0;
    if (!width || !rows || SrcImg.GetHeight() > INT_MAX ||
        !MultiplySize(width, 3, packedSrcStride) || !MultiplySize(width, 8, packedDstStride) ||
        packedSrcStride != SrcImg.GetBytesPerLine() || packedDstStride > UINT32_MAX ||
        !MultiplySize(width, rows, pixels) || pixels > UINT32_MAX ||
        !MultiplySize(packedSrcStride, rows, srcBytes) || !MultiplySize(packedDstStride, rows, dstBytes)) {
      fprintf(stderr, "Invalid packed TIFF band dimensions\n");
      return EXIT_FAILURE;
    }
    packedSrc.reset(new (std::nothrow) unsigned char[srcBytes]);
    packedDst.reset(new (std::nothrow) unsigned char[dstBytes]);
    if (!packedSrc || !packedDst) {
      fprintf(stderr, "Unable to allocate packed TIFF band buffers\n");
      return EXIT_FAILURE;
    }
#ifdef ICCDEV_LOCAL_PACKED_CPU
    packedCpuBand.m_src = packedSrc.get();
    packedCpuBand.m_dst = packedDst.get();
    packedCpuBand.m_workers = static_cast<unsigned>(effectiveThreads);
#endif
#ifdef ICCDEV_LOCAL_PACKED_GPU
    if (useGpu && !ICC_TIFF_MEASURE(gpuPrepare, run.m_gpu.Prepare(table.values, table.grid, pixels, gpuError))) {
      fprintf(stderr, "GPU setup failed: %s\n", icSanitizeConsoleText(gpuError).c_str());
      return EXIT_FAILURE;
    }
#endif
  }
#endif

  //Open up output image using information from SrcImg and theCmm
  // GetXRes()/GetYRes() are taken from the source, so its RESOLUTIONUNIT has to come
  // with them; without it a centimetre-based source produced an inch-defaulted output
  // and the physical size shifted by 2.54x.  Same defect as iccSpecSepToTiff, because
  // both tools reach it through the same shared CTiffImg::Create() (#2220).
  const bool outputExisted = ICC_TIFF_MEASURE(tiffOpen, native.OutputExists(cfgApply.m_dstImgFile));
  const unsigned int stripRows = requestedStripRows ? static_cast<unsigned int>(requestedStripRows) :
                                 (usePacked ? 1u : 0u);
  if (!ICC_TIFF_MEASURE(tiffOpen, DstImg.Create(cfgApply.m_dstImgFile.c_str(), SrcImg.GetWidth(),
                     SrcImg.GetHeight(), dbps, photo, nDestSamples, 0, SrcImg.GetXRes(), SrcImg.GetYRes(),
                     bCompress, bSeparation, SrcImg.GetResolutionUnit(), cfgApply.m_dstTileWidth,
                     cfgApply.m_dstTileHeight, cfgApply.m_dstBigTiff, 0, nullptr, nullptr, 0,
                     ORIENTATION_TOPLEFT, 1, stripRows, native.output))) {
    printf("Unable to create Tiff file - '%s'\n", icSanitizeConsoleText(cfgApply.m_dstImgFile.c_str()).c_str());
    ICC_TIFF_MEASURE(tiffFinalize, DstImg.Close());
    if (!outputExisted && DstImg.WasOutputOpened() &&
        native.RemoveOutput(cfgApply.m_dstImgFile) != 0 && errno != ENOENT)
      fprintf(stderr, "Unable to discard failed TIFF output '%s'\n",
              icSanitizeConsoleText(cfgApply.m_dstImgFile).c_str());
    return -1;
  }
  struct OutputCleanup {
    CTiffImg &image;
    const std::string &path;
    NativeImagePaths native;
    bool keep = false;
    ~OutputCleanup()
    {
      if (!keep) {
        image.Close();
        if (native.RemoveOutput(path) != 0 && errno != ENOENT)
          fprintf(stderr, "Unable to discard partial TIFF output '%s'\n",
                  icSanitizeConsoleText(path).c_str());
      }
    }
  } outputCleanup{DstImg, cfgApply.m_dstImgFile, native};

#ifdef ICCDEV_PACKED_TIFF
  if (usePacked && DstImg.GetBytesPerLine() != packedDstStride) {
    fprintf(stderr, "Unexpected packed TIFF output scanline size\n");
    return EXIT_FAILURE;
  }
#endif

  if (bEmbed && fileProfile && !DstImg.SetIccProfile(fileProfile.get(), profileLength)) {
    fprintf(stderr, "Unable to write the destination TIFF ICC profile tag.\n");
    return EXIT_FAILURE;
  }
  fileProfile.reset();

  // Allocate single line buffer for reading source image pixels
  unsigned char *pSBuf = usePacked ? nullptr : (unsigned char *)malloc(SrcImg.GetBytesPerLine());
  if (!usePacked && !pSBuf) {
    printf("Out of Memory!\n");
    return -1;
  }

  //Allocate buffer for putting color managed pixels into that will be sent to output tiff image
  unsigned char *pDBuf = usePacked ? nullptr : (unsigned char *)malloc(DstImg.GetBytesPerLine());
  if (!usePacked && !pDBuf) {
    printf("Out of Memory!\n");
    free(pSBuf);
    return -1;
  }

  icFloatNumber *pSrcRowBuf = nullptr;
  icFloatNumber *pDstRowBuf = nullptr;
  if (bUseRowApply && !usePacked) {
    if (int status = selectBandRows()) {
      free(pSBuf);
      free(pDBuf);
      return status;
    }
    size_t nSrcRowBytes = 0;
    size_t nDstRowBytes = 0;
    if (!MultiplySize(nSrcFloatRowBytes, nRowsPerApply, nSrcRowBytes) ||
        !MultiplySize(nDstFloatRowBytes, nRowsPerApply, nDstRowBytes) ||
        !AddPixelBufSlack(nSrcRowBytes) ||
        !AddPixelBufSlack(nDstRowBytes)) {
      printf("Invalid row buffer size!\n");
      free(pSBuf);
      free(pDBuf);
      return -1;
    }

    pSrcRowBuf = (icFloatNumber*)calloc(1, nSrcRowBytes);
    pDstRowBuf = (icFloatNumber*)calloc(1, nDstRowBytes);
    if (!pSrcRowBuf || !pDstRowBuf) {
      printf("Out of Memory!\n");
      free(pSBuf);
      free(pDBuf);
      free(pSrcRowBuf);
      free(pDstRowBuf);
      return -1;
    }
  }
#ifdef ICCDEV_TELEMETRY
  const unsigned long long pixelsPerApply =
    (unsigned long long)inputWidth * nRowsPerApply;
  const unsigned int totalBatches =
    inputHeight / nRowsPerApply +
    (inputHeight % nRowsPerApply ? 1 : 0);

  if (telemetryMode == icTelemetryJsonl &&
      !telemetry.Emit("transform_ready", {
        {"input_width", inputWidth},
        {"input_height", inputHeight},
        {"input_bits_per_sample", bps},
        {"source_samples", nSrcSamples},
        {"destination_samples", nDestSamples},
        {"requested_threads", cfgConnect.m_nThreads},
        {"effective_threads", effectiveThreads},
        {"execution_mode", executionMode},
        {"rows_per_apply", nRowsPerApply},
        {"pixels_per_apply", pixelsPerApply},
        {"total_batches", totalBatches},
        {"source_row_buffer_bytes", SrcImg.GetBytesPerLine()},
        {"destination_row_buffer_bytes", DstImg.GetBytesPerLine()}
      }))
    return EXIT_FAILURE;
#endif

  //Allocate pixel buffers for performing encoding transformations
  CIccPixelBuf SrcPixel(nSrcSamples+16), DestPixel(nDestSamples+16), Pixel(icIntMax(nSrcSamples, nDestSamples)+16);
  int lastPer = -1;
  int curper;
#ifdef ICCDEV_TELEMETRY
  double lastStructuredProgressMs = -1;
  double lastHumanProgressMs = -1;

  auto emitProgress = [&](unsigned int completedRows) -> bool {
    const bool wantsStructured = telemetryMode == icTelemetryJsonl;
    const bool wantsHuman = (bDebug || telemetryMode == icTelemetryHuman) && !bQuiet;
    if (!wantsStructured && !wantsHuman)
      return true;

    const double elapsedMs = telemetry.ElapsedMs();
    const bool emitStructured = wantsStructured &&
      (lastStructuredProgressMs < 0 ||
       elapsedMs - lastStructuredProgressMs >= (double)telemetryIntervalMs ||
       completedRows == inputHeight);
    const bool emitHuman = wantsHuman &&
      (lastHumanProgressMs < 0 ||
       elapsedMs - lastHumanProgressMs >= (double)telemetryIntervalMs ||
       completedRows == inputHeight);
    if (!emitStructured && !emitHuman)
      return true;

    const unsigned long long completedPixels =
      (unsigned long long)completedRows * inputWidth;
    const unsigned long long totalPixels =
      (unsigned long long)inputWidth * inputHeight;
    const double percentComplete = totalPixels ?
      (double)completedPixels * 100.0 / (double)totalPixels : 100.0;
    const bool hasMeasuredRate = elapsedMs > 0 && completedPixels > 0;
    const double throughputPixelsPerSecond = hasMeasuredRate ?
      (double)completedPixels * 1000.0 / elapsedMs : 0.0;
    json estimatedRemainingMs = nullptr;
    json estimatedTotalMs = nullptr;
    if (completedPixels >= totalPixels)
      estimatedRemainingMs = 0;
    if (hasMeasuredRate) {
      estimatedTotalMs = (long long)(elapsedMs * (double)totalPixels /
                                     (double)completedPixels);
      if (completedPixels < totalPixels) {
        estimatedRemainingMs =
          (long long)(elapsedMs * (double)(totalPixels - completedPixels) /
                      (double)completedPixels);
      }
    }
    if (emitStructured) {
      lastStructuredProgressMs = elapsedMs;
      if (!telemetry.Emit("progress", {
            {"completed_rows", completedRows},
            {"total_rows", inputHeight},
            {"completed_pixels", completedPixels},
            {"total_pixels", totalPixels},
            {"percent_complete", percentComplete},
            {"elapsed_ms", elapsedMs},
            {"throughput_pixels_per_second", throughputPixelsPerSecond},
            {"estimated_remaining_ms", estimatedRemainingMs},
            {"estimated_total_ms", estimatedTotalMs},
            {"requested_threads", cfgConnect.m_nThreads},
            {"effective_threads", effectiveThreads},
            {"execution_mode", executionMode},
            {"rows_per_apply", nRowsPerApply},
            {"completed_batches", completedRows / nRowsPerApply +
                                  (completedRows % nRowsPerApply ? 1 : 0)},
            {"total_batches", totalBatches}
          }))
        return false;
    }
    if (emitHuman) {
      lastHumanProgressMs = elapsedMs;
      const std::string timestamp = CIccApplyTelemetry::TimestampUtc();
      if (estimatedTotalMs.is_number_integer()) {
        fprintf(stderr,
                "[%s] iccApplyProfiles: progress rows=%u/%u pixels=%llu/%llu percent=%.3f elapsed_ms=%.6f throughput_pixels_per_second=%.3f eta_ms=%lld estimated_total_ms=%lld requested_threads=%d effective_threads=%d mode=%s\n",
                timestamp.c_str(), completedRows, inputHeight, completedPixels,
                totalPixels, percentComplete, elapsedMs, throughputPixelsPerSecond,
                estimatedRemainingMs.is_number_integer() ?
                  estimatedRemainingMs.get<long long>() : -1,
                estimatedTotalMs.get<long long>(), cfgConnect.m_nThreads,
                effectiveThreads,
                executionMode);
      }
      else {
        fprintf(stderr,
                "[%s] iccApplyProfiles: progress rows=%u/%u pixels=%llu/%llu percent=%.3f elapsed_ms=%.6f throughput_pixels_per_second=%.3f eta_ms=%s estimated_total_ms=unavailable requested_threads=%d effective_threads=%d mode=%s\n",
                timestamp.c_str(), completedRows, inputHeight, completedPixels,
                totalPixels, percentComplete, elapsedMs, throughputPixelsPerSecond,
                estimatedRemainingMs.is_number_integer() ? "0" : "unavailable",
                cfgConnect.m_nThreads, effectiveThreads,
                executionMode);
      }
    }
    return true;
  };
#endif

  // Boundary rule (per Max Derhak): TIFF pixel values use a *device encoding*
  // regardless of color space. Integer formats map linearly to [0, 1] via
  // division/multiplication by the format's full-scale; floating point passes
  // through unchanged. Any PCS-encoding bridging is handled inside the CMM's
  // first/last xforms, so the boundary code here is uniform and does not
  // depend on TIFF photometric or PCS color-space signatures.
  auto decodePixel = [&](icFloatNumber *pPixel, unsigned char *pSrcBytes) -> bool {
    switch(bps) {
      case 8: {
        const icUInt8Number *pSPixel = pSrcBytes;
        for (k=0; k<nSrcColorSamples; k++)
          pPixel[k] = (icFloatNumber)pSPixel[k] / 255.0f;
        break;
      }
      case 16: {
        const icUInt16Number *pSPixel = (const icUInt16Number*)pSrcBytes;
        for (k=0; k<nSrcColorSamples; k++)
          pPixel[k] = (icFloatNumber)pSPixel[k] / 65535.0f;
        break;
      }
      case 32:
        if (sizeof(icFloatNumber)==sizeof(icFloat32Number)) {
          memcpy(pPixel, pSrcBytes, nSrcColorSamples * sizeof(icFloat32Number));
        }
        else {
          const icFloat32Number *pSPixel = (const icFloat32Number*)pSrcBytes;
          for (k=0; k<nSrcColorSamples; k++)
            pPixel[k] = (icFloatNumber)pSPixel[k];
        }
        break;

      default:
        printf("Invalid source bit depth\n");
        return false;
    }

    return true;
  };

  auto encodePixel = [&](unsigned char *pDstBytes, icFloatNumber *pPixel) -> bool {
    switch(dbps) {
      case 8: {
        icUInt8Number *pDPixel = pDstBytes;
        for (k=0; k<nDestSamples; k++)
          pDPixel[k] = UnitClipToUInt8(pPixel[k]);
        break;
      }
      case 16: {
        icUInt16Number *pDPixel = (icUInt16Number*)pDstBytes;
        for (k=0; k<nDestSamples; k++)
          pDPixel[k] = UnitClipToUInt16(pPixel[k]);
        break;
      }
      case 32:
        if (sizeof(icFloatNumber)==sizeof(icFloat32Number)) {
          memcpy(pDstBytes, pPixel, dbpp);
        }
        else {
          icFloat32Number *pDPixel = (icFloat32Number*)pDstBytes;
          for (k=0; k<nDestSamples; k++)
            pDPixel[k] = static_cast<icFloat32Number>(pPixel[k]);
        }
        break;

      default:
        printf("Invalid destination bit depth\n");
        return false;
    }

    return true;
  };

  //Read and apply each line, batching adjacent rows for threaded CMMs.
  bool bApplySuccess = true;
#ifdef ICCDEV_TELEMETRY
  const char *applyFailureReason = nullptr;
#endif
  for (i=0; i<(int)SrcImg.GetHeight();) {
    if (bUseRowApply) {
      unsigned int nBatchRows = nRowsPerApply;
      const unsigned int nRemainingRows = SrcImg.GetHeight() - (unsigned int)i;
      if (nBatchRows > nRemainingRows)
        nBatchRows = nRemainingRows;

      for (unsigned int nRow = 0; nRow < nBatchRows; nRow++) {
#ifdef ICCDEV_PACKED_TIFF
        unsigned char *line = usePacked ? packedSrc.get() + nRow * packedSrcStride : pSBuf;
#else
        unsigned char *line = pSBuf;
#endif
        if (!ICC_TIFF_MEASURE(tiffRead, SrcImg.ReadLine(line))) {
          printf("Error reading line %u from Tiff file - '%s'\n",
                 (unsigned int)i + nRow, icSanitizeConsoleText(cfgApply.m_srcImgFile.c_str()).c_str());
          bApplySuccess = false;
          break;
        }

        if (usePacked)
          continue;
        ICC_TIFF_SCOPE(pixelConvert);
        icFloatNumber *pSrcFloatRow =
          pSrcRowBuf + (size_t)nRow * SrcImg.GetWidth() * nSrcColorSamples;
        for (sptr=pSBuf, j=0; j<(int)SrcImg.GetWidth(); j++, sptr+=sbpp) {
          if (!decodePixel(pSrcFloatRow + j * nSrcColorSamples, sptr)) {
            free(pSBuf);
            free(pDBuf);
            free(pSrcRowBuf);
            free(pDstRowBuf);
            return -1;
          }
        }
      }
      if (!bApplySuccess)
        break;

      const icUInt32Number nBatchPixels =
        (icUInt32Number)(SrcImg.GetWidth() * nBatchRows);
#ifdef ICC_APPLY_BATCH_TIMING
      std::chrono::steady_clock::time_point batchStarted;
      if (bDebug && !bQuiet)
        batchStarted = std::chrono::steady_clock::now();
      if (bDebug && !bQuiet)
        fprintf(stderr, "[%s] iccApplyProfiles: batch_started rows=%d-%u pixels=%u\n",
                CIccApplyTelemetry::TimestampUtc().c_str(), i,
                (unsigned int)i + nBatchRows - 1, nBatchPixels);
#endif
      icStatusCMM applyStatus;
#ifdef ICCDEV_LOCAL_PACKED_CPU
      if (useCpuPacked) {
        applyStatus = ICC_TIFF_MEASURE(packedCpuWorker,
          packedThreaded ? packedThreaded->ApplySpans(nBatchPixels, packedCpuSpan, &packedCpuBand)
                         : packedCpuSpan(*packedApply, 0, 0, nBatchPixels, &packedCpuBand));
#ifdef ICCDEV_TELEMETRY
        if (applyStatus != icCmmStatOk)
          applyFailureReason = "packed_cpu_apply_failed";
#endif
      }
      else
#endif
#ifdef ICCDEV_LOCAL_PACKED_GPU
      if (useGpu) {
        if (ICC_TIFF_MEASURE(apply, run.m_gpu.Apply(packedSrc.get(), packedDst.get(), nBatchPixels, gpuError)))
          applyStatus = icCmmStatOk;
        else {
          fprintf(stderr, "GPU apply failed: %s\n", icSanitizeConsoleText(gpuError).c_str());
          applyStatus = icCmmStatBad;
#ifdef ICCDEV_TELEMETRY
          applyFailureReason = "packed_gpu_apply_failed";
#endif
        }
      }
      else
#endif
        applyStatus = ICC_TIFF_MEASURE(apply, pTheCmm->Apply(pDstRowBuf, pSrcRowBuf, nBatchPixels));
#ifdef ICC_APPLY_BATCH_TIMING
      if (bDebug && !bQuiet) {
        const auto batchMs = std::chrono::duration_cast<std::chrono::milliseconds>(
          std::chrono::steady_clock::now() - batchStarted).count();
        fprintf(stderr, "[%s] iccApplyProfiles: batch_completed rows=%d-%u pixels=%u elapsed_ms=%lld status=%d\n",
                CIccApplyTelemetry::TimestampUtc().c_str(), i,
                (unsigned int)i + nBatchRows - 1, nBatchPixels,
                (long long)batchMs, (int)applyStatus);
      }
#endif
      if (applyStatus != icCmmStatOk) {
        printf("Profile application failed for lines %d-%u (status %d).\n", i,
               (unsigned int)i + nBatchRows - 1, (int)applyStatus);
        bApplySuccess = false;
        break;
      }

      for (unsigned int nRow = 0; nRow < nBatchRows; nRow++) {
#ifdef ICCDEV_PACKED_TIFF
        unsigned char *line = usePacked ? packedDst.get() + nRow * packedDstStride : pDBuf;
#else
        unsigned char *line = pDBuf;
#endif
        if (!usePacked) {
          ICC_TIFF_SCOPE(pixelConvert);
          icFloatNumber *pDstFloatRow =
            pDstRowBuf + (size_t)nRow * SrcImg.GetWidth() * nDestSamples;
          for (dptr=pDBuf, j=0; j<(int)SrcImg.GetWidth(); j++, dptr+=dbpp) {
            if (!encodePixel(dptr, pDstFloatRow + j * nDestSamples)) {
              free(pSBuf);
              free(pDBuf);
              free(pSrcRowBuf);
              free(pDstRowBuf);
              return -1;
            }
          }
        }

        if (!ICC_TIFF_MEASURE(tiffWrite, DstImg.WriteLine(line))) {
          printf("Error writing line %u to Tiff file - '%s'\n",
                 (unsigned int)i + nRow, icSanitizeConsoleText(cfgApply.m_dstImgFile.c_str()).c_str());
          bApplySuccess = false;
          break;
        }

        curper = static_cast<int>((static_cast<float>(i + nRow + 1) * 100.0f) /
                                  static_cast<float>(SrcImg.GetHeight()));
#ifdef ICCDEV_TELEMETRY
        if (!bQuiet && !bDebug && telemetry.m_mode != icTelemetryHuman &&
            curper != lastPer) {
#else
        if (!bQuiet && curper != lastPer) {
#endif
          printf("\r%d%%", curper);
          lastPer = curper;
        }
      }
      if (!bApplySuccess)
        break;
#ifdef ICCDEV_TELEMETRY
      if (!emitProgress((unsigned int)i + nBatchRows)) {
        bApplySuccess = false;
        break;
      }
#endif
      i += nBatchRows;
      continue;
    }
    else {
      if (!ICC_TIFF_MEASURE(tiffRead, SrcImg.ReadLine(pSBuf))) {
        printf("Error reading line %d from Tiff file - '%s'\n", i,
               icSanitizeConsoleText(cfgApply.m_srcImgFile.c_str()).c_str());
        bApplySuccess = false;
        break;
      }

      // CPU1 interleaves decode, transform and encode per pixel. Time a
      // whole row here so the timer itself does not dominate scalar work.
      ICC_TIFF_SCOPE(scalarRow);
      for (sptr=pSBuf, dptr=pDBuf, j=0; j<(int)SrcImg.GetWidth(); j++, sptr+=sbpp, dptr+=dbpp) {
        if (!decodePixel(SrcPixel, sptr)) {
          free(pSBuf);
          free(pDBuf);
          free(pSrcRowBuf);
          free(pDstRowBuf);
          return -1;
        }

        //Use CMM to convert SrcPixel to DestPixel
        icStatusCMM applyStatus = pTheCmm->Apply(DestPixel, SrcPixel);
        if (applyStatus != icCmmStatOk) {
          printf("Profile application failed at pixel %d on line %d (status %d).\n",
                 j, i, (int)applyStatus);
          bApplySuccess = false;
          break;
        }

        if (!encodePixel(dptr, DestPixel)) {
          free(pSBuf);
          free(pDBuf);
          free(pSrcRowBuf);
          free(pDstRowBuf);
          return -1;
        }
      }
    }

    if (!bApplySuccess)
      break;

    //Output the converted pixels to the destination image
    if (!ICC_TIFF_MEASURE(tiffWrite, DstImg.WriteLine(pDBuf))) {
      printf("Error writing line %d to Tiff file - '%s'\n", i, icSanitizeConsoleText(cfgApply.m_dstImgFile.c_str()).c_str());
      bApplySuccess = false;
      break;
    }

    //Display status of how much we have accomplished
    curper = static_cast<int>((static_cast<float>(i + 1) * 100.0f) /
                              static_cast<float>(SrcImg.GetHeight()));
#ifdef ICCDEV_TELEMETRY
    if (!bQuiet && !bDebug && telemetry.m_mode != icTelemetryHuman &&
        curper != lastPer) {
#else
    if (!bQuiet && curper != lastPer) {
#endif
      printf("\r%d%%", curper);
      lastPer = curper;
    }
#ifdef ICCDEV_TELEMETRY
    if (!emitProgress((unsigned int)i + 1)) {
      bApplySuccess = false;
      break;
    }
#endif
    i++;
  }
#ifdef ICCDEV_TELEMETRY
  if (!bQuiet && !bDebug && telemetry.m_mode != icTelemetryHuman)
#else
  if (!bQuiet)
#endif
    printf("\n");

  //Clean everything up by closeing files and freeing buffers
  ICC_TIFF_MEASURE(tiffFinalize, SrcImg.Close());

  free(pSBuf);
  free(pDBuf);
  free(pSrcRowBuf);
  free(pDstRowBuf);

  bool outputFinalizeFailed = !ICC_TIFF_MEASURE(tiffFinalize, DstImg.Close());
#ifdef ICCDEV_TELEMETRY
  if (bApplySuccess && !outputFinalizeFailed) {
    ICC_TIFF_SCOPE(tiffFinalize);
    CTiffImg verifiedOutput;
    // Finalization checks geometry only; the output strip may exceed the decode budget.
    if (!verifiedOutput.Open(cfgApply.m_dstImgFile.c_str(), true, 0, 0, false, 0, native.output) ||
        verifiedOutput.GetWidth() != inputWidth ||
        verifiedOutput.GetHeight() != inputHeight)
      outputFinalizeFailed = true;
  }
#endif
  if (bApplySuccess && outputFinalizeFailed) {
    fprintf(stderr, "Unable to finalize TIFF output '%s'\n",
            icSanitizeConsoleText(cfgApply.m_dstImgFile.c_str()).c_str());
    bApplySuccess = false;
  }
  // A later telemetry or evidence sidecar error must not discard a complete TIFF.
  const bool outputFinalized = bApplySuccess;

#ifdef ICCDEV_TELEMETRY
  std::string outputDigest;
  const bool needOutputDigest =
    bApplySuccess && (telemetryMode == icTelemetryJsonl || !evidenceFile.empty());
  const bool hasOutputDigest = needOutputDigest &&
    ICC_TIFF_MEASURE(tiffFinalize, icSha256File(cfgApply.m_dstImgFile.c_str(), outputDigest));
  if (needOutputDigest && !hasOutputDigest) {
    fprintf(stderr, "Unable to hash TIFF output '%s'\n",
            icSanitizeConsoleText(cfgApply.m_dstImgFile.c_str()).c_str());
    bApplySuccess = false;
  }
  if (bApplySuccess && telemetryMode == icTelemetryJsonl &&
      !telemetry.Emit("output_closed", {
        {"output", cfgApply.m_dstImgFile},
        {"output_digest", hasOutputDigest ? json(outputDigest) : json(nullptr)},
        {"elapsed_ms", telemetry.ElapsedMs()}
      }))
    bApplySuccess = false;

  const double elapsedMs = telemetry.ElapsedMs();
  const unsigned long long completedPixels =
    (unsigned long long)i * inputWidth;
  const double throughputPixelsPerSecond =
    elapsedMs > 0 ? (double)completedPixels * 1000.0 / elapsedMs : 0.0;
  bool evidenceWriteFailed = false;
  if (bApplySuccess && !evidenceFile.empty()) {
    FILE* evidence = icOpenNewRegularWriteTextFile(evidenceFile.c_str());
    if (!evidence) {
      fprintf(stderr, "Unable to create evidence file '%s'\n",
              icSanitizeConsoleText(evidenceFile.c_str()).c_str());
      bApplySuccess = false;
      evidenceWriteFailed = true;
    }
    else {
      json receipt = {
        {"schema", "iccdev-apply-evidence/v1"},
        {"tool", "iccApplyProfiles"},
        {"status", "success"},
        {"input", cfgApply.m_srcImgFile},
        {"input_ifd", cfgApply.m_srcIfd},
        {"input_ifd_provenance", ifdProvenance},
        {"input_main_ifd_count", inputMainIfdCount},
        {"input_subifd_count", inputSubIfdCount},
        {"output", cfgApply.m_dstImgFile},
        {"output_digest", hasOutputDigest ? json(outputDigest) : json(nullptr)},
        {"requested_threads", cfgConnect.m_nThreads},
        {"effective_threads", effectiveThreads},
        {"execution_mode", executionMode},
        {"rows_per_apply", nRowsPerApply},
        {"pixels_per_apply", pixelsPerApply},
        {"total_batches", totalBatches},
        {"completed_pixels", completedPixels},
        {"total_pixels", (unsigned long long)inputWidth * inputHeight},
        {"elapsed_ms", elapsedMs},
        {"throughput_pixels_per_second", throughputPixelsPerSecond}
      };
      const std::string text = receipt.dump(2) + "\n";
      const bool wrote = fwrite(text.data(), 1, text.size(), evidence) == text.size();
      const bool closed = icFlushAndClose(evidence);
      if (!wrote || !closed) {
        fprintf(stderr, "Unable to write evidence file '%s'\n",
                icSanitizeConsoleText(evidenceFile.c_str()).c_str());
        bApplySuccess = false;
        evidenceWriteFailed = true;
      }
    }
  }

  if (telemetryMode == icTelemetryJsonl &&
      !telemetry.Emit(bApplySuccess ? "run_completed" : "run_failed", {
        {"status", bApplySuccess ? "success" : "tool_failure"},
        {"exit_code", bApplySuccess ? 0 : -1},
        {"reason", outputFinalizeFailed ? json("output_finalize_failed") :
          (needOutputDigest && !hasOutputDigest) ? json("output_digest_failed") :
          evidenceWriteFailed ? json("evidence_write_failed") :
          applyFailureReason ? json(applyFailureReason) : json(nullptr)},
        {"completed_rows", i},
        {"total_rows", inputHeight},
        {"execution_mode", executionMode},
        {"requested_threads", cfgConnect.m_nThreads},
        {"effective_threads", effectiveThreads},
        {"rows_per_apply", nRowsPerApply},
        {"pixels_per_apply", pixelsPerApply},
        {"total_batches", totalBatches},
        {"completed_pixels", completedPixels},
        {"total_pixels", (unsigned long long)inputWidth * inputHeight},
        {"elapsed_ms", elapsedMs},
        {"throughput_pixels_per_second", throughputPixelsPerSecond}
      }))
    bApplySuccess = false;

  if (bVerbose && !bQuiet) {
    fprintf(stderr,
            "[%s] iccApplyProfiles: completed status=%s elapsed_ms=%.6f throughput_pixels_per_second=%.3f completed_pixels=%llu total_pixels=%llu requested_threads=%d effective_threads=%d mode=%s\n",
            CIccApplyTelemetry::TimestampUtc().c_str(),
            bApplySuccess ? "success" : "tool_failure", elapsedMs,
            throughputPixelsPerSecond, completedPixels,
            (unsigned long long)inputWidth * inputHeight,
            cfgConnect.m_nThreads, effectiveThreads,
            executionMode);
    telemetry.m_humanTerminal = true;
  }
#endif

  outputCleanup.keep = outputFinalized;
#ifdef ICCDEV_PACKED_TIFF
  if (bApplySuccess)
    ++run.m_images;
#endif
#ifdef ICCDEV_LOCAL_PACKED_CPU
  if (useCpuPacked && bApplySuccess) {
    run.m_packedCpuThreads = effectiveThreads;
    if (packedCpuBand.m_usedAllWorkers)
      ++run.m_allWorkerImages;
#ifdef ICCDEV_FUSED_PACKED_CPU
    if (packedCpuBand.m_clut)
      ++run.m_fusedCpuImages;
    if (run.m_shareFusedWorkers && packedCpuBand.m_clut && packedThreaded && !run.m_fusedWorkers) {
      run.m_fusedWorkers = packedThreaded;
      run.m_workerOwner = std::move(pConnect);
    }
#endif
  }
#endif
  return bApplySuccess ? 0 : -1;
}

#ifdef ICCDEV_PACKED_TIFF
int main(int argc, const char **argv)
{
  TiffHostPhases phases;
  const char *mode = getenv("ICCDEV_GPU_PHASES");
  phases.enabled = mode && (!strcmp(mode, "1") || !strcmp(mode, "host"));
  using Clock = TiffHostPhases::Clock;
#ifdef _WIN32
  if (phases.enabled) {
    QueryPerformanceFrequency(&phases.qpcFrequency);
    QueryPerformanceCounter(&phases.qpcStart);
  }
#endif
  const auto start = phases.enabled ? Clock::now() : Clock::time_point{};
#ifdef ICCDEV_LOCAL_PACKED_GPU
  Clock::time_point teardownStart;
  bool timeGpuTeardown = false;
#endif
  unsigned images = 0;
  int result;
  {
    PackedRun run;
    result = RunApply(argc, argv, run, phases);
    images = run.m_images;
#ifdef ICCDEV_LOCAL_PACKED_CPU
    if (!result && run.m_packedCpuThreads) {
      fprintf(stderr, "packed-cpu images=%u threads=%d\npacked-cpu-all-workers images=%u\n",
              images, run.m_packedCpuThreads, run.m_allWorkerImages);
#ifdef ICCDEV_FUSED_PACKED_CPU
      fprintf(stderr, "packed-cpu-fused images=%u\n", run.m_fusedCpuImages);
#endif
    }
#endif
#ifdef ICCDEV_LOCAL_PACKED_GPU
    if (!result && run.m_gpu.ContextCount())
      fprintf(stderr, "packed-gpu images=%u contexts=%u programs=%u table_uploads=%u\n",
              images, run.m_gpu.ContextCount(), run.m_gpu.ProgramCount(), run.m_gpu.TableUploadCount());
    timeGpuTeardown = phases.enabled && run.m_gpu.ContextCount() != 0;
    if (timeGpuTeardown)
      teardownStart = Clock::now();
#endif
  }
  if (phases.enabled) {
    const auto end = Clock::now();
#ifdef _WIN32
    QueryPerformanceCounter(&phases.qpcEnd);
#endif
#ifdef ICCDEV_LOCAL_PACKED_GPU
    if (timeGpuTeardown)
      phases.gpuTeardown = std::chrono::duration_cast<TiffHostPhases::Ns>(end - teardownStart);
#endif
    phases.Report(std::chrono::duration_cast<TiffHostPhases::Ns>(end - start), images, result);
  }
  return result;
}
#endif
