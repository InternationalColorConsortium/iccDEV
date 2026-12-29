/** @file
    File:       IccUtilJson.cpp

    Contains:   Implementation of Utilities used for ICC/JSON processing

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
#include <cctype>
#include "IccUtilJson.h"
#include "IccUtil.h"
#include "IccTagLut.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <iomanip>
#include <limits>
#include <sstream>
#include <type_traits>

// Library-wide flag: off by default (library/service/WASM contexts).
// The iccFromJson CLI sets this to true only for -allow-file-imports.
bool g_IccJsonAllowFileImports = false;

void IccJsonSetAllowFileImports(bool allow)
{
  g_IccJsonAllowFileImports = allow;
}

// Safely narrow size_t to icUInt32Number; returns 0 on truncation
static inline icUInt32Number icJsonSafeU32(size_t n, bool *overflow = nullptr)
{
  if (n > (size_t)UINT32_MAX) {
    if (overflow) *overflow = true;
    return 0;
  }
  if (overflow) *overflow = false;
  return (icUInt32Number)n;
}

// ---------------------------------------------------------------------------
// Hex data helpers (self-contained, no IccXML dependency)
// ---------------------------------------------------------------------------

static int hexVal(char c)
{
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  return -1;
}

size_t icJsonGetHexData(void *pBuf, const char *szText, size_t nBufSize)
{
  unsigned char *pDest = (unsigned char*)pBuf;
  size_t rv = 0;
  while (rv < nBufSize && *szText) {
    int c1 = hexVal(szText[0]);
    if (c1 >= 0 && szText[1]) {
      int c2 = hexVal(szText[1]);
      if (c2 >= 0) {
        *pDest++ = (unsigned char)(c1 * 16 + c2);
        szText += 2;
        rv++;
        continue;
      }
    }
    szText++;
  }
  return rv;
}

bool icJsonValidHexData(const char *szText)
{
  if (!szText)
    return false;

  // icJsonDumpHexData() writes the digits in pairs with nothing between them.
  // Whitespace is accepted between pairs, as the XML twin's writer produces,
  // but a character the decoder cannot read as part of a pair is no longer
  // skipped silently: "0g11" gave the single byte 0x11 (#2610).
  while (*szText) {
    if (isspace((unsigned char)*szText)) {
      szText++;
      continue;
    }
    if (hexVal(szText[0]) < 0 || !szText[1] || hexVal(szText[1]) < 0)
      return false;
    szText += 2;
  }
  return true;
}

bool icJsonValidHexData(const std::string &str)
{
  return str.find('\0') == std::string::npos && icJsonValidHexData(str.c_str());
}

icUInt32Number icJsonGetHexDataSize(const char *szText)
{
  icUInt32Number rv = 0;
  while (*szText) {
    if (hexVal(szText[0]) >= 0 && szText[1] && hexVal(szText[1]) >= 0) {
      szText += 2;
      rv++;
    } else {
      szText++;
    }
  }
  return rv;
}

std::string icJsonDumpHexData(const void *pBuf, size_t nBufSize)
{
  const unsigned char *p = (const unsigned char*)pBuf;
  const size_t bufSize = 3;
  char buf[bufSize];
  std::string result;
  result.reserve(nBufSize * 2);
  for (size_t i = 0; i < nBufSize; i++) {
    snprintf(buf, bufSize, "%02x", p[i]);
    result += buf;
  }
  return result;
}

bool icJsonGetHexNumber(const IccJson &j, const char *szField, icUInt64Number nMax,
                        icUInt64Number &nValue)
{
  nValue = 0;
  if (!jsonExistsField(j, szField))
    return true;

  std::string str;
  if (!jGetString(j, szField, str) || str.empty())
    return false;

  icUInt64Number v = 0;
  for (char c : str) {
    const int digit = hexVal(c);
    if (digit < 0 || v > (nMax >> 4))
      return false;
    v = (v << 4) | (icUInt64Number)digit;
  }
  if (v > nMax)
    return false;

  nValue = v;
  return true;
}

// ---------------------------------------------------------------------------
// CLUT serialization
// ---------------------------------------------------------------------------

bool icCLUTDataToJson(IccJson &j, CIccCLUT *pCLUT, icConvertType nType, bool bSaveGridPoints)
{
  if (!pCLUT)
    return false;

  icUInt8Number i;
  icUInt8Number nInput  = pCLUT->GetInputDim();
  icUInt16Number nOutput = pCLUT->GetOutputChannels();

  if (bSaveGridPoints) {
    IccJson gridPts = IccJson::array();
    for (i = 0; i < nInput; i++)
      gridPts.push_back((int)pCLUT->GridPoint(i));
    // gridPts is dead after this hand-off, so transfer the array rather than
    // deep-copying it and then destroying the original.
    j["gridPoints"] = std::move(gridPts);
  }

  // Resolve variable precision the same way IccXML does
  if (nType == icConvertVariable)
    nType = (pCLUT->GetPrecision() == 1) ? icConvert8Bit : icConvert16Bit;

  // Record precision so the parser knows how to interpret the integers
  if (nType == icConvert8Bit)
    j["precision"] = 1;
  else if (nType == icConvert16Bit)
    j["precision"] = 2;

  IccJson data = IccJson::array();
  icUInt32Number nTotal = pCLUT->NumPoints() * (icUInt32Number)nOutput;
  icFloatNumber *pData  = pCLUT->GetData(0);

  // The sample count is known exactly before the loop. A JSON array is backed by
  // a std::vector, so without this the push_back below reallocates and moves the
  // whole array O(log nTotal) times; large CLUTs make that the visible cost.
  data.get_ref<IccJson::array_t &>().reserve(nTotal);

  for (icUInt32Number k = 0; k < nTotal; k++) {
    switch (nType) {
      case icConvert8Bit:
        data.push_back(icFtoU8(pData[k]));
        break;
      case icConvert16Bit:
        data.push_back(icFtoU16(pData[k]));
        break;
      default:
        data.push_back((double)pData[k]);
        break;
    }
  }
  // data holds every CLUT sample and is dead after this hand-off. Copying it here
  // duplicated the entire sample array and then freed the original.
  j["data"] = std::move(data);
  return true;
}

bool icCLUTToJson(IccJson &j, CIccCLUT *pCLUT, icConvertType nType,
                  bool bSaveGridPoints, const char *szName)
{
  IccJson clut;
  if (!icCLUTDataToJson(clut, pCLUT, nType, bSaveGridPoints))
    return false;
  // Second copy of the same payload on the old path: clut carries the sample array
  // just built above, and is dead once it has been handed to j.
  j[szName] = std::move(clut);
  return true;
}

// ---------------------------------------------------------------------------
// Device attribute value (JSON-specific: reads numeric value from JSON node)
// ---------------------------------------------------------------------------

icUInt64Number icJsonGetDeviceAttrValue(const IccJson &j)
{
  if (j.is_number_unsigned())
    return j.get<icUInt64Number>();
  return 0;
}

IccJson icJsonGetDeviceAttr(icUInt64Number devAttr)
{
  IccJson j;
  j["ReflectiveOrTransparency"] = (devAttr & icTransparency)       ? "transparency"  : "reflective";
  j["GlossyOrMatte"]            = (devAttr & icMatte)              ? "matte"         : "glossy";
  j["MediaPolarity"]            = (devAttr & icMediaNegative)      ? "negative"      : "positive";
  j["MediaColour"]              = (devAttr & icMediaBlackAndWhite) ? "blackAndWhite"  : "colour";
  // ICC.2 Table 19 bits 4-7, named only when set.
  if (devAttr & icNonPaperBased) j["MediaBase"]     = "nonPaper";
  if (devAttr & icTextured)      j["MediaTexture"]  = "textured";
  if (devAttr & icNonIsotropic)  j["MediaIsotropy"] = "nonIsotropic";
  if (devAttr & icSelfLuminous)  j["SelfLuminous"]  = true;
  icUInt64Number knownBits = (icUInt64Number)(icTransparency | icMatte | icMediaNegative | icMediaBlackAndWhite |
                                              icNonPaperBased | icTextured | icNonIsotropic | icSelfLuminous);
  icUInt64Number other = devAttr & ~knownBits;
  if (other) {
    char buf[32];
    snprintf(buf, sizeof(buf), "%016llx", (unsigned long long)other);
    j["VendorSpecific"] = buf;
  }
  return j;
}

bool icJsonParseDeviceAttr(const IccJson &j, icUInt64Number &attr)
{
  attr = 0;
  std::string s;
  jGetString(j, "ReflectiveOrTransparency", s); if (s == "transparency")   attr |= icTransparency;
  s.clear(); jGetString(j, "GlossyOrMatte",  s); if (s == "matte")         attr |= icMatte;
  s.clear(); jGetString(j, "MediaPolarity",  s); if (s == "negative")      attr |= icMediaNegative;
  s.clear(); jGetString(j, "MediaColour",    s); if (s == "blackAndWhite") attr |= icMediaBlackAndWhite;
  s.clear(); jGetString(j, "MediaBase",      s); if (s == "nonPaper")      attr |= icNonPaperBased;
  s.clear(); jGetString(j, "MediaTexture",   s); if (s == "textured")      attr |= icTextured;
  s.clear(); jGetString(j, "MediaIsotropy",  s); if (s == "nonIsotropic")  attr |= icNonIsotropic;
  bool b = false; jGetValue(j, "SelfLuminous", b); if (b)                  attr |= icSelfLuminous;

  // sscanf("%llx") read "-1" as every bit set, and stopped at trailing text (#3064).
  icUInt64Number vendor = 0;
  if (!icJsonGetHexNumber(j, "VendorSpecific", (std::numeric_limits<icUInt64Number>::max)(), vendor))
    return false;
  attr |= vendor;
  return true;
}

icUInt64Number icJsonParseDeviceAttr(const IccJson &j)
{
  icUInt64Number attr = 0;
  icJsonParseDeviceAttr(j, attr);
  return attr;
}

// ---------------------------------------------------------------------------
// MPE element type name / signature lookup
// ---------------------------------------------------------------------------

struct SIccElemTypeName {
  icElemTypeSignature sig;
  const icChar       *name;
};

static const SIccElemTypeName g_IccElemTypeNames[] = {
  { icSigCurveSetElemType,            "CurveSetElement"          },
  { icSigMatrixElemType,              "MatrixElement"            },
  { icSigCLutElemType,                "CLutElement"              },
  { icSigExtCLutElemType,             "ExtCLutElement"           },
  { icSigBAcsElemType,                "BAcsElement"              },
  { icSigEAcsElemType,                "EAcsElement"              },
  { icSigCalculatorElemType,          "CalculatorElement"        },
  { icSigXYZToJabElemType,            "XYZToJabElement"          },
  { icSigJabToXYZElemType,            "JabToXYZElement"          },
  { icSigTintArrayElemType,           "TintArrayElement"         },
  { icSigToneMapElemType,             "ToneMapElement"           },
  { icSigEmissionMatrixElemType,      "EmissionMatrixElement"    },
  { icSigInvEmissionMatrixElemType,   "InvEmissionMatrixElement" },
  { icSigEmissionCLUTElemType,        "EmissionCLutElement"      },
  { icSigReflectanceCLUTElemType,     "ReflectanceCLutElement"   },
  { icSigEmissionObserverElemType,    "EmissionObserverElement"  },
  { icSigReflectanceObserverElemType, "ReflectanceObserverElement" },
  { icSigSparseMatrixElemType,        "SparseMatrixElement"      },
  { icSigUnknownElemType,             "UnknownElement"           },
  { (icElemTypeSignature)0,           NULL                       }
};

const icChar* icJsonGetElemTypeName(icElemTypeSignature sig)
{
  for (int i = 0; g_IccElemTypeNames[i].name; i++) {
    if (g_IccElemTypeNames[i].sig == sig)
      return g_IccElemTypeNames[i].name;
  }
  return "UnknownElement";
}

icElemTypeSignature icJsonGetElemTypeNameSig(const icChar *szName)
{
  if (!szName)
    return icSigUnknownElemType;
  for (int i = 0; g_IccElemTypeNames[i].name; i++) {
    if (!strcmp(g_IccElemTypeNames[i].name, szName))
      return g_IccElemTypeNames[i].sig;
  }
  // Fall back to 4-char signature parsing
  return (icElemTypeSignature)icGetSigVal(szName);
}

// ---------------------------------------------------------------------------
// JSON value extraction helpers
// ---------------------------------------------------------------------------

template <typename T>
bool jsonToValue(const IccJson &j, T &value)
{
  try {
    if (!j.is_number()) {
      return false;
    }

    if constexpr (std::is_integral<T>::value) {
      if (j.is_number_float()) {
        double d = j.get<double>();
        if (!std::isfinite(d)) {
          return false;
        }

        if constexpr (std::is_unsigned<T>::value) {
          if (d < 0.0 || d > (double)std::numeric_limits<T>::max()) {
            return false;
          }
        }
        else {
          if (d < (double)std::numeric_limits<T>::lowest() ||
              d > (double)std::numeric_limits<T>::max()) {
            return false;
          }
        }

        value = static_cast<T>(d);
        return true;
      }

      if (j.is_number_unsigned()) {
        IccJson::number_unsigned_t v = j.get<IccJson::number_unsigned_t>();
        if (v > (IccJson::number_unsigned_t)std::numeric_limits<T>::max()) {
          return false;
        }

        value = static_cast<T>(v);
        return true;
      }

      if (j.is_number_integer()) {
        IccJson::number_integer_t v = j.get<IccJson::number_integer_t>();
        if constexpr (std::is_unsigned<T>::value) {
          if (v < 0 ||
              (IccJson::number_unsigned_t)v > (IccJson::number_unsigned_t)std::numeric_limits<T>::max()) {
            return false;
          }
        }
        else {
          if (v < (IccJson::number_integer_t)std::numeric_limits<T>::lowest() ||
              v > (IccJson::number_integer_t)std::numeric_limits<T>::max()) {
            return false;
          }
        }

        value = static_cast<T>(v);
        return true;
      }
    }
    else if constexpr (std::is_floating_point<T>::value) {
      double d = j.get<double>();
      if (!std::isfinite(d) ||
          d < (double)std::numeric_limits<T>::lowest() ||
          d > (double)std::numeric_limits<T>::max()) {
        return false;
      }

      value = static_cast<T>(d);
      return true;
    }
    else {
      value = j.get<T>();
      return true;
    }
  }
  catch (...) {
  }
  return false;
}

template <>
bool jsonToValue<bool>(const IccJson &j, bool &value)
{
  try {
    if (j.is_boolean())         { value = j.get<bool>(); return true; }
    if (j.is_number_integer()) {
      IccJson::number_integer_t v = j.get<IccJson::number_integer_t>();
      if (v != 0 && v != 1) return false;
      value = v != 0;
      return true;
    }
    if (j.is_number_unsigned()) {
      IccJson::number_unsigned_t v = j.get<IccJson::number_unsigned_t>();
      if (v > 1) return false;
      value = v != 0;
      return true;
    }
    if (j.is_number_float()) {
      double d = j.get<double>();
      if (!std::isfinite(d) || (d != 0.0 && d != 1.0)) {
        return false;
      }
      value = d != 0.0;
      return true;
    }
  }
  catch (...) {
  }
  return false;
}

bool jsonToString(const IccJson &j, std::string &value)
{
  try {
    if (j.is_string()) { value = j.get<std::string>(); return true; }
  }
  catch (...) {
  }
  return false;
}

template <>
bool jsonToValue<std::string>(const IccJson &j, std::string &value)
{
  return jsonToString(j, value);
}

template <typename T>
bool jsonToArray(const IccJson &j, T *vals, int n)
{
  if (!j.is_array()) return false;
  if (n < 0) return false;
  bool overflow = false;
  icUInt32Number nSize = icJsonSafeU32(j.size(), &overflow);
  if (overflow) return false;
  icUInt32Number nExpected = (icUInt32Number)n;
  icUInt32Number nLimit = std::min(nExpected, nSize);
  icUInt32Number nValid = 0;
  for (icUInt32Number i = 0; i < nLimit; i++) {
    if (jsonToValue(j[i], vals[i])) nValid++;
  }
  return nValid == nExpected;
}

template <typename T>
bool jsonToArray(const IccJson &j, std::vector<T> &vals)
{
  if (!j.is_array()) return false;
  bool overflow = false;
  icUInt32Number nSize = icJsonSafeU32(j.size(), &overflow);
  if (overflow) return false;
  vals.resize(nSize);
  icUInt32Number nValid = 0;
  for (icUInt32Number i = 0; i < nSize; i++) {
    if (jsonToValue(j[i], vals[i])) nValid++;
    else vals[i] = T(0);
  }
  return nValid == nSize;
}

bool jsonExistsField(const IccJson &j, const char *field)
{
  return j.is_object() && j.contains(field);
}

// See IccUtilJson.h for the rationale -- bounds a channel-count pair before
// the readers narrow it to icUInt16Number.
bool icJsonValidChannels(int nIn, int nOut)
{
  return nIn > 0 && nOut > 0 &&
         nIn <= kIccJsonMaxChannels &&
         nOut <= kIccJsonMaxChannels;
}

namespace {

// Counts the brackets of the first JSON value, skipping string contents, and
// stops once that value closes or the count passes kIccJsonMaxDepth. This is
// not a JSON parser: on a valid document the count is exactly the nesting
// depth, and on anything else the caller's parse reports the error. A full
// nlohmann pass, through its SAX interface, made iccFromJson about 55% slower
// on a 22 MB document, because the lexer converts every number and copies
// every string; this reads each byte once and keeps nothing.
class CIccJsonDepthScan
{
public:
  // Scans the next n bytes. Returns false once the verdict is known.
  bool Scan(const char *p, size_t n)
  {
    for (size_t i = 0; i < n; i++) {
      const char c = p[i];
      if (m_bInString) {
        if (m_bEscape)
          m_bEscape = false;
        else if (c == '\\')
          m_bEscape = true;
        else if (c == '"')
          m_bInString = false;
      }
      else if (c == '"') {
        m_bInString = true;
      }
      else if (c == '[' || c == '{') {
        if (++m_nDepth > kIccJsonMaxDepth) {
          m_bTooDeep = true;
          return false;
        }
      }
      else if (c == ']' || c == '}') {
        // The first value has closed. Stopping here leaves any text after
        // it, which "stream >> json" ignores, out of the count.
        if (--m_nDepth <= 0)
          return false;
      }
    }
    return true;
  }

  bool TooDeep() const { return m_bTooDeep; }

private:
  int  m_nDepth = 0;
  bool m_bInString = false;
  bool m_bEscape = false;
  bool m_bTooDeep = false;
};

} // namespace

// The stream is left where it was, so the caller's parse reads the same bytes.
bool icJsonDepthWithinLimit(std::istream &in)
{
  const std::streampos start = in.tellg();
  CIccJsonDepthScan scan;
  std::vector<char> buf(65536);
  while (in.read(buf.data(), (std::streamsize)buf.size()) || in.gcount() > 0) {
    if (!scan.Scan(buf.data(), (size_t)in.gcount()))
      break;
  }
  in.clear();
  in.seekg(start);
  return !scan.TooDeep();
}

bool icJsonDepthWithinLimit(const std::string &text)
{
  CIccJsonDepthScan scan;
  scan.Scan(text.data(), text.size());
  return !scan.TooDeep();
}

template <typename T>
bool jGetValue(const IccJson &j, const char *field, T &value)
{
  if (!j.is_object() || !j.contains(field)) return false;
  return jsonToValue(j[field], value);
}

bool jGetString(const IccJson &j, const char *field, std::string &value)
{
  if (!j.is_object() || !j.contains(field)) return false;
  return jsonToString(j[field], value);
}

template <typename T>
bool jGetArray(const IccJson &j, const char *field, T *vals, int n)
{
  if (!j.is_object() || !j.contains(field)) return false;
  return jsonToArray(j[field], vals, n);
}

// Explicit instantiations
// On Linux/macOS icUInt32Number is uint32_t (same as unsigned int), but on
// Windows/MSVC it is unsigned long. Instantiate unsigned int only on MSVC
// to avoid duplicate-symbol errors on other platforms.
template bool jsonToValue<int>(const IccJson&, int&);
template bool jsonToValue<icUInt8Number>(const IccJson&, icUInt8Number&);
template bool jsonToValue<icUInt16Number>(const IccJson&, icUInt16Number&);
template bool jsonToValue<icUInt32Number>(const IccJson&, icUInt32Number&);
template bool jsonToValue<icUInt64Number>(const IccJson&, icUInt64Number&);
template bool jsonToValue<icInt16Number>(const IccJson&, icInt16Number&);
template bool jsonToValue<icFloat32Number>(const IccJson&, icFloat32Number&);
template bool jsonToValue<icFloat64Number>(const IccJson&, icFloat64Number&);
#ifdef _MSC_VER
template bool jsonToValue<unsigned int>(const IccJson&, unsigned int&);
#endif

template bool jsonToArray<double>(const IccJson&, double*, int);
template bool jsonToArray<float>(const IccJson&, float*, int);
template bool jsonToArray<icUInt8Number>(const IccJson&, icUInt8Number*, int);
template bool jsonToArray<icUInt16Number>(const IccJson&, icUInt16Number*, int);
template bool jsonToArray<icUInt32Number>(const IccJson&, icUInt32Number*, int);
template bool jsonToArray<icUInt64Number>(const IccJson&, icUInt64Number*, int);
template bool jsonToArray<double>(const IccJson&, std::vector<double>&);
template bool jsonToArray<float>(const IccJson&, std::vector<float>&);

template bool jGetValue<int>(const IccJson&, const char*, int&);
template bool jGetValue<icUInt8Number>(const IccJson&, const char*, icUInt8Number&);
template bool jGetValue<icUInt16Number>(const IccJson&, const char*, icUInt16Number&);
template bool jGetValue<icUInt32Number>(const IccJson&, const char*, icUInt32Number&);
template bool jGetValue<icUInt64Number>(const IccJson&, const char*, icUInt64Number&);
template bool jGetValue<icInt16Number>(const IccJson&, const char*, icInt16Number&);
template bool jGetValue<icFloat32Number>(const IccJson&, const char*, icFloat32Number&);
template bool jGetValue<icFloat64Number>(const IccJson&, const char*, icFloat64Number&);
template bool jGetValue<bool>(const IccJson&, const char*, bool&);
#ifdef _MSC_VER
template bool jGetValue<unsigned int>(const IccJson&, const char*, unsigned int&);
#endif

template bool jGetArray<double>(const IccJson&, const char*, double*, int);
template bool jGetArray<float>(const IccJson&, const char*, float*, int);
template bool jGetArray<icUInt8Number>(const IccJson&, const char*, icUInt8Number*, int);
template bool jGetArray<icUInt16Number>(const IccJson&, const char*, icUInt16Number*, int);
template bool jGetArray<icUInt32Number>(const IccJson&, const char*, icUInt32Number*, int);
template bool jGetArray<icUInt64Number>(const IccJson&, const char*, icUInt64Number*, int);

// ---------------------------------------------------------------------------
// CIccJsonArrayType template implementations
// ---------------------------------------------------------------------------

template <class T, icTagTypeSignature Tsig>
CIccJsonArrayType<T, Tsig>::CIccJsonArrayType()
  : m_nSize(0), m_pBuf(NULL)
{}

template <class T, icTagTypeSignature Tsig>
CIccJsonArrayType<T, Tsig>::~CIccJsonArrayType()
{
  delete[] m_pBuf;
}

template <class T, icTagTypeSignature Tsig>
bool CIccJsonArrayType<T, Tsig>::SetSize(icUInt32Number nSize)
{
  delete[] m_pBuf;
  m_pBuf = NULL;
  m_nSize = nSize;
  if (nSize) {
    m_pBuf = new T[nSize];
    if (!m_pBuf) { m_nSize = 0; return false; }
  }
  return true;
}

template <class T, icTagTypeSignature Tsig>
bool CIccJsonArrayType<T, Tsig>::DumpArray(IccJson &j, const T *buf,
                                            icUInt32Number nBufSize,
                                            icConvertType /*nType*/)
{
  IccJson arr = IccJson::array();
  for (icUInt32Number i = 0; i < nBufSize; i++)
    arr.push_back(buf[i]);
  j = arr;
  return true;
}

