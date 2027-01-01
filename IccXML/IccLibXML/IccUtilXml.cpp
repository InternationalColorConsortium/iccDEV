/** @file
    File:       IccUtilXml.cpp

    Contains:   Implementation of XML conversion utilities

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
#include <cstdlib>  /* std::strtoul, std::strtoull */
#include <cerrno>   /* errno, ERANGE */
#include <cstdio>   /* fopen, fseek, ftell, fread - icXmlReadFileBounded */
#include "IccFileUtil.h" /* icSanitizeConsoleText - icXmlSanitizedErrorHandler (#2698) */
#include "libxml/relaxng.h"
#include <new>      /* std::nothrow - icXmlReadFileBounded */
#include <string>   /* std::string, std::to_string */
#include <time.h>
#include <cctype>
#include "IccUtilXml.h"
#include "IccConvertUTF.h"
#include "IccTagFactory.h"

#ifdef WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#ifdef GetClassName
#undef GetClassName
#endif
#ifdef max
#undef max
#endif
#ifdef min
#undef min
#endif
#endif
#include <cstring> /* C strings strcpy, memcpy ... */
#include <cmath>  /* nanf */
#include <limits>
#include <type_traits>



// CIccUTF16String is now implemented in IccProfLib/IccUtil.cpp

const char *icFixXml(std::string &buf, const char *szStr)
{
  buf = "";
  while (*szStr) {
    switch (*szStr) {
    case '\'':
      buf += "&apos;";
      break;
    case '&':
      buf += "&amp;";
      break;
    case '\"':
      buf += "&quot;";
      break;
    case '<':
      buf += "&lt;";
      break;
    case '>':
      buf += "&gt;";
      break;
    // An XML parser turns a raw tab, LF or CR in an attribute value into a
    // space, and a raw CR in text into LF; a character reference keeps each.
    case '\t':
      buf += "&#9;";
      break;
    case '\n':
      buf += "&#10;";
      break;
    case '\r':
      buf += "&#13;";
      break;
    default:
      buf += *szStr;
    }
    szStr++;
  }

  return buf.c_str();
}

// XML 1.0 section 2.2 admits tab, LF, CR, U+0020-U+D7FF, U+E000-U+FFFD and
// U+10000-U+10FFFF, and nothing else.  No escape helps: "&#1;" is as
// ill-formed as the byte itself.  Surrogates, overlong forms and values past
// U+10FFFF are malformed UTF-8 and fail icIsLegalUTF8Sequence.
bool icXmlIsLegalText(const char *szText, size_t nLen)
{
  const UTF8 *ptr = (const UTF8*)szText;
  const UTF8 *end = ptr + nLen;

  while (ptr < end) {
    UTF8 c = *ptr;
    if (c < 0x80) {
      if (c < 0x20 && c != '\t' && c != '\n' && c != '\r')
        return false;
      ptr++;
      continue;
    }
    if (!icIsLegalUTF8Sequence(ptr, end))
      return false;
    int n = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : 2;
    // U+FFFE and U+FFFF, the only legal UTF-8 XML still excludes
    if (n == 3 && c == 0xEF && ptr[1] == 0xBF && (ptr[2] == 0xBE || ptr[2] == 0xBF))
      return false;
    ptr += n;
  }

  return true;
}

// Escape a string for use as the *text of an XML comment*, which is a different
// problem from icFixXml above.  Entity references are not recognised inside a
// comment, so icFixXml's "&amp;"/"&lt;" substitutions would appear literally
// there; conversely '<' and '&' are perfectly legal comment text.  What XML 1.0
// section 2.5 does forbid is the two-character sequence "--" anywhere in a
// comment, and a '-' immediately before the closing "-->".
//
// This matters because the only strings passed here are tag/type signatures
// taken from a possibly corrupt profile.  icGetSigStr falls back to an "%08Xh"
// rendering when a signature byte is non-printable, but '-' *is* printable and
// so is passed straight through: a fuzzed signature such as "a--b" would emit a
// malformed comment and render the whole document unparseable -- precisely the
// whole-document loss that emitting the comment is meant to avoid.  Mapping '-'
// to '_' removes both the "--" and the trailing-'-' hazard in one step, and any
// byte outside printable ASCII is folded to '?' so the comment stays readable
// and encoding-safe.
const char *icFixXmlComment(std::string &buf, const char *szStr)
{
  buf = "";
  while (*szStr) {
    icUInt8Number c = (icUInt8Number)*szStr;
    if (c == '-')
      buf += '_';
    else if (c < 0x20 || c > 0x7E)
      buf += '?';
    else
      buf += (char)c;
    szStr++;
  }

  return buf.c_str();
}

const char *icFixXml(char *szDest, const char *szStr)
{
  char *m_ptr = szDest; 

  while (*szStr) {
    switch (*szStr) {
    case '\'':
      strcpy(m_ptr, "&apos;");
      m_ptr += 6;
      break;
    case '&':
      strcpy(m_ptr, "&amp;");
      m_ptr += 5;
      break;
    case '\"':
      strcpy(m_ptr, "&quot;");
      m_ptr += 6;
      break;
    case '<':
      strcpy(m_ptr, "&lt;");
      m_ptr += 4;
      break;
    case '>':
      strcpy(m_ptr, "&gt;");
      m_ptr += 4;
      break;
    case '\t':
      strcpy(m_ptr, "&#9;");
      m_ptr += 4;
      break;
    case '\n':
      strcpy(m_ptr, "&#10;");
      m_ptr += 5;
      break;
    case '\r':
      strcpy(m_ptr, "&#13;");
      m_ptr += 5;
      break;
    default:
      *m_ptr++ = *szStr;
    }
    szStr++;
  }
  *m_ptr = '\0';

  return szDest;
}

// icUtf16ToUtf8 and icUtf8ToUtf16 are now implemented in IccProfLib/IccUtil.cpp

const char *icAnsiToUtf8(std::string &buf, const char *szSrc)
{
  if (!szSrc) {
    buf.clear();
    return buf.c_str();
  }
#ifdef WIN32
  size_t len = strlen(szSrc)+1;
  wchar_t *szUnicodeBuf = (wchar_t*)malloc(len*sizeof(icUInt16Number)*2);
  char *szBuf = (char*)malloc(len*2);

  size_t n;

  n=MultiByteToWideChar(CP_ACP, 0, szSrc, (int)len-1, szUnicodeBuf, (int)len*2);
  szUnicodeBuf[n] = '\0';

  n = WideCharToMultiByte(CP_UTF8, 0, (const wchar_t*)szUnicodeBuf, (int)n, szBuf, (int)len*2, 0, NULL);
  szBuf[n] = '\0';

  buf = szBuf;

  free(szBuf);
  free(szUnicodeBuf);
#else
  // The source is a NUL-terminated string: CIccTagText's buffer, libxml2 node
  // content, or a file buffer its reader terminates.  This used to be
  // strnlen(szSrc, 256) (#740, "CFL-001"), which silently truncated every
  // text longer than 256 bytes on non-Windows builds - a charTargetTag's
  // CGATS data, any textType - while the Windows branch above copied it whole.
  // The overread #740 guarded against comes from FIXED-SIZE name fields, not
  // from text, and a constant was the wrong bound for both: it truncated text
  // and still let a full 32-byte field be read 224 bytes past its end.  A
  // caller holding a fixed-size field passes its size to the bounded overload
  // below instead.
  buf = szSrc;
#endif
  return buf.c_str();
}

const char *icUtf8ToAnsi(std::string &buf, const char *szSrc)
{
  if (!szSrc) {
    buf.clear();
    return buf.c_str();
  }
#ifdef WIN32
  size_t len = strlen(szSrc)+1;
  wchar_t *szUnicodeBuf = (wchar_t*)malloc(len*sizeof(icUInt16Number)*2);
  char *szBuf = (char*)malloc(len*2);

  size_t n;

  n=MultiByteToWideChar(CP_UTF8, 0, szSrc, (int)len, szUnicodeBuf, (int)len*2);
  szUnicodeBuf[n] = '\0';

  n = WideCharToMultiByte(CP_ACP, 0, (const wchar_t*)szUnicodeBuf, (int)n, szBuf, (int)len*2, "?", NULL);
  szBuf[n] = '\0';

  buf = szBuf;

  free(szBuf);
  free(szUnicodeBuf);
#else
  // Converted whole, for the reasons given in icAnsiToUtf8() above; a
  // fixed-size field goes through the bounded overload below.
  buf = szSrc;
#endif
  return buf.c_str();
}

/**
 * icAnsiToUtf8() / icUtf8ToAnsi() for a source that is a FIXED-SIZE field and
 * need not be NUL-terminated - a colorant name, a named-colour prefix, suffix
 * or root name, each 32 bytes.  At most nMaxLen bytes of szSrc are read; the
 * conversion stops at the first NUL within them, or after nMaxLen.
 *
 * The bounded prefix is copied into a terminated string and handed to the
 * unbounded conversion, so both platforms' code paths are shared rather than
 * duplicated, and the WIN32 branch gains the same bound without new
 * platform-specific code.
 */
