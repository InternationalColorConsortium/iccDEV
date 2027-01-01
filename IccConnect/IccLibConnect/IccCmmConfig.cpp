/*
    File:       IccCmmConfig.cpp

    Contains:   Cmm application configuraiton objects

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
 // -Initial implementation by Max Derhak 1-11-2024
 //
 //////////////////////////////////////////////////////////////////////


#include "IccCmmConfig.h"
#include "IccCmmThread.h"
#include "IccTagMPE.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <errno.h>
#include <limits.h>
#include <cstdio>
#include <fstream>
#include <cstring>
#include <map>
#include <memory>
#include <new>
#include <set>
#include <utility>
#include "IccFileUtil.h"
#if !defined(_WIN32)
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

#ifdef USEICCDEVNAMESPACE
namespace iccDEV {
#endif

static bool icWriteString(FILE* f, const std::string& out)
{
  return out.empty() || fwrite(out.c_str(), 1, out.size(), f) == out.size();
}

static bool icFormatFloatValue(char* buf, size_t bufSize, int nDigits, int nPrecision, icFloatNumber v)
{
  int n;
  if (!nDigits)
    n = snprintf(buf, bufSize, " %.*f", nPrecision, v);
  else
    n = snprintf(buf, bufSize, " %*.*f", nDigits, nPrecision, v);

  return n >= 0 && (size_t)n < bufSize;
}

static const icChar* icGetJsonFloatColorEncoding(icFloatColorEncoding val)
{
  switch (val) {

  case icEncodeValue:
    return "value";

  case icEncodeFloat:
    return "float";

  case icEncodeUnitFloat:
    return "unitFloat";

  case icEncodePercent:
    return "percent";

  case icEncode8Bit:
    return "8Bit";

  case icEncode16Bit:
    return "16Bit";

  case icEncode16BitV2:
    return "16BitV2";

  default:
    return "unknown";
  }
}

static const char* clrEncNames[] = { "value", "float", "unitFloat", "percent",
                                     "8Bit", "16Bit", "16BitV2", nullptr };
static icFloatColorEncoding clrEncValues[] = { icEncodeValue, icEncodeFloat, icEncodeUnitFloat, icEncodePercent,
                                               icEncode8Bit, icEncode16Bit, icEncode16BitV2, icEncodeUnknown };

// Validate a caller-supplied encoding selector against the set of encodings the
// JSON config understands.  The argument is taken as a plain int, NOT an
// icFloatColorEncoding: the value arrives straight from a command-line integer
// (icParseIntArg) and may be outside the enum's defined range (0..icEncodeUnknown).
// Materializing such a value in an icFloatColorEncoding variable and then reading
// it is undefined behavior -- UBSan's -fsanitize=enum traps the load (issue #1422,
// "load of value 9, which is not a valid value for type 'icFloatColorEncoding'").
// Comparing the raw int against each (promoted) table entry keeps every load in
// range, so callers can range-check the int before they ever narrow it to the enum.
static bool icIsJsonColorEncoding(int v)
{
  int i;
  for (i = 0; clrEncNames[i]; i++) {
    if (v == (int)clrEncValues[i])
      return true;
  }

  return false;
}

static bool icParseIntArg(const char* arg, int& n, bool bAllowColon=false)
{
  char* end = NULL;
  long value;

  if (!arg || !*arg)
    return false;

  errno = 0;
  value = strtol(arg, &end, 10);
  if (errno || end == arg || value < INT_MIN || value > INT_MAX)
    return false;
  if (*end && !(bAllowColon && *end == ':'))
    return false;

  n = (int)value;
  return true;
}

static bool icParseFloatArg(const char* arg, icFloatNumber& n)
{
  char* end = NULL;
  double value;

  if (!arg || !*arg)
    return false;

  errno = 0;
  value = strtod(arg, &end);
  if (errno || end == arg || *end || !std::isfinite(value))
    return false;

  n = (icFloatNumber)value;
  return true;
}

icFloatColorEncoding icSetJsonColorEncoding(const char* szEncode)
{

  int i;
  for (i = 0; clrEncNames[i]; i++) {
    if (!stricmp(szEncode, clrEncNames[i]))
      break;
  }

  return clrEncValues[i];
}

bool jsonToValue(const json& j, icFloatColorEncoding& v)
{
  std::string str;
  if (!jsonToValue(j, str))
    return false;

  const icFloatColorEncoding encoding = icSetJsonColorEncoding(str.c_str());
  if (encoding == icEncodeUnknown)
    return false;

  v = encoding;
  return true;
}

const char* icGetJsonColorEncoding(icFloatColorEncoding v)
{
  int i;
  for (i = 0; clrEncNames[i]; i++) {
    if (v==clrEncValues[i])
      break;
  }

  return clrEncNames[i] ? clrEncNames[i] : clrEncNames[0];
}

static const char* fileEncNames[] = { "8Bit", "16Bit", "float", "sameAsSource", nullptr};
static icFloatColorEncoding fileEncValues[] = { icEncode8Bit, icEncode16Bit, icEncodeFloat, icEncodeUnknown };

// "sameAsSource" reads as icEncodeUnknown, so that value cannot report an
// unrecognized name.
static bool jsonToFileEncoding(const json& j, icFloatColorEncoding& v)
{
  std::string str;
  if (!jsonToValue(j, str))
    return false;

  for (int i = 0; fileEncNames[i]; i++) {
    if (!stricmp(str.c_str(), fileEncNames[i])) {
      v = fileEncValues[i];
      return true;
    }
  }

  return false;
}

// JSON Schema integers include 9.0, which jsonToValue<icUInt8Number> refuses.
static bool jsonToUInt8(const json& j, icUInt8Number& v)
{
  double value;
  if (!jsonToValue(j, value) || value < 0 || value > 255 || std::floor(value) < value)
    return false;

  v = static_cast<icUInt8Number>(value);
  return true;
}

const char* icGetJsonFileEncoding(icFloatColorEncoding v)
{

  int i;
  for (i = 0; fileEncNames[i]; i++) {
    if (v == fileEncValues[i])
      break;
  }

  return fileEncNames[i] ? fileEncNames[i] : clrEncNames[0];
}



CIccCfgDataApply::CIccCfgDataApply()
{
  reset();
}

void CIccCfgDataApply::reset()
{
  m_debugCalc = false;
  m_srcType = icCfgColorData;
  m_srcSpace = icSigUnknownData;
  m_srcEncoding = icEncodeUnknown;
  m_srcFile.clear();
  m_dstType = icCfgColorData;
  m_dstFile.clear();
  m_dstEncoding = icEncodeValue;
  m_dstDigits = 9;
  m_dstPrecision = 4;
}

bool jsonToValue(const json& j, icCfgDataType& v)
{
  std::string str;
  if (jsonToValue(j, str)) {
    if (str == "colorData")
      v = icCfgColorData;
    else if (str == "legacy")
      v = icCfgLegacy;
    else if (str == "it8")
      v = icCfgIt8;
    else
      return false;
  }
  else
    return false;

  return true;
}

void jsonSetValue(json& j, const char* szName, icCfgDataType v)
{
  if (v == icCfgColorData)
    j[szName] = "colorData";
  else if (v == icCfgLegacy)
    j[szName] = "legacy";
  else if (v == icCfgIt8)
    j[szName] = "it8";
}



int CIccCfgDataApply::fromArgs(const char** args, int nArg, bool bReset)
{
  if (nArg < 2) {
    return 0;
  }

  if (bReset)
    reset();

  m_srcType = icCfgLegacy;
  m_srcFile = args[0];

  m_dstType = icCfgLegacy;
  m_dstFile.clear();

  //Setup destination encoding
  int nDstEncoding;
  if (!icParseIntArg(args[1], nDstEncoding, true))
    return 0;

  // Range-check the parsed integer while it is still an int.  Casting an
  // out-of-range value (the fuzz PoC for #1422 passes 9; the enum only defines
  // 0..icEncodeUnknown) to icFloatColorEncoding and then loading it is UB, so
  // reject first and only narrow to the enum once the value is known valid.
  if (!icIsJsonColorEncoding(nDstEncoding))
    return 0;
  m_dstEncoding = (icFloatColorEncoding)nDstEncoding;

  // Decode the optional encoding[:precision[:digits]] formatting suffix.
  // Two defects here (#1860): the digits field was read with the cursor still
  // parked ON its ':' separator, so "0:2:8" ran atoi(":8") and silently produced
  // 0 -- the requested total width was discarded and output came out unpadded.
  // And both fields used bare atoi(), which cannot fail: "0:x:y" quietly became
  // precision 0 / digits 0 rather than being rejected, and a value above 255 was
  // truncated by the narrowing cast to icUInt8Number.  Parse and range-check both
  // fields the same way the encoding selector above is handled, and bound them to
  // what the "%<digits>.<precision>lf " format string can meaningfully carry.
  const char *colon = strchr(args[1], ':');
  if (colon) {
    int nPrecision;

    colon++;
    if (!icParseIntArg(colon, nPrecision, true) || nPrecision < 0 || nPrecision > 99)
      return 0;
    m_dstPrecision = (icUInt8Number)nPrecision;
    m_dstDigits = (icUInt8Number)(5 + m_dstPrecision);

    colon = strchr(colon, ':');
    if (colon) {
      int nDigits;

      colon++;
      if (!icParseIntArg(colon, nDigits) || nDigits < 0 || nDigits > 99)
        return 0;
      m_dstDigits = (icUInt8Number)nDigits;
    }
  }
  
  return 2;
}

bool CIccCfgDataApply::fromJson(const json& j, bool bReset)
{
  if (!j.is_object())
    return false;

  CIccCfgDataApply parsed;
  if (!bReset)
    parsed = *this;

  if (j.contains("debugCalc") && !jsonToValue(j["debugCalc"], parsed.m_debugCalc))
    return false;

  if (j.contains("srcType") && !jsonToValue(j["srcType"], parsed.m_srcType))
    return false;
  if (j.contains("srcSpace") && !jsonToColorSpace(j["srcSpace"], parsed.m_srcSpace))
    return false;
  if (j.contains("srcEncoding") && !jsonToValue(j["srcEncoding"], parsed.m_srcEncoding))
    return false;
  // The other formats hold their own encoding.
  if (parsed.m_srcEncoding != icEncodeUnknown && parsed.m_srcType != icCfgIt8)
    return false;
  // A null srcFile selects the inline colorData section; -exportcfganddata writes it.
  if (j.contains("srcFile") && !j["srcFile"].is_null() && !jsonToValue(j["srcFile"], parsed.m_srcFile))
    return false;

  if (j.contains("dstType") && !jsonToValue(j["dstType"], parsed.m_dstType))
    return false;
  if (j.contains("dstFile") && !jsonToValue(j["dstFile"], parsed.m_dstFile))
    return false;
  if (j.contains("dstEncoding") && !jsonToValue(j["dstEncoding"], parsed.m_dstEncoding))
    return false;

  if (j.contains("dstDigits") && !jsonToUInt8(j["dstDigits"], parsed.m_dstDigits))
    return false;
  if (j.contains("dstPrecision") && !jsonToUInt8(j["dstPrecision"], parsed.m_dstPrecision))
    return false;

  *this = parsed;
  return true;
}

void CIccCfgDataApply::toJson(json& j) const
{
  if (m_debugCalc)
    j["debugCalc"] = m_debugCalc;

  jsonSetValue(j, "srcType", m_srcType);
  if (m_srcSpace != icSigUnknownData) {
    char buf[30];
    j["srcSpace"] = icGetColorSigStr(buf, 30, m_srcSpace);
  }
  if (m_srcEncoding != icEncodeUnknown)
    j["srcEncoding"] = icGetJsonColorEncoding(m_srcEncoding);

  if (m_srcFile.size() != size_t(0))
    j["srcFile"] = m_srcFile;

  jsonSetValue(j, "dstType", m_dstType);
  if (m_dstFile.size() != size_t(0))
    j["dstFile"] = m_dstFile;

  if (m_dstEncoding != icEncodeValue)
    j["dstEncoding"] = icGetJsonColorEncoding(m_dstEncoding);

  if (m_dstDigits != 9)
    j["dstDigits"] = m_dstDigits;

  if (m_dstPrecision != 4)
    j["dstPrecision"] = m_dstPrecision;
}

CIccCfgImageApply::CIccCfgImageApply()
{
  reset();
}

bool jsonToValue(const json& j, icDstBool& v)
{
  if (j.is_boolean())
    v = j.get<bool>() ? icDstBoolTrue : icDstBoolFalse;
  else if (j.is_string()) {
    std::string str = j.get<std::string>();
    if (str == "true")
      v = icDstBoolTrue;
    else if (str == "false")
      v = icDstBoolFalse;
    else if (str == "sameAsSource")
      v = icDstBoolFromSrc;
    else
      return false;
  }
  else
    return false;

  return true;
}

void CIccCfgImageApply::reset()
{
  m_srcImgFile.clear();
  m_dstImgFile.clear();
  m_srcIfd = 0;
  m_srcIfdSpecified = false;
  m_srcBase = false;
  m_dstEncoding = icEncode8Bit;
  m_dstCompression = icDstBoolTrue;
  m_dstPlanar = icDstBoolFalse;
  m_dstEmbedIcc = icDstBoolTrue;
  m_dstTileWidth = m_dstTileHeight = 0;
  m_dstBigTiff = false;
  m_dstStripRows = 0;
}

int CIccCfgImageApply::fromArgs(const char** args, int nArg, bool bReset)
{
  if (nArg < 6) {
    return 0;
  }

  if (bReset)
    reset();

  m_srcImgFile = args[0];
  m_dstImgFile = args[1];

  // The destination encoding arrives as a positional selector, not as an
  // icFloatColorEncoding value: 0 asks for the source image's own sample format
  // and 1..3 name the three formats the TIFF writer emits (8 bit, 16 bit, float).
  // The selector used to be read with bare atoi() and the switch shared its
  // default label with case 1, so a non-numeric selector and every out-of-range
  // one alike were silently answered with an 8-bit file and an exit status of 0
  // (#1996).  That mattered in practice because the iccApplyProfiles usage text
  // advertised "4 - icEncodeFloat" from 1f0a9dd2 onwards while float has always
  // been 3 here: following the shipped documentation produced an 8-bit result
  // with nothing to distinguish it from a request that was honoured.  Parse
  // strictly and refuse a selector this switch does not define.  Returning 0 is
  // how the sibling CIccCfgDataApply::fromArgs above reports a bad encoding
  // selector, and the sole caller (iccApplyProfiles) already turns it into
  // "Unable to parse configuration arguments" followed by Usage().
  int n;
  if (!icParseIntArg(args[2], n))
    return 0;

  switch (n)
  {
    case 0:
      m_dstEncoding = icEncodeUnknown;
      break;

    case 1:
      m_dstEncoding = icEncode8Bit;
      break;

    case 2:
      m_dstEncoding = icEncode16Bit;
      break;

    case 3:
      m_dstEncoding = icEncodeFloat;
      break;

    default:
      return 0;
  }

  // The three flags that follow are documented as 0/1 but were read with bare
  // atoi() too, which cannot fail: a typo or an empty string became 0 and was
  // indistinguishable from an explicit "off".  Parse them the same way, then keep
  // the existing non-zero-is-true rule so a caller that has been passing some
  // other non-zero integer still gets the behaviour it had.
  int nFlag;

  if (!icParseIntArg(args[3], nFlag))
    return 0;
  m_dstCompression = nFlag != 0 ? icDstBoolTrue : icDstBoolFalse;

  if (!icParseIntArg(args[4], nFlag))
    return 0;
  m_dstPlanar = nFlag != 0 ? icDstBoolTrue : icDstBoolFalse;

  if (!icParseIntArg(args[5], nFlag))
    return 0;
  m_dstEmbedIcc = nFlag != 0 ? icDstBoolTrue : icDstBoolFalse;

  return 6;
}

static void setDstBool(json &j, const char *szName, icDstBool v)
{
  if (v == icDstBoolTrue)
    j[szName] = true;
  else if (v == icDstBoolFalse)
    j[szName] = false;
  else if (v == icDstBoolFromSrc) // Compare, don't assign
    j[szName] = "sameAsSource";
  else
    j[szName] = nullptr; //  handle unexpected values
}

bool CIccCfgImageApply::fromJson(const json& j, bool bReset)
{
  if (!j.is_object())
    return false;

  if (bReset)
    reset();

  if (j.contains("srcImageFile") && !jsonToValue(j["srcImageFile"], m_srcImgFile))
    return false;
  if (j.contains("dstImageFile") && !jsonToValue(j["dstImageFile"], m_dstImgFile))
    return false;
  if (j.contains("srcBase")) {
    if (!j["srcBase"].is_boolean())
      return false;
    m_srcBase = j["srcBase"].get<bool>();
  }
  if (j.contains("srcIfd")) {
    const json &value = j["srcIfd"];
    if (!value.is_number())
      return false;
    const double directory = value.get<double>();
    if (!std::isfinite(directory) || directory < 0 || directory > 4095 ||
        std::floor(directory) < directory)
      return false;
    m_srcIfd = static_cast<unsigned int>(directory);
    m_srcIfdSpecified = true;
  }
  
  if (j.contains("dstEncoding") && !jsonToFileEncoding(j["dstEncoding"], m_dstEncoding))
    return false;
  if (j.contains("dstCompression") && !jsonToValue(j["dstCompression"], m_dstCompression))
    return false;
  if (j.contains("dstPlanar") && !jsonToValue(j["dstPlanar"], m_dstPlanar))
    return false;
  if (j.contains("dstEmbedIcc") && !jsonToValue(j["dstEmbedIcc"], m_dstEmbedIcc))
    return false;
  unsigned int width = m_dstTileWidth, height = m_dstTileHeight;
  for (const char *key : {"dstTileWidth", "dstTileHeight"}) {
    if (j.contains(key)) {
      const json &value = j[key];
      if (!value.is_number())
        return false;
      // JSON Schema integers include 16.0 and 1.6e1. Every uint32 value is
      // exactly representable as double; validate before the narrowing cast.
      const double dimension = value.get<double>();
      if (!std::isfinite(dimension) || dimension < 0 || dimension > UINT32_MAX ||
          std::floor(dimension) < dimension)
        return false;
      if (key == std::string("dstTileWidth"))
        width = static_cast<unsigned int>(dimension);
      else
        height = static_cast<unsigned int>(dimension);
    }
  }
  icUInt8Number stripRows = m_dstStripRows;
  if (j.contains("dstStripRows")) {
    const json &value = j["dstStripRows"];
    if (!value.is_number())
      return false;
    const double rows = value.get<double>();
    if (!std::isfinite(rows) || rows < 1 || rows > 64 || std::floor(rows) < rows)
      return false;
    stripRows = static_cast<icUInt8Number>(rows);
  }
  if ((width == 0) != (height == 0) ||
      (width && (stripRows || width % 16 || height % 16)))
    return false;
  if (j.contains("dstBigTiff")) {
    if (!j["dstBigTiff"].is_boolean())
      return false;
    m_dstBigTiff = j["dstBigTiff"].get<bool>();
  }
  m_dstTileWidth = width;
  m_dstTileHeight = height;
  m_dstStripRows = stripRows;

  return true;
}

void CIccCfgImageApply::toJson(json& j) const
{
  if (m_srcImgFile.size() != size_t(0))
    j["srcImageFile"] = m_srcImgFile;
  if (m_dstImgFile.size() != size_t(0))
    j["dstImageFile"] = m_dstImgFile;
  if (m_srcIfdSpecified || m_srcIfd)
    j["srcIfd"] = m_srcIfd;
  if (m_srcBase)
    j["srcBase"] = true;

  if (m_dstEncoding != icEncode8Bit)
    j["dstEncoding"] = icGetJsonFileEncoding(m_dstEncoding);

  setDstBool(j, "dstCompression", m_dstCompression);
  setDstBool(j, "dstPlanar", m_dstPlanar);
  setDstBool(j, "dstEmbedIcc", m_dstEmbedIcc);
  if (m_dstTileWidth) {
    j["dstTileWidth"] = m_dstTileWidth;
    j["dstTileHeight"] = m_dstTileHeight;
  }
  if (m_dstBigTiff)
    j["dstBigTiff"] = true;
  if (m_dstStripRows)
    j["dstStripRows"] = m_dstStripRows;
}

CIccCfgConnectOptions::CIccCfgConnectOptions()
{
  reset();
}

void CIccCfgConnectOptions::reset()
{
  m_nThreads = 1;
  m_bUseSearch = false;
}

bool CIccCfgConnectOptions::fromJson(const json& j, bool bReset)
{
  if (j.is_null())
    return true;

  if (!j.is_object())
    return false;

  if (bReset)
    reset();

  if (j.find("threads") != j.end()) {
    int nThreads = m_nThreads;
    if (!jsonToValue(j["threads"], nThreads) || nThreads < 0 ||
        nThreads > CIccThreadedCmm::GetMaxThreads())
      return false;
    m_nThreads = nThreads;
  }

  if (j.find("useSearch") != j.end()) {
    bool bUseSearch = m_bUseSearch;
    if (!jsonToValue(j["useSearch"], bUseSearch))
      return false;
    m_bUseSearch = bUseSearch;
  }

  return true;
}

void CIccCfgConnectOptions::toJson(json& j) const
{
  if (m_nThreads != 1)
    j["threads"] = m_nThreads;
  // Emitted only when set so -exportcfg output stays byte-identical for the
  // forward-chain configs that predate this option.
  if (m_bUseSearch)
    j["useSearch"] = m_bUseSearch;
}

CIccCfgCreateLink::CIccCfgCreateLink()
{
  reset();
}

void CIccCfgCreateLink::reset()
{
  m_linkFile.clear();
  m_linkType = icCfgCreateIccLinkV4;
  m_linkGridSize = 19;
  m_linkPrecision = 4;
  m_linkTitle.clear();
  m_linkMinRange = (icFloatNumber)0.0;
  m_linkMaxRange = (icFloatNumber)1.0;
  m_useSourceTransform = true;
}

int CIccCfgCreateLink::fromArgs(const char** args, int nArg, bool bReset)
{
  if (nArg < 8) {
    return 0;
  }

  if (bReset)
    reset();

  m_linkFile = args[0];

  int n = atoi(args[1]);
  int tempGridSize = atoi(args[2]);
  int o = atoi(args[3]);
  
  if (tempGridSize > 255)
    tempGridSize = 255;
  if (tempGridSize < 2)
    tempGridSize = 2;
  m_linkGridSize = (icUInt8Number)tempGridSize;

  switch (n)
  {
  case 0:
    m_linkType = o==0 ? icCfgCreateIccLinkV4 : icCfgCreateIccLinkV5;
    break;

  case 1:
    m_linkType = icCfgCreateTextCube;
    m_linkPrecision = (icUInt8Number)o;
    break;

  default:
    m_linkType = icCfgCreateIccLinkV4;
    break;
  }

  m_linkTitle = args[4];

  m_linkMinRange = (icFloatNumber)atof(args[5]);
  m_linkMaxRange = (icFloatNumber)atof(args[6]);

  m_useSourceTransform = atoi(args[7]) != 0;

  return 8;
}

// The value of a key, or null when the object has no such key. Reading an absent
// key of a const object with operator[] is undefined.
static const json& jsonMember(const json& j, const char* szKey)
{
  static const json null;
  const auto member = j.find(szKey);
  return member != j.end() ? *member : null;
}

bool CIccCfgCreateLink::fromJson(const json& j, bool bReset)
{
  if (!j.is_object())
    return false;

  if (bReset)
    reset();

  jsonToValue(jsonMember(j, "linkFile"), m_linkFile);

  std::string linkType;
  jsonToValue(jsonMember(j, "linkType"), linkType);
  if (!stricmp(linkType.c_str(), "cubeFile"))
    m_linkType = icCfgCreateTextCube;
  else if (!stricmp(linkType.c_str(), "iccDeviceLinkV5"))
    m_linkType = icCfgCreateIccLinkV5;
  else /*!stricmp(linkType.c_str(), "iccDeviceLinkV4")*/
    m_linkType = icCfgCreateIccLinkV4;

  jsonToValue(jsonMember(j, "linkGridSize"), m_linkGridSize);
  jsonToValue(jsonMember(j, "linkPrecision"), m_linkPrecision);
  jsonToValue(jsonMember(j, "linkTitle"), m_linkTitle);
  jsonToValue(jsonMember(j, "linkMinRange"), m_linkMinRange);
  jsonToValue(jsonMember(j, "linkMaxRange"), m_linkMaxRange);
  jsonToValue(jsonMember(j, "useSourceTransform"), m_useSourceTransform);

  return true;
}

