/** @file
    File:       IccUtilXml.cpp

    Contains:   Implementation of Utilities used for ICC/XML processing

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
#ifndef _ICCUTILXML_H
#define _ICCUTILXML_H

#include "IccUtil.h"
#include "IccTag.h"
#include "IccXmlConfig.h"
#include "libxml/parser.h"
#include <vector>
#include <string>
#include "libxml/relaxng.h"

// CIccUTF16String, icUtf16ToUtf8, icUtf8ToUtf16 are now declared in IccUtil.h
// and available here via the #include "IccUtil.h" above.

const char *icFixXml(char *szDest, const char *szStr);
const char *icFixXml(std::string &buf, const char *szStr);
// Whether szText[0..nLen) is well-formed UTF-8 that holds only characters XML
// 1.0 can carry.  A writer that gets false cannot put the string in a document
// unchanged by any escape (#3112, #3134).
bool icXmlIsLegalText(const char *szText, size_t nLen);
const char *icFixXmlComment(std::string &buf, const char *szStr);
// szSrc is a NUL-terminated string, converted whole; NULL gives "".
const char *icAnsiToUtf8(std::string &buf, const char *szSrc);
const char *icUtf8ToAnsi(std::string &buf, const char *szSrc);
// szSrc is a fixed-size field that need not be NUL-terminated: at most
// nMaxLen bytes are read.  Use these for the 32-byte name fields; NULL gives "".
const char *icAnsiToUtf8(std::string &buf, const char *szSrc, size_t nMaxLen);
const char *icUtf8ToAnsi(std::string &buf, const char *szSrc, size_t nMaxLen);

bool icCLUTDataToXml(std::string &xml, CIccCLUT *pCLUT, icConvertType nType, std::string blanks,
                     bool bSaveGridPoints=false);
bool icCLUTToXml(std::string &xml, CIccCLUT *pCLUT, icConvertType nType, std::string blanks,
                 bool bSaveGridPoints=false, const char *szExtraAttrs="", const char *szName="CLUT");
icFloatNumber icXmlStrToFloat(const xmlChar *szStr);
icSignature icXmlStrToSig(const char *szStr);
const char *icXmlAttrValue(xmlAttr *attr, const char *szDefault="");
const char *icXmlAttrValue(xmlNode *pNode, const char *szName, const char *szDefault="");

icUInt32Number icXmlGetChildSigVal(xmlNode *pNode);

icUInt32Number icXmlGetHexData(void *pBuf, const char *szText, icUInt32Number nBufSize);

icUInt32Number icXmlGetHexDataSize(const char *szText);

// True when szText is hex digits in pairs, with whitespace only between pairs.
bool icXmlValidHexData(const char *szText);

// Joins the text of an element that holds hex digits. Comments do not end it.
// False when it holds another element or digits that are not in pairs.
bool icXmlGetHexText(const xmlNode *pNode, std::string &hex);

size_t icXmlDumpHexData(std::string &xml, std::string blanks, void *pBuf, size_t nBufSize);

bool icXmlValidateFileCount(size_t value, icUInt32Number &count, std::string &parseStr, const char *filename);

// Maximum byte count for text file buffers: caps num+1 from wrapping size_t
// and prevents downstream ParseTextArrayNum from consuming gigabytes.
// Used at every new(std::nothrow) char[num+1] text-buffer site, and as the
// whole-document bound applied by icXmlReadFileBounded below.
static const size_t icXmlMaxTextFileBytes = 256ULL * 1024 * 1024;

// Reads an XML document into one contiguous buffer and parses that, instead of
// letting libxml2 stream the file. Returns NULL if the file cannot be read, if
// it is larger than icXmlMaxTextFileBytes, or if it does not parse; on success
// the caller owns the document and releases it with xmlFreeDoc. nOptions is
// passed to libxml2 unchanged, so the caller keeps control of the parser flags.
// The implementation comment explains why the buffer rather than the file is
// what gets parsed: it trades libxml2's per-node cap for a whole-document
// bound without resorting to XML_PARSE_HUGE. It is NOT what lets a large CLUT
// round-trip - the writer bounding its own text nodes is (issue #2160).
// Diagnostics are appended to parseStr when one is supplied.
xmlDoc *icXmlReadFileBounded(const char *szFilename, int nOptions, std::string *parseStr = NULL);

// Points a RelaxNG parser and validation context at the same sanitising
// error handler icXmlReadFileBounded uses for the document parse (#2698).
// Either pointer may be NULL.
void icXmlSetSanitizedErrorHandlers(xmlRelaxNGParserCtxt *pParser, xmlRelaxNGValidCtxt *pValid);

// Installs (true) or removes (false) the same handler as the process-wide
// structured error handler, for the libxml2 calls that take no context:
// the document parse, and the XML parse of a RelaxNG schema file inside
// xmlRelaxNGParse(), which reports through the global handler rather than
// the parser context's.  Scoped to the call by the caller (#2698).
void icXmlSetGlobalSanitizedErrorHandler(bool bOn);

#define icXmlStrCmp(x, y) strcmp((const char *)(x), (const char*)(y))

xmlAttr *icXmlFindAttr(xmlNode *pNode, const char *szAttrName);
xmlNode *icXmlFindNode(xmlNode *pNode, const char *szNodeName);

icUInt32Number icXmlNodeCount(xmlNode *pNode, const char *szNodeName);
icUInt32Number icXmlNodeCount2(xmlNode *pNode, const char *szNodeName1, const char *szNodeName2);
icUInt32Number icXmlNodeCount3(xmlNode *pNode, const char *szNodeName1, const char *szNodeName2, const char *szNodeName3);

template <class T, icTagTypeSignature Tsig>
class CIccXmlArrayType
{
public:
  CIccXmlArrayType();
  ~CIccXmlArrayType();

  static bool DumpArray(std::string &xml, std::string blanks, T *buf, icUInt32Number nBufSize,
                        icConvertType nType, icUInt8Number nColumns);
  static bool ParseArray(T *buf, icUInt32Number nBufSize, xmlNode *pNode);

  static icUInt32Number ParseTextCount(const char *szText);
  static icUInt32Number ParseText(T *buf, icUInt32Number nBufSize, const char *szText);
  static icUInt32Number ParseTextCountNum(const char *szText, size_t num, std::string &parseStr);

  bool ParseArray(xmlNode *pNode);
  bool ParseTextArray(const char *szText);
  bool ParseTextArray(xmlNode *pNode);
  bool ParseTextArrayNum(const char *szText, size_t num, std::string &parseStr);

  bool SetSize(icUInt32Number nSize);

  T *GetBuf() { return m_pBuf; }
  icUInt32Number GetSize() { return m_nSize; }

protected:
  icUInt32Number m_nSize;
  T *m_pBuf;
};

typedef CIccXmlArrayType<icUInt8Number, icSigUInt8ArrayType> CIccUInt8Array;
typedef CIccXmlArrayType<icUInt16Number, icSigUInt16ArrayType> CIccUInt16Array;
typedef CIccXmlArrayType<icUInt32Number, icSigUInt32ArrayType> CIccUInt32Array;
typedef CIccXmlArrayType<icUInt64Number, icSigUInt64ArrayType> CIccUInt64Array;
typedef CIccXmlArrayType<icFloatNumber, icSigFloatArrayType> CIccFloatArray;
// Keep the float-array XML grammar (text or <f> elements) while retaining
// double precision for fixed-point values with 16 fractional bits.
typedef CIccXmlArrayType<icFloat64Number, icSigFloatArrayType> CIccFloat64FArray;
typedef CIccXmlArrayType<icFloat32Number, icSigFloat32ArrayType> CIccFloat32Array;
typedef CIccXmlArrayType<icFloat64Number, icSigFloat64ArrayType> CIccFloat64Array;

const icChar* icGetTagSigTypeName(icTagTypeSignature tagTypeSig);
icTagTypeSignature icGetTypeNameTagSig(const icChar *szTagType);
const icChar* icGetTagSigName(icTagSignature tagSig);
icTagSignature icGetTagNameSig(const icChar *szTagName);
// icGetRenderingIntentValue, icGetDateTimeValue, icGetNamedStandardObserverValue,
// and icGetIlluminantValue are now in IccUtil.h
icMeasurementGeometry icGeNamedtMeasurementGeometryValue(const icChar *str);
bool icXmlParseMeasurementFlare(const icChar *str, icMeasurementFlare &flare);
icMeasurementFlare icGetNamedMeasurementFlareValue(const icChar *str);
const icChar* icGetStandardObserverName(icStandardObserver str);
icUInt64Number icGetDeviceAttrValue(xmlNode *pNode);
bool icGetDeviceAttrValue(xmlNode *pNode, icUInt64Number &out);
icColorantEncoding icGetColorantValue(const icChar* str);
// icGetMeasurementValue moved to IccProfLib/IccUtil.h
const std::string icGetDeviceAttrName(icUInt64Number devAttr);
const std::string icGetHeaderFlagsName(icUInt32Number flags, bool bUsesMCS=false);
const std::string icGetPadSpace(double value);

// Safe unsigned-integer parsers for XML attribute values.
// Return false (leaving `out` unchanged) when:
//   - the string is NULL or empty,
//   - it has a leading '-' (explicitly rejected; strtoul would wrap),
//   - it contains non-digit characters or trailing whitespace,
//   - the value exceeds max_value, or
//   - strtoul/strtoull sets errno == ERANGE.
// These are stricter than atoi: they do not silently narrow, do not
// accept trailing garbage, and do not wrap negative inputs.
//
//   icUInt16Number nRows = 0;
//   if (!icXmlParseU16(icXmlAttrValue(node, "Rows"), nRows))
//     return false;
//
bool icXmlParseU8(const char *s, icUInt8Number &out,
                  icUInt8Number max_value = 0xFFu);
bool icXmlParseU16(const char *s, icUInt16Number &out,
                   icUInt16Number max_value = 0xFFFFu);
bool icXmlParseU32(const char *s, icUInt32Number &out,
                   icUInt32Number max_value = 0xFFFFFFFFu);

// The hexadecimal counterpart of icXmlParseU32, for the attributes the writers
// emit with "%08x" (profile flags VendorFlags, namedColor2 VendorFlag, a
// profile-level tag's reserved).  sscanf("%x") read the leading hex digits and
// ignored the rest, so "0g1" loaded as 0 and "7x" as 7 (#2836).  Same rules as
// icXmlParseU32: false for NULL, empty, a sign, trailing characters or a value
// above 0xFFFFFFFF.  An optional 0x prefix is still accepted, as sscanf did.
bool icXmlParseHex32(const char *s, icUInt32Number &out);

// Safe floating-point parser for XML attribute values and element text, the
// replacement for atof() (#2548).  Returns false (leaving `out` unchanged) when:
//   - the string is NULL, empty or only whitespace,
//   - strtod converts nothing, or anything but whitespace follows the number,
//   - the value is a NaN or an infinity, or lies beyond icFloatNumber's range.
// Surrounding whitespace is accepted, so pretty-printed element text such as
// "\n  5000\n" parses; atof() read "50abc" as 50 and "not-a-number" as 0.
bool icXmlParseFloat(const char *s, icFloatNumber &out);

// The same test at double precision, for values a float cannot hold exactly.
// A s15Fixed16Number above 256 in magnitude needs more than 24 bits (#3179).
bool icXmlParseFloat64(const char *s, icFloat64Number &out);

// Writes num / 65536 into buf with the fewest significant digits, from 9 up,
// that read back to the same raw word. Nine digits is the float format these
// values were always written with; a value a float holds exactly prints as
// before, and only one that needs the lower bits gains digits (#3179).
// A null buf or a zero bufSize writes nothing and returns "".
const char *icXmlS15Fixed16Str(char *buf, size_t bufSize, icS15Fixed16Number num);

// The same for a u16Fixed16Number, which a float holds exactly only below 256.
const char *icXmlU16Fixed16Str(char *buf, size_t bufSize, icU16Fixed16Number num);


#endif //_ICCUTILXML_H