static std::string icXmlBoundedCopy(const char *szSrc, size_t nMaxLen)
{
  if (!szSrc)
    return std::string();

  const void *pNul = memchr(szSrc, '\0', nMaxLen);
  size_t n = pNul ? (size_t)((const char*)pNul - szSrc) : nMaxLen;

  return std::string(szSrc, n);
}

const char *icAnsiToUtf8(std::string &buf, const char *szSrc, size_t nMaxLen)
{
  return icAnsiToUtf8(buf, icXmlBoundedCopy(szSrc, nMaxLen).c_str());
}

const char *icUtf8ToAnsi(std::string &buf, const char *szSrc, size_t nMaxLen)
{
  return icUtf8ToAnsi(buf, icXmlBoundedCopy(szSrc, nMaxLen).c_str());
}

class CIccDumpXmlCLUT : public IIccCLUTExec
{
public:
  CIccDumpXmlCLUT(std::string *xml, icConvertType nType, std::string blanks, icUInt16Number nSamples, icUInt8Number nPixelsPerRow)
  {
    m_xml = xml;
    m_nType = nType;
    m_blanks = blanks;
    m_nSamples = nSamples;
    m_nPixelsPerRow = nPixelsPerRow;
    m_nCurPixel = 0;
  }

  virtual void PixelOp(icFloatNumber* /*pGridAdr*/, icFloatNumber* pData)
  {
    int i;
    const size_t bufSize = 128;
    char buf[bufSize];
    std::string row;

    if (!(m_nCurPixel % m_nPixelsPerRow))
      row += m_blanks;

    switch(m_nType) {
      case icConvert8Bit:
        for (i=0; i<m_nSamples; i++) {
          // Clamp to [0,1] (the !(v>=0) test also catches NaN) before scaling:
          // CLUT sample data from a malformed profile may fall outside the
          // normalized range, and an out-of-range float->uint cast is UB. The
          // sibling scalar serializer (icXmlDumpArrayValue) clamps the same way.
          icFloatNumber v = pData[i];
          if (!(v >= 0.0)) v = 0.0;
          else if (v > 1.0) v = 1.0;
          snprintf(buf, bufSize, " %3d", (icUInt8Number)(v*255.0 + 0.5));
          row += buf;
        }
        break;
      case icConvert16Bit:
        for (i=0; i<m_nSamples; i++) {
          icFloatNumber v = pData[i];
          if (!(v >= 0.0)) v = 0.0;
          else if (v > 1.0) v = 1.0;
          snprintf(buf, bufSize, " %5d", (icUInt16Number)(v*65535.0 + 0.5));
          row += buf;
        }
        break;
      case icConvertFloat:
      default:
        for (i=0; i<m_nSamples; i++) {
          snprintf(buf, bufSize, " " icXmlFloatFmt, pData[i]);
          row += buf;
        }
        break;
    }
    m_nCurPixel++;
    if (!(m_nCurPixel % m_nPixelsPerRow)) {
      row += "\n";
    }

    // libxml2 2.13.0 moved the XML_MAX_TEXT_LENGTH check into xmlSAX2Text, so
    // a CLUT whose values exceed 10 MB in one text node is refused on read even
    // though the document as a whole is bounded. Break the run into separate
    // text nodes with a comment between them; the reader joins the text
    // siblings and skips the comment when rebuilding the array.
    //
    // The decision is driven by the byte count alone, and is taken BEFORE this
    // pixel is appended. Both details are load bearing:
    //   - Gating it on a row boundary would never fire for a CLUT with one
    //     input dimension, because Init() leaves NumPoints() == GridPoints[0]
    //     == nPixelsPerRow (IccTagLut.cpp), i.e. the whole table is a single
    //     row -- exactly the profile shape this is meant to bound.
    //   - Deciding first keeps the invariant node <= kMaxTextNodeBytes. Testing
    //     after the append would let a node reach the threshold plus a whole
    //     pixel, and snprintf caps a sample at bufSize, so a wide float row is
    //     not negligible against the margin below the cap.
    // The split therefore lands between pixels rather than between rows.
    static const size_t kMaxTextNodeBytes = 8ULL * 1024 * 1024;
    if (m_nTextNodeBytes && m_nTextNodeBytes + row.size() > kMaxTextNodeBytes) {
      *m_xml += m_blanks + "<!-- TableData continuation -->\n";
      m_nTextNodeBytes = 0;
    }
    *m_xml += row;
    m_nTextNodeBytes += row.size();
  }

  void Finish()
  {
    if (m_nCurPixel % m_nPixelsPerRow) {
      *m_xml += "\n";
    }
  }

  std::string *m_xml;
  icConvertType m_nType;
  std::string m_blanks;
  icUInt16Number m_nSamples;
  icUInt8Number m_nPixelsPerRow;
  icUInt32Number m_nCurPixel;
  size_t m_nTextNodeBytes = 0;
};

bool icCLUTDataToXml(std::string &xml, CIccCLUT *pCLUT, icConvertType nType, std::string blanks, 
                     bool bSaveGridPoints/*=false*/)
{
  if (!pCLUT)
    return false;

  const size_t bufSize = 128;
  char buf[bufSize];
  int nStartType = nType;
  if (nType == icConvertVariable) {
    nType = pCLUT->GetPrecision()==1 ? icConvert8Bit : icConvert16Bit;
  }

  if (bSaveGridPoints) {
    xml += blanks + "  <GridPoints>";
    int i;

    for (i=0; i<pCLUT->GetInputDim(); i++) {
      if (i)
        snprintf(buf, bufSize, " %d", pCLUT->GridPoint(i));
      else
        snprintf(buf, bufSize, "%d", pCLUT->GridPoint(i));
      xml += buf;
    }
    xml += "</GridPoints>\n";
  }

  int nPixelsPerRow = pCLUT->GridPoint(0);

  // if the CLUT has no GridPoints, profile is invalid
  if (nPixelsPerRow == 0) {
    printf("\nError! - CLUT Table not found.\n");
    return false;
  }

  CIccDumpXmlCLUT dumper(&xml, nType, blanks + "   ", pCLUT->GetOutputChannels(), nPixelsPerRow);

  xml += blanks + "  <TableData";

  if (nStartType == icConvertVariable && nType == icConvert8Bit) {
    snprintf(buf, bufSize, " Precision=\"1\"");
    xml += buf;
  }

  xml += ">\n";

  pCLUT->Iterate(&dumper);

  dumper.Finish();

  xml += blanks + "  </TableData>\n";

  return true;

}

bool icCLUTToXml(std::string &xml, CIccCLUT *pCLUT, icConvertType nType, std::string blanks, 
                 bool bSaveGridPoints/*=false*/, const char *szExtraAttrs/*=""*/, const char *szName/*="CLUT"*/)
{
  if (!pCLUT)
    return false;

  const size_t bufSize = 128;
  char buf[bufSize];
  xml += blanks + "<" + szName;

  if (!bSaveGridPoints) {
    snprintf(buf, bufSize, " GridGranularity=\"%d\"", pCLUT->GridPoint(0));
    xml += buf;
  }

   if (szExtraAttrs && *szExtraAttrs) {
    xml += szExtraAttrs;
  }
  xml += ">\n";

  icCLUTDataToXml(xml, pCLUT, nType, blanks, bSaveGridPoints);

  xml += blanks + "</" + szName + ">\n";
  return true;
}

icFloatNumber icXmlStrToFloat(const xmlChar *szStr)
{
  float f=0.0;
  sscanf((const char*)szStr, "%f", &f);

  return (icFloatNumber)f;
}

icSignature icXmlStrToSig(const char *szStr)
{
  return icGetSigVal(szStr);
}

const char *icXmlAttrValue(xmlAttr *attr, const char *szDefault)
{
  if (attr && attr->children && attr->children->type == XML_TEXT_NODE && attr->children->content)
    return (const char*)attr->children->content;

  return szDefault;
}

const char *icXmlAttrValue(xmlNode *pNode, const char *szName, const char *szDefault)
{
  xmlAttr *attr = icXmlFindAttr(pNode, szName);
  if (attr) {
    return icXmlAttrValue(attr, szDefault);
  }
  return szDefault;
}

icUInt32Number icXmlGetChildSigVal(xmlNode *pNode)
{
  if (!pNode || !pNode->children || !pNode->children->content)
    return 0;

  return icGetSigVal((const char*)pNode->children->content);
}

static int hexValue(char c)
{
  if (c>='0' && c<='9')
    return c-'0';
  if (c>='A' && c<='F')
    return c-'A'+10;
  if (c>='a' && c<='f')
    return c-'a'+10;
  return -1;
}


icUInt32Number icXmlGetHexData(void *pBuf, const char *szText, icUInt32Number nBufSize)
{
  unsigned char *pDest = (unsigned char*)pBuf;
  icUInt32Number rv =0;

  while( rv<nBufSize && *szText ) {
    int c1=hexValue(szText[0]);
    int c2=hexValue(szText[1]);
    if (c1>=0 && c2>=0) {
      *pDest = c1*16+ c2;
      pDest++;
      szText +=2;
      rv++;
    }
    else {
      szText++;
    }
  }
  return rv;
}