void CIccCfgCreateLink::toJson(json& j) const
{
  if (m_linkFile.size() != size_t(0))
    j["linkFile"] = m_linkFile;

  switch (m_linkType) {
  case icCfgCreateTextCube:
    j["linkType"] = "cubeFile";
    j["linkPrecision"] = m_linkPrecision;
    break;
  default:
  case icCfgCreateIccLinkV4:
    j["linkType"] = "iccDeviceLinkV4";
    break;
  case icCfgCreateIccLinkV5:
    j["linkType"] = "iccDeviceLinkV5";
    break;
  }

  j["linkTitle"] = m_linkTitle;
  j["linkMinRange"] = m_linkMinRange;
  j["linkMaxRange"] = m_linkMaxRange;
  j["linkGridSize"] = m_linkGridSize;
  j["useSourceTransform"] = m_useSourceTransform;
}

CIccCfgProfile::CIccCfgProfile()
{
  reset();
}

void CIccCfgProfile::reset()
{
  m_useEmbedded = false;
  m_iccFile.clear();
  m_intent = icUnknownIntent;
  m_transform = icXformLutColor;
  m_iccEnvVars.clear();
  m_pccFile.clear();
  m_pccEnvVars.clear();
  m_adjustPcsLuminance = false;
  m_useD2BxB2Dx = false;
  m_useBPC = false;
  // ICC.2:2023 K.2.9: the HDR-to-SDR range conversion applies when the
  // profile flags indicate it; this control can only turn it off (#2981).
  m_useHToS = true;
  m_useV5SubProfile = false;
  m_interpolation = icInterpTetrahedral;
  m_nOverprint = icNamedColorOverWhite;
}

static const char* icIntentNames[] = { "perceptual", "relative", "saturation", "absolute" };

static bool icGetJsonRenderingIntent(const json& j, int& v)
{
  if (j.is_string()) {
    std::string str = j.get<std::string>();
    if (str == icIntentNames[icPerceptual])
      v = icPerceptual;
    else if (str == icIntentNames[icRelative])
      v = icRelative;
    else if (str == icIntentNames[icSaturation])
      v = icSaturation;
    else if (str == icIntentNames[icAbsolute])
      v = icAbsolute;
    else
      return false;
  }
  else if (j.is_number()) {
    int nIntent = icUnknownIntent;
    if (!jsonToValue(j, nIntent) ||
        nIntent < static_cast<int>(icPerceptual) ||
        nIntent > static_cast<int>(icAbsolute))
      return false;
    v = nIntent;
  }
  else
    return false;

  return true;
}

static const char* icGetRenderingIntentName(int nIntent)
{
  if (nIntent >= (int)icPerceptual && nIntent <= (int)icAbsolute)
    return icIntentNames[nIntent];

  return nIntent == icUnknownIntent ? "automatic" : "unknown";
}

// Transform names exposed by JSON and the (transform, overprint) pair they
// resolve to.  The named-color variants come on two axes that mirror the
// non-named color/colorimetric/spectral triad:
//
//  - PCS-side stem:
//    - "named"             -- auto/legacy: heuristic picks colorimetric or
//                              spectral based on useD2BxB2Dx and whether
//                              the profile declares spectralPCS.
//    - "namedColorimetric" -- pin to nmclPcsDataMbr; fail clean if absent.
//    - "namedSpectral"     -- pin to the overprint-correct spectral
//                              member; fail clean if absent.
//    - "namedDevice"       -- pin to nmclDeviceDataMbr (xform dst is the
//                              profile's colorSpace); fail clean if absent.
//
//  - Overprint suffix (spectral path only -- a no-op on the other stems,
//    since neither nmclPcsDataMbr nor nmclDeviceDataMbr varies by
//    substrate): "" / "OnBlack" / "OnGray" selects 'spec' / 'spcb' /
//    'spcg' from the spectral array.
//
// Keep all three arrays in lock-step.
static const char* icTranNames[] = { "default",
                                     "named", "namedOnBlack", "namedOnGray",
                                     "namedColorimetric", "namedColorimetricOnBlack", "namedColorimetricOnGray",
                                     "namedSpectral", "namedSpectralOnBlack", "namedSpectralOnGray",
                                     "namedDevice",
                                     "colorimetric", "spectral",
                                     "MCS", "preview", "gamut", "brdfParam",
                                     "brdfDirect", "brdfMcsParam" , nullptr };

static icXformLutType icTranValues[] = { icXformLutColor,
                                         icXformLutNamedColor, icXformLutNamedColor, icXformLutNamedColor,
                                         icXformLutNamedColorimetric, icXformLutNamedColorimetric, icXformLutNamedColorimetric,
                                         icXformLutNamedSpectral, icXformLutNamedSpectral, icXformLutNamedSpectral,
                                         icXformLutNamedDevice,
                                         icXformLutColorimetric, icXformLutSpectral,
                                         icXformLutMCS, icXformLutPreview, icXformLutGamut, icXformLutBRDFParam,
                                         icXformLutBRDFDirect, icXformLutBRDFMcsParam, icXformLutColor };

static icNamedColorOverprintType icTranOverprint[] = { icNamedColorOverWhite,
                                                       icNamedColorOverWhite, icNamedColorOverBlack, icNamedColorOverGray,
                                                       icNamedColorOverWhite, icNamedColorOverBlack, icNamedColorOverGray,
                                                       icNamedColorOverWhite, icNamedColorOverBlack, icNamedColorOverGray,
                                                       icNamedColorOverWhite,
                                                       icNamedColorOverWhite, icNamedColorOverWhite,
                                                       icNamedColorOverWhite, icNamedColorOverWhite, icNamedColorOverWhite, icNamedColorOverWhite,
                                                       icNamedColorOverWhite, icNamedColorOverWhite, icNamedColorOverWhite };

static const char* icGetTransformName(int nTransform,
                                      icNamedColorOverprintType nOverprint = icNamedColorOverWhite)
{
  // Prefer the existing overprint-specific spelling when available.
  for (int i = 0; icTranNames[i]; i++) {
    if (nTransform == icTranValues[i] && nOverprint == icTranOverprint[i])
      return icTranNames[i];
  }
  // Other transforms carry any overprint separately.
  for (int i = 0; icTranNames[i]; i++) {
    if (nTransform == icTranValues[i])
      return icTranNames[i];
  }
  return icTranNames[0];
}

static const char* icInterpNames[] = { "linear", "tetrahedral", nullptr };

static icXformInterp icInterpValues[] = { icInterpLinear, icInterpTetrahedral, icInterpTetrahedral };

bool jsonToValue(const json& j, icCmmEnvSigMap& v)
{
  if (!j.is_array())
    return false;

  icCmmEnvSigMap envVars;
  for (auto e = j.begin(); e != j.end(); e++) {
    if (e->is_object()) {
      auto nameIt = e->find("name");
      auto valueIt = e->find("value");
      if (nameIt == e->end() || valueIt == e->end())
        return false;

      std::string name;
      icFloatNumber value;
      if (jsonToValue(*nameIt, name) && jsonToValue(*valueIt, value)) {
        icColorSpaceSignature sig = (icColorSpaceSignature)icGetSigVal(name.c_str());
        envVars[sig]=value;
      }
      else
        return false;
    }
    else
      return false;
  }
  v = envVars;
  return true;
}

