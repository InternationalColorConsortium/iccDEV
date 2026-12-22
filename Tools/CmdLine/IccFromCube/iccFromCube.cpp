/*
    File:       iccFromCube.cpp

    Contains:   Console app to parse cube file and create ICC.2 device link profile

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
// -Initial implementation by Max Derhak 3-09-2023
//
//////////////////////////////////////////////////////////////////////


#include <cstdio>
#include <string>
#include <cstdint>
#include <cerrno>
#include <cmath>
#include <cstdlib>
#include <cctype>
#include <cfloat>
#include "IccProfile.h"
#include "IccTagBasic.h"
#include "IccTagMPE.h"
#include "IccMpeBasic.h"
#include "IccProfLibVer.h"
#include "IccFileUtil.h"
#include "IccUtil.h"
#include "IccCmdLineUtil.h"

class CubeFile
{
public:
  explicit CubeFile(const char* szFilename) : m_f(fopen(szFilename, "rb")) {}
  ~CubeFile() { close(); }

  void close()
  {
    if (m_f)
      fclose(m_f);
    m_f = nullptr;
  }

  bool parseHeader()
  {
    if (!m_f)
      return false;

    bool bAddBlankLine = false;
    while (!isEOF()) {
      long pos = ftell(m_f);
      if (pos < 0) {
        printf("header parsing error\n");
        return false;
      }
      std::string line = getNextLine();
      // Adobe Cube 1.0 sections 5.5 and 5.7 allow spaces and tabs.
      // Normalize the keyword separator without changing quoted titles.
      line.erase(0, line.find_first_not_of(" \t"));
      if (!line.empty() && line[0] != '#') {
        size_t sep = line.find_first_of(" \t");
        if (sep != std::string::npos)
          line[sep] = ' ';
      }

      if (line.empty()) {
        if (m_comments.size()) {
          bAddBlankLine = true;
        }
      }
      else if (line[0] == '+' || line[0] == '-' || line[0] == '.' || (line[0] >= '0' && line[0] <= '9')) {
        // Let the table parser read the first numeric row.
        if (fseek(m_f, pos, SEEK_SET) != 0) {
          printf("header parsing error\n");
          return false;
        }
        break;
      }
      else if (line.substr(0, 6) == "TITLE ") {
        if (m_title.size()) {
          m_title += "\n";
        }
        m_title += getTitle(line.c_str() + 6);
      }
      else if (line[0] == '#') {
        if (bAddBlankLine) {
          m_comments += "\n";
        }
        if (line[1]==' ')
          m_comments += line.c_str() + 2;
        else
          m_comments += line.c_str() + 1;
        m_comments += '\n';

        bAddBlankLine = false;
      }
      else if (line.substr(0, 12) == "LUT_1D_SIZE ") {
        printf("1DLUTs are not supported\n");
        return false;
      }
      else if (line.substr(0, 12) == "LUT_3D_SIZE ") {
        int64_t temp;
        if (!parseInteger(line.c_str() + 12, temp)) {
          printf("Invalid LUT_3D_SIZE value\n");
          return false;
        }
        if (temp < 2) {
            printf("LUT too small to process\n");
            return false;
        }
        if (temp > 255) {
            printf("LUT too large to process\n");
            return false;
        }
        m_sizeLut3D = static_cast<icUInt8Number>(temp);
      }
      else if (line.substr(0, 19) == "LUT_3D_INPUT_RANGE ") {
        const char* cursor = line.c_str() + 19;
        icFloatNumber minVal, maxVal;
        if (!parseNextFloat(cursor, minVal) || !parseNextFloat(cursor, maxVal) ||
            hasTrailingData(cursor)) {
          printf("Invalid LUT_3D_INPUT_RANGE value\n");
          return false;
        }
        m_fMinInput[0] = m_fMinInput[1] = m_fMinInput[2] = minVal;
        m_fMaxInput[0] = m_fMaxInput[1] = m_fMaxInput[2] = maxVal;
      }
      else if (line.substr(0, 11) == "DOMAIN_MIN ") {
        const char* cursor = line.c_str() + 11;
        if (!parseNextFloat(cursor, m_fMinInput[0])) {
          printf("Invalid DOMAIN_MIN value\n");
          return false;
        }
        if (!parseNextFloat(cursor, m_fMinInput[1])) {
          m_fMinInput[1] = m_fMinInput[2] = m_fMinInput[0];
        }
        else if (!parseNextFloat(cursor, m_fMinInput[2])) {
          m_fMinInput[2] = m_fMinInput[1];
        }
        if (hasTrailingData(cursor)) {
          printf("Invalid DOMAIN_MIN value\n");
          return false;
        }
      }
      else if (line.substr(0, 11) == "DOMAIN_MAX ") {
        const char* cursor = line.c_str() + 11;
        if (!parseNextFloat(cursor, m_fMaxInput[0])) {
          printf("Invalid DOMAIN_MAX value\n");
          return false;
        }
        if (!parseNextFloat(cursor, m_fMaxInput[1])) {
          m_fMaxInput[1] = m_fMaxInput[2] = m_fMaxInput[0];
        }
        else if (!parseNextFloat(cursor, m_fMaxInput[2])) {
          m_fMaxInput[2] = m_fMaxInput[1];
        }
        if (hasTrailingData(cursor)) {
          printf("Invalid DOMAIN_MAX value\n");
          return false;
        }
      }
      else if (line.substr(0, 18) == "LUT_IN_VIDEO_RANGE") {
        printf("Unsupported LUT_IN_VIDEO_RANGE: video-range scaling is not implemented\n");
        return false;
      }
      else if (line.substr(0, 19) == "LUT_OUT_VIDEO_RANGE") {
        printf("Unsupported LUT_OUT_VIDEO_RANGE: video-range scaling is not implemented\n");
        return false;
      }
      else {
        // A line of the .cube FILE, not an argv operand -- the stronger vector of
        // the two, because a downloaded LUT is not something the caller typed.
        printf("Unknown keyword '%s'\n", icSanitizeConsoleText(line).c_str());
        return false;
      }
    }

    // Check the actual float endpoints used by CIccSingleSampledCurve.
    // Distinct textual bounds can coincide after conversion (#3096).
    for (int channel = 0; channel < 3; ++channel) {
      const icFloatNumber span = m_fMaxInput[channel] - m_fMinInput[channel];
      if (!(span > 0) || !std::isfinite(span)) {
        printf("Invalid Cube input range for channel %d: expected a positive finite span\n",
               channel + 1);
        return false;
      }
    }
    return !isEOF();
  }

  std::string getDescription() { return m_title; }
  std::string getCopyright() { return m_comments; }

  icFloatNumber* getMinInput() { return m_fMinInput; }
  icFloatNumber* getMaxInput() { return m_fMaxInput; }

  bool isCustomInputRange() const
  {
    for (int channel = 0; channel < 3; ++channel) {
      if (m_fMinInput[channel] != 0.0f || m_fMaxInput[channel] != 1.0f)
        return true;
    }
    return false;
  }

  icUInt8Number sizeLut3D() const { return m_sizeLut3D; }
  bool parse3DTable(CIccCLUT& lut)
  {
    // The row-to-node mapping below assumes the uniform three-input,
    // three-output grid that Init() built from LUT_3D_SIZE. Check that shape
    // against the real sample count so no row can index past the array.
    const icUInt32Number nGrid = lut.GridPoints();
    const icUInt32Number num = lut.NumPoints();
    const icUInt64Number clutSampleCount = (icUInt64Number)num * lut.GetOutputChannels();
    const icUInt64Number nGridNodes = (icUInt64Number)nGrid * nGrid * nGrid;
    if (lut.GetInputDim() != 3 || lut.GetOutputChannels() != 3 ||
        lut.GridPoint(1) != nGrid || lut.GridPoint(2) != nGrid ||
        clutSampleCount != 3 * nGridNodes) {
      printf("Unsupported 3DLUT layout\n");
      return false;
    }

    icUInt32Number n = 0;
    while (n < num && !isEOF()) {
      std::string line = getNextLine();

      //Skip empty and commented lines
      if (line.empty() || line[0] == '#')
        continue;
      const char* cursor = line.c_str();

      // A .cube table and an ICC CLUT disagree about which input axis varies
      // fastest, so the rows cannot be copied across in file order.  A .cube
      // table runs the red index fastest and blue slowest, while CIccCLUT::Init()
      // lays the grid out the other way round: m_DimSize[] shrinks as the channel
      // index rises, so input channel 0 (red) carries the largest stride and
      // varies slowest.  Streaming row n into entry n therefore transposes the
      // first and last input axes, which is why an identity .cube used to swap
      // red and blue -- source (1,0,0) came back as (0,0,1) (#1843).  Recover the
      // row's (r,g,b) grid coordinate from its ordinal and write the triplet at
      // the matching ICC offset instead.  num is bounded by 255^3 above, so the
      // offset cannot overflow icUInt32Number.
      const icUInt32Number r = n % nGrid;
      const icUInt32Number g = (n / nGrid) % nGrid;
      const icUInt32Number b = n / (nGrid * nGrid);
      icFloatNumber* pEntry = lut.GetData(3 * ((r * nGrid + g) * nGrid + b));

      if (!parseNextFloat(cursor, pEntry[0]) || !parseNextFloat(cursor, pEntry[1]) ||
          !parseNextFloat(cursor, pEntry[2]) || hasTrailingData(cursor)) {
        printf("Invalid 3DLUT entry\n");
        return false;
      }

      n++;
    }
    if (n != num) {
      printf("Incomplete 3DLUT table\n");
      return false;
    }

    while (!isEOF()) {
      std::string line = getNextLine();
      if (!line.empty() && line[0] != '#') {
        printf("Too many 3DLUT entries\n");
        return false;
      }
    }

    // Blank lines are legal here. A read error or a discarded overlong
    // line can also look blank, even after all expected rows were read.
    return !m_bStreamUnusable && !ferror(m_f);
  }

protected:
  static bool isSpace(char c)
  {
    return std::isspace(static_cast<unsigned char>(c)) != 0;
  }

  bool parseNextFloat(const char*& str, icFloatNumber& value)
  {
    while (*str && isSpace(*str))
      str++;

    if (!*str || *str == '#')
      return false;

    errno = 0;
    char* end = nullptr;
    double temp = std::strtod(str, &end);
    // Adobe Cube 1.0 values are decimal reals and ICC.2 stores them as
    // float32Number, so tiny values round to the nearest float (a subnormal
    // or signed zero). Only overflow is unrepresentable. parseHeader()
    // rejects bounds whose rounded span collapses (#3096).
    const bool bUnderflow = errno == ERANGE && std::fabs(temp) <= DBL_MIN;
    if (end == str || (errno == ERANGE && !bUnderflow) || !std::isfinite(temp) ||
        temp < -FLT_MAX || temp > FLT_MAX)
      return false;

    const char* tokenEnd = end;
    if (*tokenEnd && !isSpace(*tokenEnd) && *tokenEnd != '#')
      return false;

    value = (icFloatNumber)temp;
    str = end;
    return true;
  }

  bool parseInteger(const char* str, int64_t& value)
  {
    while (*str && isSpace(*str))
      str++;

    if (!*str || *str == '#')
      return false;

    errno = 0;
    char* end = nullptr;
    long long temp = std::strtoll(str, &end, 10);
    if (end == str || errno == ERANGE)
      return false;

    if (*end && !isSpace(*end) && *end != '#')
      return false;
    if (hasTrailingData(end))
      return false;

    value = (int64_t)temp;
    return true;
  }

  bool hasTrailingData(const char* str)
  {
    while (*str && isSpace(*str))
      str++;

    return *str && *str != '#';
  }

  std::string getTitle(const char* str)
  {
    std::string rv;
    while (*str && isSpace(*str))
      str++;
    bool bNeedQuote = false;
    if (*str == '\"') {
      bNeedQuote = true;
      str++;
    }
    while (*str && (!bNeedQuote || *str != '\"')) {
      rv += *str++;
    }

    return rv;
  }

  // ferror() belongs in this test as much as feof().  A read that FAILS -- a directory
  // (EISDIR), an I/O error mid-file -- makes fgetc() return EOF while leaving feof()
  // FALSE and setting ferror() instead, so getNextLine() returned an empty string and
  // the three `while (!isEOF())` loops below never advanced: iccFromCube spun forever
  // on a directory argument, at exit code 124 under any timeout (#2414, CWE-835).
  //
  // This is the whole fix, deliberately.  Probing the path with icIsReadableFile()
  // before opening it looks like the tidier guard and is a REGRESSION: the probe
  // opens, reads and closes, so a second fopen() of a single-reader FIFO blocks on a
  // writer that has already been consumed.  Measured -- `mkfifo p; cat x.cube > p &`
  // then iccFromCube on p exits 254 here and hung at 124 with that guard in place.
  // Validate the stream you are holding, not the path you are about to open again.
  //
  // m_bStreamUnusable is the second arm, and it comes from the sibling defect (#2442).
  // The ferror() test above cannot reach an ENDLESSLY READABLE stream: getNextLine()'s
  // own `while ((c = fgetc(m_f)) != EOF && c != '\n')` never consults isEOF(), so on a
  // stream that always yields a byte and never a newline neither EOF nor ferror() ever
  // arrives and the read loop spins inside a single getNextLine() call.  /dev/zero hung
  // at 124 with a flat RSS -- CPU exhaustion, not an allocation blow-up (CWE-835).
  // getNextLine() bounds what it CONSUMES and raises this flag, which routes that case
  // into the same three `while (!isEOF())` loops the ferror() arm already terminates.
  bool isEOF() const { return m_bStreamUnusable || feof(m_f) || ferror(m_f); }

// Longest line iccFromCube keeps the text of.  The .cube format sets no line
// length limit, but reading a line unbounded would let one pathological line
// drive an unbounded allocation, so a cap stays -- sized so that real titles,
// comment blocks and table rows all fit well inside it rather than sitting just
// above the longest row seen in practice.
#define MAX_LINE_LEN 8192u

// Longest line iccFromCube will CONSUME, as opposed to keep the text of (#2442).
// The two caps are separate on purpose.  MAX_LINE_LEN bounds the string that comes
// back, and characters past it are deliberately still READ so that the tail of an
// over-long line is not returned as the next call's "line" (#1843) -- which means
// MAX_LINE_LEN on its own places no bound at all on how long the loop below runs.
//
// Adobe Cube 1.0 section 5.3 limits lines to 250 bytes. Keep the larger
// historical limits for existing files with longer titles or comments.
#define MAX_LINE_CONSUME_LEN (8u * MAX_LINE_LEN)

  std::string getNextLine()
  {
    std::string rv;
    int c;
    icUInt32Number nConsumed = 0;

    // Consume to the end of the physical line, not merely to MAX_LINE_LEN.  The
    // previous loop stopped once it had taken MAX_LINE_LEN characters *without*
    // consuming the rest of the line, so the tail came back as the following
    // call's "line" and was then parsed as a keyword or a table row in its own
    // right.  A 300-character comment was enough to make an otherwise readable .cube fail with
    // "Unknown keyword 'xxx...'" (#1843).  Characters past the cap are dropped
    // from the returned text instead of being re-read: that leaves an over-long
    // table row short of its three floats, so it is rejected explicitly by
    // parse3DTable() rather than silently misread as a different row.
    while ((c = fgetc(m_f)) != EOF && c != '\n') {
      // Counted before the '\r' skip below, because what has to be bounded is the
      // work this loop does, not the text it keeps -- a stream of bare carriage
      // returns is exactly as endless as a stream of any other byte.
      if (++nConsumed > MAX_LINE_CONSUME_LEN) {
        // Fail the parse rather than resume mid-line.  Returning the truncated text
        // here would hand a fragment to the caller to be parsed as a keyword or a
        // table row in its own right, which is the #1843 defect the consume-to-EOL
        // loop was written to fix; and resuming at the cut point would make the
        // remainder the next call's line, which is the same thing one call later.
        // Dropping the text and marking the stream unusable ends the parse instead:
        // isEOF() now reports true, so parseHeader() returns false through
        // `return !isEOF()` and parse3DTable()'s table loop stops short of its row
        // count and reports an incomplete table.  Its TRAILING loop is the
        // exception and checks m_bStreamUnusable directly -- an empty line is legal
        // there, so "the stream gave up" and "a blank line" arrive looking alike;
        // see the comment on that return.  All three routes end in main() printing
        // "Unable to parse", naming the file.
        printf("Line longer than %u characters\n", (unsigned int)MAX_LINE_CONSUME_LEN);
        m_bStreamUnusable = true;
        rv.clear();
        return rv;
      }

      if (c == '\r') //skip unsupported carriage returns
        continue;

      if (rv.size() < MAX_LINE_LEN)
        rv += static_cast<char>(static_cast<unsigned char>(c));
    }

    return rv;
  }

  FILE* m_f;
  // The header and table share a single stream and its failure state.
  bool m_bStreamUnusable = false;

  icUInt8Number m_sizeLut3D = 0;
  icFloatNumber m_fMinInput[3] = { 0.0f, 0.0f, 0.0f };
  icFloatNumber m_fMaxInput[3] = { 1.0f, 1.0f, 1.0f };

  std::string m_title;
  std::string m_comments;

};

int main(int argc, char* argv[])
{
  if (argc != 3) {
    printf("Usage: iccFromCube cube_file output_icc_file\n");
    printf("Built with IccProfLib version " ICCPROFLIBVER "\n");

    return argc <= 2 ? 0 : 1;
  }

  // #2414: both operands are echoed by the failure paths below, so a path carrying
  // terminal control sequences reached the console verbatim (#2406).  Sanitized once
  // here rather than at each printf; CubeFile and SaveIccProfile still receive the
  // real path.
  std::string srcName = icSanitizeConsoleText(argv[1]);
  std::string dstName = icSanitizeConsoleText(argv[2]);

  CubeFile cube(argv[1]);

  if (!cube.parseHeader()) {
    printf("Unable to parse '%s'\n", srcName.c_str());
    return -2;
  }

  if (!cube.sizeLut3D()) {
    printf("3DLUT not found in '%s'\n", srcName.c_str());
    return -3;
  }

  CIccProfile profile;

  //Initialize profile header
  profile.InitHeader();
  profile.m_Header.version = icVersionNumberV5;
  profile.m_Header.colorSpace = icSigRgbData;
  profile.m_Header.pcs = icSigRgbData;
  profile.m_Header.deviceClass = icSigLinkClass;

  //Create A2B0 Tag with LUT
  CIccTagMultiProcessElement* pTag = new CIccTagMultiProcessElement(3, 3);
  if (cube.isCustomInputRange()) {
    icFloatNumber* minVal = cube.getMinInput();
    icFloatNumber* maxVal = cube.getMaxInput();
    CIccMpeCurveSet* pCurves = new CIccMpeCurveSet(3);
    CIccSingleSampledCurve* pCurve0 = new CIccSingleSampledCurve(minVal[0], maxVal[0]);
    
    pCurve0->SetSize(2);
    pCurve0->GetSamples()[0] = 0;
    pCurve0->GetSamples()[1] = 1;

    pCurves->SetCurve(0, pCurve0);

    CIccSingleSampledCurve* pCurve1 = pCurve0;
    if (minVal[1] != minVal[0] || maxVal[1] != maxVal[0]) {
      pCurve1 = new CIccSingleSampledCurve(minVal[1], maxVal[1]);

      pCurve1->SetSize(2);
      pCurve1->GetSamples()[0] = 0;
      pCurve1->GetSamples()[1] = 1;
    }

    pCurves->SetCurve(1, pCurve1);

    CIccSingleSampledCurve* pCurve2 = pCurve0;

    if (minVal[2] != minVal[0] || maxVal[2] != maxVal[0]) {
      if (minVal[2] == minVal[1] && maxVal[2] == maxVal[1])
        pCurve2 = pCurve1;
      else {
        pCurve2 = new CIccSingleSampledCurve(minVal[2], maxVal[2]);

        pCurve2->SetSize(2);
        pCurve2->GetSamples()[0] = 0;
        pCurve2->GetSamples()[1] = 1;
      }
    }

    pCurves->SetCurve(2, pCurve2);

    pTag->Attach(pCurves);
  }

  CIccMpeCLUT* pMpeCLUT = new CIccMpeCLUT();
  CIccCLUT* pCLUT = new CIccCLUT(3, 3);
  
  if (!pCLUT->Init(cube.sizeLut3D()) ) {
    printf("Unable to create LUT from '%s'\n", srcName.c_str());
    delete pCLUT;
    delete pMpeCLUT;
    delete pTag;
    return -4;
  }

  if (!cube.parse3DTable(*pCLUT)) {
    printf("Unable to parse LUT from '%s'\n", srcName.c_str());
    delete pCLUT;
    delete pMpeCLUT;
    delete pTag;
    return (-4);
  }

  pMpeCLUT->SetCLUT(pCLUT);
  pTag->Attach(pMpeCLUT);

  profile.AttachTag(icSigAToB0Tag, pTag);

  cube.close();

  //Add description Tag
  CIccTagMultiLocalizedUnicode* pTextTag = new CIccTagMultiLocalizedUnicode();
  std::string desc = cube.getDescription();
  if (desc.size()) {
    // remove escape sequences and malicious commands
    std::string cleanText = icSanitizeTagText(desc);
    pTextTag->SetText(cleanText.c_str());
  }
  else {
    pTextTag->SetText((std::string("Device link created from ") + argv[1]).c_str());
  }
  profile.AttachTag(icSigProfileDescriptionTag, pTextTag);


  //Add copyright Tag -- required in every profile (ICC.2).  Emit it
  //unconditionally, using the cube comments when present and a default otherwise,
  //so the output is not missing a required tag when the cube had no comments (#1379).
  pTextTag = new CIccTagMultiLocalizedUnicode();
  std::string copyright = cube.getCopyright();
  if (copyright.size()) {
    // remove escape sequences and malicious commands
    std::string cleanText = icSanitizeTagText(copyright);
    pTextTag->SetText(cleanText.c_str());
  }
  else
    pTextTag->SetText("Copyright ICC");
  profile.AttachTag(icSigCopyrightTag, pTextTag);

  // ICC.2:2023 8.6 allows optional profile sequence information. Describe
  // the single Cube-derived stage for consumers that display it (#1379).
  CIccTagProfileSeqDesc* pSeqTag = new CIccTagProfileSeqDesc();
  CIccProfileDescStruct seqDesc;
  seqDesc.m_deviceMfg = 0;
  seqDesc.m_deviceModel = 0;
  seqDesc.m_attributes = 0;
  seqDesc.m_technology = (icTechnologySignature)0;
  seqDesc.m_deviceMfgDesc.SetType(icSigMultiLocalizedUnicodeType);
  ((CIccTagMultiLocalizedUnicode*)seqDesc.m_deviceMfgDesc.GetTag())->SetText("International Color Consortium");
  seqDesc.m_deviceModelDesc.SetType(icSigMultiLocalizedUnicodeType);
  ((CIccTagMultiLocalizedUnicode*)seqDesc.m_deviceModelDesc.GetTag())->SetText(
    (std::string("Device link created from ") + argv[1]).c_str());
  pSeqTag->m_Descriptions->push_back(seqDesc);
  profile.AttachTag(icSigProfileSequenceDescTag, pSeqTag);

  if (SaveIccProfile(argv[2], &profile)) {
    printf("'%s' successfully created\n", dstName.c_str());
  }
  else {
    printf("Unable to save profile '%s'\n", dstName.c_str());
    return 5;
  }

  return 0;
}
