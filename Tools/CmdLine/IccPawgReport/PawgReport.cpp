/** @file
    File:       PawgReport.cpp

    Contains:   ICC PAWG profile assessment report support for IccPawgReport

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
#include "PawgReport.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "IccCmdLineUtil.h"
#include "IccProfile.h"
#include "IccMpeCalc.h"
#include "IccTagEmbedIcc.h"
#include "IccTag.h"
#include "IccTagBasic.h"
#include "IccTagFactory.h"
#include "IccTagLut.h"
#include "IccUtil.h"
#include "IccProfLibVer.h"
#include "IccFileUtil.h"
#include "IccQualityMetrics.h"
#include "IccSignatureRegistry.h"

namespace {

const char *kPawgUrl = "https://www.color.org/profiles/assessment/index.xalter";
const char *kIccTagRegistryUrl = "https://registry.color.org/tag-signatures/";
const char *kPrivateTagDocsUrl = "https://www.color.org/privatetag-documentation/";

const double kRoundTripWarnAvg = 2.0;
const double kRoundTripWarnMax = 10.0;
const double kRoundTripFailAvg = 5.0;
const double kRoundTripFailMax = 20.0;
const double kCurveWarnMaxError = 0.01;
const double kSmoothWarnMaxStep = 15.0;
const double kSmoothWarnCurvature = 8.0;
const double kCharacterizationWarnAvg = 2.0;
const double kCharacterizationWarnMax = 10.0;
const double kCharacterizationFailAvg = 5.0;
const double kCharacterizationFailMax = 20.0;

enum class PawgVerdict {
  Ok,
  Warn,
  Fail,
  NotApplicable,
  Gap,
  NotRun
};

struct RawTag {
  icTagSignature sig = (icTagSignature)0;
  uint32_t offset = 0;
  uint32_t size = 0;
};

struct RawProfile {
  std::vector<unsigned char> data;
  std::vector<RawTag> tags;
  uint32_t declaredSize = 0;
  uint32_t version = 0;
  uint32_t profileClass = 0;
  uint32_t colorSpace = 0;
  uint32_t pcs = 0;
  uint32_t cmm = 0;
  uint32_t platform = 0;
  uint32_t manufacturer = 0;
  uint32_t creator = 0;
  bool opened = false;
  bool hasHeader = false;
  bool hasTagTable = false;
  std::string readError;
};

struct PawgItem {
  const char *id;
  const char *title;
  PawgVerdict verdict;
  std::string detail;
  bool hasRoundTripMetrics = false;
  iccquality::RoundTripMetrics roundTripMetrics;
};

struct RuleTable {
  const icTagSignature *required;
  size_t requiredCount;
  const icTagSignature *alternative;
  size_t alternativeCount;
  const icTagSignature *optional;
  size_t optionalCount;
  const char *alternativeName;
  const char *icc1Section;
  const char *icc2Section;
};

struct HeaderCheck {
  PawgVerdict verdict;
  std::string detail;
};

struct PrivateTagStatus {
  int total = 0;
  int registered = 0;
  int undocumented = 0;
  std::string detail;
};

uint32_t ReadU32BE(const unsigned char *p)
{
  return ((uint32_t)p[0] << 24) |
         ((uint32_t)p[1] << 16) |
         ((uint32_t)p[2] << 8) |
         (uint32_t)p[3];
}

// Parse the ICC header fields and the tag table out of an already-populated
// raw.data.  Factored out of LoadRawProfile so the file loader and the in-memory
// loader (LoadRawProfileFromMemory, used by the #1775 assessment-only fuzz
// entries) apply byte-for-byte identical header/bounds handling -- the CLI and
// the overnight fuzzing harness must see the same view of a profile.
static bool ParseRawProfile(RawProfile &raw)
{
  raw.opened = true;
  raw.hasHeader = raw.data.size() >= 128;
  if (!raw.hasHeader) {
    raw.readError = "file is smaller than the 128-byte ICC header";
    return true;
  }

  raw.declaredSize = ReadU32BE(raw.data.data());
  raw.cmm = ReadU32BE(raw.data.data() + 4);
  raw.version = ReadU32BE(raw.data.data() + 8);
  raw.profileClass = ReadU32BE(raw.data.data() + 12);
  raw.colorSpace = ReadU32BE(raw.data.data() + 16);
  raw.pcs = ReadU32BE(raw.data.data() + 20);
  raw.platform = ReadU32BE(raw.data.data() + 40);
  raw.manufacturer = ReadU32BE(raw.data.data() + 48);
  raw.creator = ReadU32BE(raw.data.data() + 80);

  if (raw.data.size() < 132) {
    raw.readError = "file is too small for a tag count";
    return true;
  }

  uint32_t tagCount = ReadU32BE(raw.data.data() + 128);
  uint64_t tableBytes = 132ULL + (uint64_t)tagCount * 12ULL;
  if (tagCount > 100000 || tableBytes > raw.data.size()) {
    raw.readError = "tag table extends beyond the file";
    return true;
  }

  raw.hasTagTable = true;
  raw.tags.reserve(tagCount);
  for (uint32_t i = 0; i < tagCount; ++i) {
    const unsigned char *entry = raw.data.data() + 132 + (size_t)i * 12;
    RawTag tag;
    tag.sig = (icTagSignature)ReadU32BE(entry);
    tag.offset = ReadU32BE(entry + 4);
    tag.size = ReadU32BE(entry + 8);
    raw.tags.push_back(tag);
  }

  return true;
}

bool LoadRawProfile(const char *szFilename, RawProfile &raw)
{
  std::ifstream in(szFilename, std::ios::binary);
  if (!in) {
    raw.readError = "unable to open file";
    return false;
  }

  in.seekg(0, std::ios::end);
  std::streamoff end = in.tellg();
  // A directory (or other non-regular path) can be opened by std::ifstream
  // successfully, yet tellg() then reports a nonsensical length: libstdc++
  // returns LLONG_MAX (0x7fffffffffffffff) for a directory such as "/tmp".
  // That value flowed straight into raw.data.resize() below, requesting a ~9 EB
  // allocation that aborts under AddressSanitizer ("requested allocation size
  // 0x7fffffffffffffff", #1519).  An ICC profile carries its size in a uint32
  // header field, so any length that cannot fit a conformant profile is not one
  // we could ever load; reject it here exactly like an unreadable file so the
  // caller degrades to the same graceful "parse failed" report it already emits
  // for a missing path, instead of crashing.
  if (end < 0 || (uint64_t)end > 0xFFFFFFFFull) {
    raw.readError = "input is not a readable regular file";
    return false;
  }
  in.seekg(0, std::ios::beg);

  raw.data.resize((size_t)end);
  if (!raw.data.empty()) {
    in.read((char*)raw.data.data(), (std::streamsize)raw.data.size());
    if (!in) {
      raw.readError = "unable to read complete file";
      return false;
    }
  }

  return ParseRawProfile(raw);
}

// In-memory counterpart of LoadRawProfile, used by the assessment-only entries
// (AssessPawgFromMemory / PawgCompressionVerdict, #1775) so a fuzzer can drive
// the report straight from a byte buffer with no filesystem round-trip.  Applies
// the same uint32 profile-size ceiling as the file loader (#1519): a conformant
// profile carries its length in a uint32 header field, so a larger buffer cannot
// be one we could load.
bool LoadRawProfileFromMemory(const unsigned char *data, size_t size, RawProfile &raw)
{
  if (!data || (uint64_t)size > 0xFFFFFFFFull) {
    raw.readError = "input is not a readable profile buffer";
    return false;
  }
  raw.data.assign(data, data + size);
  return ParseRawProfile(raw);
}

std::string SigString(uint32_t sig)
{
  char buf[64];
  icGetSig(buf, sizeof(buf), sig, false);
  return std::string(buf);
}

bool StartsWith(const char *s, const char *prefix)
{
  return s && std::strncmp(s, prefix, std::strlen(prefix)) == 0;
}

template <typename T, size_t N>
size_t CountOf(const T (&)[N])
{
  return N;
}

// Attribute a private (non-spec) tag signature found in a profile body to the
// vendor that registered its signature range. Backed by the registered private
// tag-signature ranges, including the ICC's own private tags, encoded in
// the generated IccSignatureRegistry.h snapshot.
const IccTagSigRange *FindRegisteredPrivateTag(uint32_t sig)
{
  for (size_t i = 0; i < CountOf(kIccPrivateTagSigRanges); ++i) {
    const IccTagSigRange &range = kIccPrivateTagSigRanges[i];
    if (sig >= range.first && sig <= range.last) {
      return &range;
    }
  }
  return NULL;
}

// Look up an exact manufacturer signature in the Manufacturer Signatures
// registry snapshot. Returns the registrant's company name, or NULL if the
// signature is not registered.
const char *FindRegisteredManufacturer(uint32_t sig)
{
  for (size_t i = 0; i < CountOf(kIccManufacturerSignatures); ++i) {
    if (kIccManufacturerSignatures[i].sig == sig) {
      return kIccManufacturerSignatures[i].company;
    }
  }
  return NULL;
}

bool IsSpecTag(icTagSignature sig)
{
  // Display labels do not determine registration. Apple's factory-named
  // tags remain private, and the ICC.1 HAGC amendment defines an opaque
  // tag whose payload the factory does not yet interpret.
  if (sig == icSigAppleDescriptionMulti || sig == icSigAppleAltBlueTRC ||
      sig == icSigAppleAltGreenTRC || sig == icSigAppleAltRedTRC)
    return false;
  if (sig == icSigHeadroomAdaptiveGainCurveTag)
    return true;

  const char *name = CIccTagCreator::GetTagSigName(sig);
  return name && !StartsWith(name, "Unknown");
}

bool IsZeroOrPrintable(uint32_t sig)
{
  if (sig == 0) {
    return true;
  }
  for (int i = 0; i < 4; ++i) {
    unsigned char ch = (unsigned char)((sig >> (24 - i * 8)) & 0xff);
    if (ch < 0x20 || ch > 0x7e) {
      return false;
    }
  }
  return true;
}

// ICC.1:2022 sections 7.2.12 and 7.2.17: when used, the manufacturer shall
// match this registry and the creator should match it. Unused fields are zero.
// S3 checks both fields against manufacturer signatures, including KODA (#1459).
bool IsRegisteredManufacturerOrZero(uint32_t sig)
{
  return sig == 0 || FindRegisteredManufacturer(sig) != NULL;
}

// Some signatures are pervasive conventions that are not the zero signature, so
// they still warrant an S3 warning when absent from the registry.
// The two differ in whether ICC registration is even possible, so each
// carries its own complete explanation instead of a shared "not yet in the
// registry" suffix (ICC ruling on issue #1472, 2026-07-24):
//   'none' (0x6E6F6E65) -- "no manufacturer" placeholder. NOT registrable: the
//                          ICC ruled that the specification requires the zero
//                          signature here, so 'none' is a producer error, not a
//                          registration that is pending. Saying "not yet in the
//                          registry" would wrongly imply it is on its way in.
//   'ICC ' (0x49434320) -- the International Color Consortium's own reference
//                          profiles (also used by the iccDEV regression
//                          fixtures). Registration is undecided rather than
//                          refused, so "not yet" is accurate here.
// Returns the entire parenthetical body, so a caller must not append a registry
// snapshot reference of its own.
const char *KnownUnregisteredConventionNote(uint32_t sig)
{
  switch (sig) {
  case 0x6E6F6E65:  // 'none'
    return "\"no manufacturer\" placeholder; ICC.1:2022-05 section 7.2.17 requires the "
           "zero signature (00h) here, so 'none' is not registrable";
  case 0x49434320:  // 'ICC '
    return "International Color Consortium reference-profile signature, not yet in "
           "Manufacturer Signatures registry snapshot " ICCPAWG_REGISTRY_SNAPSHOT_DATE;
  default:
    return NULL;
  }
}

// Append the per-field "(<sig> ...)" explanation for an unregistered manufacturer
// or creator signature, softening the wording for the known conventions above.
// A known-convention note supplies the whole explanation (the registrable and
// non-registrable cases need different ones), so only the generic case appends
// the registry snapshot reference.
void AppendUnregisteredSigDetail(std::ostringstream &detail, uint32_t sig)
{
  if (!IsZeroOrPrintable(sig)) {
    return;
  }
  const char *note = KnownUnregisteredConventionNote(sig);
  detail << " (" << SigString(sig) << " ";
  if (note) {
    detail << note;
  }
  else {
    detail << "not in Manufacturer Signatures registry snapshot "
           << ICCPAWG_REGISTRY_SNAPSHOT_DATE;
  }
  detail << ")";
}

std::string HeaderSignatureDetail(const RawProfile &raw,
                                  bool cmmOk,
                                  bool platformOk,
                                  bool manufacturerOk,
                                  bool creatorOk)
{
  std::ostringstream detail;
  detail << "CMM " << (cmmOk ? "registered/zero" : "unregistered")
         << ", platform " << (platformOk ? "registered/zero" : "unregistered")
         << ", manufacturer " << (manufacturerOk ? "registered/zero" : "unregistered")
         << ", creator " << (creatorOk ? "registered/zero" : "unregistered");
  if (!manufacturerOk) {
    AppendUnregisteredSigDetail(detail, raw.manufacturer);
  }
  if (!creatorOk) {
    AppendUnregisteredSigDetail(detail, raw.creator);
  }
  return detail.str();
}

bool IsD50HeaderIlluminant(const RawProfile &raw)
{
  if (!raw.hasHeader) {
    return false;
  }
  const double x = (int32_t)ReadU32BE(raw.data.data() + 68) / 65536.0;
  const double y = (int32_t)ReadU32BE(raw.data.data() + 72) / 65536.0;
  const double z = (int32_t)ReadU32BE(raw.data.data() + 76) / 65536.0;
  // Use the library's D50 tolerance for the ICC.2 header.
  const double tolerance = raw.data[8] == 5 ? 0.0004 : 0.0001;
  return std::fabs(x - 0.9642) <= tolerance &&
         std::fabs(y - 1.0000) <= tolerance &&
         std::fabs(z - 0.8249) <= tolerance;
}

uint64_t Round4(uint64_t v)
{
  return (v + 3ULL) & ~3ULL;
}

bool TagInBounds(const RawTag &tag, uint64_t fileSize)
{
  uint64_t end = (uint64_t)tag.offset + (uint64_t)tag.size;
  return tag.offset >= 132 && end >= tag.offset && end <= fileSize;
}

// GCC 15 at -O3 without LTO reports -Wfree-nonheap-object on this function's
// vectors once it is inlined into EvaluatePawg, which other changes to this
// file or IccQualityMetrics.h can bring about.  The allocations are ordinary;
// the warning is a false positive.
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wfree-nonheap-object"
#endif
std::vector<RawTag> SortedUniqueTagRegions(const RawProfile &raw)
{
  std::vector<RawTag> tags = raw.tags;
  std::sort(tags.begin(), tags.end(), [](const RawTag &a, const RawTag &b) {
    if (a.offset != b.offset) {
      return a.offset < b.offset;
    }
    return a.size < b.size;
  });

  std::vector<RawTag> unique;
  for (const RawTag &tag : tags) {
    if (!unique.empty() && unique.back().offset == tag.offset) {
      if (tag.size > unique.back().size) {
        unique.back().size = tag.size;
      }
      continue;
    }
    unique.push_back(tag);
  }
  return unique;
}

// A stretch of file bytes claimed by one or more private tags. sig names the
// tag when exactly one tag claims the stretch.
struct PrivateRegion {
  size_t begin = 0;
  size_t end = 0;
  icTagSignature sig = (icTagSignature)0;
  size_t nTags = 0;
};

// The private-tag byte ranges, sorted and with overlaps merged, each tag
// limited to its first perTagLimit bytes before merging.
std::vector<PrivateRegion> SortedMergedPrivateTagRegions(const RawProfile &raw,
                                                         size_t perTagLimit)
{
  // A malformed table can point thousands of private tags at overlapping file
  // bytes. S12 and S13 need to inspect every byte claimed by a private tag,
  // not rescan the same bytes once per directory entry (#2988). Ranges that
  // only touch stay separate, so a scan cannot match a signature across a tag
  // boundary.
  std::vector<PrivateRegion> tags;
  tags.reserve(raw.tags.size());
  for (const RawTag &tag : raw.tags) {
    if (!IsSpecTag(tag.sig) && tag.size && TagInBounds(tag, raw.data.size())) {
      PrivateRegion region;
      region.begin = tag.offset;
      region.end = region.begin + std::min((size_t)tag.size, perTagLimit);
      region.sig = tag.sig;
      region.nTags = 1;
      tags.push_back(region);
    }
  }

  std::sort(tags.begin(), tags.end(), [](const PrivateRegion &a, const PrivateRegion &b) {
    if (a.begin != b.begin) {
      return a.begin < b.begin;
    }
    return a.end > b.end;
  });

  std::vector<PrivateRegion> merged;
  merged.reserve(tags.size());
  for (const PrivateRegion &tag : tags) {
    if (!merged.empty() && tag.begin < merged.back().end) {
      PrivateRegion &last = merged.back();
      last.end = std::max(last.end, tag.end);
      last.nTags++;
      continue;
    }
    merged.push_back(tag);
  }
  return merged;
}

std::string PrivateRegionName(const PrivateRegion &region)
{
  return region.nTags == 1 ? "private tag " + SigString(region.sig)
                           : "private tag data";
}
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic pop
#endif

int CountPrivateTags(const RawProfile &raw)
{
  int count = 0;
  for (const RawTag &tag : raw.tags) {
    if (!IsSpecTag(tag.sig)) {
      ++count;
    }
  }
  return count;
}

PrivateTagStatus AssessPrivateTags(const RawProfile &raw)
{
  PrivateTagStatus status;
  std::ostringstream registered;
  std::ostringstream undocumented;

  for (const RawTag &tag : raw.tags) {
    if (IsSpecTag(tag.sig)) {
      continue;
    }

    ++status.total;
    const IccTagSigRange *entry = FindRegisteredPrivateTag(tag.sig);
    if (entry) {
      if (status.registered) {
        registered << ", ";
      }
      registered << SigString(tag.sig) << "=" << entry->owner;
      ++status.registered;
    }
    // Registration (C6) does not imply public documentation (C7/C8).
    if (!entry || !entry->documented) {
      if (status.undocumented) {
        undocumented << ", ";
      }
      undocumented << SigString(tag.sig);
      ++status.undocumented;
    }
  }

  if (status.total == 0) {
    status.detail = "no private tags present";
  }
  else {
    std::ostringstream detail;
    detail << status.total << " private tag(s): "
           << status.registered << " registered in " << kIccTagRegistryUrl
           << ", " << status.undocumented << " without public documentation in "
           << kPrivateTagDocsUrl;
    if (status.registered) {
      detail << "; registered: " << registered.str();
    }
    if (status.undocumented) {
      detail << "; not listed: " << undocumented.str();
    }
    status.detail = detail.str();
  }

  return status;
}

PawgVerdict ValidationStatusVerdict(icValidateStatus status)
{
  if (status == icValidateOK) {
    return PawgVerdict::Ok;
  }
  if (status == icValidateWarning) {
    return PawgVerdict::Warn;
  }
  return PawgVerdict::Fail;
}

std::string ReportLines(const std::string &report, size_t limit = 1)
{
  std::istringstream in(report);
  std::string line, detail;
  size_t count = 0;
  while (std::getline(in, line)) {
    while (!line.empty() && (line[0] == ' ' || line[0] == '\t' || line[0] == '\r')) {
      line.erase(line.begin());
    }
    if (!line.empty()) {
      if (count == limit) {
        detail += "; ... (see iccDumpProfile -v)";
        break;
      }
      if (line.size() > 240) {
        line.resize(240);
        line += "...";
      }
      if (limit == 1)
        return line;
      if (count)
        detail += "; ";
      detail += line;
      ++count;
    }
  }
  return detail.empty() ? "validation reported an issue without detail" : detail;
}

std::string FirstCriticalReportLine(const std::string &report)
{
  const std::string criticalPrefix = icMsgValidateCriticalError;
  std::istringstream in(report);
  std::string line;
  while (std::getline(in, line)) {
    const size_t pos = line.find(criticalPrefix);
    if (pos != std::string::npos)
      return ReportLines(line.substr(pos));
  }
  return ReportLines(report);
}

// The first line of the report at the level of the status given, so that a
// verdict is explained by a line of its own level and not by whichever line
// the report happens to begin with.
std::string FirstReportLineAt(const std::string &report, icValidateStatus status)
{
  const std::string prefix = status == icValidateWarning ? icMsgValidateWarning :
                             status == icValidateNonCompliant ? icMsgValidateNonCompliant :
                             icMsgValidateCriticalError;
  std::istringstream in(report);
  std::string line;
  while (std::getline(in, line)) {
    const size_t pos = line.find(prefix);
    if (pos != std::string::npos)
      return ReportLines(line.substr(pos));
  }
  return ReportLines(report);
}

typedef bool (*SigValidator)(const RawProfile &raw, size_t offset, size_t end);

bool ValidatePe(const RawProfile &raw, size_t offset, size_t end)
{
  if (offset > end || end - offset < 64) {
    return false;
  }

  uint32_t peOff = (uint32_t)raw.data[offset + 60] |
                   ((uint32_t)raw.data[offset + 61] << 8) |
                   ((uint32_t)raw.data[offset + 62] << 16) |
                   ((uint32_t)raw.data[offset + 63] << 24);
  return peOff < 1024 && peOff <= end - offset - 4 &&
         raw.data[offset + peOff] == 'P' && raw.data[offset + peOff + 1] == 'E';
}

bool ValidateGzipHeader(const RawProfile &raw, size_t offset, size_t end)
{
  const size_t kGzipHeaderLen = 10;
  if (offset > end || end - offset < kGzipHeaderLen) {
    return false;
  }

  const unsigned char cm = raw.data[offset + 2];
  const unsigned char flg = raw.data[offset + 3];
  const unsigned char xfl = raw.data[offset + 8];
  const unsigned char os = raw.data[offset + 9];
  if (cm != 0x08 || (flg & 0xe0) != 0 || !(xfl == 0 || xfl == 2 || xfl == 4) ||
      !(os <= 13 || os == 255)) {
    return false;
  }

  size_t pos = offset + kGzipHeaderLen;
  if (flg & 0x04) {
    if (end - pos < 2) {
      return false;
    }
    const size_t extraLen = (size_t)raw.data[pos] | ((size_t)raw.data[pos + 1] << 8);
    pos += 2;
    if (extraLen > end - pos) {
      return false;
    }
    pos += extraLen;
  }
  if (flg & 0x08) {
    while (pos < end && raw.data[pos] != 0) {
      ++pos;
    }
    if (pos >= end) {
      return false;
    }
    ++pos;
  }
  if (flg & 0x10) {
    while (pos < end && raw.data[pos] != 0) {
      ++pos;
    }
    if (pos >= end) {
      return false;
    }
    ++pos;
  }
  if (flg & 0x02) {
    if (end - pos < 2) {
      return false;
    }
  }

  return true;
}

bool ValidateElf(const RawProfile &raw, size_t offset, size_t end)
{
  // Corroborate a "\x7fELF" hit against the ELF identification fields (e_ident)
  // plus e_type/e_version, so a coincidental 4-byte match in high-entropy CLUT
  // data does not fire S8. Need e_ident(16) + e_type(2) + e_machine(2) +
  // e_version(4) = 24 bytes.
  if (offset > end || end - offset < 24) {
    return false;
  }

  const unsigned char eiClass = raw.data[offset + 4];    // 1=32-bit, 2=64-bit
  const unsigned char eiData = raw.data[offset + 5];     // 1=little, 2=big endian
  const unsigned char eiVersion = raw.data[offset + 6];  // EV_CURRENT == 1
  if (!(eiClass == 1 || eiClass == 2) || !(eiData == 1 || eiData == 2) ||
      eiVersion != 1) {
    return false;
  }

  const bool be = (eiData == 2);
  const unsigned char *p = raw.data.data() + offset;
  const uint16_t eType = be ? (uint16_t)((p[16] << 8) | p[17])
                            : (uint16_t)(p[16] | (p[17] << 8));
  const uint32_t eVersion = be
    ? ((uint32_t)p[20] << 24 | (uint32_t)p[21] << 16 |
       (uint32_t)p[22] << 8 | (uint32_t)p[23])
    : ((uint32_t)p[20] | (uint32_t)p[21] << 8 |
       (uint32_t)p[22] << 16 | (uint32_t)p[23] << 24);

  // e_type: NONE/REL/EXEC/DYN/CORE (0-4), or the OS/processor-specific reserved
  // ranges (0xfe00-0xffff). e_version must be EV_CURRENT.
  const bool typeOk = eType <= 4 || (eType >= 0xfe00);  // && eType <= 0xffff implied by data type
  return typeOk && eVersion == 1;
}

bool ValidateShebang(const RawProfile &raw, size_t offset, size_t end)
{
  // The magic is "#!/" (3 bytes). A real shebang continues with a printable
  // interpreter path terminated by a newline; a coincidental "#!/" inside binary
  // CLUT data is followed by non-printable bytes well before any newline.
  const size_t kMaxLine = 256;
  size_t limit = end;
  if (limit - offset > kMaxLine) {
    limit = offset + kMaxLine;
  }
  for (size_t pos = offset + 3; pos < limit; ++pos) {
    const unsigned char c = raw.data[pos];
    if (c == '\n') {
      return true;  // a fully-printable interpreter line
    }
    if (c == '\t' || c == '\r') {
      continue;
    }
    if (c < 0x20 || c > 0x7e) {
      return false;  // control/binary byte => not a script line
    }
  }
  return false;  // no newline within a plausible interpreter-line length
}

bool HasSignature(const RawProfile &raw, const unsigned char *sig, size_t sigLen,
                  SigValidator validate, size_t begin, size_t end,
                  std::string &detail)
{
  if (sigLen == 0 || begin >= end || end > raw.data.size()) {
    return false;
  }

  for (size_t i = begin; i + sigLen <= end; ++i) {
    if (std::memcmp(raw.data.data() + i, sig, sigLen) != 0) {
      continue;
    }

    if (validate && !validate(raw, i, end)) {
      continue;
    }

    char msg[96];
    std::snprintf(msg, sizeof(msg), "signature at offset 0x%zx", i);
    detail = msg;
    return true;
  }
  return false;
}

bool HasAsciiSignatureCaseInsensitive(const RawProfile &raw, const char *sig,
                                      size_t begin, size_t end, std::string &detail)
{
  const size_t sigLen = std::strlen(sig);
  if (sigLen == 0 || begin >= end || end > raw.data.size()) {
    return false;
  }

  for (size_t i = begin; i + sigLen <= end; ++i) {
    bool matched = true;
    for (size_t j = 0; j < sigLen; ++j) {
      const unsigned char a = raw.data[i + j];
      const unsigned char b = static_cast<unsigned char>(sig[j]);
      if (std::tolower(a) != std::tolower(b)) {
        matched = false;
        break;
      }
    }
    if (matched) {
      // Corroborate: these signatures are dangerous only as text, so a genuine
      // hit sits inside printable content (embedded script/markup/command line).
      // A coincidental case-insensitive match inside binary CLUT data has little
      // or no printable context -- require adjacent printable bytes before/after.
      const size_t kMinContext = 16;
      size_t printableBefore = 0;
      for (size_t k = i; k > begin && printableBefore < kMinContext; --k) {
        const unsigned char c = raw.data[k - 1];
        if (c != '\t' && c != '\n' && c != '\r' && (c < 0x20 || c > 0x7e)) {
          break;
        }
        ++printableBefore;
      }
      size_t printableAfter = 0;
      for (size_t k = i + sigLen; k < end && printableAfter < kMinContext; ++k) {
        const unsigned char c = raw.data[k];
        if (c != '\t' && c != '\n' && c != '\r' && (c < 0x20 || c > 0x7e)) {
          break;
        }
        ++printableAfter;
      }
      if (printableBefore + printableAfter < kMinContext) {
        continue;
      }

      char msg[96];
      std::snprintf(msg, sizeof(msg), "signature at offset 0x%zx", i);
      detail = msg;
      return true;
    }
  }
  return false;
}

// The most bytes one ScanMalwareRange() call reads from begin.
const size_t kMaxMalwareScan = (size_t)10 * 1024 * 1024;

bool ScanMalwareRange(const RawProfile &raw, size_t begin, size_t end,
                      std::string &detail, size_t maxScan = kMaxMalwareScan)
{
  static const unsigned char elf[] = {0x7f, 'E', 'L', 'F'};
  static const unsigned char mz[] = {'M', 'Z'};
  static const unsigned char macho64[] = {0xcf, 0xfa, 0xed, 0xfe};
  static const unsigned char macho32[] = {0xce, 0xfa, 0xed, 0xfe};
  static const unsigned char shebang[] = {'#', '!', '/'};
  static const unsigned char pdf[] = {'%', 'P', 'D', 'F', '-'};
  static const unsigned char zip[] = {'P', 'K', 0x03, 0x04};
  static const unsigned char rar[] = {'R', 'a', 'r', '!', 0x1a, 0x07};
  static const unsigned char sevenZip[] = {'7', 'z', 0xbc, 0xaf, 0x27, 0x1c};
  static const unsigned char gzip[] = {0x1f, 0x8b, 0x08};

  struct Sig {
    const unsigned char *bytes;
    size_t len;
    const char *name;
    SigValidator validate;
  };
  static const Sig sigs[] = {
    {elf, sizeof(elf), "ELF executable", ValidateElf},
    {mz, sizeof(mz), "PE executable", ValidatePe},
    {macho64, sizeof(macho64), "Mach-O executable", nullptr},
    {macho32, sizeof(macho32), "Mach-O executable", nullptr},
    {shebang, sizeof(shebang), "script shebang", ValidateShebang},
    {pdf, sizeof(pdf), "embedded PDF", nullptr},
    {zip, sizeof(zip), "embedded ZIP archive", nullptr},
    {rar, sizeof(rar), "embedded RAR archive", nullptr},
    {sevenZip, sizeof(sevenZip), "embedded 7z archive", nullptr},
    {gzip, sizeof(gzip), "embedded gzip stream", ValidateGzipHeader}
  };

  // end can be below begin: the whole-file scan starts at 128 even when a
  // truncated file is shorter than that, and then nothing is scanned.
  size_t scanEnd = end;
  if (end > begin && end - begin > maxScan)
    scanEnd = begin + maxScan;
  for (const Sig &sig : sigs) {
    std::string offset;
    if (HasSignature(raw, sig.bytes, sig.len, sig.validate, begin, scanEnd, offset)) {
      detail = std::string(sig.name) + " " + offset;
      return true;
    }
  }

  struct TextSig {
    const char *text;
    const char *name;
  };
  static const TextSig textSigs[] = {
    {"<script", "embedded script markup"},
    {"<!doctype html", "embedded HTML document"},
    {"<html", "embedded HTML document"},
    {"<?php", "embedded PHP script"},
    {"javascript:", "embedded JavaScript URL"},
    {"vbscript:", "embedded VBScript URL"},
    {"invoke-expression", "PowerShell expression invocation"},
    {"iex(", "PowerShell expression invocation"},
    {"cmd.exe", "Windows command interpreter reference"},
    {"/bin/sh", "Unix shell reference"}
  };
  for (const TextSig &sig : textSigs) {
    std::string offset;
    if (HasAsciiSignatureCaseInsensitive(raw, sig.text, begin, scanEnd, offset)) {
      detail = std::string(sig.name) + " " + offset;
      return true;
    }
  }
  return false;
}

bool HasRepeatedPattern(const RawProfile &raw, size_t begin, size_t end,
                        const unsigned char *pattern, size_t patternLen,
                        size_t minBytes, std::string &detail,
                        const char *name)
{
  if (patternLen == 0 || minBytes < patternLen || begin >= end || end > raw.data.size()) {
    return false;
  }

  size_t runBytes = 0;
  size_t runStart = begin;
  for (size_t i = begin; i + patternLen <= end;) {
    if (std::memcmp(raw.data.data() + i, pattern, patternLen) == 0) {
      if (runBytes == 0) {
        runStart = i;
      }
      runBytes += patternLen;
      if (runBytes >= minBytes) {
        char msg[128];
        std::snprintf(msg, sizeof(msg), "%s sled at offset 0x%zx", name, runStart);
        detail = msg;
        return true;
      }
      i += patternLen;
    }
    else {
      runBytes = 0;
      ++i;
    }
  }
  return false;
}

bool ScanPrivateTagsForMalware(const RawProfile &raw, std::string &detail)
{
  // Each tag used to be scanned from its own offset up to kMaxMalwareScan
  // bytes. Merge those windows rather than whole tags, and scan each merged
  // window in full: a tag that starts inside a larger one is still scanned
  // from its own start, and the total is bounded by the file size.
  const std::vector<PrivateRegion> regions =
    SortedMergedPrivateTagRegions(raw, kMaxMalwareScan);
  for (const PrivateRegion &region : regions) {
    std::string local;
    if (ScanMalwareRange(raw, region.begin, region.end, local, SIZE_MAX)) {
      detail = PrivateRegionName(region) + ": " + local;
      return true;
    }
  }
  detail = CountPrivateTags(raw) == 0 ? "no private tags present" : "private tag bodies scanned";
  return false;
}

bool ScanPrivateTagsForNops(const RawProfile &raw, std::string &detail)
{
  const std::vector<PrivateRegion> regions =
    SortedMergedPrivateTagRegions(raw, SIZE_MAX);
  for (const PrivateRegion &region : regions) {
    const size_t begin = region.begin;
    const size_t end = region.end;
    int run = 0;
    for (size_t i = begin; i < end; ++i) {
      if (raw.data[i] == 0x90) {
        ++run;
        if (run >= 16) {
          detail = "x86 NOP sled in " + PrivateRegionName(region);
          return true;
        }
      }
      else {
        run = 0;
      }
    }

    static const unsigned char x86TwoByteNop[] = {0x66, 0x90};
    static const unsigned char x86ThreeByteNop[] = {0x0f, 0x1f, 0x00};
    static const unsigned char armNopLe[] = {0x00, 0xf0, 0x20, 0xe3};
    static const unsigned char armNopBe[] = {0xe3, 0x20, 0xf0, 0x00};
    static const unsigned char aarch64NopLe[] = {0x1f, 0x20, 0x03, 0xd5};
    static const unsigned char aarch64NopBe[] = {0xd5, 0x03, 0x20, 0x1f};
    std::string local;
    if (HasRepeatedPattern(raw, begin, end, x86TwoByteNop, sizeof(x86TwoByteNop), 16, local, "x86 two-byte NOP") ||
        HasRepeatedPattern(raw, begin, end, x86ThreeByteNop, sizeof(x86ThreeByteNop), 18, local, "x86 multi-byte NOP") ||
        HasRepeatedPattern(raw, begin, end, armNopLe, sizeof(armNopLe), 16, local, "ARM NOP") ||
        HasRepeatedPattern(raw, begin, end, armNopBe, sizeof(armNopBe), 16, local, "ARM NOP") ||
        HasRepeatedPattern(raw, begin, end, aarch64NopLe, sizeof(aarch64NopLe), 16, local, "AArch64 NOP") ||
        HasRepeatedPattern(raw, begin, end, aarch64NopBe, sizeof(aarch64NopBe), 16, local, "AArch64 NOP")) {
      detail = PrivateRegionName(region) + ": " + local;
      return true;
    }
  }
  detail = CountPrivateTags(raw) == 0 ? "no private tags present" : "no private-tag NOP sleds found";
  return false;
}

bool HasTag(CIccProfile *pIcc, icTagSignature sig)
{
  return pIcc && pIcc->IsTagPresent(sig);
}

bool HasAnyTag(CIccProfile *pIcc, const std::vector<icTagSignature> &sigs)
{
  for (icTagSignature sig : sigs) {
    if (HasTag(pIcc, sig)) {
      return true;
    }
  }
  return false;
}

PawgVerdict ChannelCountVerdict(CIccProfile *pIcc, std::string &detail)
{
  if (!pIcc) {
    detail = "profile did not load";
    return PawgVerdict::NotRun;
  }
  if (pIcc->m_Header.deviceClass == icSigNamedColorClass) {
    detail = "N/A: NamedColor profiles do not encode transform input/output channel counts";
    return PawgVerdict::NotApplicable;
  }

  // The A side as the tag validators take it: the data colour space, or the
  // spectral PCS of a v5 abstract profile whose data colour space is zero
  // (ICC.2:2023 7.2.8, #2725).
  const icUInt32Number dataChannels = icGetDataSpaceSamples(&pIcc->m_Header);
  const icUInt32Number pcsChannels = icGetSpaceSamples((icColorSpaceSignature)pIcc->m_Header.pcs);
  // The DToBx and BToDx tags connect to the spectral PCS in a v5 profile whose
  // header sets one (ICC.2:2023 9.2.42, "from a spectrally-based PCS ... to
  // Device"), and to the colorimetric PCS otherwise, as in ICC.1:2022.
  const icUInt32Number dPcsChannels = pIcc->m_Header.version >= icVersionNumberV5 ?
    icGetSpectralSpaceSamples(&pIcc->m_Header) : pcsChannels;
  int checked = 0;

  auto check_mbb = [&](icTagSignature sig, icUInt32Number expectedIn, icUInt32Number expectedOut) -> bool {
    CIccMBB *mbb = dynamic_cast<CIccMBB*>(pIcc->FindTag(sig));
    if (!mbb) {
      return true;
    }
    ++checked;
    return mbb->InputChannels() == expectedIn && mbb->OutputChannels() == expectedOut;
  };
  auto check_mpe = [&](icTagSignature sig, icUInt32Number expectedIn, icUInt32Number expectedOut) -> bool {
    CIccTagMultiProcessElement *mpe = dynamic_cast<CIccTagMultiProcessElement*>(pIcc->FindTag(sig));
    if (!mpe) {
      return true;
    }
    ++checked;
    return mpe->NumInputChannels() == expectedIn && mpe->NumOutputChannels() == expectedOut;
  };

  bool ok = true;
  ok = check_mbb(icSigAToB0Tag, dataChannels, pcsChannels) && ok;
  ok = check_mbb(icSigAToB1Tag, dataChannels, pcsChannels) && ok;
  ok = check_mbb(icSigAToB2Tag, dataChannels, pcsChannels) && ok;
  ok = check_mbb(icSigBToA0Tag, pcsChannels, dataChannels) && ok;
  ok = check_mbb(icSigBToA1Tag, pcsChannels, dataChannels) && ok;
  ok = check_mbb(icSigBToA2Tag, pcsChannels, dataChannels) && ok;
  ok = check_mpe(icSigDToB0Tag, dataChannels, dPcsChannels) && ok;
  ok = check_mpe(icSigDToB1Tag, dataChannels, dPcsChannels) && ok;
  ok = check_mpe(icSigDToB2Tag, dataChannels, dPcsChannels) && ok;
  ok = check_mpe(icSigDToB3Tag, dataChannels, dPcsChannels) && ok;
  ok = check_mpe(icSigBToD0Tag, dPcsChannels, dataChannels) && ok;
  ok = check_mpe(icSigBToD1Tag, dPcsChannels, dataChannels) && ok;
  ok = check_mpe(icSigBToD2Tag, dPcsChannels, dataChannels) && ok;
  ok = check_mpe(icSigBToD3Tag, dPcsChannels, dataChannels) && ok;

  if (!ok) {
    detail = "one or more transform tags have channel counts inconsistent with data colour space or PCS";
    return PawgVerdict::Warn;
  }
  detail = checked > 0 ? std::to_string(checked) + " transform tag(s) checked"
                       : "no transform channel-count mismatches found";
  return PawgVerdict::Ok;
}

// The ICC.2 profile an ICC.1 profile embeds under 'ICC5' (ICC Technical Note
// 04-2018), when the outer profile is below v5 and carries one that loaded.
static CIccProfile *EmbeddedV5Profile(CIccProfile *pIcc)
{
  if (!pIcc)
    return NULL;
  CIccTagEmbeddedProfile *pTag = dynamic_cast<CIccTagEmbeddedProfile*>(pIcc->FindTag(icSigEmbeddedV5ProfileTag));
  if (!pTag || !pTag->GetProfile())
    return NULL;
  if ((pTag->GetProfile()->m_Header.version >> 24) < 5)
    return NULL;
  return pTag->GetProfile();
}

PawgVerdict CalculatorCostVerdict(CIccProfile *pIcc, const RawProfile &raw, std::string &detail)
{
  // A v4 host with an embedded v5 sub-profile is where the calculators are:
  // the outer tags carry none, and this returned "not an iccMAX profile"
  // without looking inside (#2694).  The child is measured in its place,
  // and the detail says so.
  const char *scope = "";
  if (raw.hasHeader && ((raw.version >> 24) < 5)) {
    CIccProfile *pChild = EmbeddedV5Profile(pIcc);
    if (!pChild) {
      detail = "not an iccMAX profile";
      return PawgVerdict::NotApplicable;
    }
    pIcc = pChild;
    scope = "embedded v5 sub-profile: ";
  }
  else if (!raw.hasHeader) {
    detail = "not an iccMAX profile";
    return PawgVerdict::NotApplicable;
  }
  if (!pIcc) {
    detail = "profile did not load";
    return PawgVerdict::NotRun;
  }

  int mpeTags = 0;
  uint64_t elements = 0;
  uint64_t calculatorElements = 0;
  uint64_t calculatorOperations = 0;
  uint64_t estimatedCost = 0;
  for (TagEntryList::iterator it = pIcc->m_Tags.begin(); it != pIcc->m_Tags.end(); ++it) {
    CIccTagMultiProcessElement *mpe = dynamic_cast<CIccTagMultiProcessElement*>(pIcc->FindTag(*it));
    if (!mpe) {
      continue;
    }
    ++mpeTags;
    const icUInt32Number elemCount = mpe->NumElements();
    elements += elemCount;
    for (icUInt32Number i = 0; i < elemCount; ++i) {
      CIccMultiProcessElement *elem = mpe->GetElement((int)i);
      CIccMpeCalculator *calc = dynamic_cast<CIccMpeCalculator*>(elem);
      if (calc) {
        ++calculatorElements;
        const uint64_t operations = calc->GetTotalOps();
        calculatorOperations = operations > UINT64_MAX - calculatorOperations ?
                               UINT64_MAX : calculatorOperations + operations;
        const uint64_t elementCost =
            (uint64_t)std::max<icUInt16Number>(calc->NumInputChannels(), 1) *
            (uint64_t)std::max<icUInt16Number>(calc->NumOutputChannels(), 1) * 64ULL;
        estimatedCost = elementCost > UINT64_MAX - estimatedCost ?
                        UINT64_MAX : estimatedCost + elementCost;
      }
      else {
        if (estimatedCost != UINT64_MAX)
          ++estimatedCost;
      }
    }
  }

  std::ostringstream oss;
  oss << scope << mpeTags << " MPE tag(s), " << elements << " process element(s), "
      << calculatorElements << " calculator element(s), "
      << calculatorOperations << " calculator operation(s), estimated relative cost="
      << estimatedCost << "; local warning threshold=65536 operations";
  detail = oss.str();
  return (elements > 4096 || calculatorElements > 256 ||
          calculatorOperations > 65536 || estimatedCost > 65536) ?
         PawgVerdict::Warn : PawgVerdict::Ok;
}

static const icTagSignature kCommonRequired[] = {
  icSigProfileDescriptionTag,
  icSigCopyrightTag,
  icSigMediaWhitePointTag
};

static const icTagSignature kMatrixTrcAlternative[] = {
  icSigAToB0Tag,
  icSigRedMatrixColumnTag,
  icSigGreenMatrixColumnTag,
  icSigBlueMatrixColumnTag,
  icSigRedTRCTag,
  icSigGreenTRCTag,
  icSigBlueTRCTag,
  icSigGrayTRCTag
};

static const icTagSignature kOutputRequired[] = {
  icSigProfileDescriptionTag,
  icSigCopyrightTag,
  icSigMediaWhitePointTag,
  icSigAToB0Tag,
  icSigBToA0Tag,
  icSigGamutTag
};

static const icTagSignature kA2B0B2A0Required[] = {
  icSigProfileDescriptionTag,
  icSigCopyrightTag,
  icSigMediaWhitePointTag,
  icSigAToB0Tag,
  icSigBToA0Tag
};

static const icTagSignature kLinkRequired[] = {
  icSigProfileDescriptionTag,
  icSigCopyrightTag,
  icSigAToB0Tag,
  icSigProfileSequenceDescTag
};

// ICC.2 sections 8.2 and 8.6. The white points depend on the PCS fields.
static const icTagSignature kV5CommonRequired[] = {
  icSigProfileDescriptionTag,
  icSigCopyrightTag
};

static const icTagSignature kV5LinkAlternative[] = {
  icSigAToB0Tag,
  icSigDToB0Tag
};

static const icTagSignature kA2B0Required[] = {
  icSigProfileDescriptionTag,
  icSigCopyrightTag,
  icSigMediaWhitePointTag,
  icSigAToB0Tag
};

// ICC.2-2023 8.10 (#2562): a v5 NamedColor profile carries namedColorTag
// ('nmcl') where ICC.1 has namedColor2Tag ('ncl2').  The rule tables here are
// ICC.1's, so the named colour tag is matched under the spelling the profile's
// version defines.
static icTagSignature NamedColorTagFor(const CIccProfile *pIcc)
{
  return (pIcc && pIcc->m_Header.version >= icVersionNumberV5) ?
    icSigNamedColorTag : icSigNamedColor2Tag;
}

static const icTagSignature kNamedColorRequired[] = {
  icSigProfileDescriptionTag,
  icSigCopyrightTag,
  icSigMediaWhitePointTag,
  icSigNamedColor2Tag
};

// The optional tags every class allows, expanded into kCommonOptional and into
// the per-class lists below, so the lists cannot drift apart.
//
// CICP permissions depend on the version as well as the class (#2001).
// Use the library rule in IsAllowedForClass instead of listing it here.
#define PAWG_COMMON_OPTIONAL_TAGS \
  icSigCalibrationDateTimeTag, \
  icSigCharTargetTag, \
  icSigChromaticAdaptationTag, \
  icSigChromaticityTag, \
  icSigColorimetricIntentImageStateTag, \
  icSigColorantTableTag, \
  icSigColorantTableOutTag, \
  icSigDeviceMfgDescTag, \
  icSigDeviceModelDescTag, \
  icSigGamutTag, \
  icSigLuminanceTag, \
  icSigMeasurementTag, \
  icSigMediaBlackPointTag, \
  icSigMetaDataTag, \
  icSigOutputResponseTag, \
  icSigPerceptualRenderingIntentGamutTag, \
  icSigProfileSequceIdTag, \
  icSigSaturationRenderingIntentGamutTag, \
  icSigTechnologyTag, \
  icSigViewingCondDescTag, \
  icSigViewingConditionsTag, \
  icSigAToB1Tag, \
  icSigAToB2Tag, \
  icSigBToA1Tag, \
  icSigBToA2Tag, \
  icSigDToB0Tag, \
  icSigDToB1Tag, \
  icSigDToB2Tag, \
  icSigBToD0Tag, \
  icSigBToD1Tag, \
  icSigBToD2Tag

static const icTagSignature kCommonOptional[] = {
  PAWG_COMMON_OPTIONAL_TAGS
};

static const icTagSignature kV5LinkOptional[] = {
  PAWG_COMMON_OPTIONAL_TAGS,
  icSigProfileSequenceDescTag,
  icSigProfileSequenceInformationTag,
  icSigSpectralViewingConditionsTag
};

// ICC.1:2022 permits DToB0Tag to DToB3Tag and BToD0Tag to BToD3Tag in an
// N-component LUT-based Input, Display or Output profile and in a ColorSpace
// profile (8.3.2, 8.4.2, 8.5.2, 8.7), DToB0Tag alone in a DeviceLink or
// Abstract profile (8.6, 8.8), and none in a NamedColor profile.  The 3 pair,
// which 9.1 gives the absolute rendering intent, is added here for the four
// classes that allow it; as for the 0 to 2 pairs, C5 cannot tell a LUT-based
// profile from a matrix-based or monochrome one by class alone.
// kCommonOptional is not narrowed here: it still lets every class, DeviceLink,
// Abstract and NamedColor included, carry the 0 to 2 pairs.
//
// preview0Tag to preview2Tag: ICC.1:2022 9.2.40 to 9.2.42 define each as the
// combination of a BToAx tag and AToB1Tag, so they are allowed in the four
// classes that carry a BToA tag, and not in DeviceLink, Abstract or NamedColor
// (#3180).  The class clauses in 8 do not list them for any class.
static const icTagSignature kOutputColorSpaceOptional[] = {
  PAWG_COMMON_OPTIONAL_TAGS,
  icSigDToB3Tag,
  icSigBToD3Tag,
  icSigPreview0Tag,
  icSigPreview1Tag,
  icSigPreview2Tag
};

// kOutputColorSpaceOptional plus BToA0Tag, for Input and Display. Only C5 reads
// optional lists. ICC.2 has separate requirements in HasRequiredTags().
//
// BToA0Tag: ICC.1:2022 permits it in every Input and Display profile (8.3.2 to
// 8.3.4, 8.4.3, 8.4.4) and requires it of an N-component LUT-based Display
// profile (8.4.2), so C5 reported a profile doing what the specification
// demands as carrying a "standard tag outside the local class rule table".
// ICC.1 C4 does not require it for 8.4.2: by class alone it cannot tell a LUT-based
// Display profile from a matrix-based one.  It cannot go in kCommonOptional,
// which every class reads, or in kMatrixTrcAlternative, C4's any-of set, where
// it would let C4 pass an Input or Display profile with no forward transform.
static const icTagSignature kInputDisplayOptional[] = {
  PAWG_COMMON_OPTIONAL_TAGS,
  icSigDToB3Tag,
  icSigBToD3Tag,
  icSigPreview0Tag,
  icSigPreview1Tag,
  icSigPreview2Tag,
  icSigBToA0Tag
};

#undef PAWG_COMMON_OPTIONAL_TAGS

bool ContainsTag(const icTagSignature *tags, size_t count, icTagSignature sig)
{
  for (size_t i = 0; i < count; ++i) {
    if (tags[i] == sig) {
      return true;
    }
  }
  return false;
}

bool HasAnyRequiredAlternative(CIccProfile *pIcc, const RuleTable &rule)
{
  // CWE-400/CWE-834: the RuleTable entries are static, trusted definitions whose
  // alternative[] arrays hold only a handful of tags; clamp to an explicit upper
  // bound so the walk can never run unbounded if a count is ever miswired.
  const size_t nMaxRuleTags = 64;
  size_t nAlt = (rule.alternativeCount > nMaxRuleTags) ? nMaxRuleTags : rule.alternativeCount;
  for (size_t i = 0; i < nAlt; ++i) {
    if (HasTag(pIcc, rule.alternative[i])) {
      return true;
    }
  }
  return rule.alternativeCount == 0;
}

const RuleTable *GetRuleTable(const CIccProfile &profile)
{
  // ICC.2 adds ColorEncodingSpace at 8.7, shifting the later classes.
  static const RuleTable inputRule = {
    kCommonRequired, CountOf(kCommonRequired),
    kMatrixTrcAlternative, CountOf(kMatrixTrcAlternative),
    kInputDisplayOptional, CountOf(kInputDisplayOptional),
    "A2B0 or matrix/TRC transform",
    "8.3", "8.3"
  };
  static const RuleTable displayRule = {
    kCommonRequired, CountOf(kCommonRequired),
    kMatrixTrcAlternative, CountOf(kMatrixTrcAlternative),
    kInputDisplayOptional, CountOf(kInputDisplayOptional),
    "A2B0 or matrix/TRC transform",
    "8.4", "8.4"
  };
  static const RuleTable outputRule = {
    kOutputRequired, CountOf(kOutputRequired),
    NULL, 0,
    kOutputColorSpaceOptional, CountOf(kOutputColorSpaceOptional),
    NULL,
    "8.5", "8.5"
  };
  static const RuleTable linkRule = {
    kLinkRequired, CountOf(kLinkRequired),
    NULL, 0,
    kCommonOptional, CountOf(kCommonOptional),
    NULL,
    "8.6", "8.6"
  };
  static const RuleTable v5LinkRule = {
    kV5CommonRequired, CountOf(kV5CommonRequired),
    kV5LinkAlternative, CountOf(kV5LinkAlternative),
    kV5LinkOptional, CountOf(kV5LinkOptional),
    "A2B0 or D2B0",
    "8.6", "8.6"
  };
  static const RuleTable colorSpaceRule = {
    kA2B0B2A0Required, CountOf(kA2B0B2A0Required),
    NULL, 0,
    kOutputColorSpaceOptional, CountOf(kOutputColorSpaceOptional),
    NULL,
    "8.7", "8.8"
  };
  static const RuleTable abstractRule = {
    kA2B0Required, CountOf(kA2B0Required),
    NULL, 0,
    kCommonOptional, CountOf(kCommonOptional),
    NULL,
    "8.8", "8.9"
  };
  static const RuleTable namedColorRule = {
    kNamedColorRequired, CountOf(kNamedColorRequired),
    NULL, 0,
    kCommonOptional, CountOf(kCommonOptional),
    NULL,
    "8.9", "8.10"
  };

  switch (profile.m_Header.deviceClass) {
    case icSigInputClass:
      return &inputRule;
    case icSigDisplayClass:
      return &displayRule;
    case icSigOutputClass:
      return &outputRule;
    case icSigLinkClass:
      return profile.m_Header.version >= icVersionNumberV5 ? &v5LinkRule : &linkRule;
    case icSigColorSpaceClass:
      return &colorSpaceRule;
    case icSigAbstractClass:
      return &abstractRule;
    case icSigNamedColorClass:
      return &namedColorRule;
    default:
      return NULL;
  }
}

bool UsesV5IntentTransforms(const icHeader &header)
{
  return header.version >= icVersionNumberV5 &&
         (header.deviceClass == icSigInputClass || header.deviceClass == icSigDisplayClass ||
          header.deviceClass == icSigOutputClass || header.deviceClass == icSigColorSpaceClass);
}

// The two CIccProfile transform inventories only count LUT tags. Match the
// matrix/TRC alternatives in CheckRequiredTags and the PCS used by the CMM.
bool HasMatrixOrGrayTransform(CIccProfile *profile)
{
  const icHeader &header = profile->m_Header;
  const bool inputOrDisplay = header.deviceClass == icSigInputClass ||
                              header.deviceClass == icSigDisplayClass;
  if (header.colorSpace == icSigGrayData)
    return (inputOrDisplay || header.deviceClass == icSigOutputClass) &&
           (header.pcs == icSigXYZData || header.pcs == icSigLabData) &&
           HasTag(profile, icSigGrayTRCTag);

  return inputOrDisplay && header.colorSpace == icSigRgbData && header.pcs == icSigXYZData &&
         HasTag(profile, icSigRedMatrixColumnTag) && HasTag(profile, icSigGreenMatrixColumnTag) &&
         HasTag(profile, icSigBlueMatrixColumnTag) && HasTag(profile, icSigRedTRCTag) &&
         HasTag(profile, icSigGreenTRCTag) && HasTag(profile, icSigBlueTRCTag);
}

bool IsAllowedForClass(const RuleTable *rule, const icHeader &header, icTagSignature sig)
{
  if (sig == icSigCicpTag)
    return CIccTagCicp::IsAllowedInClass(header);
  if (!rule) {
    return false;
  }
  if (header.version >= icVersionNumberV5) {
    if (header.deviceClass == icSigOutputClass && header.colorSpace == icSigGrayData &&
        (header.pcs == icSigXYZData || header.pcs == icSigLabData) && sig == icSigGrayTRCTag)
      return true;
    // ICC.2:2023 6.3.2 and 8.2. PCC tags also describe a colorimetric PCS.
    if (header.deviceClass != icSigLinkClass &&
        (sig == icSigSpectralViewingConditionsTag || sig == icSigCustomToStandardPccTag ||
         sig == icSigStandardToCustomPccTag || (header.spectralPCS && sig == icSigSpectralWhitePointTag)))
      return true;
    // Sections 8.3-8.6 recommend colourant information for xCLR and ncXXXX.
    if (sig == icSigColorantInfoTag && icIsSpaceCLR(header.colorSpace) &&
        (header.deviceClass == icSigInputClass || header.deviceClass == icSigDisplayClass ||
         header.deviceClass == icSigOutputClass || header.deviceClass == icSigLinkClass))
      return true;
    if (header.deviceClass == icSigLinkClass && sig == icSigColorantInfoOutTag && icIsSpaceCLR(header.pcs))
      return true;
  }
  if (UsesV5IntentTransforms(header)) {
    // Sections 8.3-8.5 and 8.8 also permit gamut boundary descriptions.
    if (sig == icSigAToB3Tag || sig == icSigBToA3Tag ||
        sig == icSigGamutBoundaryDescription0Tag || sig == icSigGamutBoundaryDescription1Tag ||
        sig == icSigGamutBoundaryDescription2Tag || sig == icSigGamutBoundaryDescription3Tag)
      return true;
    if (header.deviceClass == icSigInputClass && header.mcs &&
        (sig == icSigAToM0Tag || sig == icSigMultiplexTypeArrayTag))
      return true;
  }
  return ContainsTag(rule->required, rule->requiredCount, sig) ||
         ContainsTag(rule->alternative, rule->alternativeCount, sig) ||
         ContainsTag(rule->optional, rule->optionalCount, sig);
}

bool HasRequiredTags(CIccProfile *pIcc, std::string &detail)
{
  if (!pIcc) {
    detail = "profile did not load";
    return false;
  }

  std::vector<std::string> missing;
  const RuleTable *rule = GetRuleTable(*pIcc);
  if (!rule) {
    detail = "profile class has no local PAWG required-tag rule";
    return false;
  }

  auto requireTag = [&](icTagSignature sig) {
    if (!HasTag(pIcc, sig)) {
      missing.push_back(SigString(sig));
    }
  };

  const icHeader &header = pIcc->m_Header;
  const bool isV5 = header.version >= icVersionNumberV5;
  if (isV5 && header.deviceClass != icSigLinkClass) {
    // ICC.2:2023 8.2. GetRuleTable limits this path to the supported classes.
    for (icTagSignature sig : kV5CommonRequired)
      requireTag(sig);
    if (header.pcs)
      requireTag(icSigMediaWhitePointTag);
    if (header.spectralPCS)
      requireTag(icSigSpectralWhitePointTag);

    // Sections 8.3-8.5 and 8.8 require a direction, not a particular intent.
    if (UsesV5IntentTransforms(header)) {
      const bool needsReverse = header.deviceClass != icSigInputClass;
      // ICC.2:2023 7.2.9 ties A2B/B2A to the colorimetric PCS field.
      if (!header.pcs && header.spectralPCS) {
        if (!HasAnyTag(pIcc, {icSigDToB0Tag, icSigDToB1Tag, icSigDToB2Tag, icSigDToB3Tag}))
          missing.push_back("forward transform (D2B0-3)");
        if (needsReverse && !HasAnyTag(pIcc, {icSigBToD0Tag, icSigBToD1Tag, icSigBToD2Tag, icSigBToD3Tag}))
          missing.push_back("reverse transform (B2D0-3)");
      }
      else if (!HasMatrixOrGrayTransform(pIcc)) {
        if (!pIcc->HasDeviceToPcsTransform())
          missing.push_back("forward transform (A2B0-3 or D2B0-3)");
        if (needsReverse && !pIcc->HasPcsToDeviceTransform())
          missing.push_back("reverse transform (B2A0-3 or B2D0-3)");
      }
      if (header.deviceClass == icSigInputClass && header.mcs) {
        requireTag(icSigAToM0Tag);
        requireTag(icSigMultiplexTypeArrayTag);
      }
    }
    else if (header.deviceClass == icSigAbstractClass) {
      // Sections 7.2.9 and 8.9 restrict the spectral-only case to D2B0.
      if (!header.pcs && header.colorSpace && header.spectralPCS)
        requireTag(icSigDToB0Tag);
      else if (!HasAnyTag(pIcc, {icSigAToB0Tag, icSigDToB0Tag}))
        missing.push_back("A2B0 or D2B0");
    }
    else if (header.deviceClass == icSigNamedColorClass) {
      requireTag(icSigNamedColorTag);
    }
  }
  else {
    const size_t nReq = std::min<size_t>(rule->requiredCount, 64);
    for (size_t i = 0; i < nReq; ++i)
      requireTag(rule->required[i]);
    if (!HasAnyRequiredAlternative(pIcc, *rule))
      missing.push_back(rule->alternativeName ? rule->alternativeName : "required transform alternative");
  }

  // ICC.1:2022 8.2 conditions 'chad' on the adopted white of the measurement
  // data. The PCS illuminant checked by S4 and C10 cannot establish it.
  std::string reference;
  if (header.version >= icVersionNumberV4) {
    reference = isV5 ? " (ICC.2:2023 section " : " (ICC.1-2022-05 section ";
    reference += isV5 ? rule->icc2Section : rule->icc1Section;
    reference += ")";
  }
  if (!missing.empty()) {
    std::ostringstream oss;
    for (size_t i = 0; i < missing.size(); ++i) {
      if (i) {
        oss << ", ";
      }
      oss << missing[i];
    }
    detail = "missing " + oss.str() + reference;
    return false;
  }

  if (header.version < icVersionNumberV4) {
    detail = "required tags present under the local profile class rules";
    return true;
  }
  detail = "required tags present for profile class" + reference;
  return true;
}

PawgVerdict TagValueEncodingVerdict(CIccProfile *pIcc, std::string &detail)
{
  if (!pIcc) {
    detail = "profile did not load";
    return PawgVerdict::NotRun;
  }

  icValidateStatus worst = icValidateOK;
  std::vector<std::string> issues;
  for (TagEntryList::iterator it = pIcc->m_Tags.begin(); it != pIcc->m_Tags.end(); ++it) {
    CIccTag *tag = pIcc->FindTag(*it);
    if (!tag) {
      worst = icValidateCriticalError;
      issues.push_back(SigString(it->TagInfo.sig) + ": tag failed to load");
      continue;
    }

    std::string report;
    const icValidateStatus status = tag->Validate(icGetSigPath(it->TagInfo.sig), report, pIcc);
    worst = icMaxStatus(worst, status);
    if (status != icValidateOK && issues.size() < 4) {
      // Several locales can warn in a single mluc. Keep them in one tag slot
      // so they cannot crowd out the next tag (e.g. rXYZ in #3219).
      const bool mlucWarnings = status == icValidateWarning &&
                                tag->GetType() == icSigMultiLocalizedUnicodeType;
      issues.push_back(SigString(it->TagInfo.sig) + ": " + ReportLines(report, mlucWarnings ? 4 : 1));
    }
  }

  if (worst == icValidateOK) {
    detail = "tag structures, ranges, and encoded values pass library validation";
  }
  else {
    std::ostringstream oss;
    for (size_t i = 0; i < issues.size(); ++i) {
      if (i) {
        oss << "; ";
      }
      oss << issues[i];
    }
    detail = issues.empty() ? "tag value validation reported issues" : oss.str();
  }
  return ValidationStatusVerdict(worst);
}

PawgVerdict TagTypeAllowedVerdict(CIccProfile *pIcc, std::string &detail)
{
  if (!pIcc) {
    detail = "profile did not load";
    return PawgVerdict::NotRun;
  }

  // C3 asks about tag types alone.  Validate() also reports on the header, the
  // required tags and every tag's contents, so its status and first line put
  // any validation finding under C3: a negative colorant Z, which C1 already
  // reports, showed here as a tag-type warning (#2806).  CheckTagTypes() is the
  // step of Validate() that answers this question.
  std::string report;
  const icValidateStatus status = pIcc->CheckTagTypes(report);
  if (status == icValidateOK) {
    detail = "tag signatures use allowed tag types";
  }
  else {
    detail = FirstReportLineAt(report, status);
  }
  return ValidationStatusVerdict(status);
}

// What Validate() finds about the profile as a whole, when it is worse than
// anything the tags (C1) or their types (C3) account for: a header field, a
// tag the library requires, duplicate tags.  Such a finding belongs to no tag,
// so the per-tag pass does not see it.  C3 showed it while it reported
// Validate()'s whole verdict; C1, which already carries a critical finding of
// this kind, carries the rest now, so narrowing C3 loses no verdict (#2080).
bool WholeProfileFinding(CIccProfile *pIcc, PawgVerdict tagVerdict, PawgVerdict &verdict, std::string &detail)
{
  if (!pIcc)
    return false;

  std::string typeReport;
  const PawgVerdict typeVerdict = ValidationStatusVerdict(pIcc->CheckTagTypes(typeReport));

  std::string report;
  const icValidateStatus status = pIcc->Validate(report);
  const PawgVerdict whole = ValidationStatusVerdict(status);

  // Ok < Warn < Fail in the enum; nothing here yields the other verdicts.
  if (whole <= tagVerdict || whole <= typeVerdict)
    return false;

  verdict = whole;
  detail = "IccProfLib validation: " + FirstReportLineAt(report, status);
  return true;
}

// True for the three DEFLATE-backed tag TYPE signatures.  The compression
// measurement keys on the tag *type*, so it reads identically whether or not this
// build links zlib (issue #1775: "Compression On or Off, not gzip") -- detection
// never depends on being able to inflate.  Deliberately distinct from
// ValidateGzipHeader()'s gzip *malware* scan, which hunts a gzip magic inside
// private-tag payloads; here we recognise legitimate compressed ICC tag types.
bool IsCompressedTagTypeSig(uint32_t typeSig)
{
  return typeSig == (uint32_t)icSigZipUtf8TextType ||   // 'zut8'
         typeSig == (uint32_t)icSigZipXmlType ||         // 'zxml'
         typeSig == (uint32_t)icSigZipXMLType;           // 'ZXML' (X-Rite CxF)
}

// Measures the profile's compression surface for PAWG item S14.  Enumerates
// compressed tags from the RAW bytes -- so the measurement still runs when
// IccProfLib could not parse the profile (fuzz robustness): a tag's 4-byte TYPE
// signature lives at its data offset, and a 'data' tag additionally carries an
// icCompressedData bit in its flags word at data+8.  The measurement is
// build-independent; only how much can be *said* about the content depends on
// zlib, which is why a compressed tag on a no-zlib build is reported as a Gap
// (measured, but content not decodable here) rather than a silent pass.
PawgVerdict CompressionPathVerdict(const RawProfile &raw, CIccProfile *pIcc, std::string &detail)
{
  (void)pIcc;  // detection is raw-bytes based; pIcc reserved for future content checks
  const uint64_t fileSize = raw.data.size();
  std::vector<std::string> compressed;

  for (const RawTag &tag : raw.tags) {
    const uint64_t typeOff = tag.offset;
    if (typeOff + 4 > fileSize)
      continue;                       // truncated/out-of-bounds tag: S6/S7 report it
    const uint32_t typeSig = ReadU32BE(raw.data.data() + (size_t)typeOff);

    bool isCompressed = IsCompressedTagTypeSig(typeSig);
    if (!isCompressed && typeSig == (uint32_t)icSigDataType && typeOff + 12 <= fileSize) {
      // 'data' tag on disk is [type][reserved][flags]; icCompressedData -> compressed.
      const uint32_t flags = ReadU32BE(raw.data.data() + (size_t)typeOff + 8);
      if (flags & (uint32_t)icCompressedData)
        isCompressed = true;
    }
    if (isCompressed)
      compressed.push_back(SigString(tag.sig) + " (" + SigString(typeSig) + ")");
  }

  if (compressed.empty()) {
    detail = "no DEFLATE-compressed tags (zut8/zxml/compressed data) present";
    return PawgVerdict::Ok;
  }

  std::ostringstream oss;
  oss << compressed.size() << " compressed tag(s): ";
  for (size_t i = 0; i < compressed.size(); ++i) {
    if (i)
      oss << ", ";
    oss << compressed[i];
  }
#ifdef ICC_USE_ZLIB
  // zlib linked: Describe()/GetText() can inflate and inspect the content, so the
  // mere presence of compressed tags is not itself a finding.
  oss << "; zlib linked in this build - compressed content is assessable";
  detail = oss.str();
  return PawgVerdict::Ok;
#else
  // No zlib: the compressed bytes are retained losslessly (Read/Write are
  // passthrough) but cannot be decoded here, so the content is unassessed.  Flag
  // it as a Gap so a no-zlib assessment run never implies it examined content it
  // could not decompress.
  oss << "; no zlib in this build - compressed content not assessed (bytes retained losslessly)";
  detail = oss.str();
  return PawgVerdict::Gap;
#endif
}

bool IsKnownProfileClass(uint32_t cls)
{
  return cls == icSigInputClass ||
         cls == icSigDisplayClass ||
         cls == icSigOutputClass ||
         cls == icSigLinkClass ||
         cls == icSigColorSpaceClass ||
         cls == icSigAbstractClass ||
         cls == icSigNamedColorClass ||
         cls == icSigColorEncodingClass;
}

bool IsKnownColorSpace(uint32_t sig)
{
  return sig == icSigNoColorData ||
         sig == icSigNamedData ||
         sig == icSigXYZData ||
         sig == icSigLabData ||
         icGetSpaceSamples((icColorSpaceSignature)sig) > 0;
}

bool IsNamedColorDataSpace(uint32_t major, uint32_t space)
{
  // ICC.2:2023 Tables 14 and 15, section 8.10. Device coordinates
  // are optional. 'nmcl' identifies the class, not the data space.
  if (major == 5) {
    if (space == icSigNoColorData || space == icSigLmsData || space == icSig1colorData)
      return true;
    if (icGetColorSpaceType(space) == icSigNChannelData)
      return icNumColorSpaceChannels(space) != 0;

    // Check the signature here. CIccProfile validates the spectral range.
    CIccInfo info;
    if (info.IsValidSpectralSpace((icColorSpaceSignature)space))
      return icNumColorSpaceChannels(space) != 0;
  }
  else if (major != 2 && major != 4)
    return false;

  // ICC.1:2004-10 Table 15 and 10.14: 'nmcl' is the profile class.
  // The header describes the device coordinates, when present, in ncl2.
  static const uint32_t spaces[] = {
    icSigXYZData, icSigLabData, icSigLuvData, icSigYCbCrData, icSigYxyData,
    icSigRgbData, icSigGrayData, icSigHsvData, icSigHlsData, icSigCmykData, icSigCmyData,
    icSig2colorData, icSig3colorData, icSig4colorData, icSig5colorData, icSig6colorData,
    icSig7colorData, icSig8colorData, icSig9colorData, icSig10colorData, icSig11colorData,
    icSig12colorData, icSig13colorData, icSig14colorData, icSig15colorData
  };
  for (uint32_t sig : spaces) {
    if (space == sig)
      return true;
  }
  return false;
}

bool HasPcsSignature(const RawProfile &raw)
{
  if (!raw.hasHeader)
    return false;
  if (raw.profileClass == icSigLinkClass || raw.pcs == icSigLabData || raw.pcs == icSigXYZData)
    return true;

  // ICC.2:2023 7.2.9 Table 16 permits zero with a spectral PCS (7.2.21).
  // Check the signature here. CIccProfile verifies the wavelength ranges.
  if (raw.data[8] != 5 || raw.pcs != icSigNoColorData)
    return false;
  const auto spectral = (icColorSpaceSignature)ReadU32BE(raw.data.data() + 100);
  CIccInfo info;
  return info.IsValidSpectralSpace(spectral) && icNumColorSpaceChannels(spectral) != 0;
}

HeaderCheck ValidateHeaderContent(const RawProfile &raw, bool illumD50, bool hasSvcn)
{
  HeaderCheck check;
  check.verdict = PawgVerdict::Ok;

  if (!raw.hasHeader) {
    check.verdict = PawgVerdict::Fail;
    check.detail = raw.readError.empty() ? "missing 128-byte ICC header" : raw.readError;
    return check;
  }

  std::vector<std::string> failures;
  std::vector<std::string> warnings;

  auto addFailure = [&](const char *msg) {
    failures.push_back(msg);
  };
  auto addWarning = [&](const char *msg) {
    warnings.push_back(msg);
  };

  if (raw.declaredSize != raw.data.size()) {
    addFailure("declared profile size does not match file length");
  }
  if (std::memcmp(raw.data.data() + 36, "acsp", 4) != 0) {
    addFailure("missing acsp profile signature");
  }

  const unsigned char major = raw.data[8];
  if (!(major == 2 || major == 4 || major == 5)) {
    addWarning("profile major version is not one of v2, v4, or v5");
  }
  if (raw.data[10] != 0 || raw.data[11] != 0) {
    // ICC.2 section 7.2.6 assigns these bytes to the profile sub-class.
    if (major != 5)
      addWarning("reserved version bytes 10-11 are non-zero");
    else if (!ReadU32BE(raw.data.data() + 120))
      addWarning("non-zero sub-class version without a profile sub-class");
  }
  if (!IsKnownProfileClass(raw.profileClass)) {
    addFailure("unknown profile/device class signature");
  }
  if (!IsKnownColorSpace(raw.colorSpace)) {
    addFailure("unknown data colour-space signature");
  }
  if (!HasPcsSignature(raw)) {
    addFailure("invalid PCS signature for the profile version and class");
  }
  if (raw.profileClass == icSigNamedColorClass && !IsNamedColorDataSpace(major, raw.colorSpace)) {
    addWarning(major == 2 || major == 4 ? "NamedColor profile has an invalid ICC.1 data colour space"
                                        : "NamedColor profile has an invalid data colour space for its version");
  }
  if (raw.profileClass != icSigNamedColorClass &&
      raw.colorSpace == icSigNamedData) {
    addWarning("named colour data space appears outside a NamedColor profile");
  }

  uint32_t renderingIntent = ReadU32BE(raw.data.data() + 64);
  if (renderingIntent > 3) {
    addWarning("rendering intent is outside the ICC.1 range 0-3");
  }
  // A readable svcn does not verify the header XYZ against its illuminant
  // and observer as required by ICC.2:2023 section 7.2.18.
  const bool illuminantUnverified = major == 5 && !illumD50 && hasSvcn;
  if (!illumD50 && !hasSvcn) {
    addWarning(major == 5 ? "non-D50 PCS illuminant without verified spectral viewing conditions (svcn)"
                          : "PCS illuminant is not D50");
  }
  if (!IsZeroOrPrintable(raw.cmm) ||
      !IsZeroOrPrintable(raw.manufacturer) ||
      !IsZeroOrPrintable(raw.creator)) {
    addWarning("CMM/manufacturer/creator signature is not zero or printable");
  }

  if (!failures.empty()) {
    check.verdict = PawgVerdict::Fail;
  }
  else if (!warnings.empty()) {
    check.verdict = PawgVerdict::Warn;
  }
  else if (illuminantUnverified) {
    check.verdict = PawgVerdict::Gap;
  }

  std::ostringstream detail;
  if (check.verdict == PawgVerdict::Ok) {
    detail << (major == 5 ? "header fields checked against ICC.2:2023 section 7.2"
                          : "header fields conform to ICC.1-2022-05 section 7.2");
  }
  else {
    for (size_t i = 0; i < failures.size(); ++i) {
      if (i) {
        detail << "; ";
      }
      detail << failures[i];
    }
    if (!warnings.empty()) {
      if (!failures.empty()) {
        detail << "; ";
      }
      detail << "warnings: ";
      for (size_t i = 0; i < warnings.size(); ++i) {
        if (i) {
          detail << ", ";
        }
        detail << warnings[i];
      }
    }
  }
  if (illuminantUnverified) {
    if (!failures.empty() || !warnings.empty())
      detail << "; ";
    detail << "readable svcn present; header XYZ consistency with its illuminant and observer "
              "is not verified (ICC.2:2023 section 7.2.18)";
  }
  check.detail = detail.str();
  return check;
}

PawgVerdict TagsVersionVerdict(CIccProfile *pIcc, std::string &detail)
{
  if (!pIcc) {
    detail = "profile did not load";
    return PawgVerdict::NotRun;
  }

  const uint32_t version = pIcc->m_Header.version;
  std::vector<std::string> issues;

  if (version >= icVersionNumberV4 &&
      HasAnyTag(pIcc, {
        icSigCrdInfoTag, icSigDataTag, icSigDateTimeTag,
        icSigDeviceSettingsTag, icSigPs2CRD0Tag, icSigPs2CRD1Tag,
        icSigPs2CRD2Tag, icSigPs2CRD3Tag, icSigPs2CSATag,
        icSigPs2RenderingIntentTag, icSigScreeningDescTag,
        icSigScreeningTag, icSigUcrBgTag
      })) {
    issues.push_back("profile contains tags removed for v4+ profiles");
  }

  if (version < 0x05000000 &&
      HasAnyTag(pIcc, {
        // DToB3Tag and BToD3Tag are not here: ICC.1:2022 defines them (9.2.27
        // and 9.2.12).  AToB3Tag and BToA3Tag are ICC.2's.
        icSigAToB3Tag, icSigBToA3Tag,
        icSigBRDFMToB0Tag, icSigBRDFMToB1Tag, icSigBRDFMToB2Tag,
        icSigBRDFMToB3Tag, icSigBRDFAToB0Tag, icSigBRDFAToB1Tag,
        icSigBRDFAToB2Tag, icSigBRDFAToB3Tag
      })) {
    issues.push_back("iccMAX/v5-only transform tags appear in a v2/v4 profile");
  }

  if (issues.empty()) {
    detail = "tag signatures are compatible with profile version";
    return PawgVerdict::Ok;
  }

  std::ostringstream oss;
  for (size_t i = 0; i < issues.size(); ++i) {
    if (i) {
      oss << "; ";
    }
    oss << issues[i];
  }
  detail = oss.str();
  return PawgVerdict::Warn;
}

PawgVerdict TextTagEncodingVerdict(CIccProfile *pIcc, std::string &detail)
{
  if (!pIcc) {
    detail = "profile did not load";
    return PawgVerdict::NotRun;
  }

  const bool isV4OrNewer = pIcc->m_Header.version >= icVersionNumberV4;
  std::vector<std::string> issues;
  int checked = 0;

  auto checkTag = [&](icTagSignature tagSig, icTagTypeSignature v2Type,
                      icTagTypeSignature v4Type, const char *name) {
    CIccTag *tag = pIcc->FindTag(tagSig);
    if (!tag) {
      return;
    }
    ++checked;
    const icTagTypeSignature actual = tag->GetType();
    const icTagTypeSignature expected = isV4OrNewer ? v4Type : v2Type;
    if (actual != expected) {
      std::ostringstream oss;
      oss << name << " uses " << SigString(actual)
          << ", expected " << SigString(expected)
          << (isV4OrNewer ? " for v4+" : " for v2");
      issues.push_back(oss.str());
    }
  };

  checkTag(icSigProfileDescriptionTag, icSigTextDescriptionType,
           icSigMultiLocalizedUnicodeType, "desc");
  checkTag(icSigCopyrightTag, icSigTextType,
           icSigMultiLocalizedUnicodeType, "cprt");

  if (issues.empty()) {
    detail = checked > 0 ? "desc/cprt text encodings match profile version"
                         : "desc/cprt tags not present; required-tag checks cover absence";
    return PawgVerdict::Ok;
  }

  std::ostringstream oss;
  for (size_t i = 0; i < issues.size(); ++i) {
    if (i) {
      oss << "; ";
    }
    oss << issues[i];
  }
  detail = oss.str();
  return PawgVerdict::Warn;
}

PawgVerdict MediaWhitePointVerdict(CIccProfile *pIcc, std::string &detail)
{
  if (!pIcc) {
    detail = "profile did not load";
    return PawgVerdict::NotRun;
  }

  CIccTag *tag = pIcc->FindTag(icSigMediaWhitePointTag);
  if (!tag) {
    // ICC.1 and ICC.2 section 8.2 exempt DeviceLink. ICC.2 also makes
    // wtpt conditional on the profile class and the colorimetric PCS field.
    const icHeader &header = pIcc->m_Header;
    const bool optional = header.deviceClass == icSigLinkClass ||
      (header.version >= icVersionNumberV5 &&
       (header.deviceClass == icSigColorEncodingClass ||
        header.deviceClass == icSigMultiplexIdentificationClass ||
        header.deviceClass == icSigMultiplexLinkClass ||
        header.pcs == icSigNoColorData));
    if (optional && !HasTag(pIcc, icSigMediaWhitePointTag)) {
      detail = "mediaWhitePointTag is not required for this profile";
      return PawgVerdict::NotApplicable;
    }
    detail = "mediaWhitePointTag is not present";
    return PawgVerdict::Warn;
  }
  if (tag->GetType() != icSigXYZType) {
    detail = "mediaWhitePointTag uses " + SigString(tag->GetType()) + ", expected XYZType";
    return PawgVerdict::Fail;
  }

  CIccTagXYZ *xyzTag = dynamic_cast<CIccTagXYZ*>(tag);
  if (!xyzTag || xyzTag->GetSize() != 1) {
    detail = "mediaWhitePointTag must contain exactly one XYZ value";
    return PawgVerdict::Fail;
  }

  icXYZNumber *xyz = xyzTag->GetXYZ(0);
  if (!xyz) {
    detail = "mediaWhitePointTag XYZ payload is unavailable";
    return PawgVerdict::Fail;
  }

  const double x = icFtoD(xyz->X);
  const double y = icFtoD(xyz->Y);
  const double z = icFtoD(xyz->Z);
  std::ostringstream oss;
  oss << "wtpt XYZ=(" << x << ", " << y << ", " << z << ")";

  if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z) ||
      x < 0.0 || y <= 0.0 || z < 0.0) {
    detail = oss.str() + " is not a valid positive XYZ white point";
    return PawgVerdict::Fail;
  }

  const bool isV4Display = pIcc->m_Header.version >= icVersionNumberV4 &&
                           pIcc->m_Header.deviceClass == icSigDisplayClass;
  if (isV4Display) {
    const bool d50 = std::fabs(x - 0.9642) <= 0.0005 &&
                     std::fabs(y - 1.0000) <= 0.0005 &&
                     std::fabs(z - 0.8249) <= 0.0005;
    detail = d50 ? oss.str() + " is D50 for v4 display profile"
                 : oss.str() + " is not D50 for v4 display profile";
    return d50 ? PawgVerdict::Ok : PawgVerdict::Warn;
  }

  detail = oss.str() + " is a valid XYZ white point for profile class";
  return PawgVerdict::Ok;
}

const char *VerdictText(PawgVerdict verdict)
{
  switch (verdict) {
    case PawgVerdict::Ok:
      return "OK";
    case PawgVerdict::Warn:
      return "WARN";
    case PawgVerdict::Fail:
      return "FAIL";
    case PawgVerdict::NotApplicable:
      return "N/A";
    case PawgVerdict::Gap:
      return "GAP";
    case PawgVerdict::NotRun:
      return "--";
  }
  return "??";
}

void AddItem(std::vector<PawgItem> &items, const char *id, const char *title,
             PawgVerdict verdict, const std::string &detail)
{
  items.push_back(PawgItem{id, title, verdict, detail, false, {}});
}

bool QualityMetricNotApplicable(const std::string &reason)
{
  return reason.find("requires bounded device channels and Lab/XYZ PCS") != std::string::npos ||
         reason.find("sample grid exceeds quality metric budget") != std::string::npos ||
         reason.find("requires Lab or XYZ PCS") != std::string::npos ||
         reason.find("Invalid profile") != std::string::npos ||
         reason.find("Invalid profile transform") != std::string::npos ||
         reason.find("Only classic lut8/lut16 quality metrics are currently supported") != std::string::npos ||
         reason.find("No supported round-trip transform pair present") != std::string::npos ||
         reason.find("No supported forward transform tag present") != std::string::npos ||
         reason.find("No supported forward transform for smoothness analysis") != std::string::npos;
}

PawgVerdict QualityRoundTrip(CIccProfile *pIcc, std::string &detail,
                             iccquality::RoundTripMetrics *outMetrics = nullptr)
{
  if (!pIcc) {
    detail = "profile did not load";
    return PawgVerdict::NotRun;
  }

  iccquality::RoundTripMetrics metrics;
  std::string reason;
  if (!iccquality::measure_round_trip(pIcc, metrics, reason)) {
    detail = reason.empty() ? "no supported round-trip transform pair present" : reason;
    return QualityMetricNotApplicable(detail) ? PawgVerdict::NotApplicable : PawgVerdict::Gap;
  }
  if (outMetrics) {
    *outMetrics = metrics;
  }

  char buf[256];
  std::snprintf(buf, sizeof(buf),
                "model=%s samples=%d first(avg=%.4f max=%.4f) second(avg=%.4f max=%.4f); warn(avg>%.1f or max>%.1f), fail(avg>%.1f or max>%.1f)",
                metrics.model.c_str(), metrics.samples,
                metrics.avgFirstDe00, metrics.maxFirstDe00,
                metrics.avgSecondDe00, metrics.maxSecondDe00,
                kRoundTripWarnAvg, kRoundTripWarnMax,
                kRoundTripFailAvg, kRoundTripFailMax);
  detail = buf;
  double maxAvg = std::max(metrics.avgFirstDe00, metrics.avgSecondDe00);
  double maxDelta = std::max(metrics.maxFirstDe00, metrics.maxSecondDe00);
  if (maxAvg > kRoundTripFailAvg || maxDelta > kRoundTripFailMax) {
    return PawgVerdict::Fail;
  }
  if (maxAvg > kRoundTripWarnAvg || maxDelta > kRoundTripWarnMax) {
    return PawgVerdict::Warn;
  }
  return PawgVerdict::Ok;
}

PawgVerdict QualityCurveInvertibility(CIccProfile *pIcc, std::string &detail)
{
  if (!pIcc) {
    detail = "profile did not load";
    return PawgVerdict::NotRun;
  }

  const auto metrics = iccquality::measure_curve_invertibility(pIcc);
  if (metrics.curves.empty()) {
    detail = "N/A: No supported curves found";
    return PawgVerdict::NotApplicable;
  }

  // Monotonicity / dead-curve defects are flagged for every curve, but the
  // round-trip inverse-error threshold applies to tone curves only: LUT A/B/M
  // shaper curves are not required to be individually invertible (e.g. a B2A
  // output curve's dark-end clamping plateau), so thresholding their inverse
  // error spuriously WARNed correct CMYK output profiles (#1458).  The error is
  // also in normalized 0-1 curve-input units, not CIEDE2000.
  int problemCount = 0;
  int toneCount = 0;
  int shaperCount = 0;
  double toneMaxErr = 0.0;
  for (const auto &curve : metrics.curves) {
    if (curve.isToneCurve) {
      ++toneCount;
      toneMaxErr = std::max(toneMaxErr, curve.maxError);
    } else {
      ++shaperCount;
    }
    if (!curve.monotonic || curve.flat) {
      ++problemCount;
    }
  }

  std::ostringstream oss;
  oss << metrics.curves.size() << " curve(s) checked (" << toneCount << " tone, "
      << shaperCount << " shaper)";
  if (toneCount > 0) {
    oss << ", max tone-curve inverse error=" << toneMaxErr << " (normalized curve units)";
  } else {
    oss << ", no tone curves to invert; shaper curves checked for monotonicity/flatness only";
  }
  oss << "; warn(non-monotonic, flat, or tone-curve inverse error>" << kCurveWarnMaxError << ")";
  detail = oss.str();
  return (problemCount == 0 && toneMaxErr <= kCurveWarnMaxError) ? PawgVerdict::Ok
                                                                 : PawgVerdict::Warn;
}

PawgVerdict QualitySmoothness(CIccProfile *pIcc, std::string &detail)
{
  if (!pIcc) {
    detail = "profile did not load";
    return PawgVerdict::NotRun;
  }

  iccquality::SmoothnessMetrics metrics;
  std::string reason;
  if (!iccquality::measure_transform_smoothness(pIcc, metrics, reason)) {
    detail = reason.empty() ? "No supported forward transform for smoothness analysis" : reason;
    return QualityMetricNotApplicable(detail) ? PawgVerdict::NotApplicable : PawgVerdict::Gap;
  }

  char buf[256];
  std::snprintf(buf, sizeof(buf),
                "model=%s samples=%d avgStep=%.4f maxStep=%.4f maxCurvature=%.4f discontinuities=%d; warn(discontinuities>0, maxStep>%.1f, or curvature>%.1f)",
                metrics.model.c_str(), metrics.samples,
                metrics.avgStepDe00, metrics.maxStepDe00,
                metrics.maxCurvatureDe00, metrics.discontinuities,
                kSmoothWarnMaxStep, kSmoothWarnCurvature);
  detail = buf;
  return (metrics.discontinuities == 0 &&
          metrics.maxStepDe00 <= kSmoothWarnMaxStep &&
          metrics.maxCurvatureDe00 <= kSmoothWarnCurvature) ? PawgVerdict::Ok
                                                            : PawgVerdict::Warn;
}

PawgVerdict QualityCharacterization(CIccProfile *pIcc, std::string &detail)
{
  if (!pIcc) {
    detail = "profile did not load";
    return PawgVerdict::NotRun;
  }

  iccquality::CharacterizationMetrics metrics;
  std::string reason;
  if (!iccquality::evaluate_characterization(pIcc, metrics, reason)) {
    if (reason.find("No characterization data") != std::string::npos) {
      detail = "N/A: " + reason;
      return PawgVerdict::NotApplicable;
    }
    detail = reason.empty() ? "Characterization data could not be evaluated" : reason;
    return PawgVerdict::Gap;
  }

  char buf[256];
  std::snprintf(buf, sizeof(buf),
                "fields=%d rows=%d usableRows=%d avgDeltaE00=%.4f maxDeltaE00=%.4f; warn(avg>%.1f or max>%.1f), fail(avg>%.1f or max>%.1f)",
                metrics.fieldCount, metrics.rowCount, metrics.rowsUsed,
                metrics.avgDe00, metrics.maxDe00,
                kCharacterizationWarnAvg, kCharacterizationWarnMax,
                kCharacterizationFailAvg, kCharacterizationFailMax);
  detail = buf;
  if (metrics.viaDToBx)
    detail += "; forward transform taken from the DToBx tags (no AToBx, matrix/TRC or grayTRC present)";
  if (metrics.avgDe00 > kCharacterizationFailAvg ||
      metrics.maxDe00 > kCharacterizationFailMax) {
    return PawgVerdict::Fail;
  }
  if (metrics.avgDe00 > kCharacterizationWarnAvg ||
      metrics.maxDe00 > kCharacterizationWarnMax) {
    return PawgVerdict::Warn;
  }
  return PawgVerdict::Ok;
}

std::vector<PawgItem> EvaluatePawg(const RawProfile &raw, CIccProfile *pIcc,
                                   icValidateStatus validationStatus,
                                   const std::string &validationReport)
{
  std::vector<PawgItem> items;
  const uint64_t fileSize = raw.data.size();
  const PrivateTagStatus privateStatus = AssessPrivateTags(raw);
  const bool isV5 = raw.hasHeader && raw.data[8] == 5;
  const bool illumD50 = IsD50HeaderIlluminant(raw);
  const bool hasSvcn = isV5 && !illumD50 && pIcc && pIcc->getPccViewingConditions();
  const HeaderCheck headerCheck = ValidateHeaderContent(raw, illumD50, hasSvcn);

  bool tagTableBoundsOk = raw.hasTagTable;
  bool tagAlignmentOk = raw.hasTagTable;
  bool tagLayoutOk = raw.hasTagTable;
  bool eofOk = raw.hasTagTable && raw.declaredSize == fileSize;
  const bool requiresFinalPadding = raw.version >= icVersionNumberV4;
  bool missingFinalPadding = false;
  std::string tagDetail = raw.hasTagTable ? "tag table parsed" : raw.readError;

  if (raw.hasTagTable) {
    uint64_t expected = 132ULL + raw.tags.size() * 12ULL;
    std::vector<RawTag> regions = SortedUniqueTagRegions(raw);
    uint64_t lastEnd = expected;
    uint64_t lastDataEnd = expected;
    uint64_t badPadding = fileSize;
    for (size_t i = 0; i < regions.size(); ++i) {
      const RawTag &tag = regions[i];
      if (!TagInBounds(tag, fileSize)) {
        tagTableBoundsOk = false;
        tagLayoutOk = false;
      }
      // Tag sizes exclude padding. S9 and C14 assess the padded end separately.
      const uint64_t end = (uint64_t)tag.offset + tag.size;
      const uint64_t roundEnd = Round4(end);
      if (tag.offset % 4 || (requiresFinalPadding && roundEnd > fileSize))
        tagAlignmentOk = false;
      if (tag.offset != lastEnd)
        tagLayoutOk = false;
      // S6 covers the encoding of the padding. Its value is undefined in v2.
      if (raw.version >= icVersionNumberV4 && badPadding == fileSize) {
        const uint64_t next = i + 1 < regions.size() ? regions[i + 1].offset : fileSize;
        const uint64_t limit = std::min<uint64_t>({roundEnd, next, raw.declaredSize, fileSize});
        for (uint64_t pos = end; pos < limit; ++pos) {
          if (raw.data[(size_t)pos]) {
            badPadding = pos;
            break;
          }
        }
      }
      lastEnd = std::max(lastEnd, roundEnd);
      lastDataEnd = std::max(lastDataEnd, end);
    }
    // ICC.1:2001-04 6.2.2-3 requires aligned starts, not a padded final EOF.
    // V4 and later require the final four-byte boundary (ICC.1:2022 7.1.2).
    missingFinalPadding = requiresFinalPadding && eofOk && tagTableBoundsOk && lastEnd > fileSize;
    eofOk = eofOk && (requiresFinalPadding ? lastEnd == fileSize :
                     lastDataEnd <= fileSize && fileSize <= lastEnd);
    if (!tagTableBoundsOk || !tagLayoutOk)
      tagDetail = "tag bounds, overlap, or gap issue detected";
    else if (badPadding != fileSize) {
      tagLayoutOk = false;
      tagDetail = "non-zero tag padding at offset " + std::to_string(badPadding);
    }
    else
      tagDetail = "tag offsets, lengths, overlaps and gaps checked";
  }

  std::string channelDetail = tagDetail;
  AddItem(items, "S1",
          "Do channel counts in tags match the data colour space?",
          ChannelCountVerdict(pIcc, channelDetail),
          channelDetail);

  bool headerOk = raw.hasHeader && raw.declaredSize == fileSize &&
                  std::memcmp(raw.data.data() + 36, "acsp", 4) == 0;
  AddItem(items, "S2",
          "Is header 128 bytes and correctly encoded?",
          headerOk ? PawgVerdict::Ok : PawgVerdict::Fail,
          headerOk ? "header magic and declared size are consistent" : raw.readError);

  CIccInfo info;
  bool cmmOk = raw.hasHeader &&
               (raw.cmm == 0 || !StartsWith(info.GetCmmSigName((icCmmSignature)raw.cmm), "Unknown"));
  bool platformOk = raw.hasHeader &&
                    (raw.platform == 0 || !StartsWith(info.GetPlatformSigName((icPlatformSignature)raw.platform), "Unknown"));
  bool manufacturerOk = raw.hasHeader && IsRegisteredManufacturerOrZero(raw.manufacturer);
  bool creatorOk = raw.hasHeader && IsRegisteredManufacturerOrZero(raw.creator);
  bool sigsOk = cmmOk && platformOk && manufacturerOk && creatorOk;
  AddItem(items, "S3",
          "Do Platform, Creator, Manufacturer and CMM fields correspond to registered signatures or are zero?",
          sigsOk ? PawgVerdict::Ok : PawgVerdict::Warn,
          HeaderSignatureDetail(raw, cmmOk, platformOk, manufacturerOk, creatorOk));

  std::string illuminantDetail = illumD50 ? "PCS illuminant is D50" : "PCS illuminant is not D50";
  if (isV5 && !illumD50)
    illuminantDetail += hasSvcn ? " (svcn present)" : " (svcn missing or unreadable)";
  AddItem(items, "S4",
          "Does illuminant correspond to D50?",
          illumD50 ? PawgVerdict::Ok : PawgVerdict::Warn,
          illuminantDetail);

  const bool pcsOk = HasPcsSignature(raw);
  AddItem(items, "S5",
          "Is the PCS signature valid for the profile version and class?",
          pcsOk ? PawgVerdict::Ok : PawgVerdict::Fail,
          pcsOk ? "PCS/profile-class rule satisfied" : "invalid PCS signature for the profile version and class");

  AddItem(items, "S6",
          "Are tags correctly aligned - offset and length correspond to tag table, no overlapping tags or gaps between tags - and correctly encoded?",
          (tagTableBoundsOk && tagLayoutOk) ? PawgVerdict::Ok : PawgVerdict::Fail,
          tagDetail);

  AddItem(items, "S7",
          "Is the tag table correctly encoded?",
          tagTableBoundsOk ? PawgVerdict::Ok : PawgVerdict::Warn,
          tagTableBoundsOk ? "tag count and tag records fit in file" :
          raw.hasTagTable ? "invalid tag offset or length" : raw.readError);

  std::string malwareDetail;
  bool malware = raw.opened && ScanMalwareRange(raw, 128, raw.data.size(), malwareDetail);
  AddItem(items, "S8",
          "Is the profile free of known malware signatures?",
          malware ? PawgVerdict::Fail : PawgVerdict::Ok,
          malware ? malwareDetail : "no executable/archive/script signatures found in bounded scan");

  AddItem(items, "S9",
          "Does EOF follow last tag (including four-byte boundary), with no additional bytes before or after?",
          eofOk ? PawgVerdict::Ok : PawgVerdict::Fail,
          eofOk ? (requiresFinalPadding ? "last padded tag end matches EOF" :
                   "v2 EOF follows the final tag data with optional padding") :
          missingFinalPadding ? "tag data fits, but EOF precedes the four-byte boundary" :
          "declared size or last tag end does not match EOF");

  std::string calculatorDetail;
  PawgVerdict calculatorVerdict = CalculatorCostVerdict(pIcc, raw, calculatorDetail);
  AddItem(items, "S10",
          "[iccMAX profiles only] Are excessive calculator elements avoided (if possible provide an estimate of computation cost)",
          calculatorVerdict,
          calculatorDetail);

  AddItem(items, "S11",
          "Are private tags absent?",
          privateStatus.total == 0 ? PawgVerdict::Ok : PawgVerdict::Warn,
          privateStatus.detail);

  std::string privateMalwareDetail;
  bool privateMalware = ScanPrivateTagsForMalware(raw, privateMalwareDetail);
  AddItem(items, "S12",
          "If present, are private tags free of malware?",
          privateMalware ? PawgVerdict::Fail : PawgVerdict::Ok,
          privateMalwareDetail);

  std::string nopDetail;
  bool nops = ScanPrivateTagsForNops(raw, nopDetail);
  AddItem(items, "S13",
          "If present, are private tags free of exploitable non-operation (NOP) instructions?",
          nops ? PawgVerdict::Fail : PawgVerdict::Ok,
          nopDetail);

  // S14 measures the DEFLATE compression surface (zut8/zxml/compressed data),
  // the gap #1774 flagged and #1775 asked to close: the report keyed off tag
  // signatures and never noticed a tag's *type* was compressed.  The measurement
  // is build-independent (compression On/Off, not gzip); a compressed tag on a
  // no-zlib build resolves to a Gap because its content cannot be decoded here.
  std::string compressionDetail;
  PawgVerdict compressionVerdict = CompressionPathVerdict(raw, pIcc, compressionDetail);
  AddItem(items, "S14",
          "Are DEFLATE-compressed tags (zut8/zxml/compressed data) measured, and is their content assessable in this build?",
          compressionVerdict,
          compressionDetail);

  std::string tagValueDetail;
  PawgVerdict tagValueVerdict;
  if (validationStatus == icValidateCriticalError) {
    tagValueVerdict = PawgVerdict::Fail;
    tagValueDetail = "IccProfLib critical validation: " + FirstCriticalReportLine(validationReport);
  }
  else {
    tagValueVerdict = TagValueEncodingVerdict(pIcc, tagValueDetail);
    if (tagValueVerdict == PawgVerdict::Ok || tagValueVerdict == PawgVerdict::Warn)
      WholeProfileFinding(pIcc, tagValueVerdict, tagValueVerdict, tagValueDetail);
  }
  AddItem(items, "C1",
          "Are tag types correctly encoded (signature, structure, data types, ranges, encoded values)?",
          tagValueVerdict,
          tagValueDetail);

  std::string textEncodingDetail;
  PawgVerdict textEncodingVerdict = TextTagEncodingVerdict(pIcc, textEncodingDetail);
  AddItem(items, "C2",
          "Are cprt and desc tags encoded as Unicode or text according to specification version?",
          textEncodingVerdict,
          textEncodingDetail);

  std::string tagTypeDetail;
  PawgVerdict tagTypeVerdict = TagTypeAllowedVerdict(pIcc, tagTypeDetail);
  AddItem(items, "C3",
          "Do tags only use tag types allowed for the tag?",
          tagTypeVerdict,
          tagTypeDetail);

  std::string requiredDetail;
  bool requiredOk = HasRequiredTags(pIcc, requiredDetail);
  AddItem(items, "C4",
          "Are all required tags for profile class present?",
          !pIcc ? PawgVerdict::NotRun : (requiredOk ? PawgVerdict::Ok : PawgVerdict::Warn),
          requiredDetail);

  bool extraTags = false;
  std::ostringstream extraTagDetail;
  if (pIcc) {
    const RuleTable *rule = GetRuleTable(*pIcc);
    for (TagEntryList::iterator it = pIcc->m_Tags.begin(); it != pIcc->m_Tags.end(); ++it) {
      icTagSignature ruleSig = it->TagInfo.sig;
      if (ruleSig == NamedColorTagFor(pIcc))
        ruleSig = icSigNamedColor2Tag;
      // ICC.1 headroomAdaptiveGainCurveTag amendment, section 1.1.
      if (ruleSig == icSigHeadroomAdaptiveGainCurveTag &&
          pIcc->m_Header.colorSpace == icSigRgbData &&
          (pIcc->m_Header.deviceClass == icSigInputClass ||
           pIcc->m_Header.deviceClass == icSigDisplayClass ||
           pIcc->m_Header.deviceClass == icSigColorSpaceClass))
        continue;
      if (IsSpecTag(it->TagInfo.sig) && !IsAllowedForClass(rule, pIcc->m_Header, ruleSig)) {
        if (extraTags) {
          extraTagDetail << ", ";
        }
        extraTagDetail << SigString(it->TagInfo.sig);
        extraTags = true;
      }
    }
  }
  AddItem(items, "C5",
          "Is the profile free of additional tags not required for profile class (other than allowed optional tags); if present are they flagged as private tags?",
          !pIcc ? PawgVerdict::NotRun : (extraTags ? PawgVerdict::Warn : PawgVerdict::Ok),
          !pIcc ? "profile did not load" :
                  (extraTags ? "standard tags outside the local class rule table: " + extraTagDetail.str()
                             : "all standard extra tags are allowed optional tags or private-tag checks cover them"));

  AddItem(items, "C6",
          "If present, do private tags have a registered signature?",
          privateStatus.registered == privateStatus.total ? PawgVerdict::Ok : PawgVerdict::Warn,
          privateStatus.detail);

  AddItem(items, "C7",
          "If present, is documentation for private tags available through the tag registry?",
          privateStatus.undocumented == 0 ? PawgVerdict::Ok : PawgVerdict::Warn,
          privateStatus.detail);

  AddItem(items, "C8",
          "Are any undocumented private tags identified?",
          privateStatus.undocumented == 0 ? PawgVerdict::Ok : PawgVerdict::Warn,
          privateStatus.detail);

  bool classSpaceOk = pIcc != nullptr;
  if (pIcc) {
    icProfileClassSignature cls = (icProfileClassSignature)pIcc->m_Header.deviceClass;
    icColorSpaceSignature cs = (icColorSpaceSignature)pIcc->m_Header.colorSpace;
    if (cls == icSigNamedColorClass) {
      classSpaceOk = IsNamedColorDataSpace(pIcc->m_Header.version >> 24, cs);
    }
    else if (cls == icSigLinkClass) {
      classSpaceOk = cs != icSigNoColorData;
    }
    else {
      classSpaceOk = cs != icSigNoColorData && cs != icSigNamedData;
    }
  }
  AddItem(items, "C9",
          "Is the profile class consistent with the data colour space?",
          classSpaceOk ? PawgVerdict::Ok : PawgVerdict::Warn,
          classSpaceOk ? "profile class/data colour-space pairing is locally consistent"
                       : "profile class/data colour-space pairing needs review");

  AddItem(items, "C10",
          "Does the header content conform with the specification?",
          headerCheck.verdict,
          headerCheck.detail);

  std::string tagsVersionDetail;
  PawgVerdict tagsVersionVerdict = TagsVersionVerdict(pIcc, tagsVersionDetail);
  AddItem(items, "C11",
          "Do the tags present correspond to the profile version?",
          tagsVersionVerdict,
          tagsVersionDetail);

  std::string wtptDetail;
  PawgVerdict wtptVerdict = MediaWhitePointVerdict(pIcc, wtptDetail);
  AddItem(items, "C12",
          "Is the white point correctly encoded (D50 for v4 display; or valid value for other profile classes)?",
          wtptVerdict,
          wtptDetail);

  // ICC.2 Table 12 assigns bytes 100-123 to spectral, MCS and sub-class fields.
  const size_t reservedStart = isV5 ? 124 : 100;
  bool reservedZero = raw.hasHeader;
  if (reservedZero) {
    for (size_t i = reservedStart; i < 128; ++i) {
      if (raw.data[i] != 0) {
        reservedZero = false;
        break;
      }
    }
  }
  AddItem(items, "C13",
          "Are reserved bytes zero?",
          reservedZero ? PawgVerdict::Ok : PawgVerdict::Warn,
          reservedZero ? (isV5 ? "header reserved bytes 124-127 are zero" : "header reserved bytes 100-127 are zero")
                       : "one or more header reserved bytes are non-zero");

  AddItem(items, "C14",
          "Do tags start and end on four-byte boundaries?",
          tagAlignmentOk ? PawgVerdict::Ok : PawgVerdict::Fail,
          tagAlignmentOk ? (requiresFinalPadding ?
                           "tag data starts are four-byte aligned and padded ends stay within file" :
                           "v2 tag data starts are four-byte aligned; final padding is optional")
                         : "a tag offset is misaligned or a padded end exceeds EOF");

  std::string q1Detail;
  iccquality::RoundTripMetrics q1Metrics;
  PawgVerdict q1 = QualityRoundTrip(pIcc, q1Detail, &q1Metrics);
  AddItem(items, "Q1",
          "First and second round trip average and maximum differences in CIEDE2000",
          q1,
          q1Detail);
  if (q1Metrics.measured) {
    items.back().hasRoundTripMetrics = true;
    items.back().roundTripMetrics = q1Metrics;
  }

  std::string q2Detail;
  PawgVerdict q2 = QualityCurveInvertibility(pIcc, q2Detail);
  AddItem(items, "Q2",
          // The curve round-trip error is in normalized 0-1 curve-input units,
          // not CIEDE2000 (it compares an input value to its Find(Apply(x))), so
          // the item is labelled accordingly rather than "in CIEDE2000" (#1458).
          "Curve round trip differences in normalized curve units (i.e. can be inverted)",
          q2,
          q2Detail);

  std::string q3Detail;
  PawgVerdict q3 = QualitySmoothness(pIcc, q3Detail);
  AddItem(items, "Q3",
          "Smoothness metric values of overall transform",
          q3,
          q3Detail);

  std::string q4Detail;
  PawgVerdict q4 = QualityCharacterization(pIcc, q4Detail);
  AddItem(items, "Q4",
          "Round trip average and maximum differences of profile output in CIEDE2000 (if characterization data is present)",
          q4,
          q4Detail);

  // With no input bytes, S2 carries the I/O error. Keep the checklist
  // complete without attributing the default header fields to the file.
  if (!raw.opened && !pIcc) {
    for (auto &item : items) {
      if (std::strcmp(item.id, "S2") != 0) {
        item.verdict = PawgVerdict::NotRun;
        item.detail = "profile unavailable";
      }
    }
  }

  return items;
}

int CountVerdict(const std::vector<PawgItem> &items, PawgVerdict verdict)
{
  int count = 0;
  for (const PawgItem &item : items) {
    if (item.verdict == verdict) {
      ++count;
    }
  }
  return count;
}

const char *SectionName(char prefix)
{
  switch (prefix) {
    case 'S':
      return "security";
    case 'C':
      return "conformance";
    case 'Q':
      return "quality";
    default:
      return "unknown";
  }
}


void PrintJsonReport(const char *szFilename, const RawProfile &raw,
                     CIccProfile *pIcc, const std::vector<PawgItem> &items)
{
  printf("{\n");
  printf("  \"tool\": \"iccPawgReport\",\n");
  printf("  \"iccpProfileLibVersion\": \"" ICCPROFLIBVER "\",\n");
  printf("  \"profile\": \"%s\",\n",
         icJsonEscape(szFilename ? szFilename : "(null)").c_str());
  printf("  \"sizeBytes\": %zu,\n", raw.data.size());
  printf("  \"load\": \"%s\",\n",
         pIcc ? "parsed by IccProfLib" : "raw checks only; IccProfLib parse failed");
  printf("  \"references\": [\n");
  printf("    \"%s\",\n", kPawgUrl);
  printf("    \"%s\",\n", kIccTagRegistryUrl);
  printf("    \"%s\",\n", kPrivateTagDocsUrl);
  printf("    \"%s section 7.2 and section 8 class tag tables\"\n",
         raw.hasHeader && raw.data[8] >= 5 ? "ICC.2:2023" : "ICC.1-2022-05");
  printf("  ],\n");
  printf("  \"summary\": {\n");
  printf("    \"total\": %zu,\n", items.size());
  printf("    \"pass\": %d,\n", CountVerdict(items, PawgVerdict::Ok));
  printf("    \"warn\": %d,\n", CountVerdict(items, PawgVerdict::Warn));
  printf("    \"fail\": %d,\n", CountVerdict(items, PawgVerdict::Fail));
  printf("    \"notApplicable\": %d,\n", CountVerdict(items, PawgVerdict::NotApplicable));
  printf("    \"gap\": %d,\n", CountVerdict(items, PawgVerdict::Gap));
  printf("    \"notRun\": %d\n", CountVerdict(items, PawgVerdict::NotRun));
  printf("  },\n");
  printf("  \"items\": [\n");
  for (size_t i = 0; i < items.size(); ++i) {
    const PawgItem &item = items[i];
    printf("    {\"id\":\"%s\",\"section\":\"%s\",\"verdict\":\"%s\",\"title\":\"%s\",\"detail\":\"%s\"",
           item.id,
           SectionName(item.id[0]),
           VerdictText(item.verdict),
           icJsonEscape(item.title).c_str(),
           icJsonEscape(item.detail).c_str());
    if (item.hasRoundTripMetrics) {
      const iccquality::RoundTripMetrics &metrics = item.roundTripMetrics;
      printf(",\"metrics\":{\"model\":\"%s\",\"samples\":%d,"
             "\"first\":{\"average\":%.17g,\"maximum\":%.17g},"
             "\"second\":{\"average\":%.17g,\"maximum\":%.17g}}",
             icJsonEscape(metrics.model).c_str(),
             metrics.samples,
             metrics.avgFirstDe00,
             metrics.maxFirstDe00,
             metrics.avgSecondDe00,
             metrics.maxSecondDe00);
    }
    else {
      printf(",\"metrics\":null");
    }
    printf("}%s\n", i + 1 == items.size() ? "" : ",");
  }
  printf("  ]\n");
  printf("}\n");
}

void PrintSection(const std::vector<PawgItem> &items, const char *section,
                  char prefix)
{
  printf("\n[ %s ]\n\n", section);
  for (const PawgItem &item : items) {
    if (item.id[0] != prefix) {
      continue;
    }
    printf("  [%-4s] %-3s %s\n", VerdictText(item.verdict), item.id, item.title);
    if (!item.detail.empty()) {
      printf("         %s\n", item.detail.c_str());
    }
  }
}

bool HasFail(const std::vector<PawgItem> &items)
{
  for (const PawgItem &item : items) {
    if (item.verdict == PawgVerdict::Fail) {
      return true;
    }
  }
  return false;
}

#if defined(ICCDEV_ENABLE_QA_FLAGS)
const char *ValidationStatusName(icValidateStatus status)
{
  switch (status) {
  case icValidateOK:
    return "ok";
  case icValidateWarning:
    return "warning";
  case icValidateNonCompliant:
    return "non_compliant";
  case icValidateCriticalError:
    return "critical_error";
  default:
    return "unknown";
  }
}
#endif

} // namespace

#if defined(ICCDEV_ENABLE_QA_FLAGS)
int DumpPawgQaEvidence(const char *szFilename)
{
  std::string report;
  icValidateStatus status = icValidateOK;
  CIccProfile *profile = ValidateIccProfile(szFilename, report, status);
  const bool loaded = profile != nullptr;

  printf("{");
  printf("\"schema\":\"iccdev-qa-evidence/v1\",");
  printf("\"tool\":\"iccPawgReport\",");
  printf("\"profile\":\"%s\",", icJsonEscape(szFilename ? szFilename : "").c_str());
  printf("\"validationStatus\":\"%s\",", ValidationStatusName(status));
  printf("\"loaded\":%s,", loaded ? "true" : "false");
  if (loaded) {
    printf("\"qaFlags\":[\"ICCDEV_FLAG_LOAD\",\"ICCDEV_FLAG_VALIDATE\"]");
  }
  else {
    printf("\"qaFlags\":[]");
  }
  printf("}\n");

  delete profile;
  return loaded ? 0 : 1;
}
#endif

int DumpPawgReport(const char *szFilename, bool bJson)
{
  // The raw byte read is deliberately unconditional and comes first: it does not
  // depend on IccProfLib parsing the file at all, so a profile the library refuses
  // still receives the full raw-byte security assessment below, with the
  // parsed-profile items reported as NOT RUN. That graceful degradation is what
  // makes a strict-only load acceptable -- and is why the --read fallback that
  // used to sit further down was never needed (#1977).
  RawProfile raw;
  LoadRawProfile(szFilename, raw);

  // Preserve the library verdict even when parsing fails. Raw checks still run,
  // but a critical validation result is an unusable profile and therefore makes
  // C1 fail instead of allowing the report to succeed with only NOT RUN items.
  std::string sReport;
  icValidateStatus nStatus = icValidateOK;
  CIccProfile *pIcc = ValidateIccProfile(szFilename, sReport, nStatus);

  std::vector<PawgItem> items = EvaluatePawg(raw, pIcc, nStatus, sReport);

  if (bJson) {
    PrintJsonReport(szFilename, raw, pIcc, items);
    delete pIcc;
    return HasFail(items) ? 1 : 0;
  }

  printf("\n==============================================================================\n");
  printf("ICC PROFILE ASSESSMENT REPORT (PAWG)\n");
  printf("==============================================================================\n\n");
  printf("Reference:  ICC Profile Assessment Working Group\n");
  printf("            Goals for profile assessment\n");
  printf("URL:        %s\n", kPawgUrl);
  printf("Tool:       iccPawgReport (IccProfLib " ICCPROFLIBVER ")\n");
  // #2414: the report header echoes the operand, so a path carrying terminal
  // control sequences reached the console verbatim (#2406).
  //
  // The JSON writer above used NOT to be equivalent cover: icJsonEscape()
  // escaped ESC as \u001b but appended well-formed UTF-8 unchanged, so U+202E
  // RIGHT-TO-LEFT OVERRIDE and the C1 controls still reached a terminal that
  // cats the --json output.  That was filed as #2454 rather than fixed here,
  // because widening a shared helper changes every JSON consumer's input.
  //
  // #2454 has since landed: icJsonEscape() (Tools/CmdLine/IccCmdLineUtil.h) now
  // escapes by codepoint using the same icDecodeUtf8() this text path reaches
  // through icSanitizeConsoleText(), so both sinks carry one whitelist and the
  // JSON output is pure ASCII.  The two paths agree; neither is a gap.
  printf("Profile:    %s\n",
         szFilename ? icSanitizeConsoleText(szFilename).c_str() : "(null)");
  printf("Size:       %zu bytes\n", raw.data.size());
  printf("Load:       %s\n", pIcc ? "parsed by IccProfLib" : "raw checks only; IccProfLib parse failed");
  printf("\n");

  PrintSection(items, "SECURITY", 'S');
  PrintSection(items, "CONFORMANCE", 'C');
  PrintSection(items, "QUALITY", 'Q');

  printf("\n[ ASSESSMENT SUMMARY ]\n\n");
  printf("  Total checklist items:  %zu\n", items.size());
  printf("  PASS:                   %d\n", CountVerdict(items, PawgVerdict::Ok));
  printf("  WARN:                   %d\n", CountVerdict(items, PawgVerdict::Warn));
  printf("  FAIL:                   %d\n", CountVerdict(items, PawgVerdict::Fail));
  printf("  N/A:                    %d\n", CountVerdict(items, PawgVerdict::NotApplicable));
  printf("  GAP:                    %d\n", CountVerdict(items, PawgVerdict::Gap));
  printf("  NOT RUN:                %d\n", CountVerdict(items, PawgVerdict::NotRun));
  printf("\n");
  printf("  Overall:                %s\n",
         HasFail(items) ? "FAIL - one or more PAWG checks failed"
                        : "REPORT - no PAWG failures; review WARN/GAP/NOT RUN items");
  printf("\n");

  delete pIcc;

  return HasFail(items) ? 1 : 0;
}

// --- Assessment-only entry points (issue #1775) ----------------------------
// These run the PAWG evaluation "up to the point of Output, not for Output" so
// the overnight CI fuzzing harness can drive the report from an in-memory
// profile image with no filesystem round-trip and no report emission.

// The kPawg* codes the header exposes (so callers need not see the PawgVerdict
// enum type) must stay in lockstep with PawgVerdict's order.
static_assert((int)PawgVerdict::Ok == kPawgOk, "kPawgOk out of sync with PawgVerdict");
static_assert((int)PawgVerdict::Warn == kPawgWarn, "kPawgWarn out of sync with PawgVerdict");
static_assert((int)PawgVerdict::Fail == kPawgFail, "kPawgFail out of sync with PawgVerdict");
static_assert((int)PawgVerdict::NotApplicable == kPawgNotApplicable, "kPawgNotApplicable out of sync");
static_assert((int)PawgVerdict::Gap == kPawgGap, "kPawgGap out of sync with PawgVerdict");
static_assert((int)PawgVerdict::NotRun == kPawgNotRun, "kPawgNotRun out of sync with PawgVerdict");

int AssessPawgFromMemory(const unsigned char *data, size_t size)
{
  RawProfile raw;
  LoadRawProfileFromMemory(data, size, raw);

  // Parse a full CIccProfile from the same buffer when possible so the parsed-
  // profile checks (C1/C3, quality) also exercise; the buffer must outlive pIcc
  // and it does -- `data` is owned by the caller for the whole call.
  std::string sReport;
  icValidateStatus nStatus = icValidateOK;
  CIccProfile *pIcc = (data && size <= 0xFFFFFFFFull)
      ? ValidateIccProfile((const icUInt8Number *)data, (icUInt32Number)size, sReport, nStatus)
      : nullptr;

  std::vector<PawgItem> items = EvaluatePawg(raw, pIcc, nStatus, sReport);
  const bool fail = HasFail(items);
  delete pIcc;
  return fail ? 1 : 0;
}

int PawgCompressionVerdict(const unsigned char *data, size_t size, std::string *outDetail)
{
  // Focused entry: runs ONLY the S14 compression measurement.  Detection is
  // raw-bytes based, so this needs no parsed profile -- cheap and fuzz-robust.
  RawProfile raw;
  LoadRawProfileFromMemory(data, size, raw);
  std::string detail;
  const PawgVerdict v = CompressionPathVerdict(raw, nullptr, detail);
  if (outDetail)
    *outDetail = detail;
  return (int)v;
}
