/*
    File:       iccApplySearch.cpp

    Contains:   Console app that applies profiles to text data geting test results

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
 // -Initial implementation by Max Derhak 5-20-2025
 //
 //////////////////////////////////////////////////////////////////////


#include "IccCmmSearch.h"
#include "IccCmmThread.h"
#include "IccUtil.h"
#include "IccDefs.h"
#include "IccMpeCalc.h"
#include "IccProfLibVer.h"
#include "IccLibConnectVer.h"
#include "IccSearch.h"
#include "IccConnect.h"
#include "IccCmdLineUtil.h"
#ifdef ICCDEV_TELEMETRY
#include "IccApplyTelemetry.h"
#include "IccSameFile.h"
#endif
#include <cerrno>
#include <cstring>  // strcmp, used by the -h/--help contract guard in main()
#include <cstdlib>  // EXIT_FAILURE, used by the -cfg argument guard added in #2075
#include <memory>
#include <vector>
#if !defined(_WIN32)
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif


// ============================================================================

static
FILE* icOpenWriteTextFile(const char* szFname)
{
  return icOpenRegularWriteTextFile(szFname);
}

// ============================================================================


//----------------------------------------------------
// Function Declarations
//----------------------------------------------------

class CIccLogDebugger : public IIccCalcDebugger
{
public:

  virtual ~CIccLogDebugger() {}

  void reset()
  {
    m_log.clear();
  }

  std::list<std::string> m_log;

  virtual void BeginApply()
  {
    m_log.push_back("Begin Calc Apply");
  }

  virtual void EndApply()
  {
    m_log.push_back("End Calculator Apply");
    m_log.push_back("");
  }

  virtual bool BeforeOp(SIccCalcOp* op, SIccOpState& os, SIccCalcOp* /*ops*/)
  {
    if (op->sig == icSigIfOp || op->sig == icSigSelectOp) {
      std::string str = "Start:";
      std::string opDesc;
      op->Describe(opDesc, 100);
      const size_t bufSize = 200;
      char buf[bufSize];
      snprintf(buf, bufSize, "%7s    ", opDesc.c_str());
      str += buf;
      for (int j = 0; j < (int)os.pStack->size(); j++) {
        snprintf(buf, bufSize, " %.4f", (*os.pStack)[j]);
        str += buf;
      }
      m_log.push_back(str);
    }
    return false;
  }

  virtual bool AfterOp(SIccCalcOp* op, SIccOpState& os, SIccCalcOp* /*ops*/)
  {
    std::string str;
    const size_t bufSize = 200;
    char buf[bufSize];
    if (op->sig == icSigDataOp) {
      snprintf(buf, bufSize, "%13s    ", "data");
      str = buf;
    }
    else {
      bool bEnd = false;
      if (op->sig == icSigIfOp || op->sig == icSigSelectOp) {
        str += "End:  ";
        bEnd = true;
      }
      std::string opDesc;
      op->Describe(opDesc, 100);
      
      if (bEnd)
        snprintf(buf, bufSize, "%7s    ", opDesc.c_str());
      else
        snprintf(buf, bufSize, "%13s    ", opDesc.c_str());
      str += buf;
    }

    for (int j = 0; j < (int)os.pStack->size(); j++) {
      snprintf(buf, bufSize, " %.4f", (*os.pStack)[j]);
      str += buf;
    }
    m_log.push_back(str);

    if (op->sig == icSigIfOp || op->sig == icSigSelectOp)
      m_log.push_back("");

    return false;
  }
  
  virtual void Error(const char* szMsg)
  {
    m_log.push_back(szMsg);
  }

};

typedef std::shared_ptr<CIccLogDebugger> LogDebuggerPtr;

//----------------------------------------------------
// Function Definitions
//----------------------------------------------------

static
bool IsSpacePCS( const icColorSpaceSignature &x )
{
    return ((x)==icSigXYZData || (x)==icSigLabData);
}


// Search consumes the first profile's device values. Equal channel counts
// alone do not make, for example, XYZ and RGB interchangeable.
static bool matchesInputSpace(icColorSpaceSignature data, icColorSpaceSignature device)
{
  if (data == icSigUnknownData || data == device)
    return true;
  if (icGetColorSpaceType(data) == icSigNChannelData || icGetColorSpaceType(device) == icSigNChannelData)
    return icGetSpaceSamples(data) == icGetSpaceSamples(device);
  return (data == icSigDevLabData && device == icSigLabData) ||
         (data == icSigDevXYZData && device == icSigXYZData) ||
         (device == icSigDevLabData && data == icSigLabData) ||
         (device == icSigDevXYZData && data == icSigXYZData);
}