bool icXmlValidHexData(const char *szText)
{
  if (!szText)
    return false;

  // icXmlDumpHexData() writes the digits in pairs, 32 bytes to a line, so the
  // only text between pairs is the line break and its indentation.  Both
  // decoders skip anything they cannot read as a pair, one character at a
  // time, so "0g11" silently gave the single byte 0x11 and a trailing digit
  // was dropped: after one conversion a malformed payload could not be told
  // from a shorter intentional one (#2610).
  while (*szText) {
    if (isspace((unsigned char)*szText)) {
      szText++;
      continue;
    }
    if (hexValue(szText[0]) < 0 || hexValue(szText[1]) < 0)
      return false;
    szText += 2;
  }
  return true;
}

bool icXmlGetHexText(const xmlNode *pNode, std::string &hex)
{
  hex.clear();
  for (const xmlNode *pText = pNode->children; pText; pText = pText->next) {
    if (pText->type == XML_COMMENT_NODE || pText->type == XML_PI_NODE)
      continue;
    if (pText->type != XML_TEXT_NODE && pText->type != XML_CDATA_SECTION_NODE)
      return false;
    if (pText->content)
      hex += (const char*)pText->content;
  }
  return icXmlValidHexData(hex.c_str());
}

icUInt32Number icXmlGetHexDataSize(const char *szText)
{
  icUInt32Number rv =0;

  while(*szText) {
    int c1=hexValue(szText[0]);
    int c2=hexValue(szText[1]);
    if (c1>=0 && c2>=0) {
      szText +=2;
      rv++;
    }
    else {
      szText++;
    }
  }
  return rv;
}

size_t icXmlDumpHexData(std::string &xml, std::string blanks, void *pBuf, size_t nBufSize)
{
  icUInt8Number *m_ptr = (icUInt8Number *)pBuf;
  const size_t bufSize = 15;
  char buf[bufSize];
  size_t i;

  for (i=0; i<nBufSize; i++, m_ptr++) {
    if (!(i%32)) {
      if (i)
        xml += "\n";
      xml += blanks;
    }
    snprintf(buf, bufSize, "%02x", *m_ptr);
    xml += buf;
  }
  if (i) {
    xml += "\n";
  }
  return i;
}

bool icXmlValidateFileCount(size_t value, icUInt32Number &count, std::string &parseStr, const char *filename)
{
  if (value > (size_t)std::numeric_limits<icUInt32Number>::max()) {
    parseStr += "Error! - File '";
    parseStr += filename;
    parseStr += "' exceeds supported XML import size.\n";
    return false;
  }

  count = (icUInt32Number)value;
  return true;
}

/* libxml2 reports a parse or validation error through its own handler, and
 * the default one writes the message, which starts with the document's
 * file name, to stderr as given.  A file name carrying terminal control
 * sequences therefore reached the console raw (#2698), where every path the
 * tools print themselves has been escaped since #2406.  This handler
 * renders the same line as libxml2's default, "file:line: message", with
 * each part passed through icSanitizeConsoleText, so a CSI payload shows as
 * \x1B[... rather than being interpreted.
 *
 * The callback's parameter is const xmlError* from libxml2 2.12 and
 * xmlErrorPtr before it; the typedef decides which signature compiles. */
#if LIBXML_VERSION >= 21200
static void icXmlSanitizedErrorHandler(void *, const xmlError *pError)
#else
static void icXmlSanitizedErrorHandler(void *, xmlErrorPtr pError)
#endif
{
  if (!pError)
    return;
  std::string raw = pError->message ? pError->message : "";
  while (!raw.empty() && (raw[raw.size() - 1] == '\n' || raw[raw.size() - 1] == '\r'))
    raw.erase(raw.size() - 1);
  std::string msg = icSanitizeConsoleText(raw);

  // The module and level words libxml2's own reporter puts between the
  // location and the message ("Relax-NG validity error : ...").  Kept, so a
  // caller that looks for them, as the #2387 contract test does, still
  // finds them.
  const char *szDomain = "";
  switch (pError->domain) {
    case XML_FROM_PARSER:    szDomain = "parser "; break;
    case XML_FROM_NAMESPACE: szDomain = "namespace "; break;
    case XML_FROM_VALID:     szDomain = "validity "; break;
    case XML_FROM_RELAXNGP:  szDomain = "Relax-NG parser "; break;
    case XML_FROM_RELAXNGV:  szDomain = "Relax-NG validity "; break;
    case XML_FROM_IO:        szDomain = "I/O "; break;
    default: break;
  }
  const char *szLevel = (pError->level == XML_ERR_WARNING) ? "warning : " : "error : ";

  if (pError->file && pError->file[0])
    fprintf(stderr, "%s:%d: %s%s%s\n", icSanitizeConsoleText(pError->file).c_str(), pError->line, szDomain, szLevel, msg.c_str());
  else
    fprintf(stderr, "%s%s%s\n", szDomain, szLevel, msg.c_str());
}

void icXmlSetSanitizedErrorHandlers(xmlRelaxNGParserCtxt *pParser, xmlRelaxNGValidCtxt *pValid)
{
  if (pParser)
    xmlRelaxNGSetParserStructuredErrors(pParser, icXmlSanitizedErrorHandler, NULL);
  if (pValid)
    xmlRelaxNGSetValidStructuredErrors(pValid, icXmlSanitizedErrorHandler, NULL);
}

void icXmlSetGlobalSanitizedErrorHandler(bool bOn)
{
  xmlSetStructuredErrorFunc(NULL, bOn ? icXmlSanitizedErrorHandler : NULL);
}

xmlDoc *icXmlReadFileBounded(const char *szFilename, int nOptions, std::string *parseStr)
{
  // Reading the whole document into one buffer replaces libxml2's per-node
  // XML_MAX_TEXT_LENGTH (10 MB) with a whole-document bound, which is the
  // stricter promise: it limits total parsed size instead of the size of any
  // one node, and the streamed path applies no document bound at all. Doing it
  // here also avoids XML_PARSE_HUGE, which would have disabled the
  // nesting-depth and name-length caps for every input - issue #1856.
  //
  // It does NOT, however, exempt a large text node from the cap. That was the
  // original claim here and it is wrong for libxml2 >= 2.13: v2.13.0 moved the
  // check into xmlSAX2Text, so it applies however the input is delivered - see
  // issue #2108. What keeps a large CLUT round-tripping is the writer bounding
  // the text nodes it emits (CIccDumpXmlCLUT::PixelOp, issue #2160), not
  // anything this function does.
  if (!szFilename || !*szFilename)
    return NULL;

  FILE *f = fopen(szFilename, "rb");
  if (!f) {
    if (parseStr) {
      *parseStr += "Unable to open '";
      *parseStr += szFilename;
      *parseStr += "'\n";
    }
    return NULL;
  }

  if (fseek(f, 0, SEEK_END) != 0) {
    fclose(f);
    return NULL;
  }
  long pos = ftell(f);
  if (pos < 0 || fseek(f, 0, SEEK_SET) != 0) {
    fclose(f);
    return NULL;
  }

  // Compared in a width that cannot narrow the bound where long is 32-bit.
  if ((unsigned long long)pos > (unsigned long long)icXmlMaxTextFileBytes) {
    if (parseStr) {
      // Report the bound that was actually compiled in rather than a fixed
      // number, so the message stays true if the constant is retuned.
      *parseStr += "XML file '";
      *parseStr += szFilename;
      *parseStr += "' exceeds " +
                   std::to_string((unsigned long long)icXmlMaxTextFileBytes / (1024 * 1024)) +
                   " MiB limit\n";
    }
    fclose(f);
    return NULL;
  }

  // xmlReadMemory takes the length as int, so icXmlMaxTextFileBytes has to stay
  // inside int range for the (int)len cast below to be lossless. Stated as a
  // compile-time assertion rather than a runtime test: the bound checked just
  // above already refuses anything larger, so a runtime test is unreachable
  // while the constant is 256 MiB, and it would only convert a constant retuned
  // past INT_MAX into a silent NULL return - where this refuses to build.
  static_assert(icXmlMaxTextFileBytes <= (size_t)std::numeric_limits<int>::max(),
                "icXmlMaxTextFileBytes must fit the int length xmlReadMemory takes");

  size_t len = (size_t)pos;

  // Allocated nothrow and reported, matching the other bounded text-buffer
  // sites in this file. At this bound a refused allocation is a plausible
  // outcome rather than a fatal one, and the streaming reader being replaced
  // returned NULL on failure instead of throwing.
  char *buf = new(std::nothrow) char[len ? len : 1];
  if (!buf) {
    if (parseStr) {
      *parseStr += "Out of memory allocating ";
      *parseStr += std::to_string((unsigned long long)len);
      *parseStr += " bytes to parse '";
      *parseStr += szFilename;
      *parseStr += "'\n";
    }
    fclose(f);
    return NULL;
  }

  size_t got = len ? fread(buf, 1, len, f) : 0;
  fclose(f);

  if (got != len) {
    delete[] buf;
    if (parseStr) {
      *parseStr += "Unable to read '";
      *parseStr += szFilename;
      *parseStr += "'\n";
    }
    return NULL;
  }

  // The filename is passed as the document URL so libxml2 keeps reporting
  // errors against it and still resolves relative references the same way
  // xmlReadFile did.
  //
  // libxml2 copies the buffer into the document, so releasing it here does
  // not leave the returned tree pointing at freed memory. Verified under
  // ASAN by clobbering and freeing the buffer before walking the tree.
  /* The parser has no per-call error hook before libxml2 2.13, so the
   * process-wide structured handler is set for the duration of the parse
   * and put back afterwards; xmlSetStructuredErrorFunc with NULL restores
   * the default.  A host that installed its own handler keeps it outside
   * this call. */
  icXmlSetGlobalSanitizedErrorHandler(true);
  xmlDoc *doc = xmlReadMemory(buf, (int)len, szFilename, NULL, nOptions);
  icXmlSetGlobalSanitizedErrorHandler(false);
  delete[] buf;

  return doc;
}