bool CIccCfgProfile::fromJson(const json& j, bool bReset)
{
  if (!j.is_object())
    return false;

  CIccCfgProfile parsed;
  if (!bReset)
    parsed = *this;

  // toJson() writes a null iccFile for an embedded profile; read it as omitted.
  if (j.contains("iccFile") && !j["iccFile"].is_null() && !jsonToValue(j["iccFile"], parsed.m_iccFile))
    return false;

  if (j.contains("intent") && !icGetJsonRenderingIntent(j["intent"], parsed.m_intent))
    return false;

  std::string str;
  if (j.contains("transform") && !jsonToValue(j["transform"], str))
    return false;
  if (!str.empty()) {
    int i;
    for (i = 0; icTranNames[i]; i++) {
      if (str == icTranNames[i])
        break;
    }
    if (!icTranNames[i])
      return false;
    parsed.m_transform = (icXformLutType)icTranValues[i];
    parsed.m_nOverprint = icTranOverprint[i];
  }
  if (j.contains("namedColorOverprint")) {
    if (j["namedColorOverprint"] != "black" && j["namedColorOverprint"] != "gray")
      return false;
    const auto overprint = j["namedColorOverprint"] == "black" ? icNamedColorOverBlack : icNamedColorOverGray;
    if (!str.empty() && parsed.m_nOverprint != icNamedColorOverWhite && parsed.m_nOverprint != overprint)
      return false;
    parsed.m_nOverprint = overprint;
  }

  if (j.contains("iccEnvVars") && !jsonToValue(j["iccEnvVars"], parsed.m_iccEnvVars))
    return false;

  if (j.contains("pccFile") && !jsonToValue(j["pccFile"], parsed.m_pccFile))
    return false;
  if (j.contains("pccEnvVars") && !jsonToValue(j["pccEnvVars"], parsed.m_pccEnvVars))
    return false;

  if (j.contains("adjustPcsLuminance") && !jsonToValue(j["adjustPcsLuminance"], parsed.m_adjustPcsLuminance))
    return false;
  if (j.contains("useBPC") && !jsonToValue(j["useBPC"], parsed.m_useBPC))
    return false;
  if (j.contains("useHToS") && !jsonToValue(j["useHToS"], parsed.m_useHToS))
    return false;
  if (j.contains("useV5SubProfile") && !jsonToValue(j["useV5SubProfile"], parsed.m_useV5SubProfile))
    return false;
  if (j.contains("useD2BxB2Dx") && !jsonToValue(j["useD2BxB2Dx"], parsed.m_useD2BxB2Dx))
    return false;

  str.clear();
  if (j.contains("interpolation") && !jsonToValue(j["interpolation"], str))
    return false;
  if (!str.empty()) {
    int i;
    for (i = 0; icInterpNames[i]; i++) {
      if (str == icInterpNames[i])
        break;
    }
    if (!icInterpNames[i])
      return false;
    parsed.m_interpolation = icInterpValues[i];
  }

  *this = parsed;
  return true;
}

static bool jsonFromEnvMap(json& j, const icCmmEnvSigMap& map)
{
  char buf[30];
  j.clear();
  for (auto e = map.begin(); e != map.end(); e++) {
    json var;
    var["name"] = icGetSigStr(buf, 30, e->first);
    var["value"] = e->second;
    j.push_back(var);
  }
  return j.is_array() && j.size() > 0;
}

void CIccCfgProfile::toJson(json& j) const
{
  if (m_iccFile.size() != size_t(0))
    j["iccFile"] = m_iccFile;
  else
    j["iccFile"] = nullptr;

  if (m_intent != icUnknownIntent)
    j["intent"] = icGetRenderingIntentName(m_intent);
  // A packed request can set an overprint without forcing a named transform.
  // Preserve automatic profile selection when the name has no overprint suffix.
  const char* transform = icGetTransformName(m_transform, m_nOverprint);
  j["transform"] = transform;
  if (m_nOverprint != icNamedColorOverWhite && !strcmp(transform, icGetTransformName(m_transform)))
    j["namedColorOverprint"] = m_nOverprint == icNamedColorOverBlack ? "black" : "gray";
  json iccMap;
  if (jsonFromEnvMap(iccMap, m_iccEnvVars))
    j["iccEnvVars"] = iccMap;
  if (m_pccFile.size() != size_t(0))
    j["pccFile"] = m_pccFile;
  json pccMap;
  if (jsonFromEnvMap(pccMap, m_pccEnvVars))
    j["pccEnvVars"] = pccMap;
  if (m_adjustPcsLuminance)
    j["adjustPcsLuminance"] = m_adjustPcsLuminance;
  if (m_useBPC)
    j["useBPC"] = m_useBPC;
  if (!m_useHToS)
    j["useHToS"] = false;
  if (m_useV5SubProfile)
    j["useV5SubProfile"] = m_useV5SubProfile;
  if (m_useD2BxB2Dx)
    j["useD2BxB2Dx"] = m_useD2BxB2Dx;
  int i;
  for (i = 0; icInterpNames[i]; i++)
    if (icInterpValues[i] == m_interpolation)
      break;
  if (icInterpNames[i])
    j["interpolation"] = icInterpNames[i];
}

CIccCfgProfileSequence::CIccCfgProfileSequence()
{
}

void CIccCfgProfileSequence::reset()
{
  m_profiles.clear();
}

int CIccCfgProfileSequence::fromArgs(const char** args, int nArg, bool bReset)
{
  int nUsed = 0;
  if (bReset)
    reset();

  icXformInterp interpolation = icInterpTetrahedral;

  if (nArg > 1) {
    int nInterpVal;
    if (!icParseIntArg(args[0], nInterpVal) || nInterpVal < 0 || nInterpVal > 1)
      return 0;
    interpolation = (nInterpVal == 0) ? icInterpLinear : icInterpTetrahedral;
    args++;
    nArg--;
    nUsed++;
  }
  
  bool bFirst = true;
  while (nArg >= 2) {
    CIccCfgProfilePtr pProf = CIccCfgProfilePtr(new CIccCfgProfile());

    while (nArg >= 2 && !strnicmp(args[0], "-ENV:", 5)) {  //check for -ENV: to allow for Cmm Environment variables to be defined for next transform
      // icGetSigVal() reads four bytes to assemble the signature, so it must not be
      // handed a name shorter than that: "-ENV:x" leaves a two-byte string and the
      // read runs past the end of the argv entry (CWE-125). A longer name is
      // silently truncated to its first four characters, which accepts a command
      // line that does not mean what it says. An ICC signature is exactly four
      // characters, so require that before reading (#1674).
      icSignature sig;
      icFloatNumber val;
      if (strlen(args[0] + 5) != 4 || !icParseFloatArg(args[1], val))
        return 0;

      sig = icGetSigVal(args[0] + 5);
      args += 2;
      nArg -= 2;
      nUsed += 2;

      pProf->m_iccEnvVars[sig] = val;
    }

    if (nArg >= 2) {

      pProf->m_iccFile = args[0];
      if (bFirst) {
        if (!stricmp(args[0], "-embedded")) {
          pProf->m_iccFile.clear();
        }
        bFirst = false;
      }
      int nIntent;
      if (!icParseIntArg(args[1], nIntent) || nIntent == INT_MIN)
        return 0;

      // A negative code is not a documented form, but it was accepted whenever
      // the units digit was zero: nType takes abs() while the intent digit does
      // not, and -110 % 10 is 0, so "-110" decoded exactly like "110" -- and the
      // sign silently took the overprint field with it, because -1000110 / 1000000
      // is -1, which matched neither over-black nor over-gray.  #1400 added the
      // range checks below to reject invalid codes; this is the case they cannot
      // see, because by the time they run the value has already lost the sign
      // (#2190).
      if (nIntent < 0)
        return 0;

      pProf->m_useD2BxB2Dx = true;
      // Overprint variant for NamedColor xforms is encoded as the millions
      // digit of the intent code:
      //   +1000000 -> icNamedColorOverBlack (spcb)
      //   +2000000 -> icNamedColorOverGray  (spcg)
      // Any other value in that column is refused rather than decoded as the
      // default icNamedColorOverWhite (spec).  The two array members are
      // mutually exclusive, so "+3000000" cannot mean both; answering it with
      // neither handed a caller who asked for an overprint a plain over-white
      // transform and exit 0, and the same silence swallowed "+9000000" and
      // every larger typo (#2190).
      // Strip the field before the existing decimal-coded flags are read.
      {
        int overprintCode = nIntent / 1000000;
        if (overprintCode == 0)
          pProf->m_nOverprint = icNamedColorOverWhite;
        else if (overprintCode == 1)
          pProf->m_nOverprint = icNamedColorOverBlack;
        else if (overprintCode == 2)
          pProf->m_nOverprint = icNamedColorOverGray;
        else
          return 0;
        nIntent = nIntent % 1000000;
      }
      // +100000 asks for the ICC.2 HDR-to-SDR (H2Sx) range conversion, which
      // is already the default (m_useHToS starts true): only "useHToS": false
      // in a -cfg file turns it off (ICC.2:2023 K.2.9, #2981).
      // Strip the HToS digit before the V5 sub-profile digit is read.  Without
      // this the "/ 10000" below still sees the hundred-thousands column, so any
      // code carrying +100000 forced m_useV5SubProfile true as well and there was
      // no way to ask for HToS alone -- the two flags are documented as
      // independent.  The -INIT decode further down already strips at this width
      // for exactly this reason (#2190).
      nIntent = nIntent % 100000;
      pProf->m_useV5SubProfile = (nIntent / 10000) != 0;
      nIntent = nIntent % 10000;
      pProf->m_adjustPcsLuminance = nIntent / 1000 != 0;
      nIntent = nIntent % 1000;
      int nType = abs(nIntent) / 10;
      nIntent = nIntent % 10;

      switch (nType) {
      case 1:
        pProf->m_useD2BxB2Dx = false;
        nType = icXformLutColor;
        break;
      case 3:
        nType = icXformLutGamut;
        break;
      case 4:
        pProf->m_useBPC = true;
        nType = icXformLutColor;
        break;
      default:
        break;
      }
      
      // Pin the decoded values to their valid range.  Only the upper bound can
      // fire here: a negative code is refused at the top of this decode (#2190),
      // and the lower half never covered that case in the first place -- by the
      // time it runs "% 10" has dropped the sign, which is exactly how "-110"
      // reached this point as 0.  Testing it left a comparison that is always
      // false (CodeQL cpp/constant-comparison #2359).
      if (nIntent > (int)icAbsoluteColorimetric)
        return 0;
      
      // Only the upper bound is testable, and unlike the identically spelled check
      // in iccApplyToLink it is genuinely live here: this decode strips "% 1000"
      // rather than "% 100", so nType carries the hundreds column and spans 0..99.
      // Measured on master: "130" resolves to icXformLutNamedDevice and "140" is
      // refused by this very comparison.  The lower half cannot fire -- nType is
      // "abs(...) / 10", never negative -- so it is dropped for the same reason
      // #2267 dropped the intent lower bounds two lines up.  CodeQL did not raise
      // this one the way it raised those: cpp/constant-comparison cannot see through
      // abs(), so it had to be found by set-diffing the four copies of the check by
      // hand (#2270).
      if (nType > (int)icXformLutMaximum)
        return 0;

      pProf->m_intent = (icRenderingIntent)nIntent;
      pProf->m_transform = (icXformLutType)nType;
      pProf->m_interpolation = interpolation;

      args += 2;
      nArg -= 2;
      nUsed += 2;
    }
    else {
      // -ENV: pairs apply to the profile that follows them.  The loop is only
      // entered with at least one pair left, so reaching this branch means -ENV:
      // pairs consumed the rest of the arguments and there is no profile.  The
      // entry was appended anyway, below, without ever receiving a file or a
      // rendering intent (#2140).  Environment variables with no transform to
      // apply them to are not a profile sequence, so refuse the command line --
      // as the -ENV: parse above already does for a malformed name, and for the
      // same reason: accepting it accepts a command line that does not mean what
      // it says.  Refusing on the argument count, not the file name, keeps
      // -embedded working: it legitimately leaves the file name empty in the
      // block above.
      //
      // The refusal was first written as an "if (nArg < 2) return 0" guard ahead
      // of that block, which made the block's own test always true
      // (cpp/constant-comparison, code-scanning alert 2424).  It belongs here,
      // where one test serves both paths.
      return 0;
    }

    if (nArg >= 2 && !stricmp(args[0], "-PCC")) {
      pProf->m_pccFile = args[1];
      args += 2;
      nArg -= 2;
      nUsed += 2;
    }
    m_profiles.push_back(pProf);
  }

  return m_profiles.size()>0 ? nUsed : 0;
}

bool CIccCfgProfileSequence::fromJson(const json& j, bool bReset)
{
  if (!j.is_array())
    return false;

  CIccCfgProfileArray profiles = bReset ? CIccCfgProfileArray() : m_profiles;

  for (auto p = j.begin(); p != j.end(); p++) {
    if (p->is_object()) {
      CIccCfgProfilePtr pProf(new CIccCfgProfile);
      if (pProf->fromJson(*p)) {
        profiles.push_back(pProf);
      }
      else {
        return false;
      }
    }
    else
      return false;
  }

  m_profiles.swap(profiles);
  return true;
}

void CIccCfgProfileSequence::toJson(json& obj) const
{
  for (auto p = m_profiles.begin(); p != m_profiles.end(); p++) {
    const CIccCfgProfile* pProf = p->get();
    if (!pProf)
      continue;
    json prof;
    pProf->toJson(prof);
    obj.push_back(prof);
  }
}

CIccCfgPccWeight::CIccCfgPccWeight()
{
  reset();
}

CIccCfgPccWeight::~CIccCfgPccWeight() {

}

void CIccCfgPccWeight::reset()
{
  m_pccPath.clear();
  m_dWeight = 0.0f;
}

int CIccCfgPccWeight::fromArgs(const char** args, int nArg, bool bReset)
{
  int nUsed = 0;

  if (bReset)
    reset();

  if (nArg >= 2) {
    m_pccPath = args[0];
    if (!icParseFloatArg(args[1], m_dWeight))
      return 0;

//    args += 2;    // static analysis says value unread
    nUsed += 2;
  }

  return nUsed;
}

bool CIccCfgPccWeight::fromJson(const json& j, bool bReset)
{
  if (!j.is_object())
    return false;

  if (bReset)
    reset();

  if (!j.contains("pccFile") || !jsonToValue(j["pccFile"], m_pccPath) || m_pccPath.empty())
    return false;
  if (!j.contains("weight") || !jsonToValue(j["weight"], m_dWeight))
    return false;
  if (!std::isfinite(m_dWeight))
    return false;
  
  return true;
}

void CIccCfgPccWeight::toJson(json& obj) const
{
  obj["pccFile"] = m_pccPath;
  obj["weight"] = m_dWeight;
}

CIccCfgSearchApply::CIccCfgSearchApply()
{
  reset();
}

void CIccCfgSearchApply::reset()
{
  m_bInitialized = false;
  m_intentInitial = icUnknownIntent;
  m_transformInitial = icXformLutColor;
  m_useD2BxB2DxInitial = false;
  m_adjustPcsLuminanceInitial = false;
  m_useV5SubProfileInitial = false;
  m_interpolationInitial = icInterpTetrahedral;
  m_pccWeights.clear();
  m_profiles.clear();
}