void Usage(FILE* stream)
{
  fprintf(stream, "iccApplySearch built with IccProfLib version " ICCPROFLIBVER ", IccLibConnect Version " ICCLIBCONNECTVER "\n\n");
  fprintf(stream, "  --table  Show one labeled channel per line (legacy stdout only)\n\n");
  fprintf(stream, "Usage 1: iccApplySearch {--threads N} --cfg config_file_path\n");
#ifdef ICCDEV_TELEMETRY
  fprintf(stream, "  Global options, in any order: --telemetry=off|human|jsonl --telemetry-file FILE --evidence-file FILE\n");
  fprintf(stream, "  --telemetry=jsonl requires --telemetry-file; human receipts use stderr.\n");
#endif
  fprintf(stream, "  Legacy single-dash forms remain accepted.\n");
  fprintf(stream, "  Optional: --threads N (0=hardware concurrency, 1=single-threaded)\n");
  fprintf(stream, "  Where config_file_path is a json formatted ICC profile application configuration file\n\n");
  fprintf(stream, "Usage 2: iccApplySearch {-threads N} {-exportcfg|-exportcfganddata config_file_path} {-debugcalc} data_file_path encoding[:precision[:digits]] interpolation {-ENV:tag value} profile1_path intent1 {{-ENV:tag value} middle_profile_path mid_intent} {-ENV:tag value} profile2_path intent2 {-INIT init_intent2 {pcc_path1 weight1 ...}}\n");
  fprintf(stream, "  -exportcfg writes the resolved configuration; -exportcfganddata also embeds input data for -cfg replay.\n");
  fprintf(stream, "  Example: iccApplySearch -exportcfganddata search.json values.txt 0 1 src.icc 3 dst.icc 3 -INIT 3 pcc.icc 1\n");
  
  fprintf(stream, "  For final_data_encoding:\n");
  fprintf(stream, "    0 - icEncodeValue (native values for the color space)\n");
  fprintf(stream, "    1 - icEncodePercent\n");
  fprintf(stream, "    2 - icEncodeUnitFloat (may clip to 0.0 to 1.0)\n");
  fprintf(stream, "    3 - icEncodeFloat\n");
  fprintf(stream, "    4 - icEncode8Bit\n");
  fprintf(stream, "    5 - icEncode16Bit\n");
  fprintf(stream, "    6 - icEncode16BitV2\n\n");

  fprintf(stream, "  FmtPrecision - decimal places, 0 to 99 (default 4)\n");
  fprintf(stream, "  FmtDigits - minimum field width, 0 to 99 (0 auto, default 5+FmtPrecision)\n\n");

  fprintf(stream, "  For interpolation:\n");
  fprintf(stream, "    0 - Linear\n");
  fprintf(stream, "    1 - Tetrahedral\n\n");

  fprintf(stream, "  For intent1/intent2/mid_intent:\n");
  fprintf(stream, "     0 - Perceptual\n");
  fprintf(stream, "     1 - Relative\n");
  fprintf(stream, "     2 - Saturation\n");
  fprintf(stream, "     3 - Absolute\n");
  fprintf(stream, "     10 + Intent - without D2Bx/B2Dx\n");
  fprintf(stream, "     40-42 - Black point compensation (BPC) for intents 0-2 only\n");
  fprintf(stream, "     90 + Intent - Colorimetric Only\n");
  fprintf(stream, "    100 + Intent - Spectral Only\n");
  fprintf(stream, " +10000 - Use V5 sub-profile if present\n\n");

  fprintf(stream, "  For init_intent:\n");
  fprintf(stream, "    Use the selectors above except 40-42.\n");
  fprintf(stream, "    BPC is a profile-stage option and is rejected for -INIT.\n");
  
  fprintf(stream, "\n");
}


//===================================================