xmlAttr *icXmlFindAttr(xmlNode *pNode, const char *szAttrName)
{
  if (!pNode) return NULL;

  xmlAttr *attr;

  for (attr = pNode->properties; attr; attr = attr->next) {
    if (attr->type != XML_ATTRIBUTE_NODE)
      continue;

    if (!icXmlStrCmp(attr->name, szAttrName)) {
      return attr;
    }
  }

  return NULL;
}

xmlNode *icXmlFindNode(xmlNode *pNode, const char *szNodeName)
{
  if (!pNode) return NULL;

  for (; pNode; pNode = pNode->next) {
    if (pNode->type != XML_ELEMENT_NODE)
      continue;

    if (!icXmlStrCmp(pNode->name, szNodeName)) {
      return pNode;
    }
  }

  return NULL;
}

icUInt32Number icXmlNodeCount(xmlNode *pNode, const char *szNodeName)
{
  icUInt32Number rv = 0;
  for (; pNode; pNode = pNode->next) {
    if (pNode->type == XML_ELEMENT_NODE &&
        !icXmlStrCmp(pNode->name, szNodeName)) {
      rv++;
    }
  }
  return rv;
}

icUInt32Number icXmlNodeCount2(xmlNode *pNode, const char *szNodeName1, const char *szNodeName2)
{
  icUInt32Number rv = 0;
  for (; pNode; pNode = pNode->next) {
    if (pNode->type == XML_ELEMENT_NODE &&
      (!icXmlStrCmp(pNode->name, szNodeName1) || !icXmlStrCmp(pNode->name, szNodeName2))) {
      rv++;
    }
  }
  return rv;
}

icUInt32Number icXmlNodeCount3(xmlNode *pNode, const char *szNodeName1, const char *szNodeName2, const char *szNodeName3)
{
  icUInt32Number rv = 0;
  for (; pNode; pNode = pNode->next) {
    if (pNode->type == XML_ELEMENT_NODE &&
      (!icXmlStrCmp(pNode->name, szNodeName1) || !icXmlStrCmp(pNode->name, szNodeName2) || !icXmlStrCmp(pNode->name, szNodeName3))) {
      rv++;
    }
  }
  return rv;
}

template <class T, icTagTypeSignature Tsig>
CIccXmlArrayType<T, Tsig>::CIccXmlArrayType()
{
  m_pBuf = NULL;
  m_nSize = 0;
}

template <class T, icTagTypeSignature Tsig>
CIccXmlArrayType<T, Tsig>::~CIccXmlArrayType()
{
  free(m_pBuf);
}

template <class T, icTagTypeSignature Tsig>
bool CIccXmlArrayType<T, Tsig>::ParseArray(xmlNode *pNode)
{
  char scanType[2] = {0};
  scanType[0] = (Tsig == icSigFloatArrayType ? 'f' : 'n');
  scanType[1] = 0;

  icUInt32Number n = icXmlNodeCount(pNode, scanType);
  
  if (n) {
    if (!SetSize(n))
      return false;
    return ParseArray(m_pBuf, m_nSize, pNode);
  }

  for ( ;pNode && pNode->type!= XML_TEXT_NODE && pNode->type!= XML_CDATA_SECTION_NODE; pNode=pNode->next);

  if (!pNode || !pNode->content)
    return false;

  // The CLUT writer splits data that would exceed XML_MAX_TEXT_LENGTH into
  // several text nodes separated by a comment (CIccDumpXmlCLUT::PixelOp), so
  // one array's values can arrive as a run of siblings; step over the
  // separators and concatenate. Stop at anything that is not text, CDATA or a
  // comment rather than refusing the array outright: callers such as the three
  // CIccTagXmlNamedColor2 device-coord branches ignore this return value and
  // read GetSize(), so turning an odd-but-parseable node list into an empty
  // array would silently drop data instead of reporting an error.
  std::string text;
  for (xmlNode *pText = pNode; pText; pText = pText->next) {
    if (pText->type == XML_COMMENT_NODE)
      continue;
    if ((pText->type != XML_TEXT_NODE && pText->type != XML_CDATA_SECTION_NODE) ||
        !pText->content) {
      break;
    }
    text += (const char*)pText->content;
  }

  n = ParseTextCount(text.c_str());

  if (!n || !SetSize(n))
    return false;

  return ParseText(m_pBuf, m_nSize, text.c_str()) == m_nSize;
}

template <class T, icTagTypeSignature Tsig>
bool CIccXmlArrayType<T, Tsig>::ParseTextArray(const char *szText)
{
  icUInt32Number n = ParseTextCount(szText);

  if (n) {
    if (!SetSize(n))
      return false;

    return ParseText(m_pBuf, m_nSize, szText)==m_nSize;
  }

  return false;
}

template <class T, icTagTypeSignature Tsig>
bool CIccXmlArrayType<T, Tsig>::ParseTextArray(xmlNode *pNode)
{
  // Same split-aware join as ParseArray above: the element may hold several
  // text children with comment separators between them, so the first child
  // alone is no longer necessarily the whole array. Stops at the first child
  // that is not text, CDATA or a comment, which leaves the previous behaviour
  // (first child must be text, or the array is refused) intact.
  std::string text;

  if (!pNode)
    return false;

  for (xmlNode *child = pNode->children; child; child = child->next) {
    if (child->type == XML_COMMENT_NODE)
      continue;
    if ((child->type != XML_TEXT_NODE && child->type != XML_CDATA_SECTION_NODE) ||
        !child->content) {
      break;
    }
    text += (const char*)child->content;
  }

  return !text.empty() && ParseTextArray(text.c_str());
}

template <class T, icTagTypeSignature Tsig>
bool CIccXmlArrayType<T, Tsig>::ParseTextArrayNum(const char *szText, size_t num, std::string &parseStr)
{
  icUInt32Number n = ParseTextCountNum(szText, num, parseStr);
  if (n) {	  
    if (!SetSize(n))
      return false;
    return ParseText(m_pBuf, m_nSize, szText)==m_nSize;
  }

  return false;
}

template <class T, icTagTypeSignature Tsig>
bool CIccXmlArrayType<T, Tsig>::DumpArray(std::string &xml, std::string blanks, T *buf, icUInt32Number nBufSize, 
                                          icConvertType nType,  icUInt8Number nColumns)
{
  const size_t strSize = 200;
  char str[strSize];

  if (!nColumns) nColumns = 1;
  icUInt32Number i;

  for (i=0; i<nBufSize; i++) {
    if (!(i%nColumns)) {
      xml += blanks;
    }
    else {
      xml += " ";
    }
    
    T value = buf[i];
    if constexpr (std::is_floating_point<T>::value) {
        if (!std::isfinite(value))
          value = 0;
    }

    switch (Tsig) {
      case icSigUInt8ArrayType:
        if (value < 0) value = 0;
        if constexpr (std::numeric_limits<T>::max() > 255) {
          if (value > 255) value = 255;
        }
        switch (nType) {
          case icConvert8Bit:
          default:
            snprintf(str, strSize, "%u", (icUInt8Number)value);
            break;

          case icConvert16Bit:
            if (value > 1.0) value = 1.0;
            snprintf(str, strSize, "%u", (icUInt16Number)((icFloatNumber)value * 65535.0 / 255.0 + 0.5));
            break;

          case icConvertFloat:
            snprintf(str, strSize, icXmlFloatFmt, (icFloatNumber)value / 255.0);
            break;
        }
        break;

      case icSigUInt16ArrayType:
        if (value < 0) value = 0;
        if constexpr (std::numeric_limits<T>::max() > 65535) {
          if (value > 65535) value = 65535;
        }
        switch (nType) {
          case icConvert8Bit:
            snprintf(str, strSize, "%u", (icUInt16Number)((icFloatNumber)value * 255.0 / 65535.0 + 0.5));
            break;

          case icConvert16Bit:
          default:
            snprintf(str, strSize, "%u", (icUInt16Number)value);
            break;

          case icConvertFloat:
            snprintf(str, strSize, icXmlFloatFmt, (icFloatNumber)value / 65535.0);
            break;
        }
        break;

      case icSigUInt32ArrayType:
        if (value < 0) value = 0;
        if constexpr (std::numeric_limits<T>::max() > std::numeric_limits<uint32_t>::max()) {
          if (value > std::numeric_limits<uint32_t>::max()) value = std::numeric_limits<uint32_t>::max();
        }
        snprintf(str, strSize, "%u", (unsigned int)value);
        break;
      
      case icSigUInt64ArrayType:
        // unused
        break;
        
      case icSigFloatArrayType:
      case icSigFloat32ArrayType:
      case icSigFloat64ArrayType:
        switch (nType) {
          case icConvert8Bit:
            if (value < 0) value = 0;
            if (value > 1.0) value = 1.0;
            snprintf(str, strSize, "%u", (icUInt8Number)(value * 255.0 + 0.5));
            break;

          case icConvert16Bit:
            if (value < 0) value = 0;
            if (value > 1.0) value = 1.0;
            snprintf(str, strSize, "%u", (icUInt16Number)(value * 65535.0 + 0.5));
            break;

          case icConvertFloat:
          default:
            snprintf(str, strSize, icXmlFloatFmt, (icFloatNumber)value);
        }
        break;
    }
    xml += str;
    if (i%nColumns == (icUInt32Number)(nColumns-1)) {
      xml += "\n";
    }
  }

  if (i%nColumns) {
    xml += "\n";
  }

  return true;
}

