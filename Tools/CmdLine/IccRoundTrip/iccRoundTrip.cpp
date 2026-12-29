/*
    File:       iccRoundTrip.cpp

    Contains:   Console app to parse and display profile round-trip statistics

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
// -Initial implementation by Max Derhak 10-1-2007
//
//////////////////////////////////////////////////////////////////////


#include <cstdio>
#include <cerrno>
#include <climits>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <memory>
#include "IccProfile.h"
#include "IccUtil.h"
#include "IccEval.h"
#include "IccPrmg.h"
#include "IccProfLibVer.h"
#include "IccFileUtil.h"
#ifdef ICCDEV_LOCAL_PACKED_GPU
#include "../IccApplyProfiles/PackedGpu.h"
#include "../IccApplyProfiles/PackedGpuProfile.h"
#include "IccTagLut.h"
#include <algorithm>
#include <vector>
#endif

class CIccMinMaxEval : public CIccEvalCompare
{
public:
  CIccMinMaxEval();

  void Compare(icFloatNumber *pixel, icFloatNumber *deviceLab, icFloatNumber *lab1, icFloatNumber *lab2);

  icFloatNumber GetMean1() { if (num1 == 0.0) return 0.0; return sum1 / num1; }
  icFloatNumber GetMean2() { if (num2 == 0.0) return 0.0; else return sum2 / num2; }

  icFloatNumber minDE1, minDE2;
  icFloatNumber maxDE1, maxDE2;
  icUInt32Number num3, m_nTotal;

  icFloatNumber maxLab1[3], maxLab2[3];

protected:

  icFloatNumber sum1, sum2;
  icFloatNumber num1, num2;
};

CIccMinMaxEval::CIccMinMaxEval()
{
  minDE1 = minDE2 = 10000;
  maxDE1 = maxDE2 = -1;
  sum1 = sum2 = 0;
  num1 = num2 = 0.0;
  num3 = m_nTotal = 0;

  memset(&maxLab1[0], 0, sizeof(maxLab1));
  memset(&maxLab2[0], 0, sizeof(maxLab2));
}

void CIccMinMaxEval::Compare(icFloatNumber * /*pixel*/, icFloatNumber *deviceLab, icFloatNumber *lab1, icFloatNumber *lab2)
{
  icFloatNumber DE1 = icDeltaE(deviceLab, lab1);
  icFloatNumber DE2 = icDeltaE(lab1, lab2);

  if (DE1<minDE1) {
    minDE1 = DE1;
  }

  if (DE1>maxDE1) {
    maxDE1 = DE1;
    memcpy(&maxLab1[0], deviceLab, sizeof(maxLab1));
  }

  if (DE2<minDE2) {
    minDE2 = DE2;
  }

  if (DE2>maxDE2) {
    maxDE2 = DE2;
    memcpy(&maxLab2[0], deviceLab, sizeof(maxLab2));
  }

  if(DE2 <= 1.0)
    num3 += 1;

  sum1 += DE1;
  num1 += 1.0;

  sum2 += DE2;
  num2 += 1.0;

  m_nTotal += 1;
}

#ifdef ICCDEV_LOCAL_PACKED_GPU
// The native CMM must resolve to just the two RGB/Lab lut8 transforms. Other
// profile stages, PCS adjustments and other intents require different kernels.
class RoundTripLutCheck : public IXformIterator {
public:
  explicit RoundTripLutCheck(bool firstIsInput) : m_input(firstIsInput) {}
  void iterate(const CIccXform *xform) override {
    if (!xform || xform->GetXformType() != icXformType3DLut ||
        xform->UseLegacyPCS() || xform->NeedsSrcPcsAdjust() || xform->NeedsDstPcsAdjust() ||
        xform->IsInput() != m_input ||
        xform->GetSrcSpace() != (m_input ? icSigRgbData : icSigLabData) ||
        xform->GetDstSpace() != (m_input ? icSigLabData : icSigRgbData))
      m_valid = false;
    m_input = !m_input;
  }
  bool Valid() const { return m_valid; }

private:
  bool m_input;
  bool m_valid = true;
};

