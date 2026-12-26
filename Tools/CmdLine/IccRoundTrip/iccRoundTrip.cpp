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

static void PrintUsage()
{
  printf("Usage: iccRoundTrip profile {rendering_intent=1 {use_mpe=0}}\n");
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

  std::unique_ptr<CIccProfile> profile(ReadIccProfile(argv[1]));
  icStatusCMM stat = eval.EvaluateProfile(profile.get(), 0, nIntent, icInterpLinear, nUseMPE);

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
  CIccPRMG prmg;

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