// for multi-platform support
// replaced "_inline" with "inline"
static inline bool icIsNumChar(char c)
{
  if ((c>='0' && c<='9') || c=='.' || c=='+' || c=='-' || c=='e' || c == 'n' || c == 'a')
    return true;
  return false;
}

// function used when checking contents of a file
// count the number of entries.
template <class T, icTagTypeSignature Tsig>
icUInt32Number CIccXmlArrayType<T, Tsig>::ParseTextCountNum(const char *szText, size_t num, std::string &parseStr)
{
  icUInt32Number n = 0;
  bool bInNum = false;
  //icUInt32Number count = 1;
  
  //while (*szText) {
  for (icUInt32Number i=0; i<num; i++) {
    if (icIsNumChar(*szText)) {
      if (!bInNum) {
        bInNum = true;
      }
    }
    else if (bInNum && !strncmp(szText, "#QNAN", 5)) { //Handle 1.#QNAN000 (non a number)
      i+=4;
      szText+=4;
    }
    // an invalid character is encountered (not digit and not space)
    else if ( i <= num && !isspace(*szText) ) {
      const size_t lineSize = 100;
      char line[lineSize];
      snprintf(line, lineSize, "Data '%c' in position %d is not a number. ", *szText, (unsigned int) i );
      parseStr += line;
      return false;
    }
    else if (bInNum) { //char is a space
      n++;
      bInNum = false;
    }
    szText++;
    //count++;
  }
  if (bInNum) {
    n++;
  }

  return n;
}

template <class T, icTagTypeSignature Tsig>
icUInt32Number CIccXmlArrayType<T, Tsig>::ParseTextCount(const char *szText)
{
  icUInt32Number n = 0;
  bool bInNum = false;

  while (*szText) {
    if (icIsNumChar(*szText)) {
      if (!bInNum) {
        bInNum = true;
      }
    }
    else if (bInNum && !strncmp(szText, "#QNAN", 5)) { //Handle 1.#QNAN000 (non a number)
      szText+=4;
    }
    else {
      // A float array holds numbers and white space only.  This counter is
      // where the whole body is seen -- ParseText() stops after the values it
      // was asked for -- so trailing text such as "0.1 0.2 xyz" is caught
      // here; a count of 0 refuses the array (#2884).
      if constexpr (std::is_floating_point<T>::value) {
        if (!isspace((unsigned char)*szText))
          return 0;
      }
      if (bInNum) {
        n++;
        bInNum = false;
      }
    }
    szText++;
  }
  if (bInNum) {
    n++;
  }

  return n;
}

// because VisualC has some really bad macros and doesn't test with standard templates
#undef max

// clip the input value to the valid output range
template<typename T, typename F>
T clipTypeRange( const F &input )
{
  if constexpr (std::numeric_limits<T>::is_integer && !std::numeric_limits<F>::is_integer) {
    using limit_type = long double;
    const auto value = static_cast<limit_type>(input);
    const auto upper = static_cast<limit_type>(std::numeric_limits<T>::max());
    const auto lower = static_cast<limit_type>(std::numeric_limits<T>::lowest());

    if (value > upper)
      return std::numeric_limits<T>::max();
    if (value < lower) // not min, which is a positive small number for floating point
      return std::numeric_limits<T>::lowest();
  }
  else {
    if (input > std::numeric_limits<T>::max())
      return std::numeric_limits<T>::max();
    if (input < std::numeric_limits<T>::lowest()) // not min, which is a positive small number for floating point
      return std::numeric_limits<T>::lowest();
  }
  if ( !std::numeric_limits<F>::is_integer && std::isnan(input) )
    return T(0);    // flush NaN to zero
  return T(input);  // passed all the checks, just cast it
}

// special case when types are equal
double clipTypeRange( const double &input )
{
  return input;
}

// special case when types are equal
float clipTypeRange( const float &input )
{
  return input;
}

// #2401: ONE conversion, shared by both spellings of an array body.
//
// An <Array>/<Data> body may be written as text ("256 255 300 -1") or as a run
// of <n> elements.  ParseText() clipped with clipTypeRange<T>(atof(...)) while
// ParseArray()'s element branch cast atol() straight to T, so <n>256</n> in a
// uInt8Array wrapped to 0 where the identical text array clipped to 255.  Two
// implementations that merely happen to agree drift again, so they now have
// one: agreement is structural here, not a coincidence the tests have to keep
// re-checking.
//
// Integers are parsed integrally rather than through atof().  atol() was exact
// for the whole uInt64 range on LP64, and routing those values through a
// double's 53-bit mantissa would have LOST fidelity that the element form
// already had -- 9007199254740993 landing as ...92.  It also avoids
// clipTypeRange()'s (long double)max() comparison, which on a platform where
// long double == double rounds UINT64_MAX up to 2^64, so the saturation test
// fails and the cast is undefined.  Every integer instantiation of this
// template is unsigned, which is why "below the range" is simply zero.
template<typename T>
static T icParseArrayValue(const char *num)
{
  // Skipped once, before anything else looks at the token.  Keeping this inside
  // the integer branch would make the NaN literal test below whitespace
  // sensitive: a pretty-printed "<n>\n  nan\n</n>" would miss strncmp() and
  // fall through to clipTypeRange(), which flushes NaN to zero, while the
  // unindented spelling produced a real NaN.
  const char *p = num;
  while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r')
    p++;

  // Long-standing special case kept from ParseText(): a real NaN for floating
  // point, zero for integers, which cannot represent one.
  if (!strncmp(p, "nan", 3) || !strncmp(p, "-nan", 4)) {
    if (std::is_floating_point<T>())
      return (T)nanf(p);
    return (T)0;
  }

  if constexpr (std::numeric_limits<T>::is_integer) {
    static_assert(!std::numeric_limits<T>::is_signed,
                  "negative values are clipped to zero here, which is only the "
                  "right lower bound while every integer instantiation of "
                  "CIccXmlArrayType is unsigned");

    // A token carrying a decimal point or an exponent is not an integer
    // literal, and strtoull() would stop at the '.' and read "1e300" as 1.
    bool bFloatToken = false;
    for (const char *q = p; *q; q++) {
      if (*q == '.' || *q == 'e' || *q == 'E') {
        bFloatToken = true;
        break;
      }
    }

    if (!bFloatToken) {
      if (*p == '-')
        return (T)0;    // clip below the range, as clipTypeRange() did

      errno = 0;
      char *end = nullptr;
      unsigned long long v = strtoull(p, &end, 10);
      if (errno == ERANGE ||
          v > (unsigned long long)std::numeric_limits<T>::max())
        return std::numeric_limits<T>::max();
      return (T)v;
    }

    // Float-shaped token in an integer array.  Saturate in double space rather
    // than deferring to clipTypeRange(): its bound is (long double)max(), and
    // where long double == double (MSVC x64/ARM64) that rounds UINT64_MAX up to
    // 2^64, so "1.8446744073709552e19" fails the > test and the cast to
    // uint64_t is undefined.  Comparing >= against the same rounded-up bound
    // saturates instead.  atol() was defined here before this change, so this
    // path must not be the one that introduces UB.
    double d = atof(p);
    if (std::isnan(d) || d <= 0.0)
      return (T)0;
    if (d >= (double)std::numeric_limits<T>::max())
      return std::numeric_limits<T>::max();
    return (T)d;
  }
  else {
    return clipTypeRange<T>(atof(p));
  }
}

