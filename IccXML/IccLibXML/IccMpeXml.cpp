/** @file
    File:       IccMpeXml.cpp

    Contains:   Implementation of MultiProcessElementType Element XML
                conversion functionality

    Version:    V1

    Copyright:  (c) see ICC Software License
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
#include "IccTagXml.h"
#include "IccMpeXml.h"
#include "IccUtilXml.h"
#include "IccIoXml.h"
#include "IccXmlConfig.h"
#include "IccCAM.h"

#include <algorithm>
#include <new>     /* std::nothrow */
#include <cstring> /* C strings strcpy, memcpy ... */
#include <cmath>
#include <limits>
#include "IccFileUtil.h"

#ifdef WIN32
#include <windows.h>
#ifdef GetClassName
#undef GetClassName
#endif
#endif

#ifdef USEICCDEVNAMESPACE
namespace iccDEV {
#endif

CIccMpeXml::~CIccMpeXml(void)
{
}

// Match the defensive cap used by CIccMpeMatrix::Read before narrowing
// user-controlled matrix-family XML channel counts.
static const icUInt16Number kIccXmlMaxMatrixChannels = 255;
// Every MPE element stores its channel counts in an icUInt16Number, so this is
// the type bound rather than a policy limit: a document asking for more than
// this cannot be represented, whatever the element. Element families that are
// bounded more tightly than their storage -- the matrix family above -- pass
// their own cap instead.
static const icUInt16Number kIccXmlMaxChannels = 0xFFFF;
static const int kIccXmlMaxSpectralSteps = 65535;

static void icXmlReportCurveSampleSizeFailure(std::string &parseStr,
                                              const char *curveName,
                                              icUInt32Number count,
                                              const char *filename)
{
  parseStr += "Unable to store ";
  parseStr += std::to_string(count);
  parseStr += " samples from '";
  parseStr += filename;
  parseStr += "' in ";
  parseStr += curveName;
  parseStr += ".\n";
}

static int icXmlBoundedSpectralSteps(const icSpectralRange &range)
{
  return std::min<int>((int)range.steps, kIccXmlMaxSpectralSteps);
}

// Parses the InputChannels / OutputChannels attribute pair shared by the MPE
// element readers. Serves every element family, not just the matrix one it was
// introduced for, so it takes the cap as a parameter -- see kIccXmlMaxChannels.
//
// The range check is the point. atoi() returns int and the counts are u16, so
// before this a document declaring OutputChannels="360200" was narrowed on
// assignment to 32520 and that value -- one the document never asked for --
// was stored in the element and written back out on save (#1898/#1899/#1900/
// #1903). atoi() is equally blind to a negative count and to trailing garbage.
// icXmlParseU16 refuses all three rather than substituting a different number.
static bool icXmlParseChannels(xmlNode *pNode, icUInt16Number &nInputChannels,
                               icUInt16Number &nOutputChannels,
                               const char *elementName, std::string &parseStr,
                               icUInt16Number maxChannels = kIccXmlMaxChannels)
{
  if (!icXmlParseU16(icXmlAttrValue(pNode, "InputChannels"), nInputChannels,
                     maxChannels) ||
      !icXmlParseU16(icXmlAttrValue(pNode, "OutputChannels"), nOutputChannels,
                     maxChannels) ||
      !nInputChannels || !nOutputChannels) {
    parseStr += std::string("Invalid InputChannels or OutputChannels In ") + elementName + "\n";
    return false;
  }

  return true;
}

static bool icXmlParseSpectralRange(xmlNode *pNode, icSpectralRange &range,
                                    std::string &parseStr)
{
  icFloatNumber dStart = 0, dEnd = 0;
  icUInt16Number nSteps = 0;

  if (!icXmlParseFloat(icXmlAttrValue(pNode, "start"), dStart) ||
      !icXmlParseFloat(icXmlAttrValue(pNode, "end"), dEnd) || dStart >= dEnd ||
      !icXmlParseU16(icXmlAttrValue(pNode, "steps"), nSteps) || nSteps < 2) {
    parseStr += "Invalid Spectral Range\n";
    return false;
  }

  range.start = icFtoF16(dStart);
  range.end = icFtoF16(dEnd);
  if (range.start >= range.end) {
    parseStr += "Invalid Spectral Range after float16 encoding\n";
    return false;
  }
  range.steps = nSteps;
  return true;
}

bool CIccMpeXmlUnknown::ToXml(std::string &xml, std::string blanks/* = ""*/)
{
  //icUInt8Number *m_ptr = m_pData;

  const size_t bufSize = 256;
  const size_t smallBufSize = 20;
  char line[bufSize*2];
  char buf[smallBufSize];
  std::string fix;
  
  snprintf(line, bufSize*2, "<UnknownElement Type=\"%s\" InputChannels=\"%d\" OutputChannels=\"%d\"",
           icFixXml(fix, icGetSigStr(buf, smallBufSize, GetType())), NumInputChannels(), NumOutputChannels());
  xml += blanks + line;

  if (m_nReserved) {
    // The attribute is formatted into line, so line is what must be appended.
    // Appending buf instead dropped the Reserved value and injected the type
    // signature buf still held from the icGetSigStr call above into the middle
    // of the attribute list, leaving the start tag unterminated and the whole
    // document unparseable. Sized against bufSize while line is bufSize*2, so
    // the write cannot reach the end of the buffer.
    snprintf(line, bufSize, " Reserved=\"%u\"", (unsigned int) m_nReserved);
    xml += line;
  }
  xml += ">\n";

  icXmlDumpHexData(xml, blanks + "  ", m_pData, m_nSize);

  xml += blanks + "</UnknownElement>\n";
  return true;
}


bool CIccMpeXmlUnknown::ParseXml(xmlNode *pNode, std::string &parseStr)
{
  SetType((icElemTypeSignature)icXmlStrToSig(icXmlAttrValue(pNode, "Type")));

  // Demonstration use of the range-checked parsers: InputChannels /
  // OutputChannels are u16 in SetChannels. atoi + silent narrowing
  // previously accepted "65537" as 1 or "-1" as 65535; icXmlParseU16
  // refuses both.
  icUInt16Number nIn = 0, nOut = 0;
  if (!icXmlParseU16(icXmlAttrValue(pNode, "InputChannels"), nIn)) {
    parseStr += "Invalid InputChannels attribute on Unknown MPE element\n";
    return false;
  }
  if (!icXmlParseU16(icXmlAttrValue(pNode, "OutputChannels"), nOut)) {
    parseStr += "Invalid OutputChannels attribute on Unknown MPE element\n";
    return false;
  }
  SetChannels(nIn, nOut);

  // Reserved is read back so the value the writer now emits survives a
  // round-trip. Until the writer was corrected above it never reached the
  // document, so nothing here had anything to parse and the omission was
  // invisible; the sibling element readers (CIccMpeXmlCLUT, the tint array,
  // the sampled/formula curve segments) have always restored it. The default
  // keeps a document without the attribute -- every one written before this
  // change -- reading as zero rather than failing. Parsed with the same
  // range-checked helper used for the channel counts just above rather than
  // the legacy atoi still used by those siblings, so a value that cannot fit
  // icUInt32Number is refused instead of silently wrapping.
  icUInt32Number nReserved = 0;
  if (!icXmlParseU32(icXmlAttrValue(pNode, "Reserved", "0"), nReserved)) {
    parseStr += "Invalid Reserved attribute on Unknown MPE element\n";
    return false;
  }
  m_nReserved = nReserved;

  if (pNode->children && pNode->children->type == XML_TEXT_NODE && pNode->children->content) {
    if (!icXmlValidHexData((const char *)pNode->children->content)) {
      parseStr += "Malformed hex in Unknown MPE element data\n";
      return false;
    }
    icUInt32Number nSize = icXmlGetHexDataSize((const char *)pNode->children->content);

    if (!SetDataSize(nSize, false)) 
      return false;

    icXmlGetHexData(m_pData, (const char *)pNode->children->content, nSize);
  }
  else {
    SetDataSize(0);
  }
  return true;
}


class CIccFormulaCurveSegmentXml : public CIccFormulaCurveSegment
{
public:
  CIccFormulaCurveSegmentXml(icFloatNumber start, icFloatNumber end) : CIccFormulaCurveSegment(start, end) {}
  CIccFormulaCurveSegmentXml( const CIccFormulaCurveSegment &parent ) : CIccFormulaCurveSegment(parent) {}
  CIccFormulaCurveSegmentXml( const CIccFormulaCurveSegment *parent ) : CIccFormulaCurveSegment(*parent) {}

  bool ToXml(std::string &xml, std::string blanks/* = ""*/);
  bool ParseXml(xmlNode *pNode, std::string &parseStr);
};

static char* icSegPos(char *buf, size_t bufSize, icFloatNumber pos)
{
  if (pos==icMinFloat32Number)
    strncpy(buf, "-infinity", bufSize);
  else if (pos==icMaxFloat32Number)
    strncpy(buf, "+infinity", bufSize);
  else
    // Significant digits, not decimal places, for the same reason as
    // icXmlFloatFmt: "%.8f" quantized a breakpoint to eight places, which moved
    // the HLG 1/12 value 0.0833333358 to 0.08333334 and read back one float32
    // ULP away.  Nine significant digits is max_digits10 for float, so every
    // breakpoint now survives the round trip exactly.  Worst case is
    // "-3.40282347e+38", fifteen characters, well inside the caller's buffer.
    snprintf(buf, bufSize, "%.9g", pos);

  return buf;
}

// Returns false when a breakpoint is neither an infinity spelling nor a number;
// atof() took "0.5abc" as 0.5 and "x" as 0 (#2548).
bool icGetSegPos(const char *str, icFloatNumber &pos)
{
  if (!strncmp(str, "-inf", 4)) {
    pos = icMinFloat32Number;
    return true;
  }
  if (!strncmp(str, "+inf", 4)) {
    pos = icMaxFloat32Number;
    return true;
  }

  return icXmlParseFloat(str, pos);
}


bool CIccFormulaCurveSegmentXml::ToXml(std::string &xml, std::string blanks)
{
  const size_t bufSize = 256;
  const size_t smallBufSize = 20;
  char buf[smallBufSize];
  char line[bufSize];

  snprintf(line, bufSize, "<FormulaSegment Start=\"%s\"", icSegPos(buf, smallBufSize, m_startPoint));
  xml += blanks + line;

  snprintf(line, bufSize, " End=\"%s\"", icSegPos(buf, smallBufSize, m_endPoint));
  xml += line;
    
  snprintf(line, bufSize, " FunctionType=\"%d\"", m_nFunctionType);
  xml += line;

  if (m_nReserved) {
    // m_nReserved is an icUInt32Number that Read32() fills from the element
    // header, so every value up to 0xFFFFFFFF is representable on disk.  The
    // (unsigned int) cast below was already there and says what was intended,
    // but "%d" reinterprets the argument as signed, so anything with bit 31
    // set was written out negative -- 0x80000002 became "-2147483646" (#1931).
    // The reader then wrapped that back through atoi(), so the value survived
    // only because the two defects cancelled; "%u" is what makes the attribute
    // correct on its own.  CIccMpeXmlCLUT::ToXml below already prints its
    // Reserved this way, so this brings the segment writer in line with it.
    snprintf(line, bufSize, " Reserved=\"%u\"", (unsigned int) m_nReserved);
    xml += line;
  }
  if (m_nReserved2) {
    // m_nReserved2 is an icUInt16Number, which promotes to a non-negative int,
    // so "%d" cannot misprint it and is left alone.
    snprintf(line, bufSize, " Reserved2=\"%d\"", m_nReserved2);
    xml += line;
  }
  xml += ">\n";

  CIccFloatArray::DumpArray(xml, blanks+"  ", m_params, m_nParameters, icConvertFloat, 8);

  xml += blanks + "</FormulaSegment>\n";

  return true;
}


bool CIccFormulaCurveSegmentXml::ParseXml(xmlNode *pNode, std::string &parseStr)
{
  xmlAttr *funcType = icXmlFindAttr(pNode, "FunctionType");

  if (!funcType) {
    parseStr += "Bad FunctionType in Formula Segment\n";
    return false;
  }

  // atoi() returns a signed int, and these three members are unsigned, so a
  // negative or oversized attribute used to change value on the way in rather
  // than be refused: Reserved2="-1" became 65535 and FunctionType="65536"
  // became 0, which the switch below then accepted as the perfectly valid
  // "Y = a*X^g" type (#1931).  icXmlParseU16/U32 (IccUtilXml.h, added by
  // #1925) refuse the sign, trailing garbage and the overflow instead, so a
  // value that cannot be represented stops the parse rather than silently
  // becoming a different one.  The defaults stay "0" so documents that omit
  // the attribute keep loading exactly as before.
  if (!icXmlParseU32(icXmlAttrValue(pNode, "Reserved", "0"), m_nReserved)) {
    parseStr += "Invalid Reserved in Formula Segment\n";
    return false;
  }
  if (!icXmlParseU16(icXmlAttrValue(pNode, "Reserved2", "0"), m_nReserved2)) {
    parseStr += "Invalid Reserved2 in Formula Segment\n";
    return false;
  }
  if (!icXmlParseU16(icXmlAttrValue(funcType), m_nFunctionType)) {
    parseStr += "Invalid FunctionType in Formula Segment\n";
    return false;
  }

  // The switch still decides which function types are supported; the parse
  // above only guarantees the value reaching it is the one the document said.
  switch(m_nFunctionType) {
    case 0x0000:
      m_nParameters = 4;
      break;

    case 0x0001:
    case 0x0002:
    case 0x0003:
    case 0x0004:
      m_nParameters = 5;
      break;

    case 0x0005:
    case 0x0007:
      m_nParameters = 6;
      break;

    case 0x0006:
      m_nParameters = 7;
      break;

    default:
      parseStr += "Unsupported FunctionType value in Formula Segment\n";
      return false;
  }

  CIccFloatArray args;

  // The array reader refuses a missing, malformed, non-finite or out-of-range
  // value (#2884), so a parameter that reaches the checks below is finite;
  // this refusal used to give no diagnostic at all.
  if (!args.ParseArray(pNode->children)) {
    parseStr += "Missing, non-finite or malformed parameter in FormulaSegment\n";
    return false;
  }

  // The binary encoding has no parameter count: the function type fixes it
  // (ICC.2-2023 Table 111).  Extra values used to be dropped silently, so the
  // profile written was not the document read (#2547).
  if (args.GetSize()!=m_nParameters) {
    parseStr += "FormulaSegment parameter count does not match its FunctionType\n";
    return false;
  }

  free(m_params);

  if (m_nParameters) {
    m_params = (icFloatNumber*)malloc(m_nParameters * sizeof(icFloatNumber));
    if (!m_params)
      return false;

    memcpy(m_params, args.GetBuf(), m_nParameters * sizeof(icFloatNumber));
  }
  else
    m_params = NULL;

  return true;
}


class CIccSampledCurveSegmentXml : public CIccSampledCurveSegment
{
public:
  CIccSampledCurveSegmentXml(icFloatNumber start, icFloatNumber end) : CIccSampledCurveSegment(start, end) {}
  CIccSampledCurveSegmentXml( const CIccSampledCurveSegment &parent ) : CIccSampledCurveSegment(parent) {}
  CIccSampledCurveSegmentXml( const CIccSampledCurveSegment *parent ) : CIccSampledCurveSegment(*parent) {}