int CIccCfgSearchApply::fromArgs(const char** args, int nArg, bool bReset)
{
  int nUsed = 0;
  if (bReset)
    reset();

  icXformInterp interpolation = icInterpTetrahedral;

  if (nArg > 1) {
    int nInterpVal;
    if (!icParseIntArg(args[0], nInterpVal) || nInterpVal < 0 || nInterpVal > 1)
      return 0;
    interpolation = (nInterpVal == 0) ? icInterpLinear : icInterpTetrahedral;
    args++;
    nArg--;
    nUsed++;
  }

  auto isInit = [](const char* s) { return !stricmp(s, "-INIT") || !stricmp(s, "--INIT"); };
  bool bFirst = true;
  while (nArg >= 2) {

    if (isInit(args[0]))
      break;

    CIccCfgProfilePtr pProf = CIccCfgProfilePtr(new CIccCfgProfile());

    while (nArg >= 2 && !strnicmp(args[0], "-ENV:", 5)) {  //check for -ENV: to allow for Cmm Environment variables to be defined for next transform
      // icGetSigVal() reads four bytes to assemble the signature, so it must not be
      // handed a name shorter than that: "-ENV:x" leaves a two-byte string and the
      // read runs past the end of the argv entry (CWE-125). A longer name is
      // silently truncated to its first four characters, which accepts a command
      // line that does not mean what it says. An ICC signature is exactly four
      // characters, so require that before reading (#1674).
      icSignature sig;
      icFloatNumber val;
      if (strlen(args[0] + 5) != 4 || !icParseFloatArg(args[1], val))
        return 0;

      sig = icGetSigVal(args[0] + 5);
      args += 2;
      nArg -= 2;
      nUsed += 2;

      pProf->m_iccEnvVars[sig] = val;
    }

    if (nArg >= 2) {
      // The same rule when -ENV: pairs are followed by -INIT.  -INIT ends the
      // profile list, but it is only recognised at the top of this loop, before
      // any -ENV: pairs are consumed; after them it reached the decode below as a
      // file name.  "-ENV:abcd 1.0 -INIT 1" was accepted with a profile entry
      // whose file was the literal string "-INIT", and the initializer the caller
      // asked for was never applied.  -INIT takes an intent and no environment
      // variables, so the pairs have nothing to apply to: refuse, as the else
      // branch does.  Reaching here with -INIT next can only mean -ENV: pairs came
      // first, since the top of the loop breaks on it otherwise.  The test reads
      // args[0], so it sits inside the argument-count branch rather than ahead of
      // it, where an -ENV: run that consumed every remaining argument would leave
      // nothing to read.
      if (isInit(args[0]))
        return 0;

      pProf->m_iccFile = args[0];
      if (bFirst) {
        if (!stricmp(args[0], "-embedded")) {
          pProf->m_iccFile.clear();
        }
        bFirst = false;
      }
      int nType;
      int nIntent;
      if (!icParseIntArg(args[1], nIntent) || nIntent == INT_MIN)
        return 0;

      // A negative code is not a documented form, but it was accepted whenever
      // the units digit was zero: nType takes abs() while the intent digit does
      // not, and -110 % 10 is 0, so "-110" decoded exactly like "110" -- and the
      // sign silently took the overprint field with it, because -1000110 / 1000000
      // is -1, which matched neither over-black nor over-gray.  #1400 added the
      // range checks below to reject invalid codes; this is the case they cannot
      // see, because by the time they run the value has already lost the sign
      // (#2190).
      if (nIntent < 0)
        return 0;

      pProf->m_useD2BxB2Dx = true;
      // Overprint variant for NamedColor xforms is encoded as the millions
      // digit of the intent code:
      //   +1000000 -> icNamedColorOverBlack (spcb)
      //   +2000000 -> icNamedColorOverGray  (spcg)
      // Any other value in that column is refused rather than decoded as the
      // default icNamedColorOverWhite (spec).  The two array members are
      // mutually exclusive, so "+3000000" cannot mean both; answering it with
      // neither handed a caller who asked for an overprint a plain over-white
      // transform and exit 0, and the same silence swallowed "+9000000" and
      // every larger typo (#2190).
      // Strip the field before the existing decimal-coded flags are read.
      {
        int overprintCode = nIntent / 1000000;
        if (overprintCode == 0)
          pProf->m_nOverprint = icNamedColorOverWhite;
        else if (overprintCode == 1)
          pProf->m_nOverprint = icNamedColorOverBlack;
        else if (overprintCode == 2)
          pProf->m_nOverprint = icNamedColorOverGray;
        else
          return 0;
        nIntent = nIntent % 1000000;
      }
      // +100000 asks for the ICC.2 HDR-to-SDR (H2Sx) range conversion, which
      // is already the default (m_useHToS starts true): only "useHToS": false
      // in a -cfg file turns it off (ICC.2:2023 K.2.9, #2981).
      // Strip the HToS digit before the V5 sub-profile digit is read.  Without
      // this the "/ 10000" below still sees the hundred-thousands column, so any
      // code carrying +100000 forced m_useV5SubProfile true as well and there was
      // no way to ask for HToS alone -- the two flags are documented as
      // independent.  The -INIT decode further down already strips at this width
      // for exactly this reason (#2190).
      nIntent = nIntent % 100000;
      pProf->m_useV5SubProfile = (nIntent / 10000) != 0;
      nIntent = nIntent % 10000;
      pProf->m_adjustPcsLuminance = nIntent / 1000 != 0;
      nIntent = nIntent % 1000;
      nType = abs(nIntent) / 10;
      nIntent = nIntent % 10;

      if (nType == 1) {
        pProf->m_useD2BxB2Dx = false;
        nType = icXformLutColor;
      }
      else if (nType == 4) {
        pProf->m_useBPC = true;
        nType = icXformLutColor;
      }
      
      // Pin the decoded values to their valid range.  Only the upper bound can
      // fire here: a negative code is refused at the top of this decode (#2190),
      // and the lower half never covered that case in the first place -- by the
      // time it runs "% 10" has dropped the sign, which is exactly how "-110"
      // reached this point as 0.  Testing it left a comparison that is always
      // false (CodeQL cpp/constant-comparison #2357).
      if (nIntent > (int)icAbsoluteColorimetric)
        return 0;
      
      // Only the upper bound is testable, and unlike the identically spelled check
      // in iccApplyToLink it is genuinely live here: this decode strips "% 1000"
      // rather than "% 100", so nType carries the hundreds column and spans 0..99.
      // Measured on master: "130" resolves to icXformLutNamedDevice and "140" is
      // refused by this very comparison.  The lower half cannot fire -- nType is
      // "abs(...) / 10", never negative -- so it is dropped for the same reason
      // #2267 dropped the intent lower bounds two lines up.  CodeQL did not raise
      // this one the way it raised those: cpp/constant-comparison cannot see through
      // abs(), so it had to be found by set-diffing the four copies of the check by
      // hand (#2270).
      if (nType > (int)icXformLutMaximum)
        return 0;

      pProf->m_intent = (icRenderingIntent)nIntent;
      pProf->m_transform = (icXformLutType)nType;
      pProf->m_interpolation = interpolation;

      args += 2;
      nArg -= 2;
      nUsed += 2;
    }
    else {
      // -ENV: pairs apply to the profile that follows them.  The loop is only
      // entered with at least one pair left, so reaching this branch means -ENV:
      // pairs consumed the rest of the arguments and there is no profile.  The
      // entry was appended anyway, below, without ever receiving a file or a
      // rendering intent (#2140).  Environment variables with no transform to
      // apply them to are not a profile sequence, so refuse the command line --
      // as the -ENV: parse above already does for a malformed name, and for the
      // same reason: accepting it accepts a command line that does not mean what
      // it says.  Refusing on the argument count, not the file name, keeps
      // -embedded working: it legitimately leaves the file name empty in the
      // block above.
      //
      // The refusal was first written as an "if (nArg < 2) return 0" guard ahead
      // of that block, which made the block's own test always true
      // (cpp/constant-comparison, code-scanning alert 2423).  It belongs here,
      // where one test serves both paths.
      return 0;
    }

    if (nArg >= 2 && !stricmp(args[0], "-PCC")) {
      pProf->m_pccFile = args[1];
      args += 2;
      nArg -= 2;
      nUsed += 2;
    }
    m_profiles.push_back(pProf);
  }

  // Match -INIT case-insensitively, exactly as the profile loop above does when
  // it breaks out on this token (#1860).  The two tests used to disagree --
  // stricmp there, strcmp here -- so "-init 1" ended the profile loop but was
  // then not consumed as the initializer.  It fell through to the weighted-PCC
  // loop below, where "-init" became a PCC path and "1" its weight, and the run
  // died with "unable to open or read PCC tags from '-init'".
  if (nArg >= 2 && isInit(args[0])) {
    int nIntent;
    int nType;
    if (!icParseIntArg(args[1], nIntent) || nIntent == INT_MIN)
      return 0;

    // Same sign gap as the two profile decodes above: abs() on the type digit
    // let a negative code through whenever the units digit was zero (#2190).
    if (nIntent < 0)
      return 0;

    m_bInitialized = true;

    m_useD2BxB2DxInitial = true;
    // -INIT carries no overprint and no HToS field -- there is no
    // m_nOverprintInitial or m_useHToSInitial for them to land in -- so a code
    // reaching into those columns is refused rather than masked off.  Masking
    // is what "% 100000" used to do here, and once the two profile decodes
    // above started refusing an unrecognised overprint column it left the same
    // value answered two different ways inside one command line: "<profile>
    // 3000000" was rejected while "-INIT 3000000" silently ran a plain
    // perceptual initial transform and exited 0 (#2190).
    if (nIntent >= 100000)
      return 0;
    m_useV5SubProfileInitial = (nIntent / 10000) != 0;
    nIntent = nIntent % 10000;
    m_adjustPcsLuminanceInitial = nIntent / 1000 != 0;
    nIntent = nIntent % 1000;
    nType = abs(nIntent) / 10;
    nIntent = nIntent % 10;

    if (nType == 1) {
      m_useD2BxB2DxInitial = false;
      nType = icXformLutColor;
    }
    else if (nType == 4) {
      // BPC is carried by CIccApplyBPCHint, not by the color LUT type.
      // CIccCfgSearchApply has no initial-BPC member and SetDstInitProfile has
      // no BPC parameter, so decoding 40 + Intent as a plain color transform
      // silently discarded the requested BPC operation.
      return 0;
    }
      
    // Pin the decoded values to their valid range.  Only the upper bound can
    // fire here: a negative code is refused at the top of this decode (#2190),
    // and the lower half never covered that case in the first place -- by the
    // time it runs "% 10" has dropped the sign, which is exactly how "-110"
    // reached this point as 0.  Testing it left a comparison that is always
    // false (CodeQL cpp/constant-comparison #2358).
    if (nIntent > (int)icAbsoluteColorimetric)
      return 0;
      
    // Only the upper bound is testable, and unlike the identically spelled check
    // in iccApplyToLink it is genuinely live here: this decode strips "% 1000"
    // rather than "% 100", so nType carries the hundreds column and spans 0..99.
    // Measured on master: "130" resolves to icXformLutNamedDevice and "140" is
    // refused by this very comparison.  The lower half cannot fire -- nType is
    // "abs(...) / 10", never negative -- so it is dropped for the same reason
    // #2267 dropped the intent lower bounds two lines up.  CodeQL did not raise
    // this one the way it raised those: cpp/constant-comparison cannot see through
    // abs(), so it had to be found by set-diffing the four copies of the check by
    // hand (#2270).
    if (nType > (int)icXformLutMaximum)
      return 0;

    m_intentInitial = (icRenderingIntent)nIntent;
    m_transformInitial = (icXformLutType)nType;
    m_interpolationInitial = interpolation;

    args += 2;
    nArg -= 2;
    nUsed += 2;
  }
  
  while (nArg >= 2) {
    CIccCfgPccWeightPtr pPccWeight = CIccCfgPccWeightPtr(new CIccCfgPccWeight());
    pPccWeight->m_pccPath = args[0];
    if (!icParseFloatArg(args[1], pPccWeight->m_dWeight))
      return 0;

    m_pccWeights.push_back(pPccWeight);

    args += 2;
    nArg -= 2;
    nUsed += 2;
  }

  // Every loop above consumes tokens in pairs, so an odd token left over is one
  // the caller wrote and this parser never interpreted (#1860).  Returning nUsed
  // regardless meant the caller silently dropped it: a stray trailing argument,
  // or a "-PCC path" with no weight, ran to completion and exited 0 as though the
  // whole command line had been honoured.  Reject instead -- iccApplySearch turns
  // a 0 return into "Unable to parse profile sequence arguments".
  if (nArg > 0)
    return 0;

  return m_profiles.size() > 0 ? nUsed : 0;
}

bool CIccCfgSearchApply::fromJsonProfiles(const json& j)
{
  if (!j.is_array())
    return false;

  for (auto p = j.begin(); p != j.end(); p++) {
    if (!p->is_object())
      return false;
    CIccCfgProfilePtr pProf(new CIccCfgProfile);
    if (!pProf->fromJson(*p))
      return false;
    m_profiles.push_back(pProf);
  }

  return true;
}

void CIccCfgSearchApply::toJsonProfiles(json& obj) const
{
  for (auto p = m_profiles.begin(); p != m_profiles.end(); p++) {
    const CIccCfgProfile* pProf = p->get();
    if (!pProf)
      continue;
    json prof;
    pProf->toJson(prof);
    obj.push_back(prof);
  }
}

bool CIccCfgSearchApply::fromJsonPccWeights(const json& j)
{
  if (j.is_null())
    return true;

  if (!j.is_array())
    return false;

  for (auto p = j.begin(); p != j.end(); p++) {
    if (!p->is_object())
      return false;
    CIccCfgPccWeightPtr pPccWeight(new CIccCfgPccWeight);
    if (!pPccWeight->fromJson(*p))
      return false;
    m_pccWeights.push_back(pPccWeight);
  }

  return true;
}

void CIccCfgSearchApply::toJsonPccWeights(json& obj) const
{
  for (auto p = m_pccWeights.begin(); p != m_pccWeights.end(); p++) {
    const CIccCfgPccWeight* pPccWeight = p->get();
    if (!pPccWeight)
      continue;
    json prof;
    pPccWeight->toJson(prof);
    obj.push_back(prof);
  }
}

void CIccCfgSearchApply::toJsonInit(json &j) const
{
  if (m_intentInitial != icUnknownIntent)
    j["intent"] = icGetRenderingIntentName(m_intentInitial);
  if (m_adjustPcsLuminanceInitial)
    j["adjustPcsLuminance"] = m_adjustPcsLuminanceInitial;
  if (m_useD2BxB2DxInitial)
    j["useD2BxB2Dx"] = true;
  if (m_useV5SubProfileInitial)
    j["useV5SubProfile"] = m_useV5SubProfileInitial;
  int i;
  for (i = 0; icTranNames[i]; i++)
    if (icTranValues[i] == m_transformInitial)
      break;
  if (icTranNames[i])
    j["transform"] = icTranNames[i];
  for (i = 0; icInterpNames[i]; i++)
    if (icInterpValues[i] == m_interpolationInitial)
      break;
  if (icInterpNames[i])
    j["interpolation"] = icInterpNames[i];

}

bool CIccCfgSearchApply::fromJsonInit(const json& j)
{
  // An absent "initial" key yields a null value here.  The initial-destination
  // block is optional: CIccConnectCmm::CreateSearch guards every use of it
  // behind isInitialized(), and CIccCmmSearch::Begin() handles a null initial
  // profile.  Rejecting the absent key made a search config that does not want
  // a reverse-search starting point unparseable.
  if (j.is_null())
    return true;

  if (!j.is_object())
    return false;

  m_bInitialized = true;

  if (j.contains("intent")) {
    int intent = icUnknownIntent;
    if (!icGetJsonRenderingIntent(j["intent"], intent))
      return false;
    m_intentInitial = (icRenderingIntent)intent;
  }

  std::string str;
  if (j.contains("transform") && !jsonToValue(j["transform"], str))
    return false;
  if (!str.empty()) {
    int i;
    for (i = 0; icTranNames[i]; i++) {
      if (str == icTranNames[i])
        break;
    }
    if (!icTranNames[i])
      return false;
    m_transformInitial = (icXformLutType)icTranValues[i];
  }

  if (j.contains("useD2BxB2Dx") && !jsonToValue(j["useD2BxB2Dx"], m_useD2BxB2DxInitial))
    return false;
  if (j.contains("adjustPcsLuminance") && !jsonToValue(j["adjustPcsLuminance"], m_adjustPcsLuminanceInitial))
    return false;
  if (j.contains("useV5SubProfile") && !jsonToValue(j["useV5SubProfile"], m_useV5SubProfileInitial))
    return false;

  str.clear();
  if (j.contains("interpolation") && !jsonToValue(j["interpolation"], str))
    return false;
  if (!str.empty()) {
    int i;
    for (i = 0; icInterpNames[i]; i++) {
      if (str == icInterpNames[i])
        break;
    }
    if (!icInterpNames[i])
      return false;
    m_interpolationInitial = icInterpValues[i];
  }

  return true;
}