// True when every whitespace-separated token of szText is a complete, finite
// number within T's range; always true for the integer arrays.
//
// ICC.1:2022 4.3 excludes infinities and NaN from a float32Number, and the
// float arrays had no way to refuse a bad value (#2884): ParseText() splits on
// any character that is not part of a number, so "abc" read as the token "a"
// and "inf" as "n", both atof()'d to 0; a literal "nan" or "-nan" became a real
// NaN; and a value beyond the type's range was clipped to its maximum.  Each
// came out of iccFromXml as "parsed and saved correctly".  The JSON reader
// refuses the same values.
template <typename T>
static bool icXmlFloatTokenValid(const char *szToken)
{
  if constexpr (!std::is_floating_point<T>::value) {
    (void)szToken;
    return true;
  }
  else if constexpr (sizeof(T) <= sizeof(icFloat32Number)) {
    icFloatNumber v;
    return icXmlParseFloat(szToken, v);
  }
  else {
    char *end = nullptr;
    double d = strtod(szToken, &end);
    return end != szToken && !*end && std::isfinite(d);
  }
}

// The same test over a NUL-terminated body of whitespace-separated tokens --
// one <f>/<n> element's text.
template <typename T>
static bool icXmlFloatTextValid(const char *szText)
{
  if constexpr (!std::is_floating_point<T>::value) {
    (void)szText;
    return true;
  }
  else {
    const char *p = szText;
    for (;;) {
      while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r')
        p++;
      if (!*p)
        return true;
      const char *tokStart = p;
      while (*p && *p != ' ' && *p != '\t' && *p != '\n' && *p != '\r')
        p++;
      if (!icXmlFloatTokenValid<T>(std::string(tokStart, p - tokStart).c_str()))
        return false;
    }
  }
}

template <class T, icTagTypeSignature Tsig>
icUInt32Number CIccXmlArrayType<T, Tsig>::ParseText(T* pBuf, icUInt32Number nSize, const char *szText)
{	
  // For the float arrays every token must be a whole finite number in range,
  // and nothing but white space may sit between tokens.  Checked as the loop
  // reads, not by a scan ahead: some callers hand over a buffer that is not
  // NUL-terminated and rely on the loop stopping after nSize values.  Every
  // caller compares the count returned with the count it expected, so
  // returning 0 refuses the array.

  icUInt32Number n = 0;
  bool bInNum = false;
  // The whole token, however long: a fixed buffer kept only a prefix, and a
  // long but valid spelling such as 300 zeros then "1e10" was read as 0 (#3023).
  std::string num;

  while ( (n < nSize) && *szText ) {
    if (icIsNumChar(*szText)) {
      if (!bInNum) {
        bInNum = true;
        num.clear();
      }
      num += *szText;
    }
    else {
      if (bInNum) {
        if (!icXmlFloatTokenValid<T>(num.c_str()))
          return 0;
        pBuf[n] = icParseArrayValue<T>(num.c_str());
        n++;
        bInNum = false;
      }
      if constexpr (std::is_floating_point<T>::value) {
        if (*szText != ' ' && *szText != '\t' && *szText != '\n' && *szText != '\r')
          return 0;
      }
    }
    szText++;
  }
  if ( bInNum && (n < nSize) ) {
    if (!icXmlFloatTokenValid<T>(num.c_str()))
      return 0;
    pBuf[n] = icParseArrayValue<T>(num.c_str());
    n++;
  } 

  return n;
}

// True when szText carries exactly one whitespace-delimited token.
//
// An <n>/<f> element stands for exactly one array slot, and icParseArrayValue()
// converts the first token in the body and ignores anything after it.  So a body
// like "10 20 30" would fill one slot and silently drop two values, leaving the
// array shorter than the count that reserved the slots -- the same mismatch the
// empty-element case produces at the other end.
//
// This is deliberately NOT ParseTextCount()==1.  That counter treats 'a', 'e' and
// 'n' as numeric characters so "nan" survives, which makes "ProcessBlack" two
// tokens and "ProcessMagenta" four; Testing/hybrid's three Overprint profiles put
// exactly those in a colorantOrderTag, so counting with it here would refuse
// tracked corpus profiles.  Whitespace is the right delimiter for "one value".
static bool icXmlIsSingleToken(const char *szText)
{
  int nTokens = 0;

  for (const char *p = szText; *p; ) {
    while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r')
      p++;
    if (!*p)
      break;
    nTokens++;
    while (*p && *p != ' ' && *p != '\t' && *p != '\n' && *p != '\r')
      p++;
  }

  return nTokens == 1;
}

template <class T, icTagTypeSignature Tsig>
bool CIccXmlArrayType<T, Tsig>::ParseArray(T* pBuf, icUInt32Number nSize, xmlNode *pNode)
{
  icUInt32Number n;
  
  if (!pNode)
    return false;
  
  if (Tsig==icSigFloatArrayType) {
    n = icXmlNodeCount(pNode, "f");

    if (!n) {
      if (pNode->type!=XML_TEXT_NODE || !pNode->content)
        return false;

      n = ParseTextCount((const char*)pNode->content);
      if (!n || n>nSize)
        return false;

      if (ParseText(pBuf, n, (const char*)pNode->content) != n)
        return false;
    }
    else {
      if (n>nSize)
        return false;

      icUInt32Number i;
      for (i=0; i<nSize && pNode; pNode = pNode->next) {
        if (pNode->type == XML_ELEMENT_NODE &&
          !icXmlStrCmp(pNode->name, "f")) {
            // #2401: was an unchecked sscanf("%f") straight into a cast, which
            // made this a THIRD conversion: no clamp, so <f>1e50</f> stored
            // +inf into an MPE matrix where the identical text array clipped to
            // FLT_MAX, and no "nan" literal case.  Same helper as the other two
            // spellings.

            // A counted element must actually carry a value.  An empty
            // <f/> was skipped by the old `children && content` guard while
            // icXmlNodeCount() still counted it, so the slot it stood for was
            // never written and SetSize()'s malloc()ed buffer was serialized
            // uninitialised -- MALLOC_PERTURB_=42 writes 0xd5 through to the
            // .icc, and the parse still reported success.
            if (!pNode->children || !pNode->children->content)
              return false;

            // Acceptance now matches the text form, which is the parity #2401
            // was about: ParseTextCount() is what decides a text body has a
            // value in it, so the element body is admitted on the same test
            // rather than on a second rule that can drift from it.
            const char *szValue = (const char *)(pNode->children->content);
            if (!ParseTextCount(szValue))
              return false;

            // One element is one slot, so its body must be one value.
            if (!icXmlIsSingleToken(szValue))
              return false;

            if (!icXmlFloatTextValid<T>(szValue))
              return false;

            pBuf[i] = icParseArrayValue<T>(szValue);
            i++;
        }
      }
    }
  }
  else {
    n = icXmlNodeCount(pNode, "n");

    if (!n) {
      if (pNode->type!=XML_TEXT_NODE || !pNode->content)
        return false;

      n = ParseTextCount((const char *)pNode->content);
      if (!n || n>nSize)
        return false;

      n = ParseText(pBuf, n, (const char *)pNode->content);
    }
    else {
      if (n>nSize)
        return false;

      icUInt32Number i;
      for (i=0; i<nSize && pNode; pNode = pNode->next) {
        if (pNode->type == XML_ELEMENT_NODE &&
          !icXmlStrCmp(pNode->name, "n")) {
            // #2401: this was (T)atol(...), an unchecked narrowing cast, so
            // <n>256</n> in a uInt8Array wrapped to 0 and <n>300</n> to 44
            // while the identical text-form array clipped both to 255.  atol()
            // also discarded the fractional part outright for the
            // float32/float64/float16 arrays, which reach this branch too:
            // only icSigFloatArrayType scans for "f" elements (see the
            // wrapper's scanType), so <n>0.5</n> in a float32Array stored 0.
            // Both are the same defect -- this branch had its own conversion --
            // so it now calls the one ParseText() uses.

            // A counted element must actually carry a value.  An empty
            // <n/> was skipped by the old `children && content` guard while
            // icXmlNodeCount() still counted it, so the slot it stood for was
            // never written and SetSize()'s malloc()ed buffer was serialized
            // uninitialised -- MALLOC_PERTURB_=42 writes 0xd5 through to the
            // .icc, and the parse still reported success.
            if (!pNode->children || !pNode->children->content)
              return false;

            // Acceptance now matches the text form, which is the parity #2401
            // was about: ParseTextCount() is what decides a text body has a
            // value in it, so the element body is admitted on the same test
            // rather than on a second rule that can drift from it.
            const char *szValue = (const char *)(pNode->children->content);
            if (!ParseTextCount(szValue))
              return false;

            // One element is one slot, so its body must be one value.
            if (!icXmlIsSingleToken(szValue))
              return false;

            if (!icXmlFloatTextValid<T>(szValue))
              return false;

            pBuf[i] = icParseArrayValue<T>(szValue);
            i++;
        }
      }
    }
  }
  return nSize==n;
}


