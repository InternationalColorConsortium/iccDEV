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
// Regression: iccPawgReport check C5 warned on any profile with a cicpTag (#2001).
//
// C5 checks class permission independently of tag contents. The tracked
// profile is v4.2 ColorSpace, where CICP was not defined. Exercise the
// version boundary, the v4.4 HDR amendment, and SDR Display permission.
// The same amendment does not extend to Output or ICC.2 ColorSpace.
//
// This test writes its own output to stderr, because capturing the report means
// redirecting stdout with no portable way to restore it.
//
// C5's verdict is not exposed through PawgReport.h (only the compression verdict
// is, per #1775), so the report is captured from stdout and the C5 line read back.
// Asserting on the emitted text is arguably the better target anyway: the text is
// exactly what a user sees and what the issue was reported against.
//
// Exit code 0 = pass, 1 = a case regressed.
#include "PawgReport.h"

#include "IccProfile.h"
#include "IccTagBasic.h"

#include <cstdio>
#include <string>

static int g_failures = 0;

// Runs DumpPawgReport with stdout redirected to a file, then returns the whole
// report as a string.
static bool captureReport(const char *szProfile, const char *szTmp, std::string &out)
{
  // stdout is redirected and never restored: there is no portable way back to
  // the original stream (a CI runner has no /dev/tty and no CONOUT$), so this
  // test writes all of its own diagnostics to stderr instead. Each capture
  // simply re-points stdout at the next file.
  std::fflush(stdout);

  if (!std::freopen(szTmp, "w", stdout))
    return false;

  DumpPawgReport(szProfile, false);

  std::fflush(stdout);

  FILE *f = std::fopen(szTmp, "rb");
  if (!f)
    return false;

  char buf[4096];
  size_t n;
  out.clear();
  while ((n = std::fread(buf, 1, sizeof(buf), f)) > 0)
    out.append(buf, n);
  std::fclose(f);

  return true;
}

// The report prints one line per check; pull the C5 one plus its detail, which
// continues on the following indented line.
static std::string extractC5(const std::string &report)
{
  size_t pos = report.find(" C5 ");
  if (pos == std::string::npos)
    pos = report.find(" C5\t");
  if (pos == std::string::npos)
    return std::string();

  // Back up to the start of that line, then take this line and the next two so
  // the wrapped detail ("standard tags outside ...") is included.
  size_t start = report.rfind('\n', pos);
  start = (start == std::string::npos) ? 0 : start + 1;

  size_t end = start;
  for (int i = 0; i < 3; ++i) {
    size_t nl = report.find('\n', end);
    if (nl == std::string::npos) { end = report.size(); break; }
    end = nl + 1;
  }

  return report.substr(start, end - start);
}

static void checkC5(const char *szCase, const char *szProfile, const char *szTmp, bool expectWarning = false)
{
  std::string report;
  if (!captureReport(szProfile, szTmp, report)) {
    std::fprintf(stderr, "FAIL [%s]: could not capture the report for '%s'\n", szCase, szProfile);
    g_failures++;
    return;
  }

  std::string c5 = extractC5(report);
  if (c5.empty()) {
    std::fprintf(stderr, "FAIL [%s]: no C5 line in the report for '%s'\n", szCase, szProfile);
    g_failures++;
    return;
  }

  bool bWarn = c5.find("[WARN]") != std::string::npos;
  bool bMentionsCicp = c5.find("cicp") != std::string::npos;

  if (bWarn != expectWarning || bMentionsCicp != expectWarning ||
      (!expectWarning && c5.find("[OK") == std::string::npos)) {
    std::fprintf(stderr, "FAIL [%s]: unexpected C5 verdict\n%s\n", szCase, c5.c_str());
    g_failures++;
    return;
  }
  std::fprintf(stderr, "ok   [%s]: C5 %s\n", szCase, expectWarning ? "WARN cicp" : "OK");
}

int main(int argc, char *argv[])
{
  if (argc < 2) {
    std::fprintf(stderr, "usage: %s <sdr-base-profile.icc>\n", argv[0]);
    return 1;
  }

  const char *szBase = argv[1];

  // Control: the tracked profile exactly as it ships, with no cicpTag. If this
  // ever warns, the fixture has changed and the subject case below proves
  // nothing.
  checkC5("control-no-cicp", szBase, "pawg-c5-control.txt");

  CIccProfile *pIcc = ReadIccProfile(szBase);
  if (!pIcc)
    return 1;

  CIccTagCicp *pCicp = new CIccTagCicp();
  if (!pIcc->AttachTag(icSigCicpTag, pCicp)) {
    delete pCicp;
    delete pIcc;
    return 1;
  }

  auto check = [&](const char *label, icProfileClassSignature cls, icUInt32Number version, bool warn) {
    pIcc->m_Header.deviceClass = cls;
    pIcc->m_Header.version = version;
    const char *path = "pawg-c5-cicp-subject.icc";
    if (!SaveIccProfile(path, pIcc)) {
      std::fprintf(stderr, "FAIL [%s]: could not write '%s'\n", label, path);
      g_failures++;
      return;
    }
    checkC5(label, path, "pawg-c5-subject.txt", warn);
  };
  pCicp->SetFields(1, 13, 0, 1);
  check("sdr-display", icSigDisplayClass, icVersionNumberV4_4, false);
  pCicp->SetFields(9, 16, 0, 1);
  check("pre-cicp", icSigColorSpaceClass, icVersionNumberV4_2, true);
  check("hdr-colorspace", icSigColorSpaceClass, icVersionNumberV4_4, false);
  check("output", icSigOutputClass, icVersionNumberV4_4, true);
  check("icc2-colorspace", icSigColorSpaceClass, icVersionNumberV5, true);
  delete pIcc;

  if (g_failures) {
    std::fprintf(stderr, "%d case(s) regressed\n", g_failures);
    return 1;
  }

  std::fprintf(stderr, "all cases passed\n");
  return 0;
}
