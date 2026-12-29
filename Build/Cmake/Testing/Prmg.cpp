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

#include "IccPrmg.h"
#include <cstdio>

#ifdef USEICCDEVNAMESPACE
using namespace iccDEV;
#endif

int main()
{
  // ICC.1:2022, 6.3.3.3, Table 9 (#3317, #3318). The iccRoundTrip
  // sampling grid misses both exact zero-chroma lightness endpoints.
  struct Sample { icFloatNumber lightness, hue, chroma; };
  const Sample samples[] = {
    {3.1373f, 0, 0},
    {5, 0, 11},
    {95, 0, 13},
    {97.5f, 0, 6.5f},
    {97.5f, 85, 48.25f},  // At L*=95, the 80 and 90 degree rows give 70 and 123.
    {97.5f, -270, 61.5f},
    {100, 0, 0},
    {100, 90, 0}
  };
  CIccPRMG prmg;
  bool passed = true;
  for (const auto &s : samples) {
    const auto actual = prmg.GetChroma(s.lightness, s.hue);
    if (actual != s.chroma || !prmg.InGamut(s.lightness, s.chroma, s.hue) ||
        prmg.InGamut(s.lightness, s.chroma + 0.01f, s.hue)) {
      std::fprintf(stderr, "PRMG boundary L*=%g h=%g: expected C*=%g, got %g\n",
                   s.lightness, s.hue, s.chroma, actual);
      passed = false;
    }
  }
  return passed ? 0 : 1;
}