template <class T, icTagTypeSignature Tsig>
bool CIccXmlArrayType<T, Tsig>::SetSize(icUInt32Number nSize)
{
  free(m_pBuf);
  m_pBuf = (T*)malloc(nSize * sizeof(T));
  if (!m_pBuf) {
    m_nSize = 0;
    return false;
  }
  m_nSize = nSize;

  return true;
}

//Make sure typedef classes get built
template class CIccXmlArrayType<icUInt8Number, icSigUInt8ArrayType>;
template class CIccXmlArrayType<icUInt16Number, icSigUInt16ArrayType>;
template class CIccXmlArrayType<icUInt32Number, icSigUInt32ArrayType>;
template class CIccXmlArrayType<icUInt64Number, icSigUInt64ArrayType>;
template class CIccXmlArrayType<icFloatNumber, icSigFloatArrayType>;
template class CIccXmlArrayType<icFloat64Number, icSigFloatArrayType>;
template class CIccXmlArrayType<icFloat32Number, icSigFloat32ArrayType>;
template class CIccXmlArrayType<icFloat64Number, icSigFloat64ArrayType>;


// icGetRenderingIntentValue is now implemented in IccProfLib/IccUtil.cpp

const icChar* icGetTagSigTypeName(icTagTypeSignature tagTypeSig)
{
  const icChar *rv = CIccTagCreator::GetTagTypeSigName(tagTypeSig);
  
  // if  the tag signature is not found, it is a custom type.
  if (!rv)
    return "PrivateType";

  return rv;
}

icTagTypeSignature icGetTypeNameTagSig(const icChar* szTagType)
{	
  return CIccTagCreator::GetTagTypeNameSig(szTagType);

}

const icChar* icGetTagSigName(icTagSignature tagTypeSig)
{
  const icChar *rv = CIccTagCreator::GetTagSigName(tagTypeSig);

  // if  the tag signature is not found, it is a custom type.
  if (!rv)
    return "PrivateTag";

  return rv;
}

icTagSignature icGetTagNameSig(const icChar *szName)
{
  return CIccTagCreator::GetTagNameSig(szName);
}


// icGetNamedStandardObserverValue is now implemented in IccProfLib/IccUtil.cpp

icMeasurementGeometry icGeNamedtMeasurementGeometryValue(const icChar* str)
{
  if (!strcmp(str, "Geometry Unknown"))
  	return icGeometryUnknown;
 
  if (!strcmp(str, "Geometry 0-45 or 45-0"))
	  return icGeometry045or450;

  if (!strcmp(str, "Geometry 0-d or d-0"))
	  return icGeometry0dord0;

  if (!strcmp(str, "Max Geometry"))
	  return icMaxEnumGeometry;  

  return icGeometryUnknown;
}

bool icXmlParseMeasurementFlare(const icChar *str, icMeasurementFlare &flare)
{
  icFloat64Number value;
  if (icXmlParseFloat64(str, value))
    return icEncodeMeasurementFlare(value, flare);

  std::string name(str ? str : "");
  const char *space = " \t\r\n";
  const auto first = name.find_first_not_of(space);
  if (first == std::string::npos)
    return false;
  return icParseMeasurementFlareName(name.substr(first, name.find_last_not_of(space) - first + 1), flare);
}

icMeasurementFlare icGetNamedMeasurementFlareValue(const icChar *str)
{
  icMeasurementFlare flare;
  return icXmlParseMeasurementFlare(str, flare) ? flare : icFlare0;
}

// icGetIlluminantValue is now implemented in IccProfLib/IccUtil.cpp

const icChar* icGetStandardObserverName(icStandardObserver str)
{
  switch (str) {
  case icStdObsUnknown:
    return "Unknown observer";

  case icStdObs1931TwoDegrees:
    return "CIE 1931 (two degree) standard observer";

  case icStdObs1964TenDegrees:
    return "CIE 1964 (ten degree) standard observer";

  default:    
    return "Unknown observer";
  }
}

// icGetDateTimeValue is now implemented in IccProfLib/IccUtil.cpp

bool icGetDeviceAttrValue(xmlNode *pNode, icUInt64Number &out)
{	
	icUInt64Number devAttr = 0;
	xmlAttr *attr = icXmlFindAttr(pNode, "ReflectiveOrTransparency");
  if (attr && !strcmp(icXmlAttrValue(attr), "transparency")) {
    devAttr |= icTransparency;
  }

	attr = icXmlFindAttr(pNode, "GlossyOrMatte");
  if (attr && !strcmp(icXmlAttrValue(attr), "matte")) {
    devAttr |= icMatte;
	}

	attr = icXmlFindAttr(pNode, "MediaPolarity");
  if (attr && !strcmp(icXmlAttrValue(attr), "negative")) {
    devAttr |= icMediaNegative;
  }

	// Before #2565 the writer spelled this "blackAndwhite", so accept both.
	attr = icXmlFindAttr(pNode, "MediaColour");
  if (attr && (!strcmp(icXmlAttrValue(attr), "blackAndWhite") ||
               !strcmp(icXmlAttrValue(attr), "blackAndwhite"))) {
		devAttr |= icMediaBlackAndWhite;
	}

  // ICC.2 Table 19 bits 4-7.  The writer names them only when set.
  attr = icXmlFindAttr(pNode, "MediaBase");
  if (attr && !strcmp(icXmlAttrValue(attr), "nonPaper")) {
    devAttr |= icNonPaperBased;
  }

  attr = icXmlFindAttr(pNode, "MediaTexture");
  if (attr && !strcmp(icXmlAttrValue(attr), "textured")) {
    devAttr |= icTextured;
  }

  attr = icXmlFindAttr(pNode, "MediaIsotropy");
  if (attr && !strcmp(icXmlAttrValue(attr), "nonIsotropic")) {
    devAttr |= icNonIsotropic;
  }

  attr = icXmlFindAttr(pNode, "SelfLuminous");
  if (attr && !strcmp(icXmlAttrValue(attr), "true")) {
    devAttr |= icSelfLuminous;
  }

  // The named bits above stand even when VendorSpecific is refused, so the
  // one-argument overload below still returns them.
  out = devAttr;

  attr = icXmlFindAttr(pNode, "VendorSpecific");
  if (attr) {
    // Surrounding white space is allowed, as the old sscanf() allowed it.  A
    // sign is not: strtoull() would negate the value, and it skips leading
    // white space before looking for one, so check after trimming.
    const char *raw = icXmlAttrValue(attr);
    std::string text = raw ? raw : "";
    const size_t first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos)
      return false;
    text = text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
    if (text[0] == '-' || text[0] == '+')
      return false;

    char *end = nullptr;
    errno = 0;
    unsigned long long vendor = std::strtoull(text.c_str(), &end, 16);
    if (end == text.c_str() || *end != '\0' || errno == ERANGE)
      return false;
    devAttr |= (icUInt64Number)vendor;
  }

  out = devAttr;
  return true;
}

icUInt64Number icGetDeviceAttrValue(xmlNode *pNode)
{
  icUInt64Number value = 0;
  icGetDeviceAttrValue(pNode, value);
  return value;
}

icColorantEncoding icGetColorantValue(const icChar* str)
{
	if (!strcmp(str, "ITU-R BT.709"))  
		return icColorantITU;  

	if (!strcmp(str, "SMPTE RP145-1994"))  
		return icColorantSMPTE;  

	if (!strcmp(str, "EBU Tech.3213-E"))  
		return icColorantEBU;  

	if (!strcmp(str, "P22"))  
		return icColorantP22;  

	if (!strcmp(str, "P3"))
		return icColorantP3;

	if (!strcmp(str, "ITU-R BT.2020"))
		return icColorantBT2020;

  return icColorantUnknown;
}

// icGetMeasurementValue moved to IccProfLib/IccUtil.cpp

const std::string icGetDeviceAttrName(icUInt64Number devAttr)
{
    const size_t lineSize = 256;
	char line[lineSize];
	std::string xml;
		
	if (devAttr & icTransparency)
		snprintf(line, lineSize, "<DeviceAttributes ReflectiveOrTransparency=\"transparency\"");
	else
		snprintf(line, lineSize, "<DeviceAttributes ReflectiveOrTransparency=\"reflective\"");
	xml += line;
 
	
	if (devAttr & icMatte)
		snprintf(line, lineSize, " GlossyOrMatte=\"matte\"");
	else
		snprintf(line, lineSize, " GlossyOrMatte=\"glossy\"");
	xml += line;
	
	
	if (devAttr & icMediaNegative)
		snprintf(line, lineSize, " MediaPolarity=\"negative\"");
	else
		snprintf(line, lineSize, " MediaPolarity=\"positive\"");
	xml += line;
	
	if (devAttr & icMediaBlackAndWhite)
		snprintf(line, lineSize, " MediaColour=\"blackAndWhite\"");
	else
		snprintf(line, lineSize, " MediaColour=\"colour\"");
	xml += line;

  // ICC.2 Table 19 bits 4-7, named only when set so that a profile without them
  // writes the same four attributes as before.
  if (devAttr & icNonPaperBased)
    xml += " MediaBase=\"nonPaper\"";
  if (devAttr & icTextured)
    xml += " MediaTexture=\"textured\"";
  if (devAttr & icNonIsotropic)
    xml += " MediaIsotropy=\"nonIsotropic\"";
  if (devAttr & icSelfLuminous)
    xml += " SelfLuminous=\"true\"";

  icUInt64Number otherAttr = ~((icUInt64Number)icTransparency|icMatte|icMediaNegative|icMediaBlackAndWhite|
                               icNonPaperBased|icTextured|icNonIsotropic|icSelfLuminous);

  if (devAttr & otherAttr) {
    snprintf(line, lineSize, " VendorSpecific=\"%016llx\"", devAttr & otherAttr);
    xml += line;
  }

  xml += "/>\n";

	return xml;
}

