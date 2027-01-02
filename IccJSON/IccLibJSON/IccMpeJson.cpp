/** @file
    File:       IccMpeJson.cpp

    Contains:   Implementation of ICC multi-process element JSON format conversions

    Version:    V1

    Copyright:  (c) see Software License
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
#include "IccMpeJson.h"
#include "IccTagJson.h"
#include "IccJsonImport.h"
#include "IccUtilJson.h"
#include "IccUtil.h"
#include "IccSolve.h"
#include "IccCAM.h"
#include "IccMpeFactory.h"
#include "IccFileUtil.h"
#include <algorithm>
#include <cctype>
#include <limits>
#include <map>
#include <cmath>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <new>
#include <vector>

static inline icUInt32Number icJsonSafeU32(size_t n, bool *overflow = nullptr)
{
  if (n > 0xFFFFFFFFUL) {
    if (overflow) *overflow = true;
    return 0;
  }
  if (overflow) *overflow = false;
  return (icUInt32Number)n;
}

// Match the defensive cap used by CIccMpeMatrix::Read for user-controlled
// matrix-family payloads before narrowing channel counts.
static const int kIccJsonMaxMatrixChannels = 255;
// kIccJsonMaxChannels / icJsonValidChannels are shared with the tag-level
// reader and live in IccUtilJson.h. The matrix family is capped more tightly
// than its u16 storage and keeps its own constant above.
static const int kIccJsonMaxSpectralSteps = 65535;

static bool icJsonValidMatrixChannels(int nIn, int nOut)
{
  return nIn > 0 && nOut > 0 &&
         nIn <= kIccJsonMaxMatrixChannels &&
         nOut <= kIccJsonMaxMatrixChannels;
}

static bool icJsonGetFloatNumber(const IccJson &jv, icFloatNumber &v)
{
  try {
    if (jv.is_number()) {
      v = (icFloatNumber)jv.get<double>();
      return true;
    }
  }
  catch (...) {
  }
  return false;
}

static bool icJsonGetBoolValue(const IccJson &jv, bool &v)
{
  try {
    if (jv.is_boolean()) {
      v = jv.get<bool>();
      return true;
    }
  }
  catch (...) {
  }
  return false;
}

static bool icJsonGetRequiredFloat(const IccJson &j, const char *field,
                                   icFloatNumber &v, std::string &parseStr,
                                   const char *context)
{
  if (!j.contains(field)) {
    parseStr += std::string("Missing ") + field + " in " + context + "\n";
    return false;
  }
  if (!icJsonGetFloatNumber(j[field], v)) {
    parseStr += std::string("Invalid ") + field + " in " + context + "\n";
    return false;
  }
  return true;
}

#ifdef USEICCDEVNAMESPACE
namespace iccDEV {
#endif

// ===========================================================================
// CIccMpeJsonUnknown
// ===========================================================================

bool CIccMpeJsonUnknown::ToJson(IccJson &j)
{
  char buf[32];

  // The type name is the same for every unknown element
  j["sig"] = GetType() ? icGetSigStr(buf, sizeof(buf), GetType()) : "";
  j["unknownData"] = icJsonDumpHexData(m_pData, m_nSize);
  return true;
}

bool CIccMpeJsonUnknown::ParseJson(const IccJson &j, std::string &parseStr)
{
  int nIn = 0, nOut = 0;
  jGetValue(j, "inputChannels",  nIn);
  jGetValue(j, "outputChannels", nOut);

  if (!icJsonValidChannels(nIn, nOut)) {
    parseStr += "Invalid inputChannels or outputChannels in unknown element\n";
    return false;
  }
  m_nInputChannels  = (icUInt16Number)nIn;
  m_nOutputChannels = (icUInt16Number)nOut;
  if (j.contains("sig")) {
    icUInt32Number sig = 0;
    if (!j["sig"].is_string() || !icParseSigText(j["sig"].get<std::string>().c_str(), sig)) {
      parseStr += "Invalid sig in unknown element\n";
      return false;
    }
    SetType((icElemTypeSignature)sig);
  }
  if (j.contains("unknownData") && j["unknownData"].is_string()) {
    std::string hex = j["unknownData"].get<std::string>();
    if (!icJsonValidHexData(hex)) {
      parseStr += "Malformed hex in unknownData\n";
      return false;
    }
    m_nSize = icJsonGetHexDataSize(hex.c_str());
    if (m_pData) { free(m_pData); m_pData = nullptr; }
    if (m_nSize) {
      m_pData = (icUInt8Number*)malloc(m_nSize);
      if (!m_pData) { m_nSize = 0; return false; }
      icJsonGetHexData(m_pData, hex.c_str(), m_nSize);
    }
  }
  return true;
}

// ===========================================================================
// Segment position helpers (JSON has no native infinity -- use strings)
// ===========================================================================

// Emit pos as a JSON number for finite values, or a string for +/-infinity.
static void icJsonSetSegPos(IccJson &j, const char *field, icFloatNumber pos)
{
  if (pos == icMinFloat32Number)
    j[field] = "-infinity";
  else if (pos == icMaxFloat32Number)
    j[field] = "+infinity";
  else
    j[field] = (double)pos;
}

static icFloatNumber icJsonSegPosFromStr(const std::string &s)
{
  // Read the sign FIRST, then the magnitude.  The previous version tested for a
  // trailing "inf" before it looked at the sign, so "-inf" returned the positive
  // maximum; it also required at least four characters, which "inf" does not
  // have, and matched only the last three, which "+infinity" -- the spelling
  // icJsonSetSegPos() above actually writes -- does not end with.  Every
  // unmatched spelling fell through to atof(), which returns a real infinity
  // that is not equal to either sentinel, so the writer then emitted null.
  //
  // Worse, and the reason this is not only about infinities: the sign test was
  // `s[0] == '-' && s.size() >= 4` with no look at the rest, so EVERY
  // string-encoded negative number of four or more characters returned the
  // float32 minimum.  "-0.5", "-1.25" and "-123.5" all became -3.4028235e+38,
  // while "-1" and "-12" were short enough to survive.
  // Trim first.  atof() skips leading whitespace on its own, so a padded
  // " inf" used to reach the old trailing-"inf" test and match; matching on a
  // trimmed copy keeps that working rather than quietly narrowing it.
  const char *kSpace = " \t\n\r\f\v";
  std::size_t nBegin = s.find_first_not_of(kSpace);
  if (nBegin == std::string::npos)
    return (icFloatNumber)atof(s.c_str());
  std::string t = s.substr(nBegin, s.find_last_not_of(kSpace) - nBegin + 1);

  std::size_t i = 0;
  bool bNegative = false;

  if (i < t.size() && (t[i] == '+' || t[i] == '-')) {
    bNegative = (t[i] == '-');
    i++;
  }

  std::string mag = t.substr(i);
  for (std::size_t n = 0; n < mag.size(); n++)
    mag[n] = (char)tolower((unsigned char)mag[n]);

  // atof() accepts both spellings in any case, so matching them here is what
  // keeps a round trip on the sentinels rather than on a real infinity.
  if (mag == "inf" || mag == "infinity")
    return bNegative ? icMinFloat32Number : icMaxFloat32Number;

  return (icFloatNumber)atof(s.c_str());
}

static icFloatNumber icJsonSegPosFromJson(const IccJson &jv)
{
  if (jv.is_string()) return icJsonSegPosFromStr(jv.get<std::string>());
  if (jv.is_number()) return (icFloatNumber)jv.get<double>();
  return 0.0f;
}

static int icFormulaCurveSegParamCount(int funcType)
{
  switch (funcType) {
    case 0:                         return 4;
    case 1: case 2: case 3: case 4: return 5;
    case 5: case 7:                 return 6;
    case 6:                         return 7;
    default:                        return -1;
  }
}

// ---------------------------------------------------------------------------
// Local JSON-aware derived segment classes (need access to protected members)
// ---------------------------------------------------------------------------

class CIccFormulaCurveSegmentJson : public CIccFormulaCurveSegment
{
public:
  CIccFormulaCurveSegmentJson(icFloatNumber start, icFloatNumber end)
    : CIccFormulaCurveSegment(start, end) {}
  CIccFormulaCurveSegmentJson(const CIccFormulaCurveSegment *p)
    : CIccFormulaCurveSegment(*p) {}

  bool ToJson(IccJson &j) const {
    j["type"]         = "FormulaSegment";
    j["functionType"] = (int)m_nFunctionType;
    if (m_nReserved)
      j["reserved"]   = (int)m_nReserved;
    if (m_nReserved2)
      j["reserved2"]  = (int)m_nReserved2;
    IccJson params = IccJson::array();
    const int nParameters = (int)m_nParameters;
    for (int i = 0; i < nParameters; i++)
      params.push_back((double)m_params[i]);
    j["parameters"] = params;
    return true;
  }

  bool ParseJson(const IccJson &j, std::string &parseStr) {
    int funcType = 0, reserved = 0, reserved2 = 0;
    // functionType and parameters are both required (docs/iccjson.md).  A
    // missing functionType used to read as type 0 and missing or short
    // parameters as zeros, so a malformed segment loaded as a different curve
    // (#2547).  functionType must be a JSON integer: jGetValue() alone would
    // truncate 1.5 to 1.
    if (!jsonExistsField(j, "functionType") ||
        !(j["functionType"].is_number_integer() || j["functionType"].is_number_unsigned()) ||
        !jGetValue(j, "functionType", funcType)) {
      parseStr += "FormulaSegment requires an integer functionType\n";
      return false;
    }
    jGetValue(j, "reserved",     reserved);
    jGetValue(j, "reserved2",    reserved2);
    m_nFunctionType = (icUInt16Number)funcType;
    m_nReserved     = (icUInt32Number)reserved;
    m_nReserved2    = (icUInt16Number)reserved2;

    int nParams = icFormulaCurveSegParamCount(funcType);
    if (nParams < 0) {
      parseStr += "Unsupported FunctionType in FormulaSegment\n";
      return false;
    }

    // The binary encoding has no parameter count: the function type fixes it
    // (ICC.2-2023 Table 111), so a JSON array of any other length cannot be
    // written back as the same segment.
    if (!jsonExistsField(j, "parameters") || !j["parameters"].is_array() ||
        j["parameters"].size() != (size_t)nParams) {
      parseStr += "FormulaSegment parameters must be an array of the count its functionType requires\n";
      return false;
    }
    m_nParameters = (icUInt8Number)nParams;

    if (m_params) { free(m_params); m_params = nullptr; }
    m_params = (icFloatNumber*)malloc(nParams * sizeof(icFloatNumber));
    if (!m_params) {
      m_nParameters = 0;
      return false;
    }
    for (int i = 0; i < nParams; i++) {
      // A finite JSON number beyond the float32 range casts to infinity.
      if (!icJsonGetFloatNumber(j["parameters"][i], m_params[i]) ||
          !std::isfinite(m_params[i])) {
        parseStr += "parameters contains a non-numeric or non-finite value in FormulaSegment\n";
        return false;
      }
    }
    return true;
  }
};


class CIccSampledCurveSegmentJson : public CIccSampledCurveSegment
{
public:
  CIccSampledCurveSegmentJson(icFloatNumber start, icFloatNumber end)
    : CIccSampledCurveSegment(start, end) {}
  CIccSampledCurveSegmentJson(const CIccSampledCurveSegment *p)
    : CIccSampledCurveSegment(*p) {}

  bool ToJson(IccJson &j) const {
    j["type"] = "SampledSegment";
    IccJson samples = IccJson::array();
    const icUInt32Number nCount = m_nCount;
    samples.get_ref<IccJson::array_t &>().reserve(nCount);
    for (icUInt32Number i = 0; i < nCount; i++)
      samples.push_back((double)m_pSamples[i]);
    j["samples"] = std::move(samples);
    return true;
  }

  bool ParseJson(const IccJson &j, std::string &parseStr) {
    if (!jsonExistsField(j, "samples") || !j["samples"].is_array()) {
      parseStr += "Missing samples in SampledSegment\n";
      return false;
    }
    const IccJson &arr = j["samples"];
    bool sizeOverflow = false;
    icUInt32Number nSamples = icJsonSafeU32(arr.size(), &sizeOverflow);
    if (sizeOverflow || !SetSize(nSamples))
      return false;
    for (icUInt32Number i = 0; i < nSamples; i++) {
      if (!icJsonGetFloatNumber(arr[i], m_pSamples[i])) {
        parseStr += "samples contains non-numeric value in SampledSegment\n";
        return false;
      }
    }
    return true;
  }
};

// ===========================================================================
// CIccSegmentedCurveJson
// ===========================================================================

bool CIccSegmentedCurveJson::ToJson(IccJson &j)
{
  IccJson segs = IccJson::array();
  for (CIccCurveSegment *pSeg : *m_list) {
    if (!pSeg) continue;
    IccJson jSeg;
    icJsonSetSegPos(jSeg, "start", pSeg->StartPoint());
    icJsonSetSegPos(jSeg, "end",   pSeg->EndPoint());

    if (pSeg->GetType() == icSigFormulaCurveSeg) {
      CIccFormulaCurveSegmentJson js(static_cast<CIccFormulaCurveSegment*>(pSeg));
      if (!js.ToJson(jSeg)) return false;
    }
    else if (pSeg->GetType() == icSigSampledCurveSeg) {
      CIccSampledCurveSegmentJson js(static_cast<CIccSampledCurveSegment*>(pSeg));
      if (!js.ToJson(jSeg)) return false;
    }
    else {
      return false;
    }
    segs.push_back(std::move(jSeg));
  }
  j["segments"] = std::move(segs);
  return true;
}

// Spell pos as icJsonSetSegPos() writes it, for a parse message.
static const char *icJsonSegPosStr(char *buf, size_t bufSize, icFloatNumber pos)
{
  if (pos == icMinFloat32Number)
    snprintf(buf, bufSize, "-infinity");
  else if (pos == icMaxFloat32Number)
    snprintf(buf, bufSize, "+infinity");
  else
    snprintf(buf, bufSize, "%.9g", pos);
  return buf;
}

// The binary encoding of a segmented curve holds one break-point between
// neighbouring segments and no outer bounds: the first segment "always starts
// at -infinity" and the last "always ends at +infinity" (ICC.2:2023 11.2.2.4).
// CIccSegmentedCurve::Write keeps each later segment's start as the break-point
// and drops every end, while Apply selects a segment by its end.  JSON whose
// segments do not join, or whose outer bounds are finite, therefore evaluated
// one way as parsed and another once written and read back (#2804).  Such a
// curve cannot be stored, so it is refused, as CIccSegmentedCurve::Insert
// already refuses a segment that does not start where the last one ends.
static bool icJsonCheckSegmentBounds(const CIccCurveSegmentList &list, std::string &parseStr)
{
  if (list.empty())
    return true;

  char start[20];
  char end[20];
  char line[256];

  if (list.front()->StartPoint() != icMinFloat32Number) {
    snprintf(line, sizeof(line), "SegmentedCurve segment 1 has start %s, but the first segment starts at -infinity\n",
             icJsonSegPosStr(start, sizeof(start), list.front()->StartPoint()));
    parseStr += line;
    return false;
  }

  CIccCurveSegmentList::const_iterator prev = list.begin();
  CIccCurveSegmentList::const_iterator next = prev;
  int n = 2;
  for (++next; next != list.end(); prev = next, ++next, n++) {
    if ((*next)->StartPoint() != (*prev)->EndPoint()) {
      snprintf(line, sizeof(line), "SegmentedCurve segment %d has start %s, but segment %d has end %s\n",
               n, icJsonSegPosStr(start, sizeof(start), (*next)->StartPoint()),
               n - 1, icJsonSegPosStr(end, sizeof(end), (*prev)->EndPoint()));
      parseStr += line;
      return false;
    }
  }

  if (list.back()->EndPoint() != icMaxFloat32Number) {
    snprintf(line, sizeof(line), "SegmentedCurve segment %d has end %s, but the last segment ends at +infinity\n",
             n - 1, icJsonSegPosStr(end, sizeof(end), list.back()->EndPoint()));
    parseStr += line;
    return false;
  }

  return true;
}

bool CIccSegmentedCurveJson::ParseJson(const IccJson &j, std::string &parseStr)
{
  m_list->clear();

  if (!jsonExistsField(j, "segments") || !j["segments"].is_array())
    return true;

  // The binary segment count is a uInt16Number.  CIccSegmentedCurve::Write()
  // refuses more, but only once part of the file has been written (#3059).
  if (j["segments"].size() > (std::numeric_limits<icUInt16Number>::max)()) {
    parseStr += "SegmentedCurve has more than 65535 segments\n";
    return false;
  }

  int nSeg = 0;
  for (const IccJson &jSeg : j["segments"]) {
    nSeg++;
    std::string type;
    jGetString(jSeg, "type",  type);
    // start/end may be strings ("-infinity"/"+infinity") or numbers.  A segment
    // without one, or with one of another type, read as 0, and the bounds check
    // below would compare that 0 as if the document had said it: a missing
    // start joined a previous end of 0 (#2804).  The XML reader refuses a
    // segment without either attribute.
    if (!jSeg.contains("start") || !jSeg.contains("end") ||
        !(jSeg["start"].is_string() || jSeg["start"].is_number()) ||
        !(jSeg["end"].is_string() || jSeg["end"].is_number())) {
      char line[128];
      snprintf(line, sizeof(line), "SegmentedCurve segment %d needs a start and an end, each a number or an infinity string\n", nSeg);
      parseStr += line;
      return false;
    }
    icFloatNumber start = icJsonSegPosFromJson(jSeg["start"]);
    icFloatNumber end   = icJsonSegPosFromJson(jSeg["end"]);

    if (type == "FormulaSegment") {
      CIccFormulaCurveSegmentJson *pSeg = new(std::nothrow) CIccFormulaCurveSegmentJson(start, end);
      if (!pSeg) { parseStr += "Allocation failed\n"; return false; }
      if (!pSeg->ParseJson(jSeg, parseStr)) { delete pSeg; return false; }
      m_list->push_back(pSeg);
    }
    else if (type == "SampledSegment") {
      CIccSampledCurveSegmentJson *pSeg = new(std::nothrow) CIccSampledCurveSegmentJson(start, end);
      if (!pSeg) { parseStr += "Allocation failed\n"; return false; }
      if (!pSeg->ParseJson(jSeg, parseStr)) { delete pSeg; return false; }
      m_list->push_back(pSeg);
    }
    else {
      parseStr += "Unknown segment type: " + type + "\n";
      return false;
    }
  }
  return icJsonCheckSegmentBounds(*m_list, parseStr);
}

// ---------------------------------------------------------------------------
// Local JSON-aware derived curve classes (need access to protected members)
// ---------------------------------------------------------------------------

class CIccSingleSampledCurveJson : public CIccSingleSampledCurve
{
public:
  CIccSingleSampledCurveJson(icFloatNumber first = 0.0f, icFloatNumber last = 1.0f)
    : CIccSingleSampledCurve(first, last) {}
  CIccSingleSampledCurveJson(const CIccSingleSampledCurve *p)
    : CIccSingleSampledCurve(*p) {}

  bool ToJson(IccJson &j) const {
    j["type"]          = "SingleSampledCurve";
    j["firstEntry"]    = (double)m_firstEntry;
    j["lastEntry"]     = (double)m_lastEntry;
    j["storageType"]   = (int)m_storageType;
    j["extensionType"] = (int)m_extensionType;
    if (m_nReserved)
      j["reserved"] = (int)m_nReserved;
    IccJson samples = IccJson::array();
    const icUInt32Number nCount = m_nCount;
    samples.get_ref<IccJson::array_t &>().reserve(nCount);
    for (icUInt32Number i = 0; i < nCount; i++)
      samples.push_back((double)m_pSamples[i]);
    j["samples"] = std::move(samples);
    return true;
  }

  bool ParseJson(const IccJson &j, std::string &parseStr) {
    icFloatNumber first = 0.0f;
    icFloatNumber last = 1.0f;
    if (j.contains("firstEntry") && !icJsonGetFloatNumber(j["firstEntry"], first)) {
      parseStr += "firstEntry must be numeric in SingleSampledCurve\n";
      return false;
    }
    if (j.contains("lastEntry") && !icJsonGetFloatNumber(j["lastEntry"], last)) {
      parseStr += "lastEntry must be numeric in SingleSampledCurve\n";
      return false;
    }
    SetRange(first, last);

    int storageType   = (int)icValueTypeFloat32;
    int extensionType = (int)icClipSingleSampledCurve;
    int reserved      = 0;
    jGetValue(j, "storageType",   storageType);
    jGetValue(j, "extensionType", extensionType);
    jGetValue(j, "reserved",      reserved);
    SetStorageType((icUInt16Number)storageType);
    SetExtensionType((icUInt16Number)extensionType);
    m_nReserved = (icUInt32Number)reserved;

    if (!j.contains("samples") || !j["samples"].is_array()) {
      parseStr += "Missing samples in SingleSampledCurve\n";
      return false;
    }
    const IccJson &arr = j["samples"];
    bool sizeOverflow = false;
    icUInt32Number nSamples = icJsonSafeU32(arr.size(), &sizeOverflow);
    if (sizeOverflow || !SetSize(nSamples))
      return false;
    for (icUInt32Number i = 0; i < nSamples; i++) {
      if (!icJsonGetFloatNumber(arr[i], m_pSamples[i])) {
        parseStr += "samples contains non-numeric value in SingleSampledCurve\n";
        return false;
      }
    }
    return true;
  }
};


class CIccSampledCalculatorCurveJson : public CIccSampledCalculatorCurve
{
public:
  CIccSampledCalculatorCurveJson(icFloatNumber first = 0.0f, icFloatNumber last = 1.0f)
    : CIccSampledCalculatorCurve(first, last) {}

  // Takes the curve itself: in a copy, the elements the calculator holds have lost
  // their JSON class and cannot be written.
  static bool ToJson(IccJson &j, CIccSampledCalculatorCurve *pCurve) {
    j["type"]          = "SampledCalculatorCurve";
    j["firstEntry"]    = (double)pCurve->GetFirstEntry();
    j["lastEntry"]     = (double)pCurve->GetLastEntry();
    j["extensionType"] = (int)pCurve->GetExtensionType();
    j["desiredSize"]   = pCurve->GetRecommendedSize();
    if (pCurve->GetReserved())
      j["reserved"]    = pCurve->GetReserved();
    if (pCurve->GetReserved2())
      j["reserved2"]   = (int)pCurve->GetReserved2();
    CIccMpeCalculator *pCalc = pCurve->GetCalculator();
    IIccExtensionMpe *pExt = pCalc ? pCalc->GetExtension() : nullptr;
    if (!pExt || strcmp(pExt->GetExtClassName(), "CIccMpeJson"))
      return false;

    IccJson jCalc;
    jCalc["inputChannels"]  = (int)pCalc->NumInputChannels();
    jCalc["outputChannels"] = (int)pCalc->NumOutputChannels();
    if (!static_cast<CIccMpeJson*>(pExt)->ToJson(jCalc))
      return false;
    j["calculator"] = std::move(jCalc);
    return true;
  }

  bool ParseJson(const IccJson &j, std::string &parseStr) {
    icFloatNumber first = 0.0f;
    icFloatNumber last = 1.0f;
    if (j.contains("firstEntry") && !icJsonGetFloatNumber(j["firstEntry"], first)) {
      parseStr += "firstEntry must be numeric in SampledCalculatorCurve\n";
      return false;
    }
    if (j.contains("lastEntry") && !icJsonGetFloatNumber(j["lastEntry"], last)) {
      parseStr += "lastEntry must be numeric in SampledCalculatorCurve\n";
      return false;
    }
    SetRange(first, last);

    // ICC.2:2023 11.2.2.3 uses a 32-bit sample count and a 16-bit extension.
    auto readInteger = [&j](const char *key, auto &value) {
      auto it = j.find(key);
      return it == j.end() || (it->is_number_integer() && jsonToValue(*it, value));
    };
    icUInt32Number desiredSize = 256;
    icUInt16Number extensionType = icClipSingleSampledCurve;
    if (!readInteger("desiredSize", desiredSize) || !SetRecommendedSize(desiredSize)) {
      parseStr += "Invalid desiredSize in SampledCalculatorCurve\n";
      return false;
    }
    if (!readInteger("extensionType", extensionType) || !SetExtensionType(extensionType)) {
      parseStr += "Invalid extensionType in SampledCalculatorCurve\n";
      return false;
    }
    if (!readInteger("reserved", m_nReserved) || !readInteger("reserved2", m_nReserved2)) {
      parseStr += "Invalid reserved field in SampledCalculatorCurve\n";
      return false;
    }

    if (!j.contains("calculator") || !j["calculator"].is_object()) {
      parseStr += "Missing calculator object in SampledCalculatorCurve\n";
      return false;
    }
    CIccMpeJsonCalculator *pCalc = new(std::nothrow) CIccMpeJsonCalculator();
    if (!pCalc) { parseStr += "Allocation failed\n"; return false; }
    if (!pCalc->ParseJson(j["calculator"], parseStr)) {
      delete pCalc;
      return false;
    }
    if (pCalc->NumInputChannels() != 1 || pCalc->NumOutputChannels() != 1) {
      parseStr += "SampledCalculatorCurve requires a calculator with one input and one output\n";
      delete pCalc;
      return false;
    }
    if (!SetCalculator(pCalc)) {
      delete pCalc;
      parseStr += "SetCalculator failed in SampledCalculatorCurve\n";
      return false;
    }
    return true;
  }
};


// Dispatch a single CurveSet curve to JSON
static bool icToJsonCurve(IccJson &j, icCurveSetCurvePtr pCurve)
{
  if (!pCurve)
    return false;

  if (pCurve->GetType() == icSigSegmentedCurve) {
    j["type"] = "SegmentedCurve";
    CIccSegmentedCurveJson scJson(static_cast<CIccSegmentedCurve *>(pCurve));
    return scJson.ToJson(j);
  }
  else if (pCurve->GetType() == icSigSingleSampledCurve) {
    CIccSingleSampledCurveJson sscJson(static_cast<CIccSingleSampledCurve *>(pCurve));
    return sscJson.ToJson(j);
  }
  else if (pCurve->GetType() == icSigSampledCalculatorCurve) {
    return CIccSampledCalculatorCurveJson::ToJson(j, static_cast<CIccSampledCalculatorCurve *>(pCurve));
  }
  return false;
}

// Create a CurveSet curve from a JSON object
static icCurveSetCurvePtr icFromJsonCurve(const IccJson &jCurve, std::string &parseStr)
{
  std::string type;
  jGetString(jCurve, "type", type);

  if (type == "SegmentedCurve") {
    CIccSegmentedCurveJson *pCurve = new(std::nothrow) CIccSegmentedCurveJson();
    if (!pCurve) return nullptr;
    if (pCurve->ParseJson(jCurve, parseStr))
      return pCurve;
    delete pCurve;
  }
  else if (type == "SingleSampledCurve") {
    CIccSingleSampledCurveJson *pCurve = new(std::nothrow) CIccSingleSampledCurveJson();
    if (!pCurve) return nullptr;
    if (pCurve->ParseJson(jCurve, parseStr))
      return pCurve;
    delete pCurve;
  }
  else if (type == "SampledCalculatorCurve") {
    CIccSampledCalculatorCurveJson *pCurve = new(std::nothrow) CIccSampledCalculatorCurveJson();
    if (!pCurve) return nullptr;
    if (pCurve->ParseJson(jCurve, parseStr))
      return pCurve;
    delete pCurve;
  }
  else {
    parseStr += "Unknown curve type: " + type + "\n";
  }
  return nullptr;
}


// ===========================================================================
// CIccMpeJsonCurveSet
// ===========================================================================

bool CIccMpeJsonCurveSet::ToJson(IccJson &j)
{
  int nChannels = NumInputChannels();
  j["inputChannels"]  = nChannels;
  j["outputChannels"] = NumOutputChannels();

  IccJson curves = IccJson::array();
  std::map<const CIccCurveSetCurve*, int> first;
  for (int i = 0; i < nChannels; i++) {
    // Check for duplicate (shared pointer with an earlier slot)
    const int dupIdx = first.emplace(m_curve[i], i).first->second;

    IccJson jCurve;
    if (dupIdx < i) {
      jCurve["type"]  = "DuplicateCurve";
      jCurve["index"] = dupIdx;
    }
    else if (!icToJsonCurve(jCurve, m_curve[i])) {
      return false;
    }
    curves.push_back(std::move(jCurve));
  }
  j["curves"] = std::move(curves);
  return true;
}

bool CIccMpeJsonCurveSet::ParseJson(const IccJson &j, std::string &parseStr)
{
  int nIn = 0, nOut = 0;
  jGetValue(j, "inputChannels",  nIn);
  jGetValue(j, "outputChannels", nOut);

  if (!icJsonValidChannels(nIn, nOut) || nIn != nOut) {
    parseStr += "Invalid inputChannels or outputChannels in CurveSetElement\n";
    return false;
  }

  icUInt16Number nChannels = (icUInt16Number)nIn;
  if (!SetSize(nChannels)) {
    parseStr += "Unable to allocate curves in CurveSetElement\n";
    return false;
  }

  if (!j.contains("curves") || !j["curves"].is_array()) {
    parseStr += "Missing curves array in CurveSetElement\n";
    return false;
  }

  const IccJson &jCurves = j["curves"];
  int nIndex = 0;
  for (const IccJson &jCurve : jCurves) {
    if (nIndex >= nChannels) {
      parseStr += "Too many curves in CurveSetElement\n";
      return false;
    }

    std::string type;
    jGetString(jCurve, "type", type);

    if (type == "DuplicateCurve") {
      int dupIdx = -1;
      jGetValue(jCurve, "index", dupIdx);
      if (dupIdx < 0 || dupIdx >= nIndex) {
        parseStr += "Invalid index for DuplicateCurve\n";
        return false;
      }
      m_curve[nIndex] = m_curve[dupIdx];
    }
    else {
      icCurveSetCurvePtr pCurve = icFromJsonCurve(jCurve, parseStr);
      if (!pCurve)
        return false;
      if (!SetCurve(nIndex, pCurve)) {
        delete pCurve;
        parseStr += "Unable to set curve in CurveSetElement\n";
        return false;
      }
    }
    nIndex++;
  }

  return (nIndex == nChannels);
}

// ===========================================================================
// CIccMpeJsonTintArray
// ===========================================================================

bool CIccMpeJsonTintArray::ToJson(IccJson &j)
{
  j["inputChannels"]  = (int)m_nInputChannels;
  j["outputChannels"] = (int)m_nOutputChannels;

  if (m_Array) {
    const icChar *typeName = CIccTagCreator::GetTagTypeSigName(m_Array->GetType());
    if (typeName) {
      j["arrayType"] = typeName;
    }
    else {
      char sigBuf[32];
      icGetSigStr(sigBuf, sizeof(sigBuf), m_Array->GetType());
      j["arrayType"] = sigBuf;
    }

    IIccExtensionTag *pExt = m_Array->GetExtension();
    if (!pExt || strcmp(pExt->GetExtClassName(), "CIccTagJson") != 0)
      return false;
    if (!static_cast<CIccTagJson*>(pExt)->ToJson(j))
      return false;
    // The array tag's own reserved word.  "Reserved" in this object is the
    // element's, written by the caller, so it needs a key of its own; omitted
    // when zero, as "Reserved" is.
    if (m_Array->m_nReserved)
      j["arrayReserved"] = (unsigned int)m_Array->m_nReserved;
  }
  else {
    return false;
  }
  return true;
}

bool CIccMpeJsonTintArray::ParseJson(const IccJson &j, std::string &parseStr)
{
  int nIn = 0, nOut = 0;
  jGetValue(j, "inputChannels",  nIn);
  jGetValue(j, "outputChannels", nOut);

  if (!icJsonValidChannels(nIn, nOut)) {
    parseStr += "Invalid inputChannels or outputChannels in TintArrayElement\n";
    return false;
  }
  m_nInputChannels  = (icUInt16Number)nIn;
  m_nOutputChannels = (icUInt16Number)nOut;

  // Determine array element type (default: float32)
  std::string arrayTypeName;
  jGetString(j, "arrayType", arrayTypeName);
  icTagTypeSignature typeSig = arrayTypeName.empty()
    ? icSigFloat32ArrayType
    : CIccTagCreator::GetTagTypeNameSig(arrayTypeName.c_str());
  // An absent arrayType means float32; a name that is not a type is an error.
  // It used to fall back to float32 too, so a misspelt type loaded as if it
  // had not been given (#2852).  The XML reader refuses an unknown type.
  if (typeSig == icSigUnknownType) {
    parseStr += "Unknown arrayType '" + icSanitizeConsoleText(arrayTypeName) + "' for TintArrayElement\n";
    return false;
  }

  // Create JSON-aware tag for the array data
  CIccTag *pTag = CIccTagCreator::CreateTag(typeSig);
  if (!pTag || !pTag->IsNumArrayType()) {
    parseStr += "Invalid arrayType for TintArrayElement\n";
    delete pTag;
    return false;
  }
  IIccExtensionTag *pExt = pTag->GetExtension();
  if (!pExt || strcmp(pExt->GetExtClassName(), "CIccTagJson") != 0) {
    parseStr += "arrayType does not support JSON for TintArrayElement\n";
    delete pTag;
    return false;
  }
  CIccTagJson *pTagJson = static_cast<CIccTagJson*>(pExt);

  // External file
  IccJson jValues;
  const IccJson *source = &j;
  if (j.contains("file") && j["file"].is_string()) {
    std::string filename = j["file"].get<std::string>();
    std::string format   = "text";
    jGetString(j, "format", format);

    IccJson jArr = IccJson::array();
    size_t fileLen;
    std::unique_ptr<CIccIO> pIO(IccJsonImport::Open(filename, "TintArrayElement", parseStr, fileLen));
    if (!pIO) {
      delete pTag;
      return false;
    }

    if (format == "text") {
      std::unique_ptr<char[]> buf(new(std::nothrow) char[fileLen + 1]);
      if (!buf) { parseStr += "Out of memory\n"; delete pTag; return false; }
      const size_t nRead = pIO->Read8(buf.get(), fileLen);
      if (nRead != fileLen) {
        parseStr += "Read error on tint array file '" + icSanitizeConsoleText(filename) + "'\n";
        delete pTag;
        return false;
      }
      buf[fileLen] = '\0';

      auto isSeparator = [](char c) {
        return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == ',';
      };
      const char *p   = buf.get();
      const char *end = p + fileLen;
      while (p < end) {
        while (p < end && isSeparator(*p))
          p++;
        if (p >= end) break;
        char *next = nullptr;
        double v = strtod(p, &next);
        if (next == p || (next < end && !isSeparator(*next)) || !std::isfinite(v)) {
          parseStr += "Invalid numeric sample in TintArrayElement text file\n";
          delete pTag;
          return false;
        }
        jArr.push_back(v);
        p = next;
      }
    }
    else if (format == "binary") {
      // JSON file samples are big-endian float32 regardless of the ICC encoding.
      if (fileLen % sizeof(icFloat32Number)) {
        parseStr += "Incomplete float32 sample in TintArrayElement binary file\n";
        delete pTag;
        return false;
      }
      const size_t nVals = fileLen / sizeof(icFloat32Number);
      for (size_t i = 0; i < nVals; i++) {
        icFloat32Number v = 0.0f;
        if (pIO->ReadFloat32Float(&v) != 1 || !std::isfinite(v)) {
          parseStr += "Invalid float32 sample in TintArrayElement binary file\n";
          delete pTag;
          return false;
        }
        jArr.push_back((double)v);
      }
    }
    else {
      parseStr += "Unsupported format '" + format + "' for TintArrayElement file\n";
      delete pTag;
      return false;
    }

    jValues["values"] = std::move(jArr);
    source = &jValues;
  }

  // Integer tint samples are raw codes. The generic array parser truncates
  // fractional numbers, so check them before converting to the target type.
  if ((typeSig == icSigUInt8ArrayType || typeSig == icSigUInt16ArrayType) &&
      source->contains("values") && (*source)["values"].is_array()) {
    for (const auto &sample : (*source)["values"]) {
      if (sample.is_number_float()) {
        const double value = sample.get<double>();
        if (value != std::trunc(value)) {
          parseStr += "Integer TintArrayElement samples must be whole numbers\n";
          delete pTag;
          return false;
        }
      }
    }
  }
  if (!pTagJson->ParseJson(*source, parseStr)) {
    delete pTag;
    return false;
  }

  // An unsigned JSON integer that fits the 32-bit word, held to the rule the
  // tone map reader states for "reserved": a bare jGetValue() would truncate
  // 1.5 to 1 and leave -1 or "7" as 0, all without a parse error.
  icUInt64Number arrayReserved = 0;
  if (jsonExistsField(j, "arrayReserved") &&
      (!j["arrayReserved"].is_number_unsigned() ||
       !jGetValue(j, "arrayReserved", arrayReserved) || arrayReserved > 0xFFFFFFFFull)) {
    parseStr += "arrayReserved is out of range in TintArrayElement\n";
    delete pTag;
    return false;
  }
  pTag->m_nReserved = (icUInt32Number)arrayReserved;

  auto *array = static_cast<CIccTagNumArray*>(pTag);
  if (const char *error = GetArrayEncodingError(array)) {
    parseStr += error;
    delete pTag;
    return false;
  }
  SetArray(array);
  return true;
}

// ===========================================================================
// CIccJsonToneMapFunc
// ===========================================================================

CIccToneMapFunc* CIccJsonToneMapFunc::NewCopy() const
{
  return new CIccJsonToneMapFunc(*this);
}

bool CIccJsonToneMapFunc::ToJson(IccJson &j)
{
  j["functionType"] = (int)m_nFunctionType;
  // reserved was written by neither side, so a non-zero value could not
  // survive an ICC -> JSON -> ICC cycle any more than it survived the XML one.
  // Emitted only when set, as reserved2 is, so no corpus document gains a key
  // (#2621).
  if (m_nReserved)
    j["reserved"] = (unsigned int)m_nReserved;
  if (m_nReserved2)
    j["reserved2"] = (int)m_nReserved2;
  IccJson params = IccJson::array();
  const int nParameters = (int)m_nParameters;
  for (int i = 0; i < nParameters; i++)
    params.push_back((double)m_params[i]);
  j["parameters"] = params;
  return true;
}

bool CIccJsonToneMapFunc::ParseJson(const IccJson &j, std::string &parseStr)
{
  int funcType = 0, reserved2 = 0;
  // Widened past the int the two fields above use: m_nReserved is an
  // icUInt32Number, so a value with bit 31 set is legal here and an int would
  // not hold it.
  icUInt64Number reserved = 0;
  // A missing functionType read as type 0, the one supported type, so a
  // function that names none at all loaded as a valid one.  The XML twin
  // refuses it, as does the formula segment here (#2547).  It must be a JSON
  // integer: jGetValue() alone would truncate 1.5 to 1.
  if (!jsonExistsField(j, "functionType") ||
      !(j["functionType"].is_number_integer() || j["functionType"].is_number_unsigned()) ||
      !jGetValue(j, "functionType", funcType)) {
    parseStr += "ToneMapFunction requires an integer functionType\n";
    return false;
  }
  // The switch below runs on m_nFunctionType, an icUInt16Number, so a value
  // past 0xFFFF wrapped onto type 0 and loaded.  Named apart from the check
  // above: the value IS an integer, it just does not fit.
  if (funcType < 0 || funcType > 0xFFFF) {
    parseStr += "functionType is out of range in ToneMapFunction\n";
    return false;
  }
  // reserved2 is stored in an icUInt16Number too, and took the same silent
  // wrap: 65536 loaded as 0, turning a malformed document into one Validate()
  // has nothing to warn about.  The XML twin refuses it (icXmlParseU16).
  if (jsonExistsField(j, "reserved2") &&
      (!(j["reserved2"].is_number_integer() || j["reserved2"].is_number_unsigned()) ||
       !jGetValue(j, "reserved2", reserved2) || reserved2 < 0 || reserved2 > 0xFFFF)) {
    parseStr += "reserved2 is out of range in ToneMapFunction\n";
    return false;
  }
  // Held to the same rule as functionType and reserved2 above, rather than the
  // bare jGetValue() the formula segment uses: this read is new here, and an
  // unvalidated one sitting between two validated ones would let "reserved":
  // 1.5 truncate and "reserved": -1 wrap to 0xFFFFFFFF in silence.
  // is_number_unsigned() is the whole negativity test: nlohmann tags -1 as
  // is_number_integer() but not unsigned, and 1.5 as neither, so the one
  // predicate refuses both without a signed intermediate to wrap through.
  if (jsonExistsField(j, "reserved") &&
      (!j["reserved"].is_number_unsigned() ||
       !jGetValue(j, "reserved", reserved) || reserved > 0xFFFFFFFFull)) {
    parseStr += "reserved is out of range in ToneMapFunction\n";
    return false;
  }
  m_nFunctionType = (icUInt16Number)funcType;
  m_nReserved     = (icUInt32Number)reserved;
  m_nReserved2    = (icUInt16Number)reserved2;

  switch (m_nFunctionType) {
    case 0: m_nParameters = 3; break;
    default:
      parseStr += "Unsupported functionType in ToneMapFunction\n";
      return false;
  }

  if (m_params) { free(m_params); m_params = nullptr; }
  m_params = (icFloatNumber*)malloc(m_nParameters * sizeof(icFloatNumber));
  if (!m_params) return false;
  const int nParameters = (int)m_nParameters;
  for (int i = 0; i < nParameters; i++) m_params[i] = 0.0f;

  // The parameters used to be optional, and a short array was padded with the
  // zeroes above, so a function with none at all was accepted and saved.  The
  // XML twin requires at least the count the function type asks for, and drops
  // any beyond it; both readers are kept to that rule here.  #2612.
  if (!jsonExistsField(j, "parameters") || !j["parameters"].is_array()) {
    parseStr += "Missing parameters in ToneMapFunction\n";
    return false;
  }

  bool overflow = false;
  icUInt32Number nJsonParams = icJsonSafeU32(j["parameters"].size(), &overflow);
  if (overflow) {
    parseStr += "parameters count exceeds supported range in ToneMapFunction\n";
    return false;
  }
  if (nJsonParams < (icUInt32Number)nParameters) {
    parseStr += "Too few parameters in ToneMapFunction\n";
    return false;
  }
  for (int i = 0; i < nParameters; i++) {
    // A finite JSON number beyond the float32 range casts to infinity, which
    // Validate() does not look at: the profile saved clean and iccToJson then
    // wrote the parameter back as null, a document this same reader refuses.
    // The formula segment above has refused this since #2547 (#2619).
    if (!icJsonGetFloatNumber(j["parameters"][i], m_params[i]) ||
        !std::isfinite(m_params[i])) {
      parseStr += "parameters contains a non-numeric or non-finite value in ToneMapFunction\n";
      return false;
    }
  }
  return true;
}

// ===========================================================================
// CIccMpeJsonToneMap
// ===========================================================================

bool CIccMpeJsonToneMap::ToJson(IccJson &j)
{
  j["inputChannels"]  = (int)m_nInputChannels;
  j["outputChannels"] = (int)m_nOutputChannels;

  // Luminance curve
  if (m_pLumCurve) {
    IccJson jLum;
    if (!icToJsonCurve(jLum, m_pLumCurve))
      return false;
    j["luminanceCurve"] = jLum;
  }

  // Tone map functions (with duplicate detection)
  IccJson funcs = IccJson::array();
  std::vector<int> first;
  if (!GetFirstToneFuncs(first))
    return false;
  for (int i = 0; i < (int)first.size(); i++) {
    IccJson jFunc;
    if (first[i] < i) {
      jFunc["type"]  = "DuplicateFunction";
      jFunc["index"] = first[i];
    }
    else {
      if (!m_pToneFuncs[i] || strcmp(m_pToneFuncs[i]->GetClassName(), "CIccJsonToneMapFunc") != 0)
        return false;
      if (!static_cast<CIccJsonToneMapFunc*>(m_pToneFuncs[i])->ToJson(jFunc))
        return false;
    }
    funcs.push_back(jFunc);
  }
  j["toneMapFunctions"] = funcs;
  return true;
}

bool CIccMpeJsonToneMap::ParseJson(const IccJson &j, std::string &parseStr)
{
  int nIn = 0, nOut = 0;
  jGetValue(j, "inputChannels",  nIn);
  jGetValue(j, "outputChannels", nOut);

  if (!icJsonValidChannels(nIn, nOut) || nIn != nOut + 1) {
    parseStr += "Invalid inputChannels or outputChannels in ToneMapElement\n";
    return false;
  }
  m_nInputChannels = (icUInt16Number)nIn;
  SetNumOutputChannels((icUInt16Number)nOut);

  if (!m_pToneFuncs) {
    parseStr += "Unable to allocate ToneMapFunctions\n";
    return false;
  }

  // Luminance curve
  if (!j.contains("luminanceCurve") || !j["luminanceCurve"].is_object()) {
    parseStr += "Missing luminanceCurve in ToneMapElement\n";
    return false;
  }
  icCurveSetCurvePtr pLumCurve = icFromJsonCurve(j["luminanceCurve"], parseStr);
  if (!pLumCurve) {
    parseStr += "Unable to parse luminanceCurve in ToneMapElement\n";
    return false;
  }
  SetLumCurve(pLumCurve);

  // Tone map functions
  if (!j.contains("toneMapFunctions") || !j["toneMapFunctions"].is_array()) {
    parseStr += "Missing toneMapFunctions in ToneMapElement\n";
    return false;
  }
  const IccJson &jFuncs = j["toneMapFunctions"];
  int nIndex = 0;
  for (const IccJson &jFunc : jFuncs) {
    if (nIndex >= nOut) {
      parseStr += "Too many toneMapFunctions in ToneMapElement\n";
      return false;
    }

    std::string type;
    jGetString(jFunc, "type", type);

    if (type == "DuplicateFunction") {
      int dupIdx = -1;
      jGetValue(jFunc, "index", dupIdx);
      if (dupIdx < 0 || dupIdx >= nIndex) {
        parseStr += "Invalid index for DuplicateFunction in ToneMapElement\n";
        return false;
      }
      if (m_nFunc >= (icUInt16Number)nOut) {
        parseStr += "Too many ToneMapFunctions\n";
        return false;
      }
      m_pToneFuncs[m_nFunc++] = m_pToneFuncs[dupIdx];
    }
    else {
      CIccJsonToneMapFunc *pFunc = new(std::nothrow) CIccJsonToneMapFunc();
      if (!pFunc) { parseStr += "Allocation failed\n"; return false; }
      if (!pFunc->ParseJson(jFunc, parseStr)) { delete pFunc; return false; }
      if (!Insert(pFunc)) { delete pFunc; return false; }
    }
    nIndex++;
  }

  // An array with fewer entries than the element has output channels, an empty
  // one included, returned false here with nothing added to parseStr, so the
  // caller had no reason to report.  #2609.
  if (nIndex != nOut) {
    parseStr += "Too few toneMapFunctions in ToneMapElement\n";
    return false;
  }

  return true;
}

// ===========================================================================
// CIccMpeJsonMatrix
// ===========================================================================

bool CIccMpeJsonMatrix::ToJson(IccJson &j)
{
  if (m_pMatrix) {
    IccJson matrix = IccJson::array();
    icUInt64Number nEntries64 = (icUInt64Number)m_nInputChannels * m_nOutputChannels;
    icUInt32Number nEntries = (icUInt32Number)nEntries64;
    matrix.get_ref<IccJson::array_t &>().reserve(nEntries);
    for (icUInt32Number i = 0; i < nEntries; i++)
      matrix.push_back((double)m_pMatrix[i]);
    j["matrix"] = std::move(matrix);
  }
  // Preserve serialized matrix constants even when they are all zero.
  if (m_pConstants) {
    IccJson constants = IccJson::array();
    const icUInt16Number nOutputChannels = m_nOutputChannels;
    for (icUInt16Number i = 0; i < nOutputChannels; i++)
      constants.push_back((double)m_pConstants[i]);
    j["constants"] = std::move(constants);
  }
  return true;
}

bool CIccMpeJsonMatrix::ParseJson(const IccJson &j, std::string &parseStr)
{
  int nInInt = 0, nOutInt = 0;
  jGetValue(j, "inputChannels",  nInInt);
  jGetValue(j, "outputChannels", nOutInt);

  if (!icJsonValidMatrixChannels(nInInt, nOutInt)) {
    parseStr += "Invalid inputChannels or outputChannels in MatrixElement\n";
    return false;
  }

  icUInt16Number nIn  = (icUInt16Number)nInInt;
  icUInt16Number nOut = (icUInt16Number)nOutInt;
  // icJsonValidMatrixChannels has already bounded nIn and nOut to
  // [1, kIccJsonMaxMatrixChannels] (255), so the entry count is at most
  // 255*255 = 65025 and always fits icUInt32Number. The former 64-bit
  // "> 0xFFFFFFFF" overflow guard was therefore unreachable (flagged by
  // CodeQL cpp/constant-comparison as always false); compute directly.
  icUInt32Number nEntries = (icUInt32Number)nIn * nOut;

  if (j.contains("matrix") && !j["matrix"].is_array()) {
    parseStr += "matrix must be an array in MatrixElement\n";
    return false;
  }
  if (j.contains("constants") && !j["constants"].is_array()) {
    parseStr += "constants must be an array in MatrixElement\n";
    return false;
  }

  bool bHasMatrix = j.contains("matrix") && j["matrix"].is_array();
  bool bHasConstants = j.contains("constants") && j["constants"].is_array();

  if (bHasMatrix && j["matrix"].size() != nEntries) {
    parseStr += "matrix count does not match MatrixElement size\n";
    return false;
  }
  if (bHasConstants && j["constants"].size() != nOut) {
    parseStr += "constants count does not match MatrixElement outputChannels\n";
    return false;
  }

  // Matrix elements require constants in serialized ICC data. For older JSON
  // that omitted all-zero constants, allocate them and leave them zero-filled.
  if (!SetSize(nIn, nOut, bHasMatrix || bHasConstants)) return false;

  if (bHasMatrix) {
    const IccJson &mat = j["matrix"];
    for (icUInt32Number i = 0; i < nEntries; i++) {
      if (!icJsonGetFloatNumber(mat[i], m_pMatrix[i])) {
        parseStr += "matrix contains non-numeric value in MatrixElement\n";
        return false;
      }
    }

    bool bInvert = false;
    if (j.contains("invertMatrix"))
      icJsonGetBoolValue(j["invertMatrix"], bInvert);
    if (bInvert) {
      if (nIn != nOut) {
        parseStr += "Inversion of matrix requires square matrix\n";
        return false;
      }
      IIccMatrixInverter *pInverter = IccGetDefaultMatrixInverter();
      if (!pInverter || !pInverter->Invert(m_pMatrix, nOut, nIn)) {
        parseStr += "Unable to invert matrix!\n";
        return false;
      }
    }
  }
  if (bHasConstants) {
    const IccJson &con = j["constants"];
    for (icUInt16Number i = 0; i < nOut; i++) {
      if (!icJsonGetFloatNumber(con[i], m_pConstants[i])) {
        parseStr += "constants contains non-numeric value in MatrixElement\n";
        return false;
      }
    }
  }
  return true;
}

// ===========================================================================
// CIccMpeJsonCLUT
// ===========================================================================

bool CIccMpeJsonCLUT::ToJson(IccJson &j)
{
  if (m_pCLUT)
    icCLUTToJson(j, m_pCLUT, icConvertFloat, true, "clut");
  return true;
}

bool CIccMpeJsonCLUT::ParseJson(const IccJson &j, std::string &parseStr)
{
  int nIn = 0, nOut = 0;
  jGetValue(j, "inputChannels",  nIn);
  jGetValue(j, "outputChannels", nOut);

  if (!icJsonValidChannels(nIn, nOut)) {
    parseStr += "Invalid inputChannels or outputChannels in CLutElement\n";
    return false;
  }
  m_nInputChannels  = (icUInt16Number)nIn;
  m_nOutputChannels = (icUInt16Number)nOut;

  if (!j.contains("clut") || !j["clut"].is_object()) {
    parseStr += "Missing clut data in CLutElement\n";
    return false;
  }

  CIccCLUT *pCLUT = icCLUTFromJson(j["clut"], nIn, nOut, icConvertFloat, parseStr);
  if (!pCLUT) return false;

  SetCLUT(pCLUT);
  return m_pCLUT != nullptr;
}

// ===========================================================================
// CIccMpeJsonExtCLUT
// ===========================================================================

bool CIccMpeJsonExtCLUT::ToJson(IccJson &j)
{
  j["storageType"] = (int)m_storageType;
  if (m_nReserved2)
    j["reserved2"] = (int)m_nReserved2;
  if (m_pCLUT)
    icCLUTToJson(j, m_pCLUT, icConvertFloat, true, "clut");
  return true;
}

bool CIccMpeJsonExtCLUT::ParseJson(const IccJson &j, std::string &parseStr)
{
  int nIn = 0, nOut = 0, storageType = 0, reserved2 = 0;
  jGetValue(j, "inputChannels",  nIn);
  jGetValue(j, "outputChannels", nOut);
  jGetValue(j, "storageType",    storageType);
  jGetValue(j, "reserved2",      reserved2);

  if (!icJsonValidChannels(nIn, nOut)) {
    parseStr += "Invalid inputChannels or outputChannels in ExtCLutElement\n";
    return false;
  }
  m_nInputChannels  = (icUInt16Number)nIn;
  m_nOutputChannels = (icUInt16Number)nOut;
  m_storageType     = (icUInt16Number)storageType;
  m_nReserved2      = (icUInt16Number)reserved2;

  if (!j.contains("clut") || !j["clut"].is_object()) {
    parseStr += "Missing clut data in ExtCLutElement\n";
    return false;
  }

  CIccCLUT *pCLUT = icCLUTFromJson(j["clut"], nIn, nOut, icConvertFloat, parseStr);
  if (!pCLUT) return false;

  SetCLUT(pCLUT);
  return m_pCLUT != nullptr;
}

// ===========================================================================
// CIccMpeJsonBAcs / EAcs
// ===========================================================================

bool CIccMpeJsonBAcs::ToJson(IccJson &j)
{
  // Zero is a legal BAcs signature -- IccProfLib names it icSigAcsZero -- but
  // icGetSigStr(0) renders it as the literal text "NULL", and ParseJson() below
  // inverts the text with icGetSigVal(), which packs "NULL" into 0x4E554C4C.
  // Emit an empty string for zero instead; ParseJson() already skips an empty
  // signature and leaves m_signature at its zero-initialised value (#1843).
  char buf[32];
  j["signature"] = m_signature ? std::string(icGetSigStr(buf, sizeof(buf), m_signature)) : std::string();
  j["data"] = icJsonDumpHexData(m_pData, m_nDataSize);
  return true;
}

bool CIccMpeJsonBAcs::ParseJson(const IccJson &j, std::string &parseStr)
{
  // CIccTagJsonMultiProcessElement::ToJson stamps inputChannels/outputChannels
  // onto every element generically in its element-array loop, and each element's
  // own ParseJson is responsible for reading them back.  Of the eighteen
  // CIccMpeJson*::ParseJson implementations these two -- BAcs and EAcs -- were
  // the only ones that did not, so the counts were written and then dropped.
  //
  // Nothing left them at a wrong value: CIccMpeCreator::CreateElement builds the
  // element through CIccMpeBAcs(nChannels = 0), so an acs bookend read back from
  // JSON always reported 0 in and 0 out however many the document declared.  The
  // element chain then no longer matched the tag, and a profile that was valid
  // going in came back with
  //
  //   Error! - AToB1Tag:Mis-matching number of input channels in first process element!
  //
  // The XML reader has always done this -- CIccMpeXmlBAcs::ParseXml calls
  // icXmlParseChannels() and refuses the element without it -- which is why the
  // XML round trip of the same profile is byte-exact and only the JSON one is
  // not.  icJsonValidChannels is the JSON-side equivalent of that helper's
  // "both present, both non-zero, both within the channel ceiling" test, and is
  // what every other element reader in this file already uses (#1843).
  int nIn = 0, nOut = 0;
  jGetValue(j, "inputChannels",  nIn);
  jGetValue(j, "outputChannels", nOut);

  if (!icJsonValidChannels(nIn, nOut)) {
    parseStr += "Invalid inputChannels or outputChannels in BAcsElement\n";
    return false;
  }
  m_nInputChannels  = (icUInt16Number)nIn;
  m_nOutputChannels = (icUInt16Number)nOut;

  std::string sig, hex;
  jGetString(j, "signature", sig);
  jGetString(j, "data", hex);
  if (!sig.empty())
    m_signature = (icAcsSignature)icGetSigVal(sig.c_str());
  if (!icJsonValidHexData(hex)) {
    parseStr += "Malformed hex in ACS element data\n";
    return false;
  }
  m_nDataSize = icJsonGetHexDataSize(hex.c_str());
  if (m_pData) { free(m_pData); m_pData = nullptr; }
  if (m_nDataSize) {
    m_pData = (icUInt8Number*)malloc(m_nDataSize);
    if (!m_pData) { m_nDataSize = 0; return false; }
    icJsonGetHexData(m_pData, hex.c_str(), m_nDataSize);
  }
  return true;
}

bool CIccMpeJsonEAcs::ToJson(IccJson &j)
{
  // Guard the zero case exactly as in CIccMpeJsonBAcs::ToJson above -- icSigAcsZero
  // must not be written as the text "NULL", which reparses to 0x4E554C4C.
  char buf[32];
  j["signature"] = m_signature ? std::string(icGetSigStr(buf, sizeof(buf), m_signature)) : std::string();
  j["data"] = icJsonDumpHexData(m_pData, m_nDataSize);
  return true;
}

bool CIccMpeJsonEAcs::ParseJson(const IccJson &j, std::string &parseStr)
{
  // The end-of-chain bookend carries the same two attributes as the begin
  // bookend above and had the same defect; CIccMpeEAcs(nChannels = 0) leaves the
  // counts at zero in exactly the same way.  See CIccMpeJsonBAcs::ParseJson for
  // the reasoning and for why the XML side was already correct (#1843).
  int nIn = 0, nOut = 0;
  jGetValue(j, "inputChannels",  nIn);
  jGetValue(j, "outputChannels", nOut);

  if (!icJsonValidChannels(nIn, nOut)) {
    parseStr += "Invalid inputChannels or outputChannels in EAcsElement\n";
    return false;
  }
  m_nInputChannels  = (icUInt16Number)nIn;
  m_nOutputChannels = (icUInt16Number)nOut;

  std::string sig, hex;
  jGetString(j, "signature", sig);
  jGetString(j, "data", hex);
  if (!sig.empty())
    m_signature = (icAcsSignature)icGetSigVal(sig.c_str());
  if (!icJsonValidHexData(hex)) {
    parseStr += "Malformed hex in ACS element data\n";
    return false;
  }
  m_nDataSize = icJsonGetHexDataSize(hex.c_str());
  if (m_pData) { free(m_pData); m_pData = nullptr; }
  if (m_nDataSize) {
    m_pData = (icUInt8Number*)malloc(m_nDataSize);
    if (!m_pData) { m_nDataSize = 0; return false; }
    icJsonGetHexData(m_pData, hex.c_str(), m_nDataSize);
  }
  return true;
}

// ===========================================================================
// CIccMpeJsonJabToXYZ / XYZToJab  (shared CAM parameter helpers)
// ===========================================================================

static bool icCAMParamsToJson(IccJson &j, CIccCamConverter *pCAM)
{
  if (!pCAM)
    return false;

  IccJson jCAM;
  icFloatNumber xyz[3];
  pCAM->GetParameter_WhitePoint(xyz);
  jCAM["whitePoint"]               = IccJson::array({ (double)xyz[0], (double)xyz[1], (double)xyz[2] });
  jCAM["luminance"]                = (double)pCAM->GetParameter_La();
  jCAM["backgroundLuminance"]      = (double)pCAM->GetParameter_Yb();
  jCAM["impactSurround"]           = (double)pCAM->GetParameter_C();
  jCAM["chromaticInductionFactor"] = (double)pCAM->GetParameter_Nc();
  jCAM["adaptationFactor"]         = (double)pCAM->GetParameter_F();
  j["colorAppearanceParams"] = jCAM;
  return true;
}

static bool icCAMParamsFromJson(const IccJson &j, std::string &parseStr, CIccCamConverter *pCAM)
{
  if (!j.contains("colorAppearanceParams") || !j["colorAppearanceParams"].is_object()) {
    parseStr += "Missing colorAppearanceParams in Jab element\n";
    return false;
  }
  const IccJson &jCAM = j["colorAppearanceParams"];

  if (!jCAM.contains("whitePoint") || !jCAM["whitePoint"].is_array() || jCAM["whitePoint"].size() < 3) {
    parseStr += "Invalid whitePoint in colorAppearanceParams\n";
    return false;
  }
  icFloatNumber xyz[3];
  if (!icJsonGetFloatNumber(jCAM["whitePoint"][0], xyz[0]) ||
      !icJsonGetFloatNumber(jCAM["whitePoint"][1], xyz[1]) ||
      !icJsonGetFloatNumber(jCAM["whitePoint"][2], xyz[2])) {
    parseStr += "whitePoint contains non-numeric value in colorAppearanceParams\n";
    return false;
  }
  pCAM->SetParameter_WhitePoint(xyz);

  icFloatNumber param = 0.0f;
  if (!icJsonGetRequiredFloat(jCAM, "luminance", param, parseStr, "colorAppearanceParams"))
    return false;
  pCAM->SetParameter_La(param);

  if (!icJsonGetRequiredFloat(jCAM, "backgroundLuminance", param, parseStr, "colorAppearanceParams"))
    return false;
  pCAM->SetParameter_Yb(param);

  if (!icJsonGetRequiredFloat(jCAM, "impactSurround", param, parseStr, "colorAppearanceParams"))
    return false;
  if (!std::isfinite((double)param) || param < 0.0f || param > 1.0f) {
    parseStr += "impactSurround in colorAppearanceParams must be in [0.0, 1.0]\n";
    return false;
  }
  pCAM->SetParameter_C(param);

  if (!icJsonGetRequiredFloat(jCAM, "chromaticInductionFactor", param, parseStr, "colorAppearanceParams"))
    return false;
  pCAM->SetParameter_Nc(param);

  if (!icJsonGetRequiredFloat(jCAM, "adaptationFactor", param, parseStr, "colorAppearanceParams"))
    return false;
  pCAM->SetParameter_F(param);

  return true;
}

bool CIccMpeJsonJabToXYZ::ToJson(IccJson &j)
{
  j["inputChannels"]  = (int)m_nInputChannels;
  j["outputChannels"] = (int)m_nOutputChannels;
  return icCAMParamsToJson(j, m_pCAM);
}

bool CIccMpeJsonJabToXYZ::ParseJson(const IccJson &j, std::string &parseStr)
{
  m_nInputChannels = m_nOutputChannels = 3;

  CIccCamConverter *pCAM = new(std::nothrow) CIccCamConverter();
  if (!pCAM) return false;
  if (!icCAMParamsFromJson(j, parseStr, pCAM)) {
    delete pCAM;
    return false;
  }
  SetCAM(pCAM);
  return true;
}

bool CIccMpeJsonXYZToJab::ToJson(IccJson &j)
{
  j["inputChannels"]  = (int)m_nInputChannels;
  j["outputChannels"] = (int)m_nOutputChannels;
  return icCAMParamsToJson(j, m_pCAM);
}

bool CIccMpeJsonXYZToJab::ParseJson(const IccJson &j, std::string &parseStr)
{
  m_nInputChannels = m_nOutputChannels = 3;

  CIccCamConverter *pCAM = new(std::nothrow) CIccCamConverter();
  if (!pCAM) return false;
  if (!icCAMParamsFromJson(j, parseStr, pCAM)) {
    delete pCAM;
    return false;
  }
  SetCAM(pCAM);
  return true;
}

// ===========================================================================
// CIccMpeJsonCalculator
// ===========================================================================

CIccMpeCalculator *CIccMpeJsonCalculator::NewCopy() const
{
  return new CIccMpeJsonCalculator(static_cast<const CIccMpeCalculator&>(*this));
}

void CIccMpeJsonCalculator::clean()
{
  m_sImport = "*";
  m_declVarMap.clear();
  m_varMap.clear();
  m_macroMap.clear();
  m_macroLocalMap.clear();

  for (auto &mp : m_mpeList) {
    delete mp.m_ptr;
    mp.m_ptr = nullptr;
  }
  m_mpeList.clear();

  for (auto &kv : m_mpeMap) {
    delete kv.second.m_ptr;
    kv.second.m_ptr = nullptr;
  }
  m_mpeMap.clear();

  m_nNextVar = 0;
  m_nNextMpe = 0;
}

bool CIccMpeJsonCalculator::validNameChar(char c, bool bFirst)
{
  if (bFirst && !((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_'))
    return false;
  if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
        (c >= '0' && c <= '9') || c == '_'))
    return false;
  return true;
}

bool CIccMpeJsonCalculator::validName(const char *szName)
{
  if (!szName || !*szName)
    return false;
  for (const char *p = szName; *p; p++) {
    if (!validNameChar(*p, p == szName))
      return false;
  }
  return true;
}

bool CIccMpeJsonCalculator::ParseChanMap(ChanVarMap &chanMap, const char *szNames, int nChannels)
{
  chanMap.clear();
  if (!szNames)
    return false;

  int i = 0, size = 1;
  std::string name;
  IndexSizePair isp;

  for (const char *p = szNames; *p && i < nChannels; p++) {
    bool bFirst = name.empty();
    if (*p == ' ') {
      if (!bFirst) {
        isp.first = i; isp.second = size;
        chanMap[name] = isp;
        name.clear(); i += size; size = 1;
      }
    }
    else if (*p == '[' || *p == '(') {
      size = atoi(p + 1);
      // Compared as a subtraction, which cannot wrap.  size is an atoi() result on
      // attacker-supplied text, and the sum "i + size" was formed in int BEFORE it
      // was tested, so a width near INT_MAX overflowed: with
      // "inputNames": "a b[2147483647]", 1 + 2147483647 wraps negative, the test
      // passes, and "b" is recorded as a group 2147483647 channels wide (#2829).
      // UBSan reported the addition.  The loop condition holds i < nChannels
      // here, so nChannels - i is positive and exact.  The bound is unchanged, and
      // is the one CIccMpeXmlCalculator::ParseChanMap applies.
      if (size < 0 || size > nChannels - i) return false;
      for (; *p && *p != ']' && *p != ')'; p++);
      if (!*p) p--;
    }
    else if (validNameChar(*p, bFirst)) {
      name += *p;
    }
    else {
      return false;
    }
  }
  if (!name.empty() && i < nChannels) {
    isp.first = i; isp.second = size;
    chanMap[name] = isp;
  }
  return true;
}

bool CIccMpeJsonCalculator::ValidMacroCalls(const char *szMacroText,
                                             std::string macroStack,
                                             std::string &parseStr,
                                             std::set<std::string> &checked,
                                             icUInt32Number nDepth) const
{
  // Same limit as Flatten, which a longer chain of calls could not pass either.
  if (nDepth >= kMaxFlattenDepth) {
    parseStr += "Macro calls nest more than " + std::to_string(kMaxFlattenDepth) + " levels\n";
    return false;
  }

  // Macros can be called as call{name} or #name
  // One scan for both: looking for each in turn went over the rest of the text
  // again for every call.
  auto FindNextMacro = [](const char *text) -> const char* {
    for (; *text; text++) {
      if (*text == '#' || (*text == 'c' && !strncmp(text, "call{", 5)))
        return text;
    }
    return nullptr;
  };

  for (const char *ptr = FindNextMacro(szMacroText); ptr; ptr = FindNextMacro(ptr)) {
    bool isHash = (ptr[0] == '#');
    if (isHash) ptr++;
    // Give the tokenizer the name alone. It reads on to the next space or comment,
    // which in calls written without one is the end of the macro.
    const size_t nSpace = strspn(ptr, " \t\r\n");
    const std::string call(ptr, nSpace + strcspn(ptr + nSpace, isHash ? "{[(%;/ \t\r\n" : "}%;/ \t\r\n"));
    CIccFuncTokenizer parse(call.c_str(), true);
    parse.GetNext();
    std::string name = isHash ? parse.GetName() : parse.GetReference();

    MacroMap::const_iterator m = m_macroMap.find(name);
    if (m == m_macroMap.end()) {
      parseStr += "Call to undefined macro '" + name + "'\n";
      return false;
    }
    std::string sm = "*" + name + "*";
    if (strstr(macroStack.c_str(), sm.c_str())) {
      parseStr += "Macro recursion detected in call to '" + name + "'\n";
      return false;
    }
    if (checked.find(name) == checked.end()) {
      if (!ValidMacroCalls(m->second.c_str(), macroStack + name + "*", parseStr, checked, nDepth + 1))
        return false;
      checked.insert(name);
    }
    ptr++;
  }
  return true;
}

bool CIccMpeJsonCalculator::ValidateMacroCalls(std::string &parseStr) const
{
  std::set<std::string> checked;
  for (auto &kv : m_macroMap) {
    if (!ValidMacroCalls(kv.second.c_str(), std::string("*") + kv.first + "*", parseStr, checked, 0))
      return false;
    checked.insert(kv.first);
  }
  return true;
}

// Macro text expanded so far for the outermost calculator being parsed on this
// thread and all those inside it.
static thread_local size_t s_nMacroText = 0;

bool CIccMpeJsonCalculator::Flatten(std::string &flatStr, std::string macroName,
                                     const char *szFunc, std::string &parseStr,
                                     icUInt32Number nLocalsOffset,
                                     icUInt32Number nDepth)
{
  // CWE-674: hard cap on macro-call recursion depth (defense in depth;
  // ValidateMacroCalls catches direct cycles, this catches deep non-cyclic
  // chains and any path that bypasses validation).
  if (nDepth >= kMaxFlattenDepth) {
    parseStr += "Macro recursion depth limit exceeded in '" + macroName + "'\n";
    return false;
  }
  if (nDepth) {
    s_nMacroText += strlen(szFunc) + 1;
    if (s_nMacroText > kMaxMacroText) {
      parseStr += "Macro calls expand to more than " + std::to_string(kMaxMacroText) + " bytes\n";
      return false;
    }
  }

  CIccFuncTokenizer parse(szFunc, true);

  while (parse.GetNext()) {
    std::string token = parse.GetLast();
    const char *tok = token.c_str();

    // -- Macro call --------------------------------------------------------
    if (!strncmp(tok, "call{", 5) || tok[0] == '#') {
      std::string nameIter, name;
      if (tok[0] == '#')
        nameIter = token.substr(1);
      else
        nameIter = parse.GetReference();

      for (const char *p = nameIter.c_str(); *p && *p != '[' && *p != '('; p++)
        name += *p;

      MacroMap::iterator m = m_macroMap.find(name);
      if (m == m_macroMap.end()) {
        parseStr += "Call to undefined macro '" + name + "'\n";
        return false;
      }
      icUInt16Number nLocalsSize = 0;
      TempDeclVarMap::iterator locals = m_macroLocalMap.find(macroName);
      if (locals != m_macroLocalMap.end())
        nLocalsSize = locals->second.m_size;

      if (!Flatten(flatStr, name, m->second.c_str(), parseStr, nLocalsOffset + nLocalsSize, nDepth + 1))
        return false;
    }

    // -- Input/output channel references -----------------------------------
    else if (!strncmp(tok, "in{", 3) || !strncmp(tok, "out{", 4)) {
      std::string op  = parse.GetName();
      std::string ref = parse.GetReference();
      std::string refroot;
      for (const char *p = ref.c_str(); *p && *p != ',' && *p != '(' && *p != '['; p++)
        refroot += *p;

      ChanVarMap *pMap = (op == "in") ? &m_inputMap : &m_outputMap;
      ChanVarMap::iterator ci = pMap->find(refroot);
      if (ci == pMap->end()) {
        parseStr += "Invalid '" + op + "' channel reference '" + refroot + "'\n";
        return false;
      }

      char index[80];
      if (refroot != ref) {
        std::string select = ref.substr(refroot.size());
        int offset = 0, sz = 1;
        if (select[0] == '[' || select[0] == '(') {
          const char *p;
          offset = atoi(select.c_str() + 1);
          for (p = select.c_str() + 1; *p && *p != ')' && *p != ']'; p++);
          // Identical to the defect fixed in CIccMpeXmlCalculator::Flatten (#2323),
          // reachable as "in{Lab(XXXX" as well as "in{Lab[XXXX".  (The XML copy
          // tested select[1] for the '(' case -- a typo that kept that spelling
          // out of its block and quietly read index 0; corrected as the follow-up
          // to #2365.)  An unterminated index leaves p on the NUL terminator, so
          // "p + 1" addresses one past it and the assignment runs strlen from there:
          // a stack-buffer-overflow read when the selector is exactly 15 characters
          // and fills the string's inline SSO buffer, a heap-buffer-overflow at 16 or
          // more, and no diagnostic at all below that -- where the malformed
          // reference is simply accepted.  Refused for the same reason as the XML
          // side: the checks either side already refuse an unknown channel name and
          // an out-of-range offset/size.
          if (!*p) {
            parseStr += "Unterminated index in '" + op + "' channel reference '" + ref + "'\n";
            return false;
          }
          select = p + 1;
        }
        if (select[0] == ',') sz = atoi(select.c_str() + 1);
        // Summed in a width that cannot wrap, as in the XML twin (#2323): offset
        // and sz are both atoi() results on attacker-supplied text, so this was int
        // arithmetic over two unbounded values and overflowed before it could be
        // tested.  Signed overflow has no defined behaviour, so there is no working
        // input to preserve; the value is still refused, just at this guard.
        //
        // NOTE the bound is m_nInputChannels for BOTH operators here too, so an
        // out{} reference is range-checked against the INPUT count.  Reported on
        // #2323 for a ruling rather than changed here, because it changes which
        // documents are accepted rather than removing undefined behaviour.
        const long long nEnd = (long long)ci->second.first + offset + sz;
        if (sz < 0 || offset < 0 || nEnd > (long long)m_nInputChannels) {
          parseStr += "Invalid '" + op + "' channel offset/size '" + refroot + "'\n";
          return false;
        }
        snprintf(index, sizeof(index), "(%d,%d)", ci->second.first + offset, sz);
      }
      else if (ci->second.second > 1) {
        snprintf(index, sizeof(index), "(%d,%d)", ci->second.first, ci->second.second);
      }
      else {
        snprintf(index, sizeof(index), "(%d)", ci->second.first);
      }
      flatStr += op + index + " ";
    }

    // -- Temporary variable operations -------------------------------------
    else if (!strncmp(tok, "tget{", 5) || !strncmp(tok, "tput{", 5) ||
             !strncmp(tok, "tsav{", 5)) {
      std::string op  = parse.GetName();
      std::string ref = parse.GetReference();
      std::string refroot;
      for (const char *p = ref.c_str(); *p && *p != '[' && *p != '('; p++)
        refroot += *p;

      // Macro local variables (prefixed with @)
      if (!macroName.empty() && !refroot.empty() && refroot[0] == '@') {
        std::string localName = refroot.substr(1);
        TempDeclVarMap::iterator locals = m_macroLocalMap.find(macroName);
        if (locals == m_macroLocalMap.end()) {
          parseStr += "Reference to undeclared local '" + localName + "' in macro '" + macroName + "'\n";
          return false;
        }
        // The search below goes through them one by one, so it counts as work too.
        s_nMacroText += locals->second.m_members.size() / 8;
        if (s_nMacroText > kMaxMacroText) {
          parseStr += "Macro calls expand to more than " + std::to_string(kMaxMacroText) + " bytes\n";
          return false;
        }
        bool localFound = false;
        unsigned long nLocalOffset = 0, nLocalSize = 0;
        for (auto &m : locals->second.m_members) {
          if (m.m_name == localName) {
            nLocalOffset = m.m_pos; nLocalSize = m.m_size; localFound = true; break;
          }
        }
        if (!localFound) {
          parseStr += "Reference to undeclared local '" + localName + "' in macro '" + macroName + "'\n";
          return false;
        }
        int voffset = 0, vsize = (int)nLocalSize;
        if (ref != refroot) {
          CIccFuncTokenizer p2(ref.c_str());
          p2.GetNext();
          icUInt16Number vo = 0, vs = 1;
          if (!p2.GetIndex(vo, vs, 0, 1)) {
            parseStr += "Invalid index for local '" + ref + "' in macro '" + macroName + "'\n";
            return false;
          }
          voffset = vo; vsize = vs + 1;
        }
        if (voffset + vsize > (int)nLocalSize) {
          parseStr += "Out of bounds indexing local '" + refroot + "' in macro '" + macroName + "'\n";
          return false;
        }
        if (nLocalsOffset + nLocalOffset + voffset + vsize > 65536) {
          parseStr += "Temporary variable addressing out of bounds\n";
          return false;
        }
        char idx[80];
        if (vsize == 1)
          snprintf(idx, sizeof(idx), "[%lu]", nLocalsOffset + nLocalOffset + voffset);
        else
          snprintf(idx, sizeof(idx), "[%lu,%d]", nLocalsOffset + nLocalOffset + voffset, vsize);
        flatStr += "l" + op.substr(1) + idx + " ";
      }
      else {
        // Named temporary variable
        TempVarMap::iterator var = m_varMap.find(refroot);
        if (var == m_varMap.end()) {
          // Try to allocate from declVarMap
          std::string root;
          for (const char *p = refroot.c_str(); *p && *p != '.'; p++) root += *p;

          TempDeclVarMap::iterator decl = m_declVarMap.find(root);
          if (decl == m_declVarMap.end()) {
            parseStr += "Reference to undeclared variable '" + ref + "'\n";
            return false;
          }
          if (decl->second.m_pos < 0) {
            m_varMap[root] = CIccTempVar(root, m_nNextVar, decl->second.m_size);
            decl->second.m_pos = m_nNextVar;
            if (refroot.find('.') != std::string::npos) {
              for (auto &m : decl->second.m_members) {
                m_varMap[root + "." + m.m_name] =
                    CIccTempVar(root + "." + m.m_name, m_nNextVar + m.m_pos, m.m_size);
              }
            }
            if (m_nNextVar + decl->second.m_size > 65536) {
              parseStr += "Temporary variable addressing out of bounds\n";
              return false;
            }
            m_nNextVar += decl->second.m_size;
          }
          else {
            m_varMap[root] = CIccTempVar(root, decl->second.m_pos, decl->second.m_size);
            if (refroot.find('.') != std::string::npos) {
              for (auto &m : decl->second.m_members) {
                m_varMap[root + "." + m.m_name] =
                    CIccTempVar(root + "." + m.m_name, decl->second.m_pos + m.m_pos, m.m_size);
              }
            }
          }
          var = m_varMap.find(refroot);
          if (var == m_varMap.end()) {
            parseStr += "Reference to undeclared variable '" + refroot + "'\n";
            return false;
          }
        }
        int voffset = 0, vsize = var->second.m_size;
        if (ref != refroot) {
          CIccFuncTokenizer p2(ref.c_str());
          p2.GetNext();
          icUInt16Number vo = 0, vs = 1;
          if (!p2.GetIndex(vo, vs, 0, 1)) {
            parseStr += "Invalid index for variable '" + ref + "'\n";
            return false;
          }
          voffset = vo; vsize = vs + 1;
        }
        if (voffset + vsize > var->second.m_size) {
          parseStr += "Out of bounds indexing '" + refroot + "'\n";
          return false;
        }
        if (var->second.m_pos + voffset + vsize > 65536) {
          parseStr += "Temporary variable addressing out of bounds\n";
          return false;
        }
        char idx[80];
        if (vsize == 1)
          snprintf(idx, sizeof(idx), "[%d]", var->second.m_pos + voffset);
        else
          snprintf(idx, sizeof(idx), "[%d,%d]", var->second.m_pos + voffset, vsize);
        flatStr += op + idx + " ";
      }
    }

    // -- Sub-element references ---------------------------------------------
    else if (!strncmp(tok, "elem{", 5) || !strncmp(tok, "curv{", 5) ||
             !strncmp(tok, "clut{", 5) || !strncmp(tok, "mtx{",  4) ||
             !strncmp(tok, "fJab{", 5) || !strncmp(tok, "tJab{", 5) ||
             !strncmp(tok, "calc{", 5) || !strncmp(tok, "tint{", 5)) {
      std::string op  = parse.GetName();
      std::string ref = parse.GetReference();
      MpePtrMap::iterator e = m_mpeMap.find(ref);
      if (e == m_mpeMap.end()) {
        parseStr += "Unknown sub-element reference: " + token + "\n";
        return false;
      }
      if (e->second.m_nIndex < 0) {
        if (e->second.m_ptr) {
          m_mpeList.push_back(CIccMpePtr(e->second.m_ptr, m_nNextMpe));
          e->second.m_ptr = nullptr;
          e->second.m_nIndex = m_nNextMpe;
          m_nNextMpe++;
        }
        else {
          parseStr += "Invalid sub-element reference: " + token + "\n";
          return false;
        }
      }
      char idx[80];
      snprintf(idx, sizeof(idx), "(%d)", e->second.m_nIndex);
      flatStr += op + idx + " ";
    }

    // -- Pass through any other token --------------------------------------
    else {
      flatStr += tok;
      flatStr += " ";
    }
  }
  return true;
}

bool CIccMpeJsonCalculator::UpdateLocals(std::string &func, std::string sFunc,
                                          std::string &parseStr, int nLocalsOffset)
{
  func.clear();
  CIccFuncTokenizer parse(sFunc.c_str(), true);

  while (parse.GetNext()) {
    std::string token = parse.GetLast();
    const char *tok = token.c_str();

    if (!strncmp(tok, "lget[", 5) || !strncmp(tok, "lput[", 5) ||
        !strncmp(tok, "lsav[", 5)) {
      std::string op = parse.GetName();
      CIccFuncTokenizer p2(tok + 4);
      icUInt16Number vo = 0, vs = 1;
      if (!p2.GetIndex(vo, vs, 0, 1)) {
        parseStr += "Invalid local variable index\n";
        return false;
      }
      int voffset = vo + nLocalsOffset;
      int vsize   = vs + 1;
      // The temporary-variable memory holds up to 65536 slots (indices 0..65535,
      // i.e. icMaxDataStackSize + 1); a [voffset, voffset+vsize) range fits iff
      // voffset + vsize <= 65536. Use > 65536 to match the named-variable bounds
      // checks above: the prior > 65535 was off-by-one and wrongly rejected a
      // local that legitimately occupies the final slot.
      if (voffset + vsize > 65536) {
        parseStr += "Local variable out of bounds - too many variables.\n";
        return false;
      }
      char idx[80];
      if (vsize == 1) snprintf(idx, sizeof(idx), "[%d]", voffset);
      else            snprintf(idx, sizeof(idx), "[%d,%d]", voffset, vsize);
      func += "t" + op.substr(1) + idx + " ";
    }
    else {
      func += tok;
      func += " ";
    }
  }
  return true;
}

// Release the stream and the heap buffer before descending into another file.
static bool ReadCalculatorImport(const std::string &file, std::string &text,
                                 std::string &parseStr, size_t &remainingImportBytes)
{
  size_t fileLen;
  std::unique_ptr<CIccIO> io(IccJsonImport::OpenValidated(file, "Calculator", parseStr, fileLen));
  if (!io)
    return false;

  if (fileLen <= remainingImportBytes) {
    // Host streams can report zero length. Charge the bytes actually read.
    std::vector<char> chunk(65536);
    while (remainingImportBytes) {
      const size_t request = (std::min)(remainingImportBytes, chunk.size());
      const size_t nRead = io->Read8(chunk.data(), request);
      if (!nRead)
        return true;
      if (nRead > request) {
        parseStr += "Invalid read count for calculator import '" + icSanitizeConsoleText(file) + "'\n";
        return false;
      }
      remainingImportBytes -= nRead;
      text.append(chunk.data(), nRead);
    }

    // At the exact limit, distinguish EOF from excess data without appending it.
    char extra;
    if (!io->Read8(&extra, 1))
      return true;
  }

  parseStr += "Calculator import byte budget exceeded by file '" +
              icSanitizeConsoleText(file) + "'\n";
  return false;
}

// Import files open on this thread. A sub-element of an imported file can be a
// calculator with imports of its own, so the limits on the two nestings multiplied
// when each calculator counted its imports from zero.
static thread_local icUInt32Number s_nImportDepth = 0;

// Calculators being parsed on this thread, each a sub-element of the one before.
static thread_local int s_jsonCalcDepth = 0;

// Import files read for one outermost calculator and all those inside it. Files that each import two more
// double the work at every level, and small ones hardly count against a size limit.
static thread_local icUInt32Number s_nImportFiles = 0;
static const icUInt32Number kMaxImportFiles = 4096;

namespace {
struct CIccImportDepth {
  explicit CIccImportDepth(icUInt32Number nDepth) : m_nSaved(s_nImportDepth) { s_nImportDepth = nDepth; }
  ~CIccImportDepth() { s_nImportDepth = m_nSaved; }
  icUInt32Number m_nSaved;
};
}

// ---------------------------------------------------------------------------
// ParseImport -- recursively load variables, macros, and sub-elements from
// either the top-level JSON (importPath=="*") or an imported JSON file.
// ---------------------------------------------------------------------------
bool CIccMpeJsonCalculator::ParseImport(const IccJson &j, std::string importPath,
                                         std::string &parseStr, icUInt32Number nDepth)
{
  // Share one budget across the whole import tree, including sibling reads and the
  // imports of the calculators inside this one, which otherwise each began again
  // with a full one. The next outermost calculator starts afresh.
  static thread_local size_t remainingImportBytes = 0;
  if (!s_nImportDepth && s_jsonCalcDepth <= 1) {
    remainingImportBytes = IccJsonMaxImportBytes();
    s_nImportFiles = 0;
  }
  return ParseImportWithBudget(j, importPath, parseStr, nDepth, remainingImportBytes);
}

bool CIccMpeJsonCalculator::ParseImportWithBudget(const IccJson &j, std::string importPath,
                                                   std::string &parseStr, icUInt32Number nDepth,
                                                   size_t &remainingImportBytes)
{
  // Process imports (nested JSON files)
  if (j.contains("imports") && j["imports"].is_array()) {
    for (const IccJson &imp : j["imports"]) {
      std::string file;
      jGetString(imp, "file", file);
      if (file.empty()) {
        parseStr += "Missing file in import entry\n";
        return false;
      }
      if (!IccJsonImport::CheckName(file, "Calculator", parseStr))
        return false;
      if (importPath.find("*" + file + "*") != std::string::npos)
        continue;  // Already on the current import chain.

      // A chain of distinct files, each importing the next, recursed once per
      // file with nothing to stop it, so a long enough chain overflowed the
      // stack (#3202).  The XML reader stops at the same depth.
      if (nDepth >= kMaxImportDepth) {
        parseStr += "Calculator import nesting exceeds " +
                    std::to_string(kMaxImportDepth) + " levels\n";
        return false;
      }
      if (++s_nImportFiles > kMaxImportFiles) {
        parseStr += "Calculator imports more than " +
                    std::to_string(kMaxImportFiles) + " files\n";
        return false;
      }

      std::string text;
      if (!ReadCalculatorImport(file, text, parseStr, remainingImportBytes))
        return false;
      // An import file is a document of its own, so it gets the same depth
      // bound as the profile document that names it (#3209).
      if (!icJsonDepthWithinLimit(text)) {
        parseStr += "JSON nesting in import file '" + icSanitizeConsoleText(file) +
                    "' exceeds " + std::to_string(kIccJsonMaxDepth) + " levels\n";
        return false;
      }
      IccJson jImport;
      try {
        jImport = IccJson::parse(text);
      }
      catch (...) {
        parseStr += "Invalid JSON in import file '" + icSanitizeConsoleText(file) + "'\n";
        return false;
      }

      CIccImportDepth importDepth(nDepth + 1);
      if (!ParseImportWithBudget(jImport, importPath + file + "*", parseStr,
                                 nDepth + 1, remainingImportBytes))
        return false;
    }
  }

  // Load dependencies before processing the declarations in this file.
  return ParseVariables(j, importPath, parseStr) &&
         ParseMacros(j, parseStr) &&
         ParseSubElements(j, importPath, parseStr);
}

bool CIccMpeJsonCalculator::ParseVariables(const IccJson &j, const std::string &importPath,
                                           std::string &parseStr)
{
  if (j.contains("variables") && j["variables"].is_array()) {
    for (const IccJson &jVar : j["variables"]) {
      std::string name;
      jGetString(jVar, "name", name);
      if (!validName(name.c_str())) {
        // A name that fails validName() can hold anything, CR, LF and escape
        // sequences included, and the report reaches a console or log (#2851, #2852).
        parseStr += "Invalid variable name '" + icSanitizeConsoleText(name) + "'\n";
        return false;
      }
      if (m_declVarMap.find(name) != m_declVarMap.end()) {
        parseStr += "Variable '" + name + "' was previously declared\n";
        return false;
      }

      // Read as the XML reader does (icXmlParseU32/icXmlParseU16): a
      // non-negative integer that fits, or the document is refused.  The
      // results were ignored and size was narrowed to 16 bits on the way into
      // CIccTempDeclVar, so size 65539 declared 3 elements, and "abc" or -7
      // declared 1 (#2852).  Size 0 still declares 1 element, as in XML.
      int offset = -1;
      icUInt16Number size = 1;
      if (jVar.contains("position")) {
        icUInt32Number nPosition = 0;
        if (!jVar["position"].is_number_integer() ||
            !jsonToValue(jVar["position"], nPosition) ||
            nPosition > (icUInt32Number)(std::numeric_limits<int>::max)()) {
          parseStr += "Invalid position for variable '" + name + "'\n";
          return false;
        }
        offset = (int)nPosition;
      }
      if (jVar.contains("size")) {
        if (!jVar["size"].is_number_integer() || !jsonToValue(jVar["size"], size)) {
          parseStr += "Invalid size for variable '" + name + "'\n";
          return false;
        }
      }
      if (size < 1) size = 1;

      if (offset >= 0 && importPath != "*") {
        parseStr += "Position cannot be specified for imported variables\n";
        return false;
      }

      CIccTempDeclVar var(name, offset, size);

      // Optional members string: "m1 m2[2] m3"
      std::string members;
      jGetString(jVar, "members", members);
      if (!members.empty()) {
        CIccFuncTokenizer parse(members.c_str());
        int off = 0;
        while (parse.GetNext()) {
          std::string mname = parse.GetName();
          if (!validName(mname.c_str())) {
            parseStr += "Invalid member name '" + icSanitizeConsoleText(mname) + "' for variable '" + name + "'\n";
            return false;
          }
          icUInt16Number msize = 0, extra = 0;
          const char *idx = parse.GetPos();
          while (*idx == ' ' || *idx == '\t' || *idx == '\r' || *idx == '\n')
            idx++;
          if (*idx == '[' || *idx == '(') {
            if (!parse.GetIndex(msize, extra, 1, 0)) {
              parseStr += "Invalid size index for member '" + mname + "' in variable '" + name + "'\n";
              return false;
            }
          }
          msize++;
          if (msize < 1) msize = 1;
          var.m_members.push_back(CIccTempVar(mname, off, msize));
          off += msize;
        }
        if (var.m_size < off) var.m_size = off;
      }
      m_declVarMap[name] = var;
    }
  }
  return true;
}

bool CIccMpeJsonCalculator::ParseMacros(const IccJson &j, std::string &parseStr)
{
  if (j.contains("macros") && j["macros"].is_array()) {
    for (const IccJson &jMacro : j["macros"]) {
      std::string name, body;
      jGetString(jMacro, "name", name);
      jGetString(jMacro, "body", body);

      if (!validName(name.c_str())) {
        parseStr += "Invalid macro name '" + icSanitizeConsoleText(name) + "'\n";
        return false;
      }
      if (body.empty()) {
        parseStr += "Missing body for macro '" + name + "'\n";
        return false;
      }

      MacroMap::iterator m = m_macroMap.find(name);
      if (m != m_macroMap.end()) {
        if (m->second == body) continue;
        parseStr += "Macro '" + name + "' was previously defined differently\n";
        return false;
      }
      m_macroMap[name] = body;

      // Optional local variable declarations: "loc1 loc2[2]"
      std::string locals;
      jGetString(jMacro, "locals", locals);
      if (!locals.empty()) {
        CIccTempDeclVar var(name, 0, 0);
        CIccFuncTokenizer parse(locals.c_str());
        int off = 0;
        while (parse.GetNext()) {
          std::string lname = parse.GetName();
          if (!validName(lname.c_str())) {
            parseStr += "Invalid local name '" + icSanitizeConsoleText(lname) + "' for macro '" + name + "'\n";
            return false;
          }
          icUInt16Number lsize = 0, extra = 0;
          const char *idx = parse.GetPos();
          while (*idx == ' ' || *idx == '\t' || *idx == '\r' || *idx == '\n')
            idx++;
          if (*idx == '[' || *idx == '(') {
            if (!parse.GetIndex(lsize, extra, 1, 0)) {
              parseStr += "Invalid size index for local '" + lname + "' in macro '" + name + "'\n";
              return false;
            }
          }
          lsize++;
          if (lsize < 1) lsize = 1;
          var.m_members.push_back(CIccTempVar(lname, off, lsize));
          off += lsize;
        }
        if (var.m_size < off) var.m_size = off;
        m_macroLocalMap[name] = var;
      }
    }
  }
  return true;
}

bool CIccMpeJsonCalculator::ParseSubElements(const IccJson &j, const std::string &importPath,
                                             std::string &parseStr)
{
  if (j.contains("subElements") && j["subElements"].is_array()) {
    for (const IccJson &jElem : j["subElements"]) {
      std::string name;
      jGetString(jElem, "name", name);

      if (!name.empty()) {
        if (!validName(name.c_str())) {
          parseStr += "Invalid SubElement name '" + icSanitizeConsoleText(name) + "'\n";
          return false;
        }
        if (m_mpeMap.find(name) != m_mpeMap.end()) {
          parseStr += "Duplicate SubElement '" + name + "'\n";
          return false;
        }
      }
      else if (importPath != "*") {
        parseStr += "Imported SubElements must be named\n";
        return false;
      }

      // Read the "type" discriminator field
      std::string typeName;
      jGetString(jElem, "type", typeName);
      if (typeName.empty()) {
        parseStr += "Missing 'type' field in subElements entry\n";
        return false;
      }

      icElemTypeSignature sig = icJsonGetElemTypeNameSig(typeName.c_str());
      CIccMultiProcessElement *pMpe = CIccMpeCreator::CreateElement(sig);
      if (!pMpe) {
        parseStr += "Unknown SubElement type '" + typeName + "'\n";
        return false;
      }

      // Propagate import path to nested calculators
      if (!strcmp(pMpe->GetClassName(), "CIccMpeJsonCalculator")) {
        static_cast<CIccMpeJsonCalculator*>(pMpe)->m_sImport = importPath;
      }

      IIccExtensionMpe *pExt = pMpe->GetExtension();
      if (!pExt || strcmp(pExt->GetExtClassName(), "CIccMpeJson") != 0) {
        parseStr += std::string(pMpe->GetClassName()) + " is not a CIccMpeJson\n";
        delete pMpe;
        return false;
      }

      // ToJson writes each sub-element's "Reserved", but nothing read it back.
      // An unsigned JSON integer that fits the 32-bit word, as for the tint
      // array's "arrayReserved".
      icUInt64Number nReserved = 0;
      if (jsonExistsField(jElem, "Reserved") &&
          (!jElem["Reserved"].is_number_unsigned() ||
           !jGetValue(jElem, "Reserved", nReserved) || nReserved > 0xFFFFFFFFull)) {
        parseStr += "Reserved is out of range in SubElement '" + typeName + "'\n";
        delete pMpe;
        return false;
      }
      pMpe->m_nReserved = (icUInt32Number)nReserved;

      CIccMpeJson *pJsonMpe = static_cast<CIccMpeJson*>(pExt);
      if (!pJsonMpe->ParseJson(jElem, parseStr)) {
        parseStr += "Unable to parse SubElement '" + typeName + "'\n";
        delete pMpe;
        return false;
      }

      if (name.empty()) {
        m_mpeList.push_back(CIccMpePtr(pMpe, m_nNextMpe));
        m_nNextMpe++;
      }
      else {
        m_mpeMap[name] = CIccMpePtr(pMpe);
      }
    }
  }

  return true;
}

bool CIccMpeJsonCalculator::ToJson(IccJson &j)
{
  j["inputChannels"]  = (int)NumInputChannels();
  j["outputChannels"] = (int)NumOutputChannels();

  // ICC.2:2023 Table 85b calculatorLimits, written only when the element has one.
  if (m_bHasLimits) {
    IccJson limits;
    limits["maxStackSize"]    = m_nMaxStackSize;
    limits["maxTempChannels"] = m_nMaxTempChannels;
    limits["maxOperations"]   = m_nMaxOperations;
    j["calculatorLimits"] = limits;
  }

  // Emit sub-elements (anonymous, in order)
  if (m_SubElem && m_nSubElem) {
    IccJson elems = IccJson::array();
    // CWE-400/CWE-834: m_nSubElem is the CIccMpeCalculator field that Read() caps at
    // MAX_CALC_ELEMENTS (IccMpeCalc.h) while sizing m_SubElem[], so this serialization
    // walk never exceeds the allocation. Assert that bound on the field before the
    // walk (a valid count is strictly less than the cap) and keep it mirrored inline.
    if (m_nSubElem >= MAX_CALC_ELEMENTS)
      return false;
    for (icUInt32Number i = 0; i < m_nSubElem && i < MAX_CALC_ELEMENTS; i++) {
      if (!m_SubElem[i]) return false;
      IIccExtensionMpe *pExt = m_SubElem[i]->GetExtension();
      if (!pExt || strcmp(pExt->GetExtClassName(), "CIccMpeJson") != 0)
        return false;
      CIccMpeJson *pJsonMpe = static_cast<CIccMpeJson*>(pExt);
      IccJson elemObj;
      elemObj["type"]           = icJsonGetElemTypeName(m_SubElem[i]->GetType());
      elemObj["inputChannels"]  = (int)m_SubElem[i]->NumInputChannels();
      elemObj["outputChannels"] = (int)m_SubElem[i]->NumOutputChannels();
      // Unsigned, as the schema and the reader take it: an int cast wrote a
      // value with bit 31 set as a negative number.
      if (m_SubElem[i]->m_nReserved)
        elemObj["Reserved"] = (unsigned int)m_SubElem[i]->m_nReserved;
      if (!pJsonMpe->ToJson(elemObj))
        return false;
      elems.push_back(elemObj);
    }
    j["subElements"] = elems;
  }

  // Emit main function bytecode as text
  if (m_calcFunc) {
    std::string desc;
    m_calcFunc->Describe(desc, 100, 0);
    j["mainFunction"] = desc;
  }

  return true;
}

bool CIccMpeJsonCalculator::ParseJson(const IccJson &j, std::string &parseStr)
{
  // A calculator's sub-elements can hold calculators, directly or through a
  // sampled calculator curve, and each level costs several stack frames.  With
  // no limit, deeply nested JSON overflowed the stack, and so did an imported
  // file whose sub-element calculator imports that file again, because each
  // calculator starts its own import path (#3202).  The XML reader stops at
  // the same depth.
  struct DepthGuard {
    int *p;
    explicit DepthGuard(int *pp) : p(pp) { ++*p; }
    ~DepthGuard() { --*p; }
  } depthGuard(&s_jsonCalcDepth);
  if (s_jsonCalcDepth == 1)
    s_nMacroText = 0;
  if (s_jsonCalcDepth > kMaxCalcDepth) {
    parseStr += "CalculatorElement nesting exceeds " +
                std::to_string(kMaxCalcDepth) + " levels\n";
    return false;
  }

  int nIn = 0, nOut = 0;
  jGetValue(j, "inputChannels",  nIn);
  jGetValue(j, "outputChannels", nOut);
  if (!icJsonValidChannels(nIn, nOut)) {
    parseStr += "Invalid inputChannels or outputChannels in CalculatorElement\n";
    return false;
  }

  SetSize((icUInt16Number)nIn, (icUInt16Number)nOut);
  clean();

  // Named input/output channels
  std::string inputNames, outputNames;
  jGetString(j, "inputNames",  inputNames);
  jGetString(j, "outputNames", outputNames);

  if (!ParseChanMap(m_inputMap,  inputNames.c_str(),  m_nInputChannels)) {
    parseStr += "Invalid name for inputChannels\n";
    return false;
  }
  if (!ParseChanMap(m_outputMap, outputNames.c_str(), m_nOutputChannels)) {
    parseStr += "Invalid name for outputChannels\n";
    return false;
  }

  // ICC.2:2023 Table 85b calculatorLimits; a missing key is 0, no maximum.
  m_bHasLimits = false;
  m_nMaxStackSize = m_nMaxTempChannels = m_nMaxOperations = 0;
  memset(m_nLimitsReserved, 0, sizeof(m_nLimitsReserved));
  if (j.contains("calculatorLimits")) {
    const IccJson &limits = j["calculatorLimits"];
    const char *keys[3] = { "maxStackSize", "maxTempChannels", "maxOperations" };
    icUInt32Number *vals[3] = { &m_nMaxStackSize, &m_nMaxTempChannels, &m_nMaxOperations };
    if (!limits.is_object()) {
      parseStr += "Invalid calculatorLimits in CalculatorElement\n";
      return false;
    }
    for (int k = 0; k < 3; k++) {
      if (limits.contains(keys[k]) &&
          (!limits[keys[k]].is_number_unsigned() || !jGetValue(limits, keys[k], *vals[k]))) {
        parseStr += "Invalid calculatorLimits ";
        parseStr += keys[k];
        parseStr += " in CalculatorElement\n";
        return false;
      }
    }
    m_bHasLimits = true;
  }

  // Load variables, macros, and sub-elements (including any imports)
  if (!ParseImport(j, "*", parseStr, s_nImportDepth))
    return false;

  if (!ValidateMacroCalls(parseStr))
    return false;

  // Main function string
  std::string mainFunc;
  jGetString(j, "mainFunction", mainFunc);
  if (mainFunc.empty()) {
    parseStr += "Missing mainFunction in CalculatorElement\n";
    return false;
  }

  // Advance m_nNextVar past any fixed-position variables
  for (auto &kv : m_declVarMap) {
    if (kv.second.m_pos >= 0) {
      int next = kv.second.m_pos + kv.second.m_size;
      if (next > m_nNextVar) m_nNextVar = next;
    }
  }

  // Expand macros, resolve variable / channel / element references
  std::string flatFunc;
  if (!Flatten(flatFunc, "", mainFunc.c_str(), parseStr, 0))
    return false;

  // Resolve lget/lput/lsav local variable offsets if macros used locals
  if (!m_macroLocalMap.empty()) {
    std::string localFunc;
    if (!UpdateLocals(localFunc, flatFunc, parseStr, m_nNextVar))
      return false;
    flatFunc = localFunc;
  }

  // Transfer sub-elements referenced from the function to the compiled array
  int n = 0;
  for (auto &mp : m_mpeList) {
    SetSubElem(n++, mp.m_ptr);
    mp.m_ptr = nullptr;
  }

  icFuncParseStatus stat = SetCalcFunc(flatFunc.c_str(), parseStr);
  if (stat != icFuncParseNoError) {
    char buf[65];
    size_t len = std::min(sizeof(buf) - 1, flatFunc.size());
    strncpy(buf, flatFunc.c_str(), len);
    buf[len] = 0;
    switch (stat) {
      case icFuncParseSyntaxError:
        parseStr += "Syntax error in CalculatorElement MainFunction: \""; break;
      case icFuncParseInvalidOperation:
        parseStr += "Invalid operation in CalculatorElement MainFunction: \""; break;
      case icFuncParseStackUnderflow:
        parseStr += "Stack underflow in CalculatorElement MainFunction: \""; break;
      case icFuncParseInvalidChannel:
        parseStr += "Invalid channel in CalculatorElement MainFunction: \""; break;
      default:
        parseStr += "Unable to parse CalculatorElement MainFunction: \"";
    }
    parseStr += buf;
    parseStr += "\"\n";
    return false;
  }

  clean();  // Free all parse-time state; compiled data is in base class
  return true;
}

// ===========================================================================
// Spectral elements -- shared helpers
// ===========================================================================

static IccJson icSpectralRangeToJson(const icSpectralRange &range)
{
  IccJson j;
  j["start"] = (double)icF16toF(range.start);
  j["end"]   = (double)icF16toF(range.end);
  j["steps"] = (int)range.steps;
  return j;
}

static bool icSpectralRangeFromJson(const IccJson &j, icSpectralRange &range, std::string &parseStr)
{
  if (!j.contains("wavelengths") || !j["wavelengths"].is_object()) {
    parseStr += "Missing wavelengths in spectral element\n";
    return false;
  }
  const IccJson &jw = j["wavelengths"];
  double dStart = 0.0, dEnd = 0.0;
  int nSteps = 0;
  jGetValue(jw, "start", dStart);
  jGetValue(jw, "end",   dEnd);
  jGetValue(jw, "steps", nSteps);
  if (dStart >= dEnd || nSteps < 2 || nSteps > kIccJsonMaxSpectralSteps) {
    parseStr += "Invalid spectral range (steps out of range)\n";
    return false;
  }
  range.start = icFtoF16((icFloat32Number)dStart);
  range.end   = icFtoF16((icFloat32Number)dEnd);
  range.steps = (icUInt16Number)nSteps;
  return true;
}

static IccJson icFloatArrayToJson(const icFloatNumber *buf, int n)
{
  IccJson arr = IccJson::array();
  for (int i = 0; i < n; i++)
    arr.push_back((double)buf[i]);
  return arr;
}

static bool icFloatArrayFromJson(const IccJson &j, const char *field,
                                  icFloatNumber *buf, int n, std::string &parseStr,
                                  bool bRequired = true)
{
  if (!j.contains(field)) {
    if (bRequired)
      parseStr += std::string("Missing ") + field + " in spectral element\n";
    return !bRequired;
  }
  if (!j[field].is_array()) {
    parseStr += std::string(field) + " must be an array in spectral element\n";
    return false;
  }
  const IccJson &arr = j[field];
  if (n < 0 || arr.size() != (size_t)n) {
    parseStr += std::string(field) + " count does not match spectral element size\n";
    return false;
  }
  for (int i = 0; i < n; i++) {
    if (!icJsonGetFloatNumber(arr[i], buf[i])) {
      parseStr += std::string(field) + " contains non-numeric value in spectral element\n";
      return false;
    }
  }
  return true;
}

// ===========================================================================
// CIccMpeJsonEmissionMatrix / CIccMpeJsonInvEmissionMatrix
// ===========================================================================

// numVectors() is protected -- helpers take it as an explicit parameter
static bool icSpectralMatrixToJson(IccJson &j, CIccMpeSpectralMatrix *pMtx, int nVectors)
{
  j["inputChannels"]  = (int)pMtx->NumInputChannels();
  j["outputChannels"] = (int)pMtx->NumOutputChannels();
  j["wavelengths"]    = icSpectralRangeToJson(pMtx->GetRange());

  if (pMtx->GetWhite())
    j["whiteData"]  = icFloatArrayToJson(pMtx->GetWhite(), pMtx->GetRange().steps);
  if (pMtx->GetMatrix())
    j["matrixData"] = icFloatArrayToJson(pMtx->GetMatrix(), nVectors * pMtx->GetRange().steps);
  if (pMtx->GetOffset())
    j["offsetData"] = icFloatArrayToJson(pMtx->GetOffset(), pMtx->GetRange().steps);
  return true;
}

static bool icSpectralMatrixFromJson(const IccJson &j, CIccMpeSpectralMatrix *pMtx,
                                      int nVectors, std::string &parseStr)
{
  int nIn = 0, nOut = 0;
  jGetValue(j, "inputChannels",  nIn);
  jGetValue(j, "outputChannels", nOut);
  if (!icJsonValidMatrixChannels(nIn, nOut)) {
    parseStr += "Invalid inputChannels or outputChannels in spectral matrix element\n";
    return false;
  }
  if (nVectors <= 0 || nVectors > kIccJsonMaxMatrixChannels) {
    parseStr += "Invalid vector count in spectral matrix element\n";
    return false;
  }

  icSpectralRange range{};
  if (!icSpectralRangeFromJson(j, range, parseStr))
    return false;

  const int nSteps = (int)range.steps;
  // nVectors is bounded to [1, kIccJsonMaxMatrixChannels] (255) above and
  // range.steps is a 16-bit sample count (<= 65535), so the value count is at
  // most 255*65535 = 16711425 and always fits a signed int. The former 64-bit
  // "> 0x7fffffff" overflow guard was therefore unreachable (flagged by CodeQL
  // cpp/constant-comparison as always false); compute directly.
  int nMatrixValues = nVectors * (int)range.steps;

  if (!pMtx->SetSize((icUInt16Number)nIn, (icUInt16Number)nOut, range)) {
    parseStr += "Unable to SetSize in spectral matrix element\n";
    return false;
  }

  if (!icFloatArrayFromJson(j, "whiteData", pMtx->GetWhite(), nSteps, parseStr))
    return false;
  if (!icFloatArrayFromJson(j, "matrixData", pMtx->GetMatrix(), nMatrixValues, parseStr))
    return false;
  // offsetData optional -- zero-fill if absent
  if (j.contains("offsetData")) {
    if (!icFloatArrayFromJson(j, "offsetData", pMtx->GetOffset(), nSteps, parseStr, false))
      return false;
  }
  else {
    memset(pMtx->GetOffset(), 0, nSteps * sizeof(icFloatNumber));
  }
  return true;
}

bool CIccMpeJsonEmissionMatrix::ToJson(IccJson &j)
{
  return icSpectralMatrixToJson(j, this, numVectors());
}

bool CIccMpeJsonEmissionMatrix::ParseJson(const IccJson &j, std::string &parseStr)
{
  // For EmissionMatrix numVectors() == m_nInputChannels; parse nIn first then pass it
  int nIn = 0, nOut = 0;
  jGetValue(j, "inputChannels", nIn);
  jGetValue(j, "outputChannels", nOut);
  if (!icJsonValidChannels(nIn, nOut) || nOut != 3) {
    parseStr += "Invalid inputChannels or outputChannels in EmissionMatrixElement\n";
    return false;
  }
  return icSpectralMatrixFromJson(j, this, nIn, parseStr);
}

bool CIccMpeJsonInvEmissionMatrix::ToJson(IccJson &j)
{
  return icSpectralMatrixToJson(j, this, numVectors());
}

bool CIccMpeJsonInvEmissionMatrix::ParseJson(const IccJson &j, std::string &parseStr)
{
  // For InvEmissionMatrix numVectors() == m_nOutputChannels; parse nOut first then pass it
  int nIn = 0, nOut = 0;
  jGetValue(j, "inputChannels", nIn);
  jGetValue(j, "outputChannels", nOut);
  if (nIn != 3 || nOut != 3) {
    parseStr += "Invalid inputChannels or outputChannels in InvEmissionMatrixElement\n";
    return false;
  }
  return icSpectralMatrixFromJson(j, this, nOut, parseStr);
}

// ===========================================================================
// CIccMpeJsonEmissionCLUT / CIccMpeJsonReflectanceCLUT
// (m_flags, m_nStorageType, m_Range are protected -- accessed from derived member functions)
// ===========================================================================

// Shared parse helper: fills out-params; caller owns pWhite and pCLUT on success.
static bool icSpectralCLUTParseJson(const IccJson &j, std::string &parseStr,
                                     int &nIn, int &nOut,
                                     icUInt32Number &flags, icUInt16Number &storageType,
                                     icSpectralRange &range,
                                     icFloatNumber *&pWhite, CIccCLUT *&pCLUT)
{
  int iFlags = 0, iStorageType = 0;
  jGetValue(j, "inputChannels",  nIn);
  jGetValue(j, "outputChannels", nOut);
  jGetValue(j, "flags",          iFlags);
  jGetValue(j, "storageType",    iStorageType);
  flags       = (icUInt32Number)iFlags;
  storageType = (icUInt16Number)iStorageType;

  if (!icJsonValidChannels(nIn, nOut)) {
    parseStr += "Invalid inputChannels or outputChannels in spectral CLUT element\n";
    return false;
  }

  if (!icSpectralRangeFromJson(j, range, parseStr))
    return false;

  pWhite = (icFloatNumber*)malloc(range.steps * sizeof(icFloatNumber));
  if (!pWhite) {
    parseStr += "White buffer memory error in spectral CLUT element\n";
    return false;
  }
  if (!icFloatArrayFromJson(j, "whiteData", pWhite, range.steps, parseStr)) {
    free(pWhite); pWhite = nullptr;
    return false;
  }

  if (!j.contains("clut") || !j["clut"].is_object()) {
    parseStr += "Missing clut data in spectral CLUT element\n";
    free(pWhite); pWhite = nullptr;
    return false;
  }

  // CLUT output channels = spectral steps, not the element's final output channels
  pCLUT = icCLUTFromJson(j["clut"], nIn, range.steps, icConvertFloat, parseStr);
  if (!pCLUT) {
    free(pWhite); pWhite = nullptr;
    return false;
  }
  return true;
}

bool CIccMpeJsonEmissionCLUT::ToJson(IccJson &j)
{
  j["inputChannels"]  = (int)m_nInputChannels;
  j["outputChannels"] = (int)m_nOutputChannels;
  j["flags"]          = (int)m_flags;
  j["storageType"]    = (int)m_nStorageType;
  j["wavelengths"]    = icSpectralRangeToJson(m_Range);
  if (m_pWhite)
    j["whiteData"] = icFloatArrayToJson(m_pWhite, m_Range.steps);
  if (m_pCLUT)
    icCLUTToJson(j, m_pCLUT, icConvertFloat, true, "clut");
  return true;
}

bool CIccMpeJsonEmissionCLUT::ParseJson(const IccJson &j, std::string &parseStr)
{
  int nIn = 0, nOut = 0;
  icUInt32Number flags = 0;
  icUInt16Number storageType = 0;
  icSpectralRange range{};
  icFloatNumber *pWhite = nullptr;
  CIccCLUT *pCLUT = nullptr;

  if (!icSpectralCLUTParseJson(j, parseStr, nIn, nOut, flags, storageType, range, pWhite, pCLUT))
    return false;

  SetData(pCLUT, storageType, range, pWhite, (icUInt16Number)nOut);
  m_flags = flags;
  return true;
}

bool CIccMpeJsonReflectanceCLUT::ToJson(IccJson &j)
{
  j["inputChannels"]  = (int)m_nInputChannels;
  j["outputChannels"] = (int)m_nOutputChannels;
  j["flags"]          = (int)m_flags;
  j["storageType"]    = (int)m_nStorageType;
  j["wavelengths"]    = icSpectralRangeToJson(m_Range);
  if (m_pWhite)
    j["whiteData"] = icFloatArrayToJson(m_pWhite, m_Range.steps);
  if (m_pCLUT)
    icCLUTToJson(j, m_pCLUT, icConvertFloat, true, "clut");
  return true;
}

bool CIccMpeJsonReflectanceCLUT::ParseJson(const IccJson &j, std::string &parseStr)
{
  int nIn = 0, nOut = 0;
  icUInt32Number flags = 0;
  icUInt16Number storageType = 0;
  icSpectralRange range{};
  icFloatNumber *pWhite = nullptr;
  CIccCLUT *pCLUT = nullptr;

  if (!icSpectralCLUTParseJson(j, parseStr, nIn, nOut, flags, storageType, range, pWhite, pCLUT))
    return false;

  SetData(pCLUT, storageType, range, pWhite, (icUInt16Number)nOut);
  m_flags = flags;
  return true;
}

// ===========================================================================
// CIccMpeJsonEmissionObserver / CIccMpeJsonReflectanceObserver
// (m_flags and m_Range are protected -- accessed from derived member functions)
// ===========================================================================

bool CIccMpeJsonEmissionObserver::ToJson(IccJson &j)
{
  j["inputChannels"]  = (int)m_nInputChannels;
  j["outputChannels"] = (int)m_nOutputChannels;
  j["flags"]          = (int)m_flags;
  j["wavelengths"]    = icSpectralRangeToJson(m_Range);
  if (m_pWhite)
    j["whiteData"] = icFloatArrayToJson(m_pWhite, m_Range.steps);
  return true;
}

bool CIccMpeJsonEmissionObserver::ParseJson(const IccJson &j, std::string &parseStr)
{
  int nIn = 0, nOut = 0, flags = 0;
  jGetValue(j, "inputChannels",  nIn);
  jGetValue(j, "outputChannels", nOut);
  jGetValue(j, "flags",          flags);
  m_flags = (icUInt16Number)flags;

  if (!icJsonValidChannels(nIn, nOut)) {
    parseStr += "Invalid inputChannels or outputChannels in EmissionObserverElement\n";
    return false;
  }

  icSpectralRange range{};
  if (!icSpectralRangeFromJson(j, range, parseStr))
    return false;

  if (range.steps != (icUInt16Number)nIn) {
    parseStr += "Spectral observer wavelength steps must equal inputChannels\n";
    return false;
  }

  if (!SetSize((icUInt16Number)nIn, (icUInt16Number)nOut, range)) {
    parseStr += "Unable to SetSize in EmissionObserverElement\n";
    return false;
  }

  return icFloatArrayFromJson(j, "whiteData", m_pWhite, range.steps, parseStr);
}

bool CIccMpeJsonReflectanceObserver::ToJson(IccJson &j)
{
  j["inputChannels"]  = (int)m_nInputChannels;
  j["outputChannels"] = (int)m_nOutputChannels;
  j["flags"]          = (int)m_flags;
  j["wavelengths"]    = icSpectralRangeToJson(m_Range);
  if (m_pWhite)
    j["whiteData"] = icFloatArrayToJson(m_pWhite, m_Range.steps);
  return true;
}

bool CIccMpeJsonReflectanceObserver::ParseJson(const IccJson &j, std::string &parseStr)
{
  int nIn = 0, nOut = 0, flags = 0;
  jGetValue(j, "inputChannels",  nIn);
  jGetValue(j, "outputChannels", nOut);
  jGetValue(j, "flags",          flags);
  m_flags = (icUInt16Number)flags;

  if (!icJsonValidChannels(nIn, nOut)) {
    parseStr += "Invalid inputChannels or outputChannels in ReflectanceObserverElement\n";
    return false;
  }

  icSpectralRange range{};
  if (!icSpectralRangeFromJson(j, range, parseStr))
    return false;

  if (range.steps != (icUInt16Number)nIn) {
    parseStr += "Spectral observer wavelength steps must equal inputChannels\n";
    return false;
  }

  if (!SetSize((icUInt16Number)nIn, (icUInt16Number)nOut, range)) {
    parseStr += "Unable to SetSize in ReflectanceObserverElement\n";
    return false;
  }

  return icFloatArrayFromJson(j, "whiteData", m_pWhite, range.steps, parseStr);
}

#ifdef USEICCDEVNAMESPACE
} // namespace iccDEV
#endif
