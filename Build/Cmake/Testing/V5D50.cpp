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

#include "IccProfile.h"
#include "IccTagBasic.h"
#include "IccUtil.h"
#include <cstdio>
#include <string>

class HeaderProfile : public CIccProfile
{
public:
  icValidateStatus validateHeader(std::string &report) const { return CheckHeader(report); }
};

int main()
{
  struct Sample
  {
    const char *name;
    icUInt32Number version;
    icXYZNumber xyz;
    bool spectral;
  };
  // Encodings independently checked in MATLAB. Only the header/PCC APIs are
  // under test, so no transform tags or malformed profile files are needed.
  const Sample samples[] = {
    {"v2", icVersionNumberV2_1, {63190, 65536, 54061}, false},
    {"v4", icVersionNumberV4_4, {63190, 65536, 54061}, false},
    {"nominal", icVersionNumberV5, {63190, 65536, 54061}, false},
    {"cie15", icVersionNumberV5, {63190, 65536, 54074}, false},
    {"review", icVersionNumberV5, {63209, 65536, 54061}, false},
    {"registry", icVersionNumberV5, {63192, 65536, 54076}, false},
    {"legacy5nm", icVersionNumberV5, {63193, 65536, 54046}, false},
    {"d65", icVersionNumberV5, {62292, 65536, 71356}, true}
  };
  bool passed = true;
  std::puts("case,version,X,Y,Z,header,illuminant,observer,CCT,strictD50,approxD50");
  for (const Sample &sample : samples) {
    HeaderProfile profile;
    profile.InitHeader();
    profile.m_Header.version = sample.version;
    profile.m_Header.deviceClass = icSigLinkClass;
    profile.m_Header.colorSpace = icSigGrayData;
    profile.m_Header.pcs = icSigGrayData;
    profile.m_Header.illuminant = sample.xyz;
    if (sample.spectral) {
      auto *conditions = new CIccTagSpectralViewingConditions;
      const icSpectralRange range = {};
      if (!conditions->setIlluminant(icIlluminantD65, range, NULL, 6504.0f)) {
        delete conditions;
        return 1;
      }
      conditions->m_illuminantXYZ.X = 0.9505f;
      conditions->m_illuminantXYZ.Y = 1.0f;
      conditions->m_illuminantXYZ.Z = 1.0888f;
      if (!profile.AttachTag(icSigSpectralViewingConditionsTag, conditions)) {
        delete conditions;
        return 1;
      }
    }
    std::string report;
    const icValidateStatus header = profile.validateHeader(report);
    const icIlluminant illuminant = profile.getPccIlluminant();
    const icStandardObserver observer = profile.getPccObserver();
    const icFloatNumber cct = profile.getPccCCT();
    const bool strict = icIsIllumD50(sample.xyz);
    const bool approximate = icIsIllumD50Approx(sample.xyz);
    const bool expectedStrict = sample.xyz.X == 63190 && sample.xyz.Z == 54061;
    const bool matches = header == icValidateOK &&
      illuminant == (sample.spectral ? icIlluminantD65 : icIlluminantD50) &&
      observer == icStdObs1931TwoDegrees &&
      cct == (sample.spectral ? 6504.0f : 5000.0f) && strict == expectedStrict &&
      approximate == !sample.spectral;
    std::printf("%s,%u,%d,%d,%d,%d,%d,%d,%.0f,%d,%d\n", sample.name,
      sample.version >> 24, sample.xyz.X, sample.xyz.Y, sample.xyz.Z,
      header, illuminant, observer, cct, strict, approximate);
    if (!matches) {
      std::fprintf(stderr, "%s: header/PCC classification mismatch %s\n",
        sample.name, report.c_str());
      passed = false;
    }
  }
  return passed ? 0 : 1;
}