const std::string icGetHeaderFlagsName(icUInt32Number flags, bool bUsesMCS)
{
    const size_t lineSize = 256;
	char line[lineSize];
	std::string xml;	

  if (flags & icEmbeddedProfileTrue)
		snprintf(line, lineSize, "<ProfileFlags EmbeddedInFile=\"true\"");
	else
	  snprintf(line, lineSize, "<ProfileFlags EmbeddedInFile=\"false\"");
	xml += line;

  if (flags & icUseWithEmbeddedDataOnly)
		snprintf(line, lineSize, " UseWithEmbeddedDataOnly=\"true\"");
	else
		snprintf(line, lineSize, " UseWithEmbeddedDataOnly=\"false\"");
	xml += line;

  if (flags & icExtendedRangePCS) {
    snprintf(line, lineSize, " ExtendedRangePCS=\"true\"");
    xml += line;
  }

  // these #defines really should be const icUint32Number
  icUInt32Number otherFlags = (icUInt32Number)( ~(icEmbeddedProfileTrue | icUseWithEmbeddedDataOnly | icExtendedRangePCS) );

  if (bUsesMCS) {
    if (flags & icMCSNeedsSubsetTrue)
      snprintf(line, lineSize, " MCSNeedsSubset=\"true\"");
    else
      snprintf(line, lineSize, " MCSNeedsSubset=\"false\"");
    xml += line;

    otherFlags &= ~(icUInt32Number)icMCSNeedsSubsetTrue;
  }

  if (flags & otherFlags) {
    snprintf(line, lineSize, " VendorFlags=\"%08x\"", (unsigned int) ( flags & otherFlags) );
    xml += line;
  }

  xml += "/>\n";

  return xml;
}

const std::string icGetPadSpace(double value)
{
  std::string space = "";  
  if ( value >=0 && value < 10)
    space = "    ";
  if ( value >=10 && value < 100)
	space = "   ";
   if ( value >=100 && value < 1000 )
	space = "  ";

   return space;
}

// See IccUtilXml.h for rationale — safe integer parsers to replace
// `atoi(icXmlAttrValue(...))` patterns that silently narrow to u8/u16.
bool icXmlParseU8(const char *s, icUInt8Number &out, icUInt8Number max_value)
{
  // Delegates so that the accept/reject rules stay in one place; the u16 result
  // is already known to fit an icUInt8Number because max_value caps it there.
  icUInt16Number v = 0;
  if (!icXmlParseU16(s, v, max_value))
    return false;
  out = static_cast<icUInt8Number>(v);
  return true;
}

bool icXmlParseU16(const char *s, icUInt16Number &out, icUInt16Number max_value)
{
  if (!s || !*s) return false;
  // strtoul accepts an optional leading sign; explicitly reject '-' so
  // that "-0", "-1", etc. are refused rather than wrapping or returning 0.
  if (*s == '-') return false;
  char *end = nullptr;
  errno = 0;
  unsigned long v = std::strtoul(s, &end, 10);
  if (*end != '\0' || errno == ERANGE || v > max_value) return false;
  out = static_cast<icUInt16Number>(v);
  return true;
}

bool icXmlParseU32(const char *s, icUInt32Number &out, icUInt32Number max_value)
{
  if (!s || !*s) return false;
  // Same sign guard as icXmlParseU16.
  if (*s == '-') return false;
  char *end = nullptr;
  errno = 0;
  unsigned long long v = std::strtoull(s, &end, 10);
  if (*end != '\0' || errno == ERANGE || v > max_value) return false;
  out = static_cast<icUInt32Number>(v);
  return true;
}

bool icXmlParseHex32(const char *s, icUInt32Number &out)
{
  if (!s || !*s) return false;
  if (*s == '-' || *s == '+') return false;
  char *end = nullptr;
  errno = 0;
  unsigned long long v = std::strtoull(s, &end, 16);
  if (end == s || *end != '\0' || errno == ERANGE || v > 0xFFFFFFFFull) return false;
  out = static_cast<icUInt32Number>(v);
  return true;
}

bool icXmlParseFloat64(const char *s, icFloat64Number &out)
{
  if (!s) return false;
  char *end = nullptr;
  double d = std::strtod(s, &end);
  if (end == s) return false;
  while (*end == ' ' || *end == '\t' || *end == '\n' || *end == '\r')
    end++;
  if (*end != '\0' || !std::isfinite(d)) return false;
  out = d;
  return true;
}

const char *icXmlS15Fixed16Str(char *buf, size_t bufSize, icS15Fixed16Number num)
{
  // strtod below needs a terminated string in buf. The guard also removes the
  // null-buf path that -fsanitize=nonnull-attribute adds, which GCC's
  // fortified snprintf reported as a null destination.
  if (!buf || !bufSize)
    return "";

  const icFloat64Number v = icFtoD64(num);
  const icFloat64Number maxValue = icFtoD64(std::numeric_limits<icS15Fixed16Number>::max());
  // 17 significant digits always reads back exactly, so the loop ends there.
  // The range test keeps the maximum from printing as "32768", which reads
  // back only because icDtoF64 clamps it.
  for (int digits = 9; digits <= 17; digits++) {
    snprintf(buf, bufSize, "%.*g", digits, v);
    const double back = std::strtod(buf, nullptr);
    if (back <= maxValue && icDtoF64(back) == num)
      break;
  }
  return buf;
}

const char *icXmlU16Fixed16Str(char *buf, size_t bufSize, icU16Fixed16Number num)
{
  // Same guard as icXmlS15Fixed16Str.
  if (!buf || !bufSize)
    return "";

  const icFloat64Number v = icUFtoD64(num);
  const icFloat64Number maxValue = icUFtoD64(std::numeric_limits<icU16Fixed16Number>::max());
  // As icXmlS15Fixed16Str: shortest from 9 digits, never above the maximum.
  for (int digits = 9; digits <= 17; digits++) {
    snprintf(buf, bufSize, "%.*g", digits, v);
    const double back = std::strtod(buf, nullptr);
    if (back <= maxValue && icDtoUF64(back) == num)
      break;
  }
  return buf;
}

bool icXmlParseFloat(const char *s, icFloatNumber &out)
{
  if (!s) return false;
  char *end = nullptr;
  double d = std::strtod(s, &end);
  // strtod skips leading whitespace itself and leaves end at s when it
  // converts nothing, which covers "" and all-whitespace input too.
  if (end == s) return false;
  while (*end == ' ' || *end == '\t' || *end == '\n' || *end == '\r')
    end++;
  if (*end != '\0') return false;
  // A NaN, an infinity or a double beyond the float range would reach the
  // fixed-point encoders through a conversion whose result is undefined.
  //
  // The bound is the ROUND-TO-NEAREST overflow point, 2^128 - 2^103, not
  // FLT_MAX and not 2^128.  Comparing against FLT_MAX refused the writer's own
  // output: the canonical nine-significant-digit spelling of FLT_MAX is
  // 3.40282347e+38, which strtod resolves to a double fractionally above the
  // exact float maximum, yet rounds back to FLT_MAX rather than to infinity.
  // Anything at or above this bound does round to infinity and is refused, so
  // 1e39, 1e300 and 3.4028236e+38 are all still rejected.
  //
  // Tested BEFORE the cast rather than after it.  Converting an out-of-range
  // double to float is undefined ([conv.double]/1), so ordering the test first
  // keeps the conversion in range on every input.  Measured, because the
  // obvious worry does not hold: -fsanitize=float-cast-overflow, which the
  // sanitizer presets enable with -fno-sanitize-recover, instruments only
  // float-to-INTEGER conversions -- a double-to-float narrowing of 1e300 is
  // not diagnosed and simply yields infinity, verified against a
  // double-to-int positive control on clang 21.1.3.  Nothing in the tree
  // builds with -ffast-math either, so the post-cast isfinite() form was in
  // fact safe.  This ordering is the cheaper way to be right rather than a
  // fix for an observed failure, and the accept set is identical: measured
  // equal on 3.40282347e+38, -3.40282347e+38, 3.4028235e+38, 3.4028236e+38,
  // 1e39 and 1e300.
  const double kFloatOverflow = 3.402823567797336616e38;  // 2^128 - 2^103
  if (!std::isfinite(d) || d >= kFloatOverflow || d <= -kFloatOverflow)
    return false;

  out = static_cast<icFloatNumber>(d);
  return true;
}
