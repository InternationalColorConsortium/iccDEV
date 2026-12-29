/*
    File:       IccApplyToLink.cpp

    Contains:   Console app that applies profiles to create link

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
// -Initial implementation by Max Derhak 3-15-2023
//
//////////////////////////////////////////////////////////////////////


#include <cerrno>
#include <climits>
#include <cstdio>
#include <cmath>
#include <cstdlib>
#include <cstring>  // strcmp, used by the -h/--help contract guard in main()
#include <limits>
#include <algorithm>
#include <memory>
#include <new>
#include <string>
#include <vector>
#include <list>
#include "IccCmm.h"
#include "IccUtil.h"
#include "IccDefs.h"
#include "IccApplyBPC.h"
#include "IccEnvVar.h"
#include "IccProfLibVer.h"
#include "IccProfile.h"
#include "IccTagBasic.h"
#include "IccTagLut.h"
#include "IccTagMPE.h"
#include "IccMpeBasic.h"
#include "IccCmdLineUtil.h"
#include "IccSameFile.h"
#ifdef ICCDEV_LOCAL_PACKED_GPU
#include "../IccApplyProfiles/PackedGpu.h"
#include "../IccApplyProfiles/PackedGpuProfile.h"
#include "IccCmmThread.h"
#endif
#ifdef ICCDEV_TELEMETRY
#include "IccApplyTelemetry.h"
#endif
#if !defined(_WIN32)
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

// ============================================================================

// A .cube file is line-oriented: TITLE, a comment and every keyword occupy one
// line each.  The title and the profile descriptions written into the header
// are free text and may hold line breaks -- an RGBW projector profile's
// description runs over four lines, and a title is whatever the caller passed
// -- and writing them as-is started a new line the reader took for a keyword
// (#2837, #2847).  Write each line of the text as its own line, each with the
// given prefix and suffix; iccFromCube joins consecutive TITLE lines, and
// consecutive comment lines, with a newline, so the text survives.
static void WriteCubeLines(FILE *f, const std::string &text, const char *szFirstPrefix,
                           const char *szNextPrefix, const char *szSuffix)
{
  size_t start = 0;
  bool bFirst = true;
  for (;;) {
    size_t end = text.find_first_of("\r\n", start);
    std::string line = text.substr(start, end == std::string::npos ? std::string::npos : end - start);
    fprintf(f, "%s%s%s\n", bFirst ? szFirstPrefix : szNextPrefix, line.c_str(), szSuffix);
    bFirst = false;
    if (end == std::string::npos)
      break;
    // A CR LF pair is one line break.
    if (text[end] == '\r' && end + 1 < text.size() && text[end + 1] == '\n')
      end++;
    start = end + 1;
  }
}

static bool IccApplyToLinkDiagnosticsEnabled()
{
  const char *env = getenv("ICC_APPLYTOLINK_DIAGNOSTICS");
  return env && env[0] && env[0] != '0';
}

static void PrintRangeDiagnostic(icFloatNumber loRange, icFloatNumber hiRange, icFloatNumber sizeRange)
{
  if (!IccApplyToLinkDiagnosticsEnabled()) {
    return;
  }

  fprintf(stderr,
          "ICC_DIAG: range min=%g max=%g size=%g finite(min,max,size)=%d,%d,%d\n",
          loRange,
          hiRange,
          sizeRange,
          std::isfinite(loRange) ? 1 : 0,
          std::isfinite(hiRange) ? 1 : 0,
          std::isfinite(sizeRange) ? 1 : 0);
}

// Compute an integer completion percentage for the LUT-generation progress
// display below. The device-link build walks lutCount = nLutSize^nSrcSamples
// grid points, which for a 5-channel source at nLutSize=33 is 33^5 = 39135393
// -- so the old `((c + 1) * 100) / lutCount` overflowed 'int' once c+1 reached
// 21474837 (21474837 * 100 > INT_MAX), the signed-integer-overflow reported in
// #1730. Widening the numerator to 64-bit (100ULL) keeps the product exact
// before the divide, and the result is a 0..100 percentage that fits back in
// 'int'. total==0 is guarded (caller also checks lutCount>0) to avoid /0.
static constexpr int GetProgressPercent(size_t completed, size_t total)
{
  return total ? (int)((completed * 100ULL) / total) : 0;
}

// Pin the helper's result for the exact input that overflowed in #1730
// (21474837 * 100 exceeds INT_MAX). This documents the case and guards the
// computation against being narrowed back to a 32-bit type, where the multiply
// would overflow. Note it does NOT catch reintroducing the original call-site
// expression: both parameters are size_t, so writing `completed * 100` here
// still evaluates in 64-bit unsigned and this assertion would still hold.
static_assert(GetProgressPercent(21474837ULL, 39135393ULL) == 54,
              "Large LUT progress must be computed without 32-bit overflow");

// Decide whether a device link grid of nGridSize^nSrcSamples nodes, each
// holding nDstSamples output values, is one CIccCLUT can actually hold, and
// report the node count through nNodes when it is.
//
// CIccCLUT keeps the whole grid in a single flat array of NumPoints() *
// output-channel floats, so CIccCLUT::Init (IccTagLut.cpp) enforces two
// distinct 32-bit limits: the node count on its own, and the node count
// multiplied by the output channel count. The cap main() applied below only
// ever bounded the node count, and the factor it omitted is exactly the
// output channel count -- so an ordinary CMYK source at the documented
// maximum lut_size of 255 (255^4 = 4,228,250,625 nodes, and 12,684,751,875
// samples once a 3-channel destination is accounted for) satisfied the tool
// and was then refused by Init.
//
// Check both limits before allocation so a grid that cannot fit gets the
// "LUT size too large" diagnostic even when the node count alone fits (#1781).
static bool IccLinkGridFits(int nGridSize, int nSrcSamples, int nDstSamples,
                            icUInt64Number& nNodes)
{
  nNodes = 1;
  for (int si = 0; si < nSrcSamples; si++) {
    nNodes *= (icUInt64Number)nGridSize;
    // Checked every step so the running product cannot itself overflow:
    // nGridSize is capped at 255 by the caller, so the largest value reachable
    // here is 255 * 0xFFFFFFFF, well inside 64 bits.
    if (nNodes > 0xFFFFFFFFu)
      return false;
  }

  // Init's second limit, and its rejection of an empty grid.
  const icUInt64Number nSamples = nNodes * (icUInt64Number)nDstSamples;

  return nSamples != 0 && nSamples <= 0xFFFFFFFFu;
}

class ILinkWriter
{
public:
  ILinkWriter() {}
  virtual ~ILinkWriter() {};

  // Preserve the literal path for both writers (#3054). Sanitize it only
  // for display so that non-ASCII filenames reach the intended file.
  void setFile(const char* szOutputFile) { m_filename = szOutputFile; }

  virtual void setOption(int nOptionValue) = 0;

  virtual void setTitle(const char* szTitle) = 0;

  void setRenderingIntent(icRenderingIntent nIntent) { m_nRenderingIntent = nIntent; }

  void setLutSize(icUInt8Number nGridSize) { m_grid = nGridSize; }

  void setInputRange(icFloatNumber fMinInput, icFloatNumber fMaxInput)
  {
    m_fMinInput = fMinInput;
    m_fMaxInput = fMaxInput;
  }

  virtual bool begin(const CIccCmm& cmm) = 0;

  virtual void setNextNodes(const icFloatNumber *pixels, size_t count)=0;

  virtual bool finish(const CIccCmm& cmm) = 0;

protected:
  std::string m_filename;
  icUInt8Number m_grid = 0;
  icFloatNumber m_fMinInput = 0.0f;
  icFloatNumber m_fMaxInput = 1.0f;
  icRenderingIntent m_nRenderingIntent = icPerceptual;
};

typedef std::shared_ptr <ILinkWriter> LinkWriterPtr;

class CCubeWriter : public ILinkWriter, public IXformIterator
{
public:
  CCubeWriter() { }
  virtual ~CCubeWriter()
  {
    if (m_f)
      fclose(m_f);
  }

  virtual void setOption(int nOptionValue)
  {
    m_precision = nOptionValue;
  }

  virtual void setTitle(const char* szTitle)
  {
    m_title = icSanitizeTagText( szTitle );

    // Adobe Cube 1.0 does not define an escape for the TITLE delimiter and
    // excludes a double quote from title text. Preserve a visible, parseable
    // representation instead of closing the title early and emitting invalid
    // trailing text.
    size_t pos = 0;
    while ((pos = m_title.find('"', pos)) != std::string::npos) {
      m_title.replace(pos, 1, "\\x22");
      pos += 4;
    }
  }

  virtual bool begin(const CIccCmm& cmm)
  {
    icUInt32Number nSrcSamples = icGetSpaceSamples(cmm.GetSourceSpace());
    icUInt32Number nDstSamples = icGetSpaceSamples(cmm.GetDestSpace());

    if (nSrcSamples != 3) {
      printf("# of source Samples is not 3\n");
      return false;
    }

    if (nDstSamples != 3) {
      printf("# of destination samples is not 3\n");
      return false;
    }

    // Keep the destination intact until the entire transform has succeeded.
    // Size the table in 64 bits: LUT_3D_SIZE is at most 255, so it holds at
    // most 3 * 255^3 floats, independent of text precision.
    const icUInt64Number nGrid = m_grid;
    const icUInt64Number nSampleCount = 3 * nGrid * nGrid * nGrid;
    m_samples.reset(new (std::nothrow) icFloatNumber[(size_t)nSampleCount]);
    if (!m_samples) {
      fprintf(stderr, "Unable to allocate the %d-point Cube table\n", m_grid);
      return false;
    }
    m_capacity = (size_t)nSampleCount;
    m_count = 0;
    m_bOverrun = false;
    return true;
  }

  virtual void setNextNodes(const icFloatNumber *pixels, size_t count)
  {
    // Never write past the table begin() allocated.
    if (count > (m_capacity - m_count) / 3) {
      m_bOverrun = true;
      return;
    }
    memcpy(m_samples.get() + m_count, pixels, 3 * count * sizeof(*pixels));
    m_count += 3 * count;
  }

  virtual bool finish(const CIccCmm& cmm)
  {
    // LUT_3D_SIZE promises exactly one row per grid node.
    if (m_bOverrun || m_count != m_capacity) {
      printf("Cube table does not match LUT_3D_SIZE %d\n", m_grid);
      return false;
    }

    m_f = icOpenRegularWriteBinaryFile(m_filename.c_str());
    if (!m_f) {
      printf("Unable to open '%s'\n", icSanitizeConsoleText(m_filename.c_str()).c_str());
      return false;
    }

    WriteCubeLines(m_f, m_title, "TITLE \"", "TITLE \"", "\"");
    fprintf(m_f, "\n");

    fprintf(m_f, "# cube file created by iccApplyToLink version " ICCPROFLIBVER "\n#\n");
    fprintf(m_f, "# Profiles applied (by profile description):\n");
    cmm.IterateXforms(this);
    fprintf(m_f, "\n");

    fprintf(m_f, "LUT_3D_SIZE %d\n", m_grid);

    if (m_fMinInput != 0.0f || m_fMaxInput != 1.0f) {
      // iccFromCube checks the bounds as doubles before converting to float.
      // Round-trip the promoted values independently of table precision.
      constexpr int rangePrecision = std::numeric_limits<double>::max_digits10;
      fprintf(m_f, "DOMAIN_MIN %.*g %.*g %.*g\n", rangePrecision,
              (double)m_fMinInput, rangePrecision, (double)m_fMinInput,
              rangePrecision, (double)m_fMinInput);
      fprintf(m_f, "DOMAIN_MAX %.*g %.*g %.*g\n", rangePrecision,
              (double)m_fMaxInput, rangePrecision, (double)m_fMaxInput,
              rangePrecision, (double)m_fMaxInput);
    }

    fprintf(m_f, "\n");

    bool ok = !ferror(m_f);
    for (size_t i = 0; ok && i < m_count; i += 3) {
      if (fprintf(m_f, "%.*f %.*f %.*f\n", m_precision, m_samples[i],
                  m_precision, m_samples[i+1], m_precision, m_samples[i+2]) < 0)
        ok = false;
    }
    if (fclose(m_f))
      ok = false;
    m_f = nullptr;
    return ok;
  }

  virtual void iterate(const CIccXform* pXform)
  {
    if (pXform) {
      const CIccProfile* pProfile = pXform->GetProfile();
      if (pProfile) {
        const CIccTag* pDesc = pProfile->FindTagConst(icSigProfileDescriptionTag);
        std::string text;
        if (icGetTagText(pDesc, text)) {
          std::string cleanText = icSanitizeTagText( text );
          WriteCubeLines(m_f, cleanText, "# - ", "#   ", "");
        }

      }
    }
  }

protected:
  std::unique_ptr<icFloatNumber[]> m_samples;
  size_t m_capacity = 0;
  size_t m_count = 0;
  bool m_bOverrun = false;
  int m_precision = 4;
  std::string m_title;

  FILE* m_f = nullptr;
};

class CDevLinkWriter : public ILinkWriter, public IXformIterator
{
public:
  virtual void setOption(int nOptionValue)
  {
    m_bWriteV5 = nOptionValue != 0;
  }

  virtual void setTitle(const char* szTitle)
  {
    m_title = icSanitizeTagText( szTitle );
  }

  virtual bool begin(const CIccCmm& cmm)
  {
    const icColorSpaceSignature srcSpace = cmm.GetSourceSpace();
    const icColorSpaceSignature dstSpace = cmm.GetDestSpace();
    icUInt16Number nSrcSamples = (icUInt16Number)icGetSpaceSamples(srcSpace);
    icUInt16Number nDstSamples = (icUInt16Number)icGetSpaceSamples(dstSpace);
    m_nOutSamples = nDstSamples;

    // main() has already checked that both channel counts are positive.
    if (nSrcSamples > (m_bWriteV5 ? 16 : 15)) {
      printf("Invalid number of source samples\n");
      return false;
    }
    if (!m_bWriteV5 && nDstSamples > 15) {
      printf("Invalid number of destination samples\n");
      return false;
    }

    CIccInfo Info;
    if (!Info.IsValidSpace(srcSpace)) {
      printf("Invalid source color space\n");
      return false;
    }
    if (!Info.IsValidSpace(dstSpace)) {
      printf("Invalid destination color space\n");
      return false;
    }
    if (!m_bWriteV5) {
      // ICC.1 Table 19 permits 2CLR through FCLR, not every space
      // recognized by icIsSpaceCLR(). A legacy table cannot change that.
      const auto needsV5 = [](icColorSpaceSignature space) {
        return space == icSig1colorData || space == icSigLmsData ||
               icGetColorSpaceType(space) == icSigNChannelData;
      };
      if (needsV5(srcSpace) || needsV5(dstSpace)) {
        fprintf(stderr, "DeviceLink endpoints with 1CLR, ncXXXX or LMS require V5 output\n");
        return false;
      }
    }

    m_pProfile.reset(new CIccProfile());

    //Initialize profile header
    m_pProfile->InitHeader();
    m_pProfile->m_Header.colorSpace = srcSpace;
    m_pProfile->m_Header.pcs = dstSpace;
    m_pProfile->m_Header.deviceClass = icSigLinkClass;
    // ICC.1:2022 7.2.15/8.6 and ICC.2:2023 7.2.17/8.6 require a
    // DeviceLink header to identify the rendering intent used to construct
    // its single AToB0 transform. main() guarantees that every stage has the
    // same base intent before passing it to the writer.
    m_pProfile->m_Header.renderingIntent = m_nRenderingIntent;

    //Add description Tag
    CIccTagMultiLocalizedUnicode* pTextTag = new CIccTagMultiLocalizedUnicode();
    if (m_title.size()) {
      pTextTag->SetText(m_title.c_str());
    }
    else {
      pTextTag->SetText("Device link created by iccApplyToLink");
    }
    m_pProfile->AttachTag(icSigProfileDescriptionTag, pTextTag);

    pTextTag = new CIccTagMultiLocalizedUnicode();
    pTextTag->SetText("Copyright ICC");
    m_pProfile->AttachTag(icSigCopyrightTag, pTextTag);

    if (m_bWriteV5) {
      m_pProfile->m_Header.version = icVersionNumberV5;

      //Create A2B0 Tag with LUT
      CIccTagMultiProcessElement* pTag = new CIccTagMultiProcessElement(nSrcSamples, nDstSamples);

      if (m_fMinInput != 0.0f || m_fMaxInput != 1.0f) {
        CIccMpeCurveSet* pCurves = new CIccMpeCurveSet(nSrcSamples);
        CIccSingleSampledCurve* pCurve0 = new CIccSingleSampledCurve(m_fMinInput, m_fMaxInput);

        if (!pCurve0->SetSize(2) || !pCurves->SetCurve(0, pCurve0)) {
          printf("Unable to allocate DeviceLink input curves\n");
          delete pCurve0;
          delete pCurves;
          delete pTag;
          return false;
        }
        pCurve0->GetSamples()[0] = 0;
        pCurve0->GetSamples()[1] = 1;

        // Every input channel samples the same [range_min, range_max] domain, so
        // one curve is shared across all of them -- CIccMpeCurveSet is built for
        // that: SetCurve() only deletes the outgoing pointer when no other slot
        // still aliases it, ~CIccMpeCurveSet()/SetSize(0) dedupe before deleting,
        // and Write() emits the curve once with every position-table entry
        // pointing at it.
        //
        // The loop counter was unused: it wrote slot 1 nSrcSamples-1 times and
        // left slots 2..n-1 NULL (#2341). Write() skips a NULL slot instead of
        // failing, so those channels kept the calloc'd {offset 0, size 0}
        // position entry and the writer still reported success -- an RGB link
        // was emitted, and rejected on read with "AToB0Tag - Tag has invalid
        // structure!". A 1-channel source never enters the loop and a 2-channel
        // source has slot 1 as its only iteration, so both were already correct
        // -- which is why this survived since 889db62b.
        for (icUInt16Number i = 1; i < nSrcSamples; i++) {
          pCurves->SetCurve(i, pCurve0);
        }

        pTag->Attach(pCurves);
      }

      CIccMpeCLUT* pMpeCLUT = new CIccMpeCLUT();
      CIccCLUT* pCLUT = new CIccCLUT((icUInt8Number)nSrcSamples, nDstSamples);
      // Init() returns false without having allocated when the grid is larger
      // than CIccCLUT can address, leaving m_pData NULL while m_nNumPoints has
      // already been set -- so taking GetData(0)/NumPoints() unchecked yields a
      // NULL write target paired with a non-zero countdown, and the first node
      // written lands on address zero (#1781). main() now rejects the
      // arithmetic case before begin() is called; this check also covers the
      // allocation failure that no amount of pre-checking can predict.
      if (!pCLUT->Init(m_grid)) {
        printf("Unable to allocate a %d-point CLUT for %u source and %u destination channels\n",
               m_grid, (unsigned)nSrcSamples, (unsigned)nDstSamples);
        // None of these are owned by anything yet: SetCLUT/Attach below are
        // what transfer ownership, and m_pProfile is freed by the destructor.
        delete pCLUT;
        delete pMpeCLUT;
        delete pTag;
        return false;
      }
      m_pLutPtr = pCLUT->GetData(0);
      m_nCountdown = pCLUT->NumPoints();

      pMpeCLUT->SetCLUT(pCLUT);
      pTag->Attach(pMpeCLUT);

      m_pProfile->AttachTag(icSigAToB0Tag, pTag);
    }
    else {
      m_pProfile->m_Header.version = icVersionNumberV4_3;

      // The CMM has at least one profile-backed transform. The V4 profile
      // owns its sequence tag while the iterator fills in the descriptions.
      m_pTagSeq = new CIccTagProfileSeqDesc();
      m_pProfile->AttachTag(icSigProfileSequenceDescTag, m_pTagSeq);
      cmm.IterateXforms(this);

      // A V4 DeviceLink with an xCLR endpoint needs the matching colorant
      // table even when the source profile is V5 and also carries V5 naming.
      // Refuse the output if no V4 table can be copied rather than write a
      // DeviceLink that validates as missing a required ICC.1 tag.
      if (icIsSpaceCLR(srcSpace)) {
        const CIccTag* pTagColor = m_pFirstProfile
          ? m_pFirstProfile->FindTagConst(icSigColorantTableTag) : nullptr;
        if (!pTagColor) {
          printf("V4 DeviceLink with xCLR input requires a colorantTableTag in the first profile\n");
          return false;
        }
        if (!copyColorantTable(pTagColor, icSigColorantTableTag, nSrcSamples))
          return false;
      }

      if (icIsSpaceCLR(dstSpace)) {
        const CIccTag* pTagColor = nullptr;
        if (m_pLastProfile) {
          const icSignature sourceTag =
            m_pLastProfile->m_Header.deviceClass == icSigLinkClass
              ? icSigColorantTableOutTag : icSigColorantTableTag;
          pTagColor = m_pLastProfile->FindTagConst(sourceTag);
        }
        if (!pTagColor) {
          printf("V4 DeviceLink with xCLR output requires a colorant table in the last profile\n");
          return false;
        }
        if (!copyColorantTable(pTagColor, icSigColorantTableOutTag, nDstSamples))
          return false;
      }

      CIccTagLutAtoB* pTagLut = new CIccTagLutAtoB();
      pTagLut->Init((icUInt8Number)nSrcSamples, (icUInt8Number)nDstSamples);
      LPIccCurve *pCurves = pTagLut->NewCurvesA();
      for (icUInt16Number i = 0; i < nSrcSamples; i++) {
        pCurves[i] = new CIccTagCurve();
      }
      pCurves = pTagLut->NewCurvesB();
      for (icUInt16Number i = 0; i < nDstSamples; i++) {
        pCurves[i] = new CIccTagCurve();
      }
      // NewCLUT uses the tag's dimensions and returns null on Init failure.
      CIccCLUT* pCLUT = pTagLut->NewCLUT(m_grid);
      if (!pCLUT) {
        printf("Unable to allocate a %d-point CLUT for %u source and %u destination channels\n",
               m_grid, (unsigned)nSrcSamples, (unsigned)nDstSamples);
        delete pTagLut;
        return false;
      }
      m_pLutPtr = pCLUT->GetData(0);
      m_nCountdown = pCLUT->NumPoints();

      m_pProfile->AttachTag(icSigAToB0Tag, pTagLut);
    }

    return true;
  }

  virtual void iterate(const CIccXform* pXform)
  {
    if (pXform) {
      const CIccProfile* pProfile = pXform->GetProfile();
      if (pProfile) {
        if (!m_pFirstProfile)
          m_pFirstProfile = pProfile;
        m_pLastProfile = pProfile;

        if (!m_bWriteV5 && m_pTagSeq) {
          CIccProfileDescStruct psd;

          psd.m_deviceMfg = pProfile->m_Header.manufacturer;
          psd.m_deviceModel = pProfile->m_Header.model;
          psd.m_attributes = pProfile->m_Header.attributes;
          psd.m_technology = icSigUndefined;

          // ICC.1:2022 10.19 calls for an empty mluc placeholder when a source
          // profile has no deviceMfgDesc/deviceModelDesc tag. Set the tag type
          // up front so the pseq writer has a complete embedded tag (#1730),
          // but leave its name count at zero unless source text exists.
          psd.m_deviceMfgDesc.SetType(icSigMultiLocalizedUnicodeType);
          psd.m_deviceModelDesc.SetType(icSigMultiLocalizedUnicodeType);

          const CIccTag* pTag = pProfile->FindTagConst(icSigTechnologyTag);
          if (pTag && pTag->GetType() == icSigSignatureType) {
            const CIccTagSignature* pSigTag = (const CIccTagSignature*)pTag;

            psd.m_technology = (icTechnologySignature)pSigTag->GetValue();
          }

          pTag = pProfile->FindTagConst(icSigDeviceMfgDescTag);
          if (pTag) {
            if (pTag->GetType() == icSigTextDescriptionType) {
              // Legacy textDescriptionType sizes are not necessarily a
              // multiple of four. Copying one verbatim before an mluc model
              // description placed that second embedded tag off a 4-byte
              // boundary, and the generated profile failed its own pseq
              // validation. Normalize legacy text into the V4 mluc form.
              std::string text;
              CIccTagMultiLocalizedUnicode* pText =
                (CIccTagMultiLocalizedUnicode*)psd.m_deviceMfgDesc.GetTag();
              if (pText && icGetTagText(pTag, text))
                pText->SetText(text.c_str());
            }
            else if (pTag->GetType() == icSigMultiLocalizedUnicodeType) {
              const CIccTagMultiLocalizedUnicode* pTextTag = (const CIccTagMultiLocalizedUnicode*)pTag;

              psd.m_deviceMfgDesc.SetType(icSigMultiLocalizedUnicodeType);
              CIccTagMultiLocalizedUnicode* pText = (CIccTagMultiLocalizedUnicode*)psd.m_deviceMfgDesc.GetTag();
              if (pText)
                *pText = *pTextTag;
            }
          }

          // Copy the source deviceModelDesc into m_deviceModelDesc. This block
          // previously wrote the model text into m_deviceMfgDesc (a copy/paste
          // of the manufacturer block above), clobbering the manufacturer
          // description and leaving the model description at its default.
          pTag = pProfile->FindTagConst(icSigDeviceModelDescTag);
          if (pTag) {
            if (pTag->GetType() == icSigTextDescriptionType) {
              std::string text;
              CIccTagMultiLocalizedUnicode* pText =
                (CIccTagMultiLocalizedUnicode*)psd.m_deviceModelDesc.GetTag();
              if (pText && icGetTagText(pTag, text))
                pText->SetText(text.c_str());
            }
            else if (pTag->GetType() == icSigMultiLocalizedUnicodeType) {
              const CIccTagMultiLocalizedUnicode* pTextTag = (const CIccTagMultiLocalizedUnicode*)pTag;

              psd.m_deviceModelDesc.SetType(icSigMultiLocalizedUnicodeType);
              CIccTagMultiLocalizedUnicode* pText = (CIccTagMultiLocalizedUnicode*)psd.m_deviceModelDesc.GetTag();
              if (pText)
                *pText = *pTextTag;
            }
          }

          m_pTagSeq->m_Descriptions->push_back(psd);
        }
      }
    }
  }

  virtual void setNextNodes(const icFloatNumber *pixels, size_t count)
  {
    if (count <= m_nCountdown) {
      const size_t samples = count * m_nOutSamples;
      memcpy(m_pLutPtr, pixels, samples * sizeof(*pixels));
      m_pLutPtr += samples;
      m_nCountdown -= static_cast<icUInt32Number>(count);
    }
  }

  virtual bool finish(const CIccCmm&)
  {
    return !m_nCountdown && SaveIccProfile(m_filename.c_str(), m_pProfile.get());
  }

protected:
  bool copyColorantTable(const CIccTag* pTag, icTagSignature sig, icUInt16Number nChannels)
  {
    const auto* source = dynamic_cast<const CIccTagColorantTable*>(pTag);
    if (!source || source->GetSize() != nChannels ||
        (source->GetPCS() != icSigLabData && source->GetPCS() != icSigXYZData)) {
      fprintf(stderr, "V4 DeviceLink requires one Lab or XYZ colorant per %s channel\n",
              sig == icSigColorantTableTag ? "input" : "output");
      return false;
    }

    std::unique_ptr<CIccTagColorantTable> table(new (std::nothrow) CIccTagColorantTable(*source));
    if (!table || table->GetSize() != nChannels) {
      fprintf(stderr, "Unable to copy DeviceLink colorant table\n");
      return false;
    }

    // ICC.1:2022 9.2.19-20 require PCSLAB for both DeviceLink tables.
    // AttachTag sets the encoding but does not convert the stored words.
    if (source->GetPCS() == icSigXYZData) {
      for (icUInt16Number i = 0; i < nChannels; i++) {
        auto& entry = (*table)[i];
        icFloatNumber pcs[3] = {icU16toF(entry.data[0]), icU16toF(entry.data[1]), icU16toF(entry.data[2])};
        CIccPCSUtil::XyzToLab(pcs, pcs);
        for (int j = 0; j < 3; j++)
          entry.data[j] = icFtoU16(pcs[j]);
      }
    }

    if (!m_pProfile->AttachTag(sig, table.get())) {
      fprintf(stderr, "Unable to attach DeviceLink colorant table\n");
      return false;
    }
    table.release();
    return true;
  }

  bool m_bWriteV5 = true;
  std::string m_title;

  icFloatNumber* m_pLutPtr = nullptr;
  icUInt32Number m_nCountdown = 0;

  icUInt16Number m_nOutSamples;

  std::unique_ptr<CIccProfile> m_pProfile;

  //For establishing the profile sequence description and color order tags for v4
  const CIccProfile* m_pFirstProfile = nullptr;
  const CIccProfile* m_pLastProfile = nullptr;

  CIccTagProfileSeqDesc* m_pTagSeq = nullptr;
};

void Usage(FILE* stream) 
{
  fprintf(stream, "iccApplyToLink built with IccProfLib version " ICCPROFLIBVER "\n\n");
  fprintf(stream, "Usage: iccApplyToLink dst_link_file link_type lut_size option title range_min range_max first_transform interp {{-ENV:sig value} profile_file_path rendering_intent {-PCC connection_conditions_path}}\n\n");
#ifdef ICCDEV_LOCAL_PACKED_GPU
  fprintf(stream, "  --gpu-grid (%s) or --cpu-grid-threads N requires V5 output and a forward RGB-to-8CLR "
                  "input DeviceLink with one uniform trilinear CLUT in A2B0 mpet.\n", ICCDEV_GRID_BACKEND_NAME);
#endif
#ifdef ICCDEV_TELEMETRY
  fprintf(stream, "  Global options may appear in any order. Legacy single-dash forms remain accepted.\n");
  fprintf(stream, "  Optional telemetry: --telemetry=off|human|jsonl --telemetry-file FILE --evidence-file FILE\n");
  fprintf(stream, "  --telemetry=jsonl requires --telemetry-file. --telemetry=human writes to stderr.\n\n");
#endif
  fprintf(stream, "  dst_link_file is path of file to create\n\n");
  
  fprintf(stream, "  For link_type:\n");
  fprintf(stream, "    0 - Device Link\n");
  fprintf(stream, "    1 - .cube text file\n\n");
  
  fprintf(stream, "  Where lut_size represents the number of grid entries for each lut dimension.\n\n");
  
  fprintf(stream, "  For option when link_type is 0:\n");
  fprintf(stream, "    0 - version 4.3 profile with a 2-byte mAB CLUT\n");
  fprintf(stream, "    1 - version 5 profile\n\n");
  fprintf(stream, "  For option when link_type is 1:\n");
  fprintf(stream, "    0 through 20 - digits after the decimal point for .cube LUT samples\n\n");

  fprintf(stream, "  title is the title/description for the dest_link_file\n\n");

  fprintf(stream, "  range_min specifies the minimum input value (usually 0.0)\n");
  fprintf(stream, "  range_max specifies the maximum input value (usually 1.0)\n");
  fprintf(stream, "    range_max must be greater than range_min\n");
  fprintf(stream, "    .cube domain and output values must be within [-1e37, 1e37]\n");
  fprintf(stream, "    a range other than 0.0 to 1.0 needs option 1 (v5) or link_type 1 (.cube);\n");
  fprintf(stream, "    a version 4 device link has nowhere to record it\n\n");

  fprintf(stream, "  For first_transform:\n");
  fprintf(stream, "    0 - use destination transform from first profile\n");
  fprintf(stream, "    1 - use source transform from first profile (required for a DeviceLink)\n");
  fprintf(stream, "  For NamedColor profiles, use iccApplyNamedCmm instead.\n\n");

  fprintf(stream, "  For interp:\n");
  fprintf(stream, "    0 - linear interpolation while sampling the input transforms\n");
  fprintf(stream, "    1 - tetrahedral interpolation while sampling the input transforms\n\n");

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
  // and iccApplyProfiles and are corrected there too.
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
  fprintf(stream, "    90 + Intent - Colorimetric Only\n");
  fprintf(stream, "  +100 - Use Luminance based PCS adjustment\n");
  fprintf(stream, " +1000 - Use V5 sub-profile if present\n");
  fprintf(stream, "  These are canonical flag values; legacy non-zero flag magnitudes remain accepted.\n");
  fprintf(stream, "  These modifier columns are specific to iccApplyToLink and are not interchangeable with config-driven Apply tool codes.\n");
  fprintf(stream, "  DeviceLink stages must use one base intent (0 through 3); mixed base intents are available only for .cube output.\n");
}

//===================================================

static bool ParseIntArg(const char *arg, int minValue, int maxValue, int &value)
{
  char *end = NULL;
  long parsed;

  if (!arg || !*arg)
    return false;

  errno = 0;
  parsed = strtol(arg, &end, 10);

  if (errno == ERANGE || end == arg || *end != '\0' ||
      parsed < minValue || parsed > maxValue) {
    return false;
  }

  value = (int)parsed;
  return true;
}

static bool ParseFloatArg(const char *arg, icFloatNumber &value)
{
  char *end = NULL;
  double parsed;

  if (!arg || !*arg)
    return false;

  errno = 0;
  parsed = strtod(arg, &end);

  if (errno == ERANGE || end == arg || *end != '\0' || !std::isfinite(parsed) ||
      std::fabs(parsed) > std::numeric_limits<icFloatNumber>::max()) {
    return false;
  }

  value = (icFloatNumber)parsed;
  return parsed == 0.0 || value != 0.0f;
}

static bool IsEnvArg(const char *arg)
{
  if (!arg)
    return false;
#if defined(_WIN32) || defined(_WIN64)
  return !strnicmp(arg, "-ENV:", 5);
#else
  return !strncasecmp(arg, "-ENV:", 5);
#endif
}

// Validate the control-token state before opening profiles or constructing a
// CMM. The processing loop below advances in pairs, which by itself cannot
// distinguish a valid stage from leading/duplicate -PCC pairs or a trailing
// -ENV pair. Accept exactly the documented repeated stage form (#3096):
//
//   {-ENV:cccc value} profile intent {-PCC profile}
//
// Environment signatures are ICC signatures and therefore exactly four
// characters. This also keeps icGetSigVal() from reading past a short argv
// string or silently truncating a long one.
static bool ValidateProfileSequenceArgs(int argc, icChar *argv[], int firstArg)
{
  int arg = firstArg;
  int nProfiles = 0;

  while (arg < argc) {
    while (arg < argc && IsEnvArg(argv[arg])) {
      if (strlen(argv[arg] + 5) != 4) {
        fprintf(stderr,
                "Invalid environment signature '%s': expected exactly four characters after -ENV:\n",
                icSanitizeConsoleText(argv[arg]).c_str());
        return false;
      }
      if (arg + 1 >= argc) {
        fprintf(stderr, "Missing value for environment option '%s'\n",
                icSanitizeConsoleText(argv[arg]).c_str());
        return false;
      }
      arg += 2;
    }

    if (arg >= argc) {
      fprintf(stderr,
              "Environment options must be followed by a profile and rendering intent\n");
      return false;
    }

    if (!stricmp(argv[arg], "-PCC")) {
      fprintf(stderr, "-PCC must immediately follow a profile and rendering intent\n");
      return false;
    }
    if (arg + 1 >= argc) {
      fprintf(stderr, "Profile '%s' is missing its rendering intent\n",
              icSanitizeConsoleText(argv[arg]).c_str());
      return false;
    }

    nProfiles++;
    arg += 2;

    if (arg < argc && !stricmp(argv[arg], "-PCC")) {
      if (arg + 1 >= argc) {
        fprintf(stderr, "Missing connection-conditions path after -PCC\n");
        return false;
      }
      arg += 2;
    }
  }

  if (!nProfiles) {
    fprintf(stderr, "Missing profile sequence: expected at least one profile and rendering intent\n");
    return false;
  }

  return true;
}

//===================================================

typedef std::vector<CIccProfile*> IccProfilePtrList;

// The tool owns every -PCC profile it opens until cmm.Begin() has consumed the
// connection conditions; they are tracked in pccList and must be released on
// every exit path.  Centralizing the release here keeps the early-return error
// paths from stranding them (#1336).
static void releasePccList(IccProfilePtrList& pccList)
{
  for (IccProfilePtrList::iterator pcc = pccList.begin(); pcc != pccList.end(); ++pcc) {
    delete *pcc;
  }
  pccList.clear();
}

int main(int argc, icChar* argv[])
{
  int minargs = 10; // minimum number of arguments
#ifdef ICCDEV_LOCAL_PACKED_GPU
  bool gpuGrid = false;
  int gridThreads = 0;
#endif
#ifdef ICCDEV_TELEMETRY
  icApplyTelemetryMode telemetryMode = icApplyTelemetryOff;
  std::string telemetryFile;
  std::string evidenceFile;
#endif

  // An explicit help request is the one invocation here that is not an error, so
  // it prints on stdout and exits 0; every malformed form below prints on stderr
  // and fails.  Once both paths print the same screen the stream is the only
  // thing that separates them -- status alone cannot (#1514).
  if (argc == 2 && (!strcmp(argv[1], "-h") || !strcmp(argv[1], "--help"))) {
    Usage(stdout);
    return 0;
  }

  std::vector<icChar*> commandArgs;
  commandArgs.push_back(argv[0]);
  for (int arg = 1; arg < argc; arg++) {
    icChar* value = argv[arg];
    // Grid option names may be literal titles. Global telemetry options
    // are still removed before assigning the positional arguments.
    if (commandArgs.size() != 5 &&
        (!strcmp(value, "--gpu-grid") || !strcmp(value, "--cpu-grid-threads"))) {
#ifdef ICCDEV_LOCAL_PACKED_GPU
      if (gpuGrid || gridThreads) {
        fprintf(stderr, "Select only one grid backend\n");
        return EXIT_FAILURE;
      }
      if (!strcmp(value, "--gpu-grid"))
        gpuGrid = true;
      else if (++arg >= argc ||
               !ParseIntArg(argv[arg], 1, CIccThreadedCmm::GetMaxThreads(), gridThreads)) {
        fprintf(stderr, "--cpu-grid-threads requires a positive supported worker count\n");
        return EXIT_FAILURE;
      }
      continue;
#else
      fprintf(stderr, "%s requires ICCDEV_LOCAL_PACKED_GPU=ON on Windows or Linux\n", value);
      return EXIT_FAILURE;
#endif
    }
#ifdef ICCDEV_TELEMETRY
    if (!strnicmp(value, "--telemetry=", 12) ||
        !strnicmp(value, "-telemetry=", 11)) {
      const char* mode = strchr(value, '=') + 1;
      if (!stricmp(mode, "off"))
        telemetryMode = icApplyTelemetryOff;
      else if (!stricmp(mode, "human"))
        telemetryMode = icApplyTelemetryHuman;
      else if (!stricmp(mode, "jsonl"))
        telemetryMode = icApplyTelemetryJsonl;
      else {
        fprintf(stderr, "Invalid --telemetry value '%s': expected off, human, or jsonl\n",
                icSanitizeConsoleText(mode).c_str());
        return EXIT_FAILURE;
      }
    }
    else if (!stricmp(value, "--telemetry") || !stricmp(value, "-telemetry")) {
      if (++arg >= argc) {
        fprintf(stderr, "Missing mode for --telemetry\n");
        return EXIT_FAILURE;
      }
      if (!stricmp(argv[arg], "off"))
        telemetryMode = icApplyTelemetryOff;
      else if (!stricmp(argv[arg], "human"))
        telemetryMode = icApplyTelemetryHuman;
      else if (!stricmp(argv[arg], "jsonl"))
        telemetryMode = icApplyTelemetryJsonl;
      else {
        fprintf(stderr, "Invalid --telemetry value '%s': expected off, human, or jsonl\n",
                icSanitizeConsoleText(argv[arg]).c_str());
        return EXIT_FAILURE;
      }
    }
    else if (!stricmp(value, "--telemetry-file") || !stricmp(value, "-telemetry-file")) {
      if (++arg >= argc) {
        fprintf(stderr, "Missing path for --telemetry-file\n");
        return EXIT_FAILURE;
      }
      telemetryFile = argv[arg];
    }
    else if (!stricmp(value, "--evidence-file") || !stricmp(value, "-evidence-file")) {
      if (++arg >= argc) {
        fprintf(stderr, "Missing path for --evidence-file\n");
        return EXIT_FAILURE;
      }
      evidenceFile = argv[arg];
    }
#else
    if (!strnicmp(value, "--telemetry", 11) ||
        !strnicmp(value, "-telemetry", 10) ||
        !stricmp(value, "--evidence-file") ||
        !stricmp(value, "-evidence-file")) {
      fprintf(stderr, "Telemetry is not built; configure ICCDEV_ENABLE_TELEMETRY=ON\n");
      return EXIT_FAILURE;
    }
#endif
    else {
      commandArgs.push_back(value);
    }
  }
  argc = (int)commandArgs.size();
  argv = commandArgs.data();

#ifdef ICCDEV_TELEMETRY
  if (argc == 2 && (!strcmp(argv[1], "-h") || !strcmp(argv[1], "--help"))) {
    Usage(stdout);
    return 0;
  }
  if (telemetryMode == icApplyTelemetryJsonl && telemetryFile.empty()) {
    fprintf(stderr, "--telemetry=jsonl requires --telemetry-file\n");
    return EXIT_FAILURE;
  }
  if (telemetryMode != icApplyTelemetryJsonl && !telemetryFile.empty()) {
    fprintf(stderr, "--telemetry-file requires --telemetry=jsonl\n");
    return EXIT_FAILURE;
  }
  if (!telemetryFile.empty() && !evidenceFile.empty() &&
      icOutputPathsAlias(telemetryFile.c_str(), evidenceFile.c_str())) {
    fprintf(stderr, "Telemetry and evidence files must be different\n");
    return EXIT_FAILURE;
  }
#endif

  if(argc<minargs) {
    // #2405: every prefix of 0..8 operands landed here, printed usage on stdout
    // and exited 0 -- nine distinct incomplete forms all reporting success.
    fprintf(stderr, "Missing arguments: expected at least %d, received %d.\n",
            minargs - 1, argc - 1);
    Usage(stderr);
    return EXIT_FAILURE;
  }

#ifdef ICCDEV_TELEMETRY
  if ((!telemetryFile.empty() &&
       icOutputPathsAlias(telemetryFile.c_str(), argv[1])) ||
      (!evidenceFile.empty() &&
       icOutputPathsAlias(evidenceFile.c_str(), argv[1]))) {
    fprintf(stderr, "Telemetry and evidence files must not alias the link output\n");
    return EXIT_FAILURE;
  }
#endif

  int nFirstTransform = 0;
  if (!ParseIntArg(argv[8], 0, 1, nFirstTransform)) {
    fprintf(stderr, "Invalid first_transform '%s': expected 0 or 1\n",
            icSanitizeConsoleText(argv[8]).c_str());
    return EXIT_FAILURE;
  }
  int nInterpVal = 0;
  if (!ParseIntArg(argv[9], 0, 1, nInterpVal)) {
    fprintf(stderr, "Invalid interp '%s': expected 0 (linear) or 1 (tetrahedral)\n",
            icSanitizeConsoleText(argv[9]).c_str());
    return EXIT_FAILURE;
  }

  if (!ValidateProfileSequenceArgs(argc, argv, minargs))
    return EXIT_FAILURE;

  int nNumProfiles = (argc - minargs) / 2;

  int nLinkType = 0;
  if (!ParseIntArg(argv[2], 0, 1, nLinkType)) {
    fprintf(stderr,
            "Invalid link_type '%s': expected 0 (Device Link) or 1 (.cube text file)\n",
            icSanitizeConsoleText(argv[2]).c_str());
    return 1;
  }

  ILinkWriter* pLinkWriter;
  if (nLinkType == 1) {
    pLinkWriter = new (std::nothrow) CCubeWriter();
  }
  else {
    pLinkWriter = new (std::nothrow) CDevLinkWriter();
  }

  if (!pLinkWriter) {
    printf("Unable to allocate writer\n");
    return -1;
  }

  LinkWriterPtr pWriter(pLinkWriter);

  pWriter->setFile(argv[1]);

  int nLutSize = 0;
  if (!ParseIntArg(argv[3], 2, 255, nLutSize)) {
    fprintf(stderr, "Invalid LUT size '%s': expected an integer between 2 and 255\n",
            icSanitizeConsoleText(argv[3]).c_str());
    return EXIT_FAILURE;
  }
  
  pWriter->setLutSize(nLutSize);

  int nOption = 0;
  if (nLinkType == 0) {
    if (!ParseIntArg(argv[4], 0, 1, nOption)) {
      fprintf(stderr,
              "Invalid option '%s': DeviceLink option must be 0 (v4) or 1 (v5)\n",
              icSanitizeConsoleText(argv[4]).c_str());
      return 1;
    }
  }
  else {
    if (!ParseIntArg(argv[4], 0, 20, nOption)) {
      fprintf(stderr,
              "Invalid option '%s': .cube precision must be between 0 and 20\n",
              icSanitizeConsoleText(argv[4]).c_str());
      return 1;
    }
  }
  pWriter->setOption(nOption);

  pWriter->setTitle(argv[5]);

  icFloatNumber loRange;
  icFloatNumber hiRange;
  if (!ParseFloatArg(argv[6], loRange) || !ParseFloatArg(argv[7], hiRange)) {
    fprintf(stderr, "Invalid input range: range_min and range_max must be finite numbers\n");
    return 1;
  }
  // Adobe Cube 1.0 section 5.4 limits both domain and table numbers.
  constexpr double cubeLimit = 1e37;
  if (nLinkType == 1 && (std::fabs(loRange) > cubeLimit || std::fabs(hiRange) > cubeLimit)) {
    fprintf(stderr, "Invalid cube input range: bounds must be within [-1e37, 1e37]\n");
    return EXIT_FAILURE;
  }
  icFloatNumber sizeRange = hiRange - loRange;
  PrintRangeDiagnostic(loRange, hiRange, sizeRange);
  if (!std::isfinite(sizeRange)) {
    fprintf(stderr, "Invalid input range: span must be finite\n");
    return 1;
  }

  // range_min/range_max bound the *input* domain the grid samples, not the
  // values stored in it. On each axis node 0 samples range_min
  // and the final node samples range_max, evenly spaced on every channel.
  //
  // Only finiteness was checked, so a zero-width range (every node sampling
  // the identical input, giving a link whose CLUT is a single constant
  // repeated) and a reversed range (the domain walked backwards) both wrote a
  // file and exited 0 -- QA cases 19 and 20 in #1781.
  //
  // Zero-width is degenerate on its own terms. Reversed is refused as well
  // because the QA table in #1781 records case 20, like case 19, as
  // "Fail - no early range rejection": the maintainer's stated expectation is
  // that an ordering violation is caught up front rather than spending a full
  // grid generation to produce a link nobody asked for. Requiring strictly
  // increasing bounds satisfies both.
  if (!(loRange < hiRange)) {
    fprintf(stderr,
            "Invalid input range: range_max (%g) must be greater than range_min (%g)\n",
            (double)hiRange, (double)loRange);
    return 1;
  }

  // Recording the input domain in the output is something only two of the
  // three writers can do: the .cube writer emits DOMAIN_MIN/DOMAIN_MAX lines,
  // and the V5 device-link branch attaches a CIccSingleSampledCurve spanning
  // [range_min, range_max]. The V4 branch of CDevLinkWriter::begin() writes
  // identity A-curves and never reads m_fMinInput/m_fMaxInput at all, so a V4
  // link built over a restricted range sampled that range while declaring the
  // usual [0,1] domain -- QA case 04 in #1781 produced exactly such a file and
  // reported success, because nothing about writing it fails. Refuse the
  // combination rather than emit a link whose declared domain is wrong; the
  // identical range on option 1 or link_type 1 is unaffected.
  if (nLinkType == 0 && nOption == 0 &&
      (loRange != 0.0f || hiRange != 1.0f)) {
    fprintf(stderr,
            "V4 device links cannot record a non-default input range; "
            "use option 1 (V5) or link_type 1 (.cube), or use range 0 1\n");
    return 1;
  }

  pWriter->setInputRange(loRange, hiRange);

  //Use the validated transform controls to construct the CMM.
  bool bFirstTransform = nFirstTransform != 0;
  icXformInterp nInterp = (nInterpVal == 0) ? icInterpLinear : icInterpTetrahedral;

  int nIntent, nType, nLuminance;

  //Allocate a CIccCmm to use to apply profiles. 
  //Let profiles determine starting and ending color spaces.
  //Third argument indicates that Input transform from first profile should be used.
  CIccCmm theCmm(icSigUnknownData, icSigUnknownData, bFirstTransform);
  
  //PCC profiles need to stay around until the CMM has been completely initialized to apply transforms.  
  //TheCmm doesn't own them so keep a list so they can be released when they aren't needed any more.
  IccProfilePtrList pccList;

  int i, nCount;
  bool bUseD2BxB2DxTags;
  icStatusCMM stat;       //status variable for CMM operations
  icCmmEnvSigMap sigMap;  //Keep track of CMM Environment for each profile
  bool bUseSubProfile;
  int nDeviceLinkIntent = -1;

  //Remaining arguments define a sequence of profiles to be applied.  
  //Add them to theCmm one at a time providing CMM environment variables and PCC overrides as provided.
  for(i = 0, nCount=minargs; i<nNumProfiles; i++, nCount+=2) {
    if (IsEnvArg(argv[nCount])) {  //check for -ENV: to allow for CMM Environment variables to be defined for next transform
      icSignature sig = icGetSigVal(argv[nCount]+5);
      icFloatNumber val;
      if (!ParseFloatArg(argv[nCount+1], val)) {
        fprintf(stderr,
                "Invalid environment value '%s' for %s: expected a finite number\n",
                icSanitizeConsoleText(argv[nCount+1]).c_str(),
                icSanitizeConsoleText(argv[nCount]).c_str());
        releasePccList(pccList);
        return 1;
      }

      sigMap[sig]=val;
    }
    else if (stricmp(argv[nCount], "-PCC")) { //Attach profile while ignoring -PCC (this are handled below as profiles are attached)
      bUseD2BxB2DxTags = true;
      if (!ParseIntArg(argv[nCount+1], INT_MIN, INT_MAX, nIntent)) {
        fprintf(stderr, "Invalid rendering intent '%s': expected an integer code\n",
                icSanitizeConsoleText(argv[nCount+1]).c_str());
        releasePccList(pccList);
        return 1;
      }
      // A negative code is not a documented form, but it was accepted whenever
      // the units digit was zero. The former decoder took abs() of the type,
      // and -110 % 10 is 0, so "-110" decoded exactly like "110" and
      // wrote a byte-identical device link.  The range test further down cannot
      // see it -- by the time it runs the value has already lost the sign, which
      // is why only "-3" and other non-zero units digits were ever refused.
      // Same gap and same remedy as CIccCfgProfileSequence::fromArgs()
      // (IccCmmConfig.cpp, #2190); refused here so the two tools agree (#2268).
      if (nIntent < 0) {
        fprintf(stderr,
                "Invalid rendering intent '%s': a negative intent code is not a valid form\n",
                icSanitizeConsoleText(argv[nCount+1]).c_str());
        releasePccList(pccList);
        return 1;
      }
      bUseSubProfile = (nIntent / 1000) > 0;
      nIntent = nIntent % 1000;
      nLuminance = nIntent / 100;
      nIntent = nIntent % 100;
      nType = nIntent / 10;
      nIntent = nIntent % 10;
      CIccProfile *pPccProfile = NULL;

      //Adjust type and hint information based on rendering intent
      CIccCreateXformHintManager Hint;
      switch(nType) {
      case 1:
        nType = 0;
        bUseD2BxB2DxTags = false;
        break;
      case 4:
        nType = 0;
        Hint.AddHint(new CIccApplyBPCHint());
        break;
      default:
        break;
      }
      
      // Only the upper bound is testable here.  nIntent is "value % 10" of a
      // value the guard above has already refused if negative, so it is 0..9 --
      // icPerceptual is 0, and a "nIntent < icPerceptual" term would be
      // constantly false.  That is the same dead comparison CodeQL raised as
      // #2357/#2358/#2359 against IccCmmConfig.cpp once #2261 added the sign
      // guard there, removed in #2267; adding the guard here without removing
      // this term would file the alert a second time (#2268).
      if (nIntent > (int)icAbsoluteColorimetric) {
        fprintf(stderr,
                "Invalid rendering intent '%s': decoded intent is out of range\n",
                icSanitizeConsoleText(argv[nCount+1]).c_str());
        releasePccList(pccList);
        return 1;
      }

      // A DeviceLink has one AToB0 transform and one header intent. Mixed base
      // intents cannot be represented truthfully by that profile structure
      // (ICC.1:2022 8.6; ICC.2:2023 8.6). Cube output has no such header and
      // continues to support mixed-intent transform chains.
      if (nLinkType == 0) {
        if (nDeviceLinkIntent < 0) {
          nDeviceLinkIntent = nIntent;
        }
        else if (nIntent != nDeviceLinkIntent) {
          fprintf(stderr,
                  "DeviceLink profiles require one base rendering intent for all stages; "
                  "expected %d but '%s' selects %d (use link_type 1 for a mixed-intent Cube)\n",
                  nDeviceLinkIntent,
                  icSanitizeConsoleText(argv[nCount+1]).c_str(), nIntent);
          releasePccList(pccList);
          return 1;
        }
      }
      
      // No transform-type range test here: neither bound can be crossed, and the
      // message this used to print was unreachable for every one of the 2^31
      // non-negative codes.  nType is "(value % 100) / 10" of a value
      // the sign guard above has already refused if negative, so it is 0..9 --
      // icXformLutMinimum is 0, and icXformLutMaximum is 0xD, four above the
      // largest tens digit the column can hold (#2270).
      //
      // The check read as live because the sibling decode in
      // CIccCfgProfileSequence::fromArgs() genuinely needs it: that one strips
      // "% 1000" rather than "% 100", so its hundreds column feeds nType and
      // "100".."130" really do select icXformLutSpectral..icXformLutNamedDevice
      // there, with "140" and up refused by the same comparison.  This tool
      // spends its hundreds column on nLuminance below instead, which is why the
      // four types above 9 have no spelling on THIS command line and why
      // widening the column here would silently redefine every code from 100 up.
      // Removed rather than widened for that reason (#2270 ruling).

      if (nLuminance) {
        Hint.AddHint(new CIccLuminanceMatchingHint());
      }

      // Use of following -PCC arg allows for profile connection conditions to be defined
      if (i+1<nNumProfiles && !stricmp(argv[nCount+2], "-PCC")) {  
        pPccProfile = OpenIccProfile(argv[nCount+3]);
        if (!pPccProfile) {
          printf("Unable to open Profile Connections Conditions from '%s'\n", icSanitizeConsoleText(argv[nCount+3]).c_str());
          // Free any -PCC profiles opened on earlier loop iterations (#1336).
          releasePccList(pccList);
          return -1;
        }
        //Keep track of pPccProfile for until after cmm.Begin is called
        pccList.push_back(pPccProfile);
      }

     
      //CMM Environment variables are passed in as a Hint to the Xform associated with the profile
      if (sigMap.size()>0) {
        Hint.AddHint(new CIccCmmEnvVarHint(sigMap));
      }

      // The writer opens the output only after this loop, so refuse an output that
      // is this profile or its -PCC profile while both are intact.  Same check as
      // iccApplyProfiles' OutputIsAnInput() (#2692).  Writing to the literal path
      // (#3054) makes this reachable for a non-ASCII name too: before, such an
      // output was renamed and so never matched an input.
      if (icOutputIsInput(argv[1], argv[nCount]) ||
          (i+1<nNumProfiles && !stricmp(argv[nCount+2], "-PCC") &&
           icOutputIsInput(argv[1], argv[nCount+3]))) {
        releasePccList(pccList);
        return -1;
      }

      std::unique_ptr<CIccProfile> profile(ReadIccProfile(argv[nCount], bUseSubProfile));
      if (profile && profile->m_Header.deviceClass == icSigNamedColorClass) {
        stat = icCmmStatUnsupportedProfileClass;
        fprintf(stderr, "Error - Unable to add '%s' to transform chain (status %d: %s)\n"
                        "Use iccApplyNamedCmm for NamedColor profiles.\n",
                icSanitizeConsoleText(argv[nCount]).c_str(), stat, CIccCmm::GetStatusText(stat));
        releasePccList(pccList);
        return -1;
      }

      // AddXform consumes the profile even on failure. Its next color transform
      // is a source transform only when the preceding one was an output (#3220).
      const bool reverseLink = profile && profile->m_Header.deviceClass == icSigLinkClass &&
                               !theCmm.IsLastOutPut() &&
                               (nType == icXformLutColor || nType == icXformLutColorimetric);
      stat = theCmm.AddXform(profile.release(), (icRenderingIntent)nIntent, nInterp, pPccProfile,
                             (icXformLutType)nType, bUseD2BxB2DxTags, &Hint);
      if (stat) {
        if (stat == icCmmStatBadSpaceLink && reverseLink) {
          fprintf(stderr, "Error - Unable to add '%s' to transform chain (status %d)\n"
                          "A DeviceLink can only be applied in the source direction.\n",
                  icSanitizeConsoleText(argv[nCount]).c_str(), stat);
        }
        else {
          printf("Error - Unable to add '%s' to transform chain (status %d: %s)\n",
                 icSanitizeConsoleText(argv[nCount]).c_str(), stat, CIccCmm::GetStatusText(stat));
          if (stat == icCmmStatBadSpaceLink && theCmm.GetNumXforms()) {
            printf("The profile's color spaces do not connect with the previous transform in the chain.\n");
          }
        }
        releasePccList(pccList);
        return -1;
      }
      sigMap.clear();

    }
  }

  if (nLinkType == 0) {
    pWriter->setRenderingIntent((icRenderingIntent)nDeviceLinkIntent);
  }

  //All profiles have been added to CMM.  Tell CMM that we are ready to begin applying colors/pixels
  if((stat=theCmm.Begin())) {
    // Begin() walks the assembled xform list and connects/optimizes the
    // transforms; it is where cross-profile incompatibilities that AddXform
    // could not see (PCS conversion setup, connection conditions) surface.
    // Decode the status code into text (issue #1322 follow-through) instead
    // of printing a bare number.
    printf("Error - Unable to begin profile application (status %d: %s) - Possibly invalid or incompatible profiles\n", stat, CIccCmm::GetStatusText(stat));
    // Begin() failed after the chain was assembled; the -PCC profiles are still
    // tool-owned at this point, so release them rather than leak them (#1336).
    releasePccList(pccList);
    return -1;
  }

  //Now that Begin() has consumed the connection conditions we can release the
  //-PCC profile nodes.
  releasePccList(pccList);

  //Get and validate the source color space from the Cmm.
  icColorSpaceSignature SrcspaceSig = theCmm.GetSourceSpace();
  int nSrcSamples = icGetSpaceSamples(SrcspaceSig);

  //Get and validate the destination color space from theCmm.
  icColorSpaceSignature DestspaceSig = theCmm.GetDestSpace();
  int nDestSamples = icGetSpaceSamples(DestspaceSig);

  if (nSrcSamples <= 0 || nDestSamples <= 0) {
    printf("Invalid CMM channel count: source samples=%d destination samples=%d\n", nSrcSamples, nDestSamples);
    return 1;
  }

  // The channel counts and the grid capacity are both settled here, before
  // pWriter->begin() -- which is what actually builds the CLUT. Previously
  // begin() ran first and the capacity check second, so the tool allocated the
  // CLUT and only afterwards decided the grid was too large; on the path where
  // CIccCLUT::Init refused the grid, begin() had already handed the writer a
  // NULL data pointer to fill (#1781). Checking first means begin() is never
  // given a grid it cannot represent, and the caller still gets the specific
  // "LUT size too large" wording instead of begin()'s generic failure.
  icUInt64Number nLutNodes = 0;
  if (!IccLinkGridFits(nLutSize, nSrcSamples, nDestSamples, nLutNodes)) {
    printf("LUT size too large\n");
    return -1;
  }
  const size_t lutCount = (size_t)nLutNodes;
#ifdef ICCDEV_TELEMETRY
  // Include grid setup on every backend, including GPU initialization and uploads.
  CIccApplyToolTelemetry telemetry;
#endif
  // Opt-in native Apple arm64 builds use the ordinary CMM's bulk entry point.
  // Other hosts retain single-node evaluation unless a grid backend is requested.
#if defined(ICCDEV_LOCAL_PACKED_CPU) && defined(__APPLE__) && defined(__aarch64__)
  constexpr bool useNativeBlocks = true;
  const size_t channels = static_cast<size_t>(nSrcSamples) + nDestSamples;
  size_t blockSize = std::min(lutCount, std::max<size_t>(1, 65536 / (sizeof(icFloatNumber) * channels)));
#else
  constexpr bool useNativeBlocks = false;
  size_t blockSize = 1;
#endif
  CIccCmm *gridCmm = &theCmm;

  // Use the same axis on CPU and GPU. Multiplying a float span by an index
  // can overflow before division. Pin both endpoints even under cancellation.
  std::vector<icFloatNumber> axis(nLutSize);
  axis[0] = loRange;
  const int last = nLutSize - 1;
  for (int j = 1; j < last; ++j)
    axis[j] = (icFloatNumber)(loRange + ((double)hiRange - loRange) * j / last);
  axis[last] = hiRange;

#ifdef ICCDEV_LOCAL_PACKED_GPU
  PackedGpu gpu;
  std::unique_ptr<CIccThreadedCmm> threadedGrid;
  std::string gpuError;
  if (gpuGrid || gridThreads) {
    int plainIntent;
    PackedGpuTable table{};
    if (nLinkType != 0 || nOption != 1 || !bFirstTransform ||
        nInterp != icInterpLinear || nNumProfiles != 1 ||
        !ParseIntArg(argv[minargs + 1], 0, 1, plainIntent) ||
        !GetPackedGpuTable(theCmm, table)) {
      fprintf(stderr, "Grid processing requires V5 output and one forward RGB-to-8CLR input DeviceLink "
                      "with a single uniform trilinear CLUT in A2B0 mpet, intent 0 or 1\n");
      return EXIT_FAILURE;
    }
    blockSize = std::min<size_t>(65536, lutCount);
    if (gpuGrid) {
      if (!NativeGridArithmeticMatches<8>()) {
        fprintf(stderr, "--gpu-grid requires matching CPU and GPU trilinear rounding. "
                        "Omit --gpu-grid to use the CPU CMM.\n");
        return EXIT_FAILURE;
      }
      if (!gpu.PrepareGrid(table.values, table.grid, blockSize, axis.data(),
                           static_cast<unsigned>(nLutSize), gpuError)) {
        fprintf(stderr, "GPU grid setup failed: %s\n", gpuError.c_str());
        return EXIT_FAILURE;
      }
      gridCmm = nullptr;
    }
    else {
      threadedGrid.reset(CIccThreadedCmm::Attach(&theCmm, gridThreads, false));
      if (!threadedGrid) {
        fprintf(stderr, "Unable to initialize threaded grid CMM\n");
        return EXIT_FAILURE;
      }
      gridCmm = threadedGrid.get();
    }
  }
#endif
  std::unique_ptr<icFloatNumber[]> blockSrc;
  if (gridCmm)
    blockSrc.reset(new (std::nothrow) icFloatNumber[blockSize * nSrcSamples]);
  std::unique_ptr<icFloatNumber[]> blockDst(new (std::nothrow) icFloatNumber[blockSize * nDestSamples]);
  if (!blockDst || (gridCmm && !blockSrc)) {
    fprintf(stderr, "Unable to allocate grid buffers\n");
    return EXIT_FAILURE;
  }

#ifdef ICCDEV_TELEMETRY
  telemetry.m_mode = telemetryMode;
  if (telemetryMode == icApplyTelemetryJsonl && !telemetry.Open(telemetryFile))
    return EXIT_FAILURE;
  if (telemetryMode == icApplyTelemetryJsonl &&
      icOutputPathsAlias(telemetryFile.c_str(), argv[1])) {
    fprintf(stderr, "Telemetry file aliases link output\n");
    return EXIT_FAILURE;
  }

  const std::string linkOutput = argv[1];
  const std::string linkType = nLinkType == 0 ? "device_link" : "cube";
  const std::string runStartedFields =
    "\"tool\":\"iccApplyToLink\",\"output\":" +
    CIccApplyToolTelemetry::JsonString(linkOutput) +
    ",\"link_type\":" + CIccApplyToolTelemetry::JsonString(linkType) +
    ",\"grid_size\":" + std::to_string(nLutSize) +
    ",\"profile_argument_pairs\":" + std::to_string(nNumProfiles);
  if (!telemetry.Emit("run_started", runStartedFields))
    return EXIT_FAILURE;
  if (telemetryMode == icApplyTelemetryHuman) {
    fprintf(stderr, "[%s] iccApplyToLink: started output=%s link_type=%s grid_size=%d\n",
            CIccApplyToolTelemetry::TimestampUtc().c_str(),
            icSanitizeConsoleText(linkOutput.c_str()).c_str(), linkType.c_str(),
            nLutSize);
  }
#endif

#ifdef ICCDEV_TELEMETRY
  const std::string transformReadyFields =
    "\"source_samples\":" + std::to_string(nSrcSamples) +
    ",\"destination_samples\":" + std::to_string(nDestSamples) +
    ",\"grid_size\":" + std::to_string(nLutSize) +
    ",\"grid_nodes\":" + std::to_string(nLutNodes) +
    ",\"input_range_min\":" + std::to_string(loRange) +
    ",\"input_range_max\":" + std::to_string(hiRange);
  if (!telemetry.Emit("transform_ready", transformReadyFields))
    return EXIT_FAILURE;
  if (telemetryMode == icApplyTelemetryHuman) {
    fprintf(stderr,
            "[%s] iccApplyToLink: transform ready source_samples=%d destination_samples=%d grid_nodes=%llu\n",
            CIccApplyToolTelemetry::TimestampUtc().c_str(),
            nSrcSamples, nDestSamples, (unsigned long long)nLutNodes);
  }
#endif

  if (!pWriter->begin(theCmm)) {
    printf("Unable to begin writing LUT\n");
#ifdef ICCDEV_TELEMETRY
    telemetry.Emit("run_failed",
                   "\"status\":\"tool_failure\",\"reason\":\"unable_to_begin_writing_lut\"");
#endif
    return EXIT_FAILURE;
  }

  // Avoid vector(size, value) here: libstdc++ 15's fill_n countdown trips
  // -fsanitize=integer on its internal unsigned zero-crossing.
  std::vector<int> idx;
  idx.reserve(nSrcSamples);
  for (int si = 0; si < nSrcSamples; si++)
    idx.push_back(0);

  // A .cube varies red first. An ICC CLUT varies its last input channel first.
  const int firstChannel = nLinkType == 1 ? 0 : nSrcSamples - 1;
  const int channelStep = nLinkType == 1 ? 1 : -1;
  const int endChannel = nLinkType == 1 ? nSrcSamples : -1;
  int lastPer = -1;
#ifdef ICCDEV_TELEMETRY
  double lastHumanProgressMs = -1000;
#endif

  auto nextInput = [&](icFloatNumber *src) {
    for (int j = 0; j < nSrcSamples; j++)
      src[j] = axis[idx[j]];
    for (int j = firstChannel; j != endChannel; j += channelStep) {
      if (++idx[j] < nLutSize)
        break;
      idx[j] = 0;
    }
  };

  auto reportNode = [&](size_t c) {
#ifdef ICCDEV_TELEMETRY
    if (telemetryMode == icApplyTelemetryHuman) {
      const double elapsedMs = telemetry.ElapsedMs();
      if (c == 0 || c + 1 == lutCount || elapsedMs - lastHumanProgressMs >= 1000) {
        fprintf(stderr, "[%s] iccApplyToLink: progress nodes=%zu/%zu percent=%d elapsed_ms=%.6f\n",
                CIccApplyToolTelemetry::TimestampUtc().c_str(), c + 1, lutCount,
                GetProgressPercent(c + 1, lutCount), elapsedMs);
        lastHumanProgressMs = elapsedMs;
      }
    }
    else
#endif
    {
      const int curPer = GetProgressPercent(c + 1, lutCount);
      if (curPer != lastPer) {
        printf("\r%d%%", curPer);
        fflush(stdout);
        lastPer = curPer;
      }
    }
  };

  auto writeNodes = [&](size_t first, size_t count) {
    if (stat != icCmmStatOk) {
      fprintf(stderr, "%sTransform failed at LUT %s %zu (status %d: %s)\n",
              lastPer >= 0 ? "\n" : "", count == 1 ? "node" : "block starting at node",
              first + 1, stat, CIccCmm::GetStatusText(stat));
#ifdef ICCDEV_TELEMETRY
      telemetry.Emit("run_failed", "\"status\":\"tool_failure\",\"reason\":\"apply_failed\"");
#endif
      return false;
    }
    // A calculator can return a non-real channel even on successful Apply.
    // Never serialize it or silently replace it with a different colour.
    for (size_t node = 0; node < count; ++node) {
      for (int channel = 0; channel < nDestSamples; ++channel) {
        const icFloatNumber value = blockDst[node * nDestSamples + channel];
        if (!std::isfinite(value)) {
          fprintf(stderr, "%sNon-finite LUT sample at node %zu, output channel %d\n",
                  lastPer >= 0 ? "\n" : "", first + node + 1, channel + 1);
#ifdef ICCDEV_TELEMETRY
          telemetry.Emit("run_failed", "\"status\":\"tool_failure\",\"reason\":\"non_finite_sample\"");
#endif
          return false;
        }
        if (nLinkType == 1 && std::fabs(value) > cubeLimit) {
          fprintf(stderr, "%sOut-of-range cube output at node %zu of %zu, channel %d\n",
                  lastPer >= 0 ? "\n" : "", first + node + 1, lutCount, channel + 1);
#ifdef ICCDEV_TELEMETRY
          telemetry.Emit("run_failed", "\"status\":\"tool_failure\",\"reason\":\"cube_output_out_of_range\"");
#endif
          return false;
        }
      }
    }
    pWriter->setNextNodes(blockDst.get(), count);
    return true;
  };

  if (!useNativeBlocks && blockSize == 1) {
    for (size_t c = 0; c < lutCount; c++) {
      nextInput(blockSrc.get());
      stat = theCmm.Apply(blockDst.get(), blockSrc.get());
      if (!writeNodes(c, 1))
        return EXIT_FAILURE;
      reportNode(c);
    }
  }
  else {
    for (size_t first = 0; first < lutCount; ) {
      const size_t count = std::min(blockSize, lutCount - first);
#ifdef ICCDEV_LOCAL_PACKED_GPU
      if (gpuGrid) {
        if (!gpu.ApplyGrid(blockDst.get(), first, count, gpuError)) {
          fprintf(stderr, "GPU grid generation failed: %s\n", gpuError.c_str());
          return EXIT_FAILURE;
        }
      }
      else
#endif
      {
        for (size_t node = 0; node < count; node++)
          nextInput(blockSrc.get() + node * nSrcSamples);
        stat = gridCmm->Apply(blockDst.get(), blockSrc.get(), static_cast<icUInt32Number>(count));
      }
      if (!writeNodes(first, count))
        return EXIT_FAILURE;
      for (size_t c = first; c < first + count; c++)
        reportNode(c);
      first += count;
    }
  }
  if (pWriter->finish(theCmm)) {
    printf("%sLUT successfully written to '%s'\n",
#ifdef ICCDEV_TELEMETRY
           telemetryMode == icApplyTelemetryHuman ? "" : "\n",
#else
           "\n",
#endif
           icSanitizeConsoleText(argv[1]).c_str());
  }
  else {
    printf("%sUnable to write LUT to '%s'\n",
#ifdef ICCDEV_TELEMETRY
           telemetryMode == icApplyTelemetryHuman ? "" : "\n",
#else
           "\n",
#endif
           icSanitizeConsoleText(argv[1]).c_str());
#ifdef ICCDEV_TELEMETRY
    telemetry.Emit("run_failed",
                   "\"status\":\"tool_failure\",\"reason\":\"unable_to_write_lut\"");
#endif
    return -1;
  }

#ifdef ICCDEV_TELEMETRY
  const double elapsedMs = telemetry.ElapsedMs();
  const double throughputNodesPerSecond =
    elapsedMs > 0 ? (double)nLutNodes * 1000.0 / elapsedMs : 0.0;
  const std::string completedFields =
    "\"status\":\"success\",\"output\":" +
    CIccApplyToolTelemetry::JsonString(linkOutput) +
    ",\"link_type\":" + CIccApplyToolTelemetry::JsonString(linkType) +
    ",\"grid_size\":" + std::to_string(nLutSize) +
    ",\"grid_nodes\":" + std::to_string(nLutNodes) +
    ",\"elapsed_ms\":" + std::to_string(elapsedMs) +
    ",\"throughput_nodes_per_second\":" + std::to_string(throughputNodesPerSecond);
  if (!evidenceFile.empty() && !telemetry.WriteEvidence(evidenceFile, completedFields)) {
    telemetry.Emit("run_failed",
                   "\"status\":\"tool_failure\",\"reason\":\"evidence_write_failed\"");
    return EXIT_FAILURE;
  }
  if (!telemetry.Emit("run_completed", completedFields))
    return EXIT_FAILURE;
  if (telemetryMode == icApplyTelemetryHuman) {
    fprintf(stderr,
            "[%s] iccApplyToLink: completed output=%s grid_nodes=%llu elapsed_ms=%.6f throughput_nodes_per_second=%.3f\n",
            CIccApplyToolTelemetry::TimestampUtc().c_str(),
            icSanitizeConsoleText(linkOutput.c_str()).c_str(),
            (unsigned long long)nLutNodes, elapsedMs, throughputNodesPerSecond);
  }
#endif

  return 0;
}