static CIccCLUT *GetRoundTripClut(CIccProfile &profile, bool forward)
{
  const icTagSignature base = forward ? icSigAToB0Tag : icSigBToA0Tag;
  CIccTag *tag = profile.FindTag(base + icRelativeColorimetric);
  if (!tag) {
    if (forward && profile.FindTag(base + icAbsoluteColorimetric))
      return nullptr;
    tag = profile.FindTag(base);
  }
  if (!tag || tag->GetType() != icSigLut8Type)
    return nullptr;
  auto *lut = static_cast<CIccTagLut8 *>(tag);
  if (lut->InputChannels() != 3 || lut->OutputChannels() != 3 ||
      (lut->GetMatrix() && !lut->GetMatrix()->IsIdentity()) || lut->GetCurvesM())
    return nullptr;
  for (LPIccCurve *curves : {lut->GetCurvesA(), lut->GetCurvesB()}) {
    for (unsigned c = 0; c < 3; c++) {
      if (!curves || !curves[c])
        return nullptr;
      curves[c]->Begin();
      if (!curves[c]->IsIdentity())
        return nullptr;
    }
  }
  CIccCLUT *clut = lut->GetCLUT();
  if (!clut || !clut->Begin() || clut->GetInputDim() != 3 || clut->GetOutputChannels() != 3)
    return nullptr;
  const unsigned n = clut->GridPoints();
  if (n < 2 || clut->GridPoint(1) != n || clut->GridPoint(2) != n ||
      clut->NumPoints() != n*n*n)
    return nullptr;
  return clut;
}