void CIccCfgSearchApply::toJson(json& j) const
{
  if (m_profiles.size() != size_t(0))
    toJsonProfiles(j["profileSequence"]);
  if (m_bInitialized)
    toJsonInit(j["initial"]);
  if (m_pccWeights.size() != size_t(0))
    toJsonPccWeights(j["pccWeights"]);
}

bool CIccCfgSearchApply::fromJson(const json& j, bool bReset)
{
  if (!j.is_object())
    return false;

  if (bReset)
    reset();

  return fromJsonProfiles(jsonMember(j, "profileSequence")) && 
         fromJsonInit(jsonMember(j, "initial")) &&
         fromJsonPccWeights(jsonMember(j, "pccWeights"));
}



class CIccIt8Parser
{
public:
  CIccIt8Parser() { m_f = nullptr; }
  ~CIccIt8Parser() { delete m_f; }

  bool open(const char* szFilename) {
    delete m_f;
    m_f = new (std::nothrow) std::ifstream(szFilename);
    if (!m_f || !m_f->is_open()) {
      delete m_f;
      m_f = nullptr;
      return false;
    }
    return true;
  }
  bool isEOF() { return m_f->eof(); }
  bool parseLine(std::vector<std::string>& line) {
    line.clear();
    if (isEOF())
      return false;
    std::string str;
    bool bHasField = false;

    while (!isEOF()) {
      int c = m_f->get();
      if (c < 0) {
        if (str.size() != size_t(0))
          line.push_back(str);
        if (line.size() == size_t(0))
          return false;
        break;
      }
      else if (c == '\n' || c == '\r') {
        if (c == '\r' && m_f->peek() == '\n')
          m_f->get();
        if ((str.size() != size_t(0)) || bHasField)
          line.push_back(str);
        break;
      }
      else if (c == '\t') {
        line.push_back(str);
        str.clear();
        bHasField = true;
      }
      else {
        str += c;
      }
    }
    return true;
  }

  bool parseNextLine(std::vector<std::string>& line) {
    while (parseLine(line)) {
      if (line.size() != size_t(0))
        return true;
    }
    return false;
  }

  bool findTokenLine(std::vector<std::string>& line, const char* szToken) {
    while (parseNextLine(line)) {
      if (line[0] == szToken)
        return true;
    }
    return false;
  }

protected:
  std::ifstream* m_f;
};

CIccCfgColorData::CIccCfgColorData()
{
  reset();
}

void CIccCfgColorData::reset()
{
  m_space = icSigUnknownData;
  m_encoding = icEncodeValue;

  m_srcSpace = icSigUnknownData;
  m_srcEncoding = icEncodeValue;

  m_data.clear();
}

static bool ParseNumbers(icFloatNumber* pData, icChar* pString, icUInt32Number nSamples)
{
  icUInt32Number nNumbersRead = 0;

  icChar* ptr = pString;

  while (*ptr && nNumbersRead < nSamples) {
    while (*ptr == ' ' || *ptr == '\t' || *ptr == '\n' || *ptr == '\r')
      ptr++;
    if (sscanf(ptr, ICFLOATFMT, &pData[nNumbersRead]) == 1)
      nNumbersRead++;
    else
      break;
    while (*ptr && *ptr != ' ' && *ptr != '\t' && *ptr != '\n' && *ptr != '\r')
      ptr++;
  }

  if (nNumbersRead != nSamples) {
    return false;
  }

  return true;
}

static bool ParseNextNumber(icFloatNumber& num, icChar** text)
{
  // *text is NULL when fromLegacy()'s strstr() finds no closing quote. That
  // cannot reach here today, because ParseName() makes the same search first
  // and refuses the line. The helper checks anyway rather than rely on that,
  // and GCC 15's -Wnull-dereference flags the inlined copy without it (#3066).
  if (!text || !*text)
    return false;

  icChar* ptr = *text;
  while (*ptr == ' ') ptr++;
  if ((*ptr >= '0' && *ptr <= '9') || *ptr == '.') {
    num = (icFloatNumber)atof(ptr);

    while (*ptr && *ptr != ' ') ptr++;

    *text = ptr;

    return true;
  }
  return false;
}

//===================================================

static int HexDigit(icChar c)
{
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  return -1;
}

// #2439: the '{ "name" }' tokens are the only text toLegacy() writes that
// fromLegacy() reads back, so what lands in a config *file* has to survive the
// trip. icSanitizeConsoleText() cannot carry it: that helper is deliberately
// lossy because it is written for a terminal -- it escapes every non-ASCII
// codepoint and leaves a literal backslash alone, so a name holding U+00FC and
// the six characters \u00FC both encode to the same six characters, and neither
// reads back. Measured on 764fc176: a profile colour named Gr<U+00FC>n applied
// through iccApplyNamedCmm wrote { "Gr\u00FCn" }, and feeding that token back
// in failed the lookup with "Profile application failed."
//
// This encoder escapes only what the format or the written file cannot take:
//
//   \ and "     framing. The backslash has to be spelled for any escape to be
//               decodable; the quote goes out as \x22 so that ParseName()'s
//               terminator scan cannot match inside the name.
//   C0, DEL, C1 control codepoints. #2406 keeps these out of text iccDEV emits
//               and no colour name legitimately carries one. C1 is escaped as
//               its two UTF-8 bytes, which re-form the codepoint exactly.
//   ill-formed  UTF-8, one byte at a time, so a mangled name cannot leave a
//               file whose meaning depends on the reader.
//
// Everything else -- printable ASCII and every printable non-ASCII codepoint --
// is written as its own bytes. An ordinary ASCII name is therefore byte-for-byte
// what it is today, and a non-ASCII one now round-trips exactly.
static std::string EncodeCfgName(const std::string& name)
{
  static const icChar hex[] = "0123456789ABCDEF";
  std::string out;
  // Walked by length, not to the first NUL. m_name reaches toLegacy() from
  // readers other than fromLegacy() -- the JSON and IT8 paths -- and one of
  // those can hand over a name with an embedded NUL, which c_str() would end the
  // token at. It is escaped like any other C0 byte instead. icDecodeUtf8() below
  // still reads through a NUL-terminated buffer, so a truncated sequence at the
  // end of the string fails validation rather than running off it.
  const unsigned char* base = (const unsigned char*)name.c_str();
  const unsigned char* end = base + name.size();
  const unsigned char* p = base;

  while (p < end) {
    unsigned char ch = *p;
    int nEscape = 0;

    if (ch == '\\') {
      out += "\\\\";
      p++;
      continue;
    }

    // A double quote falls through to the \xNN escape below rather than being
    // spelled \", so that no raw '"' byte can appear inside a token at all.
    // ParseName() finds the end of the token with strstr(..., "\" }"), which
    // knows nothing about escapes: with a \" spelling, a colour name containing
    // '" }' matched at its OWN escaped quote and came back truncated. Measured
    // on the first cut of this fix -- A" }B encoded to A\" }B and decoded to A\.
    // \x22 leaves the terminator scan only one thing it can match.
    if (ch != '"' && ch >= 0x20 && ch < 0x7f) {
      out += (icChar)ch;
      p++;
      continue;
    }

    if (ch >= 0x80) {
      unsigned int cp = 0;
      int len = icDecodeUtf8(p, &cp);

      if (len > 1 && p + len <= end) {
        // C1 is spelled C2 80..C2 9F in UTF-8 and a terminal still acts on it,
        // so it is escaped like C0. Every other well-formed codepoint keeps its
        // own bytes -- that is what makes the round trip exact.
        if (cp < 0x80u || cp > 0x9fu) {
          out.append((const icChar*)p, (size_t)len);
          p += len;
          continue;
        }
        nEscape = len;
      }
      // A byte that is not a well-formed lead, or a sequence that would run past
      // the end. Fall through and escape a single byte, so an invalid lead
      // cannot swallow what follows.
    }

    if (!nEscape)
      nEscape = 1;

    while (nEscape--) {
      out += "\\x";
      out += hex[(*p >> 4) & 0xf];
      out += hex[*p & 0xf];
      p++;
    }
  }

  return out;
}

// #3115: names and labels are the only free text in an IT8 data row, and CGATS
// has no spelling for a tab or a line break inside a field. Written as they are,
// a tab adds a field and moves every number after it one column to the right, and
// a line break adds a row. Quoting would not help a reader that splits on tabs,
// so the control characters are written as \xNN and fromIt8() decodes them.
//
// This is not EncodeCfgName(): that one also escapes the double quote, and an IT8
// name is often a quoted string that has to come back out the way it went in.
// Only these change, so every other name is written byte for byte as before:
//
//   C0, DEL, C1  as in EncodeCfgName(), C1 as its two UTF-8 bytes.
//   \            only where the name itself spells \xNN, so that decoding is exact.
//   END_DATA     its first letter, because a row that starts with it ends the table.
//   ""           its first quote, because toIt8() writes an empty name as "".
static bool IsIt8Escape(const std::string& text, size_t pos)
{
  return text.size() - pos >= 4 && text[pos] == '\\' && text[pos + 1] == 'x' &&
         HexDigit(text[pos + 2]) >= 0 && HexDigit(text[pos + 3]) >= 0;
}

static std::string EncodeIt8Field(const std::string& text)
{
  static const icChar hex[] = "0123456789ABCDEF";
  const bool bEscapeFirst = text == "END_DATA" || text == "\"\"";
  std::string out;

  for (size_t i = 0; i < text.size(); i++) {
    const unsigned char ch = (unsigned char)text[i];
    size_t nEscape = 0;

    if (ch < 0x20 || ch == 0x7f || IsIt8Escape(text, i) || (bEscapeFirst && i == 0)) {
      nEscape = 1;
    }
    else if (ch == 0xc2 && i + 1 < text.size()) {
      const unsigned char next = (unsigned char)text[i + 1];
      if (next >= 0x80 && next <= 0x9f)
        nEscape = 2;
    }

    if (!nEscape) {
      out += text[i];
      continue;
    }

    for (size_t n = 0; n < nEscape; n++) {
      const unsigned char byte = (unsigned char)text[i + n];
      out += "\\x";
      out += hex[byte >> 4];
      out += hex[byte & 0xf];
    }
    i += nEscape - 1;
  }

  return out;
}

// EncodeIt8Field() writes its digits in upper case, so "\x1f" is plain text.
static bool IsWrittenIt8Escape(const std::string& text, size_t pos)
{
  return IsIt8Escape(text, pos) && !(text[pos + 2] >= 'a') && !(text[pos + 3] >= 'a');
}

// Decodes only what EncodeIt8Field() writes. IT8 files from other programs, and
// older ones from this one, can hold a backslash, an x and two digits as plain
// text: "C:\x41" read back as "C:A", and "Solid\x86" became a byte that is not
// UTF-8 and ended the program when the result was saved as JSON.
static std::string DecodeIt8Field(const std::string& text)
{
  std::string out;

  if (text == "\"\"")
    return out;

  for (size_t i = 0; i < text.size(); i++) {
    if (IsWrittenIt8Escape(text, i)) {
      const int byte = (HexDigit(text[i + 2]) << 4) | HexDigit(text[i + 3]);
      if (byte < 0x20 || byte == 0x7f) {
        out += (icChar)byte;
        i += 3;
        continue;
      }
      // A backslash is written this way only in front of text that spells an escape.
      if (byte == '\\' && text.size() - i >= 7 && text[i + 4] == 'x' &&
          HexDigit(text[i + 5]) >= 0 && HexDigit(text[i + 6]) >= 0) {
        out += '\\';
        i += 3;
        continue;
      }
      if (i == 0 && ((byte == 'E' && !text.compare(4, std::string::npos, "ND_DATA")) ||
                     (byte == '"' && !text.compare(4, std::string::npos, "\"")))) {
        out += (icChar)byte;
        i += 3;
        continue;
      }
      // C1 is written as its two UTF-8 bytes.
      if (byte == 0xc2 && IsWrittenIt8Escape(text, i + 4)) {
        const int next = (HexDigit(text[i + 6]) << 4) | HexDigit(text[i + 7]);
        if (next >= 0x80 && next <= 0x9f) {
          out += (icChar)(unsigned char)byte;
          out += (icChar)(unsigned char)next;
          i += 7;
          continue;
        }
      }
    }
    out += text[i];
  }

  return out;
}

static bool ParseName(std::string& name, const icChar* pString)
{
  if (strncmp(pString, "{ \"", 3))
    return false;

  // #2439: search from past the opening quote, not from the start of the line.
  // strstr() from pString matches the '{ "' prefix's OWN quote whenever the name
  // begins with ' }' -- the terminator was then found BEFORE the name started,
  // ptr < p, the decode loop never ran and fromLegacy() dropped the row with no
  // diagnostic. Measured on 764fc176 with a colour named ' }B'.
  const icChar* p = pString + 3;
  const icChar* ptr = strstr(p, "\" }");

  if (!ptr)
    return false;

  // #2439: decode into a std::string. This used to strncpy() the token into a
  // caller-supplied icChar[256] with a length taken straight from the token, so
  // any legacy config file carrying a name of 256 characters or more wrote past
  // that buffer: ASan reports a stack-buffer-overflow in ParseName for both
  // `iccApplyNamedCmm <file> 0 0 <profile> 1` and the iccApplySearch equivalent
  // (CWE-787). It was reachable from the tool's own output -- a colour named
  // with 43 accented characters is 86 bytes in, but 258 characters back out
  // under the console escaping this function used to be handed. A larger buffer
  // would only move the boundary, so there is no buffer.
  name.clear();

  while (p < ptr) {
    if (*p == '\\' && p + 1 < ptr) {
      icChar esc = p[1];

      if (esc == '\\') {
        name += esc;
        p += 2;
        continue;
      }

      if (esc == 'x' && p + 3 < ptr) {
        int hi = HexDigit(p[2]), lo = HexDigit(p[3]);

        if (hi >= 0 && lo >= 0) {
          name += (icChar)((hi << 4) | lo);
          p += 4;
          continue;
        }
      }
      // Not an escape EncodeCfgName() emits. Keep both characters, so a name
      // that already contained a backslash -- a path spelled into a colour name,
      // say -- reads exactly as it did before #2439.
    }

    name += *p++;
  }

  return !name.empty();
}