template <class T, icTagTypeSignature Tsig>
bool CIccJsonArrayType<T, Tsig>::ParseArray(T *buf, icUInt32Number nBufSize,
                                             const IccJson &j)
{
  if (!j.is_array()) return false;
  bool overflow = false;
  icUInt32Number n = icJsonSafeU32(j.size(), &overflow);
  if (overflow) return false;
  if (n > nBufSize) n = nBufSize;
  for (icUInt32Number i = 0; i < n; i++) {
    if (!jsonToValue(j[i], buf[i]))
      return false;
  }
  return true;
}

template <class T, icTagTypeSignature Tsig>
bool CIccJsonArrayType<T, Tsig>::ParseArray(const IccJson &j)
{
  if (!j.is_array()) return false;
  bool overflow = false;
  icUInt32Number n = icJsonSafeU32(j.size(), &overflow);
  if (overflow) return false;
  if (!SetSize(n)) return false;
  for (icUInt32Number i = 0; i < n; i++) {
    if (!jsonToValue(j[i], m_pBuf[i]))
      return false;
  }
  return true;
}

// Explicit instantiations for all used types
template class CIccJsonArrayType<icUInt8Number,   icSigUInt8ArrayType>;
template class CIccJsonArrayType<icUInt16Number,  icSigUInt16ArrayType>;
template class CIccJsonArrayType<icUInt32Number,  icSigUInt32ArrayType>;
template class CIccJsonArrayType<icUInt64Number,  icSigUInt64ArrayType>;
template class CIccJsonArrayType<icFloatNumber,   (icTagTypeSignature)0x66637420>;
template class CIccJsonArrayType<icFloat32Number, icSigFloat32ArrayType>;
template class CIccJsonArrayType<icFloat64Number, icSigFloat64ArrayType>;