static bool EvaluateGpuGrid(const char *path, icRenderingIntent intent, bool useMpe,
                            CIccMinMaxEval &eval, CIccPRMG &prmg, std::string &error)
{
  std::unique_ptr<CIccProfile> profile(ReadIccProfile(path));
  if (!profile) {
    error = "unable to read ICC profile";
    return false;
  }
  if (intent != icRelativeColorimetric || useMpe ||
      profile->m_Header.deviceClass != icSigDisplayClass ||
      profile->m_Header.colorSpace != icSigRgbData || profile->m_Header.pcs != icSigLabData ||
      (profile->m_Header.version >> 24) != 2) {
    error = "requires a v2 RGB/Lab display profile, relative intent and colorimetric tags";
    return false;
  }
  CIccCmm devToLab(icSigUnknownData, icSigLabData);
  CIccCmm labToDevToLab(icSigLabData, icSigLabData, false);
  auto attach = [&](CIccCmm &cmm) {
    return cmm.AddXform(*profile, intent, icInterpLinear, nullptr, icXformLutColorimetric,
                        false) == icCmmStatOk;
  };
  if (!attach(devToLab) || !attach(labToDevToLab) || !attach(labToDevToLab) ||
      devToLab.Begin() != icCmmStatOk || labToDevToLab.Begin() != icCmmStatOk ||
      devToLab.GetNumXforms() != 1 || labToDevToLab.GetNumXforms() != 2) {
    error = "expected native RGB-to-Lab and Lab-to-RGB-to-Lab chains without extra PCS steps";
    return false;
  }
  RoundTripLutCheck single(true), pair(false);
  devToLab.IterateXforms(&single);
  labToDevToLab.IterateXforms(&pair);
  if (!single.Valid() || !pair.Valid()) {
    error = "native graph contains an unsupported transform or conversion";
    return false;
  }
  CIccCLUT *forward = GetRoundTripClut(*profile, true);
  CIccCLUT *reverse = GetRoundTripClut(*profile, false);
  if (!forward || !reverse) {
    error = "requires two cubic lut8Type tables with identity curves and matrix";
    return false;
  }
  if (!NativeGridArithmeticMatches<3>()) {
    error = "requires matching CPU and GPU trilinear rounding. Omit --gpu-grid to use the CPU CMM.";
    return false;
  }

  // Use the exact floating-point PRMG enumeration and public gamut predicate
  // from IccPrmg.cpp. The 0.01f increments do not land on exact hundredths.
  std::vector<float> pcs;
  for (float l = 0; l <= 1; l += 0.01f) {
    for (float a = 0; a <= 1; a += 0.01f) {
      for (float b = 0; b <= 1; b += 0.01f) {
        float lab[] = {l, a, b};
        icLabFromPcs(lab);
        if (prmg.InGamut(lab))
          pcs.insert(pcs.end(), {l, a, b});
      }
    }
  }
  // IccEval.cpp selects 33 samples per axis for RGB. These exact binary
  // fractions preserve its traversal order and its first-wins maximum ties.
  constexpr size_t gridPixels = 33*33*33;
  std::vector<float> device(gridPixels * 3);
  size_t pos = 0;
  for (unsigned r = 0; r <= 32; r++) {
    for (unsigned g = 0; g <= 32; g++) {
      for (unsigned b = 0; b <= 32; b++) {
        device[pos++] = r / 32.0f;
        device[pos++] = g / 32.0f;
        device[pos++] = b / 32.0f;
      }
    }
  }

  const size_t capacity = std::max(gridPixels, pcs.size() / 3);
  PackedGpu gpu;
  auto apply = [&](CIccCLUT *table, const std::vector<float> &src, std::vector<float> &dst) {
    dst.resize(src.size());
    return gpu.PrepareFloat(table->GetData(0), table->GridPoints(), 3, capacity, error) &&
           gpu.ApplyFloat(src.data(), dst.data(), src.size() / 3, error);
  };
  std::vector<float> original, once, twice, scratch;
  if (!apply(forward, device, original) ||
      !apply(reverse, original, scratch) || !apply(forward, scratch, once) ||
      !apply(reverse, once, scratch) || !apply(forward, scratch, twice))
    return false;
  for (size_t i = 0; i < original.size(); i += 3) {
    icLabFromPcs(&original[i]);
    icLabFromPcs(&once[i]);
    icLabFromPcs(&twice[i]);
    eval.Compare(&device[i], &original[i], &once[i], &twice[i]);
  }

  if (!apply(reverse, pcs, scratch) || !apply(forward, scratch, once))
    return false;
  // Relative colorimetric has no implied perceptual reference medium gamut.
  for (size_t i = 0; i < pcs.size(); i += 3) {
    icLabFromPcs(&pcs[i]);
    icLabFromPcs(&once[i]);
    const float dE = icDeltaE(&pcs[i], &once[i]);
    ++prmg.m_nTotal;
    prmg.m_nDE1 += dE <= 1.0f;
    prmg.m_nDE2 += dE <= 2.0f;
    prmg.m_nDE3 += dE <= 3.0f;
    prmg.m_nDE5 += dE <= 5.0f;
    prmg.m_nDE10 += dE <= 10.0f;
  }
  fprintf(stderr, "GPU round trip: %u context, %u program(s), %u table uploads, "
          "%zu device samples, %u PRMG samples\n", gpu.ContextCount(), gpu.ProgramCount(),
          gpu.TableUploadCount(), gridPixels, (unsigned)prmg.m_nTotal);
  return true;
}
#endif

static void PrintUsage()
{
  printf("Usage: iccRoundTrip profile {rendering_intent=1 {use_mpe=0}}\n");
#ifdef ICCDEV_LOCAL_PACKED_GPU
  printf("  --gpu-grid before the profile evaluates v2 RGB/Lab lut8 grids with %s (intent=1, use_mpe=0).\n",
         ICCDEV_GRID_BACKEND_NAME);
#endif
  printf("Built with IccProfLib version " ICCPROFLIBVER "\n");
  printf("  where rendering_intent is (0=perceptual, 1=relative, 2=saturation, 3=absolute)\n");
  printf("  where use_mpe is (0=colorimetric tags, 1=MPE/color tags)\n");
}