bool CIccCfgColorData::fromLegacy(const char* filename, bool bReset)
{
  if (bReset)
    reset();

  std::ifstream InputData(filename);

  if (!InputData) {
    return false;
  }

  int tempBufSize = 20000;
  icChar ColorSig[7] = { 0 };
  icChar *tempBuf = new (std::nothrow) icChar[tempBufSize]();
  if (!tempBuf)
    return false;

  // The first line opens with the colour signature in single or double quotes
  // ('RGB ', "nc001F"): read the characters up to the matching quote, and
  // refuse a line without one. This used to copy fixed offsets 1-6, past the
  // terminator of a short first line (#3066).
  //
  // The signature must be four characters (a space signature) or six (the
  // channel form icGetSigVal() parses: two letters and a hex channel count).
  // icGetSigVal() reads five characters as their first four, so a mistyped
  // 'nc01F' would load as the unrelated signature 'nc01' instead of failing.
  if (!InputData.getline(tempBuf, tempBufSize)) {
    delete[] tempBuf;
    return false;
  }
  const icChar quote = tempBuf[0];
  if (quote != '\'' && quote != '"') {
    delete[] tempBuf;
    return false;
  }
  int i;
  for (i = 0; i < 6 && tempBuf[i + 1] && tempBuf[i + 1] != quote; i++) {
    ColorSig[i] = tempBuf[i + 1];
  }
  if ((i != 4 && i != 6) || tempBuf[i + 1] != quote) {
    delete[] tempBuf;
    return false;
  }

  //Init source number of samples from color signature is source data file
  m_srcSpace = (icColorSpaceSignature)icGetSigVal(ColorSig);
  int nSamples = icGetSpaceSamples(m_srcSpace);
  if (m_srcSpace != icSigNamedData) {
    if (!nSamples) {
      delete[] tempBuf;
      return false;
    }
  }

  // A missing or blank encoding line is refused here: sscanf() matches nothing
  // in it and used to leave encodeBuf unwritten before strnlen() (#3066).
  if (!InputData.getline(tempBuf, tempBufSize)) {
    delete[] tempBuf;
    return false;
  }
  {
    char encodeBuf[20000];
    if (sscanf(tempBuf, "%19999s", encodeBuf) != 1) {
      delete[] tempBuf;
      return false;
    }
    size_t encodeLen = strnlen(encodeBuf, tempBufSize - 1);
    memcpy(tempBuf, encodeBuf, encodeLen);
    tempBuf[encodeLen] = '\0';
  }

  //Setup source encoding
  m_encoding = CIccCmm::GetFloatColorEncoding(tempBuf);
  if (m_encoding == icEncodeUnknown) {
    delete[] tempBuf;
    return false;
  }
  int nSrcSamples = icGetSpaceSamples(m_srcSpace);
  CIccPixelBuf Pixel(nSrcSamples + 16);

  // #2439: a line longer than tempBufSize makes getline() set failbit without
  // reaching eof, and failbit is sticky -- every later getline() then returns
  // immediately having extracted nothing, so `while (!eof())` spins forever.
  // Measured on 764fc176: a 30000-character name is exit 124 under any timeout
  // (CWE-835), the same shape as #2414 and #2442 in the sibling tools. Reading
  // the stream state after each getline() ends the loop instead; a clean EOF sets
  // failbit too, on the final zero-character read, so this also covers the
  // ordinary exit and does not need eof() to be consulted separately.
  while (!InputData.eof()) {
    CIccCfgDataEntryPtr data(new CIccCfgDataEntry());

    //Are names coming is as an input?
    if (m_srcSpace == icSigNamedData) {
      InputData.getline(tempBuf, tempBufSize);
      if (InputData.fail())
        break;

      // #2439: the fixed icChar[256] this used to fill is gone -- the token
      // carries its own length and nothing bounded it.
      if (!ParseName(data->m_name, tempBuf))
        continue;

      // #2439: from tempBuf + 3 for the same reason ParseName() does -- these two
      // scans have to agree on where the name ended, or the tint is read out of
      // the middle of the name.
      icChar* numptr = strstr(tempBuf + 3, "\" }");
      if (numptr)
        numptr += 3;

      icFloatNumber tint;
      if (!ParseNextNumber(tint, &numptr))
        tint = 1.0;
      data->m_values.push_back(tint);
    }
    else { //pixel sample data coming in as input

      InputData.getline(tempBuf, tempBufSize);
      if (InputData.fail())
        break;

      if (!ParseNumbers(Pixel, tempBuf, nSamples))
        continue;

      for (int n = 0; n < nSamples; n++) {
        data->m_values.push_back(Pixel[n]);
      }
    }

    m_data.push_back(data);
  }
  delete[] tempBuf;
  return true;
}

class CIccIndexValue
{
public:
  CIccIndexValue() {
    nIndex = -1;
    nValue = 0;
    space = icSigUnknownData;
  }

  int nIndex;
  icFloatNumber nValue;
  icColorSpaceSignature space;
};

typedef std::pair<int, std::string> icIndexName;
typedef std::vector<CIccIndexValue> icValueVector;

// The encoding of the values in an IT8 file, found as iccPawgReport does: CGATS
// files hold RGB as 0 to 255 and CMYK as 0 to 100, and toIt8() writes the encoding
// the caller chose. Lab and XYZ have their own units. Columns such as 36COLOR_1 can
// hold spectral values above 1, so they are not scaled either.
static icFloatColorEncoding icFindIt8Encoding(icColorSpaceSignature space, const CIccCfgDataEntryList& data)
{
  const std::vector<icFloatNumber> zero(icGetSpaceSamples(space), 0.0f);
  std::vector<icFloatNumber> pixel(zero.size());
  if (space == icSigNamedData || zero.empty() ||
      CIccCmm::ToInternalEncoding(space, icEncodeValue, pixel.data(), zero.data()) == icCmmStatOk)
    return icEncodeValue;

  double maxValue = 0.0;
  for (const auto& entry : data) {
    for (const icFloatNumber value : entry->m_values)
      maxValue = std::max(maxValue, std::fabs((double)value));
  }

  const double margin = 1e-6;
  if (maxValue <= 1.0 + margin)
    return icEncodeFloat;
  if (maxValue <= 100.0 + margin)
    return icEncodePercent;
  if (maxValue <= 255.0 + margin)
    return icEncode8Bit;
  if (maxValue <= 65535.0 + margin)
    return icEncode16Bit;
  return icEncodeUnknown;
}

bool CIccCfgColorData::fromIt8(const char* filename, bool bReset, std::string* pError)
{
  if (bReset)
    reset();

  CIccIt8Parser f;

  if (!f.open(filename))
    return false;

  std::vector<std::string> line;
  if (!f.findTokenLine(line, "CGATS.17"))
    return false;
  if (!f.findTokenLine(line, "NUMBER_OF_FIELDS"))
    return false;
  size_t nFields = 0;
  if (line.size() >= 2) {
    nFields = (size_t)atoi(line[1].c_str());
  }
  if (!f.findTokenLine(line, "BEGIN_DATA_FORMAT"))
    return false;
  if (!f.parseNextLine(line)) {
    return false;
  }
  if (line.size() != nFields)
    return false;

  std::string lastSpace;
  size_t nColorChannels = 0;
  // The last group of each colour, and the channel last added to it.
  std::map<std::string, std::pair<size_t, size_t>> lastGroups;
  std::vector<icValueVector> samples;
  std::vector<std::string> spaces;
  std::vector<icIndexName> names;

  int nId = -1;
  int nLabel = -1;
  int nSampleId = -1;

  // A column that comes twice, such as 6COLOR_1, means that the file holds that
  // colour twice. Keeps the part before the channel number.
  std::set<std::string> columns, repeated;
  for (const std::string& column : line) {
    if (!columns.insert(column).second)
      repeated.insert(column.substr(0, column.rfind('_')));
  }

  // Adds a column to the group of its colour. Columns such as LAB_DE are not a
  // channel. Other columns can come between the channels of one colour.
  const auto addColumn = [&](const std::string& space, icColorSpaceSignature sig, size_t nChannels,
                             size_t nChannel, int nIndex, bool bRepeatStartsGroup, bool bRepeated = false) {
    if (nChannel >= nChannels)
      return true;
    const auto last = lastGroups.find(space);
    bool bNew = last == lastGroups.end();
    if (!bNew) {
      const bool bUsed = samples[last->second.first][nChannel].nIndex >= 0;
      // The second colour also starts where the first one has no channel 1.
      bNew = bRepeatStartsGroup ? bUsed || (bRepeated && nChannel < last->second.second)
                                : bUsed && space != lastSpace;
    }
    if (bNew) {
      // One column can start a group of 65535 channels, so a short format line
      // could ask for gigabytes.
      nColorChannels += nChannels;
      if (nColorChannels > 16 * 0xffff)
        return false;
      icValueVector val(nChannels);
      val[0].space = sig;
      lastGroups[space].first = samples.size();
      samples.push_back(val);
      spaces.push_back(space);
    }
    lastSpace = space;
    auto& current = lastGroups[space];
    current.second = nChannel;
    samples[current.first][nChannel].nIndex = nIndex;
    return true;
  };

  int index = 0;
  for (auto fmt = line.begin(); fmt != line.end(); fmt++, index++) {
    if (*fmt == "INDEX") {
      nId = index;
    }
    else if (*fmt == "SAMPLE_ID") {
      nSampleId = index;
    }
    else if (*fmt == "SAMPLE_NAME") {
      nLabel = index;
    }
    else {
      std::string space;
      const char* szFmt = fmt->c_str();
      if (!strncmp(szFmt, "SRC_", 4)) {
        space += "SRC_";
        szFmt += 4;
      }
      if (!strcmp(szFmt, "NAME")) {
        space += "NAME";
        names.push_back(icIndexName(index, space));
      }
      else if (!strncmp(szFmt, "TINT", 4)) {
        space += "TINT";
        if (space != lastSpace) {
          icValueVector val(1);
          val[0].nIndex = index;
          val[0].space = icSigNamedData;
          samples.push_back(val);
          spaces.push_back(space);
          lastSpace = "";
        }
      }
      else {
        static const struct { const char* prefix; const char* channels; icColorSpaceSignature sig; } colors[] = {
          { "RGB_", "RGB", icSigRgbData }, { "CMY_", "CMY", icSigCmyData }, { "CMYK_", "CMYK", icSigCmykData },
          { "LAB_", "LAB", icSigLabData }, { "XYZ_", "XYZ", icSigXYZData },
        };
        bool bFound = false;
        for (const auto& color : colors) {
          const size_t nPrefix = strlen(color.prefix);
          if (strncmp(szFmt, color.prefix, nPrefix))
            continue;
          bFound = true;
          space.append(color.prefix, nPrefix - 1);
          szFmt += nPrefix;
          const size_t nChannels = strlen(color.channels);
          const char* szChannel = szFmt[0] && !szFmt[1] ? strchr(color.channels, szFmt[0]) : NULL;
          if (!addColumn(space, color.sig, nChannels, szChannel ? (size_t)(szChannel - color.channels) : nChannels,
                         index, false))
            return false;
          break;
        }

        // Other columns can start with a number too, such as a wavelength.
        char* szName = NULL;
        const long nColor = !bFound && isdigit((unsigned char)*szFmt) ? strtol(szFmt, &szName, 10) : 0;
        if (nColor >= 1 && (!strncmp(szName, "COLOR_", 6) || !strncmp(szName, "CLR_", 4))) {
          // The channel count becomes the low 16 bits of the colour-space
          // signature below, and sizes the sample group.
          if (nColor > 0xffff)
            return false;
          space += std::to_string(nColor) + "COLOR";
          const int nChannel = atoi(strchr(szName, '_') + 1);
          // toIt8() used to write the source columns without SRC_, so a channel
          // that comes a second time starts the source group.
          if (!addColumn(space, (icColorSpaceSignature)(icSigNChannelData + (nColor & 0xffff)), (size_t)nColor,
                         nChannel > 0 ? (size_t)(nChannel - 1) : (size_t)nColor, index, true,
                         repeated.count(fmt->substr(0, fmt->rfind('_'))) > 0))
            return false;
        }
      }
    }
  }

  // A missing channel moved the values after it to the wrong channels.
  std::vector<bool> complete;
  for (const auto& group : samples)
    complete.push_back(std::all_of(group.begin(), group.end(), [](const CIccIndexValue& v) { return v.nIndex >= 0; }));

  // The first complete group, except nSkip. nSrc: 1 only SRC_ groups, 0 only others.
  // By name, so that 6CLR also finds the 6COLOR columns.
  const size_t nNone = samples.size();
  const auto findGroup = [&](int nSrc, icColorSpaceSignature space, size_t nSkip, bool bComplete = true) {
    for (size_t i = 0; i < nNone; i++) {
      if (i != nSkip && complete[i] == bComplete &&
          (nSrc < 0 || (nSrc == 1) == !strncmp(spaces[i].c_str(), "SRC_", 4)) &&
          (space == icSigUnknownData || spaceName(samples[i][0].space) == spaceName(space)))
        return i;
    }
    return nNone;
  };

  // The columns of the input. dataFiles.srcSpace can name them.
  size_t nValueIdx = nNone;
  bool bNamesOnly = false;
  if (m_space == icSigUnknownData && m_srcSpace != icSigUnknownData) {
    nValueIdx = findGroup(0, m_srcSpace, nNone);
    // See below for a file with only SRC_ groups.
    if (nValueIdx == nNone && findGroup(0, icSigUnknownData, nNone) == nNone &&
        findGroup(0, icSigUnknownData, nNone, false) == nNone)
      nValueIdx = findGroup(1, m_srcSpace, nNone);
    // Names need no column with a tint.
    bNamesOnly = nValueIdx == nNone && m_srcSpace == icSigNamedData && !names.empty();
    if (nValueIdx == nNone && !bNamesOnly) {
      if (pError)
        *pError = "the file has no complete set of " + spaceName(m_srcSpace) + " columns for srcSpace";
      return false;
    }
  }
  if (nValueIdx == nNone && m_space != icSigUnknownData)
    nValueIdx = findGroup(0, m_space, nNone);
  if (nValueIdx == nNone && !bNamesOnly)
    nValueIdx = findGroup(0, icSigUnknownData, nNone);
  // A file with only SRC_ groups has no destination group.  Its data is the
  // input, as it was before the groups were kept apart; otherwise the tools
  // would apply the transform to an empty input.
  if (nValueIdx == nNone && !bNamesOnly && findGroup(0, icSigUnknownData, nNone, false) == nNone) {
    if (m_space != icSigUnknownData)
      nValueIdx = findGroup(1, m_space, nNone);
    if (nValueIdx == nNone)
      nValueIdx = findGroup(1, icSigUnknownData, nNone);
  }
  if (nValueIdx == nNone && nNone && !bNamesOnly)
    return false;

  // The columns of the source that the input was calculated from.
  size_t nSrcIndex = nNone;
  for (const int nSrc : { 1, -1 }) {
    if (nSrcIndex == nNone && m_srcSpace != icSigUnknownData)
      nSrcIndex = findGroup(nSrc, m_srcSpace, nValueIdx);
    if (nSrcIndex == nNone)
      nSrcIndex = findGroup(nSrc, icSigUnknownData, nValueIdx);
  }

  if (nValueIdx < nNone)
    m_space = samples[nValueIdx][0].space;
  else if (bNamesOnly)
    m_space = icSigNamedData;
  if (nSrcIndex < nNone)
    m_srcSpace = samples[nSrcIndex][0].space;

  // toIt8() adds SRC_ to the source name only when both sides have the same space.
  // Otherwise a single NAME belongs to the side with the tint if that follows it.
  if (names.size() == 1 && nValueIdx < nNone && m_space != icSigNamedData &&
      nSrcIndex < nNone && m_srcSpace == icSigNamedData &&
      samples[nSrcIndex][0].nIndex == names[0].first + 1)
    names[0].second = "SRC_NAME";

  if (!f.findTokenLine(line, "END_DATA_FORMAT"))
    return false;

  if (!f.findTokenLine(line, "NUMBER_OF_SETS"))
    return false;

  size_t nSets = 0;
  if (line.size() > 1) {
    nSets = (size_t)atoi(line[1].c_str());
  }

  if (!f.findTokenLine(line, "BEGIN_DATA"))
    return false;

  // Rows whose SAMPLE_ID is a number, and whether another row has a text there.
  std::vector<std::pair<CIccCfgDataEntry*, std::string>> numberIds;
  bool bTextId = false;

  do {
    if (!f.parseNextLine(line) || line[0] == "END_DATA")
      break;
    // Short rows are refused: the name, label and sample columns below are
    // indexed from the format line.  A trailing tab adds one empty field.
    if (line.size() < nFields)
      return false;
    // #3115: so are rows with more fields than the format line declares. Which
    // column the extra one belongs to is unknown, so any number after it may be
    // read from the wrong place. Blank trailing fields shift nothing.
    for (size_t i = nFields; i < line.size(); i++) {
      if (line[i].find_first_not_of(' ') != std::string::npos)
        return false;
    }
    CIccCfgDataEntryPtr pData(new CIccCfgDataEntry);

    if (nId >= 0 && (size_t)nId < line.size()) {
      pData->m_index = atoi(line[nId].c_str());
    }
    // SAMPLE_ID can hold a number or text. toIt8() used to write the label there,
    // next to INDEX.
    if (nSampleId >= 0 && (size_t)nSampleId < line.size()) {
      const std::string& id = line[nSampleId];
      if (nId < 0 && !id.empty() && id.find_first_not_of("0123456789") == std::string::npos) {
        pData->m_index = atoi(id.c_str());
        numberIds.emplace_back(pData.get(), id);
      }
      else {
        pData->m_label = DecodeIt8Field(id);
        bTextId = bTextId || !pData->m_label.empty();
      }
    }
    if (nLabel >= 0 && (size_t)nLabel < line.size()) {
      pData->m_label = DecodeIt8Field(line[nLabel]);
    }

    if (names.size() > 0) {
      if (names[0].second == "NAME") {
        if (names[0].first >= 0)
          pData->m_name = DecodeIt8Field(line[names[0].first]);
        if (names.size() > 1) {
          if (names[1].first >= 0)
            pData->m_srcName = DecodeIt8Field(line[names[1].first]);
        }
      }
      else if (names[0].second == "SRC_NAME") {
        if (names[0].first >= 0)
          pData->m_srcName = DecodeIt8Field(line[names[0].first]);
        if (names.size() > 1) {
          if (names[1].first >= 0)
            pData->m_name = DecodeIt8Field(line[names[1].first]);
        }
      }
    }

    if (nValueIdx < nNone) {
      for (const auto &sample : samples[nValueIdx])
        pData->m_values.push_back((icFloatNumber)atof(line[sample.nIndex].c_str()));
    }
    if (nSrcIndex < nNone) {
      for (const auto &sample : samples[nSrcIndex])
        pData->m_srcValues.push_back((icFloatNumber)atof(line[sample.nIndex].c_str()));
    }

    if (   pData->m_values.size() != size_t(0)
        || pData->m_srcValues.size() != size_t(0)
        || pData->m_name.size() != size_t(0)
        || pData->m_srcName.size() != size_t(0)
        || !names.empty())  // a name can be empty
      m_data.push_back(pData);
    else {
      if (!numberIds.empty() && numberIds.back().first == pData.get())
        numberIds.pop_back();
      pData.reset();
    }

  } while (!f.isEOF());

  // With a text in any row the whole column is labels.
  if (bTextId) {
    for (auto &entry : numberIds) {
      entry.first->m_index = -1;
      if (entry.first->m_label.empty())
        entry.first->m_label = entry.second;
    }
  }

  if (m_data.size() != nSets)
    return false;

  // A tint has one scale, and the tools would not use another.
  if (inputSpace() == icSigNamedData && m_encoding != icEncodeUnknown && m_encoding != icEncodeValue) {
    if (pError)
      *pError = "srcEncoding does not apply to named colours";
    return false;
  }

  if (m_encoding == icEncodeUnknown) {
    m_encoding = icFindIt8Encoding(inputSpace(), m_data);
    if (m_encoding == icEncodeUnknown) {
      if (pError)
        *pError = "the values are too large to find their encoding, set srcEncoding";
      return false;
    }
  }
  return true;
}