int main(int argc, const char* argv[])
{
  int minargs = 3;  // name -cfg file.json
#ifdef ICCDEV_TELEMETRY
  icApplyTelemetryMode telemetryMode = icApplyTelemetryOff;
  std::string telemetryFile;
  std::string evidenceFile;
#endif
  int nThreads = 1;
  bool bThreadOption = false;
  bool bTable = false;

  // An explicit help request is the one invocation here that is not an error, so
  // it prints on stdout and exits 0; every malformed form below prints on stderr
  // and fails.  Once both paths print the same screen the stream is the only
  // thing that separates them -- status alone cannot (#1514).
  if (argc == 2 && (!strcmp(argv[1], "-h") || !strcmp(argv[1], "--help"))) {
    Usage(stdout);
    return 0;
  }

  std::vector<const char*> commandArgs;
  commandArgs.push_back(argv[0]);
  int arg = 1;
  while (arg < argc) {
    const char* value = argv[arg];
    if (!stricmp(value, "--table")) {
      bTable = true;
    }
    else if (!stricmp(value, "--threads") || !stricmp(value, "-threads")) {
      if (++arg >= argc) {
        fprintf(stderr, "Missing thread count for --threads\n");
        return EXIT_FAILURE;
      }
      char* end = nullptr;
      errno = 0;
      long parsed = strtol(argv[arg], &end, 10);
      if (errno || !end || end == argv[arg] || *end || parsed < 0 ||
          parsed > CIccThreadedCmm::GetMaxThreads()) {
        fprintf(stderr, "Invalid thread count '%s': expected 0..%d\n",
                icSanitizeConsoleText(argv[arg]).c_str(),
                CIccThreadedCmm::GetMaxThreads());
        return EXIT_FAILURE;
      }
      nThreads = (int)parsed;
      bThreadOption = true;
    }
#ifdef ICCDEV_TELEMETRY
    else if (!strnicmp(value, "--telemetry=", 12) ||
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
    else if (!strnicmp(value, "--telemetry", 11) ||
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
    ++arg;
  }
  argc = (int)commandArgs.size();
  argv = commandArgs.data();

#ifdef ICCDEV_TELEMETRY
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

  if (argc < minargs) {
    // #2405: usage on stdout plus exit 0 reported success for an invocation that
    // applied nothing.  Fail like the identical post-"-threads" guard below,
    // which already returned EXIT_FAILURE -- the two disagreed only because the
    // shifted copy was written later.
    if (bThreadOption) {
      fprintf(stderr, "Missing arguments after -threads: expected at least %d, received %d.\n",
              minargs - 1, argc > 0 ? argc - 1 : 0);
    }
    else {
      fprintf(stderr, "Missing arguments: expected at least %d, received %d.\n",
              minargs - 1, argc > 0 ? argc - 1 : 0);
    }
    Usage(stderr);
    return EXIT_FAILURE;
  }

  CIccCfgDataApply cfgApply;
  CIccCfgSearchApply cfgSearchApply;
  CIccCfgColorData cfgData;
  if (!stricmp(argv[1], "--cfg") || !stricmp(argv[1], "-cfg")) {
    // Usage 1 is exactly "--cfg <path>"; every setting comes from the JSON file, so
    // there is nothing a further argument could mean. Anything beyond argv[2] was
    // silently discarded, and the run then reported success, so a caller could not
    // tell an honoured argument list from an ignored one. That is the same defect
    // #1674 fixed in the sibling tool, where iccApplyNamedCmm grew this identical
    // argc guard (#1906); iccApplySearch shares the "-cfg" usage but never got it.
    // The minargs test above has already established argc >= 3, so argv[2] is
    // readable here and only a longer list can reach this branch.
    if (argc != 3) {
      printf("Unexpected extra arguments for --cfg\n");
      return EXIT_FAILURE;
    }

    json cfg;
    if (!loadJsonFrom(cfg, argv[2]) || !cfg.is_object()) {
      printf("Unable to read configuration from '%s'\n", icSanitizeConsoleText(argv[2]).c_str());
      return -1;
    }

    if (cfg.find("dataFiles") == cfg.end() || !cfgApply.fromJson(cfg["dataFiles"])) {
      printf("Unable to parse dataFile configuration from '%s'\n", icSanitizeConsoleText(argv[2]).c_str());
      return -1;
    }

    if (cfg.find("searchApply") == cfg.end() || !cfgSearchApply.fromJson(cfg["searchApply"])) {
      printf("Unable to parse profileSequence configuration from '%s'\n", icSanitizeConsoleText(argv[2]).c_str());
      return -1;
    }

    if (cfgApply.m_srcType == icCfgColorData) {
      if (cfgApply.m_srcFile.empty()) {
        if (!cfgData.fromJson(cfg["colorData"])) {
          printf("Unable to parse colorData configuration from '%s'\n", icSanitizeConsoleText(argv[2]).c_str());
          return -1;
        }
      }
      else {
        json data;
        if (!loadJsonFrom(data, cfgApply.m_srcFile.c_str()) ||
            !cfgData.fromJson(data.contains("colorData") ? data["colorData"] : data)) {
          printf("Unable to load color data from '%s'\n", icSanitizeConsoleText(cfgApply.m_srcFile.c_str()).c_str());
          return -1;
        }
      }
    }
    else if (cfgApply.m_srcType == icCfgIt8) {
      std::string sError;
      cfgData.m_srcSpace = cfgApply.m_srcSpace;
      cfgData.m_encoding = cfgApply.m_srcEncoding;
      if (cfgApply.m_srcFile.empty() || !cfgData.fromIt8(cfgApply.m_srcFile.c_str(), false, &sError)) {
        printf("Unable to parse IT8 data file '%s'%s%s\n", icSanitizeConsoleText(cfgApply.m_srcFile.c_str()).c_str(),
               sError.empty() ? "" : ": ", sError.c_str());
        return -1;
      }
      if (cfgApply.m_srcEncoding == icEncodeUnknown && cfgData.m_encoding != icEncodeValue) {
        fprintf(stderr, "Reading IT8 values as %s, from the largest one. Set srcEncoding in dataFiles to choose.\n",
                icGetJsonColorEncoding(cfgData.m_encoding));
      }
    }
    else if (cfgApply.m_srcType == icCfgLegacy) {
      if (!cfgData.fromLegacy(cfgApply.m_srcFile.c_str())) {
        printf("Unable to parse legacy data file '%s'\n", icSanitizeConsoleText(cfgApply.m_srcFile.c_str()).c_str());
        return -1;
      }
    }
  }
  else {
    std::string exportFile;
    bool bExportData = false;

    argv++;
    argc--;

    if (argc > 2 &&
        (!stricmp(argv[0], "--exportcfg") || !stricmp(argv[0], "-exportcfg") ||
         !stricmp(argv[0], "--exportcfganddata") || !stricmp(argv[0], "-exportcfganddata"))) {
      exportFile = argv[1];
      if (!stricmp(argv[0], "--exportcfganddata") || !stricmp(argv[0], "-exportcfganddata"))
        bExportData = true;
      argv += 2;
      argc -= 2;
    }

    if (argc > 1 && (!stricmp(argv[0], "--debugcalc") || !stricmp(argv[0], "-debugcalc"))) {
      cfgApply.m_debugCalc = true;

      argv++;
      argc--;
    }

    int nArg = cfgApply.fromArgs(&argv[0], argc);
    if (!nArg) {
      // #2405: on stderr because this is a malformed-invocation diagnostic and the
      // sibling tool prints it there.  The rest of this main()'s diagnostics stay
      // on stdout: they are a pre-existing, and consistent, convention across all
      // four tools, and moving them is a separate change.
      fprintf(stderr, "Unable to parse configuration arguments\n");
      return EXIT_FAILURE;
    }
    argv += nArg;
    argc -= nArg;

    nArg = cfgSearchApply.fromArgs(&argv[0], argc);
    if (!nArg) {
      fprintf(stderr, "Unable to parse profile sequence arguments\n");
      return -1;
    }

    if (cfgApply.m_srcType != icCfgLegacy || !cfgData.fromLegacy(cfgApply.m_srcFile.c_str())) {
      printf("Unable to parse legacy data file '%s'\n", icSanitizeConsoleText(cfgApply.m_srcFile.c_str()).c_str());
      return -1;
    }

    if (!exportFile.empty()) {
      json cfgJson;
      json applyJson, profilesJson;

      cfgApply.toJson(applyJson);

      if (bExportData) {
        json dataJson;
        cfgData.toJson(dataJson);
        cfgJson["colorData"] = dataJson;

        applyJson["srcFile"] = nullptr;
        applyJson["srcType"] = "colorData";
      }

      cfgJson["dataFiles"] = applyJson;

      cfgSearchApply.toJson(profilesJson);
      cfgJson["searchApply"] = profilesJson;


      // JSON text must be UTF-8. Replacing a bad byte, as a report may, would write
      // a configuration that names something else.
      std::string jsonText;
      try {
        jsonText = cfgJson.dump(1);
      }
      catch (const json::exception &) {
        printf("Unable to export config file '%s': a path or colour name is not valid UTF-8\n", icSanitizeConsoleText(exportFile.c_str()).c_str());
        return -1;
      }
      FILE* f = icOpenWriteTextFile(exportFile.c_str());
      if (f) {
        size_t n = fwrite(jsonText.c_str(), 1, jsonText.size(), f);
        if (n != jsonText.size()) {
          printf("Error writing json config file '%s'\n", icSanitizeConsoleText(exportFile.c_str()).c_str());
          fclose(f);
          return -1;
        }
        if (!icFlushAndClose(f)) {
          printf("Error closing json config file '%s'\n", icSanitizeConsoleText(exportFile.c_str()).c_str());
          return -1;
        }
      }
      else {
        printf("Unable to export config file '%s'\n", icSanitizeConsoleText(exportFile.c_str()).c_str());
        return -1;
      }
    }

  }

  if (bTable && (cfgApply.m_dstType != icCfgLegacy || !cfgApply.m_dstFile.empty())) {
    fprintf(stderr, "--table requires legacy output on stdout\n");
    return EXIT_FAILURE;
  }

  if (cfgSearchApply.m_profiles.size() != 2 && cfgSearchApply.m_profiles.size() != 3) {
    printf("Only sequences of 2 or 3 profiles are supported\n");
    return -1;
  }

  if (cfgApply.m_debugCalc && nThreads != 1) {
    printf("-debugcalc requires -threads 1\n");
    return EXIT_FAILURE;
  }

  LogDebuggerPtr pDebugger;
  
  if (cfgApply.m_debugCalc) {
    pDebugger = LogDebuggerPtr(new CIccLogDebugger());
    IIccCalcDebugger::SetDebugger(pDebugger.get());
  }

  icFloatColorEncoding srcEncoding, destEncoding;

  //Setup source encoding
  srcEncoding = cfgData.m_encoding;

#ifdef ICCDEV_TELEMETRY
  const std::string inputName =
    cfgApply.m_srcFile.empty() ? "embedded_color_data" : cfgApply.m_srcFile;
  const std::string outputName =
    cfgApply.m_dstFile.empty() ? "stdout" : cfgApply.m_dstFile;
  if ((!telemetryFile.empty() &&
       ((!cfgApply.m_srcFile.empty() &&
         icOutputPathsAlias(telemetryFile.c_str(), cfgApply.m_srcFile.c_str())) ||
        (!cfgApply.m_dstFile.empty() &&
         icOutputPathsAlias(telemetryFile.c_str(), cfgApply.m_dstFile.c_str())))) ||
      (!evidenceFile.empty() &&
       ((!cfgApply.m_srcFile.empty() &&
         icOutputPathsAlias(evidenceFile.c_str(), cfgApply.m_srcFile.c_str())) ||
        (!cfgApply.m_dstFile.empty() &&
         icOutputPathsAlias(evidenceFile.c_str(), cfgApply.m_dstFile.c_str()))))) {
    fprintf(stderr, "Telemetry and evidence files must not alias transform input or output\n");
    return EXIT_FAILURE;
  }

  CIccApplyToolTelemetry telemetry;
  telemetry.m_mode = telemetryMode;
  if (telemetryMode == icApplyTelemetryJsonl && !telemetry.Open(telemetryFile))
    return EXIT_FAILURE;
  if (telemetryMode == icApplyTelemetryJsonl && !cfgApply.m_dstFile.empty() &&
      icOutputPathsAlias(telemetryFile.c_str(), cfgApply.m_dstFile.c_str())) {
    fprintf(stderr, "Telemetry file aliases transform output\n");
    return EXIT_FAILURE;
  }
#endif

  std::string sConnectError;
  std::unique_ptr<CIccConnectCmm> pConnect(
    CIccConnectCmm::CreateSearch(cfgSearchApply, &sConnectError, nThreads));

  if (!pConnect) {
    if (!sConnectError.empty())
      printf("Error - %s\n", icSanitizeConsoleText(sConnectError.c_str()).c_str());
    printf("Unable to begin profile application - Possibly invalid or incompatible profiles\n");
    return -1;
  }

  CIccCmmSearch* pCmm = pConnect->GetSearchCmm();
  CIccCmm *pMruCmm = NULL;
#ifdef ICCDEV_TELEMETRY
  const CIccThreadedCmm* pThreadedCmm =
    dynamic_cast<const CIccThreadedCmm*>(pConnect->GetCmm());
  const int effectiveThreads = pThreadedCmm ? pThreadedCmm->GetNumThreads() : 1;
  const size_t recordCount = cfgData.m_data.size();

  const std::string runStartedFields =
    "\"tool\":\"iccApplySearch\",\"input\":" +
    CIccApplyToolTelemetry::JsonString(inputName) +
    ",\"output\":" + CIccApplyToolTelemetry::JsonString(outputName) +
    ",\"requested_threads\":" + std::to_string(nThreads) +
    ",\"effective_threads\":" + std::to_string(effectiveThreads) +
    ",\"input_record_count\":" + std::to_string(recordCount);
  if (!telemetry.Emit("run_started", runStartedFields))
    return EXIT_FAILURE;
  if (telemetryMode == icApplyTelemetryHuman) {
    fprintf(stderr,
            "[%s] iccApplySearch: started input=%s output=%s requested_threads=%d effective_threads=%d records=%zu\n",
            CIccApplyToolTelemetry::TimestampUtc().c_str(),
            icSanitizeConsoleText(inputName.c_str()).c_str(),
            icSanitizeConsoleText(outputName.c_str()).c_str(), nThreads,
            effectiveThreads, recordCount);
  }
#endif

  //Get and validate the source color space from the CMM.
  icColorSpaceSignature SrcspaceSig = pCmm->GetSourceSpace();
  icUInt32Number nSrcSamples = icGetSpaceSamples(SrcspaceSig);
  if (!matchesInputSpace(cfgData.inputSpace(), SrcspaceSig)) {
    char actual[64], expected[64];
    fprintf(stderr, "Input color space %s does not match the search source %s\n",
            icGetColorSig(actual, sizeof(actual), cfgData.inputSpace(), false),
            icGetColorSig(expected, sizeof(expected), SrcspaceSig, false));
    return EXIT_FAILURE;
  }
  if (!cfgData.hasInputSamples(SrcspaceSig)) {
    fprintf(stderr, "Invalid sample for the search source color space\n");
    return EXIT_FAILURE;
  }

  bool bClip = true;
  //We don't want to interpret device data as pcs encoded data
  if (IsSpacePCS(SrcspaceSig)) {
    if (SrcspaceSig == icSigXYZPcsData)
      SrcspaceSig = icSigDevXYZData;
    else if (SrcspaceSig == icSigLabPcsData)
      SrcspaceSig = icSigDevLabData;

    // #2150: the iccApplyNamedCmm counterpart of this carve-out, with the same
    // reasoning -- once the remap above has rewritten the PCS signature to a
    // device one, ToInternalEncoding() applies the device default:'s 0.0-1.0
    // clip to its float AND percent cases, so all three encodings whose PCS
    // range exceeds 0.0-1.0 have to be named here (icEncodeUnitFloat has been
    // an exact synonym of icEncodeFloat in both PCS arms since #2146; percent
    // is the same range x100). Fixed here as well as there because the two
    // tools carry independent copies of this block, not a shared helper.
    if (srcEncoding == icEncodeFloat || srcEncoding == icEncodeUnitFloat ||
        srcEncoding == icEncodePercent)
      bClip = false;
  }

  //Get and validate the destination color space from the CMM.
  icColorSpaceSignature DestspaceSig = pCmm->GetDestSpace();
  icUInt32Number nDestSamples = icGetSpaceSamples(DestspaceSig);

  //The destination mirror of the source remap above, as in iccApplyNamedCmm:
  //the search writes the destination profile's 'XYZ '/'Lab ' device values,
  //whose encoding the profile defines, not PCS-encoded data. GetDestSpace()
  //reports the PCS signature; GetLastXformDest() names the device space.
  //Without this FromInternalEncoding() applied icXyzFromPcs to device XYZ,
  //doubling it (65535/32768). The data file still records 'XYZ '/'Lab '.
  icColorSpaceSignature DestEncodeSig = DestspaceSig;
  if (IsSpacePCS(DestspaceSig)) {
    icColorSpaceSignature lastXformDest = pCmm->GetLastXformDest();
    if (lastXformDest == icSigDevXYZData || lastXformDest == icSigDevLabData)
      DestEncodeSig = lastXformDest;
  }

  //Allocate pixel buffers for performing encoding transformations
  CIccPixelBuf SrcPixel(nSrcSamples+16), DestPixel(nDestSamples+16), Pixel(icIntMax(nSrcSamples, nDestSamples)+16);

  CIccCfgColorData outData;

  outData.m_space = DestspaceSig;

  destEncoding = cfgApply.m_dstEncoding;
  outData.m_encoding = destEncoding;

  //The remapped signature meets FromInternalEncoding()'s device default: arm,
  //which clips float and percent to 0.0-1.0 whenever bClip. Leave the three
  //encodings the source remap leaves unclipped (#2150) unclipped here too.
  bool bDestClip = true;
  if (DestEncodeSig != DestspaceSig &&
      (destEncoding == icEncodeFloat || destEncoding == icEncodeUnitFloat ||
       destEncoding == icEncodePercent))
    bDestClip = false;

  outData.m_srcSpace = SrcspaceSig;

  outData.m_srcEncoding = srcEncoding;

#ifdef ICCDEV_TELEMETRY
  const std::string transformReadyFields =
    "\"source_samples\":" + std::to_string(nSrcSamples) +
    ",\"destination_samples\":" + std::to_string(nDestSamples) +
    ",\"input_record_count\":" + std::to_string(recordCount) +
    ",\"requested_threads\":" + std::to_string(nThreads) +
    ",\"effective_threads\":" + std::to_string(effectiveThreads);
  if (!telemetry.Emit("transform_ready", transformReadyFields))
    return EXIT_FAILURE;
  if (telemetryMode == icApplyTelemetryHuman) {
    fprintf(stderr,
            "[%s] iccApplySearch: transform ready source_samples=%u destination_samples=%u requested_threads=%d effective_threads=%d\n",
            CIccApplyToolTelemetry::TimestampUtc().c_str(),
            nSrcSamples, nDestSamples, nThreads, effectiveThreads);
  }
#endif

  if (nThreads != 1) {
    std::vector<CIccCfgDataEntry*> entries;
    for (const auto& data : cfgData.m_data) {
      if (data)
        entries.push_back(data.get());
    }

    std::vector<icFloatNumber> srcPixels(entries.size() * nSrcSamples);
    std::vector<icFloatNumber> dstPixels(entries.size() * nDestSamples);
    std::vector<CIccCfgDataEntryPtr> outputs;
    outputs.reserve(entries.size());

    for (size_t index = 0; index < entries.size(); ++index) {
      CIccCfgDataEntry* pData = entries[index];
      CIccCfgDataEntryPtr out(new CIccCfgDataEntry());
      out->m_srcName = pData->m_name;
      out->m_srcValues = pData->m_values;

      for (size_t i = 0; i < nSrcSamples && i < pData->m_values.size(); ++i)
        Pixel[i] = pData->m_values[i];

      if (CIccCmm::ToInternalEncoding(SrcspaceSig, srcEncoding,
                                      srcPixels.data() + index * nSrcSamples,
                                      Pixel, bClip)) {
        printf("Invalid source data encoding\n");
        return -1;
      }
      outputs.push_back(out);
    }

    if (!entries.empty() &&
        pConnect->GetCmm()->Apply(dstPixels.data(), srcPixels.data(),
                                  (icUInt32Number)entries.size())) {
      printf("Profile application failed.\n");
      return -1;
    }

    for (size_t index = 0; index < outputs.size(); ++index) {
      icFloatNumber* dst = dstPixels.data() + index * nDestSamples;
      if (CIccCmm::FromInternalEncoding(DestEncodeSig, destEncoding, dst, dst,
                                        bDestClip)) {
        printf("Invalid final data encoding\n");
        return -1;
      }
      for (size_t i = 0; i < nDestSamples; ++i)
        outputs[index]->m_values.push_back(dst[i]);
      outData.m_data.push_back(outputs[index]);
    }
  }
  else {
  //Apply profiles to each input color
  for (auto dataIter = cfgData.m_data.begin(); dataIter != cfgData.m_data.end(); dataIter++) {
    CIccCfgDataEntry* pData = dataIter->get();

    size_t i;

    if (!pData)
      continue;
  
    if (pDebugger)
      pDebugger->reset();

    CIccCfgDataEntryPtr out(new CIccCfgDataEntry());

    out->m_srcName = pData->m_name;
    for (i = 0; i < nSrcSamples && i < pData->m_values.size(); i++) {
      Pixel[i] = pData->m_values[i];
    }

    out->m_srcValues = pData->m_values;

    if(CIccCmm::ToInternalEncoding(SrcspaceSig, srcEncoding, SrcPixel, Pixel, bClip)) {
      printf("Invalid source data encoding\n");
      return -1;
    }

    if (pMruCmm) {
      if (pMruCmm->Apply(DestPixel, SrcPixel)) {
        printf("Profile application failed.\n");
        return -1;
      }
    }
    else if(pCmm->Apply(DestPixel, SrcPixel)) {
      printf("Profile application failed.\n");
      return -1;
    }
    if(CIccCmm::FromInternalEncoding(DestEncodeSig, destEncoding, DestPixel, DestPixel, bDestClip)) {
      printf("Invalid final data encoding\n");
      return -1;
    }

    for(i = 0; i < nDestSamples; i++) {
      out->m_values.push_back(DestPixel[i]);
    }

    if (pDebugger)
      out->m_debugInfo = pDebugger->m_log;

    outData.m_data.push_back(out);
  }
  }

  bool outputWritten = false;
  if (bTable) {
    // Search uses profile copies for its transforms. Load the source identity
    // tag on the original profile before checking its reflectance grid.
    CIccProfile* source = pCmm->GetSourceProfile();
    if (source && icGetColorSpaceType(outData.m_srcSpace) == icSigNChannelData)
      source->FindTag(icSigDToB3Tag);
    outputWritten = outData.toTable(cfgSearchApply.m_profiles, cfgApply.m_dstDigits,
                                    cfgApply.m_dstPrecision, cfgApply.m_debugCalc,
                                    source, nullptr, &cfgSearchApply);
  }
  else if (cfgApply.m_dstType == icCfgLegacy) {
    outputWritten = outData.toLegacy(cfgApply.m_dstFile.c_str(), cfgSearchApply.m_profiles,
                                     cfgApply.m_dstDigits, cfgApply.m_dstPrecision,
                                     cfgApply.m_debugCalc, &cfgSearchApply);
  }
  else if (cfgApply.m_dstType == icCfgColorData) {
    json out;
    json seq;
    cfgSearchApply.toJson(seq);
    if (seq.is_object())
      out["appliedProfileSequence"] = seq;

    json data;
    outData.toJson(data);
    if (data.is_object())
      out["colorData"] = data;

    if (out.is_object())
      outputWritten = saveJsonAs(out, cfgApply.m_dstFile.c_str());
  }
  else if (cfgApply.m_dstType==icCfgIt8) {
    outputWritten = outData.toIt8(cfgApply.m_dstFile.c_str(), cfgApply.m_dstDigits,
                                  cfgApply.m_dstPrecision);
  }
  else {
    printf("Unsupported output format\n");
    delete pMruCmm;

    return -1;
  }

  delete pMruCmm;
  if (!outputWritten) {
    fprintf(stderr, "Unable to write transform output '%s'\n",
            icSanitizeConsoleText(cfgApply.m_dstFile.empty() ? "stdout" :
                                  cfgApply.m_dstFile.c_str()).c_str());
#ifdef ICCDEV_TELEMETRY
    telemetry.Emit("run_failed",
                   "\"status\":\"tool_failure\",\"reason\":\"output_write_failed\"");
#endif
    return EXIT_FAILURE;
  }

#ifdef ICCDEV_TELEMETRY
  const double elapsedMs = telemetry.ElapsedMs();
  const size_t outputRecordCount = outData.m_data.size();
  const double throughputRecordsPerSecond =
    elapsedMs > 0 ? (double)outputRecordCount * 1000.0 / elapsedMs : 0.0;
  const std::string completedFields =
    "\"status\":\"success\",\"input_record_count\":" + std::to_string(recordCount) +
    ",\"output_record_count\":" + std::to_string(outputRecordCount) +
    ",\"requested_threads\":" + std::to_string(nThreads) +
    ",\"effective_threads\":" + std::to_string(effectiveThreads) +
    ",\"elapsed_ms\":" + std::to_string(elapsedMs) +
    ",\"throughput_records_per_second\":" + std::to_string(throughputRecordsPerSecond);
  if (!evidenceFile.empty() && !telemetry.WriteEvidence(evidenceFile, completedFields)) {
    telemetry.Emit("run_failed",
                   "\"status\":\"tool_failure\",\"reason\":\"evidence_write_failed\"");
    return EXIT_FAILURE;
  }
  if (!telemetry.Emit("run_completed", completedFields))
    return EXIT_FAILURE;
  if (telemetryMode == icApplyTelemetryHuman) {
    fprintf(stderr,
            "[%s] iccApplySearch: completed records=%zu elapsed_ms=%.6f throughput_records_per_second=%.3f requested_threads=%d effective_threads=%d\n",
            CIccApplyToolTelemetry::TimestampUtc().c_str(),
            outputRecordCount, elapsedMs, throughputRecordsPerSecond,
            nThreads, effectiveThreads);
  }
#endif

  return 0;
}