static bool ParseIntArg(const char *arg, int minValue, int maxValue, int &value)
{
  char *end = NULL;
  long parsed;

  if (!arg || !*arg || minValue > maxValue)
    return false;

  errno = 0;
  parsed = strtol(arg, &end, 10);

  if (errno == ERANGE || end == arg || *end != '\0' ||
      parsed < (long)minValue || parsed > (long)maxValue) {
    return false;
  }

  value = (int)parsed;
  return true;
}

int main(int argc, char* argv[])
{
#ifdef ICCDEV_LOCAL_PACKED_GPU
  const bool gpuGrid = argc > 1 && !strcmp(argv[1], "--gpu-grid");
  if (gpuGrid) {
    if (argc == 2) {
      PrintUsage();
      return EXIT_FAILURE;
    }
    argc--;
    argv++;
  }
#else
  if (argc > 1 && !strcmp(argv[1], "--gpu-grid")) {
    fprintf(stderr, "--gpu-grid requires ICCDEV_LOCAL_PACKED_GPU=ON on Windows or Linux\n");
    return EXIT_FAILURE;
  }
#endif
  if (argc <= 1) {
    PrintUsage();
    return 0;
  }

  if (!strcmp(argv[1], "-h") || !strcmp(argv[1], "--help")) {
    PrintUsage();
    return 0;
  }

  if (argc > 4) {
    printf("Unexpected extra argument: '%s'\n",
           icSanitizeConsoleText(argv[4]).c_str());
    PrintUsage();
    return 1;
  }

  // #2414: the profile path is echoed by the failure paths and by the report header,
  // so a path carrying terminal control sequences reached the console verbatim
  // (#2406).  EvaluateProfile() still receives the real path.
  std::string srcName = icSanitizeConsoleText(argv[1]);

  icRenderingIntent nIntent = icRelativeColorimetric;
  bool nUseMPE = false;

  if (argc>2) {
    int temp = 0;
    if (!ParseIntArg(argv[2], (int)icPerceptual, (int)icAbsoluteColorimetric, temp)) {
      printf("Invalid rendering_intent: '%s'\n",
             icSanitizeConsoleText(argv[2]).c_str());
      PrintUsage();
      return 1;
    }
    nIntent = (icRenderingIntent)temp;
    
    if (argc > 3) {
      int tempUseMPE = 0;
      if (!ParseIntArg(argv[3], 0, 1, tempUseMPE)) {
        printf("Invalid use_mpe: '%s'\n",
               icSanitizeConsoleText(argv[3]).c_str());
        PrintUsage();
        return 1;
      }
      nUseMPE = tempUseMPE != 0;
    }
  }

  CIccMinMaxEval eval;

  std::unique_ptr<CIccProfile> profile;
  CIccPRMG prmg;
  icStatusCMM stat = icCmmStatOk;
#ifdef ICCDEV_LOCAL_PACKED_GPU
  if (gpuGrid) {
    std::string error;
    bool ok = false;
    try {
      ok = EvaluateGpuGrid(argv[1], nIntent, nUseMPE, eval, prmg, error);
    }
    catch (const std::bad_alloc &) {
      fprintf(stderr, "GPU round trip: unable to allocate evaluation buffers\n");
      return EXIT_FAILURE;
    }
    if (!ok) {
      fprintf(stderr, "GPU round trip: %s\n", error.c_str());
      return EXIT_FAILURE;
    }
  }
  else
#endif
  {
    profile.reset(ReadIccProfile(argv[1]));
    stat = eval.EvaluateProfile(profile.get(), 0, nIntent, icInterpLinear, nUseMPE);
  }

  if (stat!=icCmmStatOk) {
    // ICC.1 8.3.2 allows a forward-only LUT input profile. Check after
    // evaluation so that a working matrix/TRC inverse still takes priority.
    if (stat == icCmmStatProfileMissingTag && profile &&
        profile->m_Header.deviceClass == icSigInputClass &&
        profile->HasDeviceToPcsTransform() && !profile->HasPcsToDeviceTransform()) {
      printf("Unable to perform round trip on '%s': input profile has no reverse "
             "PCS-to-device transform (B2A or B2D)\n", srcName.c_str());
      return 1;
    }
    // Decode the status so callers can tell an outright failure (e.g. an
    // unreadable profile) from a deliberate refusal such as "Too many samples
    // used", which guards the round trip against wide device spaces (#1405).
    printf("Unable to perform round trip on '%s': %s\n", srcName.c_str(),
           CIccCmm::GetStatusText(stat));
    if (stat == icCmmStatTooManySamples) {
      return 0;
    }
    return -1;
  }

  profile.reset();
#ifdef ICCDEV_LOCAL_PACKED_GPU
  if (!gpuGrid)
#endif
    stat = prmg.EvaluateProfile(argv[1], nIntent, icInterpLinear, nUseMPE);
  bool prmgOk = stat == icCmmStatOk;
  const char *prmgStatus = CIccCmm::GetStatusText(stat);

  CIccInfo info;

  printf("Profile:          '%s'\n", srcName.c_str());
  printf("Rendering Intent: %s\n", info.GetRenderingIntentName(nIntent));
  if (prmgOk) {
    printf("Specified Gamut:  %s\n", prmg.m_bPrmgImplied ? "Perceptual Reference Medium Gamut" : "Not Specified");
  }
  else {
    printf("Specified Gamut:  Not evaluated (%s)\n", prmgStatus);
  }

  printf("\nRound Trip 1\n");
  printf(  "------------\n");
  printf("Min DeltaE:    %8.2" ICFLOATSFX "\n", eval.minDE1);
  printf("Mean DeltaE:   %8.2" ICFLOATSFX "\n", eval.GetMean1());
  printf("Max DeltaE:    %8.2" ICFLOATSFX "\n\n", eval.maxDE1);

  printf("Max L, a, b:   " ICFLOATFMT ", " ICFLOATFMT ", " ICFLOATFMT "\n", eval.maxLab1[0], eval.maxLab1[1], eval.maxLab1[2]);

  printf("\nRound Trip 2\n");
  printf(  "------------\n");
  printf("Min DeltaE:    %8.2" ICFLOATSFX "\n", eval.minDE2);
  printf("Mean DeltaE:   %8.2" ICFLOATSFX "\n", eval.GetMean2());
  printf("Max DeltaE:    %8.2" ICFLOATSFX "\n\n", eval.maxDE2);

  printf("Max L, a, b:   " ICFLOATFMT ", " ICFLOATFMT ", " ICFLOATFMT "\n", eval.maxLab2[0], eval.maxLab2[1], eval.maxLab2[2]);

  if (prmgOk && prmg.m_nTotal) {
    printf("\nPRMG Interoperability - Round Trip Results\n");
    printf(  "------------------------------------------------------\n");
    
    float scaling = 100.0f / (float)prmg.m_nTotal;
    printf("DE <= 1.0 (%8u): %5.1f%%\n", (unsigned int) prmg.m_nDE1, scaling*(float)prmg.m_nDE1);
    printf("DE <= 2.0 (%8u): %5.1f%%\n", (unsigned int) prmg.m_nDE2, scaling*(float)prmg.m_nDE2);
    printf("DE <= 3.0 (%8u): %5.1f%%\n", (unsigned int) prmg.m_nDE3, scaling*(float)prmg.m_nDE3);
    printf("DE <= 5.0 (%8u): %5.1f%%\n", (unsigned int) prmg.m_nDE5, scaling*(float)prmg.m_nDE5);
    printf("DE <=10.0 (%8u): %5.1f%%\n", (unsigned int) prmg.m_nDE10, scaling*(float)prmg.m_nDE10);
    printf("Total     (%8u)\n", (unsigned int) prmg.m_nTotal);
  }
  else if (!prmgOk) {
    printf("\nPRMG Interoperability - Round Trip Results\n");
    printf(  "------------------------------------------------------\n");
    printf("Skipped: %s\n", prmgStatus);
  }
  return 0;
}