bool CIccCfgColorData::fromJson(const json& j, bool bReset)
{
  if (!j.is_object())
    return false;

  // Reject a bad row without dropping it or appending a partial sample set.
  CIccCfgDataEntryList entries;
  if (j.contains("data")) {
    const auto& data = j["data"];
    if (!data.is_array())
      return false;
    for (const auto& row : data) {
      auto entry = std::make_shared<CIccCfgDataEntry>();
      if (!entry->fromJson(row))
        return false;
      entries.push_back(entry);
    }
  }

  CIccCfgColorData parsed;
  if (!bReset)
    parsed = *this;

  if (j.contains("space") && !jsonToColorSpace(j["space"], parsed.m_space))
    return false;
  if (j.contains("encoding") && !jsonToValue(j["encoding"], parsed.m_encoding))
    return false;

  if (j.contains("srcSpace") && !jsonToColorSpace(j["srcSpace"], parsed.m_srcSpace))
    return false;
  if (j.contains("srcEncoding") && !jsonToValue(j["srcEncoding"], parsed.m_srcEncoding))
    return false;

  parsed.m_data.splice(parsed.m_data.end(), entries);
  *this = parsed;
  return true;
}

// A JSON record can carry both the current sample (v) and its source (sv).
// Check v against the transform before handing any rows to a pixel buffer.
bool CIccCfgColorData::hasInputSamples(icColorSpaceSignature space) const
{
  const size_t channels = icGetSpaceSamples(space);
  for (const auto& entry : m_data) {
    if (!entry)
      return false;
    if (space == icSigNamedData) {
      if (entry->m_name.empty() || entry->m_values.size() > 1)
        return false;
    }
    else if (!channels || entry->m_values.size() != channels)
      return false;
  }
  return true;
}

// Use one-based profile order when the signature gives only a channel count.
static std::string icChannelLabel(icColorSpaceSignature sig, size_t index)
{
  const char* names = "";
  switch (sig) {
    case icSigRgbData: names = "RGB"; break;
    case icSigCmyData: names = "CMY"; break;
    case icSigCmykData: names = "CMYK"; break;
    case icSigDevLabData:
    case icSigLabData: names = "Lab"; break;
    case icSigDevXYZData:
    case icSigXYZData: names = "XYZ"; break;
    case icSigLuvData: names = "Luv"; break;
    case icSigYxyData: names = "Yxy"; break;
    case icSigLmsData: names = "LMS"; break;
    case icSigHsvData: names = "HSV"; break;
    case icSigHlsData: names = "HLS"; break;
    case icSigYCbCrData: return index == 0 ? "Y" : index == 1 ? "Cb" : "Cr";
    case icSigGrayData: return "Gray";
    case icSigNamedData: return "tint";
    default: break;
  }
  if (index < strlen(names))
    return std::string(1, names[index]);
  return std::to_string(index + 1);
}

static const char* icRequestedInterpolation(icXformInterp mode)
{
  for (int i = 0; icInterpNames[i]; i++) {
    if (icInterpValues[i] == mode)
      return icInterpNames[i];
  }
  return "unknown";
}

static void icWriteProfiles(FILE* f, const CIccCfgProfileArray& profiles, bool table,
                            const CIccCfgSearchApply* search)
{
  const char* prefix = table ? "" : "; ";
  const CIccCfgProfile* first = nullptr;
  bool common = true;
  for (const auto& profile : profiles) {
    if (!profile)
      continue;
    if (!first)
      first = profile.get();
    else if (first->m_interpolation != profile->m_interpolation)
      common = false;
  }

  if (!table)
    fprintf(f, "\n;Profiles applied\n");
  size_t index = 0;
  for (const auto& profile : profiles) {
    if (!profile)
      continue;
    ++index;
    if (table)
      fprintf(f, "\nProfile %zu  ", index);
    else
      fprintf(f, "; ");
    fprintf(f, "%s", icSanitizeConsoleText(profile->m_iccFile).c_str());
    if (!profile->m_pccFile.empty())
      fprintf(f, " -PCC %s", icSanitizeConsoleText(profile->m_pccFile).c_str());
    fprintf(f, "\n");
    if (f == stdout) {
      fprintf(f, "%sRequested intent: %s%s\n", prefix, icGetRenderingIntentName(profile->m_intent),
              profile->m_useBPC ? " + black point compensation" : "");
      if (profile->m_transform != icXformLutColor)
        fprintf(f, "%sRequested transform: %s\n", prefix, icGetTransformName(profile->m_transform));
      if (profile->m_nOverprint != icNamedColorOverWhite)
        fprintf(f, "%sRequested overprint: %s\n", prefix,
                profile->m_nOverprint == icNamedColorOverBlack ? "black" : "gray");
      if (!common)
        fprintf(f, "%sRequested interpolation: %s (%d)\n", prefix,
                icRequestedInterpolation(profile->m_interpolation), (int)profile->m_interpolation);
    }
  }
  if (f == stdout && common && first)
    fprintf(f, "%sRequested interpolation: %s (%d)%s\n", prefix,
            icRequestedInterpolation(first->m_interpolation), (int)first->m_interpolation,
            index > 1 ? " for all profiles" : "");
  if (f == stdout && search && search->isInitialized())
    fprintf(f, "%sInitial search: %s, %s interpolation\n", prefix,
            icGetRenderingIntentName(search->m_intentInitial),
            icRequestedInterpolation(search->m_interpolationInitial));
}

// printf field widths are minima. Size each side for the widest actual value,
// including a sign, decimal point and any carry from rounding.
static int icDisplayWidth(const CIccCfgDataEntryList& data, bool input, int digits, int precision)
{
  icFloatNumber low = 0, high = 0;
  for (const auto& entry : data) {
    if (!entry)
      continue;
    for (auto v : input ? entry->m_srcValues : entry->m_values) {
      if (v < low || (low == 0 && v == 0 && std::signbit(v))) low = v;
      if (v > high) high = v;
    }
  }
  const int width = icIntMax(snprintf(nullptr, 0, "%.*f", precision, low),
                             snprintf(nullptr, 0, "%.*f", precision, high));
  return icIntMax(digits, width);
}

static int icHeadingWidth(icColorSpaceSignature space, bool input, int width)
{
  // The first output cell also has to fit the leading comment marker.
  const size_t count = icGetSpaceSamples(space);
  if (space != icSigNamedData && count <= 256) {
    for (size_t i = 0; i < count; ++i) {
      int label = (input ? 3 : 4) + (int)icChannelLabel(space, i).size();
      width = icIntMax(width, label + (!input && !i ? 1 : 0));
    }
  }
  return width;
}

static void icWriteChannelHeading(icColorSpaceSignature sig, bool input, int width)
{
  const char* side = input ? "In" : "Out";
  if (sig == icSigNamedData) {
    printf(" %s name%s", side, input ? " [tint]" : "");
    return;
  }
  const size_t count = icGetSpaceSamples(sig);
  // Keep the comment within the legacy reader's line limit for large spectra.
  if (count > 256) {
    printf(" %s 1..%zu", side, count);
    return;
  }
  for (size_t i = 0; i < count; i++) {
    std::string label = std::string(side) + " " + icChannelLabel(sig, i);
    if (i || input)
      printf(" ");
    printf("%*s", width, label.c_str());
  }
}

// A generic n-channel signature has no wavelengths. Report the reflectance
// grid only when a matching identity MPE connects it directly to the PCS.
static void icPrintReflectanceGrid(const CIccProfile* profile, icColorSpaceSignature space,
                                   const CIccCfgProfile& request, bool input)
{
  if (!profile || request.m_intent != icAbsoluteColorimetric || !request.m_useD2BxB2Dx ||
      icGetColorSpaceType(space) != icSigNChannelData)
    return;
  const auto& h = profile->m_Header;
  const auto& range = h.spectralRange;
  if (h.deviceClass != icSigColorSpaceClass || h.colorSpace != space ||
      icGetColorSpaceType(h.spectralPCS) != icSigReflectanceSpectralData ||
      range.steps < 2 || range.steps != icGetSpaceSamples(space) ||
      range.steps != icNumColorSpaceChannels(h.spectralPCS))
    return;
  const auto* tag = dynamic_cast<const CIccTagMultiProcessElement*>(
      profile->FindTagConst(input ? icSigDToB3Tag : icSigBToD3Tag));
  if (!tag || tag->NumElements() || tag->NumInputChannels() != range.steps ||
      tag->NumOutputChannels() != range.steps)
    return;
  const double start = icF16toF(range.start), end = icF16toF(range.end);
  if (start > 0 && start < end && std::isfinite(end))
    printf("%s reflectance: channels 1-%u, %g-%g nm, %g nm step\n",
           input ? "Input" : "Output", (unsigned)range.steps, start, end,
           (end - start) / (range.steps - 1));
}

bool CIccCfgColorData::toTable(const CIccCfgProfileArray& profiles, icUInt8Number nDigits,
                              icUInt8Number nPrecision, bool bShowDebug, const CIccProfile* input,
                              const CIccProfile* output, const CIccCfgSearchApply* search) const
{
  if (nPrecision > 99) nPrecision = 99;
  const int width = icIntMax(5, icIntMax(icDisplayWidth(m_data, true, nDigits, nPrecision),
                                         icDisplayWidth(m_data, false, nDigits, nPrecision)));
  char src[32], dst[32];
  icGetColorSig(src, sizeof(src), m_srcSpace, false);
  icGetColorSig(dst, sizeof(dst), m_space, false);
  const int sigWidth = icIntMax((int)strlen(src), (int)strlen(dst));
  printf("Input   %-*s  %s\n", sigWidth, src, CIccCmm::GetFloatColorEncoding(m_srcEncoding));
  printf("Output  %-*s  %s\n", sigWidth, dst, CIccCmm::GetFloatColorEncoding(m_encoding));
  if (!profiles.empty()) {
    if (profiles.front())
      icPrintReflectanceGrid(input, m_srcSpace, *profiles.front(), true);
    if (profiles.back())
      icPrintReflectanceGrid(output, m_space, *profiles.back(), false);
  }
  icWriteProfiles(stdout, profiles, true, search);

  auto writeChannels = [&](const char* side, icColorSpaceSignature space,
                           const std::string& name, const std::vector<icFloatNumber>& values) {
    if (!name.empty())
      printf("%-7s %-8s %s\n", side, "name", icSanitizeConsoleText(name).c_str());
    const size_t channels = space == icSigNamedData ? 1 : icGetSpaceSamples(space);
    for (size_t i = 0; i < channels && i < values.size(); i++)
      printf("%-7s %-8s %*.*f\n", side, icChannelLabel(space, i).c_str(), width, nPrecision, values[i]);
  };

  size_t sample = 0;
  for (const auto& entry : m_data) {
    if (!entry)
      continue;
    printf("\nSample %zu of %zu\n", ++sample, m_data.size());
    if (bShowDebug) {
      for (const auto& line : entry->m_debugInfo)
        printf("; %s\n", icSanitizeConsoleText(line).c_str());
    }
    printf("%-7s %-8s %*s\n", "Side", "Channel", width, "Value");
    writeChannels("Input", m_srcSpace, entry->m_srcName, entry->m_srcValues);
    writeChannels("Output", m_space, entry->m_name, entry->m_values);
  }
  return icFlushAndClose(stdout);
}

bool CIccCfgColorData::toLegacy(const char* filename, const CIccCfgProfileArray& profiles,
                               icUInt8Number nDigits, icUInt8Number nPrecision, bool bShowDebug)
{
  return toLegacy(filename, profiles, nDigits, nPrecision, bShowDebug, nullptr);
}

