/*
    File:       iccDumpProfile.cpp

    Contains:   Console app to parse and display profile contents

    Version:    V2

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
// -Validation improvements by Peter Wyatt 2021
// -V5 Reporting & Improvements by Maintainers 08-APR-2026
//
//////////////////////////////////////////////////////////////////////

#include <cstdio>
#include <cstring>
#include <climits>
#include <cstdlib>
#include <cerrno>
#include <string>
#include <vector>
#include <map>
#include <unordered_map>
#include <sys/stat.h>
#include <algorithm>
#include "IccProfile.h"
#include "IccTag.h"
#include "IccUtil.h"
#include "IccProfLibVer.h"
#include "IccCmdLineUtil.h"
#include "IccFileUtil.h"

// #define MEMORY_LEAK_CHECK to enable C RTL memory leak checking (slow!)
#define MEMORY_LEAK_CHECK

#if defined(_WIN32) || defined(WIN32)
#include <crtdbg.h>
#elif defined(__GLIBC__)
#include <mcheck.h>
#endif

// Diagnostic mode global -- set by --diag flag
static bool g_bDiagMode = false;

// Diagnostic logging macros
#define DIAG(...) do { if (g_bDiagMode) { fprintf(stderr, "[DIAG] "); fprintf(stderr, __VA_ARGS__); fprintf(stderr, "\n"); } } while(0)

#if defined(ICCDEV_ENABLE_QA_FLAGS)
static const char *kQaEvidenceSchema = "iccdev-qa-evidence/v1";
static const char *kQaPayloadMarker = "ICCDEV_QA_TARGET_FLAG_41414141";
static const char *kQaNoncePrefix = "ICCDEV_QA_NONCE_";
static const unsigned char kQaControlledBytes[] = {
  0x41, 0x41, 0x41, 0x41, 0x41, 0x41, 0x41, 0x41,
  0x41, 0x41, 0x41, 0x41, 0x41, 0x41, 0x41, 0x41
};

static const char *ValidationStatusName(icValidateStatus nStatus)
{
  switch (nStatus) {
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

static bool FindQaPayloadTag(const char *profilePath, CIccProfile *pIcc,
                             icUInt32Number &offset, icUInt32Number &size,
                             bool &bHasControlledBytes, std::string &nonce)
{
  bHasControlledBytes = false;
  nonce.clear();
  if (!profilePath || !pIcc)
    return false;

  const icTagSignature qaSig = (icTagSignature)icGetSigVal("qaFL");
  bool found = false;
  TagEntryList::iterator it;

  for (it = pIcc->m_Tags.begin(); it != pIcc->m_Tags.end(); ++it) {
    if (it->TagInfo.sig == qaSig) {
      offset = it->TagInfo.offset;
      size = it->TagInfo.size;
      found = true;
      break;
    }
  }

  if (!found || size == 0 || size > 65536)
    return false;

  FILE *fp = fopen(profilePath, "rb");
  if (!fp)
    return false;

  bool markerFound = false;
  bool offsetFitsLong = true;
#if LONG_MAX < 4294967295LL
    offsetFitsLong = offset <= (icUInt32Number)LONG_MAX;
#endif
  if (offsetFitsLong && fseek(fp, (long)offset, SEEK_SET) == 0) {
    std::vector<char> payload((size_t)size + 1, 0);
    size_t nRead = fread(payload.data(), 1, (size_t)size, fp);
    if (nRead == (size_t)size) {
      const char *markerEnd = kQaPayloadMarker + strlen(kQaPayloadMarker);
      markerFound = std::search(payload.begin(), payload.begin() + nRead,
                                kQaPayloadMarker, markerEnd) != payload.begin() + nRead;
      bHasControlledBytes =
        std::search(payload.begin(), payload.begin() + nRead,
                    kQaControlledBytes,
                    kQaControlledBytes + sizeof(kQaControlledBytes)) != payload.begin() + nRead;

      std::string payloadText(payload.data(), nRead);
      size_t noncePos = payloadText.find(kQaNoncePrefix);
      if (noncePos != std::string::npos) {
        size_t nonceEnd = noncePos;
        while (nonceEnd < payloadText.size()) {
          unsigned char ch = (unsigned char)payloadText[nonceEnd];
          if (!((ch >= 'A' && ch <= 'Z') ||
                (ch >= '0' && ch <= '9') ||
                ch == '_')) {
            break;
          }
          nonceEnd++;
        }
        nonce = payloadText.substr(noncePos, nonceEnd - noncePos);
      }
    }
  }

  fclose(fp);
  return markerFound;
}

static void EmitQaValidationTagTable(CIccProfile *pIcc, bool bDumpValidation)
{
  printf("\"validationTags\":[");
  if (pIcc && bDumpValidation) {
    bool wroteTag = false;
    const size_t bufSize = 64;
    char buf[bufSize];
    TagEntryList::iterator it;

    for (it = pIcc->m_Tags.begin(); it != pIcc->m_Tags.end(); ++it) {
      printf("%s{\"signature\":\"%s\",\"offset\":%u,\"size\":%u}",
             wroteTag ? "," : "",
             icJsonEscape(icGetSig(buf, bufSize, it->TagInfo.sig)).c_str(),
             (unsigned int)it->TagInfo.offset,
             (unsigned int)it->TagInfo.size);
      wroteTag = true;
    }
  }
  printf("],");
}

static int EmitQaEvidenceJson(const char *profilePath, CIccProfile *pIcc,
                              icValidateStatus nStatus, bool bDumpValidation,
                              bool bUseRead, int verbosity)
{
  CIccInfo Fmt;
  bool bHasPayload = false;
  bool bHasControlledBytes = false;
  std::string qaNonce;
  icUInt32Number payloadOffset = 0;
  icUInt32Number payloadSize = 0;

  if (pIcc)
    bHasPayload = FindQaPayloadTag(profilePath, pIcc, payloadOffset, payloadSize,
                                   bHasControlledBytes, qaNonce);

  printf("{");
  printf("\"schema\":\"%s\",", kQaEvidenceSchema);
  printf("\"tool\":\"iccDumpProfile\",");
  printf("\"profile\":\"%s\",", icJsonEscape(profilePath).c_str());
  // -v does not load through either of these: it routes through
  // ValidateIccProfile() and ignores bUseRead entirely, so reporting
  // "OpenIccProfile" there named a function the run never called.
  printf("\"loadMode\":\"%s\",",
         bDumpValidation ? "ValidateIccProfile" :
         (bUseRead ? "ReadIccProfile" : "OpenIccProfile"));
  printf("\"validationRequested\":%s,", bDumpValidation ? "true" : "false");
  printf("\"validationStatus\":\"%s\",", ValidationStatusName(nStatus));
  printf("\"verbosity\":%d,", verbosity);
  printf("\"loaded\":%s,", pIcc ? "true" : "false");

  if (pIcc) {
    icHeader *pHdr = &pIcc->m_Header;
    printf("\"profileSize\":%u,", (unsigned int)pHdr->size);
    if (Fmt.IsProfileIDCalculated(&pHdr->profileID))
      printf("\"profileId\":\"%s\",", icJsonEscape(Fmt.GetProfileID(&pHdr->profileID)).c_str());
    else
      printf("\"profileId\":null,");
    printf("\"tagCount\":%u,", (unsigned int)pIcc->m_Tags.size());
  }
  else {
    printf("\"profileSize\":null,\"profileId\":null,\"tagCount\":0,");
  }

  EmitQaValidationTagTable(pIcc, bDumpValidation);

  printf("\"qaFlags\":[");
  bool wroteFlag = false;
  if (pIcc) {
    printf("\"ICCDEV_FLAG_LOAD\"");
    wroteFlag = true;
  }
  if (pIcc && bDumpValidation) {
    printf("%s\"ICCDEV_FLAG_VALIDATE\"", wroteFlag ? "," : "");
    wroteFlag = true;
  }
  if (bHasPayload) {
    printf("%s\"ICCDEV_FLAG_TAG_PAYLOAD\"", wroteFlag ? "," : "");
    wroteFlag = true;
  }
  if (bHasPayload && bHasControlledBytes) {
    printf("%s\"ICCDEV_FLAG_CONTROLLED_PATTERN\"", wroteFlag ? "," : "");
  }
  printf("]");

  if (bHasPayload) {
    printf(",\"qaPayload\":{\"tag\":\"qaFL\",\"offset\":%u,\"size\":%u,\"marker\":\"%s\",",
           (unsigned int)payloadOffset, (unsigned int)payloadSize, kQaPayloadMarker);
    printf("\"controlledPattern\":\"%s\"", bHasControlledBytes ? "0x41414141" : "");
    if (!qaNonce.empty())
      printf(",\"nonce\":\"%s\"", icJsonEscape(qaNonce.c_str()).c_str());
    printf("}");
  }

  printf("}\n");
  return pIcc && (!bDumpValidation || nStatus < icValidateNonCompliant) ? 0 : 1;
}
#endif

static const char* GetLateBindingNote(icElemTypeSignature sig)
{
  switch (sig) {
    case icSigEmissionMatrixElemType:
    case icSigInvEmissionMatrixElemType:
    case icSigEmissionObserverElemType:
    case icSigReflectanceObserverElemType:
      return " [LATE-BINDING SPECTRAL]";
    default:
      return "";
  }
}

static bool WriteStringToStdout(const std::string &contents)
{
  if (contents.empty())
    return true;

  // remove escape sequences and malicious commands
  std::string cleanedContents = icSanitizeTagText( contents );
  
  if (fwrite(cleanedContents.c_str(), 1, cleanedContents.length(), stdout) != cleanedContents.length()) {
    fprintf(stderr, "Unable to write report to stdout\n");
    return false;
  }

  return true;
}

// Entries of the tag table may share one tag. Each is written in full, as its own tag
// would be, until that has repeated this much text. From there on a repeat only names
// the entry that the tag was first written for (#3396).
static const size_t kMaxRepeatedText = 1024 * 1024;

struct DumpedTags
{
  std::map<const CIccTag*, icTagSignature> first;
  size_t nRepeated = 0;
};

// adds MPE element type detail for v5 profiles
bool DumpTagCore(CIccProfile *pIcc, CIccTag *pTag, icTagSignature sig, int nVerboseness,
                 DumpedTags *pDumped = NULL)
{
  const size_t bufSize = 64;
  char buf[bufSize];
  CIccInfo Fmt;

  std::string contents;

  if (pTag) {
    printf("\nContents of %s tag (%s)\n", Fmt.GetTagSigName(sig), icGetSig(buf, bufSize, sig));
    printf("Type: ");
    if (pTag->IsArrayType()) {
      printf("Array of ");
    }
    printf("%s (%s)\n", Fmt.GetTagTypeSigName(pTag->GetType()), icGetSig(buf, bufSize, pTag->GetType()));

    DIAG("Tag '%s' type=0x%08X loaded successfully", icGetSig(buf, bufSize, sig), pTag->GetType());

    bool bRepeat = false;
    size_t nText = 0;
    if (pDumped) {
      const auto added = pDumped->first.emplace(pTag, sig);
      bRepeat = !added.second;
      if (bRepeat && pDumped->nRepeated >= kMaxRepeatedText) {
        const icTagSignature sigFirst = added.first->second;
        printf("Same as %s tag (%s)\n", Fmt.GetTagSigName(sigFirst), icGetSig(buf, bufSize, sigFirst));
        return true;
      }
    }

    // Get multiProcessElementType tags then show element chain
    if (pTag->GetType() == icSigMultiProcessElementType) {
      CIccTagMultiProcessElement *pMpe = static_cast<CIccTagMultiProcessElement*>(pTag);
      icUInt32Number nElements = pMpe->NumElements();
      printf("\n  === MPE Element Chain: %u elements, %u->%u channels ===\n",
             (unsigned int) nElements, pMpe->NumInputChannels(), pMpe->NumOutputChannels());

      for (icUInt32Number j = 0; j < nElements; j++) {
        CIccMultiProcessElement *pElem = pMpe->GetElement(j);
        if (pElem) {
          icElemTypeSignature elemSig = pElem->GetType();
          const int nLine = printf("  [%u] %s (%s) %u->%u%s\n",
                 (unsigned int) (j + 1),
                 Fmt.GetElementTypeSigName(elemSig),
                 icGetSig(buf, bufSize, elemSig),
                 pElem->NumInputChannels(),
                 pElem->NumOutputChannels(),
                 GetLateBindingNote(elemSig));
          if (nLine > 0)
            nText += nLine;
        }
      }
      printf("  ===\n");
    }

    std::string validateReport;
    if (pTag->Validate("", validateReport, pIcc) >= icValidateCriticalError)
      contents = validateReport;
    else
      pTag->Describe(contents, nVerboseness);
    if (!WriteStringToStdout(contents))
      return false;
    if (bRepeat)
      pDumped->nRepeated += nText + contents.size();
  }
  else {
    printf("Tag (%s) not found in profile\n", icGetSig(buf, bufSize, sig));
    DIAG("Tag '%s' -- FindTag returned NULL (LoadTag failure or tag not present)", icGetSig(buf, bufSize, sig));
  }

  return true;
}

// This does a search of all tags, slow
bool DumpTagSig(CIccProfile *pIcc, icTagSignature sig, int nVerboseness)
{
  CIccTag *pTag = pIcc->FindTag(sig);
  return DumpTagCore(pIcc, pTag, sig, nVerboseness);
}

// This directly accesses the tag data, does not need to search
bool DumpTagEntry(CIccProfile *pIcc, IccTagEntry &entry, int nVerboseness, DumpedTags &dumped)
{
  CIccTag *pTag = pIcc->FindTag(entry);
  return DumpTagCore(pIcc, pTag, entry.TagInfo.sig, nVerboseness, &dumped);
}

// Takes a whole nonzero integer as the verbosity, clamped to 1-100. Anything
// else, such as a profile called "123.icc", leaves the verbosity alone, so the
// documented default of 100 applies (#2248).
static bool ParseVerbosity(const char *szArg, int &verbosity)
{
  char *endptr = nullptr;
  errno = 0;
  const long value = strtol(szArg, &endptr, 10);
  if (value == 0 || errno == ERANGE || *endptr != '\0')
    return false;

  verbosity = (int)std::max(1L, std::min(value, 100L));
  return true;
}

void printUsage(void)
{
#if defined(ICCDEV_ENABLE_QA_FLAGS)
    printf("Usage: iccDumpProfile {-v} {int} {--diag} {--read} {--qa-flags} {--evidence-json} profile {tagId to dump/\"ALL\"}\n");
#else
    // The default build rejects both flags, so the synopsis must not offer them.
    printf("Usage: iccDumpProfile {-v} {int} {--diag} {--read} profile {tagId to dump/\"ALL\"}\n");
#endif
    printf("\nThe -v option causes profile validation to be performed. It may stand anywhere.\n"
           "Validation exits 0 for valid profiles or warnings only, 1 for noncompliance.\n"
           "Critical validation errors return -1 in text mode.\n"
           "If the output cannot be written, the exit code is -3.\n"
           "The optional integer parameter specifies verboseness of output (1-100, default=100).\n"
           "  -h, --help  Print this text and exit 0\n"
           "  --diag   Enable diagnostic mode (size checks, load tracing to stderr)\n"
           "  --read   Use ReadIccProfile (eager load) instead of OpenIccProfile (lazy)\n");
#if defined(ICCDEV_ENABLE_QA_FLAGS)
    printf("  --qa-flags      Enable QA target flag detection for supported evidence modes\n"
           "  --evidence-json Emit schema-versioned QA evidence JSON and suppress normal text output\n");
#else
    printf("  --qa-flags and --evidence-json require ICCDEV_ENABLE_QA_FLAGS=ON at build time\n");
#endif
    printf("iccDumpProfile built with IccProfLib version " ICCPROFLIBVER "\n\n");
}



// v5 profile summary: spectral, BRDF, MCS tags
void DumpV5Summary(CIccProfile *pIcc)
{
  icHeader *pHdr = &pIcc->m_Header;
  if (pHdr->version < icVersionNumberV5)
    return;

  CIccInfo Fmt;

  printf("\nVersion 5 / iccMAX Profile Summary\n");
  printf("----------------------------------\n");

  // Spectral tags
  static const icTagSignature spectralTags[] = {
    icSigSpectralViewingConditionsTag,
    icSigSpectralDataInfoTag,
    icSigSpectralWhitePointTag,
    icSigCustomToStandardPccTag,
    icSigStandardToCustomPccTag,
  };
  static const char *spectralNames[] = {
    "Spectral Viewing Conditions (svcn)",
    "Spectral Data Info (sdin)",
    "Spectral White Point (swpt)",
    "Custom-to-Standard PCC (c2sp)",
    "Standard-to-Custom PCC (s2cp)",
  };

  printf("\n  Spectral Tags:\n");
  for (int i = 0; i < 5; i++) {
    CIccTag *pTag = pIcc->FindTag(spectralTags[i]);
    printf("    %-38s %s\n", spectralNames[i], pTag ? "PRESENT" : "---");
  }

  // BRDF tags
  static const icTagSignature brdfTags[] = {
    icSigBRDFAToB0Tag, icSigBRDFAToB1Tag, icSigBRDFAToB2Tag, icSigBRDFAToB3Tag,
    icSigBRDFDToB0Tag, icSigBRDFDToB1Tag, icSigBRDFDToB2Tag, icSigBRDFDToB3Tag,
    icSigBRDFMToB0Tag, icSigBRDFMToB1Tag, icSigBRDFMToB2Tag, icSigBRDFMToB3Tag,
    icSigBRDFMToS0Tag, icSigBRDFMToS1Tag, icSigBRDFMToS2Tag, icSigBRDFMToS3Tag,
  };
  int brdfCount = 0;
  for (int i = 0; i < 16; i++) {
    if (pIcc->FindTag(brdfTags[i]))
      brdfCount++;
  }
  printf("\n  BRDF Tags:                  %d of 16 present\n", brdfCount);

  // Gamut boundary
  CIccTag *gbd0 = pIcc->FindTag(icSigGamutBoundaryDescription0Tag);
  CIccTag *gbd1 = pIcc->FindTag(icSigGamutBoundaryDescription1Tag);
  printf("  Gamut Boundary Desc:        gbd0=%s gbd1=%s\n",
         gbd0 ? "PRESENT" : "---", gbd1 ? "PRESENT" : "---");

  // MCS
  if (pHdr->mcs) {
    printf("  MCS Color Space:            %s\n", Fmt.GetColorSpaceSigName((icColorSpaceSignature)pHdr->mcs));
  }

  // Count MPE tags
  int mpeCount = 0;
  int lateBindCount = 0;
  TagEntryList::iterator it;
  pIcc->FindAllTags();  // FindTag() searches the whole table for each tag it loads
  for (it = pIcc->m_Tags.begin(); it != pIcc->m_Tags.end(); ++it) {
    CIccTag *pTag = pIcc->FindTag(*it);
    if (pTag && pTag->GetType() == icSigMultiProcessElementType) {
      CIccTagMultiProcessElement *pMpe = static_cast<CIccTagMultiProcessElement*>(pTag);
      mpeCount++;
      for (icUInt32Number j = 0; j < pMpe->NumElements(); j++) {
        CIccMultiProcessElement *pElem = pMpe->GetElement(j);
        if (pElem) {
          icElemTypeSignature eSig = pElem->GetType();
          if (eSig == icSigEmissionMatrixElemType ||
              eSig == icSigInvEmissionMatrixElemType ||
              eSig == icSigEmissionObserverElemType ||
              eSig == icSigReflectanceObserverElemType) {
            lateBindCount++;
          }
        }
      }
    }
  }
  printf("\n  MPE Tags:                   %d (multiProcessElementType)\n", mpeCount);
  printf("  Late-Binding Elements:      %d (spectral observer/emission)\n", lateBindCount);
  if (lateBindCount > 0) {
    printf("    NOTE: Late-binding elements require Profile Connection Conditions (PCC)\n");
    printf("          with spectralViewingConditionsTag (svcn) for proper rendering.\n");
  }

  // report the existance of an embedded profile, but don't dive into it
  CIccTag* pEmbedded = pIcc->FindTag(icSigEmbeddedV5ProfileTag);
  if (pEmbedded) {
    printf("  Sub-Profile: Embedded\n");
    // see code in iccTiffDump for recursively descending embedded profiles
  }

  printf("\n");
}

static int DumpProfile(int argc, char* argv[])
{
#if defined(MEMORY_LEAK_CHECK) && defined(_DEBUG)
#if defined(WIN32) || defined(_WIN32)
#if 0
  // Suppress windows dialogs for assertions and errors - send to stderr instead during batch CLI processing
  _CrtSetReportMode(_CRT_ERROR, _CRTDBG_MODE_FILE);
  _CrtSetReportFile(_CRT_ERROR, _CRTDBG_FILE_STDERR);
  _CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_FILE);
  _CrtSetReportFile(_CRT_ASSERT, _CRTDBG_FILE_STDERR);
#endif
  int tmp = _CrtSetDbgFlag(_CRTDBG_REPORT_FLAG);
  tmp = tmp | _CRTDBG_LEAK_CHECK_DF | _CRTDBG_ALLOC_MEM_DF; // | _CRTDBG_CHECK_ALWAYS_DF;
  _CrtSetDbgFlag(tmp);
  //_CrtSetBreakAlloc(1163);
#elif defined(__GLIBC__)
  mcheck(NULL);
#endif // WIN32
#endif // MEMORY_LEAK_CHECK && _DEBUG

  int nArg = 1;
  int verbosity = 100; // default is maximum verbosity (old behaviour)

  if (argc <= 1) {
    printUsage();
    return 0;
  }

  CIccProfile *pIcc;
  std::string sReport;
  icValidateStatus nStatus = icValidateOK;
  bool bDumpValidation = false;
  bool bUseRead = false;
#if defined(ICCDEV_ENABLE_QA_FLAGS)
  bool bEvidenceJson = false;
  bool bQaFlags = false;
#endif

  // The tool only reads, so a help flag is a help request wherever it stands.
  int k;
  for (k = 1; k < argc; k++) {
    if (!stricmp(argv[k], "-h") || !stricmp(argv[k], "--help")) {
      printUsage();
      return 0;
    }
  }

  // Consume position-independent flags from anywhere in argv.
  k = 1;
  while (k < argc) {
    bool bConsumedFlag = false;
    if (strcmp(argv[k], "--diag") == 0) {
      g_bDiagMode = true;
      bConsumedFlag = true;
    }
    else if (strcmp(argv[k], "--read") == 0) {
      bUseRead = true;
      bConsumedFlag = true;
    }
#if defined(ICCDEV_ENABLE_QA_FLAGS)
    else if (strcmp(argv[k], "--qa-flags") == 0) {
      bQaFlags = true;
      bConsumedFlag = true;
    }
    else if (strcmp(argv[k], "--evidence-json") == 0) {
      bEvidenceJson = true;
      bQaFlags = true;
      bConsumedFlag = true;
    }
#else
    else if (strcmp(argv[k], "--qa-flags") == 0 || strcmp(argv[k], "--evidence-json") == 0) {
      fprintf(stderr, "QA target flags require ICCDEV_ENABLE_QA_FLAGS=ON at build time\n");
      return 1;
    }
#endif

    if (bConsumedFlag) {
      for (int m = k; m < argc - 1; m++)
        argv[m] = argv[m + 1];
      argc--;
    }
    else {
      k++;
    }
  }

#if defined(ICCDEV_ENABLE_QA_FLAGS)
  // --evidence-json is the only evidence mode iccDumpProfile has, so it turns
  // --qa-flags on by itself.  Rejecting --qa-flags on its own is what stops the
  // flag from being decorative: it used to be parsed, consumed and then thrown
  // away with a (void) cast, so `--qa-flags profile.icc` silently produced an
  // ordinary text dump and exit 0.  iccPawgReport rejects the same combination.
  if (bQaFlags && !bEvidenceJson) {
    fprintf(stderr, "--qa-flags requires --evidence-json for iccDumpProfile\n");
    return 1;
  }
#endif

  if (argc <= 1) {
    printUsage();
    return 0;
  }

  // -v is taken wherever it stands, with the integer that may follow it (#3055).
  // Only the first argument may spell it with a suffix, as it always could.
  bool bVerbositySet = false;
  int nFirstV = 0;
  k = 1;
  while (k < argc) {
    const bool bSuffixed = k == 1 && !bDumpValidation && argv[k][0] == '-' && (argv[k][1] == 'v' || argv[k][1] == 'V');
    if (stricmp(argv[k], "-v") && !bSuffixed) {
      k++;
      continue;
    }
    bDumpValidation = true;
    if (!nFirstV)
      nFirstV = k;
    int nUsed = 1;
    if (k + 1 < argc && ParseVerbosity(argv[k + 1], verbosity)) {
      bVerbositySet = true;
      nUsed = 2;
    }
    for (int m = k; m < argc - nUsed; m++)
      argv[m] = argv[m + nUsed];
    argc -= nUsed;
  }

  // An integer may also stand first, before the profile. One that stood before -v
  // is still that integer when -v has its own, and the one after -v applies:
  // "50 profile.icc -v 20". After "-v 20", a 50 is the name of the profile.
  int nLeading = verbosity;
  if (argc > nArg && ParseVerbosity(argv[nArg], nLeading)) {
    if (!bVerbositySet) {
      verbosity = nLeading;
      nArg++;
    }
    else if (nFirstV > nArg && argc > nArg + 1) {
      nArg++;
    }
  }
  if (argc <= nArg) {
    printUsage();
    return -1;
  }

  // "ALL profile" means "profile ALL" (#3055), unless a file is called ALL.
  struct stat stAll;
  if (argc > nArg + 1 && !stricmp(argv[nArg], "ALL") && stat(argv[nArg], &stAll) != 0)
    std::swap(argv[nArg], argv[nArg + 1]);

  if (bDumpValidation) {
    pIcc = ValidateIccProfile(argv[nArg], sReport, nStatus);
    // An open failure can leave nStatus unchanged. Both output modes
    // must report a critical error when validation could not load a profile.
    if (!pIcc)
      nStatus = icValidateCriticalError;
  }
  else {
    pIcc = bUseRead ? ReadIccProfile(argv[nArg]) : OpenIccProfile(argv[nArg]);
  }

  CIccInfo Fmt;
  icHeader *pHdr = pIcc ? &pIcc->m_Header : nullptr;

  // Text and QA JSON must agree on layout violations. Reuse these sorted
  // offsets when printing the tag table, including tags that share data.
  std::vector<icUInt32Number> sortedTagOffsets;
  auto nextTagOffset = [&](icUInt32Number offset) {
    auto next = std::upper_bound(sortedTagOffsets.cbegin(), sortedTagOffsets.cend(), offset);
    return next == sortedTagOffsets.cend() ? pHdr->size : std::min(*next, pHdr->size);
  };

  if (pIcc) {
    sortedTagOffsets.reserve(pIcc->m_Tags.size());
    for (const auto &tag : pIcc->m_Tags)
      sortedTagOffsets.push_back(tag.TagInfo.offset);
    std::sort(sortedTagOffsets.begin(), sortedTagOffsets.end());

    // ValidateIccProfile checks the padding bytes in the original input stream.
    if (bDumpValidation) {
      const size_t strSize = 256;
      char str[strSize];
      icUInt64Number smallest_offset = pHdr->size;

      if (pHdr->version >= icVersionNumberV4 && pHdr->size % 4 != 0) {
        sReport += icMsgValidateNonCompliant;
        sReport += "File size is not a multiple of 4 bytes (last tag needs padding?).\n";
        nStatus = icMaxStatus(nStatus, icValidateNonCompliant);
      }

      for (auto i = pIcc->m_Tags.begin(); i != pIcc->m_Tags.end(); ++i) {
        const icUInt64Number tagEnd = (icUInt64Number)i->TagInfo.offset + i->TagInfo.size;
        const icUInt64Number alignedEnd = (tagEnd + 3) & ~icUInt64Number(3);

        // Is the Tag offset + Tag Size beyond EOF?
        if (tagEnd > pHdr->size) {
          sReport += icMsgValidateNonCompliant;
          snprintf(str, strSize, "Tag %s (offset %u, size %u) ends beyond EOF.\n",
                  Fmt.GetTagSigName(i->TagInfo.sig), (unsigned int) i->TagInfo.offset, (unsigned int) i->TagInfo.size);
          sReport += str;
          nStatus = icMaxStatus(nStatus, icValidateNonCompliant);
        }

        // Is it the first tag data in the file?
        if ((icUInt64Number)i->TagInfo.offset < smallest_offset) {
          smallest_offset = i->TagInfo.offset;
        }

        const icUInt32Number closest = nextTagOffset(i->TagInfo.offset);

        // Check if closest tag after this tag is less than offset+size - in which case it overlaps!
        if (tagEnd > closest && closest < pHdr->size) {
          sReport += icMsgValidateWarning;
          snprintf(str, strSize, "Tag %s (offset %u, size %u) overlaps with following tag data starting at offset %u.\n",
              Fmt.GetTagSigName(i->TagInfo.sig), (unsigned int) i->TagInfo.offset, (unsigned int) i->TagInfo.size, closest);
          sReport += str;
          nStatus = icMaxStatus(nStatus, icValidateWarning);
        }

        // Check for gaps between tag data (accounting for 4-byte alignment)
        if (closest > alignedEnd) {
          const unsigned gapStart = (unsigned)alignedEnd;
          sReport += icMsgValidateWarning;
          snprintf(str, strSize, "Tag %s (size %u) is followed by %u unnecessary additional bytes (from offset %u).\n",
              Fmt.GetTagSigName(i->TagInfo.sig), (unsigned int) i->TagInfo.size, closest - gapStart, gapStart);
          sReport += str;
          nStatus = icMaxStatus(nStatus, icValidateWarning);
        }
      }

      // Clause 7.2.1, bullet (b): "the first set of tagged element data shall immediately follow the tag table"
      // 1st tag offset should be = Header (128) + Tag Count (4) + Tag Table (n*12)
      icUInt64Number expectedFirstOffset = 128 + 4 + (icUInt64Number)sortedTagOffsets.size() * 12;
      if (!sortedTagOffsets.empty() && (smallest_offset > expectedFirstOffset)) {
        sReport += icMsgValidateNonCompliant;
        snprintf(str, strSize, "First tag data is at offset %llu rather than immediately after tag table (offset %llu).\n",
            (unsigned long long)smallest_offset, (unsigned long long)expectedFirstOffset);
        sReport += str;
        nStatus = icMaxStatus(nStatus, icValidateNonCompliant);
      }
    }
  }

#if defined(ICCDEV_ENABLE_QA_FLAGS)
  if (bEvidenceJson) {
    int rc = EmitQaEvidenceJson(argv[nArg], pIcc, nStatus, bDumpValidation, bUseRead, verbosity);
    delete pIcc;
    return rc;
  }
#endif

  // Precondition: nArg is argument of ICC profile filename
  // #2414: the operand is echoed on both the failure and the success path, so a
  // path carrying terminal control sequences reached the console verbatim (#2406).
  // The --evidence-json writer above escapes it with icJsonEscape(); this is the
  // text form's counterpart.
  std::string srcName = icSanitizeConsoleText(argv[nArg]);

  printf("Built with IccProfLib version " ICCPROFLIBVER "\n\n");
  if (!pIcc) {
    printf("Unable to parse '%s' as ICC profile!\n", srcName.c_str());
  }
  else {
    const size_t bufSize = 64;
    char buf[bufSize];

    printf("Profile:            '%s'\n", srcName.c_str());
    if(Fmt.IsProfileIDCalculated(&pHdr->profileID))
      printf("Profile ID:         %s\n", Fmt.GetProfileID(&pHdr->profileID));
    else
      printf("Profile ID:         Profile ID not calculated.\n");
    printf("Size:               %u (0x%x) bytes\n", (unsigned int) pHdr->size, (unsigned int) pHdr->size);

    // Diagnostic: compare header size vs file stat size
    if (g_bDiagMode) {
      struct stat st;
      if (stat(argv[nArg], &st) == 0) {
        if ((icUInt32Number)st.st_size != pHdr->size) {
          fprintf(stderr, "[DIAG] *** SIZE MISMATCH: header says %u, file stat says %lld ***\n",
                  (unsigned int) pHdr->size, (long long)st.st_size);
          if ((icUInt32Number)st.st_size < pHdr->size)
            fprintf(stderr, "[DIAG] File is TRUNCATED (%lld bytes short)\n",
                    (long long)pHdr->size - (long long)st.st_size);
          else
            fprintf(stderr, "[DIAG] File has %lld bytes BEYOND header-declared size\n",
                    (long long)st.st_size - (long long)pHdr->size);
        } else {
          fprintf(stderr, "[DIAG] Header size matches file stat: %u bytes\n", (unsigned int) pHdr->size);
        }
      }
      fprintf(stderr, "[DIAG] Load mode: %s | Validation: %s | Verbosity: %d\n",
              bDumpValidation ? "ValidateIccProfile" :
              (bUseRead ? "ReadIccProfile (eager)" : "OpenIccProfile (lazy)"),
              bDumpValidation ? "ON" : "OFF", verbosity);
    }
    printf("\nHeader\n");
    printf(  "------\n");
    printf("Attributes:         %s\n", Fmt.GetDeviceAttrName(pHdr->attributes));
    printf("Cmm:                %s\n", Fmt.GetCmmSigName((icCmmSignature)(pHdr->cmmId)));
    printf("Creation Date:      %d/%d/%d (M/D/Y)  %02u:%02u:%02u\n",
                               pHdr->date.month, pHdr->date.day, pHdr->date.year,
                               pHdr->date.hours, pHdr->date.minutes, pHdr->date.seconds);
    printf("Creator:            %s\n", icGetSig(buf, bufSize, pHdr->creator));
    printf("Device Manufacturer:%s\n", icGetSig(buf, bufSize, pHdr->manufacturer));
    printf("Data Color Space:   %s\n", Fmt.GetColorSpaceSigName(pHdr->colorSpace));
    printf("Flags:              %s\n", Fmt.GetProfileFlagsName(pHdr->flags));
    printf("PCS Color Space:    %s\n", Fmt.GetColorSpaceSigName(pHdr->pcs));
    printf("Platform:           %s\n", Fmt.GetPlatformSigName(pHdr->platform));
    printf("Rendering Intent:   %s\n", Fmt.GetRenderingIntentName((icRenderingIntent)(pHdr->renderingIntent)));
    printf("Profile Class:      %s\n", Fmt.GetProfileClassSigName(pHdr->deviceClass));
    if (pHdr->deviceSubClass)
      printf("Profile SubClass:   %s\n", icGetSig(buf, bufSize, pHdr->deviceSubClass));
    else
      printf("Profile SubClass:   Not Defined\n");
    printf("Version:            %s\n", Fmt.GetVersionName(pHdr->version));
    if (pHdr->version >= icVersionNumberV5 && pHdr->deviceSubClass) {
      printf("SubClass Version:   %s\n", Fmt.GetSubClassVersionName(pHdr->version));
    }
    printf("Illuminant:         X=%.4lf, Y=%.4lf, Z=%.4lf\n",
                                icFtoD(pHdr->illuminant.X),
                                icFtoD(pHdr->illuminant.Y),
                                icFtoD(pHdr->illuminant.Z));
    printf("Spectral PCS:       %s\n", Fmt.GetSpectralColorSigName(pHdr->spectralPCS));
    if (pHdr->spectralRange.start || pHdr->spectralRange.end || pHdr->spectralRange.steps) {
      printf("Spectral PCS Range: start=%.1fnm, end=%.1fnm, steps=%d\n",
             icF16toF(pHdr->spectralRange.start),
             icF16toF(pHdr->spectralRange.end),
             pHdr->spectralRange.steps);
    }
    else {
      printf("Spectral PCS Range: Not Defined\n");
    }

    if (pHdr->biSpectralRange.start || pHdr->biSpectralRange.end || pHdr->biSpectralRange.steps) {
      printf("BiSpectral Range:     start=%.1fnm, end=%.1fnm, steps=%d\n",
        icF16toF(pHdr->biSpectralRange.start),
        icF16toF(pHdr->biSpectralRange.end),
        pHdr->biSpectralRange.steps);
    }
    else {
      printf("BiSpectral Range:   Not Defined\n");
    }

    if (pHdr->mcs) {
      printf("MCS Color Space:    %s\n", Fmt.GetColorSpaceSigName((icColorSpaceSignature)pHdr->mcs));
    }
    else {
      printf("MCS Color Space:    Not Defined\n");
    }

    printf("\nProfile Tags (%d)\n", (int)pIcc->m_Tags.size() );
    printf(  "------------\n");

    printf("%28s    ID    %8s\t%8s\t%8s\n", "Tag",  "Offset", "Size", "Pad");
    printf("%28s  ------  %8s\t%8s\t%8s\n", "----", "------", "----", "---");

    int n;
    TagEntryList::iterator i;

    // n is index of the iterated Tag in the Tag Table
    for (n=0, i=pIcc->m_Tags.begin(); i!=pIcc->m_Tags.end(); ++i, n++) {
        // Negative padding denotes an overlap.
        const long long pad = (long long)nextTagOffset(i->TagInfo.offset)
                           - i->TagInfo.offset - i->TagInfo.size;

        printf("%28s  %s  %8u\t%8u\t%8lld\n", Fmt.GetTagSigName(i->TagInfo.sig),
            icGetSig(buf, bufSize, i->TagInfo.sig, false), (unsigned int) i->TagInfo.offset, (unsigned int) i->TagInfo.size, pad);
    }

    printf("\n");

    // Report all duplicated tag signatures in the tag index
    // Both ICC.1 and ICC.2 are silent on what should happen for this but report as a warning!!!
    typedef std::unordered_map<icTagSignature,int> tag_lookup_map;
    tag_lookup_map tag_lookup;
    for (n=0, i = pIcc->m_Tags.begin(); i != pIcc->m_Tags.end(); ++i, n++) {
        // check for a previous tag with the same sig/type
        tag_lookup_map::const_iterator found = tag_lookup.find(i->TagInfo.sig);
        if ( found != tag_lookup.end() ) {
            printf("%28s is duplicated at positions %d and %d!\n", Fmt.GetTagSigName(i->TagInfo.sig), n,  found->second);
            nStatus = icMaxStatus(nStatus, icValidateWarning);
        } else {
            // else this is the first of this type seen, so insert it into our list
            tag_lookup[i->TagInfo.sig] = n;
        }
    }
    DumpV5Summary(pIcc);

    if (argc > nArg + 1) {
      bool bOutputOk = true;

      if (!stricmp(argv[nArg + 1], "ALL")) {
        int tagIdx = 0;
        int tagLoadFail = 0;
        DumpedTags dumped;
        // FindTag() searches the whole table for each tag it loads. Diagnostic mode
        // does without this, so that it names a tag before the tag is read. For
        // version 5 profiles DumpV5Summary() has done it.
        if (!g_bDiagMode && pHdr->version < icVersionNumberV5)
          pIcc->FindAllTags();
        for (i = pIcc->m_Tags.begin(); i != pIcc->m_Tags.end(); ++i, tagIdx++) {
          DIAG("Loading tag %d/%d: %s (offset=%u, size=%u)",
               tagIdx + 1, (int)pIcc->m_Tags.size(),
               Fmt.GetTagSigName(i->TagInfo.sig),
               (unsigned int) i->TagInfo.offset, (unsigned int) i->TagInfo.size);
          CIccTag *pCheck = pIcc->FindTag(*i);
          if (!pCheck) {
            tagLoadFail++;
            DIAG("*** Tag %s: FindTag/LoadTag FAILED ***", Fmt.GetTagSigName(i->TagInfo.sig));
          }
          if (!DumpTagEntry(pIcc, *i, verbosity, dumped)) {
            bOutputOk = false;
            break;
          }
        }
        if (g_bDiagMode && tagLoadFail > 0) {
          fprintf(stderr, "[DIAG] === %d of %d tags failed to load ===\n",
                  tagLoadFail, (int)pIcc->m_Tags.size());
        }
      }
      else {
        bOutputOk = DumpTagSig(pIcc, (icTagSignature)icGetSigVal(argv[nArg + 1]), verbosity);
      }

      if (!bOutputOk) {
        delete pIcc;
        return -3;
      }
    }
  }

  int nValid = 0;

  if (bDumpValidation) {
    printf("\nValidation Report\n");
    printf(  "-----------------\n");
    switch (nStatus) {
    case icValidateOK:
      printf("Profile is valid");
      if (pHdr)
        printf(" for version %s", Fmt.GetVersionName(pHdr->version));
      break;
    case icValidateWarning:
      printf("Profile has warning(s)");
      if (pHdr)
        printf(" for version %s", Fmt.GetVersionName(pHdr->version));
      break;
    case icValidateNonCompliant:
      printf("Profile violates ICC specification");
      if (pHdr)
        printf(" for version %s", Fmt.GetVersionName(pHdr->version));
      nValid = 1;
      break;
    case icValidateCriticalError:
      printf("Profile has Critical Error(s) that violate ICC specification");
      if (pHdr)
        printf(" for version %s", Fmt.GetVersionName(pHdr->version));
      nValid = -1;
      break;
    default:
      printf("Profile has unknown status!");
      nValid = -2;
      break;
    }
  }
  else if (!pIcc) {
    // Without -v a plain dump reports a parse failure (#2453). Duplicate
    // tag warnings can raise nStatus even when the dump succeeds.
    nValid = 1;
  }
  printf("\n\n");

  sReport += "\n";
  if (!WriteStringToStdout(sReport)) {
    delete pIcc;
    return -3;
  }

  delete pIcc;

#if defined(_DEBUG) || defined(DEBUG)
  printf("EXIT %d\n", nValid);
#endif

  return nValid;
}

int main(int argc, char* argv[])
{
  const int rc = DumpProfile(argc, argv);

  // Most of the output is written with printf(), which nothing checks. DumpProfile()
  // returns -3 when it has reported a write error itself.
  if (rc != -3 && (fflush(stdout) || ferror(stdout))) {
    fprintf(stderr, "Unable to write report to stdout\n");
    return -3;
  }

  return rc;
}
