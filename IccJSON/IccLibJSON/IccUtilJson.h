/** @file
    File:       IccUtilJson.h

    Contains:   Header for Utilities used for ICC/JSON processing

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
#ifndef _ICCUTILJSON_H
#define _ICCUTILJSON_H

#include "IccUtil.h"
#include "IccTag.h"
#include "IccJsonConfig.h"
#include "IccJsonTypes.h"
#include <istream>
#include <string>
#include <vector>

using IccJson = iccJson::json;

// ---------------------------------------------------------------------------
// Hex data helpers (binary blobs stored as hex strings in JSON)
// ---------------------------------------------------------------------------
size_t icJsonGetHexData(void *pBuf, const char *szText, size_t nBufSize);
icUInt32Number icJsonGetHexDataSize(const char *szText);
// True when szText is hex digits in pairs, with whitespace only between pairs.
bool           icJsonValidHexData(const char *szText);
// As above, for a decoded JSON string.  A JSON string can carry U+0000, where
// the char * helpers stop, so a string holding one is not hex (#3120).
bool           icJsonValidHexData(const std::string &str);
std::string    icJsonDumpHexData(const void *pBuf, size_t nBufSize);
// Reads an optional HexNumber field (docs/icc-profile.schema.json): a string of
// hex digits, any number of them, whose value is at most nMax.  An absent field
// reads as 0.  Returns false for anything else.
bool           icJsonGetHexNumber(const IccJson &j, const char *szField, icUInt64Number nMax,
                                  icUInt64Number &nValue);

// ---------------------------------------------------------------------------
// CLUT serialization
// ---------------------------------------------------------------------------
bool      icCLUTDataToJson(IccJson &j, CIccCLUT *pCLUT, icConvertType nType, bool bSaveGridPoints = false);
bool      icCLUTToJson(IccJson &j, CIccCLUT *pCLUT, icConvertType nType,
                       bool bSaveGridPoints = false, const char *szName = "CLUT");
CIccCLUT *icCLUTFromJson(const IccJson &j, int nIn, int nOut,
                         icConvertType nType, std::string &parseStr);

// ---------------------------------------------------------------------------
// Device attribute helpers
// ---------------------------------------------------------------------------
icUInt64Number icJsonGetDeviceAttrValue(const IccJson &j);
IccJson        icJsonGetDeviceAttr(icUInt64Number devAttr);
// The first form returns false when VendorSpecific is not a 64-bit hex number;
// attr then holds the named bits only, which is what the second form returns.
bool           icJsonParseDeviceAttr(const IccJson &j, icUInt64Number &attr);
icUInt64Number icJsonParseDeviceAttr(const IccJson &j);

// ---------------------------------------------------------------------------
// MPE element type name / signature lookup
// ---------------------------------------------------------------------------
const icChar*        icJsonGetElemTypeName(icElemTypeSignature elemTypeSig);
icElemTypeSignature  icJsonGetElemTypeNameSig(const icChar *szElemType);

// ---------------------------------------------------------------------------
// JSON value extraction helpers (ported from IccCommon/IccJsonUtil)
// ---------------------------------------------------------------------------

// Extract a typed numeric value from a JSON node.
// Returns true if the node has a compatible type and value was assigned.
template <typename T>
bool jsonToValue(const IccJson &j, T &value);

template <>
bool jsonToValue<bool>(const IccJson &j, bool &value);

template <>
bool jsonToValue<std::string>(const IccJson &j, std::string &value);

// Extract a string value from a JSON node.
bool jsonToString(const IccJson &j, std::string &value);

// Extract a fixed-size C array from a JSON array node.
// Returns true only when all n elements were found and numeric.
template <typename T>
bool jsonToArray(const IccJson &j, T *vals, int n);

// Extract a variable-length array into a std::vector.
template <typename T>
bool jsonToArray(const IccJson &j, std::vector<T> &vals);

// True when a named field exists inside a JSON object.
bool jsonExistsField(const IccJson &j, const char *field);

// Field-level convenience: combines j.contains(field) with jsonToValue.
// Returns true if the field was present and the value was successfully assigned.
template <typename T>
bool jGetValue(const IccJson &j, const char *field, T &value);

// Field-level convenience for strings.
bool jGetString(const IccJson &j, const char *field, std::string &value);

// Field-level convenience for fixed-size arrays.
template <typename T>
bool jGetArray(const IccJson &j, const char *field, T *vals, int n);

// Upper bound for a multi-process-element channel count. Both counts are
// stored in an icUInt16Number, so this is the width of the destination rather
// than a policy limit.
const int kIccJsonMaxChannels = 0xFFFF;

// True when a parsed inputChannels / outputChannels pair can be stored without
// changing value. The readers pull both counts into an int and then cast to
// u16; the "!nIn || !nOut" test they applied rejected zero and nothing else,
// so "outputChannels": 360200 passed it and the explicit cast -- which UBSan
// does not instrument -- stored 32520 in its place. The element was then built
// at, and re-serialized with, a size the document never asked for (#1901,
// #1902). A negative count wrapped through the same cast just as quietly.
// Callers with a tighter constraint (nIn == nOut, nOut == 3, ...) still apply
// it themselves; this only establishes that the narrowing is lossless.
bool icJsonValidChannels(int nIn, int nOut);

// Deepest nesting of objects and arrays a JSON document may have. nlohmann
// parses and destroys a document of any depth, but copying or comparing a
// parsed value recurses once per level, so a document nested 100,000 deep
// overflowed the stack in the first copy the reader made (#3209). libxml2's
// own cap on XML depth, which the XML reader relies on, is also 256. The
// tracked JSON documents nest at most 13 levels deep, and 32 nested
// calculators, the calculator limit, reach 70.
const int kIccJsonMaxDepth = 256;

// False when the JSON value at the start of the input nests more than
// kIccJsonMaxDepth objects and arrays deep. No tree is built. Text after the
// value is not counted, and input that is not JSON is left to the caller's
// own parse to report. The stream overload leaves the stream where it was.
bool icJsonDepthWithinLimit(std::istream &in);
bool icJsonDepthWithinLimit(const std::string &text);

// ---------------------------------------------------------------------------
// Typed array helpers (parallel to CIccXmlArrayType)
// ---------------------------------------------------------------------------
template <class T, icTagTypeSignature Tsig>
class CIccJsonArrayType
{
public:
  CIccJsonArrayType();
  ~CIccJsonArrayType();

  // Rule of Three: m_pBuf is an owning raw pointer freed in the destructor.
  // Disable copy/assignment to prevent silent double-free (CWE-415, CWE-762).
  // See codeql rule-of-three-violation.ql.
  CIccJsonArrayType(const CIccJsonArrayType &) = delete;
  CIccJsonArrayType &operator=(const CIccJsonArrayType &) = delete;

  static bool DumpArray(IccJson &j, const T *buf, icUInt32Number nBufSize,
                        icConvertType nType);
  static bool ParseArray(T *buf, icUInt32Number nBufSize, const IccJson &j);

  bool ParseArray(const IccJson &j);
  bool SetSize(icUInt32Number nSize);

  T              *GetBuf()  { return m_pBuf; }
  icUInt32Number  GetSize() { return m_nSize; }

protected:
  icUInt32Number  m_nSize;
  T              *m_pBuf;
};

#define icSigJsonFloatArrayType ((icTagTypeSignature)0x66637420)  /* 'flt ' */

typedef CIccJsonArrayType<icUInt8Number,  icSigUInt8ArrayType>   CIccJsonUInt8Array;
typedef CIccJsonArrayType<icUInt16Number, icSigUInt16ArrayType>  CIccJsonUInt16Array;
typedef CIccJsonArrayType<icUInt32Number, icSigUInt32ArrayType>  CIccJsonUInt32Array;
typedef CIccJsonArrayType<icUInt64Number, icSigUInt64ArrayType>  CIccJsonUInt64Array;
typedef CIccJsonArrayType<icFloatNumber,  icSigJsonFloatArrayType> CIccJsonFloatArray;
typedef CIccJsonArrayType<icFloat32Number,icSigFloat32ArrayType> CIccJsonFloat32Array;
typedef CIccJsonArrayType<icFloat64Number,icSigFloat64ArrayType> CIccJsonFloat64Array;

#endif // _ICCUTILJSON_H