  bool ToXml(std::string &xml, std::string blanks/* = ""*/);
  bool ParseXml(xmlNode *pNode, std::string &parseStr);
};

bool CIccSampledCurveSegmentXml::ToXml(std::string &xml, std::string blanks)
{
  const size_t bufSize = 256;
  const size_t smallBufSize = 20;
  char buf[smallBufSize];
  char line[bufSize];

  snprintf(line, bufSize, "<SampledSegment Start=\"%s\"", icSegPos(buf, smallBufSize, m_startPoint));
  xml += blanks + line;

  snprintf(line, bufSize, " End=\"%s\">\n",icSegPos(buf, smallBufSize, m_endPoint));
  xml += line;

  CIccFloatArray::DumpArray(xml, blanks+"  ", m_pSamples, m_nCount, icConvertFloat, 8);

  xml += blanks + "</SampledSegment>\n";

  return true;
}


bool CIccSampledCurveSegmentXml::ParseXml(xmlNode *pNode, std::string &parseStr)
{
  const char *filename = icXmlAttrValue(pNode, "Filename");

  // file exists
  if (filename[0]) {
    CIccIO *file = IccXmlSafeOpenFileIO(filename, "rb");
    if (!file){
      parseStr += "Error! - File '";
      parseStr += filename;
      parseStr +="' not found.\n";
      delete file;
      return false;
    }

    const char *format = icXmlAttrValue(pNode, "Format");

    // format is text
    if (!strcmp(format, "text")) {
      icUInt32Number num;
      if (!icXmlValidateFileCount(file->GetLength(), num, parseStr, filename)) {
        delete file;
        return false;
      }
      // Shared ceiling: prevents num+1 from wrapping size_t and caps
      // downstream ParseTextArrayNum memory use. See IccUtilXml.h.
      if (num > icXmlMaxTextFileBytes) {
        parseStr += "'";
        parseStr += filename;
        parseStr += "' exceeds 256 MB limit.\n";
        delete file;
        return false;
      }
      // +1 and explicit NUL: ParseTextArrayNum eventually calls
      // ParseText which scans until '\0'. Without a terminator
      // it reads past the allocation into adjacent heap.
      char *buf = new(std::nothrow) char[num + 1];

      if (!buf) {
        parseStr += "Out of memory allocating ";
        parseStr += std::to_string(num + 1);
        parseStr += " bytes for text buffer from '";
        parseStr += filename;
        parseStr += "'.\n";
        delete file;
        return false;
      }

      if (file->Read8(buf, num) != num) {
        parseStr += "Read error: could not read ";
        parseStr += std::to_string(num);
        parseStr += " bytes from '";
        parseStr += filename;
        parseStr += "'.\n";
        delete[] buf;
        delete file;
        return false;
      }
      buf[num] = '\0';  // NUL-terminate for ParseText downstream

      CIccFloatArray data;

      //if (!data.ParseTextArray(buf)) {
      if (!data.ParseTextArrayNum(buf, num, parseStr)){
        parseStr += "File '";
        parseStr += filename;
        parseStr += "' is not a valid text file.\n";
        SetSize(0);
        delete[] buf;
        delete file;
        return false;
      }

      else {
        if (!SetSize(data.GetSize())) {
          icXmlReportCurveSampleSizeFailure(parseStr, "Sampled Curve Segment",
                                            data.GetSize(), filename);
          delete[] buf;
          delete file;
          return false;
        }
        icFloatNumber *src = data.GetBuf();
        icFloatNumber *dst = m_pSamples;          

        icUInt32Number i;
        for (i=0; i<data.GetSize(); i++) {
          *dst = *src; 
          dst++;
          src++;
        }
      }  

      delete[] buf;
      delete file;
      return true;

    }
    // format is binary
    else if (!strcmp(format, "binary")) {
      const char *order = icXmlAttrValue(pNode, "Endian");
      bool little_endian = !strcmp(order, "little");

      icUInt16Number storageType = icValueTypeFloat32;
      xmlAttr *attr = icXmlFindAttr(pNode, "StorageType");
      if (attr) {
        // The explicit (icUInt16Number) cast here hid the same narrowing the
        // Formula Segment above suffered from: it silenced UBSan without
        // making the value correct, so StorageType="65536" arrived as 0 and
        // selected icValueTypeUInt8 in the chain below rather than being
        // refused (#1931).  Parse strictly and reject instead -- the storage
        // type picks which reader interprets the binary file that follows, so
        // a substituted value reads the samples at the wrong width.
        // `file` is owned here -- every other failure exit in this branch
        // releases it before returning, so this one must too.
        if (!icXmlParseU16(icXmlAttrValue(attr), storageType)) {
          parseStr += "Invalid StorageType in Sampled Curve Segment\n";
          delete file;
          return false;
        }
      }

      if (storageType == icValueTypeUInt8){
        icUInt32Number num;
        icUInt8Number value;

        if (!icXmlValidateFileCount(file->GetLength(), num, parseStr, filename)) {
          delete file;
          return false;
        }

        if (!SetSize(num)) {
          icXmlReportCurveSampleSizeFailure(parseStr, "Sampled Curve Segment",
                                            num, filename);
          delete file;
          return false;
        }
        icFloatNumber *dst =  m_pSamples;
        icUInt32Number i;
        for (i=0; i<num; i++) {
          if (!file->Read8(&value)) { 
            perror("Read-File Error");
            parseStr += "'";
            parseStr += filename;
            parseStr += "' may not be a valid binary file.\n";
            delete file;
            return false;
          } 
          *dst++ = (icFloatNumber)value / 255.0f;
        }         
        delete file;
        return true;
      }        
      else if (storageType == icValueTypeUInt16){
        icUInt32Number num;
        icUInt16Number value;
        icUInt8Number *m_ptr = (icUInt8Number*)&value;

        if (!icXmlValidateFileCount(file->GetLength() / sizeof(icUInt16Number), num, parseStr, filename)) {
          delete file;
          return false;
        }

        if (!SetSize(num)) {
          icXmlReportCurveSampleSizeFailure(parseStr, "Sampled Curve Segment",
                                            num, filename);
          delete file;
          return false;
        }
        icFloatNumber *dst = m_pSamples;
        icUInt32Number i;
        for (i=0; i<num; i++) {
          if (!file->Read16(&value)) {  //assumes data is big endian
            perror("Read-File Error");
            parseStr += "'";
            parseStr += filename;
            parseStr += "' may not be a valid binary file.\n";
            delete file;              
            return false;
          }
#ifdef ICC_BYTE_ORDER_LITTLE_ENDIAN
          if (little_endian) {
#else
          if (!little_endian) {
#endif
            icUInt8Number t = m_ptr[0];
            m_ptr[0] = m_ptr[1];
            m_ptr[1] = t;
          }
          *dst++ = (icFloatNumber)value / 65535.0f;
        }
        delete file;
        return true;
      }
      else if (storageType == icValueTypeFloat16){
        icUInt32Number num;
        icFloat16Number value;
        icUInt8Number *m_ptr = (icUInt8Number*)&value;

        if (!icXmlValidateFileCount(file->GetLength() / sizeof(icFloat16Number), num, parseStr, filename)) {
          delete file;
          return false;
        }

        if (!SetSize(num)) {
          icXmlReportCurveSampleSizeFailure(parseStr, "Sampled Curve Segment",
                                            num, filename);
          delete file;
          return false;
        }
        icFloatNumber *dst = m_pSamples;
        icUInt32Number i;
        for (i=0; i<num; i++) {
          if (!file->Read16(&value)) { //assumes data is big endian
            perror("Read-File Error");
            parseStr += "'";
            parseStr += filename;
            parseStr += "' may not be a valid binary file.\n";
            delete file;              
            return false;
          }
#ifdef ICC_BYTE_ORDER_LITTLE_ENDIAN
          if (little_endian) {
#else
          if (!little_endian) {
#endif
            icUInt8Number t = m_ptr[0];
            m_ptr[0] = m_ptr[1];
            m_ptr[1] = t;
          }
          *dst++ = icF16toF(value);
        }
        delete file;
        return true;
      }
      else if (storageType == icValueTypeFloat32) {
        icUInt32Number num;
        icFloat32Number value;
        icUInt8Number *m_ptr = (icUInt8Number*)&value;

        if (!icXmlValidateFileCount(file->GetLength() / sizeof(icFloat32Number), num, parseStr, filename)) {
          delete file;
          return false;
        }

        if (!SetSize(num)) {
          icXmlReportCurveSampleSizeFailure(parseStr, "Sampled Curve Segment",
                                            num, filename);
          delete file;
          return false;
        }
        icFloatNumber *dst = m_pSamples;

        icUInt32Number i;
        for (i=0; i<num; i++) {
          if (!file->ReadFloat32Float(&value)) {  //assumes data is big endian
            perror("Read-File Error");
            parseStr += "'";
            parseStr += filename;
            parseStr += "' may not be a valid binary file.\n";
            delete file;
            return false;
          }
#ifdef ICC_BYTE_ORDER_LITTLE_ENDIAN
          if (little_endian) {
#else
          if (!little_endian) {
#endif
            icUInt8Number tmp;
            tmp = m_ptr[0]; m_ptr[0] = m_ptr[3]; m_ptr[3] = tmp;
            tmp = m_ptr[1]; m_ptr[1] = m_ptr[2]; m_ptr[2] = tmp;
          }
          *dst++ = value;
        }        
        delete file;
        return true;
      }
      else { //not 8bit/16bit/float        
        delete file;
        return false;
      } 
    }
  }
  else {
    CIccFloatArray samples;

    if (!samples.ParseArray(pNode->children)) {
      return false;
    }

    if (!SetSize(samples.GetSize())) {
      return false;
    }

    memcpy(m_pSamples, samples.GetBuf(), samples.GetSize() * sizeof(icFloatNumber));
  }

  return true;
}


class CIccSampledCalculatorCurveXml : public CIccSampledCalculatorCurve
{
public:
  CIccSampledCalculatorCurveXml(icFloatNumber first=0, icFloatNumber last=0) : CIccSampledCalculatorCurve(first, last) {}
  CIccSampledCalculatorCurveXml( const CIccSampledCalculatorCurve &parent ) : CIccSampledCalculatorCurve(parent) {}
  CIccSampledCalculatorCurveXml( const CIccSampledCalculatorCurve *parent ) : CIccSampledCalculatorCurve(*parent) {}

  bool ToXml(std::string &xml, std::string blanks/* = ""*/);
  bool ParseXml(xmlNode *pNode, std::string &parseStr);
};

bool CIccSampledCalculatorCurveXml::ToXml(std::string &xml, std::string blanks)
{
  const size_t lineSize = 256;
  char line[lineSize];

  xml += blanks;
  snprintf(line, lineSize, "<SampledCalculatorCurve FirstEntry=\"" icXmlFloatFmt "\"", m_firstEntry);
  xml += line;

  snprintf(line, lineSize, " LastEntry=\"" icXmlFloatFmt "\"", m_lastEntry);
  xml += line;

  snprintf(line, lineSize, " ExtensionType=\"%u\"", m_extensionType);
  xml += line;

  snprintf(line, lineSize, " DesiredSize=\"%u\"", (unsigned int) m_nDesiredSize);
  xml += line;

  if (m_nReserved) {
    snprintf(line, lineSize, " Reserved=\"%u\"", (unsigned int) m_nReserved);
    xml += line;
  }
  if (m_nReserved2) {
    snprintf(line, lineSize, " Reserved2=\"%u\"", m_nReserved2);
    xml += line;
  }
  xml += ">\n";

  if (m_pCalc && !strcmp(m_pCalc->GetClassName(), "CIccMpeXmlCalculator")) {
    CIccMpeXmlCalculator *pXmlCalc = (CIccMpeXmlCalculator*)m_pCalc;
    if (!pXmlCalc->ToXml(xml, blanks + "  "))
      return false;
  }
  else {
    return false;
  }

  xml += blanks + "</SampledCalculatorCurve>\n";

  return true;
}


bool CIccSampledCalculatorCurveXml::ParseXml(xmlNode *pNode, std::string &parseStr)
{
  xmlAttr *attr = icXmlFindAttr(pNode, "FirstEntry");

  if (!attr) {
    parseStr += "Bad FirstEntry in Sampled Calculator Curve\n";
    return false;
  }

  if (!icXmlParseFloat(icXmlAttrValue(attr), m_firstEntry)) {
    parseStr += "Invalid FirstEntry in Sampled Calculator Curve\n";
    return false;
  }

  attr = icXmlFindAttr(pNode, "LastEntry");

  if (!attr) {
    parseStr += "Bad LastEntry in Sampled Calculator Curve\n";
    return false;
  }

  if (!icXmlParseFloat(icXmlAttrValue(attr), m_lastEntry)) {
    parseStr += "Invalid LastEntry in Sampled Calculator Curve\n";
    return false;
  }

  attr = icXmlFindAttr(pNode, "DesiredSize");

  if (!attr) {
    parseStr += "Bad DesiredSize in Sampled Calculator Curve\n";
    return false;
  }

  // Same signed-to-unsigned narrowing as the Formula Segment above, but behind
  // explicit casts, which suppress the UBSan check without changing the
  // outcome: DesiredSize="-1" became 4294967295 and was then used as the
  // interpolation sample count (#1931).  Parse strictly so the count that
  // reaches the curve is the one the document actually asked for.
  icUInt32Number desiredSize;
  if (!icXmlParseU32(icXmlAttrValue(attr), desiredSize) || !SetRecommendedSize(desiredSize)) {
    parseStr += "Invalid DesiredSize in Sampled Calculator Curve\n";
    return false;
  }
  icUInt16Number extensionType;
  if (!icXmlParseU16(icXmlAttrValue(pNode, "ExtensionType", "0"), extensionType) ||
      !SetExtensionType(extensionType)) {
    parseStr += "Invalid ExtensionType in Sampled Calculator Curve\n";
    return false;
  }
  if (!icXmlParseU32(icXmlAttrValue(pNode, "Reserved", "0"), m_nReserved)) {
    parseStr += "Invalid Reserved in Sampled Calculator Curve\n";
    return false;
  }
  if (!icXmlParseU16(icXmlAttrValue(pNode, "Reserved2", "0"), m_nReserved2)) {
    parseStr += "Invalid Reserved2 in Sampled Calculator Curve\n";
    return false;
  }

  xmlNode *pCalcNode = icXmlFindNode(pNode->children, "CalculatorElement");
  if (pCalcNode) {
    CIccMpeXmlCalculator *pCalc = new CIccMpeXmlCalculator();

    if (!pCalc->ParseXml(pCalcNode, parseStr)) {
      parseStr += "Unable to parse calculator element in Sampled Calculator Curve\n";
      delete pCalc;
      return false;
    }
    if (pCalc->NumInputChannels() != 1 || pCalc->NumOutputChannels() != 1) {
      parseStr += "Sampled Calculator Curve requires a calculator with one input and one output\n";
      delete pCalc;
      return false;
    }
    SetCalculator(pCalc);
  }
  else {
    parseStr += "Missing Calculator Element in Sampled Calculator Curve\n";
    return false;
  }

  return true;
}


class CIccSingleSampledCurveXml : public CIccSingleSampledCurve
{
public:
  CIccSingleSampledCurveXml(icFloatNumber first = 0, icFloatNumber last = 0) : CIccSingleSampledCurve(first, last) {}
  CIccSingleSampledCurveXml( const CIccSingleSampledCurve &parent ) : CIccSingleSampledCurve(parent) {}
  CIccSingleSampledCurveXml( const CIccSingleSampledCurve *parent ) : CIccSingleSampledCurve(*parent) {}

  bool ToXml(std::string &xml, std::string blanks/* = ""*/);
  bool ParseXml(xmlNode *pNode, std::string &parseStr);
};

bool CIccSingleSampledCurveXml::ToXml(std::string &xml, std::string blanks)
{
  const size_t lineSize = 256;
  char line[lineSize];

  xml += blanks;
  snprintf(line, lineSize, "<SingleSampledCurve FirstEntry=\"" icXmlFloatFmt "\"", m_firstEntry);
  xml += line;

  snprintf(line, lineSize, " LastEntry=\"" icXmlFloatFmt "\"", m_lastEntry);
  xml += line;

  snprintf(line, lineSize, " StorageType=\"%u\"", m_storageType);
  xml += line;

  snprintf(line, lineSize, " ExtensionType=\"%u\"", m_extensionType);
  xml += line;

  if (m_nReserved) {
    snprintf(line, lineSize, " Reserved=\"%u\"", (unsigned int) m_nReserved);
    xml += line;
  }
  xml += ">\n";

  CIccFloatArray::DumpArray(xml, blanks + "  ", m_pSamples, m_nCount, icConvertFloat, 8);

  xml += blanks + "</SingleSampledCurve>\n";

  return true;
}


bool CIccSingleSampledCurveXml::ParseXml(xmlNode *pNode, std::string &parseStr)
{
  xmlAttr *attr = icXmlFindAttr(pNode, "FirstEntry");

  if (!attr) {
    parseStr += "Bad FirstEntry in Simple Sampled Segment\n";
    return false;
  }

  if (!icXmlParseFloat(icXmlAttrValue(attr), m_firstEntry)) {
    parseStr += "Invalid FirstEntry in Simple Sampled Segment\n";
    return false;
  }

  attr = icXmlFindAttr(pNode, "LastEntry");

  if (!attr) {
    parseStr += "Bad LastEntry in Simple Sampled Segment\n";
    return false;
  }

  if (!icXmlParseFloat(icXmlAttrValue(attr), m_lastEntry)) {
    parseStr += "Invalid LastEntry in Simple Sampled Segment\n";
    return false;
  }

  // As above: the explicit casts made these three narrowings invisible to
  // UBSan without making them safe.  StorageType and ExtensionType each select
  // behaviour rather than carrying data -- the storage type picks the sample
  // width and the extension type picks the clip/extend rule -- so a wrapped
  // value silently changes how the curve is read (#1931).  Both keep their
  // pre-existing defaults when the attribute is absent.
  m_storageType = icValueTypeFloat32;
  attr = icXmlFindAttr(pNode, "StorageType");
  if (attr) {
    if (!icXmlParseU16(icXmlAttrValue(attr), m_storageType)) {
      parseStr += "Invalid StorageType in Single Sampled Curve\n";
      return false;
    }
  }

  m_extensionType = icClipSingleSampledCurve;
  attr = icXmlFindAttr(pNode, "ExtensionType");
  if (attr) {
    if (!icXmlParseU16(icXmlAttrValue(attr), m_extensionType)) {
      parseStr += "Invalid ExtensionType in Single Sampled Curve\n";
      return false;
    }
  }

  if (!icXmlParseU32(icXmlAttrValue(pNode, "Reserved", "0"), m_nReserved)) {
    parseStr += "Invalid Reserved in Single Sampled Curve\n";
    return false;
  }

  const char *filename = icXmlAttrValue(pNode, "Filename");

  // file exists
  if (filename[0]) {
    CIccIO *file = IccXmlSafeOpenFileIO(filename, "rb");
    if (!file) {
      parseStr += "Error! - File '";
      parseStr += filename;
      parseStr += "' not found.\n";
      delete file;
      return false;
    }

    const char *format = icXmlAttrValue(pNode, "Format");

    // format is text
    if (!strcmp(format, "text")) {
      icUInt32Number num;
      if (!icXmlValidateFileCount(file->GetLength(), num, parseStr, filename)) {
        delete file;
        return false;
      }
      // Shared ceiling: prevents num+1 from wrapping size_t and caps
      // downstream ParseTextArrayNum memory use. See IccUtilXml.h.
      if (num > icXmlMaxTextFileBytes) {
        parseStr += "'";
        parseStr += filename;
        parseStr += "' exceeds 256 MB limit.\n";
        delete file;
        return false;
      }
      // +1 and explicit NUL: ParseTextArrayNum eventually calls
      // ParseText which scans until '\0'. Without a terminator
      // it reads past the allocation into adjacent heap.
      char *buf = new(std::nothrow) char[num + 1];

      if (!buf) {
        parseStr += "Out of memory allocating ";
        parseStr += std::to_string(num + 1);
        parseStr += " bytes for text buffer from '";
        parseStr += filename;
        parseStr += "'.\n";
        delete file;
        return false;
      }

      if (file->Read8(buf, num) != num) {
        parseStr += "Read error: could not read ";
        parseStr += std::to_string(num);
        parseStr += " bytes from '";
        parseStr += filename;
        parseStr += "'.\n";
        delete [] buf;
        delete file;
        return false;
      }
      buf[num] = '\0';  // NUL-terminate for ParseText downstream

      // lut8type
      if (m_storageType == icValueTypeUInt8) {
        CIccUInt8Array data;

        //if (!data.ParseTextArray(buf)) {
        if (!data.ParseTextArrayNum(buf, num, parseStr)) {
          parseStr += "File '";
          parseStr += filename;
          parseStr += "' is not a valid text file.\n";
          SetSize(0);
          delete [] buf;
          delete file;
          return false;
        }
 
        else {
          if (!SetSize(data.GetSize())) {
            icXmlReportCurveSampleSizeFailure(parseStr, "Single Sampled Curve",
                                              data.GetSize(), filename);
            delete[] buf;
            delete file;
            return false;
          }
          icUInt8Number *src = data.GetBuf();
          icFloatNumber *dst = m_pSamples;

          icUInt32Number i;
          for (i = 0; i < data.GetSize(); i++) {
            *dst = (icFloatNumber)(*src) / 255.0f;
            dst++;
            src++;
          }

          //if (i!=256) {
          //printf("Error! - Input/Output table does not have 256 entries.\n");                            
          //SetSize(0);
          //return false;
          //}
          delete[] buf;
          delete file;
          return true;
        }
      }

      //lut16type
      else if (m_storageType == icValueTypeUInt16) {
        CIccUInt16Array data;

        //if (!data.ParseTextArray(buf)) {
        if (!data.ParseTextArrayNum(buf, num, parseStr)) {
          parseStr += "File '";
          parseStr += filename;
          parseStr += "' is not a valid text file.\n";
          SetSize(0);
          delete[] buf;
          delete file;
          return false;
        }

        else {
          if (!SetSize(data.GetSize())) {
            icXmlReportCurveSampleSizeFailure(parseStr, "Single Sampled Curve",
                                              data.GetSize(), filename);
            delete[] buf;
            delete file;
            return false;
          }

          icUInt16Number *src = data.GetBuf();
          icFloatNumber *dst = m_pSamples;

          icUInt32Number i;
          for (i = 0; i < data.GetSize(); i++) {
            *dst = (icFloatNumber)(*src) / 65535.0f;
            dst++;
            src++;
          }
        }
        delete[] buf;
        delete file;
        return true;
      }

      //float type
      else if (m_storageType == icValueTypeFloat32) {
        CIccFloatArray data;

        //if (!data.ParseTextArray(buf)) {
        if (!data.ParseTextArrayNum(buf, num, parseStr)) {
          parseStr += "File '";
          parseStr += filename;
          parseStr += "' is not a valid text file.\n";
          SetSize(0);
          delete[] buf;
          delete file;
          return false;
        }

        else {
          if (!SetSize(data.GetSize())) {
            icXmlReportCurveSampleSizeFailure(parseStr, "Single Sampled Curve",
                                              data.GetSize(), filename);
            delete[] buf;
            delete file;
            return false;
          }
          icFloatNumber *src = data.GetBuf();
          icFloatNumber *dst = m_pSamples;

          icUInt32Number i;
          for (i = 0; i < data.GetSize(); i++) {
            *dst = *src;
            dst++;
            src++;
          }
        }
        delete[] buf;
        delete file;
        return true;
      }
      else {
        delete[]buf;
        delete file;
        return false;
      }
    }
    // format is binary
    else if (!strcmp(format, "binary")) {
      const char *order = icXmlAttrValue(pNode, "Endian");
      bool little_endian = !strcmp(order, "little");

      if (m_storageType == icValueTypeUInt8) {
        icUInt32Number num;
        icUInt8Number value;

        if (!icXmlValidateFileCount(file->GetLength(), num, parseStr, filename)) {
          delete file;
          return false;
        }

        if (!SetSize(num)) {
          icXmlReportCurveSampleSizeFailure(parseStr, "Single Sampled Curve",
                                            num, filename);
          delete file;
          return false;
        }
        icFloatNumber *dst = m_pSamples;
        icUInt32Number i;
        for (i = 0; i < num; i++) {
          if (!file->Read8(&value)) {
            perror("Read-File Error");
            parseStr += "'";
            parseStr += filename;
            parseStr += "' may not be a valid binary file.\n";
            delete file;
            return false;
          }
          *dst++ = (icFloatNumber)value / 255.0f;
        }
        delete file;
        return true;
      }
      else if (m_storageType == icValueTypeUInt16) {
        icUInt32Number num;
        icUInt16Number value;
        icUInt8Number *m_ptr = (icUInt8Number*)&value;

        if (!icXmlValidateFileCount(file->GetLength() / sizeof(icUInt16Number), num, parseStr, filename)) {
          delete file;
          return false;
        }

        if (!SetSize(num)) {
          icXmlReportCurveSampleSizeFailure(parseStr, "Single Sampled Curve",
                                            num, filename);
          delete file;
          return false;
        }
        icFloatNumber *dst = m_pSamples;
        icUInt32Number i;
        for (i = 0; i < num; i++) {
          if (!file->Read16(&value)) { //assumes data is big endian
            perror("Read-File Error");
            parseStr += "'";
            parseStr += filename;
            parseStr += "' may not be a valid binary file.\n";
            delete file;
            return false;
          }
#ifdef ICC_BYTE_ORDER_LITTLE_ENDIAN
          if (little_endian) {
#else
          if (!little_endian) {
#endif
            icUInt8Number t = m_ptr[0];
            m_ptr[0] = m_ptr[1];
            m_ptr[1] = t;
          }
          *dst++ = (icFloatNumber)value / 65535.0f;
          }
        delete file;
        return true;
        }
      else if (m_storageType == icValueTypeFloat16) {
        icUInt32Number num;
        icFloat16Number value;
        icUInt8Number *m_ptr = (icUInt8Number*)&value;

        if (!icXmlValidateFileCount(file->GetLength() / sizeof(icFloat16Number), num, parseStr, filename)) {
          delete file;
          return false;
        }

        if (!SetSize(num)) {
          icXmlReportCurveSampleSizeFailure(parseStr, "Single Sampled Curve",
                                            num, filename);
          delete file;
          return false;
        }
        icFloatNumber *dst = m_pSamples;
        icUInt32Number i;
        for (i = 0; i < num; i++) {
          if (!file->Read16(&value)) {  //assumes data is big endian
            perror("Read-File Error");
            parseStr += "'";
            parseStr += filename;
            parseStr += "' may not be a valid binary file.\n";
            delete file;
            return false;
          }
#ifdef ICC_BYTE_ORDER_LITTLE_ENDIAN
          if (little_endian) {
#else
          if (!little_endian) {
#endif
            icUInt8Number t = m_ptr[0];
            m_ptr[0] = m_ptr[1];
            m_ptr[1] = t;
          }
          *dst++ = icF16toF(value);
          }
        delete file;
        return true;
        }
      else if (m_storageType == icValueTypeFloat32) {
        icUInt32Number num;
        icFloat32Number value;
        icUInt8Number *m_ptr = (icUInt8Number*)&value;

        if (!icXmlValidateFileCount(file->GetLength() / sizeof(icFloat32Number), num, parseStr, filename)) {
          delete file;
          return false;
        }

        if (!SetSize(num)) {
          icXmlReportCurveSampleSizeFailure(parseStr, "Single Sampled Curve",
                                            num, filename);
          delete file;
          return false;
        }
        icFloatNumber *dst = m_pSamples;

        icUInt32Number i;
        for (i = 0; i < num; i++) {
          if (!file->ReadFloat32Float(&value)) {
            perror("Read-File Error");
            parseStr += "'";
            parseStr += filename;
            parseStr += "' may not be a valid binary file.\n";
            delete file;
            return false;
          }
#ifdef ICC_BYTE_ORDER_LITTLE_ENDIAN
          if (little_endian) {
#else
          if (!little_endian) {
#endif
            icUInt8Number tmp;
            tmp = m_ptr[0]; m_ptr[0] = m_ptr[3]; m_ptr[3] = tmp;
            tmp = m_ptr[1]; m_ptr[1] = m_ptr[2]; m_ptr[2] = tmp;
          }
          *dst++ = value;
          }
        delete file;
        return true;
        }
      else { //not 8bit/16bit/float        
        delete file;
        return false;
      }
      }
    else {//not text/binary
      delete file;
      return false;
    }
      }
  // no file
  else {
    CIccFloatArray samples;

    if (!samples.ParseArray(pNode->children)) {
      return false;
    }

    if (!SetSize(samples.GetSize())) {
      return false;
    }

    memcpy(m_pSamples, samples.GetBuf(), samples.GetSize() * sizeof(icFloatNumber));
  }

  return true;
      }


bool CIccSegmentedCurveXml::ToXml(std::string &xml, std::string blanks)
{
  CIccCurveSegmentList::iterator seg;
  xml += blanks + "<SegmentedCurve>\n";
  for (seg = m_list->begin(); seg!=m_list->end(); ++seg) {
    CIccCurveSegment* pSeg = *seg;
    if (pSeg && pSeg->GetType() == icSigFormulaCurveSeg) {
      CIccFormulaCurveSegment *fcs = static_cast<CIccFormulaCurveSegment*>(pSeg);
      CIccFormulaCurveSegmentXml xmlSeg( fcs );
      if (!xmlSeg.ToXml(xml, blanks+"  "))
        return false;
    }
    else if (pSeg && pSeg->GetType() == icSigSampledCurveSeg) {
      CIccSampledCurveSegment *scs = static_cast<CIccSampledCurveSegment*>(pSeg);
      CIccSampledCurveSegmentXml xmlSeg( scs );
      if (!xmlSeg.ToXml(xml, blanks+"  "))
        return false;
    }
    else
      return false;
  }
  xml += blanks + "</SegmentedCurve>\n";
  return true;
}


// The binary encoding of a segmented curve holds one break-point between
// neighbouring segments and no outer bounds: the first segment "always starts
// at -infinity" and the last "always ends at +infinity" (ICC.2:2023 11.2.2.4).
// CIccSegmentedCurve::Write keeps each later segment's Start as the break-point
// and drops every End, while Apply selects a segment by its End.  XML whose
// segments do not join, or whose outer bounds are finite, therefore evaluated
// one way as parsed and another once written and read back (#2804).  Such a
// curve cannot be stored, so it is refused, as CIccSegmentedCurve::Insert
// already refuses a segment that does not start where the last one ends.
static bool icCheckSegmentBounds(const CIccCurveSegmentList &list, std::string &parseStr)
{
  if (list.empty())
    return true;

  const size_t bufSize = 256;
  const size_t smallBufSize = 20;
  char start[smallBufSize];
  char end[smallBufSize];
  char line[bufSize];

  if (list.front()->StartPoint() != icMinFloat32Number) {
    snprintf(line, bufSize, "SegmentedCurve segment 1 has Start=\"%s\", but the first segment starts at -infinity\n",
             icSegPos(start, smallBufSize, list.front()->StartPoint()));
    parseStr += line;
    return false;
  }

  CIccCurveSegmentList::const_iterator prev = list.begin();
  CIccCurveSegmentList::const_iterator next = prev;
  int n = 2;
  for (++next; next != list.end(); prev = next, ++next, n++) {
    if ((*next)->StartPoint() != (*prev)->EndPoint()) {
      snprintf(line, bufSize, "SegmentedCurve segment %d has Start=\"%s\", but segment %d has End=\"%s\"\n",
               n, icSegPos(start, smallBufSize, (*next)->StartPoint()),
               n - 1, icSegPos(end, smallBufSize, (*prev)->EndPoint()));
      parseStr += line;
      return false;
    }
  }

  if (list.back()->EndPoint() != icMaxFloat32Number) {
    snprintf(line, bufSize, "SegmentedCurve segment %d has End=\"%s\", but the last segment ends at +infinity\n",
             n - 1, icSegPos(end, smallBufSize, list.back()->EndPoint()));
    parseStr += line;
    return false;
  }

  return true;
}


bool CIccSegmentedCurveXml::ParseXml(xmlNode *pNode, std::string &parseStr)
{
  m_list->clear();
  for (pNode=pNode->children; pNode; pNode=pNode->next) {
    if (pNode->type == XML_ELEMENT_NODE) {
      if (m_list->size() >= (std::numeric_limits<icUInt16Number>::max)()) {
        parseStr += "SegmentedCurve has more than 65535 segments\n";
        return false;
      }

      icFloatNumber start = 0, end = 0;
      if (!icGetSegPos(icXmlAttrValue(pNode, "Start"), start) ||
          !icGetSegPos(icXmlAttrValue(pNode, "End"), end)) {
        parseStr += "Invalid Start or End in SegmentedCurve segment\n";
        return false;
      }

      if (!icXmlStrCmp(pNode->name, "FormulaSegment")) {
        CIccFormulaCurveSegmentXml *pSegXml = new CIccFormulaCurveSegmentXml(start, end);

        if (!pSegXml->ParseXml(pNode, parseStr)) {
          parseStr += "Unable to parse FormulaSegment\n";
          delete pSegXml;
          return false;
        }
        m_list->push_back(pSegXml);
      }
      else if (!icXmlStrCmp(pNode->name, "SampledSegment")) {
        CIccSampledCurveSegmentXml *pSegXml = new CIccSampledCurveSegmentXml(start, end);

        if (!pSegXml->ParseXml(pNode, parseStr)) {
          parseStr += "Unable to parse SampledSegment\n";
          delete pSegXml;
          return false;
        }
        m_list->push_back(pSegXml);
      }
      else {
        parseStr += "Bad Segment Type\n";
        return false;
      }
    }
  }
  return icCheckSegmentBounds(*m_list, parseStr);
}


static bool ToXmlCurve(std::string& xml, std::string blanks, icCurveSetCurvePtr pCurve)
{
  if (pCurve->GetType() == icSigSingleSampledCurve) {
    CIccSingleSampledCurve *ssc = static_cast<CIccSingleSampledCurve *>(pCurve);
    CIccSingleSampledCurveXml sscXml( ssc );
    if (!sscXml.ToXml(xml, blanks + "  "))
      return false;
  }
  else if (pCurve->GetType() == icSigSegmentedCurve) {
    CIccSegmentedCurve *sc = static_cast<CIccSegmentedCurve *>(pCurve);
    CIccSegmentedCurveXml scXml( sc );
    if (!scXml.ToXml(xml, blanks + "  "))
      return false;
  }
  else if (pCurve->GetType() == icSigSampledCalculatorCurve) {
    CIccSampledCalculatorCurve *scc = static_cast<CIccSampledCalculatorCurve *>(pCurve);
    CIccSampledCalculatorCurveXml sccXml( scc );
    if (!sccXml.ToXml(xml, blanks + "  "))
      return false;
  }
  else
    return false;

  return true;
}

bool CIccMpeXmlCurveSet::ToXml(std::string &xml, std::string blanks/* = ""*/)
{
  const size_t lineSize = 256;
  char line[lineSize];
  snprintf(line, lineSize, "<CurveSetElement InputChannels=\"%d\" OutputChannels=\"%d\"", NumInputChannels(), NumOutputChannels());
  xml += blanks + line;

  if (m_nReserved) {
    snprintf(line, lineSize, " Reserved=\"%u\"", (unsigned int) m_nReserved);
    xml += line;
  }
  xml += ">\n";

  int i, j;

  for (i=0; i<NumInputChannels(); i++) {

    //check for duplicate curves
    for (j = 0; j < i; j++) {
      if (m_curve[i] == m_curve[j])
        break;
    }

    //handle case of duplicate curve
    if (j < i) {
      snprintf(line, lineSize, "<DuplicateCurve Index=\"%d\"/>\n", j);
      xml += blanks + "  ";
      xml += line;
    }
    else if (!ToXmlCurve(xml, blanks, m_curve[i]))
      return false;
  }

  xml += blanks + "</CurveSetElement>\n";
  return true;
}

// parseStr is taken by reference rather than by value: each branch below hands
// it to a curve's ParseXml(), which appends the reason a curve failed, but the
// by-value parameter meant every one of those messages was written into a copy
// and discarded at the return.  Callers were left with only their own generic
// "Unable to parse element ..." line, which is why a malformed segment reported
// nothing about the attribute that actually caused it (#1931).  Both call sites
// already hold a std::string& of their own, so the reason now reaches the user.
static icCurveSetCurvePtr ParseXmlCurve(xmlNode* pNode, std::string &parseStr)
{
  icCurveSetCurvePtr rv = NULL;
  
  if (!pNode)
    return rv;

  if (!strcmp((const char*)pNode->name, "SegmentedCurve")) {
    CIccSegmentedCurveXml* pCurve = new CIccSegmentedCurveXml();

    if (pCurve->ParseXml(pNode, parseStr)) {
      rv = pCurve;
    }
    else
      delete pCurve;
  }
  else if (!strcmp((const char*)pNode->name, "SingleSampledCurve")) {
    CIccSingleSampledCurveXml* pCurve = new CIccSingleSampledCurveXml();

    if (pCurve->ParseXml(pNode, parseStr)) {
      rv = pCurve;
    }
    else
      delete pCurve;
  }
  else if (!strcmp((const char*)pNode->name, "SampledCalculatorCurve")) {
    CIccSampledCalculatorCurveXml* pCurve = new CIccSampledCalculatorCurveXml();

    if (pCurve->ParseXml(pNode, parseStr)) {
      rv = pCurve;
    }
    else
      delete pCurve;
  }

  return rv;
}


bool CIccMpeXmlCurveSet::ParseXml(xmlNode *pNode, std::string &parseStr)
{
  icUInt16Number nChannels = 0, nOutputChannels = 0;
  if (!icXmlParseChannels(pNode, nChannels, nOutputChannels,
                          "CurveSetElement", parseStr)) {
    return false;
  }

  // A curve set carries one curve per channel, so the two counts must agree.
  if (nOutputChannels != nChannels) {
    parseStr += "Invalid InputChannels or OutputChannels In CurveSetElement\n";
    return false;
  }

  if (!SetSize(nChannels)) {
    parseStr += "Unable to allocate curves in CurveSetElement\n";
    return false;
  }
  int nIndex = 0;
  for (pNode = pNode->children, nIndex = 0;
       pNode;
       pNode=pNode->next) {
    if (pNode->type == XML_ELEMENT_NODE) {
      if (nIndex >= nChannels) {
        parseStr += "Too many curves in CurveSetElement\n";
        return false;
      }
      else if (!strcmp((const char*)pNode->name, "DuplicateCurve")) {
        const char *attr = icXmlAttrValue(pNode, "Index", NULL);

        if (attr) {
          icUInt32Number nCopyIndex = 0;
          if (icXmlParseU32(attr, nCopyIndex) && nCopyIndex < (icUInt32Number)nIndex) {
            m_curve[nIndex] = m_curve[nCopyIndex];
            nIndex++;
          }
          else {
            parseStr += "Invalid index for duplicate CurveSet Curve\n";
            return false;
          }
        }
        else {
          parseStr += "Missing index for duplicate CurveSet Curve\n";
          return false;
        }
      }
      else {
        icCurveSetCurvePtr pCurve = ParseXmlCurve(pNode, parseStr);

        if (!pCurve)
          return false;

        if (!SetCurve(nIndex, pCurve)) {
          delete pCurve;
          parseStr += "Unable to set curve in CurveSetElement\n";
          return false;
        }
        nIndex++;
      }
    }
  }

  if (!pNode && nIndex == nChannels)
    return true;

  return false;
}


bool CIccMpeXmlMatrix::ToXml(std::string &xml, std::string blanks/* = ""*/)
{
  const size_t bufSize = 128;
  char buf[bufSize];
  snprintf(buf, bufSize, "<MatrixElement InputChannels=\"%d\" OutputChannels=\"%d\"", NumInputChannels(), NumOutputChannels());
  xml += blanks + buf;

  if (m_nReserved) {
    snprintf(buf, bufSize, " Reserved=\"%u\"", (unsigned int) m_nReserved);
    xml += buf;
  }
  xml += ">\n";

  int i, j, n;

  if (m_pMatrix) {
    xml += blanks + "  <MatrixData>\n";

    for (n=0, j=0; j<NumOutputChannels(); j++) {
      xml += blanks + "   ";
      for (i=0; i<NumInputChannels(); i++, n++) {
         snprintf(buf, bufSize, " " icXmlFloatFmt, m_pMatrix[n]);
         xml += buf;
      }
      xml += "\n";
    }
    xml += blanks + "  </MatrixData>\n";
  }

  if (m_pConstants) {
    for (i = 0; i < NumOutputChannels(); i++) {
      if (icNotZero(m_pConstants[i]))
        break;
    }
    if (i < NumOutputChannels()) {
      xml += blanks + "  <ConstantData>\n";

      xml += blanks + "   ";
      for (i = 0; i < NumOutputChannels(); i++) {
        snprintf(buf, bufSize, " " icXmlFloatFmt, m_pConstants[i]);
        xml += buf;
      }
      xml += "\n";

      xml += blanks + "  </ConstantData>\n";
    }
  }

  xml += blanks + "</MatrixElement>\n";

  return true;
}


bool CIccMpeXmlMatrix::ParseXml(xmlNode *pNode, std::string &parseStr)
{
  icUInt16Number nInputChannels = 0;
  icUInt16Number nOutputChannels = 0;
  if (!icXmlParseChannels(pNode, nInputChannels, nOutputChannels,
                          "MatrixElement", parseStr, kIccXmlMaxMatrixChannels)) {
    return false;
  }

  xmlNode *pData;

  pData = icXmlFindNode(pNode->children, "MatrixData");
  if (pData) {
    if (!SetSize(nInputChannels, nOutputChannels)) {
      parseStr += "Unable to allocate MatrixElement data\n";
      return false;
    }

    icUInt32Number nMatrixEntries = (icUInt32Number)nInputChannels * nOutputChannels;
    if (!CIccFloatArray::ParseArray(m_pMatrix, nMatrixEntries, pData->children))
      return false;

    const char *invert = icXmlAttrValue(pData, "InvertMatrix", "false");
    if (!stricmp(invert, "true")) {
      if (m_nInputChannels != m_nOutputChannels) {
        parseStr += "Inversion of MatrixData requires square matrix\n";
        return false;
      }
      IIccMatrixInverter *pInverter = IccGetDefaultMatrixInverter();
      if (!pInverter || !pInverter->Invert(m_pMatrix, m_nOutputChannels, m_nInputChannels)) {
        parseStr += "Unable to invert matrix!\n";
        return false;
      }
    }
  }
  else { //Having no MatrixData implies having a matrix full of zeros which is represented by m_pMatrix set to NULL
    if (!SetSize(0, nOutputChannels)) { //Initialize with m_pMatrix set to NULL
      parseStr += "Unable to allocate MatrixElement data\n";
      return false;
    }
    m_nInputChannels = nInputChannels; //Fix m_nInputChannels
  }

  // Accept either "ConstantData" (canonical, what ToXml writes) or "OffsetData"
  // (historical alias used by authored profile XML sources). Silent omission of
  // the offset/constants vector causes the matrix to apply with all-zero offset,
  // which can change colorimetric results - explicitly read both names.
  pData = icXmlFindNode(pNode->children, "ConstantData");
  if (!pData)
    pData = icXmlFindNode(pNode->children, "OffsetData");
  if (pData) {
    if (!CIccFloatArray::ParseArray(m_pConstants, m_nOutputChannels, pData->children))
      return false;
  }
  return true;
}

bool CIccMpeXmlEmissionMatrix::ToXml(std::string &xml, std::string blanks/* = ""*/)
{
  const size_t bufSize = 128;
  char buf[bufSize];
  const int nSteps = icXmlBoundedSpectralSteps(m_Range);
  snprintf(buf, bufSize, "<EmissionMatrixElement InputChannels=\"%d\" OutputChannels=\"%d\"", NumInputChannels(), NumOutputChannels());
  xml += blanks + buf;

  if (m_nReserved) {
    snprintf(buf, bufSize, " Reserved=\"%u\"", (unsigned int) m_nReserved);
    xml += buf;
  }
  xml += ">\n";

  snprintf(buf, bufSize, "  <Wavelengths start=\"" icXmlHalfFmt "\" end=\"" icXmlHalfFmt "\" steps=\"%d\"/>\n", icF16toF(m_Range.start), icF16toF(m_Range.end), nSteps);
  xml += blanks + buf;

  int i, j, n;

  if (m_pWhite) {
    xml += blanks + "  <WhiteData>\n";

    xml += blanks + "   ";
    for (i=0; i<nSteps; i++) {
      snprintf(buf, bufSize, " " icXmlFloatFmt, m_pWhite[i]);
      xml += buf;
    }
    xml += "\n";

    xml += blanks + "  </WhiteData>\n";
  }

  if (m_pMatrix) {
    xml += blanks + "  <MatrixData>\n";

    for (n=0, j=0; j<numVectors(); j++) {
      xml += blanks + "   ";
      for (i=0; i<nSteps; i++, n++) {
        snprintf(buf, bufSize, " " icXmlFloatFmt, m_pMatrix[n]);
        xml += buf;
      }
      xml += "\n";
    }
    xml += blanks + "  </MatrixData>\n";
  }

  if (m_pOffset) {
    xml += blanks + "  <OffsetData>\n";

    xml += blanks + "   ";
    for (i=0; i<nSteps; i++) {
      snprintf(buf, bufSize, " " icXmlFloatFmt, m_pOffset[i]);
      xml += buf;
    }
    xml += "\n";

    xml += blanks + "  </OffsetData>\n";
  }

  xml += blanks + "</EmissionMatrixElement>\n";

  return true;
}


bool CIccMpeXmlEmissionMatrix::ParseXml(xmlNode *pNode, std::string &parseStr)
{
  icUInt16Number nInputChannels = 0;
  icUInt16Number nOutputChannels = 0;
  if (!icXmlParseChannels(pNode, nInputChannels, nOutputChannels,
                          "EmissionMatrixElement", parseStr, kIccXmlMaxMatrixChannels)) {
    return false;
  }
  if (nOutputChannels != 3) {
    parseStr += "Invalid OutputChannels In EmissionMatrixElement\n";
    return false;
  }

  xmlNode *pData;

  pData = icXmlFindNode(pNode->children, "Wavelengths");
  if (pData) {
    if (!icXmlParseSpectralRange(pData, m_Range, parseStr))
      return false;
  }

  SetSize(nInputChannels, nOutputChannels, m_Range);
  if (!m_pWhite || !m_pMatrix || !m_pOffset) {
    parseStr += "Unable to SetSize\n";
    return false;
  }

  pData = icXmlFindNode(pNode->children, "WhiteData");
  if (pData) {

    if (!CIccFloatArray::ParseArray(m_pWhite, m_Range.steps, pData->children))
      return false;
  }
  else {
    parseStr += "Missing White Data\n";
    return false;
  }

  pData = icXmlFindNode(pNode->children, "MatrixData");
  if (pData) {

    if (!CIccFloatArray::ParseArray(m_pMatrix, numVectors()*(int)m_Range.steps, pData->children))
      return false;
  }
  else {
    parseStr += "Missing Matrix Data\n";
    return false;
  }

  pData = icXmlFindNode(pNode->children, "OffsetData");
  if (pData) {
    if (!CIccFloatArray::ParseArray(m_pOffset, m_Range.steps, pData->children))
      return false;
  }
  else {
    memset(m_pOffset, 0, (int)m_Range.steps*sizeof(icFloatNumber));
  }
  return true;
}

bool CIccMpeXmlInvEmissionMatrix::ToXml(std::string &xml, std::string blanks/* = ""*/)
{
  const size_t bufSize = 128;
  char buf[bufSize];
  const int nSteps = icXmlBoundedSpectralSteps(m_Range);
  snprintf(buf, bufSize, "<InvEmissionMatrixElement InputChannels=\"%d\" OutputChannels=\"%d\"", NumInputChannels(), NumOutputChannels());
  xml += blanks + buf;

  if (m_nReserved) {
    snprintf(buf, bufSize, " Reserved=\"%u\"", (unsigned int) m_nReserved);
    xml += buf;
  }
  xml += ">\n";

  snprintf(buf, bufSize, "  <Wavelengths start=\"" icXmlHalfFmt "\" end=\"" icXmlHalfFmt "\" steps=\"%d\"/>\n", icF16toF(m_Range.start), icF16toF(m_Range.end), nSteps);
  xml += blanks + buf;

  int i, j, n;

  if (m_pWhite) {
    xml += blanks + "  <WhiteData>\n";

    xml += blanks + "   ";
    for (i=0; i<nSteps; i++) {
      snprintf(buf, bufSize, " " icXmlFloatFmt, m_pWhite[i]);
      xml += buf;
    }
    xml += "\n";

    xml += blanks + "  </WhiteData>\n";
  }

  if (m_pMatrix) {
    xml += blanks + "  <MatrixData>\n";

    for (n=0, j=0; j<numVectors(); j++) {
      xml += blanks + "   ";
      for (i=0; i<nSteps; i++, n++) {
        snprintf(buf, bufSize, " " icXmlFloatFmt, m_pMatrix[n]);
        xml += buf;
      }
      xml += "\n";
    }
    xml += blanks + "  </MatrixData>\n";
  }

  if (m_pOffset) {
    xml += blanks + "  <OffsetData>\n";

    xml += blanks + "   ";
    for (i=0; i<nSteps; i++) {
      snprintf(buf, bufSize, " " icXmlFloatFmt, m_pOffset[i]);
      xml += buf;
    }
    xml += "\n";

    xml += blanks + "  </OffsetData>\n";
  }

  xml += blanks + "</InvEmissionMatrixElement>\n";

  return true;
}


bool CIccMpeXmlInvEmissionMatrix::ParseXml(xmlNode *pNode, std::string &parseStr)
{
  icUInt16Number nInputChannels = 0;
  icUInt16Number nOutputChannels = 0;
  if (!icXmlParseChannels(pNode, nInputChannels, nOutputChannels,
                          "InvEmissionMatrixElement", parseStr, kIccXmlMaxMatrixChannels)) {
    return false;
  }
  if (nInputChannels != 3 || nOutputChannels != 3) {
    parseStr += "Invalid InputChannels or OutputChannels In InvEmissionMatrixElement\n";
    return false;
  }

  xmlNode *pData;

  pData = icXmlFindNode(pNode->children, "Wavelengths");
  if (pData) {
    if (!icXmlParseSpectralRange(pData, m_Range, parseStr))
      return false;
  }

  SetSize(nInputChannels, nOutputChannels, m_Range);
  if (!m_pWhite || !m_pMatrix || !m_pOffset) {
    parseStr += "Unable to SetSize\n";
    return false;
  }

  pData = icXmlFindNode(pNode->children, "WhiteData");
  if (pData) {

    if (!CIccFloatArray::ParseArray(m_pWhite, m_Range.steps, pData->children))
      return false;
  }
  else {
    parseStr += "Missing White Data\n";
    return false;
  }

  pData = icXmlFindNode(pNode->children, "MatrixData");
  if (pData) {

    if (!CIccFloatArray::ParseArray(m_pMatrix, numVectors()*(int)m_Range.steps, pData->children))
      return false;
  }
  else {
    parseStr += "Missing Matrix Data\n";
    return false;
  }

  pData = icXmlFindNode(pNode->children, "OffsetData");
  if (pData) {
    if (!CIccFloatArray::ParseArray(m_pOffset, m_Range.steps, pData->children))
      return false;
  }
  else {
    memset(m_pOffset, 0, (int)m_Range.steps*sizeof(icFloatNumber));
  }
  return true;
}

bool CIccMpeXmlTintArray::ToXml(std::string &xml, std::string blanks/* = ""*/)
{
  const size_t bufSize = 128;
  char buf[bufSize], line[bufSize];
  snprintf(buf, bufSize, "<TintArrayElement InputChannels=\"%d\" OutputChannels=\"%d\"", NumInputChannels(), NumOutputChannels());
  xml += blanks + buf;

  if (m_nReserved) {
    snprintf(buf, bufSize, " Reserved=\"%u\"", (unsigned int) m_nReserved);
    xml += buf;
  }
  xml += ">\n";

  IIccExtensionTag *pTagEx;
  if (m_Array && (pTagEx=m_Array->GetExtension()) && !strcmp(pTagEx->GetExtClassName(), "CIccTagXml")) {
    CIccTagXml *pTagXml = (CIccTagXml*)pTagEx;
    const icChar* tagSig = icGetTagSigTypeName(m_Array->GetType());

    // ParseXml reads the number array's own reserved word from a lower-case
    // reserved attribute on this node, in decimal, but nothing wrote one, so an
    // ICC -> XML -> ICC cycle set it to zero.  Written only when non-zero, as
    // the element's Reserved above is, so a document without one is unchanged.
    snprintf(line, bufSize, "  <%s",  tagSig); //parent node is the tag type
    xml += line;
    if (m_Array->m_nReserved) {
      snprintf(line, bufSize, " reserved=\"%u\"", (unsigned int) m_Array->m_nReserved);
      xml += line;
    }
    xml += ">\n";

    // A TintArrayElement requires its array, as in CIccMpeJsonTintArray.
    if (!pTagXml->ToXml(xml, "    ")) {
      printf("Unable to output tag with type %s\n", icGetSigStr(buf, bufSize, m_Array->GetType()));
      return false;
    }
    snprintf(line, bufSize, "  </%s>\n",  tagSig);
    xml += line;
  }
  else {
    return false;
  }

  xml += blanks + "</TintArrayElement>\n";

  return true;
}


// Generic unsigned XML arrays clip or truncate input. Read tint codes
// with the same text and <n> grammar, checking the value before narrowing.
template<class T, icTagTypeSignature Tsig>
static bool icParseTintCodes(xmlNode *node, CIccTagNum<T, Tsig> &array, std::string &parseStr)
{
  xmlNode *data = icXmlFindNode(node, "Data");
  if (!data)
    data = icXmlFindNode(node, "Array");
  CIccFloat64Array values;
  if (!data || !values.ParseArray(data->children) || !values.GetSize() ||
      !array.SetSize(values.GetSize()))
    return false;
  for (icUInt32Number i = 0; i < values.GetSize(); ++i) {
    const double v = values.GetBuf()[i];
    if (v < 0 || v > (std::numeric_limits<T>::max)() || v != std::trunc(v)) {
      parseStr += "Integer TintArrayElement samples must be whole numbers in range\n";
      return false;
    }
    array[i] = static_cast<T>(v);
  }
  return true;
}

bool CIccMpeXmlTintArray::ParseXml(xmlNode *pNode, std::string &parseStr)
{
  icUInt16Number nInputChannels = 0, nOutputChannels = 0;
  if (!icXmlParseChannels(pNode, nInputChannels, nOutputChannels,
                          "TintArrayElement", parseStr)) {
    return false;
  }
  m_nInputChannels = nInputChannels;
  m_nOutputChannels = nOutputChannels;

  for (pNode = pNode->children; pNode && pNode->type != XML_ELEMENT_NODE; pNode = pNode->next);
  if (pNode) {
    CIccTag *pTag = NULL;

    // get the tag signature
    std::string nodeName = (icChar*) pNode->name;
    icTagTypeSignature sigType = icGetTypeNameTagSig (nodeName.c_str());

    if (sigType==icSigUnknownType){
      xmlAttr *attr = icXmlFindAttr(pNode, "type");
      sigType = (icTagTypeSignature)icGetSigVal((icChar*) icXmlAttrValue(attr));
    }

    CIccInfo info;

    // create a tag based on the signature
    pTag = CIccTag::Create(sigType);

    if (!pTag || !pTag->IsNumArrayType()) {
      parseStr+= "Invalid data type for Tint Array!\n";
      delete pTag;
      return false;
    }

    IIccExtensionTag *pExt;

    if (pTag && (pExt = pTag->GetExtension()) && !strcmp(pExt->GetExtClassName(), "CIccTagXml")) {
      CIccTagXml* pXmlTag = (CIccTagXml*)pExt;
      xmlAttr *attr;

      bool parsed;
      if (auto *codes8 = dynamic_cast<CIccTagUInt8*>(pTag))
        parsed = icParseTintCodes(pNode->children, *codes8, parseStr);
      else if (auto *codes16 = dynamic_cast<CIccTagUInt16*>(pTag))
        parsed = icParseTintCodes(pNode->children, *codes16, parseStr);
      else
        parsed = pXmlTag->ParseXml(pNode->children, parseStr);
      if (parsed) {
        // sscanf("%u") kept the leading digits of "7x" (#2839).
        if ((attr=icXmlFindAttr(pNode, "reserved")) &&
            !icXmlParseU32(icXmlAttrValue(attr), pTag->m_nReserved)) {
          parseStr += "Invalid tint array reserved\n";
          delete pTag;
          return false;
        }
        auto *array = static_cast<CIccTagNumArray*>(pTag);
        if (const char *error = GetArrayEncodingError(array)) {
          parseStr += error;
          delete pTag;
          return false;
        }
        SetArray(array);
      }
      else {
        parseStr += "Unable to Parse \"";
        parseStr += info.GetTagTypeSigName(sigType);
        parseStr += "\" (";
        parseStr += nodeName;
        parseStr += ") Tint Tag\n";
        delete pTag;
        return false;
      }
    }
    else {
      parseStr += "Invalid tag extension for \"";
      parseStr += info.GetTagTypeSigName(sigType);
      parseStr += "\" (";
      parseStr += nodeName;
      parseStr += ") Tint Tag\n";
      delete pTag;
      return false;
    }
  }
  else {
    parseStr += "Tint Array missing tint values\n";
    return false;
  }
  return true;
}


CIccToneMapFunc* CIccXmlToneMapFunc::NewCopy() const
{
  CIccToneMapFunc* rv = new (std::nothrow) CIccXmlToneMapFunc();

  if (rv)
    *rv = *this;

  return rv;
}

bool CIccXmlToneMapFunc::ToXml(std::string& xml, std::string blanks /* = "" */)
{
  const size_t lineSize = 256;
  char line[lineSize];

  snprintf(line, lineSize, "<ToneMapFunction FunctionType=\"%d\"", m_nFunctionType);
  xml += blanks + line;

  if (m_nReserved) {
    // Same u32-printed-as-signed defect the Formula Segment writer had: the
    // (unsigned int) cast states the intent but "%d" ignores it, so bit 31
    // came back out negative.  See CIccFormulaCurveSegmentXml::ToXml above.
    snprintf(line, lineSize, " Reserved=\"%u\"", (unsigned int) m_nReserved);
    xml += line;
  }
  if (m_nReserved2) {
    // icUInt16Number: promotes to a non-negative int, so "%d" is safe here.
    snprintf(line, lineSize, " Reserved2=\"%d\"", m_nReserved2);
    xml += line;
  }
  xml += ">\n";

  CIccFloatArray::DumpArray(xml, blanks + "  ", m_params, m_nParameters, icConvertFloat, 8);

  xml += blanks + "</ToneMapFunction>\n";

  return true;

}

bool CIccXmlToneMapFunc::ParseXml(xmlNode* pNode, std::string& parseStr)
{
  xmlAttr* funcType = icXmlFindAttr(pNode, "FunctionType");

  if (!funcType) {
    parseStr += "Bad FunctionType in Tone Map Function\n";
    return false;
  }

  // FunctionType="-143" reached this icUInt16Number as 65393 (#1954), and the
  // same wrap let FunctionType="65536" arrive as 0 -- a supported type -- so
  // the switch below could not tell a malformed document from a valid one.
  //
  // Note the "0" default added to Reserved2: this call site, unlike its
  // Formula Segment counterpart, relied on icXmlAttrValue() returning "" for
  // an absent attribute and atoi("") yielding 0.  icXmlParseU16 rejects the
  // empty string, so the default has to be spelled out here or every tone map
  // function that omits Reserved2 -- which is all of them in the corpus --
  // would stop parsing.
  if (!icXmlParseU16(icXmlAttrValue(pNode, "Reserved2", "0"), m_nReserved2)) {
    parseStr += "Invalid Reserved2 in Tone Map Function\n";
    return false;
  }
  // ToXml() writes Reserved when it is non-zero, but nothing read it back, so
  // an ICC -> XML -> ICC cycle dropped it while Reserved2 survived.  The
  // element's own Reserved is unaffected: IccTagXml.cpp parses that generically
  // for every MPE element.  Same "0" default as above (#2621).
  if (!icXmlParseU32(icXmlAttrValue(pNode, "Reserved", "0"), m_nReserved)) {
    parseStr += "Invalid Reserved in Tone Map Function\n";
    return false;
  }
  if (!icXmlParseU16(icXmlAttrValue(funcType), m_nFunctionType)) {
    parseStr += "Invalid FunctionType in Tone Map Function\n";
    return false;
  }

  switch (m_nFunctionType) {
  case 0x0000:
    m_nParameters = 3;
    break;

  default:
    parseStr += "Unsupported FunctionType value in Tone Map Function\n";
    return false;
  }

  CIccFloatArray args;

  // ParseArray() returns false for an empty or whitespace-only element, which
  // is what <ToneMapFunction FunctionType="0"/> gives: the most common
  // malformed spelling was the one left without a diagnostic when the short
  // list below was given one (#2609).
  // The array reader also refuses a non-finite, malformed or out-of-range
  // value (#2884), which is why no finiteness check follows: "nan" used to
  // arrive here as a real NaN and needed one (#2619).
  if (!args.ParseArray(pNode->children)) {
    parseStr += "Missing, non-finite or malformed parameter in Tone Map Function\n";
    return false;
  }

  if (args.GetSize() < m_nParameters) {
    parseStr += "Too few parameters in Tone Map Function\n";
    return false;
  }

  free(m_params);

  if (m_nParameters) {
    m_params = (icFloatNumber*)malloc(m_nParameters * sizeof(icFloatNumber));
    if (!m_params)
      return false;

    memcpy(m_params, args.GetBuf(), m_nParameters * sizeof(icFloatNumber));
  }
  else
    m_params = NULL;

  return true;
}


bool CIccMpeXmlToneMap::ToXml(std::string& xml, std::string blanks/* = ""*/)
{
  const size_t bufSize = 128;
  char buf[bufSize], line[bufSize];
  snprintf(buf, bufSize, "<ToneMapElement InputChannels=\"%d\" OutputChannels=\"%d\"", NumInputChannels(), NumOutputChannels());
  xml += blanks + buf;

  if (m_nReserved) {
    snprintf(buf, bufSize, " Reserved=\"%u\"", (unsigned int) m_nReserved);
    xml += buf;
  }
  xml += ">\n";

  if (m_pLumCurve) {
    xml += blanks + "  <LuminanceCurve>\n";
    if (!ToXmlCurve(xml, blanks + "  ", m_pLumCurve))
      return false;
    xml += blanks + "  </LuminanceCurve>\n";
  }

  if (m_pToneFuncs) {
    xml += blanks + "  <ToneMapFunctions>\n";
    int i, j;
    for (i = 0; i < NumOutputChannels(); i++) {
      if (m_pToneFuncs[i] && !strcmp(m_pToneFuncs[i]->GetClassName(), "CIccXmlToneMapFunc")) {
        CIccXmlToneMapFunc* pFunc = (CIccXmlToneMapFunc*)m_pToneFuncs[i];

        //check for duplicate curves
        for (j = 0; j < i; j++) {
          if (m_pToneFuncs[i] == m_pToneFuncs[j])
            break;
        }

        //handle case of duplicate curve
        if (j < i) {
          snprintf(line, bufSize, "<DuplicateFunction Index=\"%d\"/>\n", j);
          xml += blanks + "    ";
          xml += line;
        }
        else if (!pFunc->ToXml(xml, blanks + "    "))
          return false;
      }
      else
        return false;
    }
    xml += blanks + "  </ToneMapFunctions>\n";
  }

  xml += blanks + "</ToneMapElement>\n";

  return true;
}


bool CIccMpeXmlToneMap::ParseXml(xmlNode* pNode, std::string& parseStr)
{
  icUInt16Number nInputChannels = 0, nOutputChannels = 0;
  if (!icXmlParseChannels(pNode, nInputChannels, nOutputChannels,
                          "ToneMapElement", parseStr)) {
    return false;
  }

  if (nInputChannels!=nOutputChannels+1) {
    parseStr += "Invalid InputChannels or OutputChannels In ToneMapElement\n";
    return false;
  }
  m_nInputChannels = nInputChannels;

  SetNumOutputChannels(nOutputChannels);

  if (!m_pToneFuncs) {
    parseStr += "Unable to allocate ToneMapFunctions\n";
    return false;
  }
  
  xmlNode* pSubNode = icXmlFindNode(pNode->children, "LuminanceCurve");

  if (pSubNode) {
    xmlNode* pCurveNode;
    for (pCurveNode = pSubNode->children; pCurveNode && pCurveNode->type != XML_ELEMENT_NODE; pCurveNode = pCurveNode->next);
    m_pLumCurve = ParseXmlCurve(pCurveNode, parseStr);
    if (!m_pLumCurve) {
      parseStr += "Unable to parse Luminance Curve\n";
      return false;
    }
  }
  else {
    parseStr += "Missing Luminance Curve\n";
    return false;
  }

  pSubNode = icXmlFindNode(pNode->children, "ToneMapFunctions");

  if (pSubNode) {
    xmlNode* pTfNode;
    int nIndex = 0;
    for (pTfNode = pSubNode->children, nIndex = 0;
      pTfNode;
      pTfNode = pTfNode->next) {
      if (pTfNode->type == XML_ELEMENT_NODE) {
        if (nIndex >= nOutputChannels) {
          parseStr += "Too many ToneFunctions\n";
          return false;
        }
        else if (!strcmp((const char*)pTfNode->name, "DuplicateFunction")) {
          const char* attr = icXmlAttrValue(pTfNode, "Index", NULL);

          if (attr) {
            icUInt32Number nCopyIndex = 0;
            if (icXmlParseU32(attr, nCopyIndex) && nCopyIndex < (icUInt32Number)nIndex) {
              // Insert() fills the next slot by m_nFunc, which a duplicate used to
              // leave where it was: a ToneMapFunction after a DuplicateFunction
              // overwrote the duplicate's channel and left the last one NULL.
              m_pToneFuncs[m_nFunc] = m_pToneFuncs[nCopyIndex];
              m_nFunc++;
              nIndex++;
            }
            else {
              parseStr += "Invalid index for duplicate ToneMapFunction\n";
              return false;
            }
          }
          else {
            parseStr += "Missing index for duplicate ToneMapFunction\n";
            return false;
          }
        }
        else if (!strcmp((const char*)pTfNode->name, "ToneMapFunction")) {
          CIccXmlToneMapFunc* pFunc = new CIccXmlToneMapFunc();

          if (!pFunc->ParseXml(pTfNode, parseStr)) {
            delete pFunc;
            return false;
          }
          if (!Insert(pFunc)) {
            delete pFunc;
            parseStr += "Too many ToneMapFunctions\n";
            return false;
          }
          nIndex++;
        }
        else {
          parseStr += std::string("Unknown Tone Map Function '") + (const char*)pTfNode->name + "'\n";
          return false;
        }
      }
    }
    if (nIndex < m_nOutputChannels) {
      parseStr += "Missing ToneMap Functions\n";
      return false;
    }
  }
  else {
    // An element with no container at all parsed with every function left
    // NULL, which only Validate() went on to refuse.  #2609.
    parseStr += "Missing ToneMapFunctions in ToneMapElement\n";
    return false;
  }

  return true;
}

extern CIccCLUT *icCLutFromXml(xmlNode *pNode, int nIn, int nOut, icConvertType nType, std::string &parseStr);

bool CIccMpeXmlCLUT::ToXml(std::string &xml, std::string blanks/* = ""*/)
{
  const size_t bufSize = 256;
  char attrs[bufSize];

  if (m_nReserved) {
    snprintf(attrs, bufSize, " InputChannels=\"%d\" OutputChannels=\"%d\" Reserved=\"%u\"", NumInputChannels(), NumOutputChannels(), (unsigned int) m_nReserved);
  }
  else {
    snprintf(attrs, bufSize, " InputChannels=\"%d\" OutputChannels=\"%d\"", NumInputChannels(), NumOutputChannels());
  }

  return icCLUTToXml(xml, m_pCLUT, icConvertFloat, blanks, true, attrs, "CLutElement");
}

bool CIccMpeXmlCLUT::ParseXml(xmlNode *pNode, std::string &parseStr)
{
  if (!icXmlParseChannels(pNode, m_nInputChannels, m_nOutputChannels,
                          "CLutElement", parseStr)) {
    return false;
  }

  CIccCLUT *pCLut = icCLutFromXml(pNode, m_nInputChannels, m_nOutputChannels, icConvertFloat, parseStr);
  if (pCLut) {
    SetCLUT(pCLut);
    if (m_pCLUT)
      return true;
  }

  return false;
}

bool CIccMpeXmlExtCLUT::ToXml(std::string &xml, std::string blanks/* = ""*/)
{
  const size_t bufSize = 256;
  char attrs[bufSize];
  std::string reserved;

  if (m_nReserved) {
    snprintf(attrs, bufSize, " Reserved=\"%u\"", (unsigned int) m_nReserved);
    reserved = attrs;
  }

  if (m_nReserved2) {
    snprintf(attrs, bufSize, " Reserved2=\"%u\"", m_nReserved2);
    reserved += attrs;
  }

  snprintf(attrs, bufSize, " InputChannels=\"%d\" OutputChannels=\"%d\"%s StorageType=\"%d\"", NumInputChannels(), NumOutputChannels(), reserved.c_str(), m_storageType);

  return icCLUTToXml(xml, m_pCLUT, icConvertFloat, blanks, true, attrs, "ExtCLutElement");
}

bool CIccMpeXmlExtCLUT::ParseXml(xmlNode *pNode, std::string &parseStr)
{
  // Both members are icUInt16Number; StorageType went through an explicit cast
  // and Reserved2 through an implicit one, but each wrapped a negative or
  // oversized attribute into a different value rather than refusing it (#1931).
  if (!icXmlParseU16(icXmlAttrValue(pNode, "StorageType", "0"), m_storageType)) {
    parseStr += "Invalid StorageType in ExtCLutElement\n";
    return false;
  }
  if (!icXmlParseU16(icXmlAttrValue(pNode, "Reserved2", "0"), m_nReserved2)) {
    parseStr += "Invalid Reserved2 in ExtCLutElement\n";
    return false;
  }

  if (!icXmlParseChannels(pNode, m_nInputChannels, m_nOutputChannels,
                          "ExtCLutElement", parseStr)) {
    return false;
  }

  CIccCLUT *pCLut = icCLutFromXml(pNode, m_nInputChannels, m_nOutputChannels, icConvertFloat, parseStr);
  if (pCLut) {
    SetCLUT(pCLut);
    if (m_pCLUT)
      return true;
  }

  return false;
}

bool CIccMpeXmlBAcs::ToXml(std::string &xml, std::string blanks/* = ""*/)
{
  const size_t bufSize = 256;
  char line[bufSize*2];
  char buf[bufSize/2];
  std::string fix;

  // The BAcs signature is legitimately zero -- IccProfLib names that value
  // icSigAcsZero.  icGetSigStr(0) renders zero as the literal text "NULL", which
  // is a display convention; ParseXml() below inverts the attribute through
  // icXmlStrToSig() -> icGetSigVal(), and icGetSigVal("NULL") packs the ASCII
  // bytes into 0x4E554C4C.  Writing "NULL" would therefore turn an icSigAcsZero
  // element into a bogus one on round trip (#1843).  Emit an empty attribute for
  // zero: icXmlAttrValue() hands the empty string to icGetSigVal(), which
  // returns 0.
  snprintf(line, bufSize*2, "<BAcsElement InputChannels=\"%d\" OutputChannels=\"%d\" Signature=\"%s\"", NumInputChannels(), NumOutputChannels(),
                m_signature ? icFixXml(fix, icGetSigStr(buf, bufSize/2, m_signature)) : "");
  xml += blanks + line;

  if (m_nReserved) {
    snprintf(line, bufSize, " Reserved=\"%u\"", (unsigned int) m_nReserved);
    xml += line;
  }

  if (m_pData && m_nDataSize) {
    xml += ">\n";
  
    icXmlDumpHexData(xml, blanks+"  ", m_pData, m_nDataSize);

    xml += blanks + "</BAcsElement>\n";
  }
  else {
    xml += "/>\n";
  }

  return true;
}


bool CIccMpeXmlBAcs::ParseXml(xmlNode *pNode, std::string &parseStr)
{
  if (!icXmlParseChannels(pNode, m_nInputChannels, m_nOutputChannels,
                          "BAcsElement", parseStr)) {
    return false;
  }

  m_signature = icXmlStrToSig(icXmlAttrValue(pNode, "Signature"));

  // AllocData() is called unconditionally, the no-data case included.  The old
  // shape only called it inside "if (nSize)", so parsing into an element that
  // already held data, from a node carrying none, left the OLD buffer and the
  // OLD size in place -- the element would then write out a payload its XML
  // never asked for.  Every in-tree caller builds a fresh object per element
  // (IccTagXml.cpp), so this is reachability-by-reuse rather than a live defect
  // today; it is fixed because ParseXml() reads as though it fully defines the
  // element, and the next caller to reuse one is entitled to that (#2181).
  icUInt32Number nSize = 0;
  if (pNode->children && pNode->children->type == XML_TEXT_NODE && pNode->children->content) {
    if (!icXmlValidHexData((const char*)pNode->children->content)) {
      parseStr += "Malformed hex in ACS element data\n";
      return false;
    }
    nSize = icXmlGetHexDataSize((const char*)pNode->children->content);
  }

  if (!AllocData(nSize))
    return false;

  if (nSize)
    icXmlGetHexData(m_pData, (const char *)pNode->children->content, nSize);

  return true;
}


bool CIccMpeXmlEAcs::ToXml(std::string &xml, std::string blanks/* = ""*/)
{
  const size_t bufSize = 256;
  char line[bufSize*2];
  char buf[bufSize/2];
  std::string fix;

  // Guard the zero case exactly as in CIccMpeXmlBAcs::ToXml above -- icSigAcsZero
  // must not be written as the text "NULL", which reparses to 0x4E554C4C.
  snprintf(line, bufSize*2, "<EAcsElement InputChannels=\"%d\" OutputChannels=\"%d\" Signature=\"%s\"", NumInputChannels(), NumOutputChannels(),
    m_signature ? icFixXml(fix, icGetSigStr(buf, bufSize/2, m_signature)) : "");
  xml += blanks + line;

  if (m_nReserved) {
    snprintf(line, bufSize, " Reserved=\"%u\"", (unsigned int) m_nReserved);
    xml += line;
  }

  if (m_pData && m_nDataSize) {
    xml += ">\n";
    icXmlDumpHexData(xml, blanks+"  ", m_pData, m_nDataSize);
    xml += blanks + "</EAcsElement>\n";
  }
  else {
    xml += "/>\n";
  }

  return true;
}


bool CIccMpeXmlEAcs::ParseXml(xmlNode *pNode, std::string &parseStr)
{
  if (!icXmlParseChannels(pNode, m_nInputChannels, m_nOutputChannels,
                          "EAcsElement", parseStr)) {
    return false;
  }

  m_signature = icXmlStrToSig(icXmlAttrValue(pNode, "Signature"));

  // AllocData() is called unconditionally, the no-data case included.  The old
  // shape only called it inside "if (nSize)", so parsing into an element that
  // already held data, from a node carrying none, left the OLD buffer and the
  // OLD size in place -- the element would then write out a payload its XML
  // never asked for.  Every in-tree caller builds a fresh object per element
  // (IccTagXml.cpp), so this is reachability-by-reuse rather than a live defect
  // today; it is fixed because ParseXml() reads as though it fully defines the
  // element, and the next caller to reuse one is entitled to that (#2181).
  icUInt32Number nSize = 0;
  if (pNode->children && pNode->children->type == XML_TEXT_NODE && pNode->children->content) {
    if (!icXmlValidHexData((const char*)pNode->children->content)) {
      parseStr += "Malformed hex in ACS element data\n";
      return false;
    }
    nSize = icXmlGetHexDataSize((const char*)pNode->children->content);
  }

  if (!AllocData(nSize))
    return false;

  if (nSize)
    icXmlGetHexData(m_pData, (const char *)pNode->children->content, nSize);

  return true;
}

static bool icXmlDumpColorAppearanceParams(std::string &xml, std::string blanks, CIccCamConverter *pCam)
{
  const size_t lineSize = 256;
  char line[lineSize];
  icFloatNumber xyz[3];

  xml += blanks + "<ColorAppearanceParams>\n";
  
  pCam->GetParameter_WhitePoint(&xyz[0]);
  snprintf(line, lineSize, "  <XYZNumber X=\"" icXmlFloatFmt "\" Y=\"" icXmlFloatFmt "\" Z=\"" icXmlFloatFmt "\"/>", xyz[0], xyz[1], xyz[2]);

  xml += blanks + " <WhitePoint>\n";
  xml += blanks + line;
  xml += blanks + " </WhitePoint>\n";
  
  snprintf(line, lineSize, " <Luminance>" icXmlFloatFmt "</Luminance>\n", pCam->GetParameter_La());
  xml += blanks + line;

  snprintf(line, lineSize, " <BackgroundLuminance>" icXmlFloatFmt "</BackgroundLuminance>\n", pCam->GetParameter_Yb());
  xml += blanks + line;

  snprintf(line, lineSize, " <ImpactSurround>" icXmlFloatFmt "</ImpactSurround>\n", pCam->GetParameter_C());
  xml += blanks + line;

  snprintf(line, lineSize, " <ChromaticInductionFactor>" icXmlFloatFmt "</ChromaticInductionFactor>\n", pCam->GetParameter_Nc());
  xml += blanks + line;

  snprintf(line, lineSize, " <AdaptationFactor>" icXmlFloatFmt "</AdaptationFactor>\n", pCam->GetParameter_F());
  xml += blanks + line;

  xml += "</ColorAppearanceParams>\n";

  return true;
}

static bool icXmlParseColorAppearanceParams(xmlNode *pNode, std::string &parseStr, CIccCamConverter *pCam)
{
   xmlNode *pChild = icXmlFindNode(pNode, "WhitePoint");
   if (!pChild) {
     parseStr += "Unable to find CAM Whitepoint\n";
     return false;
   }

   xmlNode *xyzNode = icXmlFindNode(pChild->children, "XYZNumber");

   if (!xyzNode) {
     parseStr += "Unable to find valid CAM WhitePoint XYZ\n";
     return false;
   }

   xmlAttr *x = icXmlFindAttr(xyzNode, "X");
   xmlAttr *y = icXmlFindAttr(xyzNode, "Y");
   xmlAttr *z = icXmlFindAttr(xyzNode, "Z");

   icFloatNumber xyz[3];
   if (!x || !y || !z ||
       !icXmlParseFloat(icXmlAttrValue(x), xyz[0]) ||
       !icXmlParseFloat(icXmlAttrValue(y), xyz[1]) ||
       !icXmlParseFloat(icXmlAttrValue(z), xyz[2])) {
     parseStr += "Invalid CAM WhitePoint XYZNumber\n";
     return false;
   }
   pCam->SetParameter_WhitePoint(&xyz[0]);

   pChild = icXmlFindNode(pNode, "Luminance");
   if (!pChild || !pChild->children || !pChild->children->content) {
     parseStr += "Invalid CAM Luminance\n";
     return false;
   }
   // Element text, so icXmlParseFloat's whitespace allowance matters here:
   // pretty-printed "<Luminance>\n  20\n</Luminance>" must still load.
   icFloatNumber camValue = 0;
   if (!icXmlParseFloat((const char*)pChild->children->content, camValue)) {
     parseStr += "Invalid CAM Luminance\n";
     return false;
   }
   pCam->SetParameter_La(camValue);

   pChild = icXmlFindNode(pNode, "BackgroundLuminance");
   if (!pChild || !pChild->children || !pChild->children->content) {
     parseStr += "Invalid CAM Luminance\n";
     return false;
   }
   if (!icXmlParseFloat((const char*)pChild->children->content, camValue)) {
     parseStr += "Invalid CAM BackgroundLuminance\n";
     return false;
   }
   pCam->SetParameter_Yb(camValue);

   pChild = icXmlFindNode(pNode, "ImpactSurround");
   if (!pChild || !pChild->children || !pChild->children->content) {
     parseStr += "Invalid CAM ImpactSurround\n";
     return false;
   }
   icFloatNumber impactSurround = 0;
   if (!icXmlParseFloat((const char*)pChild->children->content, impactSurround) ||
       impactSurround < 0.0f || impactSurround > 1.0f) {
     parseStr += "CAM ImpactSurround must be in [0.0, 1.0]\n";
     return false;
   }
   pCam->SetParameter_C(impactSurround);

   pChild = icXmlFindNode(pNode, "ChromaticInductionFactor");
   if (!pChild || !pChild->children || !pChild->children->content) {
     parseStr += "Invalid CAM ChromaticInductionFactor\n";
     return false;
   }
   if (!icXmlParseFloat((const char*)pChild->children->content, camValue)) {
     parseStr += "Invalid CAM ChromaticInductionFactor\n";
     return false;
   }
   pCam->SetParameter_Nc(camValue);

   pChild = icXmlFindNode(pNode, "AdaptationFactor");
   if (!pChild || !pChild->children || !pChild->children->content) {
     parseStr += "Invalid CAM AdaptationFactor\n";
     return false;
   }
   if (!icXmlParseFloat((const char*)pChild->children->content, camValue)) {
     parseStr += "Invalid CAM AdaptationFactor\n";
     return false;
   }
   pCam->SetParameter_F(camValue);

   return true;
}

bool CIccMpeXmlJabToXYZ::ToXml(std::string &xml, std::string blanks/* = ""*/)
{
  const size_t lineSize = 256;
  char line[lineSize];

  snprintf(line, lineSize, "<JabToXYZElement InputChannels=\"%d\" OutputChannels=\"%d\"" , NumInputChannels(), NumOutputChannels());
  xml += blanks + line;

  if (m_nReserved) {
    snprintf(line, lineSize, " Reserved=\"%u\"", (unsigned int) m_nReserved);
    xml += line;
  }
  xml += ">\n";

  if (m_pCAM) {
    icXmlDumpColorAppearanceParams(xml, blanks+"  ", m_pCAM);
    xml += blanks + "</JabToXYZElement>\n";
  }

  return true;
}


bool CIccMpeXmlJabToXYZ::ParseXml(xmlNode *pNode, std::string &parseStr)
{
  if (!icXmlParseChannels(pNode, m_nInputChannels, m_nOutputChannels,
                          "JabToXYZElement", parseStr)) {
    return false;
  }

  if (m_nInputChannels!=3 || m_nOutputChannels!=3) {
    parseStr += "Invalid InputChannels or OutputChannels In JabToXYZElement\n";
    return false;
  }
  xmlNode *pChild = icXmlFindNode(pNode->children, "ColorAppearanceParams");

  if (pChild) {
    CIccCamConverter *pCAM = new CIccCamConverter();

    if (!icXmlParseColorAppearanceParams(pChild->children, parseStr, pCAM)) {
      delete pCAM;
      return false;
    }

    SetCAM(pCAM);
  }
  else {
    parseStr += "Unable to find ColorAppearanceParams\n";
    return false;
  }

  return true;
}

bool CIccMpeXmlXYZToJab::ToXml(std::string &xml, std::string blanks/* = ""*/)
{
  const size_t lineSize = 256;
  char line[lineSize];

  snprintf(line, lineSize, "<XYZToJabElement InputChannels=\"%d\" OutputChannels=\"%d\"" , NumInputChannels(), NumOutputChannels());
    xml += blanks + line;

  if (m_nReserved) {
    snprintf(line, lineSize, " Reserved=\"%u\"", (unsigned int) m_nReserved);
    xml += line;
  }
  xml += ">\n";

  if (m_pCAM) {
    icXmlDumpColorAppearanceParams(xml, blanks+"  ", m_pCAM);
    xml += blanks + "</XYZToJabElement>\n";
  }

  return true;
}


bool CIccMpeXmlXYZToJab::ParseXml(xmlNode *pNode, std::string &parseStr)
{
  if (!icXmlParseChannels(pNode, m_nInputChannels, m_nOutputChannels,
                          "XYZToJabElement", parseStr)) {
    return false;
  }

  if (m_nInputChannels!=3 || m_nOutputChannels!=3) {
    parseStr += "Invalid InputChannels or OutputChannels In XYZToJabElement\n";
    return false;
  }
  xmlNode *pChild = icXmlFindNode(pNode->children, "ColorAppearanceParams");

  if (pChild) {
    CIccCamConverter *pCAM = new CIccCamConverter();

    if (!icXmlParseColorAppearanceParams(pChild->children, parseStr, pCAM)) {
      delete pCAM;
      return false;
    }

    SetCAM(pCAM);
  }
  else {
    parseStr += "Unable to find ColorAppearanceParams\n";
    return false;
  }

  return true;
}


bool CIccMpeXmlCalculator::ToXml(std::string &xml, std::string blanks/* = ""*/)
{
  const size_t lineSize = 256;
  char line[lineSize];
  std::string blanks2 = blanks + "  ";

  snprintf(line, lineSize, "<CalculatorElement InputChannels=\"%d\" OutputChannels=\"%d\"", NumInputChannels(), NumOutputChannels());
  xml += blanks + line;

  if (m_nReserved) {
    snprintf(line, lineSize, " Reserved=\"%u\"", (unsigned int) m_nReserved);
    xml += line;
  }
  xml += ">\n";

  // ICC.2:2023 Table 85b calculatorLimits, written only when the element has one.
  if (m_bHasLimits) {
    snprintf(line, lineSize, "<CalculatorLimits MaxStackSize=\"%u\" MaxTempChannels=\"%u\" MaxOperations=\"%u\"/>\n",
             (unsigned int)m_nMaxStackSize, (unsigned int)m_nMaxTempChannels, (unsigned int)m_nMaxOperations);
    xml += blanks2 + line;
  }

  int i;

  // CWE-400/CWE-834: the walk below iterates m_nSubElem over m_SubElem[].
  // CIccMpeCalculator::Read() caps m_nSubElem at the shared MAX_CALC_ELEMENTS cap
  // (IccMpeCalc.h, reached here via IccMpeXml.h) and sizes m_SubElem[] to match,
  // so on a valid element the walk never exceeds the allocation. Reject the same
  // bound with the same ">=" boundary used on load, so a corrupted count can't
  // drive an unbounded serialization walk.
  if (m_nSubElem >= MAX_CALC_ELEMENTS)
    return false;

  if (m_SubElem && m_nSubElem) {
    xml += blanks2 + "<SubElements>\n";
    // Mirror the MAX_CALC_ELEMENTS bound (rejected above) inline so the walk has an
    // explicit cap at the point of iteration; a valid count is strictly less.
    for (i=0; i<(int)m_nSubElem && i<(int)MAX_CALC_ELEMENTS; i++) {
      if (m_SubElem[i]) {
        IIccExtensionMpe *pExt = m_SubElem[i]->GetExtension();
        if (pExt && !strcmp(pExt->GetExtClassName(), "CIccMpeXml")) {
          CIccMpeXml *pMpe = (CIccMpeXml*)pExt;
          // A sub-element that fails has already appended its opening markup,
          // so carrying on would emit a document with an unclosed element.
          if (!pMpe->ToXml(xml, blanks2+"  "))
            return false;
        }
        else {
          return false;
        }
      }
      else {
        return false;
      }
    }
    xml += blanks2 + "</SubElements>\n";
  }

  if (m_calcFunc) {
    std::string desc;

    xml += blanks2 + "<MainFunction>\n";

    m_calcFunc->Describe(desc, 100, (int)blanks2.size()+2);

    // A variable's name can hold markup characters. icFixXml() would also write
    // every line break as a reference.
    for (char c : desc) {
      if (c == '&')
        xml += "&amp;";
      else if (c == '<')
        xml += "&lt;";
      else if (c == '>')
        xml += "&gt;";
      else
        xml += c;
    }

    xml+= blanks2 + "</MainFunction>\n";
  }

  xml += blanks + "</CalculatorElement>\n";
  return true;
}

bool CIccMpeXmlCalculator::validNameChar(char c, bool bFirst)
{
  if (bFirst && !((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c == '_')))
    return false;
  else if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || (c == '_')))
    return false;

  return true;
}

bool CIccMpeXmlCalculator::validName(const char *szName)
{
  const char *ptr;
  if (!szName || !*szName) {
    return false;
  }

  for (ptr = szName; *ptr; ptr++) {
    if (!validNameChar(*ptr, ptr == szName))
      return false;
  }

  return true;
}

// Import files open on this thread. A sub-element of an imported file can be a
// calculator with imports of its own, so the limits on the two nestings multiplied
// when each calculator counted its imports from zero.
static thread_local icUInt32Number s_nImportDepth = 0;

// Calculators being parsed on this thread, each a sub-element of the one before.
static thread_local int s_xmlCalcDepth = 0;

// Macro text expanded for the outermost of them so far.
static thread_local size_t s_nMacroText = 0;

// Import files read for one outermost calculator and all those inside it. Files that each import two more
// double the work at every level, and small ones hardly count against a size limit.
static thread_local icUInt32Number s_nImportFiles = 0;
static const icUInt32Number kMaxImportFiles = 4096;

// Bytes of those files, together at most what one file may have.
static thread_local unsigned long long s_nImportBytes = 0;

namespace {
struct CIccImportDepth {
  explicit CIccImportDepth(icUInt32Number nDepth) : m_nSaved(s_nImportDepth) { s_nImportDepth = nDepth; }
  ~CIccImportDepth() { s_nImportDepth = m_nSaved; }
  icUInt32Number m_nSaved;
};
}

bool CIccMpeXmlCalculator::ParseImport(xmlNode *pNode, std::string importPath, std::string &parseStr, icUInt32Number nDepth)
{
  xmlNode *pChild, *pNext;
  xmlAttr *attr;

  if (!nDepth && s_xmlCalcDepth <= 1) {
    s_nImportFiles = 0;
    s_nImportBytes = 0;
  }

  pChild = icXmlFindNode(pNode->children, "Imports");
  if (pChild) {
    for (pNext = pChild->children; pNext; pNext = pNext->next) {
      if (pNext->type == XML_ELEMENT_NODE) {
        if (!strcmp((icChar*)pNext->name, "Import")) {
          if ((attr = icXmlFindAttr(pNext, "Filename"))) {
            std::string file = icXmlAttrValue(attr);
            xmlDoc *doc = NULL;
            xmlNode *root_element = NULL;

            // Gate behind the same allow-file-includes flag and path
            // sanitizer used by IccXmlSafeOpenFileIO so that
            // <Import Filename="..."> cannot be used as a file-read
            // primitive when the library is in its default-off state.
            if (!IccXmlGetAllowFileIncludes() || !IccXmlIsPathSafe(file.c_str())) {
              parseStr += "File includes disabled or path rejected for import '";
              parseStr += file;
              parseStr += "' (file includes may be disabled or path rejected as unsafe)\n";
              return false;
            }

            std::string look = "*";
            look += file;
            look += "*";

            if (strstr(importPath.c_str(), look.c_str())) {
              //Already imported this file
              continue;
            }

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

            CIccFileIO io;
            if (io.Open(file.c_str(), "r")) {
              s_nImportBytes += io.GetLength();
              io.Close();
            }
            if (s_nImportBytes > icXmlMaxTextFileBytes) {
              parseStr += "Calculator import files hold more than " +
                          std::to_string(icXmlMaxTextFileBytes) + " bytes\n";
              return false;
            }

            /* Parse the file and get the DOM. See IccProfileXml.cpp for the
             * rationale for still avoiding XML_PARSE_HUGE and XML_PARSE_NOENT,
             * and icXmlReadFileBounded for why an imported document is read
             * into a buffer and bounded rather than streamed - this matches
             * the main LoadXml entry point.
             */
            doc = icXmlReadFileBounded(file.c_str(), XML_PARSE_NONET, &parseStr);

            if (doc == NULL) {
              parseStr += "Unable to import '";
              parseStr += file;
              parseStr += '\n';
              return false;
            }

            /*Get the root element node */
            root_element = xmlDocGetRootElement(doc);
            if (strcmp((icChar*)root_element->name, "IccCalcImport")) {
              /* #1999: the import loop owns doc from the read above until the
               * xmlFreeDoc below, so rejecting the file here has to release
               * it first - this return used to drop the document, leaking a
               * whole parsed DOM per malformed import. */
              xmlFreeDoc(doc);
              parseStr += "Invalid calc element import file '" + file + "'\n";
              return false;
            }

            // Known gap, for a later change: cycles are caught only along the
            // current path (importPath), not across siblings.  A file reached
            // through two sibling imports is parsed twice, and now that a nested
            // failure stops the load, its second set of declarations is refused
            // as duplicates.  A set of files already imported into this calculator
            // would address it.
            CIccImportDepth importDepth(nDepth+1);
            if (!ParseImport(root_element, importPath+file+"*", parseStr, nDepth+1)) {
              xmlFreeDoc(doc);
              return false;
            }

            xmlFreeDoc(doc);
          }
          else {
            parseStr += "Missing import file specifier\n";
            return false;
          }
        }
        else {
          parseStr += "Invalid import specifier\n";
          return false;
        }
      }
    }
  }

  pChild = icXmlFindNode(pNode->children, "Variables");
  if (pChild) {
    for (pNext = pChild->children; pNext; pNext = pNext->next) {
      if (pNext->type == XML_ELEMENT_NODE) {
        if (!strcmp((icChar*)pNext->name, "Declare")) {
          if ((attr = icXmlFindAttr(pNext, "Name"))) {
            std::string name = icXmlAttrValue(attr);
            if (!validName(name.c_str())) {
              // A name that fails validName() can hold anything, CR, LF and escape
              // sequences included, and the report reaches a console or log (#2851, #2852).
              parseStr += "Invalid calc element variable name '" + icSanitizeConsoleText(name) + "'\n";
              return false;
            }

            TempDeclVarMap::iterator v = m_declVarMap.find(name);
            if (v != m_declVarMap.end()) {
              parseStr += "Calc element variable '" + name + "' was previously declared\n";
              return false;
            }
            int offset = -1;
            icUInt16Number size = 1;

            if ((attr = icXmlFindAttr(pNext, "Position"))) {
              icUInt32Number nPosition = 0;
              if (!icXmlParseU32(icXmlAttrValue(attr), nPosition,
                                 (icUInt32Number)(std::numeric_limits<int>::max)())) {
                parseStr += "Invalid Position in calculator variable declaration\n";
                return false;
              }
              offset = (int)nPosition;
              if (offset && importPath != "*") {
                parseStr += "Position cannot be specified for imported variables";
                return false;
              }
            }
            // `offset` above stays a signed int: CIccTempDeclVar stores it in an
            // `int m_pos` whose -1 means "no position given", which no document
            // can select -- Position is parsed as a non-negative int (#2548).
            // `size` is the icUInt16Number, and it is the one that wrapped --
            // Size="-1" became 65535 and was accepted as a 65535-element
            // declaration rather than rejected (#1931).
            if ((attr = icXmlFindAttr(pNext, "Size"))) {
              if (!icXmlParseU16(icXmlAttrValue(attr), size)) {
                parseStr += "Invalid Size in calculator variable declaration\n";
                return false;
              }
            }
            if (size < 1) size = 1;

            CIccTempDeclVar var = CIccTempDeclVar(name, offset, size);
            if (pNext->children && pNext->children->content) {
              CIccFuncTokenizer parse((icChar*)pNext->children->content);
              offset = 0;

              while (parse.GetNext()) {
                icUInt16Number extra = 0;
                std::string member = parse.GetName();
                if (!validName(member.c_str())) {
                  parseStr += "Invalid member name '" + icSanitizeConsoleText(member) + "' for calc element variable '" + name + "'\n";
                  return false;
                }
                size = 0; extra = 0;
                const char *idx = parse.GetPos();
                while (*idx == ' ' || *idx == '\t' || *idx == '\r' || *idx == '\n')
                  idx++;
                if (*idx == '[' || *idx == '(') {
                  if (!parse.GetIndex(size, extra, 1, 0)) {
                    parseStr += "Invalid size index for member '" + member + "' in calc element variable '" + name + "'\n";
                    return false;
                  }
                }
                size++;
                if (size < 1) 
                  size = 1;

                if (offset > 65535 - size) {
                  parseStr += "Temporary variable declaration exceeds 65535 channels\n";
                  return false;
                }
                var.m_members.push_back(CIccTempVar(member, offset, size));
                offset += size;
              }
              if (var.m_size < offset)
                var.m_size = offset;
            }
            if (var.m_pos >= 0 &&
                (var.m_pos > 65535 || var.m_size > 65536 - var.m_pos)) {
              parseStr += "Temporary variable addressing out of bounds\n";
              return false;
            }
            m_declVarMap[name] = var;
          }
          else {
            parseStr += "Missing calc element variable name definition\n";
            return false;
          }
        }
        else {
          parseStr += "Invalid calc element variable declaration\n";
          return false;
        }
      }
    }
  }

  pChild = icXmlFindNode(pNode->children, "Macros");
  if (pChild) {
    for (pNext = pChild->children; pNext; pNext = pNext->next) {
      if (pNext->type == XML_ELEMENT_NODE) {
        if (!strcmp((icChar*)pNext->name, "Macro")) {
          if ((attr = icXmlFindAttr(pNext, "Name"))) {
            std::string name = icXmlAttrValue(attr);
            if (!validName(name.c_str())) {
              parseStr += "Invalid Macro name '" + icSanitizeConsoleText(name) + "'\n";
              return false;
            }
            if (!pNext->children || !pNext->children->content || !pNext->children->content[0]) {
              parseStr += "Missing content for macro '" + name + "'\n";
              return false;
            }
            MacroMap::iterator m = m_macroMap.find(name);
            if (m != m_macroMap.end()) {
              if (!strcmp(m->second.c_str(), (icChar*)pNext->children->content))
                continue;
              parseStr += "Calc Element macro '" + name + "' was previously defined differently\n";
              return false;
            }
            m_macroMap[name] = (icChar*)(pNext->children->content);

            if ((attr = icXmlFindAttr(pNext, "Local"))) {
              int offset;
              icUInt16Number size;
              CIccTempDeclVar var = CIccTempDeclVar(name, 0, 0);
              std::string locals = icXmlAttrValue(attr);
              CIccFuncTokenizer parse(locals.c_str());
              offset = 0;

              while (parse.GetNext()) {
                icUInt16Number extra = 0;
                std::string member = parse.GetName();
                if (!validName(member.c_str())) {
                  parseStr += "Invalid local name '" + icSanitizeConsoleText(member) + "' for calc element macro '" + name + "'\n";
                  return false;
                }
                size = 0; extra = 0;
                const char *idx = parse.GetPos();
                while (*idx == ' ' || *idx == '\t' || *idx == '\r' || *idx == '\n')
                  idx++;
                if (*idx == '[' || *idx == '(') {
                  if (!parse.GetIndex(size, extra, 1, 0)) {
                    parseStr += "Invalid size index for local '" + member + "' in calc element macro '" + name + "'\n";
                    return false;
                  }
                }
                size++;
                if (size < 1)
                  size = 1;

                if (offset > 65535 - size) {
                  parseStr += "Temporary macro local declaration exceeds 65535 channels\n";
                  return false;
                }
                var.m_members.push_back(CIccTempVar(member, offset, size));
                offset += size;
              }
              if (var.m_size < offset)
                var.m_size = offset;

              m_macroLocalMap[name] = var;
            }
          }
          else {
            parseStr += "Missing macro name\n";
            return false;
          }
        }
        else {
          parseStr += "Invalid macro declaration\n";
          return false;
        }
      }
    }
  }

  pChild = icXmlFindNode(pNode->children, "SubElements");
  if (pChild) {
    for (pNext = pChild->children; pNext; pNext = pNext->next) {
      if (pNext->type == XML_ELEMENT_NODE) {
        std::string name;

        if ((attr = icXmlFindAttr(pNext, "Name"))) {
          name = icXmlAttrValue(attr);
          if (!validName(name.c_str())) {
            parseStr += "Invalid SubElement name '" + icSanitizeConsoleText(name) + "'\n";
            return false;
          }
        }
        if (name.empty()) {
          if (importPath != "*") {
            parseStr += "Imported Calc SubElments must be named.";
            return false;
          }
        }
        else {
          MpePtrMap::iterator se = m_mpeMap.find(name);
          if (se != m_mpeMap.end()) {
            parseStr += "Duplicate declaration of SubElement '" + name + "'\n";
            return false;
          }
        }

        CIccMultiProcessElement *pMpe = CIccTagXmlMultiProcessElement::CreateElement((const icChar*)pNext->name);

        if (!pMpe) {
          parseStr += std::string("Unknown Sub-Element Type (") + (const icChar*)pNext->name + ")\n";
          return false;
        }

        if (!strcmp(pMpe->GetClassName(), "CIccMpeXmlCalculator")) {
          CIccMpeXmlCalculator *pSubCalc = (CIccMpeXmlCalculator*)pMpe;
          pSubCalc->m_sImport = importPath;
        }

        IIccExtensionMpe *pExt = pMpe->GetExtension();

        if (pExt) {
          if (!strcmp(pExt->GetExtClassName(), "CIccMpeXml")) {
            CIccMpeXml* pXmlMpe = (CIccMpeXml*)pExt;

            if (pXmlMpe->ParseXml(pNext, parseStr)) {
              // The sub-element's own node, not the enclosing CalculatorElement:
              // reading pNode lost every sub-element's Reserved and copied the
              // calculator's onto each of them.
              // sscanf("%u") kept the leading digits of "0x" (#2840).
              if ((attr = icXmlFindAttr(pNext, "Reserved")) &&
                  !icXmlParseU32(icXmlAttrValue(attr), pMpe->m_nReserved)) {
                parseStr += std::string("Invalid Reserved on calculator sub-element of type ") +
                            pMpe->GetClassName() + "\n";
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
            else {
              const size_t strSize = 100;
              char str[strSize];
              snprintf(str, strSize, " starting on line %d", pNext->line);
              parseStr += std::string("Unable to parse element of type ") + pMpe->GetClassName() + str + "\n";
              delete pMpe;
              return false;
            }
          }
          else {
            parseStr += std::string("Element ") + pMpe->GetClassName() + "isn't of type CIccMpeXml\n";
            delete pMpe;
            return false;
          }
        }
        else {
          parseStr += std::string("Element ") + pMpe->GetClassName() + "isn't of type CIccMpeXml\n";
          delete pMpe;
          return false;
        }
      }
    }
  }
  return true;
}

// macros can be call{a} or #a, and both could be used in the same expression!
static
const char *FindNextMacro(const char *macroText)
{
  // One scan for both: looking for each in turn went over the rest of the text
  // again for every call.
  for (; *macroText; macroText++) {
    if (*macroText == '#' || (*macroText == 'c' && !strncmp(macroText, "call{", 5)))
      return macroText;
  }
  return NULL;
}

bool CIccMpeXmlCalculator::ValidMacroCalls(const char *szMacroText, std::string macroStack, std::string &parseStr,
                                           std::set<std::string> &checked, icUInt32Number nDepth) const
{
  // Same limit as Flatten, which a longer chain of calls could not pass either.
  if (nDepth >= kMaxFlattenDepth) {
    parseStr += "Macro calls nest more than " + std::to_string(kMaxFlattenDepth) + " levels\n";
    return false;
  }

  const char *ptr;

  for (ptr = FindNextMacro(szMacroText); ptr; ptr = FindNextMacro(ptr)) {
    bool isHash = false;
    if (ptr[0] == '#') {
      isHash = true;
      ptr++;
    }
    // Give the tokenizer the name alone. It reads on to the next space or comment,
    // which in calls written without one is the end of the macro.
    const size_t nSpace = strspn(ptr, " \t\r\n");
    const std::string call(ptr, nSpace + strcspn(ptr + nSpace, isHash ? "{[(%;/ \t\r\n" : "}%;/ \t\r\n"));
    CIccFuncTokenizer parse(call.c_str(), true);
    parse.GetNext();
    
    std::string name;
    if (isHash)
      name = parse.GetName();
    else
      name = parse.GetReference();
    
    MacroMap::const_iterator m = m_macroMap.find(name);
    if (m == m_macroMap.end()) {
      parseStr += "Call to undefined macro '" + name + "'\n";
      return false;
    }
    std::string sm = "*";
    sm += name + "*";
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

bool CIccMpeXmlCalculator::ValidateMacroCalls(std::string &parseStr) const
{
  MacroMap::const_iterator m;

  std::set<std::string> checked;
  for (m = m_macroMap.begin(); m != m_macroMap.end(); m++) {
    if (!ValidMacroCalls(m->second.c_str(), std::string("*") + m->first + "*", parseStr, checked, 0)) {
      return false;
    }
    checked.insert(m->first);
  }
  return true;
}

bool CIccMpeXmlCalculator::Flatten(std::string &flatStr, std::string macroName, const char *szFunc, std::string &parseStr, icUInt32Number nLocalsOffset, icUInt32Number nDepth)
{
  // CWE-674: hard cap on macro-call recursion depth (defense in depth).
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
    if (!strncmp(tok, "call{", 5) ||
        tok[0] == '#') {
      std::string nameiter;
      std::string name;

      if (tok[0] == '#')
        nameiter = token.substr(1);
      else
        nameiter = parse.GetReference();

      const char *ptr;
      for (ptr = nameiter.c_str(); *ptr && *ptr != '[' && *ptr != '('; ptr++) name += *ptr;
      int iter = 1;
//       if (*ptr) {
//         iter = atoi(ptr + 1);
//         if (iter < 1)
//           iter = 1;
//         else if (iter>1024)
//           iter = 1024;
//       }

      MacroMap::iterator m = m_macroMap.find(name.c_str());
      if (m != m_macroMap.end()) {
        icUInt16Number nLocalsSize = 0;
        TempDeclVarMap::iterator locals = m_macroLocalMap.find(macroName);
        if (locals != m_macroLocalMap.end()) {
          nLocalsSize = locals->second.m_size;
        }
        
        int i;
        for (i = 0; i < iter; i++) {
          // Propagate the expansion's failure instead of discarding it (#2323).
          // Every refusal inside a macro body -- an undefined nested macro, an
          // unknown channel name, an out-of-range offset, and now an unterminated
          // index -- was reported into parseStr and then dropped here, so the
          // offending operator was silently left out of the flattened function and
          // LoadXml() still returned true.  A document the parser had already
          // decided was bad produced a profile, and the message explaining why sat
          // unread in parseStr.  The JSON twin has always checked this return
          // (CIccMpeJsonCalculator::Flatten, IccMpeJson.cpp), so this brings the two
          // back into agreement rather than inventing a rule.
          if (!Flatten(flatStr, name, m->second.c_str(), parseStr, nLocalsOffset+nLocalsSize, nDepth + 1))
            return false;
        }
      }
      else {
        parseStr += "Call to undefined macro '" + name + "'\n";
        return false;
      }
    }
    else if (!strncmp(tok, "in{", 3) ||
             !strncmp(tok, "out{", 4)) {
      std::string op = parse.GetName();
      std::string ref = parse.GetReference();
      std::string refroot;
      for (const char *ptr = ref.c_str(); *ptr && *ptr != ',' && *ptr != '(' && *ptr != '['; ptr++) refroot += *ptr;

      ChanVarMap *pMap;
      if (op == "in") {
        pMap = &m_inputMap;
      }
      else {
        pMap = &m_outputMap;
      }
      
      const size_t indexSize = 80;
      char index[indexSize];

      ChanVarMap::iterator ci = pMap->find(refroot);
      if (ci == pMap->end()) {
        parseStr += "Invalid '" + op + "' operation channel reference '" + refroot + "'\n";
        return false;
      }
      if (refroot != ref) {
        std::string select = ref.substr(refroot.size());
        int offset = 0;
        int size = 1;

        // select[1] was a typo for select[0] -- since RefIccMAX 2.1.10, 4f5b3d38.
        // refroot stops at '(' exactly as at '[', so "in{Lab(1)}" arrived here
        // with select = "(1)", failed BOTH halves of the test, and fell through
        // with offset 0: it flattened to in(4,1) where "in{Lab[1]}" flattens to
        // in(5,1) -- Describe() renders those in[4] and in[5] -- and the profile
        // applied channel 4.  The JSON twin (CIccMpeJsonCalculator::Flatten)
        // tests select[0] and has always produced in(5,1) for the same document,
        // and tget/tput/tsav accept "(n)" through CIccFuncTokenizer::GetIndex,
        // so the parenthesised index was a recognised spelling everywhere except
        // this one line.  Deferred from #2365 (#2323) because it changes what the
        // parser accepts.
        //
        // It changes five input families, not one --
        // "in{Lab(1)}" 4 -> 5, an unterminated "(XXXX" from silently accepted to
        // refused by the guard below, "in{Lab(1),2}" from refused to in(5,2), and
        // the two ",(" spellings (a selector whose FIRST character is a comma,
        // which is what a second-character test used to admit) out of this block
        // altogether: "in{C,(3)}" was accepted as in(0,1) with its index
        // discarded and is now refused downstream, and an unterminated ",(XXXX"
        // is still refused but no longer by this function.  No tracked XML or
        // JSON uses any parenthesised in{}/out{} index, so no generated profile
        // moves; the corpus's "(n)" spellings are all tget/tput.
        if (select[0] == '[' || select[0] == '(') {
          const char *ptr;
          offset = atoi(select.c_str() + 1);
          for (ptr = select.c_str() + 1; *ptr && *ptr != ')' && *ptr != ']'; ptr++);
          // An unterminated index -- "Lab[1" with no closing bracket -- left ptr on
          // the NUL terminator, so "ptr + 1" addressed one past it and the
          // assignment below ran strlen from there (#2323).  What that produces
          // depends only on how long the selector is, because that decides where
          // the string keeps its bytes: 14 characters or fewer stay inside
          // libstdc++'s inline SSO buffer and nothing reports it at all -- the
          // malformed reference is simply accepted -- exactly 15 fills that buffer
          // so the read leaves this stack frame, which is the reported
          // 1-byte-read-stack-buffer-overflow at scariness 27, and 16 or more has
          // moved to the heap and reads past that allocation instead.  The
          // reported case is the narrowest of the three.
          //
          // Refused rather than silently skipped.  Everything newly rejected here
          // previously had NO defined behaviour, so there is no working input to
          // preserve -- and the check above already refuses an unknown channel name
          // on the same standard.  (The offset/size check below refuses an
          // out-of-range in{} reference, but bounds out{} against the input count
          // too; that is a separate defect, noted there.)  Accepting it would let
          // "in{Lab[1" resolve quietly to in(5).  No tracked XML carries an
          // unterminated index: every indexed reference in the corpus closes its
          // bracket.
          if (!*ptr) {
            parseStr += "Unterminated index in '" + op + "' operation channel reference '" + ref + "'\n";
            return false;
          }
          select = ptr + 1;
        }

        if (select[0]==',')
          size = atoi(select.c_str() + 1);

        // Summed in a width that cannot wrap.  offset and size are both atoi()
        // results on attacker-supplied text, so this was int arithmetic over two
        // unbounded values and OVERFLOWED BEFORE IT COULD BE TESTED: measured with
        // "in{Lab[2000000000],2000000000}", 4 + 2000000000 + 2000000000 wraps to
        // -294967292, the comparison passes, and the operator flattens to
        // in(2000000004,2000000000) instead of being refused (#2323).  UBSan calls
        // it out at this line.  Fixed here for the same reason as the unterminated
        // index above -- signed overflow has no defined behaviour, so there is no
        // working input to preserve -- and the value is still refused, just at this
        // guard rather than downstream in SetCalcFunc().
        //
        // NOTE the bound itself is m_nInputChannels for BOTH operators, so an out{}
        // reference is range-checked against the INPUT count: a 7-in/3-out element
        // accepts out{a[0],6} and writes the profile, and only Validate() reports
        // "accesses illegal output channels".  That is a live defect, but it changes
        // which documents are accepted rather than removing undefined behaviour, so
        // it is reported on #2323 for a ruling rather than changed here.
        const long long nEnd = (long long)ci->second.first + offset + size;
        if (size < 0 || offset<0 || nEnd > (long long)m_nInputChannels) {
          parseStr += "Invalid '" + op + "' operation channel offset or size '" + refroot + "'\n";
          return false;
        }
        snprintf(index, indexSize, "(%d,%d)", ci->second.first+offset, size);
        flatStr += op + index + " ";
      }
      else if (ci->second.second>1) {
        snprintf(index, indexSize, "(%d,%d)", ci->second.first, ci->second.second);
        flatStr += op + index + " ";
      }
      else {
        snprintf(index, indexSize, "(%d)", ci->second.first);
        flatStr += op + index + " ";
      }
    }
    else if (!strncmp(tok, "tget{", 5) ||
             !strncmp(tok, "tput{", 5) ||
             !strncmp(tok, "tsav{", 5)) {
      std::string op = parse.GetName();
      std::string ref = parse.GetReference();
      std::string refroot;
      for (const char *ptr = ref.c_str(); *ptr && *ptr != '[' && *ptr != '('; ptr++) refroot += *ptr;

      if (macroName.size() && refroot.size() && refroot[0] == '@') {
        std::string localName = refroot.substr(1);
        TempDeclVarMap::iterator locals = m_macroLocalMap.find(macroName);
        if (locals == m_macroLocalMap.end()) {
          parseStr += "Reference to undeclared local variable '" + localName + "' in macro '" + macroName + "'\n";
          return false;
        }

        // The search below goes through them one by one, so it counts as work too.
        s_nMacroText += locals->second.m_members.size() / 8;
        if (s_nMacroText > kMaxMacroText) {
          parseStr += "Macro calls expand to more than " + std::to_string(kMaxMacroText) + " bytes\n";
          return false;
        }
        unsigned long nLocalOffset = 0;
        unsigned long nLocalSize = 0;
        TempVarList::iterator m = locals->second.m_members.begin();
        for (; m != locals->second.m_members.end(); m++) {
          if (localName == m->m_name) {
            nLocalOffset = m->m_pos;
            nLocalSize = m->m_size;
            break;
          }
        }
        if (m == locals->second.m_members.end()) {
          parseStr += "Reference to undeclared local variable '" + localName + "' in macro '" + macroName + "'\n";
          return false;
        }
        int voffset, vsize;

        if (ref != refroot) {
          CIccFuncTokenizer p2(ref.c_str());
          p2.GetNext();
          icUInt16Number _voffset = 0, _vsize = 1;
          if (!p2.GetIndex(_voffset, _vsize, 0, 1)) {
            parseStr += "Invalid index for local '" + ref + "' in macro '" + macroName + "'\n";
            return false;
          }
          voffset = _voffset;
          vsize = _vsize + 1;
        }
        else {
          voffset = 0;
          vsize = (int)nLocalSize;
        }

        if (voffset + vsize > (int)nLocalSize) {
          parseStr += "Out of bounds indexing of local '" + refroot + "' in macro '" + macroName + "'\n";
          return false;
        }

        if (nLocalsOffset + nLocalOffset + voffset + vsize > 65536) {
          parseStr += "Temporary variable addressing out of bounds\n";
          return false;
        }
        const size_t idxSize = 80;
        char idx[idxSize];
        if (vsize == 1) {
          snprintf(idx, idxSize, "[%lu]", nLocalsOffset + nLocalOffset + voffset);
        }
        else {
          snprintf(idx, idxSize, "[%lu,%d]", nLocalsOffset + nLocalOffset + voffset, vsize);
        }
        flatStr += "l";
        flatStr += op.substr(1);
        flatStr += idx;
        flatStr += " ";
      }
      else {
        TempVarMap::iterator var = m_varMap.find(refroot);
        if (var == m_varMap.end()) {
          std::string root;
          for (const char *ptr = refroot.c_str(); *ptr && *ptr != '.'; ptr++) root += *ptr;

          TempVarMap::iterator rootVar = m_varMap.find(root);
          if (refroot != root && rootVar == m_varMap.end()) {
            parseStr += "Reference to undeclared variable '" + ref + "'\n";
            return false;
          }

          TempDeclVarMap::iterator decl = m_declVarMap.find(root);
          if (decl == m_declVarMap.end()) {
            parseStr += "Reference to undeclared variable '" + ref + "'\n";
            return false;
          }

          if (decl->second.m_pos < 0) {
            m_varMap[root] = CIccTempVar(root, m_nNextVar, decl->second.m_size);
            decl->second.m_pos = m_nNextVar;

            if (strchr(refroot.c_str(), '.')) {
              TempVarList::iterator m = decl->second.m_members.begin();
              for (; m != decl->second.m_members.end(); m++) {
                std::string vm = root + "." + m->m_name;
                m_varMap[vm] = CIccTempVar(vm, m_nNextVar + m->m_pos, m->m_size);
              }
            }

            if (m_nNextVar > 65536 - decl->second.m_size) {
              parseStr += "Temporary variable addressing out of bounds\n";
              return false;
            }
            m_nNextVar += decl->second.m_size;
          }
          else {
            m_varMap[root] = CIccTempVar(root, decl->second.m_pos, decl->second.m_size);

            if (strchr(refroot.c_str(), '.')) {
              TempVarList::iterator m = decl->second.m_members.begin();
              for (; m != decl->second.m_members.end(); m++) {
                std::string vm = root + "." + m->m_name;
                m_varMap[vm] = CIccTempVar(vm, decl->second.m_pos + m->m_pos, m->m_size);
              }
            }
            if (decl->second.m_pos > 65536 ||
                decl->second.m_size > 65536 - decl->second.m_pos) {
              parseStr += "Temporary variable addressing out of bounds\n";
              return false;
            }
          }

          var = m_varMap.find(refroot);
          if (var == m_varMap.end()) {
            parseStr += "Reference to undeclared variable '" + refroot + "'\n";
            return false;
          }
        }
        int voffset, vsize;

        if (ref != refroot) {
          CIccFuncTokenizer p2(ref.c_str());
          p2.GetNext();
          icUInt16Number _voffset = 0, _vsize = 1;
          if (!p2.GetIndex(_voffset, _vsize, 0, 1)) {
            parseStr += "Invalid index for variable '" + ref + "'\n";
            return false;
          }
          voffset = _voffset;
          vsize = _vsize + 1;
        }
        else {
          voffset = 0;
          vsize = var->second.m_size;
        }

        if (voffset + vsize > var->second.m_size) {
          parseStr += "Out of bounds indexing of '" + refroot + "'\n";
          return false;
        }
        if (var->second.m_pos > 65536 ||
            voffset + vsize > 65536 - var->second.m_pos) {
          parseStr += "Temporary variable addressing out of bounds\n";
          return false;
        }
        const size_t idxSize = 80;
        char idx[idxSize];
        if (vsize == 1) {
          snprintf(idx, idxSize, "[%d]", var->second.m_pos + voffset);
        }
        else {
          snprintf(idx, idxSize, "[%d,%d]", var->second.m_pos + voffset, vsize);
        }
        flatStr += op + idx + " ";
      }
    }
    else if (!strncmp(tok, "elem{", 5) ||
             !strncmp(tok, "curv{", 5) ||
             !strncmp(tok, "clut{", 5) ||
             !strncmp(tok, "mtx{", 4) ||
             !strncmp(tok, "fJab{", 5) ||
             !strncmp(tok, "tJab{", 5) ||
             !strncmp(tok, "calc{", 5) ||
             !strncmp(tok, "tint{", 5)) {
      std::string op = parse.GetName();
      std::string ref = parse.GetReference();
      MpePtrMap::iterator e = m_mpeMap.find(ref);
      if (e == m_mpeMap.end()) {
        parseStr += "Unknown sub element reference to " + token + "\n";
        return false;
      }
      if (e->second.m_nIndex<0) {
        if (e->second.m_ptr) {
          m_mpeList.push_back(CIccMpePtr(e->second.m_ptr, m_nNextMpe));
          e->second.m_ptr = NULL;
          e->second.m_nIndex = m_nNextMpe;
          m_nNextMpe++;
        }
        else {
          parseStr += "Invalid sub-element reference:  " + token + "\n";
          return false;
        }
      }
      const size_t idxSize = 80;
      char idx[idxSize];
      snprintf(idx, idxSize, "(%d)", e->second.m_nIndex);
      flatStr += op + idx + " ";
    }
    else {
      flatStr += tok;
      flatStr += " ";
    }
  }
 
  return true;
}

bool CIccMpeXmlCalculator::UpdateLocals(std::string &func, std::string sFunc, std::string &parseStr, int nLocalsOffset)
{
  func.clear();
  CIccFuncTokenizer parse(sFunc.c_str(), true);

  while (parse.GetNext()) {
    std::string token = parse.GetLast();
    const char *tok = token.c_str();

    if (!strncmp(tok, "lget[", 5) ||
        !strncmp(tok, "lput[", 5) ||
        !strncmp(tok, "lsav[", 5)) {
      std::string op = parse.GetName();
      int voffset, vsize;

      CIccFuncTokenizer p2(tok+4);
      icUInt16Number _voffset = 0, _vsize = 1;
      if (!p2.GetIndex(_voffset, _vsize, 0, 1)) {
        parseStr += "Invalid local variable index\n";
        return false;
      }
      voffset = _voffset + nLocalsOffset;
      vsize = _vsize + 1;

      // The temporary-variable memory holds up to 65536 slots (indices 0..65535,
      // i.e. icMaxDataStackSize + 1); a [voffset, voffset+vsize) range fits iff
      // voffset + vsize <= 65536. Use > 65536 to match the named-variable bounds
      // checks above: the prior > 65535 was off-by-one and wrongly rejected a
      // local that legitimately occupies the final slot.
      if (voffset + vsize > 65536) {
        parseStr += "Local variable out of bounds - too many variables.\n";
        return false;
      }

      const size_t idxSize = 80;
      char idx[idxSize];
      if (vsize == 1) {
        snprintf(idx, idxSize, "[%d]", voffset);
      }
      else {
        snprintf(idx, idxSize, "[%d,%d]", voffset, vsize);
      }
      func +="t";
      func += op.substr(1);
      func += idx;
      func += " ";
    }
    else {
      func += tok;
      func += " ";
    }
  }

  return true;
}
void CIccMpeXmlCalculator::clean()
{
  m_sImport = "*";
  m_declVarMap.clear();
  m_varMap.clear();
  m_macroMap.clear();

  MpePtrList::iterator ml;
  for (ml = m_mpeList.begin(); ml != m_mpeList.end(); ml++) {
    delete ml->m_ptr;
  }
  m_mpeList.clear();

  MpePtrMap::iterator mm;
  for (mm = m_mpeMap.begin(); mm != m_mpeMap.end(); mm++) {
    delete mm->second.m_ptr;
  }
  m_mpeMap.clear();
  m_nNextVar = 0;
  m_nNextMpe = 0;
}

// Without this override a copy came from CIccMpeCalculator::NewCopy() and lost
// the XML class.  CIccSampledCalculatorCurve's copy constructor copies its
// calculator through NewCopy(), and ToXmlCurve() writes a sampled calculator
// curve from exactly such a copy, so CIccSampledCalculatorCurveXml::ToXml()
// found a plain CIccMpeCalculator, refused it after writing its opening
// element, and iccToXml emitted an unclosed <SampledCalculatorCurve>.
CIccMpeCalculator *CIccMpeXmlCalculator::NewCopy() const
{
  return new CIccMpeXmlCalculator(static_cast<const CIccMpeCalculator&>(*this));
}

bool CIccMpeXmlCalculator::ParseChanMap(ChanVarMap& chanMap, const char *szNames, int nChannels)
{
  chanMap.clear();

  if (!szNames)
    return false;

  int i;
  const char *ptr;
  std::string name;
  IndexSizePair isp;
  int size = 1;

  for (i = 0, ptr = szNames; *ptr && i < nChannels; ptr++) {
    bool bFirst = name.empty();
    if (*ptr == ' ') {
      if (!bFirst) {
        isp.first = i;
        isp.second = size;
        chanMap[name] = isp;
        name.clear();
        i += size;
        size = 1;
      }
    }
    else if (*ptr == '[' || *ptr == '(') {
      size = atoi(ptr + 1);
      // Compared as a subtraction, which cannot wrap.  size is an atoi() result on
      // attacker-supplied text, and the sum "i + size" was formed in int BEFORE it
      // was tested, so a width near INT_MAX overflowed: with
      // InputNames="a b[2147483647]", 1 + 2147483647 wraps negative, the test
      // passes, and "b" is recorded as a group 2147483647 channels wide (#2829).
      // UBSan reported the addition.  The loop condition holds i < nChannels
      // here, so nChannels - i is positive and exact.  The bound is unchanged: a
      // group may reach the last channel and no further, as "Lab[3]" does when
      // four channels precede it out of seven.
      if (size<0 || size > nChannels - i)
        return 0;

      for (; *ptr && *ptr != ']' && *ptr != ')'; ptr++);
      if (!*ptr)
        ptr--;
    }
    else if (validNameChar(*ptr, bFirst)) {
      name += *ptr;
    }
    else {
      return false;
    }
  }

  if (!name.empty() && i < nChannels) {
    isp.first = i;
    isp.second = size;
    chanMap[name] = isp;
  }

  return true;
}

bool CIccMpeXmlCalculator::ParseXml(xmlNode *pNode, std::string &parseStr)
{
  // Guard against nested <CalculatorElement><SubElements>...</> recursion.
  // Each level is one C++ stack frame; on Emscripten's ~1 MB stack a
  // crafted XML with a few thousand nested CalculatorElements blows
  // through it. 32 levels is generous for any legitimate iccMAX
  // calculator.
  static const int kMaxXmlCalcDepth = 32;

  struct DepthGuard {
    int *p;
    DepthGuard(int *pp) : p(pp) { ++*p; }
    ~DepthGuard() { --*p; }
  } depthGuard(&s_xmlCalcDepth);
  if (s_xmlCalcDepth == 1)
    s_nMacroText = 0;
  if (s_xmlCalcDepth > kMaxXmlCalcDepth) {
    parseStr += "CalculatorElement nesting exceeds 32 levels\n";
    return false;
  }

  xmlNode *pChild;

  if (!pNode)
    return false;

  icUInt16Number nInputChannels = 0, nOutputChannels = 0;
  if (!icXmlParseChannels(pNode, nInputChannels, nOutputChannels,
                          "CalculatorElement", parseStr)) {
    return false;
  }

  SetSize(nInputChannels, nOutputChannels);

  clean();

  if (!ParseChanMap(m_inputMap, icXmlAttrValue(pNode, "InputNames"), m_nInputChannels)) {
    parseStr += "Invalid name for InputChannels\n";
    return false;
  }

  // This refusal named InputChannels too, so a bad OutputNames sent the reader
  // to the other attribute, and neither message ended its line (#2829).
  if (!ParseChanMap(m_outputMap, icXmlAttrValue(pNode, "OutputNames"), m_nOutputChannels)) {
    parseStr += "Invalid name for OutputChannels\n";
    return false;
  }

  // ICC.2:2023 Table 85b calculatorLimits; a missing attribute is 0, no maximum.
  m_bHasLimits = false;
  m_nMaxStackSize = m_nMaxTempChannels = m_nMaxOperations = 0;
  memset(m_nLimitsReserved, 0, sizeof(m_nLimitsReserved));
  xmlNode *pLimits = icXmlFindNode(pNode->children, "CalculatorLimits");
  if (pLimits) {
    if (!icXmlParseU32(icXmlAttrValue(pLimits, "MaxStackSize", "0"), m_nMaxStackSize) ||
        !icXmlParseU32(icXmlAttrValue(pLimits, "MaxTempChannels", "0"), m_nMaxTempChannels) ||
        !icXmlParseU32(icXmlAttrValue(pLimits, "MaxOperations", "0"), m_nMaxOperations)) {
      parseStr += "Invalid CalculatorLimits attribute\n";
      return false;
    }
    m_bHasLimits = true;
  }

  if (!ParseImport(pNode, "*", parseStr, s_nImportDepth))
    return false;

  if (!ValidateMacroCalls(parseStr)) {
    return false;
  }

  pChild = icXmlFindNode(pNode->children, "MainFunction");
  if (pChild && pChild->children && pChild->children->content) {
    char *content = (char*)pChild->children->content;
    std::string flatFunc;

    //Move new variables to after allocated variables
    TempDeclVarMap::iterator declVar;
    for (declVar = m_declVarMap.begin(); declVar != m_declVarMap.end(); declVar++) {
      if (declVar->second.m_pos >= 0) {
        // ParseImport bounds explicit declarations before this addition.
        int next = declVar->second.m_pos + declVar->second.m_size;
        if (next > m_nNextVar)
          m_nNextVar = next;
      }
    }

    if (!Flatten(flatFunc, "", content, parseStr, 0)) {
      return false;
    }

    if (m_macroLocalMap.size()) {
      std::string localFunc;
      if (!UpdateLocals(localFunc, flatFunc, parseStr, m_nNextVar)) {
        return false;
      }
      flatFunc = localFunc;
    }
    //copy MPE subelmeents used by Main Function to returned object
    int n;
    MpePtrList::iterator m;
    for (m = m_mpeList.begin(), n = 0; m != m_mpeList.end(); m++, n++) {
      this->SetSubElem(n, m->m_ptr);
      m->m_ptr = NULL;
    }

#if 0
    FILE *ff = fopen("flatfunc.txt", "wb");
    fwrite(flatFunc.c_str(), flatFunc.size(), 1, ff);
    fclose(ff);
#endif

    icFuncParseStatus stat = SetCalcFunc(flatFunc.c_str(), parseStr);
    if (stat!=icFuncParseNoError) {
      char buf[65];
      int len = icIntMin(64, (int)strlen(flatFunc.c_str()));
      strncpy(buf, flatFunc.c_str(), len);
      buf[len]=0;

      switch(stat) {
        case icFuncParseSyntaxError:
          parseStr += "Syntax Error occurred while parsing Main Calculator Function from \"";
          break;
        case icFuncParseInvalidOperation:
          parseStr += "Invalid Operation found while parsing Main Calculator Function from \"";
          break;
        case icFuncParseStackUnderflow:
          parseStr += "Stack underflow detected while parsing Main Calculator Function from \"";
          break;
        case icFuncParseInvalidChannel:
          parseStr += "Invalid Channel detected while parsing Main Calculator Function from \"";
          break;
        default:
          parseStr += "Unable to parse Main Calculator Function from \"";
      }
      parseStr += buf;
      parseStr += "\"\n";
      return false;
    }
  }
  clean();

  return true;
}


bool CIccMpeXmlEmissionCLUT::ToXml(std::string &xml, std::string blanks/* = ""*/)
{
  const size_t bufSize = 256;
  char buf[bufSize];
  std::string reserved;

  xml += blanks + "<EmissionCLutElement";

  if (m_nReserved) {
    snprintf(buf, bufSize, " Reserved=\"%u\"", (unsigned int) m_nReserved);
    xml +=  buf;
  }

  // m_flags is 32-bit and already cast to unsigned, so the "%d" was the only
  // thing left reinterpreting it as signed: a profile whose Flags had bit 31
  // set was written out as a negative number (0x80000002 -> "-2147483646"),
  // and only the reader's matching atoi() wrap carried it back intact (#1931).
  // With the parser above now refusing a negative Flags, emitting "%u" here is
  // what keeps such profiles round-tripping.  StorageType keeps "%d": it is an
  // icUInt16Number, which promotes to a non-negative int, so that conversion
  // was never able to misprint it.
  snprintf(buf, bufSize, " InputChannels=\"%d\" OutputChannels=\"%d\" Flags=\"%u\" StorageType=\"%d\">\n", NumInputChannels(), NumOutputChannels(), (unsigned int) m_flags, (unsigned int) m_nStorageType);
  xml += buf;

  snprintf(buf, bufSize, "  <Wavelengths start=\"" icXmlHalfFmt "\" end=\"" icXmlHalfFmt "\" steps=\"%d\"/>\n", icF16toF(m_Range.start), icF16toF(m_Range.end), m_Range.steps);
  xml += blanks + buf;

  int i;

  if (m_pWhite) {
    xml += blanks + "  <WhiteData>\n";

    xml += blanks + "   ";
    for (i=0; i<(int)m_Range.steps; i++) {
      snprintf(buf, bufSize, " " icXmlFloatFmt, m_pWhite[i]);
      xml += buf;
    }
    xml += "\n";

    xml += blanks + "  </WhiteData>\n";
  }
  
  if (!icCLUTDataToXml(xml, m_pCLUT, icConvertFloat, blanks, true))
    return false;

  xml += blanks + "</EmissionCLutElement>\n";

  return true;
}

bool CIccMpeXmlEmissionCLUT::ParseXml(xmlNode *pNode, std::string &parseStr)
{
  if (!icXmlParseU16(icXmlAttrValue(pNode, "StorageType", "0"), m_nStorageType)) {
    parseStr += "Invalid StorageType in EmissionCLutElement\n";
    return false;
  }

  if (!icXmlParseChannels(pNode, m_nInputChannels, m_nOutputChannels,
                          "CLutElement", parseStr)) {
    return false;
  }
  // m_flags is an icUInt32Number carrying the icRelativeSpectralData /
  // icLabSpectralData bits, and Read32() accepts the whole 32-bit range from
  // disk, so the parser has to as well.  Flags="-1" reached it as 0xFFFFFFFF
  // (#1931), and atoi() cannot even express the upper half of the range: it
  // returns a negative for "2147483650", which then wrapped back to the right
  // number only by accident of two's complement.  icXmlParseU32 accepts the
  // full range directly and refuses anything outside it.
  if (!icXmlParseU32(icXmlAttrValue(pNode, "Flags", "0"), m_flags)) {
    parseStr += "Invalid Flags in EmissionCLutElement\n";
    return false;
  }

  xmlNode *pData;

  pData = icXmlFindNode(pNode->children, "Wavelengths");
  if (pData) {
    icFloatNumber dStart = 0, dEnd = 0;
    icUInt16Number nSteps = 0;

    if (!icXmlParseFloat(icXmlAttrValue(pData, "start"), dStart) ||
        !icXmlParseFloat(icXmlAttrValue(pData, "end"), dEnd) || dStart >= dEnd ||
        !icXmlParseU16(icXmlAttrValue(pData, "steps"), nSteps) || nSteps < 2) {
      parseStr += "Invalid Spectral Range\n";
      return false;
    }
    m_Range.start = icFtoF16(dStart);
    m_Range.end = icFtoF16(dEnd);
    if (m_Range.start >= m_Range.end) {
      parseStr += "Invalid Spectral Range after float16 encoding\n";
      return false;
    }
    m_Range.steps = nSteps;
  }
  else {
    parseStr += "Missing Spectral Range\n";
    return false;
  }

  free(m_pWhite);

  m_pWhite = (icFloatNumber *)malloc(m_Range.steps*sizeof(icFloatNumber));
  if (!m_pWhite) {
    parseStr += "White buffer memory error\n";
    return false;
  }
  
  pData = icXmlFindNode(pNode->children, "WhiteData");
  if (pData) {

    if (!CIccFloatArray::ParseArray(m_pWhite, m_Range.steps, pData->children))
      return false;
  }
  else {
    // ICC.2:2023 11.2.4, Table 114 and Formula (12) require an S-element
    // reference-white emission vector after the CLUT data. The spectrum is
    // serialized by CIccMpeSpectralCLUT::Write(); accepting its omission left
    // this malloc()ed buffer uninitialized and made iccFromXml write those
    // indeterminate bytes into the ICC profile.
    parseStr += "Missing White Data\n";
    return false;
  }

  delete m_pCLUT;
  m_pCLUT = NULL;

  delete m_pApplyCLUT;
  m_pApplyCLUT = NULL;

  CIccCLUT *pCLut = icCLutFromXml(pNode, m_nInputChannels, m_Range.steps, icConvertFloat, parseStr);
  if (pCLut) {
    m_pCLUT = pCLut;
    return true;
  }

  return false;
}

bool CIccMpeXmlReflectanceCLUT::ToXml(std::string &xml, std::string blanks/* = ""*/)
{
  const size_t bufSize = 256;
  char buf[bufSize];
  std::string reserved;

  // This wrote "ReflectanceCLutElem" (open and close tags), but the element
  // factory in IccTagXml.cpp only recognises "ReflectanceCLutElement", so a
  // binary profile holding a reflectance CLUT did not survive iccToXml |
  // iccFromXml: the rebuilt profile failed with "Unknown Element Type".  No
  // tracked document carried one until Testing/Display/SpectralObserverElements.xml
  // (#2560), whose generated profile the CI XML round trip then rejected.
  xml += blanks + "<ReflectanceCLutElement";

  if (m_nReserved) {
    snprintf(buf, bufSize, " Reserved=\"%u\"", (unsigned int) m_nReserved);
    xml +=  buf;
  }

  // StorageType was never written here, although ParseXml reads it and
  // CIccMpeXmlEmissionCLUT::ToXml writes it: a non-zero storage type came back
  // as 0.  Same attribute set, and the same "%u" for the 32-bit m_flags, as the
  // emission writer.
  snprintf(buf, bufSize, " InputChannels=\"%d\" OutputChannels=\"%d\" Flags=\"%u\" StorageType=\"%d\">\n", NumInputChannels(), NumOutputChannels(), (unsigned int) m_flags, (unsigned int) m_nStorageType);
  xml += buf;

  snprintf(buf, bufSize, "  <Wavelengths start=\"" icXmlHalfFmt "\" end=\"" icXmlHalfFmt "\" steps=\"%d\"/>\n", icF16toF(m_Range.start), icF16toF(m_Range.end), m_Range.steps);
  xml += blanks + buf;

  int i;

  if (m_pWhite) {
    xml += blanks + "  <WhiteData>\n";

    xml += blanks + "   ";
    for (i=0; i<(int)m_Range.steps; i++) {
      snprintf(buf, bufSize, " " icXmlFloatFmt, m_pWhite[i]);
      xml += buf;
    }
    xml += "\n";

    xml += blanks + "  </WhiteData>\n";
  }

  if (!icCLUTDataToXml(xml, m_pCLUT, icConvertFloat, blanks, true))
    return false;

  xml += blanks + "</ReflectanceCLutElement>\n";

  return true;
}

bool CIccMpeXmlReflectanceCLUT::ParseXml(xmlNode *pNode, std::string &parseStr)
{
  // Same pair of fields, same widths, same defect as CIccMpeXmlEmissionCLUT
  // above -- both derive from CIccMpeSpectralCLUT, so m_flags is 32-bit here too.
  if (!icXmlParseU16(icXmlAttrValue(pNode, "StorageType", "0"), m_nStorageType)) {
    parseStr += "Invalid StorageType in ReflectanceCLutElement\n";
    return false;
  }

  if (!icXmlParseChannels(pNode, m_nInputChannels, m_nOutputChannels,
                          "CLutElement", parseStr)) {
    return false;
  }
  if (!icXmlParseU32(icXmlAttrValue(pNode, "Flags", "0"), m_flags)) {
    parseStr += "Invalid Flags in ReflectanceCLutElement\n";
    return false;
  }

  xmlNode *pData;

  pData = icXmlFindNode(pNode->children, "Wavelengths");
  if (pData) {
    icFloatNumber dStart = 0, dEnd = 0;
    icUInt16Number nSteps = 0;

    if (!icXmlParseFloat(icXmlAttrValue(pData, "start"), dStart) ||
        !icXmlParseFloat(icXmlAttrValue(pData, "end"), dEnd) || dStart >= dEnd ||
        !icXmlParseU16(icXmlAttrValue(pData, "steps"), nSteps) || nSteps < 2) {
      parseStr += "Invalid Spectral Range\n";
      return false;
    }
    m_Range.start = icFtoF16(dStart);
    m_Range.end = icFtoF16(dEnd);
    if (m_Range.start >= m_Range.end) {
      parseStr += "Invalid Spectral Range after float16 encoding\n";
      return false;
    }
    m_Range.steps = nSteps;
  }
  else {
    parseStr += "Missing Spectral Range\n";
    return false;
  }

  free(m_pWhite);

  m_pWhite = (icFloatNumber *)malloc(m_Range.steps*sizeof(icFloatNumber));
  if (!m_pWhite) {
    parseStr += "White buffer memory error\n";
    return false;
  }

  pData = icXmlFindNode(pNode->children, "WhiteData");
  if (pData) {

    if (!CIccFloatArray::ParseArray(m_pWhite, m_Range.steps, pData->children))
      return false;
  }
  else {
    // ICC.2:2023 11.2.12, Table 122 and Formula (40) require an S-element
    // reference-white reflectance vector after the CLUT data. Keep this reader
    // aligned with the emission reader above: m_pWhite is malloc()ed, not
    // value-initialized, and Write() consumes it.
    parseStr += "Missing White Data\n";
    return false;
  }

  delete m_pCLUT;
  m_pCLUT = NULL;

  delete m_pApplyCLUT;
  m_pApplyCLUT = NULL;

  CIccCLUT *pCLut = icCLutFromXml(pNode, m_nInputChannels, m_Range.steps, icConvertFloat, parseStr);
  if (pCLut) {
    m_pCLUT = pCLut;
    return true;
  }

  return false;
}

bool CIccMpeXmlEmissionObserver::ParseXml(xmlNode *pNode, std::string &parseStr)
{
  icUInt16Number nInputChannels = 0, nOutputChannels = 0;
  if (!icXmlParseChannels(pNode, nInputChannels, nOutputChannels,
                          "EmissionObserverElement", parseStr)) {
    return false;
  }
  // The observer elements derive from CIccMpeSpectralObserver, whose m_flags is
  // an icUInt16Number rather than the CLUT elements' 32-bit one, so this is the
  // narrower parse -- and correspondingly the writer's "%d" is already safe here.
  if (!icXmlParseU16(icXmlAttrValue(pNode, "Flags", "0"), m_flags)) {
    parseStr += "Invalid Flags in EmissionObserverElement\n";
    return false;
  }

  xmlNode *pData;

  pData = icXmlFindNode(pNode->children, "Wavelengths");
  if (pData) {
    icFloatNumber dStart = 0, dEnd = 0;
    icUInt16Number nSteps = 0;

    if (!icXmlParseFloat(icXmlAttrValue(pData, "start"), dStart) ||
        !icXmlParseFloat(icXmlAttrValue(pData, "end"), dEnd) || dStart >= dEnd ||
        !icXmlParseU16(icXmlAttrValue(pData, "steps"), nSteps) || nSteps < 2 ||
        nSteps != nInputChannels) {
      parseStr += "Invalid Spectral Range\n";
      return false;
    }
    m_Range.start = icFtoF16(dStart);
    m_Range.end = icFtoF16(dEnd);
    if (m_Range.start >= m_Range.end) {
      parseStr += "Invalid Spectral Range after float16 encoding\n";
      return false;
    }
    m_Range.steps = nSteps;
  }

  SetSize(nInputChannels, nOutputChannels, m_Range);
  if (!m_pWhite) {
    parseStr += "Unable to SetSize\n";
    return false;
  }

  pData = icXmlFindNode(pNode->children, "WhiteData");
  if (pData) {

    if (!CIccFloatArray::ParseArray(m_pWhite, m_Range.steps, pData->children))
      return false;
  }
  else {
    parseStr += "Missing White Data\n";
    return false;
  }

  return true;
}

bool CIccMpeXmlEmissionObserver::ToXml(std::string &xml, std::string blanks/* = ""*/)
{
  const size_t bufSize = 128;
  char buf[bufSize];
  snprintf(buf, bufSize, "<EmissionObserverElement InputChannels=\"%d\" OutputChannels=\"%d\" Flags=\"%d\"", NumInputChannels(), NumOutputChannels(), m_flags);
  xml += blanks + buf;

  if (m_nReserved) {
    snprintf(buf, bufSize, " Reserved=\"%u\"", (unsigned int) m_nReserved);
    xml += buf;
  }
  xml += ">\n";

  snprintf(buf, bufSize, "  <Wavelengths start=\"" icXmlHalfFmt "\" end=\"" icXmlHalfFmt "\" steps=\"%d\"/>\n", icF16toF(m_Range.start), icF16toF(m_Range.end), m_Range.steps);
  xml += buf;

  int i;

  if (m_pWhite) {
    xml += blanks + "  <WhiteData>\n";

    xml += blanks + "   ";
    for (i=0; i<(int)m_Range.steps; i++) {
      snprintf(buf, bufSize, " " icXmlFloatFmt, m_pWhite[i]);
      xml += buf;
    }
    xml += "\n";

    xml += blanks + "  </WhiteData>\n";
  }

  xml += blanks + "</EmissionObserverElement>\n";

  return true;
}

bool CIccMpeXmlReflectanceObserver::ParseXml(xmlNode *pNode, std::string &parseStr)
{
  icUInt16Number nInputChannels = 0, nOutputChannels = 0;
  if (!icXmlParseChannels(pNode, nInputChannels, nOutputChannels,
                          "ReflectanceObserverElement", parseStr)) {
    return false;
  }
  // 16-bit m_flags, as in CIccMpeXmlEmissionObserver above.
  if (!icXmlParseU16(icXmlAttrValue(pNode, "Flags", "0"), m_flags)) {
    parseStr += "Invalid Flags in ReflectanceObserverElement\n";
    return false;
  }

  xmlNode *pData;

  pData = icXmlFindNode(pNode->children, "Wavelengths");
  if (pData) {
    icFloatNumber dStart = 0, dEnd = 0;
    icUInt16Number nSteps = 0;

    if (!icXmlParseFloat(icXmlAttrValue(pData, "start"), dStart) ||
        !icXmlParseFloat(icXmlAttrValue(pData, "end"), dEnd) || dStart >= dEnd ||
        !icXmlParseU16(icXmlAttrValue(pData, "steps"), nSteps) || nSteps < 2 ||
        nSteps != nInputChannels) {
      parseStr += "Invalid Spectral Range\n";
      return false;
    }
    m_Range.start = icFtoF16(dStart);
    m_Range.end = icFtoF16(dEnd);
    if (m_Range.start >= m_Range.end) {
      parseStr += "Invalid Spectral Range after float16 encoding\n";
      return false;
    }
    m_Range.steps = nSteps;
  }

  SetSize(nInputChannels, nOutputChannels, m_Range);
  if (!m_pWhite) {
    parseStr += "Unable to SetSize\n";
    return false;
  }

  pData = icXmlFindNode(pNode->children, "WhiteData");
  if (pData) {

    if (!CIccFloatArray::ParseArray(m_pWhite, m_Range.steps, pData->children))
      return false;
  }
  else {
    parseStr += "Missing White Data\n";
    return false;
  }

  return true;
}

bool CIccMpeXmlReflectanceObserver::ToXml(std::string &xml, std::string blanks/* = ""*/)
{
  const size_t bufSize = 128;
  char buf[bufSize];
  snprintf(buf, bufSize, "<ReflectanceObserverElement InputChannels=\"%d\" OutputChannels=\"%d\" Flags=\"%d\"", NumInputChannels(), NumOutputChannels(), m_flags);
  xml += blanks + buf;

  if (m_nReserved) {
    snprintf(buf, bufSize, " Reserved=\"%u\"", (unsigned int) m_nReserved);
    xml += buf;
  }
  xml += ">\n";

  snprintf(buf, bufSize, "  <Wavelengths start=\"" icXmlHalfFmt "\" end=\"" icXmlHalfFmt "\" steps=\"%d\"/>\n", icF16toF(m_Range.start), icF16toF(m_Range.end), m_Range.steps);
  xml += buf;

  int i;

  if (m_pWhite) {
    xml += blanks + "  <WhiteData>\n";

    xml += blanks + "   ";
    for (i=0; i<(int)m_Range.steps; i++) {
      snprintf(buf, bufSize, " " icXmlFloatFmt, m_pWhite[i]);
      xml += buf;
    }
    xml += "\n";

    xml += blanks + "  </WhiteData>\n";
  }

  xml += blanks + "</ReflectanceObserverElement>\n";

  return true;
}

#ifdef USEICCDEVNAMESPACE
}
#endif