bool CIccCfgColorData::toLegacy(const char* filename, const CIccCfgProfileArray& profiles,
                               icUInt8Number nDigits, icUInt8Number nPrecision, bool bShowDebug,
                               const CIccCfgSearchApply* search)
{
  FILE* f;
  const size_t tempSize = 256;
  char tempBuf[tempSize];
  char tempBuf2[tempSize];
  // Shared helper from IccCmdLineUtil.h (#2154), replacing a private copy that
  // differed only in its POSIX mode string: the copy passed "w" to fdopen, this
  // passes "wt". Inert -- POSIX has no text/binary distinction and glibc, musl
  // and the BSD/bionic __sflags lineage all ignore an unknown mode letter.
  // Deliberately NOT icOpenRegularWriteFile(filename, "w"), which would match
  // POSIX exactly but drop the explicit "wt" the copy used on Windows, leaving
  // text mode dependent on _fmode -- a global an embedding application can set.
  f = icOpenRegularWriteTextFile(filename);

  if (!f)
    return false;

  // Keep the historical file limits. On stdout honor the CLI's full
  // precision range and align even unpadded or very narrow requests.
  const bool bToFile = f != stdout;
  const int maxPrecision = bToFile ? 20 : 99;
  if (nPrecision > maxPrecision) nPrecision = (icUInt8Number)maxPrecision;
  int outWidth = icIntMin(nDigits, bToFile ? 20 : 104);
  int inWidth = outWidth;
  if (!bToFile) {
    outWidth = icHeadingWidth(m_space, false, icDisplayWidth(m_data, false, outWidth, nPrecision));
    inWidth = icHeadingWidth(m_srcSpace, true, icDisplayWidth(m_data, true, inWidth, nPrecision));
  }
  auto writeFloat = [&](icFloatNumber v, int width)->bool {
    return icFormatFloatValue(tempBuf, tempSize, width, nPrecision, v) &&
           icWriteString(f, tempBuf);
  };

  // #2439: same text, two sinks, two encoders. A named file is read back by
  // fromLegacy(), so its name tokens need EncodeCfgName(), which is reversible.
  // icOpenRegularWriteFile() hands back stdout for an empty filename, and stdout
  // may be a terminal, so that case stays on the console escaping #2406/#2420
  // put there. A redirected stdout keeps the console spelling too: the FILE* is
  // still stdout, and guessing from isatty() would make the bytes iccDEV writes
  // depend on how the caller invoked it. Ask for a file if you want to read it
  // back.
  auto nameToken = [bToFile](const std::string& sName)->std::string {
    return bToFile ? EncodeCfgName(sName) : icSanitizeConsoleText(sName);
  };

  std::string out;
  const int labelWidth = bToFile ? 0 : 20;
  const char* separator = bToFile ? "\t" : "";
  snprintf(tempBuf, tempSize, "%-*s%s; ", labelWidth, icGetColorSig(tempBuf2, tempSize, m_space, false), separator);
  out = tempBuf;
  out += "Data Format\n";
  if (!icWriteString(f, out)) { if (f != stdout) fclose(f); return false; }

  snprintf(tempBuf, tempSize, "%-*s%s; ", labelWidth, CIccCmm::GetFloatColorEncoding(m_encoding), separator);
  out = tempBuf;
  out += "Encoding\n\n";
  if (!icWriteString(f, out)) { if (f != stdout) fclose(f); return false; }

  out = ";Source Data Format: ";
  snprintf(tempBuf, tempSize, "%s\n", icGetColorSig(tempBuf2, tempSize, m_srcSpace, false));
  out += tempBuf;
  if (!icWriteString(f, out)) { if (f != stdout) fclose(f); return false; }

  out = ";Source Data Encoding: ";
  snprintf(tempBuf, tempSize, "%s\n", CIccCmm::GetFloatColorEncoding(m_srcEncoding));
  out += tempBuf;
  if (!icWriteString(f, out)) { if (f != stdout) fclose(f); return false; }

  fprintf(f, ";Source data is after semicolon\n");
  
  // #2439: the ';' lines below stay on icSanitizeConsoleText() on purpose.
  // ParseName() rejects them and fromLegacy() skips them, so they are comments
  // no reader decodes -- lossy-but-safe is the right trade for text whose only
  // consumer is a person looking at the file.
  icWriteProfiles(f, profiles, false, search);
  fprintf(f, "\n");
  if (!bToFile) {
    printf(";");
    icWriteChannelHeading(m_space, false, outWidth);
    printf("\t;");
    icWriteChannelHeading(m_srcSpace, true, inWidth);
    printf("\n");
  }

  for (auto dIter = m_data.begin(); dIter != m_data.end(); dIter++) {
    CIccCfgDataEntry* pData = dIter->get();
    if (!pData)
      continue;

    if (bShowDebug && pData->m_debugInfo.size() != size_t(0)) {
      for (auto l = pData->m_debugInfo.begin(); l != pData->m_debugInfo.end(); l++) {
        fprintf(f, "; %s\n", icSanitizeConsoleText(*l).c_str() );
      }
    }

    if (pData->m_name.size() != size_t(0)) {
      fprintf(f, "{ \"%s\" }\t;", nameToken(pData->m_name).c_str() );
    }
    else {
      for (size_t i = 0; i < pData->m_values.size(); i++) {
        if (!writeFloat(pData->m_values[i], outWidth)) { if (f != stdout) fclose(f); return false; }
      }
      fprintf(f, "\t;");
    }

    // A colour that is not named can have a name too. Its values are the input.
    if (pData->m_srcName.size() != size_t(0) &&
        (m_srcSpace == icSigNamedData || pData->m_srcValues.empty())) {
      fprintf(f,"{ \"%s\" }", nameToken(pData->m_srcName).c_str());
      // Echo the tint the caller supplied (m_srcValues[0]).  We used to
      // suppress this when the tint was exactly 1.0, but that hid a
      // value the caller had explicitly written -- the
      // hpwos-S5/S6/S7 configs were a concrete example where the
      // colorData "v" entry of 1.0 disappeared from the dump.  Emit
      // unconditionally when m_srcValues is populated; an absent "v"
      // still leaves m_srcValues empty and produces no token.
      if (pData->m_srcValues.size() > 0) {
        if (!writeFloat(pData->m_srcValues[0], inWidth)) { if (f != stdout) fclose(f); return false; }
      }
    }
    else {
      for (size_t i = 0; i < pData->m_srcValues.size(); i++) {
        if (!writeFloat(pData->m_srcValues[i], inWidth)) { if (f != stdout) fclose(f); return false; }
      }
    }
    fprintf(f, "\n");
  }

  if (!icFlushAndClose(f))
    return false;

  return true;
}

std::string CIccCfgColorData::spaceName(icColorSpaceSignature sig)
{
  switch (sig) {
    case icSigRgbData:
      return "RGB";
    case icSigCmyData:
      return "CMY";
    case icSigCmykData:
      return "CMYK";
    case icSigDevXYZData:
    case icSigXYZData:
      return "XYZ";
    case icSigDevLabData:
    case icSigLabData:
      return "LAB";
    case icSigNamedData:
      return "TINT";
    default:
    {
      int nSamples = icGetSpaceSamples(sig);
      const size_t bufSize = 32;
      char buf[bufSize];
      snprintf(buf, bufSize, "%dCOLOR", nSamples);
      return buf;
    }
  }
}

void CIccCfgColorData::addFields(std::string& dataFormat, int& nFields, int& nSamples, icColorSpaceSignature sig, const std::string& prefix)
{
  std::string tabStr = "\t";
  const size_t bufSize = 32;
  char buf[32];

  switch (sig) {
    case icSigRgbData:
      nSamples = 3;
      if (nFields) dataFormat += tabStr;
      dataFormat += prefix + "RGB_R";
      dataFormat += tabStr + prefix + "RGB_G";
      dataFormat += tabStr + prefix + "RGB_B";
      nFields += nSamples;
      return;
    case icSigCmyData:
      nSamples = 3;
      if (nFields) dataFormat += tabStr;
      dataFormat += prefix + "CMY_C";
      dataFormat += tabStr + prefix + "CMY_M";
      dataFormat += tabStr + prefix + "CMY_Y";
      nFields += nSamples;
      return;
    case icSigCmykData:
      nSamples = 4;
      if (nFields) dataFormat += tabStr;
      dataFormat += prefix + "CMYK_C";
      dataFormat += tabStr + prefix + "CMYK_M";
      dataFormat += tabStr + prefix + "CMYK_Y";
      dataFormat += tabStr + prefix + "CMYK_K";
      nFields += nSamples;
      return;
    case icSigDevLabData:
    case icSigLabData:
      nSamples += 3;
      if (nFields) dataFormat += tabStr;
      dataFormat += prefix + "LAB_L";
      dataFormat += tabStr + prefix + "LAB_A";
      dataFormat += tabStr + prefix + "LAB_B";
      nFields += nSamples;
      return;
    case icSigDevXYZData:
    case icSigXYZData:
      nSamples += 3;
      if (nFields) dataFormat += tabStr;
      dataFormat += prefix + "XYZ_X";
      dataFormat += tabStr + prefix + "XYZ_Y";
      dataFormat += tabStr + prefix + "XYZ_Z";
      nFields += 3;
      return;
    case icSigNamedData:
      nSamples += 1;
      if (nFields) dataFormat += tabStr;
      dataFormat += prefix + "TINT";
      nFields += nSamples;
      return;
    default:
      nSamples = icGetSpaceSamples(sig);
      if (nFields) dataFormat += tabStr;
      for (int i = 0; i < nSamples; i++) {
        snprintf(buf, bufSize, "%dCOLOR_%d", nSamples, i + 1);
        if (i)
          dataFormat += tabStr;
        dataFormat += prefix + buf;
      }
      nFields += nSamples;
      return;
  }
}

bool CIccCfgColorData::toIt8(const char* filename, icUInt8Number nDigits, icUInt8Number nPrecision)
{
  if (m_data.size() == size_t(0))
    return false;

  FILE* f;
  if (nDigits > 20) nDigits = 20;
  if (nPrecision > 20) nPrecision = 20;

  // The first row can have an empty name or label where a later one does not.
  bool bHasIndex = false, bHasLabel = false, bHasName = false, bHasSrcName = false;
  for (const auto& entry : m_data) {
    if (!entry)
      continue;
    bHasIndex = bHasIndex || entry->m_index >= 0;
    bHasLabel = bHasLabel || !entry->m_label.empty();
    bHasName = bHasName || !entry->m_name.empty();
    bHasSrcName = bHasSrcName || !entry->m_srcName.empty();
  }

  std::string dataFormat;
  int nFields = 0;
  bool bShowIndex = false;
  bool bShowLabel = false;
  bool bShowSrcName = false;
  bool bShowSrcValues = false;
  bool bShowName = false;
  bool bShowValues = false;
  
  int nSrcSamples = 0, nDstSamples = 0;

  if (bHasIndex) {
    dataFormat = "INDEX";
    nFields = 1;
    bShowIndex = true;
  }

  if (bHasLabel) {
    if (nFields) dataFormat+="\t";
    dataFormat += "SAMPLE_NAME";
    nFields++;
    bShowLabel = true;
  }

  bool bSameSpace = spaceName(m_space) == spaceName(m_srcSpace);

  if (bHasName) {
    if (nFields) dataFormat += "\t";
    dataFormat += "NAME";
    nFields++;
    bShowName = true;
  }

  if (m_space != icSigUnknownData) {
    addFields(dataFormat, nFields, nDstSamples, m_space, "");
    if (nDstSamples)
      bShowValues = true;
  }

  if (bHasSrcName) {
    if (nFields) dataFormat += "\t";
    if (bSameSpace)
      dataFormat += "SRC_";
    dataFormat += "NAME";
    nFields++;
    bShowSrcName = true;
  }

  if (m_srcSpace != icSigUnknownData) {
    addFields(dataFormat, nFields, nSrcSamples, m_srcSpace, bSameSpace ? "SRC_" : "");
    if (nSrcSamples)
      bShowSrcValues = true;
  }

  if (!nFields)
    return false;

  f = icOpenRegularWriteTextFile(filename);

  if (!f)
    return false;

  // Row formatting can allocate and throw; close the file on every exit.
  const auto closeFile = [](FILE* opened) {
    if (opened && opened != stdout)
      fclose(opened);
  };
  std::unique_ptr<FILE, decltype(closeFile)> fileGuard(f, closeFile);

  fprintf(f, "CGATS.17\n");
  fprintf(f, "ORIGINATOR\t\"iccDEV\"\n");
  fprintf(f, "FILE_DESCRIPTOR\t\"Color Data\"\n");

  fprintf(f, "NUMBER_OF_FIELDS\t%d\n", nFields);
  fprintf(f, "BEGIN_DATA_FORMAT\n");
  fprintf(f, "%s\n", dataFormat.c_str());
  fprintf(f, "END_DATA_FORMAT\n");
  fprintf(f, "NUMBER_OF_SETS\t%zu\n", m_data.size());

  // A named colour without a tint is applied at full tint.
  const icFloatNumber missingValue = m_space == icSigNamedData ? 1.0f : 0.0f;
  const icFloatNumber missingSrcValue = m_srcSpace == icSigNamedData ? 1.0f : 0.0f;

  CIccCfgDataEntry blank;
  const size_t bufSize = 256;
  char buf[bufSize];

  fprintf(f, "BEGIN_DATA\n");
  for (auto e = m_data.begin(); e != m_data.end(); e++) {
    std::string line;

    CIccCfgDataEntry* pCurEntry = e->get();
    if (!pCurEntry)
      pCurEntry = &blank;

    if (bShowIndex) {
      snprintf(buf, bufSize, "%d", pCurEntry->m_index);
      line += buf;
    }

    if (bShowLabel) {
      if (line.size() != size_t(0)) line += "\t";
      if (pCurEntry->m_label.size() == 0)
        line += "\"\"";
      else
        line += EncodeIt8Field(pCurEntry->m_label);
    }

    if (bShowName) {
      if (line.size() != size_t(0)) line += "\t";
      if (pCurEntry->m_name.size() == 0)
        line += "\"\"";
      else
        line += EncodeIt8Field(pCurEntry->m_name);
    }

    if (bShowValues) {
      if (line.size() != size_t(0)) line += "\t";
      for (size_t i = 0; i < (size_t)nDstSamples; i++) {
        icFloatNumber v = (i >= pCurEntry->m_values.size()) ? missingValue : pCurEntry->m_values[i];
        if (!icFormatFloatValue(buf, bufSize, nDigits, nPrecision, v)) {
          return false;
        }
        if (i)
          line += "\t";
        line += buf;
      }
    }

    if (bShowSrcName) {
      if (line.size() != size_t(0)) line += "\t";
      if (pCurEntry->m_srcName.size() == 0)
        line += "\"\"";
      else
        line += EncodeIt8Field(pCurEntry->m_srcName);
    }

    if (bShowSrcValues) {
      if (line.size() != size_t(0)) line += "\t";
      for (size_t i = 0; i < (size_t)nSrcSamples; i++) {
        icFloatNumber v = (i >= pCurEntry->m_srcValues.size()) ? missingSrcValue : pCurEntry->m_srcValues[i];
        if (!icFormatFloatValue(buf, bufSize, nDigits, nPrecision, v)) {
          return false;
        }
        if (i)
          line += "\t";
        line += buf;
      }
    }

    fprintf(f, "%s\n", line.c_str());
  }
  fprintf(f, "END_DATA\n");

  if (!icFlushAndClose(fileGuard.release()))
    return false;

  return true;
}

void CIccCfgColorData::toJson(json& obj) const
{
  char buf[32];
  if (m_space != icSigUnknownData)
    obj["space"] = icGetColorSigStr(buf, 32, m_space);
  obj["encoding"] = icGetJsonFloatColorEncoding(m_encoding);
  obj["srcSpace"] = icGetColorSigStr(buf, 32, m_srcSpace);
  obj["srcEncoding"] = icGetJsonFloatColorEncoding(m_srcEncoding);

  json data;
  for (auto e = m_data.begin(); e != m_data.end(); e++) {
    CIccCfgDataEntry *pData = e->get();
    if (!pData)
      continue;

    json entry;
    pData->toJson(entry);
    if (entry.is_object())
      data.push_back(entry);
  }
  if (data.is_array() && data.size() != size_t(0)) {
    obj["data"] = data;
  }
}

CIccCfgDataEntry::CIccCfgDataEntry()
{
  reset();
}

void CIccCfgDataEntry::reset()
{
  m_name.clear();
  m_values.clear();
  m_srcName.clear();
  m_srcValues.clear();
  m_index = -1;
  m_label.clear();
  m_debugInfo.clear();
}

bool CIccCfgDataEntry::fromJson(const json& j, bool bReset)
{
  if (!j.is_object())
    return false;

  CIccCfgDataEntry parsed;
  if (!bReset)
    parsed = *this;

  // Match the dataEntry schema. An unrecognized sample key such as
  // "values" otherwise looks like a successful read with no coordinates.
  for (auto it = j.begin(); it != j.end(); ++it) {
    const auto& key = it.key();
    if (key == "v" || key == "sv") {
      if (!it->is_array())
        return false;
      auto& samples = key == "v" ? parsed.m_values : parsed.m_srcValues;
      samples.resize(it->size());
      for (size_t i = 0; i < samples.size(); ++i) {
        if (!jsonToValue((*it)[i], samples[i]))
          return false;
      }
    }
    else if (key == "n") {
      if (!jsonToValue(*it, parsed.m_name))
        return false;
    }
    else if (key == "sn") {
      if (!jsonToValue(*it, parsed.m_srcName))
        return false;
    }
    else if (key == "i") {
      if (!jsonToValue(*it, parsed.m_index))
        return false;
    }
    else if (key == "l") {
      if (!jsonToValue(*it, parsed.m_label))
        return false;
    }
    else if (key == "d") {
      if (!jsonToList(*it, parsed.m_debugInfo))
        return false;
    }
    else
      return false;
  }

  *this = parsed;
  return true;
}

void CIccCfgDataEntry::toJson(json& obj)
{
  if (m_name.size() != size_t(0))
    obj["n"] = m_name;
  if (m_values.size() != size_t(0))
    obj["v"] = m_values;

  if (m_srcName.size() != size_t(0))
    obj["sn"] = m_srcName;
  if (m_srcValues.size() != size_t(0))
    obj["sv"] = m_srcValues;

  if (m_label.size() != size_t(0))
    obj["l"] = m_label;

  if (m_index >= 0)
    obj["i"] = m_index;

  if (m_debugInfo.size() != size_t(0))
    obj["d"] = m_debugInfo;
}


#ifdef USEICCDEVNAMESPACE
} //namespace iccDEV
#endif
