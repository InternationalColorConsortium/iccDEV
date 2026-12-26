/** @file
    File:       IccTagBasic.cpp

    Contains:   Implementation of the CIccTag class and basic inherited classes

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
////////////////////////////////////////////////////////////////////// 
// HISTORY:
//
// -Initial implementation by Max Derhak 5-15-2003
//
//////////////////////////////////////////////////////////////////////

#ifdef WIN32
  #pragma warning( disable: 4786) //disable warning in <list.h>
  #include <windows.h>
#endif
#include <cstdio>
#include <cmath>
#include <cstring>
#include <cstdlib>
#include <algorithm>
#include <limits>
#include <memory>
#include <new>
#include <climits>
#include <cctype>
#include "IccTag.h"
#include "IccUtil.h"
#include "IccProfile.h"
#include "IccTagFactory.h"
#include "IccConvertUTF.h"
#include "IccSparseMatrix.h"
#include "IccCmm.h"

#ifdef ICC_USE_ZLIB
#include "zlib.h"
#endif


#ifndef __min
using std::min;
#define __min min
#endif

#ifdef USEICCDEVNAMESPACE
namespace iccDEV {
#endif

// For Describe() nVerboseness levels < 25, maximum length of strings
#define BRIEF_STRING_SIZE (1024)

static const icUInt16Number icIso639Alpha2Codes[] = {
  0x6161, 0x6162, 0x6165, 0x6166, 0x616B, 0x616D, 0x616E, 0x6172,
  0x6173, 0x6176, 0x6179, 0x617A, 0x6261, 0x6265, 0x6267, 0x6268,
  0x6269, 0x626D, 0x626E, 0x626F, 0x6272, 0x6273, 0x6361, 0x6365,
  0x6368, 0x636F, 0x6372, 0x6373, 0x6375, 0x6376, 0x6379, 0x6461,
  0x6465, 0x6476, 0x647A, 0x6565, 0x656C, 0x656E, 0x656F, 0x6573,
  0x6574, 0x6575, 0x6661, 0x6666, 0x6669, 0x666A, 0x666F, 0x6672,
  0x6679, 0x6761, 0x6764, 0x676C, 0x676E, 0x6775, 0x6776, 0x6861,
  0x6865, 0x6869, 0x686F, 0x6872, 0x6874, 0x6875, 0x6879, 0x687A,
  0x6961, 0x6964, 0x6965, 0x6967, 0x6969, 0x696B, 0x696F, 0x6973,
  0x6974, 0x6975, 0x6A61, 0x6A76, 0x6B61, 0x6B67, 0x6B69, 0x6B6A,
  0x6B6B, 0x6B6C, 0x6B6D, 0x6B6E, 0x6B6F, 0x6B72, 0x6B73, 0x6B75,
  0x6B76, 0x6B77, 0x6B79, 0x6C61, 0x6C62, 0x6C67, 0x6C69, 0x6C6E,
  0x6C6F, 0x6C74, 0x6C75, 0x6C76, 0x6D67, 0x6D68, 0x6D69, 0x6D6B,
  0x6D6C, 0x6D6E, 0x6D72, 0x6D73, 0x6D74, 0x6D79, 0x6E61, 0x6E62,
  0x6E64, 0x6E65, 0x6E67, 0x6E6C, 0x6E6E, 0x6E6F, 0x6E72, 0x6E76,
  0x6E79, 0x6F63, 0x6F6A, 0x6F6D, 0x6F72, 0x6F73, 0x7061, 0x7069,
  0x706C, 0x7073, 0x7074, 0x7175, 0x726D, 0x726E, 0x726F, 0x7275,
  0x7277, 0x7361, 0x7363, 0x7364, 0x7365, 0x7367, 0x7369, 0x736B,
  0x736C, 0x736D, 0x736E, 0x736F, 0x7371, 0x7372, 0x7373, 0x7374,
  0x7375, 0x7376, 0x7377, 0x7461, 0x7465, 0x7467, 0x7468, 0x7469,
  0x746B, 0x746C, 0x746E, 0x746F, 0x7472, 0x7473, 0x7474, 0x7477,
  0x7479, 0x7567, 0x756B, 0x7572, 0x757A, 0x7665, 0x7669, 0x766F,
  0x7761, 0x776F, 0x7868, 0x7969, 0x796F, 0x7A61, 0x7A68, 0x7A75,
};

static const icUInt16Number icIso3166Alpha2Codes[] = {
  0x4144, 0x4145, 0x4146, 0x4147, 0x4149, 0x414C, 0x414D, 0x414F,
  0x4151, 0x4152, 0x4153, 0x4154, 0x4155, 0x4157, 0x4158, 0x415A,
  0x4241, 0x4242, 0x4244, 0x4245, 0x4246, 0x4247, 0x4248, 0x4249,
  0x424A, 0x424C, 0x424D, 0x424E, 0x424F, 0x4251, 0x4252, 0x4253,
  0x4254, 0x4256, 0x4257, 0x4259, 0x425A, 0x4341, 0x4343, 0x4344,
  0x4346, 0x4347, 0x4348, 0x4349, 0x434B, 0x434C, 0x434D, 0x434E,
  0x434F, 0x4352, 0x4355, 0x4356, 0x4357, 0x4358, 0x4359, 0x435A,
  0x4445, 0x444A, 0x444B, 0x444D, 0x444F, 0x445A, 0x4543, 0x4545,
  0x4547, 0x4548, 0x4552, 0x4553, 0x4554, 0x4649, 0x464A, 0x464B,
  0x464D, 0x464F, 0x4652, 0x4741, 0x4742, 0x4744, 0x4745, 0x4746,
  0x4747, 0x4748, 0x4749, 0x474C, 0x474D, 0x474E, 0x4750, 0x4751,
  0x4752, 0x4753, 0x4754, 0x4755, 0x4757, 0x4759, 0x484B, 0x484D,
  0x484E, 0x4852, 0x4854, 0x4855, 0x4944, 0x4945, 0x494C, 0x494D,
  0x494E, 0x494F, 0x4951, 0x4952, 0x4953, 0x4954, 0x4A45, 0x4A4D,
  0x4A4F, 0x4A50, 0x4B45, 0x4B47, 0x4B48, 0x4B49, 0x4B4D, 0x4B4E,
  0x4B50, 0x4B52, 0x4B57, 0x4B59, 0x4B5A, 0x4C41, 0x4C42, 0x4C43,
  0x4C49, 0x4C4B, 0x4C52, 0x4C53, 0x4C54, 0x4C55, 0x4C56, 0x4C59,
  0x4D41, 0x4D43, 0x4D44, 0x4D45, 0x4D46, 0x4D47, 0x4D48, 0x4D4B,
  0x4D4C, 0x4D4D, 0x4D4E, 0x4D4F, 0x4D50, 0x4D51, 0x4D52, 0x4D53,
  0x4D54, 0x4D55, 0x4D56, 0x4D57, 0x4D58, 0x4D59, 0x4D5A, 0x4E41,
  0x4E43, 0x4E45, 0x4E46, 0x4E47, 0x4E49, 0x4E4C, 0x4E4F, 0x4E50,
  0x4E52, 0x4E55, 0x4E5A, 0x4F4D, 0x5041, 0x5045, 0x5046, 0x5047,
  0x5048, 0x504B, 0x504C, 0x504D, 0x504E, 0x5052, 0x5053, 0x5054,
  0x5057, 0x5059, 0x5141, 0x5245, 0x524F, 0x5253, 0x5255, 0x5257,
  0x5341, 0x5342, 0x5343, 0x5344, 0x5345, 0x5347, 0x5348, 0x5349,
  0x534A, 0x534B, 0x534C, 0x534D, 0x534E, 0x534F, 0x5352, 0x5353,
  0x5354, 0x5356, 0x5358, 0x5359, 0x535A, 0x5443, 0x5444, 0x5446,
  0x5447, 0x5448, 0x544A, 0x544B, 0x544C, 0x544D, 0x544E, 0x544F,
  0x5452, 0x5454, 0x5456, 0x5457, 0x545A, 0x5541, 0x5547, 0x554D,
  0x5553, 0x5559, 0x555A, 0x5641, 0x5643, 0x5645, 0x5647, 0x5649,
  0x564E, 0x5655, 0x5746, 0x5753, 0x5945, 0x5954, 0x5A41, 0x5A4D,
  0x5A57,
};

static bool icIsIsoLowerAlpha2(icUInt16Number code)
{
  icUInt8Number c0 = static_cast<icUInt8Number>(code >> 8);
  icUInt8Number c1 = static_cast<icUInt8Number>(code & 0xff);

  return c0 >= 'a' && c0 <= 'z' && c1 >= 'a' && c1 <= 'z';
}

static bool icIsIsoUpperAlpha2(icUInt16Number code)
{
  icUInt8Number c0 = static_cast<icUInt8Number>(code >> 8);
  icUInt8Number c1 = static_cast<icUInt8Number>(code & 0xff);

  return c0 >= 'A' && c0 <= 'Z' && c1 >= 'A' && c1 <= 'Z';
}

static bool icIsKnownIso639Alpha2(icLanguageCode code)
{
  return std::binary_search(icIso639Alpha2Codes,
                            icIso639Alpha2Codes + sizeof(icIso639Alpha2Codes) / sizeof(icIso639Alpha2Codes[0]),
                            static_cast<icUInt16Number>(code));
}

static bool icIsKnownIso3166Alpha2(icCountryCode code)
{
  return std::binary_search(icIso3166Alpha2Codes,
                            icIso3166Alpha2Codes + sizeof(icIso3166Alpha2Codes) / sizeof(icIso3166Alpha2Codes[0]),
                            static_cast<icUInt16Number>(code));
}

static void icFormatAlpha2Code(char *buf, size_t bufSize, icUInt16Number code)
{
  icUInt8Number c0 = static_cast<icUInt8Number>(code >> 8);
  icUInt8Number c1 = static_cast<icUInt8Number>(code & 0xff);

  if (c0 >= 0x20 && c0 <= 0x7e && c1 >= 0x20 && c1 <= 0x7e)
    snprintf(buf, bufSize, "'%c%c' (0x%04X)", c0, c1, static_cast<unsigned int>(code));
  else
    snprintf(buf, bufSize, "0x%04X", static_cast<unsigned int>(code));
}

// ISO 3166-1 reserves AA, QM-QZ, XA-XZ and ZZ for user assignment.
// These codes and the exceptionally reserved UK are not assigned countries.
static const char *icMlucCountryWarning(icCountryCode code)
{
  if (!code)
    return nullptr;
  if (!icIsIsoUpperAlpha2(code))
    return "Malformed ISO-3166 country code";
  if (icIsKnownIso3166Alpha2(code))
    return nullptr;
  if (code == 0x4141 || (code >= 0x514D && code <= 0x515A) ||
      (code >= 0x5841 && code <= 0x585A) || code == 0x5A5A)
    return "User-assigned ISO-3166 country code";
  if (code == 0x554B)  // UK
    return "Exceptionally reserved ISO-3166 country code";
  return "Unknown ISO-3166 country code";
}

static void icAppendMlucIsoWarning(std::string &sReport,
                                   const std::string &sSigPathName,
                                   const char *message,
                                   icUInt16Number code,
                                   const CIccLocalizedUnicode &record,
                                   size_t recordNumber)
{
  char codeBuf[32];
  icFormatAlpha2Code(codeBuf, sizeof(codeBuf), code);

  sReport += icMsgValidateWarning;
  sReport += sSigPathName;
  sReport += " - ";
  sReport += message;
  sReport += " ";
  sReport += codeBuf;
  sReport += " [mluc record " + std::to_string(recordNumber);
  if (icIsIsoLowerAlpha2(record.m_nLanguageCode) && icIsIsoUpperAlpha2(record.m_nCountryCode)) {
    sReport += ", ";
    sReport += static_cast<char>(record.m_nLanguageCode >> 8);
    sReport += static_cast<char>(record.m_nLanguageCode & 0xff);
    sReport += static_cast<char>(record.m_nCountryCode >> 8);
    sReport += static_cast<char>(record.m_nCountryCode & 0xff);
  }
  sReport += "]\n";
}

/**
 ****************************************************************************
 * Name: CIccTag::CIccTag
 * 
 * Purpose: Constructor
 * 
 *****************************************************************************
 */
CIccTag::CIccTag()
{
  m_nReserved = 0;
}

/**
 ****************************************************************************
 * Name: CIccTag::CIccTag
 * 
 * Purpose: Destructor
 * 
 *****************************************************************************
 */
CIccTag::~CIccTag()
{

}

/**
 ****************************************************************************
 * Name: OptionsFromVerbosity / VerbosityFromOptions
 *
 * Purpose: Translate between the legacy integer nVerboseness gates
 *          (>25 / >50 / >75) and the structured DescribeOptions struct.
 *          Round-trip through these helpers preserves the verbosity
 *          tier - i.e. VerbosityFromOptions(OptionsFromVerbosity(v))
 *          maps each input v back into the same gate bucket.
 *****************************************************************************
 */
DescribeOptions OptionsFromVerbosity(int v)
{
  DescribeOptions o;
  o.emit_header        = true;
  o.emit_text_meta     = (v > 25);
  o.emit_text_full     = (v > 50);
  o.emit_curve_points  = (v > 75);
  o.emit_clut_channels = (v > 75);
  o.emit_clut_cells    = (v > 75);
  o.emit_spd_samples   = (v > 75);
  // Budgets default to 0 (unbounded) - matches verbosity-only callers.
  return o;
}

int VerbosityFromOptions(const DescribeOptions &opts)
{
  // Pick the highest tier any enabled section requires. Tiers chosen to
  // sit just past the legacy gate so `> N` checks remain truthy.
  if (opts.emit_curve_points || opts.emit_clut_channels ||
      opts.emit_clut_cells   || opts.emit_spd_samples)
    return 100;
  if (opts.emit_text_full)
    return 76;
  if (opts.emit_text_meta)
    return 51;
  return 26;
}

/**
 ****************************************************************************
 * Name: CIccTag::Describe (sink overload)
 *
 * Purpose: Default sink-based Describe(). Delegates to the legacy
 *          Describe(std::string&, int) virtual via a StringDescribeSink,
 *          then forwards the bytes to `sink` honouring
 *          opts.max_total_bytes. Tag classes that produce large output
 *          (CIccMBB, CIccCLUT, ...) override this virtual to stream
 *          output directly and honour the structured option flags.
 *****************************************************************************
 */
void CIccTag::Describe(IDescribeSink &sink, const DescribeOptions &opts)
{
  std::string buffer;
  this->Describe(buffer, VerbosityFromOptions(opts));

  std::size_t total = buffer.size();
  std::size_t toWrite = total;
  bool truncated = false;
  if (opts.max_total_bytes && toWrite > opts.max_total_bytes) {
    toWrite = opts.max_total_bytes;
    truncated = true;
  }
  if (toWrite)
    sink.Write(buffer.data(), toWrite);

  if (truncated && sink.ShouldContinue()) {
    static const char kTruncFooter[] = "\n[truncated]\n";
    sink.Write(kTruncFooter, sizeof(kTruncFooter) - 1);
  }
}

/**
 ****************************************************************************
 * Name: CIccTag::Create
 * 
 * Purpose: This is a static tag creator based upon tag signature type
 * 
 * Args: 
 *  sig = tag type signature
 * 
 * Return: Pointer to Allocated tag 
 *****************************************************************************
 */
CIccTag* CIccTag::Create(icTagTypeSignature sig)
{
  return CIccTagCreator::CreateTag(sig);
}


/**
 ******************************************************************************
 * Name: CIccTag::Validate
 * 
 * Purpose: Check tag data validity.  In base class we only look at the
 *  tag's reserved data value
 * 
 * Args: 
 *  sig = signature of tag being validated,
 *  sReport = String to add report information to
 * 
 * Return: 
 *  icValidateStatusOK if valid, or other error status.
 ******************************************************************************
 */
icValidateStatus CIccTag::Validate(std::string sigPath, std::string &sReport, const CIccProfile* /* pProfile =NULL*/) const
{
  icValidateStatus rv = icValidateOK;
  
  if (m_nReserved != 0) {
    CIccInfo Info;
    sReport += icMsgValidateNonCompliant;
    sReport += Info.GetSigPathName(sigPath);
    sReport += " - Reserved Value must be zero.\n";

    rv = icValidateNonCompliant;
  }

  return rv;
}


/**
 ****************************************************************************
 * Name: CIccTagUnknown::CIccTagUnknown
 * 
 * Purpose: Constructor
 * 
 *****************************************************************************
 */
CIccTagUnknown::CIccTagUnknown()
{
  m_nType = icSigUnknownType;
  m_pData = NULL;

  // #2706: m_nSize was left uninitialised. Read() and the XML/JSON parsers set
  // it only when they find data, and CIccTagJsonUnknown::ParseJson() returns
  // success without touching it when the document has no "unknownData" key.
  // Write() then tested the garbage count before the NULL m_pData, which
  // MemorySanitizer reports; GetSize() returned it to callers as a byte count.
  m_nSize = 0;
}

/**
 ****************************************************************************
 * Name: CIccTagUnknown::CIccTagUnknown
 * 
 * Purpose: Copy Constructor
 *
 * Args:
 *  ITU = The CIccTagUnknown object to be copied
 *****************************************************************************
 */
CIccTagUnknown::CIccTagUnknown(const CIccTagUnknown &ITU)
{
  m_nType = ITU.m_nType;

  // Copy only a payload that exists. An empty tag (m_nSize 0, m_pData NULL)
  // used to reach memcpy() with a NULL source; its copy is an empty tag, which
  // is what Write() emits for it. The m_pData test is defensive: Read() and the
  // XML/JSON parsers leave m_nSize 0 whenever they leave no buffer.
  if (ITU.m_nSize && ITU.m_pData) {
    m_nSize = ITU.m_nSize;
    m_pData = new icUInt8Number[m_nSize];
    memcpy(m_pData, ITU.m_pData, sizeof(icUInt8Number)*m_nSize);
  }
  else {
    m_nSize = 0;
    m_pData = NULL;
  }
}

/**
 ****************************************************************************
 * Name: CIccTagUnknown::operator=
 * 
 * Purpose: Copy Operator
 *
 * Args:
 *  UnknownTag = The CIccTagUnknown object to be copied
 *****************************************************************************
 */
CIccTagUnknown &CIccTagUnknown::operator=(const CIccTagUnknown &UnknownTag)
{
  if (&UnknownTag == this)
    return *this;

  // Same rule as the copy constructor: copy only a payload that exists. The
  // new buffer is allocated before the old one is released, so a throwing
  // new[] leaves this tag as it was.
  icUInt8Number *pData = NULL;
  icUInt32Number nSize = 0;
  if (UnknownTag.m_nSize && UnknownTag.m_pData) {
    nSize = UnknownTag.m_nSize;
    pData = new icUInt8Number[nSize];
    memcpy(pData, UnknownTag.m_pData, sizeof(icUInt8Number)*nSize);
  }

  delete [] m_pData;
  m_pData = pData;
  m_nSize = nSize;
  m_nType = UnknownTag.m_nType;

  return *this;
}

/**
 ****************************************************************************
 * Name: CIccTagUnknown::~CIccTagUnknown
 * 
 * Purpose: Destructor
 *****************************************************************************
 */
CIccTagUnknown::~CIccTagUnknown()
{
  delete [] m_pData;
}


/**
 ****************************************************************************
 * Name: CIccTagUnknown::Read
 * 
 * Purpose: Read in an unknown tag type into a data block
 * 
 * Args:
 *  size - # of bytes in tag,
 *  pIO - IO object to read tag from
 * 
 * Return: 
 *  true = successful, false = failure
 *****************************************************************************
 */
bool CIccTagUnknown::Read(icUInt32Number size, CIccIO *pIO)
{
  delete [] m_pData;
  m_pData = NULL;

  // #2706: every failure below leaves an empty tag, m_nSize 0 with no buffer.
  // m_nSize used to keep the previous payload's count on an early return, and
  // the new count after a failed allocation, so Describe(), ToJson() and
  // ToXml() could dump that many bytes from NULL; a short read left a buffer
  // that was partly never written.
  m_nSize = 0;

  if (size<sizeof(icTagTypeSignature) || !pIO) {
    return false;
  }

  if (!pIO->Read32(&m_nType))
    return false;

  icUInt32Number nSize = size - sizeof(icTagTypeSignature);

  // Prevent excessive allocation - limit to 256MB
  const icUInt32Number MAX_UNKNOWN_TAG_SIZE = 268435456;
  if (nSize > MAX_UNKNOWN_TAG_SIZE)
    return false;

  if (nSize > 0) { // size could be stored as smaller than expected value, therefore the size check

    icUInt8Number *pData = new (std::nothrow) icUInt8Number[nSize];
    if (!pData)
      return false;

    if (pIO->Read8(pData, nSize) != nSize) {
      delete [] pData;
      return false;
    }

    m_pData = pData;
    m_nSize = nSize;
  } else {
      return false;
  }

  return true;
}


/**
 ****************************************************************************
 * Name: CIccTagUnknown::Write
 * 
 * Purpose: Write an unknown tag to a file
 * 
 * Args: 
 *  pIO - The IO object to write tag to.
 * 
 * Return: 
 *  true = succesful, false = failure
 *****************************************************************************
 */
bool CIccTagUnknown::Write(CIccIO *pIO)
{
  if (!pIO)
   return false;

  if (!pIO->Write32(&m_nType))
   return false;

  if (m_nSize && m_pData) {
   if (pIO->Write8(m_pData, m_nSize) != m_nSize)
     return false;
  }

  return true;
}


/**
 ****************************************************************************
 * Name: CIccTagUnknown::Describe
 * 
 * Purpose: Dump data associated with unknown tag to a string
 * 
 * Args: 
 *  sDescription - string to concatenate tag dump to
 *****************************************************************************
 */
void CIccTagUnknown::Describe(std::string &sDescription, int nVerboseness)
{
  const size_t bufSize = 128;
  icChar buf[bufSize];

  // Read() stores the four-byte type signature separately. A recognized
  // type name does not mean that we can interpret its payload.
  snprintf(buf, bufSize, "Opaque data: %u bytes after the type signature.", (unsigned int)m_nSize);
  sDescription = buf;

  if (nVerboseness > 50) {
    sDescription += "\n\nData Follows:\n";

    icMemDump(sDescription, m_pData, m_nSize);
  }
}


/**
 ****************************************************************************
 * Name: CIccTagText::CIccTagText
 * 
 * Purpose: Constructor
 * 
 *****************************************************************************
 */
CIccTagText::CIccTagText()
{
  m_szText = (icChar*)malloc(1);
  if (m_szText) {
    m_szText[0] = '\0';
    m_nBufSize = 1;
  }
  else
   m_nBufSize = 0;
}

/**
 ****************************************************************************
 * Name: CIccTagText::CIccTagText
 * 
 * Purpose: Copy Constructor
 *
 * Args:
 *  ITT = The CIccTagText object to be copied
 *****************************************************************************
 */
CIccTagText::CIccTagText(const CIccTagText &ITT)
{
  m_szText = (icChar*)malloc(1);
  if (m_szText) {
    m_szText[0] = '\0';
    m_nBufSize = 1;
    SetText(ITT.m_szText);
  }
  else
   m_nBufSize = 0;
}

/**
 ****************************************************************************
 * Name: CIccTagText::operator=
 * 
 * Purpose: Copy Operator
 *
 * Args:
 *  TextTag = The CIccTagText object to be copied
 *****************************************************************************
 */
CIccTagText &CIccTagText::operator=(const CIccTagText &TextTag)
{
  if (&TextTag == this)
    return *this;

  m_szText = (icChar*)malloc(1);
  if (m_szText) {
    m_szText[0] = '\0';
    m_nBufSize = 1;
    SetText(TextTag.m_szText);
  }
  else
   m_nBufSize = 0;

  return *this;
}

/**
 ****************************************************************************
 * Name: CIccTagText::~CIccTagText
 * 
 * Purpose: Destructor
 * 
 *****************************************************************************
 */
CIccTagText::~CIccTagText()
{
  free(m_szText);
}

/**
 ****************************************************************************
 * Name: CIccTagText::Read
 * 
 * Purpose: Read in a text type tag into a data block
 * 
 * Args:
 *  size - # of bytes in tag,
 *  pIO - IO object to read tag from
 * 
 * Return: 
 *  true = successful, false = failure
 *****************************************************************************
 */
bool CIccTagText::Read(icUInt32Number size, CIccIO *pIO)
{
  icTagTypeSignature sig;

  // Defensive: initialize so error paths all have valid m_szText
  m_szText[0] = '\0';

  if (size < (sizeof(icTagTypeSignature) + sizeof(icUInt32Number)) || !pIO)
    return false;

  if (!pIO->Read32(&sig))
    return false;

  if (!pIO->Read32(&m_nReserved))
    return false;

  size_t nSize = size - sizeof(icTagTypeSignature) - sizeof(icUInt32Number);

  icChar *pBuf = GetBuffer((icUInt32Number)nSize+1);

  if (nSize) {
    if (pIO->Read8(pBuf, nSize) != nSize) {
      return false;
    }
  }
  
  // always NULL terminate the string
  m_szText[nSize] = '\0';

  Release();

  return true;
}

/**
 ****************************************************************************
 * Name: CIccTagText::Write
 * 
 * Purpose: Write a text type tag to a file
 * 
 * Args: 
 *  pIO - The IO object to write tag to.
 * 
 * Return: 
 *  true = succesful, false = failure
 *****************************************************************************
 */
bool CIccTagText::Write(CIccIO *pIO)
{
  icTagTypeSignature sig = GetType();

  if (!pIO)
   return false;

  if (!pIO->Write32(&sig))
   return false;

  if (!pIO->Write32(&m_nReserved))
    return false;

  if (!m_szText)
    return false;

  size_t nSize = strlen(m_szText)+1;

  if (pIO->Write8(m_szText, nSize) != nSize)
    return false;

  return true;
}

/**
 ****************************************************************************
 * Name: CIccTagText::Describe
 * 
 * Purpose: Dump data associated with the tag to a string
 * 
 * Args: 
 *  sDescription - string to concatenate tag dump to
 *****************************************************************************
 */
void CIccTagText::Describe(std::string &sDescription, int nVerboseness)
{
  sDescription += "Text Length = ";
  if (m_szText && *m_szText) {
    const size_t bufSize = 40;
    char buf[bufSize];
    snprintf(buf, bufSize, "%zu bytes\n", strlen(m_szText));
    sDescription += buf;
  } else
    sDescription += "0 (NULL)";

  if (nVerboseness > 25) {
    sDescription += "\"";
    if (m_szText && *m_szText) {
      if ((nVerboseness > 50) || (strlen(m_szText) < BRIEF_STRING_SIZE)) {
        // output entire string if short or doing verbose
        sDescription += m_szText;  
      }
      else {
        // copy just first part of string to keep nVerboseness under control
        char buf[BRIEF_STRING_SIZE + 1];
        strncpy(buf, m_szText, BRIEF_STRING_SIZE);
        buf[BRIEF_STRING_SIZE] = '\0'; // ensure NULL termination
        sDescription += buf;
        sDescription += "\n... <!truncated!>";
      }
    }
    sDescription += "\"\n";
  }
}


/**
 ****************************************************************************
 * Name: CIccTagText::SetText
 * 
 * Purpose: Allows text data associated with the tag to be set.
 * 
 * Args: 
 *  szText - zero terminated string to put in tag
 *****************************************************************************
 */
void CIccTagText::SetText(const icChar *szText)
{
  if (!szText) {
    SetText("");
    return;
  }

  icUInt32Number len=(icUInt32Number)strlen(szText) + 1;
  icChar *szBuf = GetBuffer(len);

  strcpy(szBuf, szText);
  Release();
}

/**
 ****************************************************************************
 * Name: *CIccTagText::operator=
 * 
 * Purpose: Define assignment operator to associate text with tag.
 * 
 * Args: 
 *  szText - zero terminated string to put in the tag
 *
 * Return: A pointer to the string assigned to the tag.
 *****************************************************************************
 */
CIccTagText &CIccTagText::operator=(const icChar *szText)
{
  SetText(szText);
  return *this;
}

/**
 ******************************************************************************
 * Name: CIccTagText::GetBuffer
 * 
 * Purpose: This function allocates room and returns pointer to data buffer to
 *  put string into
 * 
 * Args: 
 *  nSize = Requested size of data buffer.
 * 
 * Return: The character buffer array
 *******************************************************************************
 */
icChar *CIccTagText::GetBuffer(icUInt32Number nSize)
{
  if (m_nBufSize < nSize) {
    m_szText = (icChar*)icRealloc(m_szText, nSize+1);
    if (m_szText) {
      m_szText[nSize] = '\0';
      m_nBufSize = nSize;
    }
    else
      m_nBufSize = 0;
  }

  return m_szText;
}

/**
 ****************************************************************************
 * Name: CIccTagText::Release
 * 
 * Purpose: This will resize the buffer to fit the zero terminated string in
 *  the buffer.
 *****************************************************************************
 */
void CIccTagText::Release()
{
  icUInt32Number nSize = (icUInt32Number)strlen(m_szText)+1;

  if (nSize < m_nBufSize-1) {
    m_szText=(icChar*)icRealloc(m_szText, nSize+1);
    if (m_szText)
      m_nBufSize = nSize+1;
    else
      m_nBufSize = 0;
  }
}


/**
******************************************************************************
* Name: CIccTagText::Validate
* 
* Purpose: Check tag data validity.
* 
* Args: 
*  sig = signature of tag being validated,
*  sReport = String to add report information to
* 
* Return: 
*  icValidateStatusOK if valid, or other error status.
******************************************************************************
*/
icValidateStatus CIccTagText::Validate(std::string sigPath, std::string &sReport, const CIccProfile* pProfile/*=NULL*/) const
{
  icValidateStatus rv = CIccTag::Validate(sigPath, sReport, pProfile);

  CIccInfo Info;
  std::string sSigPathName = Info.GetSigPathName(sigPath);
  icSignature sig = icGetFirstSigPathSig(sigPath);

  if (m_nBufSize) {
    const icUInt32Number kMaxTextValidateBytes = 16777215;
    switch(sig) {
    case icSigCopyrightTag:
      break;
    case icSigCharTargetTag:
      if (m_nBufSize<7) {
        sReport += icMsgValidateNonCompliant;
        sReport += sSigPathName;
        sReport += " - Tag must have at least seven text characters.\n";
        rv = icMaxStatus(rv, icValidateNonCompliant);
      }
      break;
    default:
      sReport += icMsgValidateWarning;
      sReport += sSigPathName;
      sReport += " - Unknown Tag.\n";
      rv = icMaxStatus(rv, icValidateWarning);
    }
    if (m_nBufSize > kMaxTextValidateBytes) {
      sReport += icMsgValidateWarning;
      sReport += sSigPathName;
      sReport += " - Text exceeds validation scan limit.\n";
      rv = icMaxStatus(rv, icValidateWarning);
      return rv;
    }

    icUInt32Number i;
    for (i=0; i<m_nBufSize && m_szText[i]; i++) {
      if (m_szText[i]&0x80) {
        sReport += icMsgValidateWarning;
        sReport += sSigPathName;
        sReport += " - Text does not contain just 7-bit data.\n";
        rv = icMaxStatus(rv, icValidateWarning);
      }
    }
  }
  else {
    sReport += icMsgValidateWarning;
    sReport += sSigPathName;
    sReport += " - Empty Tag.\n";
    rv = icMaxStatus(rv, icValidateWarning);
  }


  return rv;
}



/**
 ****************************************************************************
 * Name: CIccTagUtf8Text::CIccTagUtf8Text
 * 
 * Purpose: Constructor
 * 
 *****************************************************************************
 */
CIccTagUtf8Text::CIccTagUtf8Text()
{
  m_szText = (icUChar*)malloc(1);
  if (m_szText) {
    m_szText[0] = '\0';
    m_nBufSize = 1;
  }
  else
    m_nBufSize = 0;
}

/**
 ****************************************************************************
 * Name: CIccTagUtf8Text::CIccTagUtf8Text
 * 
 * Purpose: Copy Constructor
 *
 * Args:
 *  ITT = The CIccTagText object to be copied
 *****************************************************************************
 */
CIccTagUtf8Text::CIccTagUtf8Text(const CIccTagUtf8Text &ITT)
{
  m_szText = (icUChar*)malloc(1);
  if (m_szText) {
    m_szText[0] = '\0';
    m_nBufSize = 1;
    SetText(ITT.m_szText);
  }
  else
    m_nBufSize = 0;

  // After SetText, which clears it.
  m_sAfterNul = ITT.m_sAfterNul;
}

/**
 ****************************************************************************
 * Name: CIccTagUtf8Text::operator=
 * 
 * Purpose: Copy Operator
 *
 * Args:
 *  TextTag = The CIccTagText object to be copied
 *****************************************************************************
 */
CIccTagUtf8Text &CIccTagUtf8Text::operator=(const CIccTagUtf8Text &TextTag)
{
  if (&TextTag == this)
    return *this;

  // SetText reuses the buffer this tag already owns. Allocating a new one here
  // leaked it on every assignment (#3309).
  SetText(TextTag.m_szText);
  m_sAfterNul = TextTag.m_sAfterNul;

  return *this;
}

/**
 ****************************************************************************
 * Name: CIccTagUtf8Text::~CIccTagUtf8Text
 * 
 * Purpose: Destructor
 * 
 *****************************************************************************
 */
CIccTagUtf8Text::~CIccTagUtf8Text()
{
  free(m_szText);
}

/**
 ****************************************************************************
 * Name: CIccTagUtf8Text::Read
 * 
 * Purpose: Read in a text type tag into a data block
 * 
 * Args:
 *  size - # of bytes in tag,
 *  pIO - IO object to read tag from
 * 
 * Return: 
 *  true = successful, false = failure
 *****************************************************************************
 */
bool CIccTagUtf8Text::Read(icUInt32Number size, CIccIO *pIO)
{
  icTagTypeSignature sig;

  m_sAfterNul.clear();

  if (size < (sizeof(icTagTypeSignature)+ sizeof(icUInt32Number)) || !pIO) {
    m_szText[0] = '\0';
    return false;
  }

  if (!pIO->Read32(&sig))
    return false;

  if (!pIO->Read32(&m_nReserved))
    return false;

  size_t nSize = size - sizeof(icTagTypeSignature) - sizeof(icUInt32Number);

  icUChar *pBuf = GetBuffer((icUInt32Number)nSize+1);

  if (nSize) {
    if (pIO->Read8(pBuf, nSize) != nSize) {
      return false;
    }
  }
  
  // always NULL terminate the string
  pBuf[nSize] = '\0';

  // ICC.2:2023 10.2.32: the string is every byte after the 8-byte header, but
  // m_szText ends at the first NUL, so keep the rest beside it (#3208, #3309).
  // NULs alone after the text are not text; Write ends the string with one.
  const icUChar *pNul = (const icUChar*)memchr(pBuf, 0, nSize);
  if (pNul) {
    m_sAfterNul.assign((const icChar*)pNul + 1, (size_t)(pBuf + nSize - pNul - 1));
    if (m_sAfterNul.find_first_not_of('\0') == std::string::npos)
      m_sAfterNul.clear();
  }

  Release();

  return true;
}

/**
 ****************************************************************************
 * Name: CIccTagUtf8Text::Write
 * 
 * Purpose: Write a text type tag to a file
 * 
 * Args: 
 *  pIO - The IO object to write tag to.
 * 
 * Return: 
 *  true = succesful, false = failure
 *****************************************************************************
 */
bool CIccTagUtf8Text::Write(CIccIO *pIO)
{
  icTagTypeSignature sig = GetType();

  if (!pIO)
   return false;

  if (!pIO->Write32(&sig))
   return false;

  if (!pIO->Write32(&m_nReserved))
    return false;

  if (!m_szText)
    return false;

  size_t nSize = strlen((icChar*)m_szText)+1;

  if (pIO->Write8(m_szText, nSize) != nSize)
    return false;

  // The NUL written above is the one this text follows.
  if (!m_sAfterNul.empty() &&
      pIO->Write8((void*)m_sAfterNul.data(), m_sAfterNul.size()) != m_sAfterNul.size())
    return false;

  return true;
}

/**
 ****************************************************************************
 * Name: CIccTagUtf8Text::GetTextData
 *
 * Purpose: Get the whole string, with any NUL and the text after it
 *
 * Return: The text; if it goes on past a NUL, every byte, a closing NUL included
 *****************************************************************************
 */
std::string CIccTagUtf8Text::GetTextData() const
{
  std::string text;

  if (m_szText)
    text = (const icChar*)m_szText;

  if (!m_sAfterNul.empty()) {
    text += '\0';
    text += m_sAfterNul;
  }

  return text;
}

/**
 ****************************************************************************
 * Name: CIccTagUtf8Text::SetTextData
 *
 * Purpose: Set the whole string, keeping any text after a NUL
 *
 * Args:
 *  text - the string; NULs with nothing after them are dropped
 *****************************************************************************
 */
void CIccTagUtf8Text::SetTextData(const std::string &text)
{
  SetText(text.c_str());

  const size_t nNul = text.find('\0');
  if (nNul != std::string::npos && text.find_first_not_of('\0', nNul) != std::string::npos)
    m_sAfterNul = text.substr(nNul + 1);
}

/**
 ****************************************************************************
 * Name: CIccTagUtf8Text::Describe
 * 
 * Purpose: Dump data associated with the tag to a string
 * 
 * Args: 
 *  sDescription - string to concatenate tag dump to
 *****************************************************************************
 */
void CIccTagUtf8Text::Describe(std::string &sDescription, int nVerboseness)
{
  sDescription += "UTF8 Length = ";
  if (m_szText && *m_szText) {
    const size_t bufSize = 40;
    char buf[bufSize];
    snprintf(buf, bufSize, "%u bytes\n", (unsigned int) m_nBufSize);
    sDescription += buf;
  }
  else
    sDescription += "0 (NULL)";

  if (nVerboseness > 25) {
    sDescription += "\"";
    if (m_szText && *m_szText) {
      if ((nVerboseness > 50) || (m_nBufSize < BRIEF_STRING_SIZE)) {
        // output entire string if short or doing verbose output
        sDescription += (icChar*)m_szText;  
      }
      else {
         // copy just first part of string to keep nVerboseness under control
         char buf[BRIEF_STRING_SIZE + 1];
         strncpy(buf, (icChar*)m_szText, BRIEF_STRING_SIZE);
         buf[BRIEF_STRING_SIZE] = '\0'; // ensure NULL termination
         sDescription += buf;
         sDescription += "\n... <!truncated!>";
      }
    }
    sDescription += "\"\n";
  }
}


/**
 ****************************************************************************
 * Name: CIccTagUtf8Text::SetText
 * 
 * Purpose: Allows text data associated with the tag to be set.
 * 
 * Args: 
 *  szText - zero terminated string to put in tag
 *****************************************************************************
 */
void CIccTagUtf8Text::SetText(const icUChar *szText)
{
  // A C string has nothing after its NUL. SetTextData adds the rest.
  m_sAfterNul.clear();

  if (!szText) {
    SetText("");
    return;
  }

  icUInt32Number len=(icUInt32Number)strlen((icChar*)szText) + 1;
  icUChar *szBuf = GetBuffer(len);

  strcpy((icChar*)szBuf, (icChar*)szText);
  Release();
}


/**
 ****************************************************************************
 * Name: CIccTagUtf8Text::SetText
 * 
 * Purpose: Allows text data associated with the tag to be set.
 * 
 * Args: 
 *  szText - zero terminated string to put in tag
 *****************************************************************************
 */
void CIccTagUtf8Text::SetText(const icUChar16 *szText)
{
  if (!szText) {
    SetText("");
    return;
  }

  icUtf8Vector text;
  icUInt32Number len;
  for (len=0; szText[len]; len++);

  icConvertUTF16toUTF8(szText, &szText[len], text, lenientConversion);

  // #1743: icConvertUTF16toUTF8() only appends the converted bytes - it does not
  // NUL-terminate - but the icUChar overload of SetText() below reads its argument
  // with strlen(). Passing &text[0] as-is runs strlen() off the end of the vector
  // (ASAN: heap-buffer-overflow READ), and for empty input (len==0) the vector is
  // also empty, so &text[0] is itself undefined. Push an explicit terminator to make
  // the buffer both non-empty and a valid C string before handing it over.
  text.push_back(0);

  SetText((const icUChar*)&text[0]);
}

/**
 ****************************************************************************
 * Name: *CIccTagUtf8Text::operator=
 * 
 * Purpose: Define assignment operator to associate text with tag.
 * 
 * Args: 
 *  szText - zero terminated string to put in the tag
 *
 * Return: A pointer to the string assigned to the tag.
 *****************************************************************************
 */
CIccTagUtf8Text& CIccTagUtf8Text::operator=(const icUChar *szText)
{
  SetText(szText);
  return *this;
}

/**
 ******************************************************************************
 * Name: CIccTagUtf8Text::GetBuffer
 * 
 * Purpose: This function allocates room and returns pointer to data buffer to
 *  put string into
 * 
 * Args: 
 *  nSize = Requested size of data buffer.
 * 
 * Return: The character buffer array
 *******************************************************************************
 */
icUChar *CIccTagUtf8Text::GetBuffer(icUInt32Number nSize)
{
  if (m_nBufSize < nSize) {
    m_szText = (icUChar*)icRealloc(m_szText, nSize+1);
    if (m_szText) {
      m_szText[nSize] = '\0';
      m_nBufSize = nSize;
    }
    else {
      m_nBufSize = 0;
    }
  }

  return m_szText;
}

/**
 ****************************************************************************
 * Name: CIccTagUtf8Text::Release
 * 
 * Purpose: This will resize the buffer to fit the zero terminated string in
 *  the buffer.
 *****************************************************************************
 */
void CIccTagUtf8Text::Release()
{
  icUInt32Number nSize = (icUInt32Number)strlen((icChar*)m_szText)+1;

  if (nSize < m_nBufSize-1) {
    m_szText=(icUChar*)icRealloc(m_szText, nSize+1);
    if (m_szText)
      m_nBufSize = nSize+1;
    else
      m_nBufSize = 0;
  }
}


/**
******************************************************************************
* Name: CIccTagUtf8Text::Validate
* 
* Purpose: Check tag data validity.
* 
* Args: 
*  sig = signature of tag being validated,
*  sReport = String to add report information to
* 
* Return: 
*  icValidateStatusOK if valid, or other error status.
******************************************************************************
*/
icValidateStatus CIccTagUtf8Text::Validate(std::string sigPath, std::string &sReport, const CIccProfile* pProfile/*=NULL*/) const
{
  icValidateStatus rv = CIccTag::Validate(sigPath, sReport, pProfile);

  CIccInfo Info;
  std::string sSigPathName = Info.GetSigPathName(sigPath);

  if (!m_nBufSize) {
    sReport += icMsgValidateWarning;
    sReport += sSigPathName;
    sReport += " - Empty Tag.\n";
    rv = icMaxStatus(rv, icValidateWarning);
  }

  // ICC.2:2023 10.2.32 and Table 80 encode the text as UTF-8 (#3123). That is
  // every byte of the tag data, so the text after a NUL is checked too.
  if ((m_szText && *m_szText) || !m_sAfterNul.empty()) {
    const std::string text = GetTextData();
    if (text.size() > INT_MAX || !isLegalUTF8String((const UTF8*)text.data(), (int)text.size())) {
      sReport += icMsgValidateNonCompliant;
      sReport += sSigPathName;
      sReport += " - Text is not valid UTF-8.\n";
      rv = icMaxStatus(rv, icValidateNonCompliant);
    }
  }

  // A warning, not non-compliance: ICC.2 does not forbid a NUL in the string,
  // but GetText and the text dump end there (#3208).
  if (!m_sAfterNul.empty()) {
    sReport += icMsgValidateWarning;
    sReport += sSigPathName;
    sReport += " - Text continues after a NUL character; only the text before it is shown.\n";
    rv = icMaxStatus(rv, icValidateWarning);
  }

  return rv;
}

#ifdef ICC_USE_ZLIB
static const unsigned char icFaultyXmlZipData[4] = { 0,0,0,1 };
#endif

/**
 ****************************************************************************
 * Name: CIccTagZipUtf8Text::CIccTagZipUtf8Text
 * 
 * Purpose: Constructor
 * 
 *****************************************************************************
 */
CIccTagZipUtf8Text::CIccTagZipUtf8Text()
{
  m_pZipBuf = NULL;
  m_nBufSize = 0;
}

/**
 ****************************************************************************
 * Name: CIccTagZipUtf8Text::CIccTagZipUtf8Text
 * 
 * Purpose: Copy Constructor
 *
 * Args:
 *  ITT = The CIccTagText object to be copied
 *****************************************************************************
 */
CIccTagZipUtf8Text::CIccTagZipUtf8Text(const CIccTagZipUtf8Text &ITT)
{
  m_pZipBuf = NULL;
  m_nBufSize = 0;
  AllocBuffer(ITT.BufferSize());
  if (m_pZipBuf) {
    memcpy(m_pZipBuf, ITT.GetBuffer(), m_nBufSize);
  }
}

/**
 ****************************************************************************
 * Name: CIccTagZipUtf8Text::operator=
 * 
 * Purpose: Copy Operator
 *
 * Args:
 *  TextTag = The CIccTagText object to be copied
 *****************************************************************************
 */
CIccTagZipUtf8Text &CIccTagZipUtf8Text::operator=(const CIccTagZipUtf8Text &ITT)
{
  if (&ITT == this)
    return *this;

  AllocBuffer(ITT.BufferSize());
  if (m_pZipBuf) {
    memcpy(m_pZipBuf, ITT.GetBuffer(), m_nBufSize);
  }

  return *this;
}

/**
 ****************************************************************************
 * Name: CIccTagZipUtf8Text::~CIccTagZipUtf8Text
 * 
 * Purpose: Destructor
 * 
 *****************************************************************************
 */
CIccTagZipUtf8Text::~CIccTagZipUtf8Text()
{
  free(m_pZipBuf);
}

/**
 ****************************************************************************
 * Name: CIccTagZipUtf8Text::Read
 * 
 * Purpose: Read in a text type tag into a data block
 * 
 * Args:
 *  size - # of bytes in tag,
 *  pIO - IO object to read tag from
 * 
 * Return: 
 *  true = successful, false = failure
 *****************************************************************************
 */
bool CIccTagZipUtf8Text::Read(icUInt32Number size, CIccIO *pIO)
{
  icTagTypeSignature sig;

  if (size < (sizeof(icTagTypeSignature) + sizeof(icUInt32Number)) || !pIO) {
    AllocBuffer(0);
    return false;
  }

  if (!pIO->Read32(&sig))
    return false;

  if (!pIO->Read32(&m_nReserved))
    return false;

  icUInt32Number nSize = size - sizeof(icTagTypeSignature) - sizeof(icUInt32Number);

  icUChar *pBuf = AllocBuffer(nSize);

  // #1743 again, at the call site that fix did not reach. AllocBuffer() returns NULL
  // for two unrelated reasons -- a legitimate zero-size request, and a failed
  // malloc/icRealloc -- so NULL on its own cannot be treated as an error. A non-zero
  // nSize with a NULL buffer is unambiguously the allocation failure: the guarded copy
  // below is then skipped and the tag is left empty (m_pZipBuf NULL, m_nBufSize 0),
  // but the function still reported success. That is the same silent data loss as
  // #1521 and #1743, here on the read path, where it turns a truncated allocation into
  // a profile that loads with a silently empty text tag.
  if (nSize && !pBuf)
    return false;

  if (m_nBufSize && pBuf) {
    if (pIO->Read8(pBuf, m_nBufSize) != m_nBufSize) {
      return false;
    }
  }

  return true;
}

/**
 ****************************************************************************
 * Name: CIccTagZipUtf8Text::Write
 * 
 * Purpose: Write a text type tag to a file
 * 
 * Args: 
 *  pIO - The IO object to write tag to.
 * 
 * Return: 
 *  true = succesful, false = failure
 *****************************************************************************
 */
bool CIccTagZipUtf8Text::Write(CIccIO *pIO)
{
  icTagTypeSignature sig = GetType();

  if (!pIO)
   return false;

  if (!pIO->Write32(&sig))
   return false;

  if (!pIO->Write32(&m_nReserved))
    return false;

  if (m_pZipBuf) {
    if (pIO->Write8(m_pZipBuf, m_nBufSize) != m_nBufSize)
      return false;
  }
  return true;
}

/**
 ****************************************************************************
 * Name: CIccTagZipUtf8Text::Describe
 * 
 * Purpose: Dump data associated with the tag to a string
 * 
 * Args: 
 *  sDescription - string to concatenate tag dump to
 *****************************************************************************
 */
void CIccTagZipUtf8Text::Describe(std::string &sDescription, int /* nVerboseness */)
{
  std::string str;
#ifdef ICC_USE_ZLIB
  if (!GetText(str)) {
    sDescription += "Error! - Unable to decompress text data.\n";
  }
  else if (m_nBufSize > 4 && !memcmp(m_pZipBuf, icFaultyXmlZipData, 4)) {
    sDescription += "Warning! - Correcting for improperly encoded ";
    sDescription += CIccTagCreator::GetTagTypeSigName(GetType());
    sDescription += " tag.\n\n";
  }

  sDescription += "ZLib Compressed String=\"";
  sDescription += str;
  sDescription += "\"\n";
#else
  const size_t sizeSize = 30;
  char size[sizeSize];
  snprintf(size, sizeSize, "%u", (unsigned int) m_nBufSize);
  // Marker spelled "COMPRESSED" (was the typo "COMPESSED") to match the
  // END_COMPRESSED_DATA line below, and the ["..."] delimiter is balanced so the
  // byte count is quoted symmetrically. This no-zlib branch dumps the raw
  // compressed bytes as hex because the CMM cannot inflate them here.
  sDescription += "BEGIN_COMPRESSED_DATA[\"";
  sDescription += size;
  sDescription += "\"]\n";
  if (m_nBufSize) {
    icMemDump(str, m_pZipBuf, m_nBufSize);
    sDescription += str;
    sDescription += "\n";
  }
  sDescription += "END_COMPRESSED_DATA\n";
#endif
}

/**
 ****************************************************************************
 * Name: CIccTagZipUtf8Text::GetText
 * 
 * Purpose: Allows text data associated with the tag to be set.
 * 
 * Args: 
 *  text - string to put uncompressed text into
 *****************************************************************************
 */
bool CIccTagZipUtf8Text::GetText(std::string &str) const
{
#ifndef ICC_USE_ZLIB
  str="";
  return false;
#else
  int zstat;
  z_stream zstr;
  memset(&zstr, 0, sizeof(zstr));
  icUtf8Vector buf(32767, 0);

  // Remember how much of str belongs to the caller, so a failed decode can hand back
  // exactly what it was given. The loop below appends each inflated chunk to str and
  // can then return false from inside the loop when inflate() rejects a later chunk --
  // which left the caller holding a partial decode alongside a false return, while the
  // no-zlib path a few lines above clears str before failing. The two configurations
  // disagreed about what str means on failure: cleared in one, partially written in
  // the other. Truncating back to nOrigSize on the failure path makes the failure
  // atomic and makes both agree that false leaves nothing appended.
  //
  // Rewinding rather than inflating into a scratch string avoids doubling peak memory
  // while preserving the caller's original contents on failure.
  const size_t nOrigSize = str.size();
  // Text tags are human-readable metadata, so 16 MiB already exceeds legitimate
  // content while bounding hostile expansion more tightly than binary dataType tags.
  const size_t nMaxInflatedBytes = 0x01000000;
  size_t nInflatedBytes = 0;

  zstat = inflateInit(&zstr);

  if (zstat != Z_OK) {
    return false;
  }

  zstat = inflateReset(&zstr);

  if (zstat != Z_OK) {
    // Mirror of the deflateReset() path in SetText(): inflateInit() has already
    // allocated the stream's internal state, so returning without inflateEnd()
    // leaks it. The decode loop below does call inflateEnd() before its own error
    // returns; only this early exit was missing it.
    inflateEnd(&zstr);
    return false;
  }

  if (m_nBufSize > 4 && !memcmp(m_pZipBuf, icFaultyXmlZipData, 4)) {
    //xrite creates invalid zipXMLType tags
    zstr.next_in = m_pZipBuf+4;
    zstr.avail_in = m_nBufSize-4;
  }
  else {
    zstr.next_in = m_pZipBuf;
    zstr.avail_in = m_nBufSize;
  }

  do {
    unsigned int n;

    zstr.next_out = buf.data();
    zstr.avail_out = (uInt)buf.size();

    zstat = inflate(&zstr, Z_SYNC_FLUSH);

    if (zstat != Z_OK && zstat != Z_STREAM_END) {
      // The only failure return that can be reached with chunks already appended, so
      // the only one that has to rewind. The two earlier exits above run before the
      // loop and leave str untouched by construction.
      str.resize(nOrigSize);
      inflateEnd(&zstr);
      return false;
    }

    n = (unsigned int)buf.size() - zstr.avail_out;
    if (n > nMaxInflatedBytes - nInflatedBytes) {
      str.resize(nOrigSize);
      inflateEnd(&zstr);
      return false;
    }
    nInflatedBytes += n;

    // Append the inflated bytes wholesale. The previous per-byte `str += buf[i]`
    // implicitly converted each icUtf8Vector element (unsigned char) to
    // std::string's signed char, which UBSan's implicit-integer-sign-change check
    // flags for any byte >= 128 (e.g. 0xC0 -> -64) even though the byte value is
    // preserved (#1789). Appending through a char* keeps
    // the exact bytes with no per-element conversion, and is faster.
    str.append(reinterpret_cast<const char *>(buf.data()), n);
  } while (zstat != Z_STREAM_END);

  inflateEnd(&zstr);

  return true;
#endif
}


/**
 ****************************************************************************
 * Name: CIccTagZipUtf8Text::SetText
 * 
 * Purpose: Allows text data associated with the tag to be set.
 * 
 * Args: 
 *  szText - zero terminated string to put in tag
 *****************************************************************************
 */
bool CIccTagZipUtf8Text::SetText(const icUChar *szText)
{
#ifndef ICC_USE_ZLIB
  (void)szText; // dummy to let the compiler know the value is really used below
  return false;
#else
  if (!szText)
    szText = (const icUChar*)"";

  icUInt32Number nSize = (icUInt32Number)strlen((const char*)szText) + 1;
  icUtf8Vector compress;
  int i;

  int zstat;
  z_stream zstr;
  icUtf8Vector buf(32767);
  memset(&zstr, 0, sizeof(zstr));

  zstat = deflateInit(&zstr, Z_DEFAULT_COMPRESSION);

  if (zstat != Z_OK) {
    return false;
  }

  zstat = deflateReset(&zstr);
  zstr.next_in = (Bytef*)szText;
  zstr.avail_in = nSize;

  if (zstat != Z_OK) {
    // deflateInit() succeeded above, so it has already allocated the stream's
    // internal state; bailing out here without deflateEnd() leaks it. Every other
    // post-init failure path in this function calls deflateEnd() first - this one
    // did not.
    deflateEnd(&zstr);
    return false;
  }


  do {
    int n;
    zstr.next_out = buf.data();
    zstr.avail_out = (uInt)buf.size();

    zstat = deflate(&zstr, Z_FINISH);

    if (zstat != Z_OK && zstat != Z_STREAM_END) {
      deflateEnd(&zstr);
      return false;
    }

    n = (int)buf.size() - (int)zstr.avail_out;

    for (i = 0; i < n; i++) {
      compress.push_back(buf[i]);
    }
  } while (zstat != Z_STREAM_END);

  deflateEnd(&zstr);

  if (compress.size() > (size_t)(std::numeric_limits<icUInt32Number>::max)()) {
    return false;
  }

  icUInt32Number nCompressedSize = (icUInt32Number)compress.size();
  icUChar *pBuf = AllocBuffer(nCompressedSize);

  // #1743: AllocBuffer() returns NULL when its allocation fails, leaving the tag
  // empty (m_pZipBuf NULL, m_nBufSize 0). The copy below is guarded on pBuf, but the
  // function used to return true regardless - reporting success while storing
  // nothing, the same silent data loss as #1521. Every other failure path in this
  // function returns false, so propagate the allocation result too. (The >4 GB
  // reject above and the bulk memcpy that replaced the old (int)m_nBufSize-bounded
  // copy loop both came from #1745; this adds only the missing failure return.)
  if (!pBuf)
    return false;

  if (nCompressedSize) {
    memcpy(pBuf, &compress[0], nCompressedSize);
  }

  return true;
#endif
}

/**
 ****************************************************************************
 * Name: CIccTagZipUtf8Text::SetText
 * 
 * Purpose: Allows text data associated with the tag to be set.
 * 
 * Args: 
 *  szText - zero terminated string to put in tag
 *****************************************************************************
 */
bool CIccTagZipUtf8Text::SetText(const icUChar16 *szText)
{
  if (!szText) {
    return SetText("");
  }

  icUtf8Vector text;
  icUInt32Number len;
  for (len=0; szText[len]; len++);

  icConvertUTF16toUTF8(szText, &szText[len], text, lenientConversion);

  // #1743: see the matching note in CIccTagUtf8Text::SetText above. The converter
  // leaves the bytes un-terminated and the icUChar overload strlen()s them, so an
  // explicit terminator is required to avoid a heap over-read (and to keep &text[0]
  // defined when len==0 leaves the vector empty).
  text.push_back(0);

  return SetText((const icUChar*)&text[0]);
}



/**
 ******************************************************************************
 * Name: CIccTagZipUtf8Text::AllocBuffer
 * 
 * Purpose: This function allocates room and returns pointer to data buffer to
 *  put string into
 * 
 * Args: 
 *  nSize = Requested size of data buffer.
 * 
 * Return: The character buffer array
 *******************************************************************************
 */
icUChar *CIccTagZipUtf8Text::AllocBuffer(icUInt32Number nSize)
{
  if (m_nBufSize != nSize) {
    if (!nSize) {
      free(m_pZipBuf);
      m_pZipBuf = NULL;
      m_nBufSize = 0;
      return NULL;
    }

    if (!m_nBufSize)
      m_pZipBuf = (icUChar*)malloc(nSize);
    else
      m_pZipBuf = (icUChar*)icRealloc(m_pZipBuf, nSize);

    if (m_pZipBuf)
      m_nBufSize = nSize;
    else
      m_nBufSize = 0;
  }

  return m_pZipBuf;
}


#ifdef ICC_USE_ZLIB
// Whether XML text has to be UTF-8. XML 1.0 section 4.3.3: it does, unless it is
// UTF-16 or its declaration names another encoding.
static bool icXmlTextIsUtf8(const std::string &text)
{
  // UTF-16 and UTF-32 start with a byte order mark, or with a NUL in the first '<'.
  if (!text.compare(0, 2, "\xFE\xFF") || !text.compare(0, 2, "\xFF\xFE") ||
      (text.size() > 1 && (!text[0] || !text[1])))
    return false;

  size_t pos = text.compare(0, 3, "\xEF\xBB\xBF") ? 0 : 3;
  if (text.compare(pos, 5, "<?xml"))
    return true;

  const std::string decl = text.substr(pos, text.find("?>", pos) - pos);
  pos = decl.find("encoding");
  if (pos == std::string::npos)
    return true;
  pos = decl.find_first_of("\"'", pos);
  if (pos == std::string::npos)
    return true;

  std::string name = decl.substr(pos + 1, decl.find(decl[pos], pos + 1) - pos - 1);
  for (char &c : name)
    c = (char)toupper((unsigned char)c);
  return name == "UTF-8";
}
#endif

/**
******************************************************************************
* Name: CIccTagZipUtf8Text::Validate
* 
* Purpose: Check tag data validity.
* 
* Args: 
*  sig = signature of tag being validated,
*  sReport = String to add report information to
* 
* Return: 
*  icValidateStatusOK if valid, or other error status.
******************************************************************************
*/
icValidateStatus CIccTagZipUtf8Text::Validate(std::string sigPath, std::string &sReport, const CIccProfile* pProfile/*=NULL*/) const
{
  icValidateStatus rv = CIccTag::Validate(sigPath, sReport, pProfile);

  CIccInfo Info;
  std::string sSigPathName = Info.GetSigPathName(sigPath);

  if (!m_nBufSize) {
    sReport += icMsgValidateWarning;
    sReport += sSigPathName;
    sReport += " - Empty Tag.\n";
    rv = icMaxStatus(rv, icValidateWarning);
  }
  else {
#ifdef ICC_USE_ZLIB
    std::string sText;
    if (!GetText(sText)) {
      sReport += icMsgValidateNonCompliant;
      sReport += sSigPathName;
      sReport += " - Unable to get text for tag (possibly corrupt compressed data).\n";
      rv = icMaxStatus(rv, icValidateNonCompliant);
    }
    else {
      if (m_nBufSize > 4 && !memcmp(m_pZipBuf, icFaultyXmlZipData, 4)) {
        sReport += icMsgValidateNonCompliant;
        sReport += sSigPathName;
        sReport += " - Improperly encoded ";
        sReport += CIccTagCreator::GetTagTypeSigName(GetType());
        sReport += " tag.\n";
        rv = icMaxStatus(rv, icValidateNonCompliant);
      }

      // ICC.2:2023 10.2.33: the compressed data is a UTF-8 string, the same
      // check as utf8Type (#3123, #3208). zipXmlType shares this code, but 10.2.35
      // asks for XML, which is UTF-8 only if it does not say otherwise.
      if ((GetType() != icSigZipXmlType || icXmlTextIsUtf8(sText)) && !sText.empty() &&
          (sText.size() > INT_MAX ||
           !isLegalUTF8String((const UTF8*)sText.data(), (int)sText.size()))) {
        sReport += icMsgValidateNonCompliant;
        sReport += sSigPathName;
        sReport += " - Text is not valid UTF-8.\n";
        rv = icMaxStatus(rv, icValidateNonCompliant);
      }
    }
#else
    sReport += icMsgValidateWarning;
    sReport += sSigPathName;
    sReport += " - Zip compression not supported by CMM - unable to validate text compression.\n";
    rv = icMaxStatus(rv, icValidateWarning);
#endif
  }
  
  return rv;
}



/**
 ****************************************************************************
 * Name: CIccTagUtf16Text::CIccTagUtf16Text
 * 
 * Purpose: Constructor
 * 
 *****************************************************************************
 */
CIccTagUtf16Text::CIccTagUtf16Text()
{
  m_szText = (icUChar16*)malloc(1*sizeof(icUChar16));
  if (m_szText) {
    m_szText[0] = 0;
    m_nBufSize = 1;
  }
  else
    m_nBufSize = 0;
}

/**
 ****************************************************************************
 * Name: CIccTagUtf16Text::CIccTagUtf16Text
 * 
 * Purpose: Copy Constructor
 *
 * Args:
 *  ITT = The CIccTagText object to be copied
 *****************************************************************************
 */
CIccTagUtf16Text::CIccTagUtf16Text(const CIccTagUtf16Text &ITT)
{
  m_szText = (icUChar16*)malloc(1*sizeof(icUChar16));
  if (m_szText) {
    m_szText[0] = 0;
    m_nBufSize = 1;
    SetText(ITT.m_szText);
  }
  else
    m_nBufSize = 0;
}

/**
 ****************************************************************************
 * Name: CIccTagUtf16Text::operator=
 * 
 * Purpose: Copy Operator
 *
 * Args:
 *  TextTag = The CIccTagText object to be copied
 *****************************************************************************
 */
CIccTagUtf16Text &CIccTagUtf16Text::operator=(const CIccTagUtf16Text &TextTag)
{
  if (&TextTag == this)
    return *this;

  m_szText = (icUChar16*)malloc(1*sizeof(icUChar16));
  if (m_szText) {
    m_szText[0] = '\0';
    m_nBufSize = 1;
    SetText(TextTag.m_szText);
  }
  else
    m_nBufSize = 0;

  return *this;
}

/**
 ****************************************************************************
 * Name: CIccTagUtf16Text::~CIccTagUtf16Text
 * 
 * Purpose: Destructor
 * 
 *****************************************************************************
 */
CIccTagUtf16Text::~CIccTagUtf16Text()
{
  free(m_szText);
}

/**
 ****************************************************************************
 * Name: CIccTagUtf16Text::GetLength
 * 
 * Purpose: Get length of utf16 string
 * 
 *****************************************************************************
 */
icUInt32Number CIccTagUtf16Text::GetLength() const
{
  icUInt32Number n;
  if (!m_szText || !m_nBufSize)
    return 0;

  // Bounded by the buffer alone. A lower bound made Release cut longer text and
  // drop its terminator, and copying the tag then read past the buffer.
  for (n=0; n<m_nBufSize && m_szText[n]; n++);

  return n;
}

/**
 ****************************************************************************
 * Name: CIccTagUtf16Text::Read
 * 
 * Purpose: Read in a text type tag into a data block
 * 
 * Args:
 *  size - # of bytes in tag,
 *  pIO - IO object to read tag from
 * 
 * Return: 
 *  true = successful, false = failure
 *****************************************************************************
 */
bool CIccTagUtf16Text::Read(icUInt32Number size, CIccIO *pIO)
{
  icTagTypeSignature sig;

  if (size<sizeof(icTagTypeSignature) || !pIO) {
    m_szText[0] = '\0';
    return false;
  }
  
  size_t minimumSize = sizeof(icTagTypeSignature)
                    + sizeof(icUInt32Number)
                    + sizeof(icUChar16);
  
  if (size < minimumSize)
    return false;

  if (!pIO->Read32(&sig))
    return false;

  if (!pIO->Read32(&m_nReserved))
    return false;

  size_t nSize = (size - sizeof(icTagTypeSignature) - sizeof(icUInt32Number))/sizeof(icUChar16);

  icUChar16 *pBuf = GetBuffer((icUInt32Number)nSize+1);

  if (nSize) {
    if (pIO->Read16(pBuf, nSize) != nSize) {
      return false;
    }
  }
  
  // always NULL terminate the string
  pBuf[nSize] = 0;

  Release();

  return true;
}

/**
 ****************************************************************************
 * Name: CIccTagUtf16Text::Write
 * 
 * Purpose: Write a text type tag to a file
 * 
 * Args: 
 *  pIO - The IO object to write tag to.
 * 
 * Return: 
 *  true = succesful, false = failure
 *****************************************************************************
 */
bool CIccTagUtf16Text::Write(CIccIO *pIO)
{
  icTagTypeSignature sig = GetType();

  if (!pIO)
   return false;

  if (!pIO->Write32(&sig))
   return false;

  if (!pIO->Write32(&m_nReserved))
    return false;

  if (!m_szText)
    return false;

  size_t nSize = GetLength();

  if (nSize) {
    if (pIO->Write16(m_szText, nSize) != nSize)
      return false;
  }

  return true;
}

/**
 ****************************************************************************
 * Name: CIccTagUtf16Text::Describe
 * 
 * Purpose: Dump data associated with the tag to a string
 * 
 * Args: 
 *  sDescription - string to concatenate tag dump to
 *****************************************************************************
 */
void CIccTagUtf16Text::Describe(std::string &sDescription, int nVerboseness)
{
    sDescription += "UTF16 Length = ";
    if (m_szText && *m_szText) {
        const size_t bufSize = 40;
        char buf[bufSize];
        snprintf(buf, bufSize, "%u bytes\n", (unsigned int) m_nBufSize);
        sDescription += buf;
    }
    else
        sDescription += "0 (NULL)";

    if (nVerboseness > 25) {
        sDescription += "\"";
        if (m_szText && *m_szText) {
            std::string   s;
            if ((nVerboseness > 50) || (m_nBufSize < BRIEF_STRING_SIZE)) {
                // output entire string if short or doing verbose
                sDescription += GetText(s);
            }
            else {
                // copy just first part of string to keep nVerboseness under control
                char buf[BRIEF_STRING_SIZE + 1];
                strncpy(buf, GetText(s), BRIEF_STRING_SIZE);
                buf[BRIEF_STRING_SIZE] = '\0'; // ensure NULL termination
                sDescription += buf;
                sDescription += "\n... <!truncated!>";
            }
        }
        sDescription += "\"\n";
    }

}

/**
 ****************************************************************************
 * Name: CIccTagUtf16Text::GetText
 * 
 * Purpose: Allows text data associated with the tag to be fetched.
 * 
 * Args: 
 *  buf - buffer to put tag data into. 
 * Returns: buf.c_str() 
 *****************************************************************************
 */
const icChar *CIccTagUtf16Text::GetText(std::string &buf) const
{
  icUtf8Vector str;

  icConvertUTF16toUTF8(m_szText, &m_szText[GetLength()], str, lenientConversion);

  buf.clear();
  icUtf8Vector::iterator c;
  c=str.begin();
  if (str.size()>2 && (str[0]==0xff && str[1]==0xfe)) {
    c++; c++;
  }
  if (c != str.end()) {
    buf.append(reinterpret_cast<const char*>(&*c), static_cast<std::string::size_type>(str.end() - c));
  }

  return buf.c_str();
}


/**
 ****************************************************************************
 * Name: CIccTagUtf16Text::SetText
 * 
 * Purpose: Allows text data associated with the tag to be set.
 * 
 * Args: 
 *  szText - zero terminated string to put in tag
 *****************************************************************************
 */
void CIccTagUtf16Text::SetText(const icUChar16 *szText)
{
  if (!szText) {
    icUChar16 c=0;
    SetText(&c);
    return;
  }

  icUInt32Number n;
  for (n=0; szText[n]; n++);

  icUInt32Number len=n + 1;
  icUChar16 *szBuf = GetBuffer(len);  // this internally allocates m_szText

  memcpy(szBuf, szText, len*sizeof(icUChar16));
  Release();
}

/**
 ****************************************************************************
 * Name: CIccTagUtf16Text::SetText
 * 
 * Purpose: Allows text data associated with the tag to be set.
 * 
 * Args: 
 *  szText - zero terminated string to put in tag
 *****************************************************************************
 */
void CIccTagUtf16Text::SetText(const icUChar *szText)
{
  if (!szText) {
    icUChar16 c=0;
    SetText(&c);
    return;
  }

  icUtf16Vector str;
  size_t inputLen = strlen((icChar*)szText);
  icConvertUTF8toUTF16(szText, szText+inputLen+1, str, lenientConversion);

  if (str.empty()) {
    icUChar16 c=0;
    SetText(&c);
    return;
  }

  int pos = 0;
  if (str[0]==0xfeff) {
    pos = 1;
  }

  icUInt32Number nSize = (icUInt32Number)(str.size()-pos);
  icUChar16 *szBuf = GetBuffer(nSize);  // this internally allocates m_szText

  if (nSize)
    memcpy(szBuf, &str[pos], nSize*sizeof(icUChar16));
  Release();
}

/**
 ****************************************************************************
 * Name: *CIccTagUtf16Text::operator=
 * 
 * Purpose: Define assignment operator to associate text with tag.
 * 
 * Args: 
 *  szText - zero terminated string to put in the tag
 *
 * Return: A pointer to the string assigned to the tag.
 *****************************************************************************
 */
CIccTagUtf16Text& CIccTagUtf16Text::operator=(const icUChar16 *szText)
{
  SetText(szText);
  return *this;
}

/**
 ******************************************************************************
 * Name: CIccTagUtf16Text::GetBuffer
 * 
 * Purpose: This function allocates room and returns pointer to data buffer to
 *  put string into
 * 
 * Args: 
 *  nSize = Requested size of data buffer.
 * 
 * Return: The utf16 character buffer array
 *******************************************************************************
 */
icUChar16 *CIccTagUtf16Text::GetBuffer(icUInt32Number nSize)
{
  if (m_nBufSize < nSize) {
    m_szText = (icUChar16*)icRealloc(m_szText, (nSize+1)*sizeof(icUChar16));
    if (m_szText) {
      m_szText[nSize] = 0;
      m_nBufSize = nSize;
    }
    else {
      m_nBufSize = 0;
    }
  }

  return m_szText;
}

/**
 ****************************************************************************
 * Name: CIccTagUtf16Text::Release
 * 
 * Purpose: This will resize the buffer to fit the zero terminated string in
 *  the buffer.
 *****************************************************************************
 */
void CIccTagUtf16Text::Release()
{
  icUInt32Number nSize = GetLength()+1;

  if (nSize < m_nBufSize-1) {
    m_szText=(icUChar16*)icRealloc(m_szText, (nSize+1)*sizeof(icUChar16));
    if (m_szText)
      m_nBufSize = nSize+1;
    else
      m_nBufSize = 0;
  }
}


/**
******************************************************************************
* Name: CIccTagUtf16Text::Validate
* 
* Purpose: Check tag data validity.
* 
* Args: 
*  sig = signature of tag being validated,
*  sReport = String to add report information to
* 
* Return: 
*  icValidateStatusOK if valid, or other error status.
******************************************************************************
*/
icValidateStatus CIccTagUtf16Text::Validate(std::string sigPath, std::string &sReport, const CIccProfile* pProfile/*=NULL*/) const
{
  icValidateStatus rv = CIccTag::Validate(sigPath, sReport, pProfile);

  CIccInfo Info;
  std::string sSigPathName = Info.GetSigPathName(sigPath);

  if (!m_nBufSize) {
    sReport += icMsgValidateWarning;
    sReport += sSigPathName;
    sReport += " - Empty Tag.\n";
    rv = icMaxStatus(rv, icValidateWarning);
  }

  return rv;
}



/**
 ****************************************************************************
 * Name: CIccTagTextDescription::CIccTagTextDescription
 * 
 * Purpose: Constructor
 * 
 *****************************************************************************
 */
CIccTagTextDescription::CIccTagTextDescription()
{
  m_szText = (icChar*)malloc(1);
  if (m_szText) {
    m_szText[0] = 0;
    m_nASCIISize = 1;
  }
  else
    m_nASCIISize = 0;

  m_uzUnicodeText = (icUInt16Number*)calloc(1, sizeof(icUInt16Number));
  m_nUnicodeSize = 0;

  m_nUnicodeLanguageCode = 0;

  m_nScriptSize = 0;
  m_nScriptCode = 0;
  memset(m_szScriptText, 0, sizeof(m_szScriptText));

  m_bInvalidScript = false;
}

/**
 ****************************************************************************
 * Name: CIccTagTextDescription::CIccTagTextDescription
 * 
 * Purpose: Copy Constructor
 *
 * Args:
 *  ITTD = The CIccTagTextDescription object to be copied
 *****************************************************************************
 */
CIccTagTextDescription::CIccTagTextDescription(const CIccTagTextDescription &ITTD)
{
  m_nASCIISize = ITTD.m_nASCIISize;
  m_nUnicodeSize = ITTD.m_nUnicodeSize;
  m_nUnicodeLanguageCode = ITTD.m_nUnicodeLanguageCode;
  m_nScriptSize = ITTD.m_nScriptSize;
  m_nScriptCode = ITTD.m_nScriptCode;

  if (m_nASCIISize) {
    m_szText = (icChar*)malloc(m_nASCIISize * sizeof(icChar));
    if (m_szText)
      memcpy(m_szText, ITTD.m_szText, m_nASCIISize*sizeof(icChar));
    else
      m_nASCIISize = 0;
  }
  else {
    m_nASCIISize = 1;
    m_szText = (icChar*)calloc(m_nASCIISize, sizeof(icChar));
    if (m_szText)
      m_szText[0] = '\0';
    else
      m_nASCIISize = 0;
  }

  m_uzUnicodeText = (icUInt16Number*)calloc((size_t)m_nUnicodeSize + 1, sizeof(icUInt16Number));
  if (!m_uzUnicodeText)
    m_nUnicodeSize = 0;
  else if (m_nUnicodeSize)
    memcpy(m_uzUnicodeText, ITTD.m_uzUnicodeText, m_nUnicodeSize*sizeof(icUInt16Number));

  memcpy(m_szScriptText, ITTD.m_szScriptText, sizeof(m_szScriptText));

  m_bInvalidScript = ITTD.m_bInvalidScript;
}


/**
 ****************************************************************************
 * Name: CIccTagTextDescription::operator=
 * 
 * Purpose: Copy Operator
 *
 * Args:
 *  TextDescTag = The CIccTagTextDescription object to be copied
 *****************************************************************************
 */
CIccTagTextDescription &CIccTagTextDescription::operator=(const CIccTagTextDescription& TextDescTag)
{
  if (&TextDescTag == this)
    return *this;

  m_nASCIISize = TextDescTag.m_nASCIISize;
  m_nUnicodeSize = TextDescTag.m_nUnicodeSize;
  m_nUnicodeLanguageCode = TextDescTag.m_nUnicodeLanguageCode;
  m_nScriptSize = TextDescTag.m_nScriptSize;
  m_nScriptCode = TextDescTag.m_nScriptCode;

  free(m_szText);
  if (m_nASCIISize) {
    m_szText = (icChar*)calloc(m_nASCIISize, sizeof(icChar));
    if (m_szText)
      memcpy(m_szText, TextDescTag.m_szText, m_nASCIISize*sizeof(icChar));
    else
      m_nASCIISize = 0;
  }
  else {
    m_nASCIISize = 1;
    m_szText = (icChar*)calloc(m_nASCIISize, sizeof(icChar));
    if (m_szText)
      m_szText[0] = '\0';
    else
      m_nASCIISize = 0;
  }

  free(m_uzUnicodeText);
  m_uzUnicodeText = (icUInt16Number*)calloc((size_t)m_nUnicodeSize + 1, sizeof(icUInt16Number));
  if (!m_uzUnicodeText)
    m_nUnicodeSize = 0;
  else if (m_nUnicodeSize)
    memcpy(m_uzUnicodeText, TextDescTag.m_uzUnicodeText, m_nUnicodeSize*sizeof(icUInt16Number));

  memcpy(m_szScriptText, TextDescTag.m_szScriptText, sizeof(m_szScriptText));

  m_bInvalidScript = TextDescTag.m_bInvalidScript;

  return *this;  
}

/**
 ****************************************************************************
 * Name: CIccTagTextDescription::~CIccTagTextDescription
 * 
 * Purpose: Destructor
 * 
 *****************************************************************************
 */
CIccTagTextDescription::~CIccTagTextDescription()
{
  free(m_szText);
  free(m_uzUnicodeText);
}

/**
 ****************************************************************************
 * Name: CIccTagTextDescription::Read
 * 
 * Purpose: Read in the tag contents into a data block
 * 
 * Args:
 *  size - # of bytes in tag,
 *  pIO - IO object to read tag from
 * 
 * Return: 
 *  true = successful, false = failure
 *****************************************************************************
 */
bool CIccTagTextDescription::Read(icUInt32Number size, CIccIO *pIO)
{
  if (!pIO || size < 3 * sizeof(icUInt32Number))
    return false;

  icTagTypeSignature sig;

  m_szText[0] = '\0';
  int64_t nEnd = pIO->Tell() + size;

  icUInt32Number nSize;

  if (!pIO->Read32(&sig) ||
      !pIO->Read32(&m_nReserved) ||
      !pIO->Read32(&nSize))
    return false;

  if (3*sizeof(icUInt32Number) + nSize > size)
    return false;

  // Prevent excessive allocation - limit to 64MB
  const icUInt32Number MAX_TEXT_SIZE = 67108864;
  if (nSize > MAX_TEXT_SIZE)
    return false;

  icChar *pBuf = GetBuffer(nSize+1);

  if (nSize) {
    if (pIO->Read8(pBuf, nSize) != nSize) {
      return false;
    }
  }

  // always NULL terminate the string!
  m_szText[nSize] = '\0';
  
  Release();

  if ( (pIO->Tell() + int64_t(2 * sizeof(icUInt32Number))) > nEnd)
    return false;

  if (!pIO->Read32(&m_nUnicodeLanguageCode) ||
      !pIO->Read32(&nSize))
    return false;

  // Calculations in GetUnicodeBuffer() can cause wrap-around error
  if (nSize == 0xFFFFFFFF) 
    return false;

  // Prevent excessive allocation - limit to 64MB (33M icUInt16Number)
  if (nSize > kMaxUnicodeSize)
    return false;

  icUInt16Number *pBuf16 = GetUnicodeBuffer(nSize);
  if (!pBuf16)
    return false;

  if (nSize) {
    if (pIO->Read16(pBuf16, nSize) != nSize) {
      return false;
    }
  }
  pBuf16[nSize] = 0;

  // GetUnicodeBuffer() adds two terminators. They are not part of the count, and
  // written as if they were, they made an unedited tag 4 bytes longer.
  m_nUnicodeSize = nSize;

  if (pIO->Tell()+3 > nEnd)
    return false;

  if (!pIO->Read16(&m_nScriptCode) ||
      !pIO->Read8(&m_nScriptSize))
     return false;
  
  if (pIO->Tell() + m_nScriptSize> nEnd ||
      m_nScriptSize > sizeof(m_szScriptText))
    return false;

  // A tag can end after the stored count. What follows it is another tag.
  const int64_t nScriptLeft = nEnd - pIO->Tell();
  const size_t nScriptMax = nScriptLeft < 67 ? (size_t)nScriptLeft : 67;
  size_t nScriptLen = nScriptMax ? pIO->Read8(m_szScriptText, nScriptMax) : 0;

  if (nScriptLen < m_nScriptSize)
    return false;

  if (nScriptLen<67) {
    memset(&m_szScriptText[nScriptLen], 0, 67-nScriptLen);
    m_bInvalidScript = true;
  }

  return true;
}

/**
 ****************************************************************************
 * Name: CIccTagTextDescription::Write
 * 
 * Purpose: Write the tag to a file
 * 
 * Args: 
 *  pIO - The IO object to write tag to.
 * 
 * Return: 
 *  true = succesful, false = failure
 *****************************************************************************
 */
bool CIccTagTextDescription::Write(CIccIO *pIO)
{
  icTagTypeSignature sig = GetType();
  icUInt32Number zero = 0;

  if (!pIO)
   return false;

  if (!pIO->Write32(&sig) ||
      !pIO->Write32(&m_nReserved) ||
      !pIO->Write32(&m_nASCIISize))
    return false;

  if (m_nASCIISize) {
    if (pIO->Write8(m_szText, m_nASCIISize) != m_nASCIISize)
      return false;
  }

  if (!pIO->Write32(&m_nUnicodeLanguageCode))
    return false;

  if (m_nUnicodeSize) {
    // GetUnicodeBuffer() counts two terminators. Do not write a count that Read
    // refuses; the text and its terminator fit below the limit.
    icUInt32Number nUnicodeSize = m_nUnicodeSize;
    if (nUnicodeSize > kMaxUnicodeSize)
      nUnicodeSize = kMaxUnicodeSize;
    if (!pIO->Write32(&nUnicodeSize) ||
        pIO->Write16(m_uzUnicodeText, nUnicodeSize) != nUnicodeSize)
      return false;
  }
  else {
    if (!pIO->Write32(&zero))
      return false;
  }

  if (!pIO->Write16(&m_nScriptCode) ||
      !pIO->Write8(&m_nScriptSize) ||
      pIO->Write8(m_szScriptText, 67)!= 67)
    return false;

  m_bInvalidScript = false;

  return true;
}

/**
 ****************************************************************************
 * Name: CIccTagTextDescription::Describe
 * 
 * Purpose: Dump data associated with the tag to a string
 * 
 * Args: 
 *  sDescription - string to concatenate tag dump to
 *****************************************************************************
 */
void CIccTagTextDescription::Describe(std::string &sDescription, int nVerboseness)
{
  sDescription += "TextDescription Length = ";
  if (m_szText && *m_szText) {
    const size_t bufSize = 40;
    char buf[bufSize];
    snprintf(buf, bufSize, "%zu bytes\n", strlen(m_szText));
    sDescription += buf;
  }
  else
    sDescription += "0 (NULL)";

  if (nVerboseness > 25) {
    sDescription += "\"";
    if (m_szText && *m_szText) {
      if ((nVerboseness > 50) || (strlen(m_szText) < BRIEF_STRING_SIZE)) {
        // output entire string if short or doing verbose
         sDescription += m_szText;  
      }
      else {
        // copy just first part of string to keep nVerboseness under control
        char buf[BRIEF_STRING_SIZE+1];
        strncpy(buf, m_szText, BRIEF_STRING_SIZE);
        buf[BRIEF_STRING_SIZE] = '\0'; // ensure NULL termination
        sDescription += buf;
        sDescription += "\n... <!truncated!>";
      } 
    }
    sDescription += "\"\n";
  }
}


/**
 ****************************************************************************
 * Name: CIccTagTextDescription::SetText
 * 
 * Purpose: Allows text data associated with the tag to be set.
 * 
 * Args: 
 *  szText - zero terminated string to put in tag
 *****************************************************************************
 */
void CIccTagTextDescription::SetText(const icChar *szText)
{
  m_bInvalidScript = false;

  if (!szText) {
    SetText("");
    return;
  }

  icUInt32Number len=(icUInt32Number)strlen(szText) + 1;
  icChar *szBuf = GetBuffer(len);
  if (szBuf)
    strcpy(szBuf, szText);
  Release();
}

/**
 ****************************************************************************
 * Name: CIccTagTextDescription::operator=
 * 
 * Purpose: Define assignment operator to associate text with tag.
 * 
 * Args: 
 *  szText - zero terminated string to put in the tag
 *
 * Return: A pointer to the string assigned to the tag.
 *****************************************************************************
 */
CIccTagTextDescription& CIccTagTextDescription::operator=(const icChar *szText)
{
  SetText(szText);
  return *this;
}

/**
 ****************************************************************************
 * Name: CIccTagTextDescription::GetBuffer
 * 
 * Purpose: This function allocates room and returns pointer to data buffer to
 *  put string into
 * 
 * Args: 
 *  nSize = Requested size of data buffer.
 * 
 * Return: 
 *****************************************************************************
 */
icChar *CIccTagTextDescription::GetBuffer(icUInt32Number nSize)
{
  if (m_nASCIISize < (nSize+1)) {
    m_szText = (icChar*)icRealloc(m_szText, (nSize+1));
    if (m_szText) {
      m_szText[nSize] = '\0';
      m_nASCIISize = (nSize+1); // include NULL termination!
    }
    else
      m_nASCIISize = 0;
  }

  return m_szText;
}

/**
 ****************************************************************************
 * Name: CIccTagTextDescription::Release
 * 
 * Purpose: This will resize the buffer to fit the zero terminated string in
 *  the buffer.
 *****************************************************************************
 */
void CIccTagTextDescription::Release()
{
  if (m_szText) {
    icUInt32Number nSize = (icUInt32Number)strlen(m_szText);
    if (nSize < m_nASCIISize-1) {
      m_szText=(icChar*)icRealloc(m_szText, nSize+1);
      if (m_szText)
        m_nASCIISize = nSize+1;
      else
        m_nASCIISize = 0;
    }
  }
  else
    m_nASCIISize = 0;
}

/**
 ****************************************************************************
 * Name: CIccTagTextDescription::GetUnicodeBuffer
 * 
 * Purpose: This function allocates room and returns pointer to data buffer to
 *  put string into
 * 
 * Args: 
 *  nSize = Requested size of data buffer.
 * 
 * Return: 
 *****************************************************************************
 */
icUInt16Number *CIccTagTextDescription::GetUnicodeBuffer(icUInt32Number nSize)
{
  if (m_nUnicodeSize < (nSize+2)) { // test for existing size must include the NULL termination!
    m_uzUnicodeText = (icUInt16Number*)icRealloc(m_uzUnicodeText, (nSize+2)*sizeof(icUInt16Number));
    if (m_uzUnicodeText) {
      m_uzUnicodeText[nSize] = 0;
      m_uzUnicodeText[nSize+1] = 0;
      m_nUnicodeSize = nSize+2;
    }
    else
      m_nUnicodeSize = 0;
  }

  return m_uzUnicodeText;
}

/**
 ****************************************************************************
 * Name: CIccTagTextDescription::ReleaseUnicode
 * 
 * Purpose: This will resize the buffer to fit the zero terminated string in
 *  the buffer.
 *****************************************************************************
 */
void CIccTagTextDescription::ReleaseUnicode()
{
  icUInt32Number i;
  // Bounded by what Read accepts. A lower bound here cut longer text in two.
  icUInt32Number nLimit = m_nUnicodeSize;
  if (m_nUnicodeSize > kMaxUnicodeSize)
    nLimit = kMaxUnicodeSize;

  // even if the string is not NULL terminated, don't read over the end!
  for (i=0; i < nLimit && m_uzUnicodeText[i]; i++);

  icUInt32Number nSize = i+1;

  // try to keep 2 NULLs at the end, to deal with malformed unicode
  // but don't reallocate because of the NULLs
  if (m_nUnicodeSize > nSize+2) {
    m_uzUnicodeText=(icUInt16Number*)icRealloc(m_uzUnicodeText, (nSize+2)*sizeof(icUInt16Number));
    if (m_uzUnicodeText) {
      m_uzUnicodeText[nSize] = 0;
      m_uzUnicodeText[nSize+1] = 0;
      m_nUnicodeSize = nSize+2;
    }
    else
      m_nUnicodeSize = 0;
  }
}


/**
******************************************************************************
* Name: CIccTagTextDescription::Validate
* 
* Purpose: Check tag data validity.
* 
* Args: 
*  sig = signature of tag being validated,
*  sReport = String to add report information to
* 
* Return: 
*  icValidateStatusOK if valid, or other error status.
******************************************************************************
*/
icValidateStatus CIccTagTextDescription::Validate(std::string sigPath, std::string &sReport, const CIccProfile* pProfile/*=NULL*/) const
{
  icValidateStatus rv = CIccTag::Validate(sigPath, sReport, pProfile);

  CIccInfo Info;
  std::string sSigPathName = Info.GetSigPathName(sigPath);

  if (m_nScriptSize>67) {
    sReport += icMsgValidateNonCompliant;
    sReport += sSigPathName;
    sReport += " - ScriptCode count must not be greater than 67.\n";

    rv =icMaxStatus(rv, icValidateNonCompliant);
  }

  if (m_bInvalidScript) {
    sReport += icMsgValidateNonCompliant;
    sReport += sSigPathName;
    sReport += " - ScriptCode must contain 67 bytes.\n";

    rv =icMaxStatus(rv, icValidateNonCompliant);
  }

  return rv;
}

/**
 ****************************************************************************
 * Name: CIccTagSignature::CIccTagSignature
 * 
 * Purpose: Constructor
 * 
 *****************************************************************************
 */
CIccTagSignature::CIccTagSignature()
{
  m_nSig = 0x3f3f3f3f; //'????';
}



/**
 ****************************************************************************
 * Name: CIccTagSignature::CIccTagSignature
 * 
 * Purpose: Copy Constructor
 *
 * Args:
 *  ITS = The CIccTagSignature object to be copied
 *****************************************************************************
 */
CIccTagSignature::CIccTagSignature(const CIccTagSignature &ITS)
{
  m_nSig = ITS.m_nSig;
}



/**
 ****************************************************************************
 * Name: CIccTagSignature::operator=
 * 
 * Purpose: Copy Operator
 *
 * Args:
 *  SignatureTag = The CIccTagSignature object to be copied
 *****************************************************************************
 */
CIccTagSignature &CIccTagSignature::operator=(const CIccTagSignature &SignatureTag)
{
  if (&SignatureTag == this)
    return *this;

  m_nSig = SignatureTag.m_nSig;

  return *this;
}


/**
 ****************************************************************************
 * Name: CIccTagSignature::~CIccTagSignature
 * 
 * Purpose: Destructor
 * 
 *****************************************************************************
 */
CIccTagSignature::~CIccTagSignature()
{
}

/**
 ****************************************************************************
 * Name: CIccTagSignature::Read
 * 
 * Purpose: Read in the tag contents into a data block
 * 
 * Args:
 *  size - # of bytes in tag,
 *  pIO - IO object to read tag from
 * 
 * Return: 
 *  true = successful, false = failure
 *****************************************************************************
 */
bool CIccTagSignature::Read(icUInt32Number size, CIccIO *pIO)
{
  icTagTypeSignature sig;

  if (sizeof(icTagTypeSignature) + 2*sizeof(icUInt32Number) > size)
    return false;

  if (!pIO) {
    m_nSig = 0x3f3f3f3f; //'????';
    return false;
  }

  if (!pIO->Read32(&sig))
    return false;

  if (!pIO->Read32(&m_nReserved))
    return false;

  if (!pIO->Read32(&m_nSig))
    return false;

  return true;
}

/**
 ****************************************************************************
 * Name: CIccTagSignature::Write
 * 
 * Purpose: Write the tag to a file
 * 
 * Args: 
 *  pIO - The IO object to write tag to.
 * 
 * Return: 
 *  true = succesful, false = failure
 *****************************************************************************
 */
bool CIccTagSignature::Write(CIccIO *pIO)
{
  icTagTypeSignature sig = GetType();

  if (!pIO)
   return false;

  if (!pIO->Write32(&sig))
   return false;

  if (!pIO->Write32(&m_nReserved))
    return false;

  if (!pIO->Write32(&m_nSig))
    return false;

  return true;
}


/**
 ****************************************************************************
 * Name: CIccTagSignature::Describe
 * 
 * Purpose: Dump data associated with the tag to a string
 * 
 * Args: 
 *  sDescription - string to concatenate tag dump to
 *****************************************************************************
 */
void CIccTagSignature::Describe(std::string &sDescription, int /* nVerboseness */)
{
  CIccInfo Fmt;

  sDescription += Fmt.GetSigName(m_nSig);
  sDescription += "\n";
}


/**
******************************************************************************
* Name: CIccTagSignature::Validate
* 
* Purpose: Check tag data validity.
* 
* Args: 
*  sig = signature of tag being validated,
*  sReport = String to add report information to
* 
* Return: 
*  icValidateStatusOK if valid, or other error status.
******************************************************************************
*/
icValidateStatus CIccTagSignature::Validate(std::string sigPath, std::string &sReport, const CIccProfile* pProfile/*=NULL*/) const
{
  icValidateStatus rv = CIccTag::Validate(sigPath, sReport, pProfile);

  CIccInfo Info;
  std::string sSigPathName = Info.GetSigPathName(sigPath);
  icSignature sig = icGetFirstSigPathSig(sigPath);
  const size_t bufSize = 128;
  char buf[bufSize];

  if (sig==icSigTechnologyTag) {
    switch(m_nSig) {
    case icSigFilmScanner:
    case icSigDigitalCamera:
    case icSigReflectiveScanner:
    case icSigInkJetPrinter:
    case icSigThermalWaxPrinter:
    case icSigElectrophotographicPrinter:
    case icSigElectrostaticPrinter:
    case icSigDyeSublimationPrinter:
    case icSigPhotographicPaperPrinter:
    case icSigFilmWriter:
    case icSigVideoMonitor:
    case icSigVideoCamera:
    case icSigProjectionTelevision:
    case icSigCRTDisplay:
    case icSigPMDisplay:
    case icSigAMDisplay:
    // ICC.1:2022 Table 29 lists these between 'AMD ' and 'KPCD'; both Validate()
    // lists rejected them as NonCompliant because the enum had no row (#2101).
    case icSigLCDDisplay:
    case icSigOLEDDisplay:
    case icSigPhotoCD:
    case icSigPhotoImageSetter:
    case icSigGravure:
    case icSigOffsetLithography:
    case icSigSilkscreen:
    case icSigFlexography:
    case icSigMotionPictureFilmScanner:
    case icSigMotionPictureFilmRecorder:
    case icSigDigitalMotionPictureCamera:
    case icSigDigitalCinemaProjector:
      break;

    default:
      {
        sReport += icMsgValidateNonCompliant;
        sReport += sSigPathName;
        snprintf(buf, bufSize, " - %s: Unknown Technology.\n", Info.GetSigName(m_nSig));
        sReport += buf;
        rv = icMaxStatus(rv, icValidateNonCompliant);
      }
    }
  }
  else if (sig==icSigPerceptualRenderingIntentGamutTag ||
           sig==icSigSaturationRenderingIntentGamutTag) {
    switch(m_nSig) {
    case icSigPerceptualReferenceMediumGamut:
      break;

    default:
      {
        sReport += icMsgValidateNonCompliant;
        sReport += sSigPathName;
        snprintf(buf, bufSize, " - %s: Unknown Reference Medium Gamut.\n", Info.GetSigName(m_nSig));
        sReport += buf;
        rv = icMaxStatus(rv, icValidateNonCompliant);
      }
    }
  }
  else if (sig==icSigColorimetricIntentImageStateTag) {
    switch(m_nSig) {
      case icSigSceneColorimetryEstimates:
      case icSigSceneAppearanceEstimates:
      case icSigFocalPlaneColorimetryEstimates:
      case icSigReflectionHardcopyOriginalColorimetry:
      case icSigReflectionPrintOutputColorimetry:
        break;

      default:
      {
        sReport += icMsgValidateNonCompliant;
        sReport += sSigPathName;
        snprintf(buf, bufSize, " - %s: Unknown Colorimetric Intent Image State.\n", Info.GetSigName(m_nSig));
        sReport += buf;
        rv = icMaxStatus(rv, icValidateNonCompliant);
      }
    }
  }


  return rv;
}

/**
 ****************************************************************************
 * Name: CIccTagNamedColor2::CIccTagNamedColor2
 * 
 * Purpose: Constructor
 * 
 * Args:
 *  nSize = number of named color entries,
 *  nDeviceCoords = number of device channels
 *****************************************************************************
 */
CIccTagNamedColor2::CIccTagNamedColor2(int nSize/*=1*/, int nDeviceCoords/*=0*/)
{
  m_nSize = nSize <1 ? 1 : nSize;
  m_nVendorFlags = 0;
  m_nDeviceCoords = nDeviceCoords;
  if (nDeviceCoords<0)
    m_nDeviceCoords = nDeviceCoords = 0;

  if (nDeviceCoords>0)
    nDeviceCoords--;

  memset(m_szPrefix, 0, sizeof(m_szPrefix));
  memset(m_szSufix, 0, sizeof(m_szSufix));
  m_csPCS = icSigUnknownData;
  m_csDevice = icSigUnknownData;

  m_nColorEntrySize = 32/*rootName*/ + (3/*PCS*/ + 1/*iAny*/ + nDeviceCoords)*sizeof(icFloatNumber);

  m_NamedColor = (SIccNamedColorEntry*)calloc(m_nSize, m_nColorEntrySize);
  if (!m_NamedColor)
    m_nSize = 0;

  m_NamedLab = NULL;
}


/**
 ****************************************************************************
 * Name: CIccTagNamedColor2::CIccTagNamedColor2
 * 
 * Purpose: Copy Constructor
 *
 * Args:
 *  ITNC = The CIccTagNamedColor2 object to be copied
 *****************************************************************************
 */
CIccTagNamedColor2::CIccTagNamedColor2(const CIccTagNamedColor2 &ITNC)
{
  m_nColorEntrySize = ITNC.m_nColorEntrySize;
  m_nVendorFlags = ITNC.m_nVendorFlags;
  m_nDeviceCoords = ITNC.m_nDeviceCoords;
  m_nSize = ITNC.m_nSize;

  m_csPCS = ITNC.m_csPCS;
  m_csDevice = ITNC.m_csDevice;

  memcpy(m_szPrefix, ITNC.m_szPrefix, sizeof(m_szPrefix));
  memcpy(m_szSufix, ITNC.m_szSufix, sizeof(m_szSufix));

  m_NamedColor = (SIccNamedColorEntry*)calloc(m_nSize, m_nColorEntrySize);
  if (m_NamedColor)
    memcpy(m_NamedColor, ITNC.m_NamedColor, (size_t)m_nColorEntrySize*m_nSize);
  else
    m_nSize = 0;

  m_NamedLab = NULL;
}


/**
 ****************************************************************************
 * Name: CIccTagNamedColor2::operator=
 * 
 * Purpose: Copy Operator
 *
 * Args:
 *  NamedColor2Tag = The CIccTagNamedColor2 object to be copied
 *****************************************************************************
 */
CIccTagNamedColor2 &CIccTagNamedColor2::operator=(const CIccTagNamedColor2 &NamedColor2Tag)
{
  if (&NamedColor2Tag == this)
    return *this;

  m_nColorEntrySize = NamedColor2Tag.m_nColorEntrySize;
  m_nVendorFlags = NamedColor2Tag.m_nVendorFlags;
  m_nDeviceCoords = NamedColor2Tag.m_nDeviceCoords;
  m_nSize = NamedColor2Tag.m_nSize;

  m_csPCS = NamedColor2Tag.m_csPCS;
  m_csDevice = NamedColor2Tag.m_csDevice;

  memcpy(m_szPrefix, NamedColor2Tag.m_szPrefix, sizeof(m_szPrefix));
  memcpy(m_szSufix, NamedColor2Tag.m_szSufix, sizeof(m_szSufix));

  free(m_NamedColor);
  m_NamedColor = (SIccNamedColorEntry*)calloc(m_nSize, m_nColorEntrySize);
  if (m_NamedColor)
    memcpy(m_NamedColor, NamedColor2Tag.m_NamedColor, (size_t)m_nColorEntrySize*m_nSize);
  else
    m_nSize = 0;

  m_NamedLab = NULL;

  return *this;
}


/**
 ****************************************************************************
 * Name: CIccTagNamedColor2::~CIccTagNamedColor2
 * 
 * Purpose: Destructor
 * 
 *****************************************************************************
 */
CIccTagNamedColor2::~CIccTagNamedColor2()
{
  free(m_NamedColor);
  delete [] m_NamedLab;
}

/**
 ****************************************************************************
 * Name: CIccTagNamedColor2::SetSize
 * 
 * Purpose: Sets the size of the named color array.
 * 
 * Args: 
 *  nSize - number of named color entries,
 *  nDeviceCoords - number of device channels
 *****************************************************************************
 */
bool CIccTagNamedColor2::SetSize(icUInt32Number nSize, icInt32Number nDeviceCoords/*=-1*/)
{
  if (nSize <1)
    nSize = 1;
  if (nDeviceCoords<0)
    nDeviceCoords = m_nDeviceCoords;

  icInt32Number nNewCoords=nDeviceCoords;

  if (nDeviceCoords>0)
    nDeviceCoords--;

  size_t nColorEntrySize = 32/*rootName*/ + (3/*PCS*/ + 1/*iAny*/ + (size_t)nDeviceCoords)*sizeof(icFloatNumber);

  SIccNamedColorEntry* pNamedColor = (SIccNamedColorEntry*)calloc(nSize, nColorEntrySize);

  if (!pNamedColor)
    return false;

  icUInt32Number i, nCopy = __min(nSize, m_nSize);
  icUInt32Number j, nCoords = __min(nNewCoords, (icInt32Number)m_nDeviceCoords);

  for (i=0; i<nCopy; i++) {
    SIccNamedColorEntry *pFrom = (SIccNamedColorEntry*)((icChar*)m_NamedColor + i*m_nColorEntrySize);
    SIccNamedColorEntry *pTo = (SIccNamedColorEntry*)((icChar*)pNamedColor + i*nColorEntrySize);

    strcpy(pTo->rootName, pFrom->rootName);
    for (j=0; j<3; j++)
      pTo->pcsCoords[j] = pFrom->pcsCoords[j];

    for (j=0; j<nCoords; j++) {
      pTo->deviceCoords[j] = pFrom->deviceCoords[j];
    }
  }
  free(m_NamedColor);

  m_nColorEntrySize = (icUInt32Number)nColorEntrySize;

  m_NamedColor = pNamedColor;
  m_nSize = nSize;
  m_nDeviceCoords = nNewCoords;

  ResetPCSCache();

  return true;
}


/**
****************************************************************************
* Name: CIccTagNamedColor2::SetPrefix
* 
* Purpose: Set contents of suffix member field
* 
* Args:
*  szPrefix - string to set prefix to
*****************************************************************************
*/
void CIccTagNamedColor2::SetPrefix(const icChar *szPrefix)
{
  // Copy at most sizeof-1 bytes so the explicit terminator below always has
  // room. Passing the full destination size as the bound makes GCC's
  // -Wstringop-truncation flag the call (it cannot see the following NUL
  // store); capping at sizeof-1 is value-preserving because that last byte was
  // already being overwritten with '\0'.
  strncpy(m_szPrefix, szPrefix, sizeof(m_szPrefix)-1);
  m_szPrefix[sizeof(m_szPrefix)-1]='\0';
}


/**
****************************************************************************
* Name: CIccTagNamedColor2::SetSufix
* 
* Purpose: Set contents of suffix member field
* 
* Args:
*  szPrefix - string to set prefix to
*****************************************************************************
*/
void CIccTagNamedColor2::SetSufix(const icChar *szSufix)
{
  // See SetPrefix: cap the strncpy bound at sizeof-1 so the explicit NUL store
  // has room and -Wstringop-truncation is satisfied; value-preserving.
  strncpy(m_szSufix, szSufix, sizeof(m_szSufix)-1);
  m_szSufix[sizeof(m_szSufix)-1]='\0';
}


/**
 ****************************************************************************
 * Name: CIccTagNamedColor2::Read
 * 
 * Purpose: Read in the tag contents into a data block
 * 
 * Args:
 *  size - # of bytes in tag,
 *  pIO - IO object to read tag from
 * 
 * Return: 
 *  true = successful, false = failure
 *****************************************************************************
 */
bool CIccTagNamedColor2::Read(icUInt32Number size, CIccIO *pIO)
{
  icTagTypeSignature sig;
  icUInt32Number nNum, nCoords;

  icUInt32Number nTagHdrSize = sizeof(icTagTypeSignature) + 
                               sizeof(icUInt32Number) + //m_nReserved=0
                               sizeof(icUInt32Number) + //VendorFlags
                               sizeof(icUInt32Number) + //Num Colors
                               sizeof(icUInt32Number) + //Num Device Coords
                               sizeof(m_szPrefix) + 
                               sizeof(m_szSufix); 
  if (nTagHdrSize > size)
    return false;

  if (!pIO) {
    return false;
  }

  if (!pIO->Read32(&sig) ||
      !pIO->Read32(&m_nReserved) ||
      !pIO->Read32(&m_nVendorFlags) ||
      !pIO->Read32(&nNum) ||
      !pIO->Read32(&nCoords) ||
      pIO->Read8(m_szPrefix, sizeof(m_szPrefix))!=sizeof(m_szPrefix) ||
      pIO->Read8(m_szSufix, sizeof(m_szSufix))!=sizeof(m_szSufix)) {
    return false;
  }
  
  // make sure the suffix and prefix are NULL terminated!
  m_szPrefix[sizeof(m_szPrefix)-1] = 0;
  m_szSufix[sizeof(m_szSufix)-1] = 0;

  // Hard upper bounds on profile-controlled counts to defend
  // Describe()/Find()/Apply() loops against malformed tags
  // (CWE-400/CWE-834). Real profiles have a few thousand named
  // colors at most and well under 16 device channels.
  if (nNum > kMaxReadEntries || nCoords > kMaxReadDeviceCoords)
    return false;

  size -= nTagHdrSize;

  size_t nCount = size / (32+(3+(size_t)nCoords)*sizeof(icUInt16Number));

  if (nCount < (size_t)nNum)
    return false;

  if (!SetSize(nNum, nCoords))
    return false;

  icUInt32Number i;
  SIccNamedColorEntry *pNamedColor=m_NamedColor;

  for (i=0; i<nNum; i++) {
    if (pIO->Read8(&pNamedColor->rootName, sizeof(pNamedColor->rootName))!=sizeof(pNamedColor->rootName) ||
        pIO->ReadUInt16Float(&pNamedColor->pcsCoords, 3)!=3)
      return false;
    pNamedColor->rootName[sizeof(pNamedColor->rootName)-1] = 0;  // make sure it is NULL terminated
    if (nCoords) {
      if (pIO->ReadUInt16Float(&pNamedColor->deviceCoords, nCoords)!= nCoords)
        return false;
    }
    pNamedColor = (SIccNamedColorEntry*)((icChar*)pNamedColor + m_nColorEntrySize);
  }

  return true;
}


/**
 ****************************************************************************
 * Name: CIccTagNamedColor2::Write
 * 
 * Purpose: Write the tag to a file
 * 
 * Args: 
 *  pIO - The IO object to write tag to.
 * 
 * Return: 
 *  true = succesful, false = failure
 *****************************************************************************
 */
bool CIccTagNamedColor2::Write(CIccIO *pIO)
{
  icTagTypeSignature sig = GetType();

  if (!pIO)
   return false;

  // Read() refuses more than 65536 colours or 256 device coordinates, as do
  // the XML and JSON readers and writers.  Writing either wrote a profile none
  // of them can read back (#3197).
  const icUInt32Number kMaxNamedColorEntries = 65536;
  const icUInt32Number kMaxNamedColorDeviceCoords = 256;
  if (m_nSize > kMaxNamedColorEntries || m_nDeviceCoords > kMaxNamedColorDeviceCoords)
    return false;

  if (!pIO->Write32(&sig))
   return false;

  if (!pIO->Write32(&m_nReserved))
    return false;

  if (!pIO->Write32(&m_nVendorFlags))
    return false;

  if (!pIO->Write32(&m_nSize))
    return false;

  if (!pIO->Write32(&m_nDeviceCoords))
    return false;

  if (!pIO->Write8(m_szPrefix, sizeof(m_szPrefix)))
    return false;

  if (!pIO->Write8(m_szSufix, sizeof(m_szSufix)))
    return false;

  icUInt32Number i;
  SIccNamedColorEntry *pNamedColor=m_NamedColor;

  for (i=0; i<m_nSize; i++) {
    if (pIO->Write8(&pNamedColor->rootName, sizeof(pNamedColor->rootName))!=sizeof(pNamedColor->rootName) ||
        pIO->WriteUInt16Float(&pNamedColor->pcsCoords, 3)!=3)
      return false;
    if (m_nDeviceCoords) {
      if (pIO->WriteUInt16Float(&pNamedColor->deviceCoords, m_nDeviceCoords) != m_nDeviceCoords)
        return false;
    }
    pNamedColor = (SIccNamedColorEntry*)((icChar*)pNamedColor + m_nColorEntrySize);
  }

  return true;
}


/**
 ****************************************************************************
 * Name: CIccTagNamedColor2::Describe
 * 
 * Purpose: Dump data associated with the tag to a string
 * 
 * Args: 
 *  sDescription - string to concatenate tag dump to
 *****************************************************************************
 */
void CIccTagNamedColor2::Describe(std::string &sDescription, int /* nVerboseness */)
{
  const size_t bufSize = 128;
  const size_t nameSize = 40;
  icChar buf[bufSize], szColorVal[nameSize], szColor[nameSize];

  icUInt32Number i, j;
  SIccNamedColorEntry *pNamedColor=m_NamedColor;

  sDescription.reserve(sDescription.size() + m_nSize*79);

  snprintf(buf, bufSize, "BEGIN_NAMED_COLORS flags=%08x %u %u\n", (unsigned int)m_nVendorFlags, (unsigned int)m_nSize, (unsigned int)m_nDeviceCoords);
  sDescription += buf;

  snprintf(buf, bufSize, "Prefix=\"%s\"\n", m_szPrefix);
  sDescription += buf;

  snprintf(buf, bufSize, "Sufix= \"%s\"\n", m_szSufix);
  sDescription += buf;

  // CWE-400/CWE-834: Read() caps m_nSize at kMaxNamedColorEntries and allocates
  // the entry array to match; assert that bound locally so the describe walk has
  // an explicit upper limit.
  const icUInt32Number kMaxNamedColorEntries = 65536;
  if (m_nSize > kMaxNamedColorEntries)
    return;

  // CWE-400/CWE-834: each entry's device-coordinate count is the second profile-
  // controlled dimension. Read() caps it at kMaxNamedColorDeviceCoords and sizes
  // every entry to match; assert that bound here so the inner per-entry coordinate
  // walk below can't run unbounded on a corrupted m_nDeviceCoords.
  const icUInt32Number kMaxNamedColorDeviceCoords = 256;
  if (m_nDeviceCoords > kMaxNamedColorDeviceCoords)
    return;

  for (i=0; i<m_nSize; i++) {
    snprintf(buf, bufSize, "Color[%u]: %s :", (unsigned int)i, pNamedColor->rootName);
    sDescription += buf;
    
    icFloatNumber pcsCoord[3] ={0};
    for (j=0; j<3; j++)
      pcsCoord[j] = pNamedColor->pcsCoords[j];

    if (m_csPCS==icSigLabData) {
      for (j=0; j<3; j++)
        pcsCoord[j] = (icFloatNumber)(pcsCoord[j] * 65535.0 / 65280.0);
    }

    for (j=0; j<3; j++) {
      icColorIndexName(szColor, nameSize, m_csPCS, j, 3, "P");
      icColorValue(szColorVal, nameSize, pcsCoord[j], m_csPCS, j);
      snprintf(buf, bufSize, " %s=%s", szColor, szColorVal);
      sDescription += buf;
    }
    if (m_nDeviceCoords) {
      sDescription += " :";
      for (j=0; j<m_nDeviceCoords; j++) {
        icColorIndexName(szColor, nameSize, m_csDevice, j, m_nDeviceCoords, "D");
        icColorValue(szColorVal, nameSize, pNamedColor->deviceCoords[j], m_csDevice, j);
        snprintf(buf, bufSize, " %s=%s", szColor, szColorVal);
        sDescription += buf;
      }
    }
    sDescription += "\n";

    pNamedColor = (SIccNamedColorEntry*)((icChar*)pNamedColor + m_nColorEntrySize);
  }
}

/**
 ****************************************************************************
 * Name: CIccTagNamedColor2::SetColorSpaces
 * 
 * Purpose: Set the device and PCS color space of the tag
 * 
 * Args: 
 *  csPCS = PCS color space signature,
 *  csDevice = Device color space signature
 * 
 *****************************************************************************
 */
void CIccTagNamedColor2::SetColorSpaces(icColorSpaceSignature csPCS, icColorSpaceSignature csDevice)
{
   m_csPCS = csPCS;
   m_csDevice = csDevice;
}

/**
 ****************************************************************************
 * Name: CIccTagNamedColor2::FindRootColor
 * 
 * Purpose: Find the root color name
 * 
 * Args: 
 *  szRootColor = string containing the root color name to be found
 * 
 * Return: Index of the named color array where the root color name was found,
 *  if the color was not found -1 is returned
 *****************************************************************************
 */
icInt32Number CIccTagNamedColor2::FindRootColor(const icChar *szRootColor) const
{
  // CWE-400/CWE-834: Read() caps m_nSize at kMaxNamedColorEntries and allocates
  // the entry array to match; assert that bound locally so the search has an
  // explicit upper limit.
  const icUInt32Number kMaxNamedColorEntries = 65536;
  if (m_nSize > kMaxNamedColorEntries)
    return -1;

  for (icUInt32Number i=0; i<m_nSize; i++) {
    if (stricmp(GetEntry(i)->rootName,szRootColor) == 0)
      return i;
  }

  return -1;
}

/**
 ****************************************************************************
 * Name: CIccTagNamedColor2::ResetPCSCache
 * 
 * Purpose: This function is called if entry values change between calls
 *  to FindPCSColor()
 * 
 *****************************************************************************
 */
void CIccTagNamedColor2::ResetPCSCache()
{
  delete [] m_NamedLab;
  m_NamedLab = NULL;
}

/**
****************************************************************************
* Name: CIccTagNamedColor2::InitFindPCSColor
* 
* Purpose: Initialization needed for using FindPCSColor
* 
* Return: 
*  true if successfull, false if failure
*****************************************************************************
*/
bool CIccTagNamedColor2::InitFindCachedPCSColor()
{
  icFloatNumber *pXYZ, *pLab;

  // CWE-400/CWE-834: Read() caps m_nSize at kMaxNamedColorEntries and allocates
  // the entry array to match; assert that bound locally so the cache allocation
  // and the conversion walks below have an explicit upper limit.
  const icUInt32Number kMaxNamedColorEntries = 65536;
  if (m_nSize > kMaxNamedColorEntries)
    return false;

  if (!m_NamedLab) {
    m_NamedLab = new (std::nothrow) SIccNamedLabEntry[m_nSize];
    if (!m_NamedLab)
      return false;

    if (m_csPCS != icSigLabData) {
      for (icUInt32Number i=0; i<m_nSize; i++) {
        pLab = m_NamedLab[i].lab;
        pXYZ = GetEntry(i)->pcsCoords;
        icXyzFromPcs(pXYZ);
        icXYZtoLab(pLab, pXYZ);
      }
    }
    else {
      for (icUInt32Number i=0; i<m_nSize; i++) {
        pLab = m_NamedLab[i].lab;
        Lab2ToLab4(pLab, GetEntry(i)->pcsCoords);
        icLabFromPcs(pLab);
      }
    }
  }

  return true;
}

/**
 ****************************************************************************
 * Name: CIccTagNamedColor2::FindPCSColor
 * 
 * Purpose: Find the PCS color within the specified deltaE
 * 
 * Args: 
 *  pPCS = PCS co-ordinates,
 *  dMinDE = the minimum deltaE (tolerance)
 * 
 * Return: Index of the named color array where the PCS color was found,
 *  if the color was not found within the tolerance -1 is returned
 *****************************************************************************
 */
icInt32Number CIccTagNamedColor2::FindCachedPCSColor(icFloatNumber *pPCS, icFloatNumber dMinDE/*=1000.0*/) const
{
  icFloatNumber dCalcDE, dLeastDE=0.0;
  icFloatNumber pLabIn[3];
  icFloatNumber *pXYZ, *pLab;
  icInt32Number leastDEindex = -1;
  if (m_csPCS != icSigLabData) {
    pXYZ = pPCS;
    icXyzFromPcs(pXYZ);
    icXYZtoLab(pLabIn,pXYZ);
  }
  else {
    Lab2ToLab4(pLabIn, pPCS);
    icLabFromPcs(pLabIn);
  }

  if (!m_NamedLab)
    return -1;

  for (icUInt32Number i=0; i<m_nSize; i++) {
    pLab = m_NamedLab[i].lab;

    dCalcDE = icDeltaE(pLabIn, pLab);

    if (i==0) {
      dLeastDE = dCalcDE;
      leastDEindex = i;
    }

    if (dCalcDE<dMinDE) {
      if (dCalcDE<dLeastDE) {
        dLeastDE = dCalcDE;
        leastDEindex = i;
      }      
    }
  }

  return leastDEindex;
}

/**
****************************************************************************
* Name: CIccTagNamedColor2::FindPCSColor
* 
* Purpose: Find the PCS color within the specified deltaE
* 
* Args: 
*  pPCS = PCS co-ordinates,
*  dMinDE = the minimum deltaE (tolerance)
* 
* Return: Index of the named color array where the PCS color was found,
*  if the color was not found within the tolerance -1 is returned
*****************************************************************************
*/
icInt32Number CIccTagNamedColor2::FindPCSColor(icFloatNumber *pPCS, icFloatNumber dMinDE/*=1000.0*/)
{
  if (!m_NamedLab)
    InitFindCachedPCSColor();

  return FindCachedPCSColor(pPCS, dMinDE);
}

/**
 ****************************************************************************
 * Name: CIccTagNamedColor2::FindColor
 * 
 * Purpose: Find the color with given name
 * 
 * Args: 
 *  szColor = the color name
 * 
 * Return: Index of the named color array where the color name was found,
 *  if the color was not found -1 is returned
 *****************************************************************************
 */
icInt32Number CIccTagNamedColor2::FindColor(const icChar *szColor) const
{
  std::string sColorName;
  icInt32Number i, j;

  j = (icInt32Number)strlen(m_szPrefix);
  if (j != 0) {  
    if (strncmp(szColor, m_szPrefix, j))
      return -1;
  }

  j = (icInt32Number)strlen(m_szSufix);
  i = (icInt32Number)strlen(szColor);
  if (j != 0) {
    // CWE-125 (#2534): the suffix compare starts j bytes from the end of
    // szColor, so a name shorter than the suffix makes szColor+(i-j) point
    // before the buffer and strncmp reads out of bounds.  A name that short
    // cannot equal prefix+rootName+suffix -- that is at least j bytes long --
    // so the answer is "not found" without inspecting any memory.
    if (i < j)
      return -1;
    if (strncmp(szColor+(i-j), m_szSufix, j))
      return -1;    
  }


  // CWE-400/CWE-834: Read() caps m_nSize at kMaxNamedColorEntries and allocates
  // the entry array to match; assert that bound locally so the search has an
  // explicit upper limit.
  const icUInt32Number kMaxNamedColorEntries = 65536;
  if (m_nSize > kMaxNamedColorEntries)
    return -1;

  for ( i=0; i<(icInt32Number)m_nSize; i++) {
    sColorName = m_szPrefix;
    sColorName += GetEntry(i)->rootName;
    sColorName += m_szSufix;

    if (strcmp(sColorName.c_str(),szColor) == 0)
      return i;
  }

  return -1;
}

/**
 ****************************************************************************
 * Name: CIccTagNamedColor2::FindDeviceColor
 * 
 * Purpose: Find the device color
 * 
 * Args: 
 *  pDevColor = device color co-ordinates
 * 
 * Return: Index of the named color array where the closest device color
 *  was found, if device representation is absent -1 is returned.
 *****************************************************************************
 */
icInt32Number CIccTagNamedColor2::FindDeviceColor(icFloatNumber *pDevColor) const
{
  if (!m_nDeviceCoords)
    return -1;
  
  icFloatNumber dCalcDiff=0.0, dLeastDiff=0.0;
  icFloatNumber *pDevOut;
  icInt32Number leastDiffindex = -1;


  // CWE-400/CWE-834: Read() caps m_nSize at kMaxNamedColorEntries and allocates
  // the entry array to match; assert that bound locally so the search has an
  // explicit upper limit.
  const icUInt32Number kMaxNamedColorEntries = 65536;
  if (m_nSize > kMaxNamedColorEntries)
    return -1;

  // CWE-400/CWE-834: m_nDeviceCoords is the per-entry device channel count, which
  // Read() caps at kMaxNamedColorDeviceCoords while sizing each entry's deviceCoords
  // array; assert that bound on the field so the inner device-coord walk below has
  // an explicit upper limit. Value-preserving: a valid count is far below the cap.
  const icUInt32Number kMaxNamedColorDeviceCoords = 256;
  if (m_nDeviceCoords > kMaxNamedColorDeviceCoords)
    return -1;

  for (icUInt32Number i=0; i<m_nSize; i++) {
    pDevOut = GetEntry(i)->deviceCoords;

    for (icUInt32Number j=0; j<m_nDeviceCoords; j++) {
      dCalcDiff += (pDevColor[j]-pDevOut[j])*(pDevColor[j]-pDevOut[j]);
    }
    dCalcDiff = (icFloatNumber)sqrt(dCalcDiff);

    if (i==0) {
      dLeastDiff = dCalcDiff;
      leastDiffindex = i;
    }

    if (dCalcDiff<dLeastDiff) {
      dLeastDiff = dCalcDiff;
      leastDiffindex = i;
    }      

    dCalcDiff = 0.0;
  }

  return leastDiffindex;
}

/**
 ****************************************************************************
 * Name: CIccTagNamedColor2::GetColorName
 * 
 * Purpose: Extracts the color name from the named color array
 * 
 * Args: 
 *  sColorName = string where color name will be stored,
 *  index = array index of the color name
 * 
 * Return: 
 *  true = if the index is within range,
 *  false = index out of range
 *****************************************************************************
 */
bool CIccTagNamedColor2::GetColorName(std::string &sColorName, icInt32Number index) const
{
  if (index > (icInt32Number)m_nSize-1)
    return false;

  sColorName += m_szPrefix;
  SIccNamedColorEntry * pNamedColor = (SIccNamedColorEntry*)((icChar*)m_NamedColor + m_nColorEntrySize * index);
  sColorName += pNamedColor->rootName;
  sColorName += m_szSufix;

  return true;
}

/**
 ****************************************************************************
 * Name: CIccTagNamedColor2::UnitClip
 * 
 * Purpose: Clip number so that its between 0-1
 * 
 * Args: 
 *  v = number to be clipped
 * 
 * Return: Clipped number
 *  
 *****************************************************************************
 */
icFloatNumber CIccTagNamedColor2::UnitClip(icFloatNumber v) const
{
  if (v<0)
    v = 0;
  if (v>1.0)
    v = 1.0;

  return v;
}

/**
 ****************************************************************************
 * Name: CIccTagNamedColor2::NegClip
 * 
 * Purpose: Negative numbers are clipped to zero
 * 
 * Args: 
 *  v = number to be clipped
 * 
 * Return: Clipped number
 *  
 *****************************************************************************
 */
icFloatNumber CIccTagNamedColor2::NegClip(icFloatNumber v) const
{
  if (v<0)
    v=0;
  
  return v;
}


/**
 ****************************************************************************
 * Name: CIccTagNamedColor2::Lab2ToLab4
 * 
 * Purpose: Convert version 2 Lab to version 4 Lab
 * 
 * Args: 
 *  Dst = array to store version 4 Lab coordinates,
 *  Src = array containing version 2 Lab coordinates
 * 
 *****************************************************************************
 */
void CIccTagNamedColor2::Lab2ToLab4(icFloatNumber *Dst, const icFloatNumber *Src) const
{
  Dst[0] = UnitClip((icFloatNumber)(Src[0] * 65535.0 / 65280.0));
  Dst[1] = UnitClip((icFloatNumber)(Src[1] * 65535.0 / 65280.0));
  Dst[2] = UnitClip((icFloatNumber)(Src[2] * 65535.0 / 65280.0));
}

/**
 ****************************************************************************
 * Name: CIccTagNamedColor2::Lab4ToLab2
 * 
 * Purpose: Convert version 4 Lab to version 2 Lab
 * 
 * Args: 
 *  Dst = array to store version 2 Lab coordinates,
 *  Src = array containing version 4 Lab coordinates
 * 
 *****************************************************************************
 */
void CIccTagNamedColor2::Lab4ToLab2(icFloatNumber *Dst, const icFloatNumber *Src) const
{
  Dst[0] = (icFloatNumber)(Src[0] * 65280.0 / 65535.0);
  Dst[1] = (icFloatNumber)(Src[1] * 65280.0 / 65535.0);
  Dst[2] = (icFloatNumber)(Src[2] * 65280.0 / 65535.0);
}


// Whether a name field of at most nMax bytes holds only graphic 7-bit ASCII:
// SPACE through '~' up to its NUL.
static bool icIsGraphicAsciiName(const icChar *szName, size_t nMax)
{
  for (size_t i = 0; i < nMax && szName[i]; i++) {
    icUInt8Number c = (icUInt8Number)szName[i];
    if (c < 0x20 || c > 0x7E)
      return false;
  }
  return true;
}


/**
******************************************************************************
* Name: CIccTagNamedColor2::Validate
* 
* Purpose: Check tag data validity.
* 
* Args: 
*  sig = signature of tag being validated,
*  sReport = String to add report information to
* 
* Return: 
*  icValidateStatusOK if valid, or other error status.
******************************************************************************
*/
icValidateStatus CIccTagNamedColor2::Validate(std::string sigPath, std::string &sReport, const CIccProfile* pProfile/*=NULL*/) const
{
  icValidateStatus rv = CIccTag::Validate(sigPath, sReport, pProfile);

  CIccInfo Info;
  std::string sSigPathName = Info.GetSigPathName(sigPath);

  if (!m_nSize) {
    sReport += icMsgValidateWarning;
    sReport += sSigPathName;
    sReport += " - Empty tag!\n";
    rv = icMaxStatus(rv, icValidateWarning);
  }

  if (m_nDeviceCoords) {
    if (pProfile) {
      icUInt32Number nCoords = icGetSpaceSamples(pProfile->m_Header.colorSpace);
      if (m_nDeviceCoords != nCoords) {
        sReport += icMsgValidateNonCompliant;
        sReport += sSigPathName;
        sReport += " - Incorrect number of device co-ordinates.\n";
        rv = icMaxStatus(rv, icValidateNonCompliant);
      }
    }
    else {
      sReport += icMsgValidateWarning;
      sReport += sSigPathName;
      sReport += " - Tag validation incomplete: Pointer to profile unavailable.\n";
      rv = icMaxStatus(rv, icValidateWarning);
    }
  }

  // ICC.1:2022 10.17 encodes the prefix, suffix and each root name as 7-bit
  // ASCII, and 3.1.2 defines an ASCII text string as graphic characters of
  // ISO/IEC 646.  A control byte such as ESC, or a byte with bit 7 set, is
  // neither (#3112).
  if (!icIsGraphicAsciiName(m_szPrefix, sizeof(m_szPrefix)) ||
      !icIsGraphicAsciiName(m_szSufix, sizeof(m_szSufix))) {
    sReport += icMsgValidateWarning;
    sReport += sSigPathName;
    sReport += " - Prefix or suffix holds a byte that is not a graphic 7-bit ASCII character.\n";
    rv = icMaxStatus(rv, icValidateWarning);
  }
  for (icUInt32Number i = 0; m_NamedColor && i < m_nSize; i++) {
    const SIccNamedColorEntry *pEntry = GetEntry(i);
    if (!icIsGraphicAsciiName(pEntry->rootName, sizeof(pEntry->rootName))) {
      sReport += icMsgValidateWarning;
      sReport += sSigPathName;
      sReport += " - Colour name " + std::to_string(i) + " holds a byte that is not a graphic 7-bit ASCII character.\n";
      rv = icMaxStatus(rv, icValidateWarning);
      break;
    }
  }

  return rv;
}


/**
 ****************************************************************************
 * Name: CIccTagXYZ::CIccTagXYZ
 * 
 * Purpose: Constructor
 *
 * Args:
 *  nSize = number of XYZ entries
 * 
 *****************************************************************************
 */
CIccTagXYZ::CIccTagXYZ(int nSize/*=1*/)
{
  m_nSize = nSize < 1 ? 1 : nSize;
  m_XYZ = (icXYZNumber*)calloc(m_nSize, sizeof(icXYZNumber));
  if (!m_XYZ)
    m_nSize = 0;
}


/**
 ****************************************************************************
 * Name: CIccTagXYZ::CIccTagXYZ
 * 
 * Purpose: Copy Constructor
 *
 * Args:
 *  ITXYZ = The CIccTagXYZ object to be copied
 *****************************************************************************
 */
CIccTagXYZ::CIccTagXYZ(const CIccTagXYZ &ITXYZ)
{
  m_nSize = ITXYZ.m_nSize;

  m_XYZ = (icXYZNumber*)calloc(m_nSize, sizeof(icXYZNumber));
  if (m_XYZ)
    memcpy(m_XYZ, ITXYZ.m_XYZ, sizeof(icXYZNumber)*m_nSize);
  else
    m_nSize = 0;
}



/**
 ****************************************************************************
 * Name: CIccTagXYZ::operator=
 * 
 * Purpose: Copy Operator
 *
 * Args:
 *  XYZTag = The CIccTagXYZ object to be copied
 *****************************************************************************
 */
CIccTagXYZ &CIccTagXYZ::operator=(const CIccTagXYZ &XYZTag)
{
  if (&XYZTag == this)
    return *this;

  m_nSize = XYZTag.m_nSize;

  free(m_XYZ);
  m_XYZ = (icXYZNumber*)calloc(m_nSize, sizeof(icXYZNumber));
  if (m_XYZ)
    memcpy(m_XYZ, XYZTag.m_XYZ, sizeof(icXYZNumber)*m_nSize);
  else
    m_nSize = 0;

  return *this;
}


/**
 ****************************************************************************
 * Name: CIccTagXYZ::~CIccTagXYZ
 * 
 * Purpose: Destructor
 * 
 *****************************************************************************
 */
CIccTagXYZ::~CIccTagXYZ()
{
  free(m_XYZ);
}


/**
 ****************************************************************************
 * Name: CIccTagXYZ::Read
 * 
 * Purpose: Read in the tag contents into a data block
 * 
 * Args:
 *  size - # of bytes in tag,
 *  pIO - IO object to read tag from
 * 
 * Return: 
 *  true = successful, false = failure
 *****************************************************************************
 */
bool CIccTagXYZ::Read(icUInt32Number size, CIccIO *pIO)
{
  icTagTypeSignature sig;

  if (sizeof(icTagTypeSignature) + 
      sizeof(icUInt32Number) + 
      sizeof(icXYZNumber) > size)
    return false;

  if (!pIO) {
    return false;
  }

  if (!pIO->Read32(&sig))
    return false;

  if (!pIO->Read32(&m_nReserved))
    return false;

  icUInt32Number nNum=((size-2*sizeof(icUInt32Number)) / sizeof(icXYZNumber));
  icUInt32Number nNum32 = nNum*sizeof(icXYZNumber)/sizeof(icUInt32Number);

  if (!SetSize(nNum))
    return false;

  if (pIO->Read32(m_XYZ, nNum32) != nNum32 )
    return false;

  return true;
}


/**
 ****************************************************************************
 * Name: CIccTagXYZ::Write
 * 
 * Purpose: Write the tag to a file
 * 
 * Args: 
 *  pIO - The IO object to write tag to.
 * 
 * Return: 
 *  true = succesful, false = failure
 *****************************************************************************
 */
bool CIccTagXYZ::Write(CIccIO *pIO)
{
  icTagTypeSignature sig = GetType();

  if (!pIO)
   return false;

  if (!pIO->Write32(&sig))
   return false;

  if (!pIO->Write32(&m_nReserved))
    return false;

  icUInt32Number nNum32 = m_nSize * sizeof(icXYZNumber)/sizeof(icUInt32Number);

  if (
    pIO->Write32(m_XYZ, nNum32) != nNum32)
    return false;

  return true;
}


/**
 ****************************************************************************
 * Name: CIccTagXYZ::Describe
 * 
 * Purpose: Dump data associated with the tag to a string
 * 
 * Args: 
 *  sDescription - string to concatenate tag dump to
 *****************************************************************************
 */
void CIccTagXYZ::Describe(std::string &sDescription, int /* nVerboseness */)
{
  const size_t bufSize = 128;
  icChar buf[bufSize];

  if (m_nSize == 1 ) {
    snprintf(buf, bufSize, "X=%.4lf, Y=%.4lf, Z=%.4lf\n", icFtoD(m_XYZ[0].X), icFtoD(m_XYZ[0].Y), icFtoD(m_XYZ[0].Z));
    sDescription += buf;
  }
  else {
    icUInt32Number i;
    // CWE-400/CWE-834: m_nSize is bounded by the tag byte size in Read() and the
    // m_XYZ array is allocated to match; assert an explicit upper limit so a
    // corrupted count can't drive an unbounded describe walk.
    const icUInt32Number nMaxXYZValues = 65536;
    if (m_nSize > nMaxXYZValues)
      return;
    sDescription.reserve(sDescription.size() + m_nSize*79);

    for (i=0; i<m_nSize; i++) {
      snprintf(buf, bufSize, "value[%u]: X=%.4lf, Y=%.4lf, Z=%.4lf\n", (unsigned int) i, icFtoD(m_XYZ[i].X), icFtoD(m_XYZ[i].Y), icFtoD(m_XYZ[i].Z));
      sDescription += buf;
    }
  }
}

/**
 ****************************************************************************
 * Name: CIccTagXYZ::SetSize
 * 
 * Purpose: Sets the size of the XYZ array.
 * 
 * Args: 
 *  nSize - number of XYZ entries,
 *  bZeroNew - flag to zero newly formed values
 *****************************************************************************
 */
bool CIccTagXYZ::SetSize(icUInt32Number nSize, bool bZeroNew/*=true*/)
{
  if (nSize==m_nSize)
    return true;

  if (nSize > 65536) {
    free(m_XYZ);
    m_XYZ = NULL;   // prevent double free in destructor
    m_nSize = 0;
    return false;
  }

  m_XYZ = (icXYZNumber*)icRealloc(m_XYZ, nSize*sizeof(icXYZNumber));
  if (!m_XYZ) {
    m_nSize = 0;
    return false;
  }

  if (bZeroNew && m_nSize < nSize) {
    memset(&m_XYZ[m_nSize], 0, (nSize-m_nSize)*sizeof(icXYZNumber));
  }
  m_nSize = nSize;

  return true;
}


/**
******************************************************************************
* Name: CIccTagXYZ::Validate
* 
* Purpose: Check tag data validity.
* 
* Args: 
*  sig = signature of tag being validated,
*  sReport = String to add report information to
* 
* Return: 
*  icValidateStatusOK if valid, or other error status.
******************************************************************************
*/
icValidateStatus CIccTagXYZ::Validate(std::string sigPath, std::string &sReport, const CIccProfile* pProfile/*=NULL*/) const
{
  icValidateStatus rv = CIccTag::Validate(sigPath, sReport, pProfile);

  CIccInfo Info;
  std::string sSigPathName = Info.GetSigPathName(sigPath);

  // ICC.1:2010 9.2.34 requires the PCS illuminant for v4 displays.
  if (pProfile && pProfile->m_Header.deviceClass == icSigDisplayClass &&
      pProfile->m_Header.version >= icVersionNumberV4 &&
      pProfile->m_Header.version < icVersionNumberV5 &&
      icGetLastSigPathSig(sigPath) == icSigMediaWhitePointTag &&
      (m_nSize != 1 || !icIsIllumD50(m_XYZ[0]))) {
    sReport += icMsgValidateNonCompliant;
    sReport += sSigPathName;
    sReport += " Expected one D50 XYZ value for a v4 display profile.\n";
    rv = icMaxStatus(rv, icValidateNonCompliant);
  }

  if (!m_nSize) {
    sReport += icMsgValidateWarning;
    sReport += sSigPathName;
    sReport += " - Empty tag.\n";

    rv = icMaxStatus(rv, icValidateWarning);
    return rv;
  }

  // CWE-400/CWE-834: m_nSize is derived from the tag byte size in Read() and the
  // m_XYZ array is allocated to match; assert the same explicit ceiling Describe()
  // uses (see CIccTagXYZ::Describe) so a corrupted count can't drive an unbounded
  // validation walk over m_XYZ.
  const icUInt32Number nMaxXYZValues = 65536;
  if (m_nSize > nMaxXYZValues)
    return icMaxStatus(rv, icValidateCriticalError);

  for (int i=0; i<(int)m_nSize; i++) {
    rv = icMaxStatus(rv, Info.CheckData(sReport, m_XYZ[i], sSigPathName + ":XYZ"));
  }

  return rv;
}


/**
 ****************************************************************************
 * Name: CIccTagChromaticity::CIccTagChromaticity
 * 
 * Purpose: Constructor
 *
 * Args:
 *  nSize = number of xy entries
 * 
 *****************************************************************************
 */
CIccTagChromaticity::CIccTagChromaticity(int nSize/*=3*/)
{
  // The allocation has to be at least as long as the channel count advertises,
  // because that count is what every reader indexes by: Describe and Write walk
  // m_xy up to m_nChannels, the copy constructor memcpy's that many entries, and
  // Validate compares three of them. The count was clamped up to three while the
  // caller's raw nSize was still what got allocated, so CIccTagChromaticity(1)
  // was a three-channel tag over a one-entry array -- the same out-of-bounds
  // shape as #2094, reached through the public constructor rather than through a
  // parsed tag. Raising the *allocation* to the same floor fixes that and leaves
  // every nSize >= 3 allocating exactly what it did before, including the
  // out-of-range ones: the icUInt16Number assignment can only drop the count
  // below what was allocated, never lift it above.
  int nAlloc = (nSize < 3) ? 3 : nSize;

  m_nChannels = (icUInt16Number)nAlloc;
  if (m_nChannels < 3)
    m_nChannels = 3;

  // Not set anywhere else on this path: Read() overwrites it, but the XML and
  // JSON parsers only assign it when their colorant field is present, so without
  // this the tag's colorant encoding could be read indeterminate (CWE-457).
  m_nColorantType = 0;

  m_xy = (icChromaticityNumber*)calloc(nAlloc, sizeof(icChromaticityNumber));
  if (!m_xy)
    m_nChannels = 0;   // keep the count inside the allocation if it failed
}


/**
 ****************************************************************************
 * Name: CIccTagChromaticity::CIccTagChromaticity
 * 
 * Purpose: Copy Constructor
 *
 * Args:
 *  ITCh = The CIccTagChromaticity object to be copied
 *****************************************************************************
 */
CIccTagChromaticity::CIccTagChromaticity(const CIccTagChromaticity &ITCh)
{
  m_nChannels = ITCh.m_nChannels;

  // m_nColorantType was left out of the copy, so a copied tag carried an
  // indeterminate colorant encoding (CWE-457) -- the same oversight #2000 fixed
  // in CIccTagCicp's copy constructor, except that here operator= below dropped
  // it too. It is the value Validate switches on and the value Write emits, and
  // NewCopy() is this constructor, so every profile copy went through it.
  m_nColorantType = ITCh.m_nColorantType;

  m_xy = (icChromaticityNumber*)calloc(m_nChannels, sizeof(icChromaticityNumber));
  if (m_xy)
    memcpy(m_xy, ITCh.m_xy, sizeof(icChromaticityNumber)*m_nChannels);
  else
    m_nChannels = 0;   // keep the count honest if the allocation failed
}


/**
 ****************************************************************************
 * Name: CIccTagChromaticity::operator=
 * 
 * Purpose: Copy Operator
 *
 * Args:
 *  ChromTag = The CIccTagChromaticity object to be copied
 *****************************************************************************
 */
CIccTagChromaticity &CIccTagChromaticity::operator=(const CIccTagChromaticity &ChromTag)
{
  if (&ChromTag == this)
    return *this;

  m_nChannels = ChromTag.m_nChannels;
  m_nColorantType = ChromTag.m_nColorantType;   // see the copy constructor above

  free(m_xy);
  m_xy = (icChromaticityNumber*)calloc(m_nChannels, sizeof(icChromaticityNumber));
  if (m_xy)
    memcpy(m_xy, ChromTag.m_xy, sizeof(icChromaticityNumber)*m_nChannels);
  else
    m_nChannels = 0;   // keep the count honest if the allocation failed

  return *this;  
}


/**
 ****************************************************************************
 * Name: CIccTagChromaticity::~CIccTagChromaticity
 * 
 * Purpose: Destructor
 * 
 *****************************************************************************
 */
CIccTagChromaticity::~CIccTagChromaticity()
{
  free(m_xy);
}


/**
 ****************************************************************************
 * Name: CIccTagChromaticity::Read
 * 
 * Purpose: Read in the tag contents into a data block
 * 
 * Args:
 *  size - # of bytes in tag,
 *  pIO - IO object to read tag from
 * 
 * Return: 
 *  true = successful, false = failure
 *****************************************************************************
 */
bool CIccTagChromaticity::Read(icUInt32Number size, CIccIO *pIO)
{
  icTagTypeSignature sig;
  icUInt16Number nChannels;

  if (sizeof(icTagTypeSignature) + 
      sizeof(icUInt32Number) + 
      sizeof(icUInt32Number) +
      sizeof(icChromaticityNumber) > size)
    return false;

  if (!pIO) {
    return false;
  }

  if (!pIO->Read32(&sig))
    return false;

  if (!pIO->Read32(&m_nReserved))
    return false;

  if (!pIO->Read16(&nChannels) ||
      !pIO->Read16(&m_nColorantType))
    return false;

  icUInt32Number nNum = (size-3*sizeof(icUInt32Number)) / sizeof(icChromaticityNumber);

  if (nNum < nChannels)
    return false;

  // The element carries the channel count twice: declared in bytes 8-9, and
  // implied by the tag-table size nNum is derived from. The guard above is a
  // capacity check -- it establishes that the element is large enough to hold
  // what it declares -- and the declared count is what the tag then is, so
  // nNum has no further part to play. Sizing from nNum instead discarded the
  // count that had just been validated against: a tag declaring three channels
  // inside a 92-byte element became a ten-channel tag, and because Write()
  // emits m_nChannels the rewrite was persisted by anything that round-tripped
  // the profile rather than merely misreported in memory. With no colorant
  // encoding claimed, Validate() reports nothing at all, so it was silent from
  // end to end (#2106; the out-of-bounds read that surfaced this tag was #2094).
  //
  // CIccTagNamedColor2::Read faces the same two-source situation and resolves
  // it this way already -- a size-derived nCount used only as a capacity guard,
  // then SetSize() on the declared count and exactly that many entries read --
  // so this is the sibling's shape, not a new rule. The capacity guard above is
  // unchanged, so an element long enough for its declared count still parses;
  // trailing bytes are now ignored rather than adopted as channels. 12 + 8n is a
  // multiple of four for every n, so a conforming element never needs padding,
  // and the floor division already absorbed any run shorter than one eight-byte
  // pair, which is why padding cannot be mistaken for a channel either way.
  //
  // One shape does stop parsing, deliberately: an element declaring zero
  // channels. It used to take however many pairs its length implied -- the
  // fabrication this change exists to stop -- and a chromaticityType carrying no
  // chromaticity has nothing for the count to mean. Rejecting it here states
  // that, rather than leaving it to fall out of SetSize(0), where icRealloc()
  // treats a zero size as a free and returns NULL.
  //
  // The overflow check that stood here guarded a cast of nNum down to
  // icUInt16Number for SetSize(). nChannels was read as an icUInt16Number, so
  // there is no longer a narrowing conversion for it to protect.
  if (!nChannels)
    return false;

  icUInt32Number nChannels32 = (nChannels*sizeof(icChromaticityNumber)) / sizeof(icU16Fixed16Number);

  if (!SetSize(nChannels))
    return false;

  if (pIO->Read32(&m_xy[0], nChannels32) != nChannels32 )
    return false;

  return true;
}


/**
 ****************************************************************************
 * Name: CIccTagChromaticity::Write
 * 
 * Purpose: Write the tag to a file
 * 
 * Args: 
 *  pIO - The IO object to write tag to.
 * 
 * Return: 
 *  true = succesful, false = failure
 *****************************************************************************
 */
bool CIccTagChromaticity::Write(CIccIO *pIO)
{
  icTagTypeSignature sig = GetType();

  if (!pIO)
   return false;

  if (!pIO->Write32(&sig))
   return false;

  if (!pIO->Write32(&m_nReserved))
    return false;

  if (!pIO->Write16(&m_nChannels))
    return false;

  if (!pIO->Write16(&m_nColorantType))
    return false;

  icUInt32Number nNum32 = m_nChannels*sizeof(icChromaticityNumber)/sizeof(icU16Fixed16Number);

  if (pIO->Write32(&m_xy[0], nNum32) != nNum32)
    return false;

  return true;
}


/**
 ****************************************************************************
 * Name: CIccTagChromaticity::Describe
 * 
 * Purpose: Dump data associated with the tag to a string
 * 
 * Args: 
 *  sDescription - string to concatenate tag dump to
 *****************************************************************************
 */
void CIccTagChromaticity::Describe(std::string &sDescription, int /* nVerboseness */)
{
  const size_t bufSize = 128;
  icChar buf[bufSize];
  CIccInfo Fmt;

  icUInt32Number i;
  //sDescription.reserve(sDescription.size() + m_nChannels*79);
  snprintf(buf, bufSize, "Number of Channels : %u\n", m_nChannels);
  sDescription += buf;

  snprintf(buf, bufSize, "Colorant Encoding : %s\n", Fmt.GetColorantEncoding((icColorantEncoding)m_nColorantType));
  sDescription += buf;

  for (i=0; i<m_nChannels; i++) {
    snprintf(buf, bufSize, "value[%u]: x=%.3lf, y=%.3lf\n", (unsigned int) i, icUFtoD(m_xy[i].x), icUFtoD(m_xy[i].y));
    sDescription += buf;
  }

}

/**
 ****************************************************************************
 * Name: CIccTagChromaticity::SetSize
 * 
 * Purpose: Sets the size of the xy chromaticity array.
 * 
 * Args: 
 *  nSize - number of xy entries,
 *  bZeroNew - flag to zero newly formed values
 *****************************************************************************
 */
bool CIccTagChromaticity::SetSize(icUInt16Number nSize, bool bZeroNew/*=true*/)
{
  if (m_nChannels == nSize)
    return true;

  m_xy = (icChromaticityNumber*)icRealloc(m_xy, nSize*sizeof(icChromaticityNumber));
  if (!m_xy) {
    m_nChannels = 0;
    return false;
  }

  if (bZeroNew && nSize > m_nChannels) {
    memset(&m_xy[m_nChannels], 0, (nSize - m_nChannels)*sizeof(icChromaticityNumber));
  }

  m_nChannels = nSize;
  return true;
}


/**
******************************************************************************
* Name: CIccTagChromaticity::Validate
* 
* Purpose: Check tag data validity.
* 
* Args: 
*  sig = signature of tag being validated,
*  sReport = String to add report information to
* 
* Return: 
*  icValidateStatusOK if valid, or other error status.
******************************************************************************
*/
icValidateStatus CIccTagChromaticity::Validate(std::string sigPath, std::string &sReport, const CIccProfile* pProfile/*=NULL*/) const
{
  icValidateStatus rv = CIccTag::Validate(sigPath, sReport, pProfile);

  CIccInfo Info;
  std::string sSigPathName = Info.GetSigPathName(sigPath);

  if (m_nColorantType) {

    // Every case of the switch below compares three fixed xy pairs, so it may
    // only run once the tag is known to carry three of them. The channel count
    // was checked here already but the result was only reported, not acted on:
    // validation fell through into m_xy[1] and m_xy[2] on a tag whose array
    // holds fewer entries, which is a heap out-of-bounds read (#2094, CWE-125).
    // All three readers reach it -- Read() sizes the array from the tag's
    // declared *size*, requiring only that the declared channel count not exceed
    // it; the XML parser sizes it from the number of <Channel> elements; and the
    // JSON parser from the length of the "channels" array -- so a 20-byte
    // chromaticityTag, or one <Channel>, or one "channels" entry, is enough.
    // Reporting the count as a critical error and returning is what the check
    // was already asking for: a colorant encoding cannot be checked against a
    // tag that does not carry the three channels the encoding is defined over.
    // The one thing it gives up is that a short tag which *also* names an
    // unrecognised encoding now stops here instead of additionally reporting
    // "Invalid colorant type encoding" from the default case below. The verdict
    // is unchanged -- a critical error either way -- and keeping that second
    // line would mean wrapping each of the four `a || b || c` comparison chains
    // in a guard, where && binding tighter than || makes it easy to write one
    // that still reads m_xy. One exit is the safer shape for a memory fix.
    if (m_nChannels!=3) {
      sReport += icMsgValidateCriticalError;
      sReport += sSigPathName;
      sReport += " - Number of device channels must be three.\n";
      return icMaxStatus(rv, icValidateCriticalError);
    }

    // Belt and braces on the pointer as well as the count. Both constructors,
    // operator= and SetSize() now zero m_nChannels when their allocation fails,
    // so a three-channel tag with a null array should not arise -- but the count
    // and the pointer are separate members, and this function's own guard is all
    // that stands in front of the four comparisons below, so it checks what it
    // is about to dereference rather than inferring it.
    if (!m_xy) {
      sReport += icMsgValidateCriticalError;
      sReport += sSigPathName;
      sReport += " - Chromaticity data is missing.\n";
      return icMaxStatus(rv, icValidateCriticalError);
    }

    switch(m_nColorantType) {
      case icColorantITU:
        {
          if ( (m_xy[0].x != icDtoUF((icFloatNumber)0.640)) || (m_xy[0].y != icDtoUF((icFloatNumber)0.330)) ||
               (m_xy[1].x != icDtoUF((icFloatNumber)0.300)) || (m_xy[1].y != icDtoUF((icFloatNumber)0.600)) ||
               (m_xy[2].x != icDtoUF((icFloatNumber)0.150)) || (m_xy[2].y != icDtoUF((icFloatNumber)0.060)) ) {
                sReport += icMsgValidateNonCompliant;
                sReport += sSigPathName;
                sReport += " - Chromaticity data does not match specification.\n";
                rv = icMaxStatus(rv, icValidateNonCompliant);
              }
          break;
        }

      case icColorantSMPTE:
        {
          if ( (m_xy[0].x != icDtoUF((icFloatNumber)0.630)) || (m_xy[0].y != icDtoUF((icFloatNumber)0.340)) ||
               (m_xy[1].x != icDtoUF((icFloatNumber)0.310)) || (m_xy[1].y != icDtoUF((icFloatNumber)0.595)) ||
               (m_xy[2].x != icDtoUF((icFloatNumber)0.155)) || (m_xy[2].y != icDtoUF((icFloatNumber)0.070)) ) {
              sReport += icMsgValidateNonCompliant;
              sReport += sSigPathName;
              sReport += " - Chromaticity data does not match specification.\n";
              rv = icMaxStatus(rv, icValidateNonCompliant);
            }
            break;
        }

      case icColorantEBU:
        {
          if ( (m_xy[0].x != icDtoUF((icFloatNumber)0.64)) || (m_xy[0].y != icDtoUF((icFloatNumber)0.33)) ||
               (m_xy[1].x != icDtoUF((icFloatNumber)0.29)) || (m_xy[1].y != icDtoUF((icFloatNumber)0.60)) ||
               (m_xy[2].x != icDtoUF((icFloatNumber)0.15)) || (m_xy[2].y != icDtoUF((icFloatNumber)0.06)) ) {
              sReport += icMsgValidateNonCompliant;
              sReport += sSigPathName;
              sReport += " - Chromaticity data does not match specification.\n";
              rv = icMaxStatus(rv, icValidateNonCompliant);
            }
            break;
        }

      case icColorantP22:
        {
          if ( (m_xy[0].x != icDtoUF((icFloatNumber)0.625)) || (m_xy[0].y != icDtoUF((icFloatNumber)0.340)) ||
               (m_xy[1].x != icDtoUF((icFloatNumber)0.280)) || (m_xy[1].y != icDtoUF((icFloatNumber)0.605)) ||
               (m_xy[2].x != icDtoUF((icFloatNumber)0.155)) || (m_xy[2].y != icDtoUF((icFloatNumber)0.070)) ) {
              sReport += icMsgValidateNonCompliant;
              sReport += sSigPathName;
              sReport += " - Chromaticity data does not match specification.\n";
              rv = icMaxStatus(rv, icValidateNonCompliant);
            }
            break;
        }

      // P3 and ITU-R BT.2020 are the two encodings ICC.1:2022 added to Table 31.
      // Until they were listed here, both fell to the default case below, so a
      // profile using either with the table's own values was reported as having
      // an invalid encoding.
      case icColorantP3:
        {
          if ( (m_xy[0].x != icDtoUF((icFloatNumber)0.680)) || (m_xy[0].y != icDtoUF((icFloatNumber)0.320)) ||
               (m_xy[1].x != icDtoUF((icFloatNumber)0.265)) || (m_xy[1].y != icDtoUF((icFloatNumber)0.690)) ||
               (m_xy[2].x != icDtoUF((icFloatNumber)0.150)) || (m_xy[2].y != icDtoUF((icFloatNumber)0.060)) ) {
              sReport += icMsgValidateNonCompliant;
              sReport += sSigPathName;
              sReport += " - Chromaticity data does not match specification.\n";
              rv = icMaxStatus(rv, icValidateNonCompliant);
            }
            break;
        }

      // ICC.1:2022 Table 31 prints the BT.2020 red primary as (0,780, 0,292).
      // The standard it names, Recommendation ITU-R BT.2020-2 (Table 3, "System
      // colorimetry"), gives red as x 0.708, y 0.292, and ICC.1:2022 cites that
      // edition as reference [17]. Green and blue agree in both documents. The
      // 0.780 reads as transposed digits, so the check uses the ITU value: a
      // correct BT.2020 profile must not be reported non-compliant because of it.
      case icColorantBT2020:
        {
          if ( (m_xy[0].x != icDtoUF((icFloatNumber)0.708)) || (m_xy[0].y != icDtoUF((icFloatNumber)0.292)) ||
               (m_xy[1].x != icDtoUF((icFloatNumber)0.170)) || (m_xy[1].y != icDtoUF((icFloatNumber)0.797)) ||
               (m_xy[2].x != icDtoUF((icFloatNumber)0.131)) || (m_xy[2].y != icDtoUF((icFloatNumber)0.046)) ) {
              sReport += icMsgValidateNonCompliant;
              sReport += sSigPathName;
              sReport += " - Chromaticity data does not match specification.\n";
              rv = icMaxStatus(rv, icValidateNonCompliant);
            }
            break;
        }

      default:
        {
          sReport += icMsgValidateNonCompliant;
          sReport += sSigPathName;
          sReport += " - Invalid colorant type encoding.\n";
          rv = icMaxStatus(rv, icValidateNonCompliant);
        }
    }
  }

  return rv;
}


/**
 ****************************************************************************
 * Name: CIccTagCicp::CIccTagCicp
 *
 * Purpose: Constructor
 *
 * Args:
 *  nSize = number of XYZ entries
 *
 *****************************************************************************
 */
CIccTagCicp::CIccTagCicp()
{
  m_nColorPrimaries = 0;
  m_nTransferCharacteristics = 0;
  m_nMatrixCoefficients = 0;
  m_nVideoFullRangeFlag = 0;
}


/**
 ****************************************************************************
 * Name: CIccTagCicp::CIccTagCicp
 *
 * Purpose: Copy Constructor
 *
 * Args:
 *  ITCICP = The CIccTagCicp object to be copied
 *****************************************************************************
 */
CIccTagCicp::CIccTagCicp(const CIccTagCicp& ITCICP)
{
  // #2000: this body was empty and the parameter was commented out as
  // /* ITXYZ */ -- copy-paste residue from CIccTagXYZ's copy constructor above.
  // A copy constructor does not delegate to CIccTagCicp(), so the four members
  // were left uninitialized rather than zeroed, and NewCopy() below is exactly
  // this constructor: every profile copied through CIccProfile's copy
  // constructor (which clones each tag via NewCopy) produced a cicpTag whose
  // fields were read indeterminate by Write, Describe and Validate. Copy them,
  // matching operator= just below, which had it right all along.
  m_nColorPrimaries = ITCICP.m_nColorPrimaries;
  m_nTransferCharacteristics = ITCICP.m_nTransferCharacteristics;
  m_nMatrixCoefficients = ITCICP.m_nMatrixCoefficients;
  m_nVideoFullRangeFlag = ITCICP.m_nVideoFullRangeFlag;
}



/**
 ****************************************************************************
 * Name: CIccTagCicp::operator=
 *
 * Purpose: Copy Operator
 *
 * Args:
 *  cicpTag = The CIccTagCicp object to be copied
 *****************************************************************************
 */
CIccTagCicp& CIccTagCicp::operator=(const CIccTagCicp& cicpTag)
{
  if (&cicpTag == this)
    return *this;

  m_nColorPrimaries = cicpTag.m_nColorPrimaries;
  m_nTransferCharacteristics = cicpTag.m_nTransferCharacteristics;
  m_nMatrixCoefficients = cicpTag.m_nMatrixCoefficients;
  m_nVideoFullRangeFlag = cicpTag.m_nVideoFullRangeFlag;

  return *this;
}


/**
 ****************************************************************************
 * Name: CIccTagCicp::~CIccTagCicp
 *
 * Purpose: Destructor
 *
 *****************************************************************************
 */
CIccTagCicp::~CIccTagCicp()
{
}


/**
 ****************************************************************************
 * Name: CIccTagCicp::Read
 *
 * Purpose: Read in the tag contents into a data block
 *
 * Args:
 *  size - # of bytes in tag,
 *  pIO - IO object to read tag from
 *
 * Return:
 *  true = successful, false = failure
 *****************************************************************************
 */
bool CIccTagCicp::Read(icUInt32Number size, CIccIO* pIO)
{
  icTagTypeSignature sig;

  if (sizeof(icTagTypeSignature) +
    sizeof(icUInt32Number) +
    sizeof(icUInt8Number)*4 > size)
    return false;

  if (!pIO) {
    return false;
  }

  if (!pIO->Read32(&sig))
    return false;

  if (!pIO->Read32(&m_nReserved))
    return false;

  if (!pIO->Read8(&m_nColorPrimaries) ||
      !pIO->Read8(&m_nTransferCharacteristics) ||
      !pIO->Read8(&m_nMatrixCoefficients) ||
      !pIO->Read8(&m_nVideoFullRangeFlag))
    return false;

  return true;
}


/**
 ****************************************************************************
 * Name: CIccTagCicp::Write
 *
 * Purpose: Write the tag to a file
 *
 * Args:
 *  pIO - The IO object to write tag to.
 *
 * Return:
 *  true = succesful, false = failure
 *****************************************************************************
 */
bool CIccTagCicp::Write(CIccIO* pIO)
{
  icTagTypeSignature sig = GetType();

  if (!pIO)
    return false;

  if (!pIO->Write32(&sig))
    return false;

  if (!pIO->Write32(&m_nReserved))
    return false;

  if (!pIO->Write8(&m_nColorPrimaries) ||
      !pIO->Write8(&m_nTransferCharacteristics) ||
      !pIO->Write8(&m_nMatrixCoefficients) ||
      !pIO->Write8(&m_nVideoFullRangeFlag))
    return false;

  return true;
}


static const struct {
  icUInt8Number primaries, transfer, matrix, range;
  const char *interp;
} icExampleCicpCodes[] = {
  { 1, 1, 0, 0, "RGB narrow range representation specified in Recommendation ITU-R BT.709-6, Item 3.4"},
  { 1, 13, 0, 1, "RGB full range representation specified in IEC 61966-2-1 sRGB"},
  { 9, 14, 0, 0, "R'G'B' narrow range representation specified in Recommendation ITU-R BT.2020-2, Table 5"},
  { 9, 16, 0, 0, "PQ R'G'B' narrow range representation specified in Recommendation ITU-R BT.2100-2, Table 9"},
  { 9, 16, 0, 1, "PQ R'G'B' full range representation specified in Recommendation ITU-R BT.2100-2, Table 9"},
  { 9, 18, 0, 0, "HLG R'G'B' narrow range representation specified in Recommendation ITU-R BT.2100-2"},
  { 9, 18, 0, 1, "HLG R'G'B' full range representation specified in Recommendation ITU-R BT.2100-2"},
  { 1, 1, 1, 0, "YCbCr representation specified in Recommendation ITU-R BT.709-6, Item 3.4"},
  { 9, 14, 9, 0, "Y'Cb'Cr' narrow range representation specified in Recommendation ITU-R BT.2020-2, Table 5"},
  { 9, 16, 9, 0, "PQ Y'Cb'Cr' narrow range representation specified in Recommendation ITU-R BT.2100-2, Table 9"},
  { 9, 16, 14, 0, "PQ ICtCp narrow range representation specified in Recommendation ITU-R BT.2100-2, Table 9"},
  { 9, 18, 9, 0, "HLG Y'Cb'Cr' narrow range representation specified in Recommendation ITU-R BT.2100-2"},
  { 9, 18, 14, 0, "HLG ICtCp narrow range representation specified in Recommendation ITU-R BT.2100-2"},
  { 9, 8, 0, 1, "Linear RGB full range with BT.2020 primaries (BT.2100)" },
  { 12, 16, 0, 0, "PQ RGB narrow range with P3-D65 primaries" },
  { 12, 16, 0, 1, "PQ RGB full range with P3-D65 primaries" }
};

/**
 ****************************************************************************
 * Name: CIccTagCicp::Describe
 *
 * Purpose: Dump data associated with the tag to a string
 *
 * Args:
 *  sDescription - string to concatenate tag dump to
 *****************************************************************************
 */
void CIccTagCicp::Describe(std::string& sDescription, int /* nVerboseness */)
{
  const size_t bufSize = 256;
  const size_t codeSize = 128;
  icChar buf[bufSize], code[codeSize];
  snprintf(code, codeSize, "%u-%u-%u-%u", m_nColorPrimaries, m_nTransferCharacteristics, m_nMatrixCoefficients, m_nVideoFullRangeFlag);

  snprintf(buf, bufSize, "ColorPrimaries=%u\r\n", m_nColorPrimaries);
  sDescription += buf;

  snprintf(buf, bufSize, "TransferCharacteristics=%u\r\n", m_nTransferCharacteristics);
  sDescription += buf;

  snprintf(buf, bufSize, "MatrixCoefficients=%u\r\n", m_nMatrixCoefficients);
  sDescription += buf;

  snprintf(buf, bufSize, "VideoFullRangeFlag=%u\r\n\r\n", m_nVideoFullRangeFlag);
  sDescription += buf;

  snprintf(buf, bufSize, "Combined Code: %s\r\n", code);
  sDescription += buf;

  const char *interpretation = "No example listed for this H.273 combination";
  for (const auto &entry : icExampleCicpCodes) {
    if (entry.primaries == m_nColorPrimaries && entry.transfer == m_nTransferCharacteristics &&
        entry.matrix == m_nMatrixCoefficients && entry.range == m_nVideoFullRangeFlag) {
      interpretation = entry.interp;
      break;
    }
  }
  sDescription += "Interpretation: ";
  sDescription += interpretation;
  sDescription += "\r\n";
}


/**
 ****************************************************************************
 * Name: CIccTagCicp::GetFields
 *
 * Purpose: gets the ITU-T H.273 field values
 *
 * Args:
 *  meaning of args as named
 *****************************************************************************
 */
void CIccTagCicp::GetFields(icUInt8Number &colorPrimaries,
                            icUInt8Number &transferCharacteristics,
                            icUInt8Number &matrixCoefficients,
                            icUInt8Number &videoFullRangeFlag)
{
  colorPrimaries = m_nColorPrimaries;
  transferCharacteristics = m_nTransferCharacteristics;
  matrixCoefficients = m_nMatrixCoefficients;
  videoFullRangeFlag = m_nVideoFullRangeFlag;
}


/**
 ****************************************************************************
 * Name: CIccTagCicp::SetFields
 *
 * Purpose: Sets the ITU-T H.273 field values
 *
 * Args:
 *  meaning of args as named
 *****************************************************************************
 */
void CIccTagCicp::SetFields(icUInt8Number colorPrimaries, 
                            icUInt8Number transferCharacteristics,
                            icUInt8Number matrixCoefficients,
                            icUInt8Number videoFullRangeFlag)
{
  m_nColorPrimaries = colorPrimaries;
  m_nTransferCharacteristics = transferCharacteristics;
  m_nMatrixCoefficients =matrixCoefficients;
  m_nVideoFullRangeFlag = videoFullRangeFlag;
}

// HAGC amendment 1.2.1-1.2.2, Tables 1-2. CIccTagUnknown retains everything
// after the type signature. ICC.1 7.3.5 excludes alignment padding.
static bool icHasValidHagcHeader(const CIccTagUnknown &tag)
{
  const icUInt8Number *data = tag.GetData();
  const icUInt32Number size = tag.GetSize();
  // Reserved word, metadata size, general information and global flags.
  if (!data || size < 10 || data[0] || data[1] || data[2] || data[3] ||
      (data[8] & 0x03) || (data[9] & 0x3f))
    return false;

  icUInt32Number metadataSize;
  memcpy(&metadataSize, data + 4, sizeof(metadataSize));
  icSwab32(metadataSize);
  return metadataSize == size - 8;
}

/**
******************************************************************************
* Name: CIccTagCicp::Validate
*
* Purpose: Check tag data validity.
*
* Args:
*  sig = signature of tag being validated,
*  sReport = String to add report information to
*  pProfile = profile containing tag
*
* Return:
*  icValidateStatusOK if valid, or other error status.
******************************************************************************
*/
icValidateStatus CIccTagCicp::Validate(std::string sigPath, std::string& sReport, const CIccProfile* pProfile/*=NULL*/) const
{
  icValidateStatus rv = CIccTag::Validate(sigPath, sReport, pProfile);

  CIccInfo Info;
  std::string sSigPathName = Info.GetSigPathName(sigPath);

  auto report = [&](const std::string &message) {
    sReport += icMsgValidateNonCompliant;
    sReport += sSigPathName;
    sReport += " ";
    sReport += message;
    sReport += "\r\n";
    rv = icMaxStatus(rv, icValidateNonCompliant);
  };

  // ICC.1 10.3 refers to H.273 (07/2024), Tables 2-4. Code 2 is
  // unspecified, not reserved. The example list in Describe is not a registry.
  const unsigned cp = m_nColorPrimaries, tc = m_nTransferCharacteristics;
  const unsigned mc = m_nMatrixCoefficients;
  const bool reservedTransfer = tc == 0 || tc == 3 || tc > 18;
  const bool reservedMatrix = mc == 3 || mc > 17;
  if (cp == 0 || cp == 3 || (cp > 12 && cp != 22))
    report("Reserved ColourPrimaries=" + std::to_string(cp) + " (H.273 Table 2).");
  if (reservedTransfer)
    report("Reserved TransferCharacteristics=" + std::to_string(tc) + " (H.273 Table 3).");
  if (reservedMatrix)
    report("Reserved MatrixCoefficients=" + std::to_string(mc) + " (H.273 Table 4).");
  if (m_nVideoFullRangeFlag > 1)
    report("VideoFullRangeFlag=" + std::to_string(m_nVideoFullRangeFlag) + " must be 0 or 1 (H.273).");

  if (!pProfile)
    return rv;

  const icHeader &header = pProfile->m_Header;
  const bool hdr = header.deviceClass == icSigColorSpaceClass && IsAllowedInClass(header);
  if (hdr) {
    if (header.colorSpace != icSigRgbData)
      report("HDR ColorSpace requires RGB data (ICC.1 8.7.1.2).");
    if (header.pcs != icSigXYZData)
      report("HDR ColorSpace requires XYZ PCS (ICC.1 8.7.1.2).");

    // ICC.1 HDR amendment 8.7.1.2 permits other RGB transfers with
    // HAGC. Check the ICC header before accepting opaque SMPTE metadata.
    if (!reservedTransfer && tc != 8 && tc != 16 && tc != 18) {
      const CIccTag *gain = pProfile->FindTagConst(icSigHeadroomAdaptiveGainCurveTag);
      const auto *opaque = dynamic_cast<const CIccTagUnknown *>(gain);
      if (!gain || gain->GetType() != icSigHeadroomAdaptiveGainCurveType) {
        report("HDR ColorSpace TransferCharacteristics=" + std::to_string(tc) +
               " requires 8, 16 or 18 without supported HAGC (ICC.1 8.7.1.2).");
      }
      else if (opaque && !icHasValidHagcHeader(*opaque)) {
        report("Invalid HAGC header or metadata length (HAGC amendment 1.2.1-1.2.2).");
      }
      else {
        sReport += icMsgValidateWarning;
        sReport += sSigPathName;
        sReport += " HAGC present; gain curve metadata validation is unsupported.\r\n";
        rv = icMaxStatus(rv, icValidateWarning);
      }
    }
  }
  else if (header.colorSpace != icSigRgbData && header.colorSpace != icSigXYZData &&
           header.colorSpace != icSigYCbCrData) {
    report(header.version < icVersionNumberV5 ?
           "CICP requires RGB, YCbCr or XYZ data (ICC.1 9.2.17)." :
           "CICP requires RGB, YCbCr or XYZ data (ICC.2 9.2.48).");
  }

  if (!reservedMatrix && (header.colorSpace == icSigRgbData || header.colorSpace == icSigXYZData) && mc)
    report("CICP MatrixCoefficients=" + std::to_string(mc) + " must be zero for RGB or XYZ data.");
  if (header.colorSpace == icSigYCbCrData && !mc)
    report("CICP MatrixCoefficients must be nonzero for YCbCr data.");

  return rv;
}



/**
 ****************************************************************************
 * Name: CIccTagSparseMatrixArray::CIccTagSparseMatrixArray
 * 
 * Purpose: CIccTagSparseMatrixArray Constructor
 * 
 * Args:
 *  nSize = number of data entries
 * 
 *****************************************************************************
 */
CIccTagSparseMatrixArray::CIccTagSparseMatrixArray(int nNumMatrices/* =1 */, int nChannelsPerMatrix/* =4 */)
{
  m_nSize =  nNumMatrices;
  m_nChannelsPerMatrix = nChannelsPerMatrix;
  m_nMatrixType = icSparseMatrixFloat32;

  if (m_nSize <1)
    m_nSize = 1;
  if (nChannelsPerMatrix<4)
    m_nChannelsPerMatrix = 4;

  m_RawData = (icUInt8Number*)calloc(m_nSize, GetBytesPerMatrix());
  if (!m_RawData)
    m_nSize = 0;

  m_bNonZeroPadding = false;
}


/**
 ****************************************************************************
 * Name: CIccTagSparseMatrixArray::CIccTagSparseMatrixArray
 * 
 * Purpose: Copy Constructor
 *
 * Args:
 *  ITSMA = The CIccTagSparseMatrixArray object to be copied
 *****************************************************************************
 */
CIccTagSparseMatrixArray::CIccTagSparseMatrixArray(const CIccTagSparseMatrixArray &ITSMA)
{
  m_nSize = ITSMA.m_nSize;
  m_nChannelsPerMatrix = ITSMA.m_nChannelsPerMatrix;
  m_nMatrixType = ITSMA.m_nMatrixType;

  m_RawData = (icUInt8Number*)calloc(m_nSize, GetBytesPerMatrix());
  if (!m_RawData) {
    // calloc failed - leave the object in a safe, empty state rather
    // than dereference NULL in the memcpy below.
    m_nSize = 0;
    m_bNonZeroPadding = false;
    return;
  }
  memcpy(m_RawData, ITSMA.m_RawData, (size_t)m_nSize*GetBytesPerMatrix());

  m_bNonZeroPadding = ITSMA.m_bNonZeroPadding;
}


/**
 ****************************************************************************
 * Name: CIccTagSparseMatrixArray::operator=
 * 
 * Purpose: Copy Operator
 *
 * Args:
 *  ITFN = The CIccTagSparseMatrixArray object to be copied
 *****************************************************************************
 */
CIccTagSparseMatrixArray &CIccTagSparseMatrixArray::operator=(const CIccTagSparseMatrixArray &ITSMA)
{
  if (&ITSMA == this)
    return *this;

  m_nSize = ITSMA.m_nSize;
  m_nChannelsPerMatrix = ITSMA.m_nChannelsPerMatrix;
  m_nMatrixType = ITSMA.m_nMatrixType;

  free(m_RawData);
  m_RawData = (icUInt8Number*)calloc(m_nSize, GetBytesPerMatrix());
  if (m_RawData)
    memcpy(m_RawData, ITSMA.m_RawData, (size_t)m_nSize*GetBytesPerMatrix());
  else
    m_nSize = 0;

  m_bNonZeroPadding = ITSMA.m_bNonZeroPadding;

  return *this;
}



/**
 ****************************************************************************
 * Name: CIccTagSparseMatrixArray::~CIccTagSparseMatrixArray
 * 
 * Purpose: Destructor
 * 
 *****************************************************************************
 */
CIccTagSparseMatrixArray::~CIccTagSparseMatrixArray()
{
  free(m_RawData);
}


// Largest buffer that CIccTagSparseMatrixArray::Reset() makes
static const icUInt64Number kMaxSparseMatrixArrayBytes = 64ULL * 1024 * 1024;

/**
 ****************************************************************************
 * Name: CIccTagSparseMatrixArray::Read
 * 
 * Purpose: Read in the tag contents into a data block
 * 
 * Args:
 *  size - # of bytes in tag,
 *  pIO - IO object to read tag from
 * 
 * Return: 
 *  true = successful, false = failure
 *****************************************************************************
 */
bool CIccTagSparseMatrixArray::Read(icUInt32Number size, CIccIO *pIO)
{
  icTagTypeSignature sig;
  icUInt16Number nChannels;
  icUInt16Number nMatrixType;
  icUInt32Number nNumMatrices;

  icUInt32Number nHdrSize = sizeof(icTagTypeSignature) + 
    sizeof(icUInt32Number) + 
    2*sizeof(icUInt16Number) +
    sizeof(icUInt32Number);

  if (nHdrSize +sizeof(icUInt16Number) > size)
    return false;

  if (!pIO) {
    return false;
  }

  if (!pIO->Read32(&sig) ||
      !pIO->Read32(&m_nReserved) ||
      !pIO->Read16(&nChannels) ||
      !pIO->Read16(&nMatrixType) ||
      !pIO->Read32(&nNumMatrices))
    return false;
  
  // reject tags with invalid counts of items
  if (nNumMatrices < 1 || nChannels < 1)
    return false;

  // Hard upper bound on profile-controlled matrix count to defend
  // Validate()/Apply() loops against malformed tags (CWE-400/CWE-834).
  const icUInt32Number kMaxSparseMatrixArrayCount = 65536;
  if (nNumMatrices > kMaxSparseMatrixArrayCount)
    return false;

  m_nMatrixType = (icSparseMatrixType)nMatrixType;

  icUInt32Number nSizeLeft = size - nHdrSize;
  
  // We can't use GetBytesPerMatrix() because the relevant member data isn't set until we call Reset.
  // But this math must match GetBytesPerMatrix()
  icUInt64Number nBytesPerMatrix = nChannels * sizeof(icFloatNumber);

  // NOTE: nBytesPerMatrix * nNumMatrices is the BUFFER allocation size, NOT the file data size.
  // Sparse matrices store only non-zero entries, so file data is much smaller than the buffer.
  // Per-read bounds checks in the loop below validate actual file data consumption.

  // The buffer may be far larger than the tag, and each tag of a profile may have one. Count
  // 1/64 of it toward the limit of the profile before it is made, and about the same for each
  // array entry or struct member that shares the tag, since copies of an array have a buffer
  // for each entry.
  const icUInt64Number nBufferBytes = nBytesPerMatrix * nNumMatrices;
  if (nBufferBytes > kMaxSparseMatrixArrayBytes || !CIccTagReadBudget::Charge(nBufferBytes / 64))
    return false;
  CIccTagReadBudget::AddWork(nBufferBytes / 64);

  // this sets the sizes, and allocates a huge chunk of memory for matrix storage in m_RawData.
  // Reset now refuses oversized allocations + returns false on OOM, so propagate the failure.
  if (!Reset(nNumMatrices, nChannels))
    return false;

  // CWE-400/CWE-834: Reset() set m_nSize from the already-capped nNumMatrices, so
  // this is normally an invariant assertion; state it in terms of the field so the
  // read loop below - and the Write()/Describe() walks that also iterate m_nSize -
  // carry an explicit upper bound against a corrupted count.
  if (m_nSize > kMaxSparseMatrixArrayCount)
    return false;

  icUInt8Number *matrix_end = m_RawData + (size_t)m_nSize * nBytesPerMatrix;  // overflow detection

  if (m_nSize) {
    icUInt32Number pos;
    icUInt16Number nRows;

    int i, j;
    icUInt32Number n, nAligned;
    CIccSparseMatrix mtx;

    m_bNonZeroPadding = false;

    pos = nHdrSize;
    for (i=0; i<(int)m_nSize; i++) {
      icUInt8Number *pMatrix = m_RawData + (size_t)i * nBytesPerMatrix;

      n=2*sizeof(icUInt16Number);

      if (nSizeLeft<n)
        return false;
      if (pIO->Read16(pMatrix, 2)!=2) {
        return false;
      }

      nSizeLeft -= n;
      pos += n;
      
      nRows = *((icUInt16Number*)pMatrix);

      n=(nRows+1)*sizeof(icUInt16Number);

      if (nSizeLeft<n)
        return false;
      
      size_t rowsRead = nRows+1;
      if (pMatrix+2*sizeof(icUInt16Number)+rowsRead*sizeof(icUInt16Number) >= matrix_end)
        return false;
      if (pIO->Read16(pMatrix+2*sizeof(icUInt16Number), rowsRead)!=rowsRead) {
        return false;
      }

      nSizeLeft -= n;
      pos += n;
      if (!mtx.Reset(pMatrix, nBytesPerMatrix, icSparseMatrixFloatNum, true))
        return false;

      icUInt16Number num_entries = mtx.GetNumEntries();
      if (num_entries == 0)
        return false;

      icUInt32Number maxEntries = mtx.MaxEntries(nChannels*sizeof(icFloatNumber), mtx.Rows(), sizeof(icFloatNumber));
      if (num_entries > maxEntries)
        return false;
    
      n = (icUInt32Number) (num_entries*sizeof(icUInt16Number));

      if (nSizeLeft<n)
        return false;

      icUInt16Number *rowPtr = mtx.GetColumnsForRow(0);
      if ( (rowPtr + num_entries) >= (icUInt16Number *)matrix_end)
        return false;
      if (pIO->Read16(rowPtr, num_entries)!=num_entries)
        return false;

      nSizeLeft -= n;
      pos += n;

      nAligned = ((pos+3)/4)*4;
      if (nAligned != pos) {
        n = nAligned - pos;
        if (nSizeLeft < n)
          return false;

        char zbuf[3] = { 0 };
        if (pIO->Read8(&zbuf[0], n)!=n)
          return false;
        for (j=0; j<(int)n; j++) {
          if (zbuf[j])
            m_bNonZeroPadding = true;
        }

        nSizeLeft -= n;
        pos += n;
      }

      switch(m_nMatrixType) {
        case icSparseMatrixUInt8:
          n=mtx.GetNumEntries()*sizeof(icUInt8Number);
          if (nSizeLeft<n)
            return false;

          if (pIO->ReadUInt8Float(mtx.GetData()->getPtr(0), mtx.GetNumEntries())!=mtx.GetNumEntries())
            return false;

          break;

        case icSparseMatrixUInt16:
          n=mtx.GetNumEntries()*sizeof(icUInt16Number);
          if (nSizeLeft<n)
            return false;

          if (pIO->ReadUInt16Float(mtx.GetData()->getPtr(0), mtx.GetNumEntries())!=mtx.GetNumEntries())
            return false;

          break;

        case icSparseMatrixFloat16:
          n=mtx.GetNumEntries()*sizeof(icFloat16Number);
          if (nSizeLeft<n)
            return false;

          if (pIO->ReadFloat16Float(mtx.GetData()->getPtr(0), mtx.GetNumEntries())!=mtx.GetNumEntries())
            return false;

          break;

        case icSparseMatrixFloat32:
          n=mtx.GetNumEntries()*sizeof(icFloat32Number);
          if (nSizeLeft<n)
            return false;

          if (pIO->ReadFloat32Float(mtx.GetData()->getPtr(0), mtx.GetNumEntries())!=mtx.GetNumEntries())
            return false;

          break;

        default:
          return false;
      }
      nSizeLeft -= n;
      pos += n;

      // validate column counts that will be used later (and could cause a crash). The row
      // starts must not go down, or they could pass the last one, which was checked above.
      const icUInt16Number *pRowStart = mtx.GetRowStart();
      for (j=0; j<(int)mtx.Rows(); j++) {
        n = mtx.GetNumRowColumns(j);
        if (pRowStart[j] > pRowStart[j+1] || n > mtx.Cols())
          return false;
      }

      nAligned = ((pos+3)/4)*4;
      if (nAligned != pos) {
        n = nAligned - pos;
        if (nSizeLeft < n)
          return false;

        icUInt8Number zbuf[3] = { 0 };
        if (pIO->Read8(&zbuf[0], n)!=n)
          return false;
        for (j=0; j<(int)n; j++) {
          if (zbuf[j])
            m_bNonZeroPadding = true;
        }

        nSizeLeft -= n;
        pos += n;
      }
    }
    if (nSizeLeft) {
      icUInt8Number b;
      for (i=0; i<(int)nSizeLeft; i++) {
        if (!pIO->Read8(&b))
          return false;
        if (b)
          m_bNonZeroPadding = true;
      }
    }
  }

  return true;
}


/**
 ****************************************************************************
 * Name: CIccTagSparseMatrixArray::Write
 * 
 * Purpose: Write the tag to a file
 * 
 * Args: 
 *  pIO - The IO object to write tag to.
 * 
 * Return: 
 *  true = succesful, false = failure
 *****************************************************************************
 */
bool CIccTagSparseMatrixArray::Write(CIccIO *pIO)
{
  icTagTypeSignature sig = GetType();
  icUInt16Number nTemp = m_nMatrixType;

  if (!pIO)
   return false;

  if (!pIO->Write32(&sig) ||
      !pIO->Write32(&m_nReserved) ||
      !pIO->Write16(&m_nChannelsPerMatrix) ||
      !pIO->Write16(&nTemp) ||
      !pIO->Write32(&m_nSize))
      return false;

  icUInt64Number nBytesPerMatrix = m_nChannelsPerMatrix * sizeof(icFloatNumber);
  icUInt64Number nNeededSize = m_nSize * nBytesPerMatrix;
  CIccSparseMatrix mtx;
  icUInt16Number nRows;
  int i;
  
  // current profile format cannot go over 4 Gig
  if (nNeededSize >= (0x100000000ULL - pIO->Tell()))
    return false;

  // CWE-400/CWE-834: Read() caps the matrix count at kMaxSparseMatrixArrayCount;
  // assert the same ceiling on m_nSize here so an object whose count was corrupted
  // through another path can't drive an unbounded write walk over m_RawData.
  const icUInt32Number kMaxSparseMatrixArrayCount = 65536;
  if (m_nSize > kMaxSparseMatrixArrayCount)
    return false;

  for (i=0; i<(int)m_nSize; i++) {
    icUInt8Number *pMatrix = m_RawData + (size_t)i * nBytesPerMatrix;
    if (!mtx.Reset(pMatrix, nBytesPerMatrix, icSparseMatrixFloatNum, true) ||
        !mtx.RowsWithinCapacity())
      return false;
    
    nRows = mtx.Rows();

    //int n = (nRows+3)*sizeof(icUInt16Number);

    size_t rowsToWrite = nRows+3;
    if (pIO->Write16(pMatrix, rowsToWrite)!=rowsToWrite ||
        pIO->Write16(mtx.GetColumnsForRow(0), mtx.GetNumEntries())!=mtx.GetNumEntries()) {
      return false;
    }

    if (!pIO->Align32())
      return false;

    switch(m_nMatrixType) {
      case icSparseMatrixUInt8:
        if (pIO->WriteUInt8Float(mtx.GetData()->getPtr(), mtx.GetNumEntries())!=mtx.GetNumEntries()) {
          return false;
        }
        break;
      case icSparseMatrixUInt16:
        if (pIO->WriteUInt16Float(mtx.GetData()->getPtr(), mtx.GetNumEntries())!=mtx.GetNumEntries()) {
          return false;
        }
        break;
      case icSparseMatrixFloat16:
        if (pIO->WriteFloat16Float(mtx.GetData()->getPtr(), mtx.GetNumEntries())!=mtx.GetNumEntries()) {
          return false;
        }
        break;
      case icSparseMatrixFloat32:
        if (pIO->WriteFloat32Float(mtx.GetData()->getPtr(), mtx.GetNumEntries())!=mtx.GetNumEntries()) {
          return false;
        }
        break;
      default:
        return false;
    }

    if (!pIO->Align32())
      return false;
    
  }
 
  return true;
}

/**
 ****************************************************************************
 * Name: CIccTagSparseMatrixArray::Describe
 * 
 * Purpose: Dump data associated with the tag to a string
 * 
 * Args: 
 *  sDescription - string to concatenate tag dump to
 *****************************************************************************
 */
void CIccTagSparseMatrixArray::Describe(std::string &sDescription, int /* nVerboseness */)
{
  const size_t bufSize = 128;
  icChar buf[bufSize];

  sDescription += "Begin_SparseMatrix_Array\n";
  snprintf(buf, bufSize, "OutputChannels = %d\n", m_nChannelsPerMatrix);
  sDescription += buf;
  snprintf(buf, bufSize, "MatrixType = %u\n", m_nMatrixType);
  sDescription += buf;

  int i, r, c;
  icUInt32Number nBytesPerMatrix = m_nChannelsPerMatrix * sizeof(icFloatNumber);
  // CWE-400/CWE-834: Read() caps the matrix count at kMaxSparseMatrixArrayCount;
  // assert the same ceiling so a corrupted m_nSize can't drive an unbounded
  // describe walk over the matrix array.
  const icUInt32Number kMaxSparseMatrixArrayCount = 65536;
  if (m_nSize > kMaxSparseMatrixArrayCount)
    return;
  for (i=0; i<(int)m_nSize; i++) {
    CIccSparseMatrix mtx(&m_RawData[i*nBytesPerMatrix], nBytesPerMatrix, icSparseMatrixFloatNum, true);

    snprintf(buf, bufSize, "\nBegin_Matrix_%d\n", i);
    sDescription += buf;

    // Read() refuses such a matrix, but a program can also build one
    if (!mtx.RowsWithinCapacity()) {
      sDescription += "Invalid matrix structure\n";
    }
    else {
      icUInt16Number *start = mtx.GetRowStart();
      icUInt16Number *cols = mtx.GetColumnsForRow(0);
      for (r=0; r<mtx.Rows(); r++) {
        icUInt16Number rs = start[r];
        icUInt16Number re = start[r+1];
        snprintf(buf, bufSize, "Row%d:", r);
        sDescription += buf;

        for (c=rs; c<re; c++) {
          snprintf(buf, bufSize, " (%d, %.4lf)", cols[c], mtx.GetData()->get(c));
          sDescription += buf;
        }
      }
    }

    snprintf(buf, bufSize, "End_Matrix_%d\n", i);
    sDescription += buf;
  }
  sDescription += "\nEnd_SparseMatrix_Array\n";

}

/**
 ****************************************************************************
 * Name: CIccTagSparseMatrixArray::Validate
 * 
 * Purpose: Validates tag data
 * 
 * Args: 
 *  sigPath - signature path of tag in profile to validate
 *  sReport - string to put validation report results
 *  profile - pointer to profile that contains the tag
 *****************************************************************************
 */
icValidateStatus CIccTagSparseMatrixArray::Validate(std::string sigPath, std::string &sReport, const CIccProfile* pProfile/*=NULL*/) const
{
  icValidateStatus rv = icValidateOK;
  CIccInfo Info;
  std::string sSigPathName = Info.GetSigPathName(sigPath);

  switch(m_nMatrixType) {
    case icSparseMatrixUInt8:
    case icSparseMatrixUInt16:
    case icSparseMatrixFloat16:
    case icSparseMatrixFloat32:
      break;
    default:
      sReport += icMsgValidateCriticalError;
      sReport += sSigPathName;
      sReport += " - Invalid Sparse Matrix Type.\n";
      rv = icMaxStatus(rv, icValidateCriticalError);

  }

  bool bCheckPCS=false;

  icSignature sig1 = icGetFirstSigPathSig(sigPath);
  //icSignature sig2 = icGetSecondSigPathSig(sigPath);    // TODO - unused, but is this call needed for side effects?

  if (sig1==icSigSpectralWhitePointTag) {
    bCheckPCS = true;
  }

  if (bCheckPCS && pProfile) {
    if (!icIsSameColorSpaceType(pProfile->m_Header.spectralPCS, icSigSparseMatrixReflectanceData)) {
      sReport += icMsgValidateCriticalError;
      sReport += sSigPathName;
      sReport += " - SparseMatrix data incompatible with spectral PCS.\n";
      rv = icMaxStatus(rv, icValidateCriticalError);
    }
    else if (icGetSpaceSamples((icColorSpaceSignature)pProfile->m_Header.spectralPCS)!=m_nChannelsPerMatrix) {
      sReport += icMsgValidateCriticalError;
      sReport += sSigPathName;
      sReport += " - SparseMatrix Output channels doesn't match spectral PCS channels.\n";
      rv = icMaxStatus(rv, icValidateCriticalError);
    }
  }

  if (m_bNonZeroPadding) {
    sReport += icMsgValidateNonCompliant;
    sReport += sSigPathName;
    sReport += " - Non zero padding in matrices used.\n";
    rv = icMaxStatus(rv, icValidateNonCompliant);
  }

  if (!m_nSize) {
    sReport += icMsgValidateWarning;
    sReport += sSigPathName;
    sReport += " - No Matrices Defined.\n";
    rv = icMaxStatus(rv, icValidateWarning);
    return rv;
  }

  if (!m_RawData) {
    sReport += icMsgValidateCriticalError;
    sReport += sSigPathName;
    sReport += " - Data not defined for matrices\n";
    rv = icMaxStatus(rv, icValidateCriticalError);
    return rv;
  }

  icUInt16Number nRows, nCols;
  CIccSparseMatrix mtx;
  int i;

  size_t nBytesPerMatrix = m_nChannelsPerMatrix * sizeof(icFloatNumber);
  const size_t bufSize = 128;
  char buf[bufSize];
  
  if ( nBytesPerMatrix > 0xFFFFFFFFULL ) {  // make sure it is less than 32 bit max
    sReport += icMsgValidateCriticalError;
    sReport += sSigPathName;
    sReport += " - Matrix data size too large\n";
    rv = icMaxStatus(rv, icValidateCriticalError);
    return rv;
  }
  
  if (!mtx.Reset(m_RawData, nBytesPerMatrix, icSparseMatrixFloatNum, true)) {
    sReport += icMsgValidateCriticalError;
    sReport += sSigPathName;
    snprintf(buf, bufSize, " - Matrix could not read correctly\n");
    sReport += buf;
    rv = icMaxStatus(rv, icValidateCriticalError);
    return rv;
  }

  nRows = mtx.Rows();
  nCols = mtx.Cols();
  icUInt32Number nMaxElements = CIccSparseMatrix::MaxEntries( (icUInt32Number)nBytesPerMatrix, nRows, sizeof(icFloatNumber));
  icUInt8Number *temp = new icUInt8Number[nBytesPerMatrix];

  for (i=0; i<(int)m_nSize; i++) {
    if (!mtx.Reset(m_RawData+i*nBytesPerMatrix, nBytesPerMatrix, icSparseMatrixFloatNum, true)) {
      sReport += icMsgValidateCriticalError;
      sReport += sSigPathName;
      snprintf(buf, bufSize, " - Matrix[%d] could not read correctly\n", i);
      sReport += buf;
      rv = icMaxStatus(rv, icValidateCriticalError);
    }
    
    if (mtx.Rows() != nRows || mtx.Cols() != nCols) {
      sReport += icMsgValidateCriticalError;
      sReport += sSigPathName;
      snprintf(buf, bufSize, " - Matrix[%d] doesn't have matching rows and columns.\n", i);
      sReport += buf;
      rv = icMaxStatus(rv, icValidateCriticalError);
    }

    if (mtx.GetNumEntries()>nMaxElements) {
      sReport += icMsgValidateCriticalError;
      sReport += sSigPathName;
      snprintf(buf, bufSize, " - Matrix[%d] entries exceeds number supported by Output channels.\n", i);
        sReport += buf;
      rv = icMaxStatus(rv, icValidateCriticalError);
    }

    if (!mtx.IsValid()) {
      sReport += icMsgValidateCriticalError;
      sReport += sSigPathName;
      snprintf(buf, bufSize, " - Matrix[%d] has an invalid matrix structure.\n", i);
        sReport += buf;
      rv = icMaxStatus(rv, icValidateCriticalError);
    }

    if (i<(int)(m_nSize-1)) {
      CIccSparseMatrix umtx(temp, nBytesPerMatrix, icSparseMatrixFloatNum, false);
      CIccSparseMatrix mtx2(m_RawData+(i+1)*nBytesPerMatrix, nBytesPerMatrix, icSparseMatrixFloatNum, true);

      umtx.Init(nRows, nCols);
      if (!umtx.Union(mtx, mtx2)) {
        sReport += icMsgValidateCriticalError;
        sReport += sSigPathName;
        snprintf(buf, bufSize, " - Interpolation from Matrix[%d] exceeds number of supported Output channels.\n", i);
        sReport += buf;
        rv = icMaxStatus(rv, icValidateCriticalError);
      }
    }
  }
  delete [] temp;

  return rv;
}


/**
 ****************************************************************************
 * Name: CIccTagSparseMatrixArray::Reset
 * 
 * Purpose: Sets the size of the data array erasing all previous values
 * 
 * Args: 
 *  nNumMatrices - number of matrices
 *  numChannelsPerMatrix - Equivalent number of output channels that
 *   determines the fixed block size for each matrix
 *****************************************************************************
 */
bool CIccTagSparseMatrixArray::Reset(icUInt32Number nNumMatrices, icUInt16Number nChannelsPerMatrix)
{
  if (nNumMatrices==m_nSize && nChannelsPerMatrix==m_nChannelsPerMatrix)
    return true;

  // Do the allocation math in explicit 64-bit. On 32-bit targets
  // (wasm32 in particular, where size_t is u32) the product
  // nNumMatrices * GetBytesPerMatrix() can wrap silently - returning
  // a tiny allocation while leaving m_nSize huge, and the Read loop
  // then writes records past the buffer end. Also cap the total at a
  // library-wide 64 MB ceiling so a legitimately-sized tag can't
  // coerce gigabytes of RAM.
  const icUInt64Number perMatrix64 =
      static_cast<icUInt64Number>(nChannelsPerMatrix) * sizeof(icFloatNumber);
  const icUInt64Number total64 =
      static_cast<icUInt64Number>(nNumMatrices) * perMatrix64;

  if (total64 > kMaxSparseMatrixArrayBytes ||
      total64 > static_cast<icUInt64Number>(SIZE_MAX)) {
    // Leave m_nSize untouched on failure so the object stays valid.
    return false;
  }

  size_t nSize = static_cast<size_t>(total64);

  // icRealloc (see IccUtil.cpp) diverges from std::realloc in two
  // important ways:
  //   1. icRealloc(ptr, 0) frees ptr and returns NULL (std::realloc's
  //      behaviour here is implementation-defined).
  //   2. On allocation failure (nptr == NULL && ptr != NULL) it frees
  //      the old ptr - so the caller must NOT keep using m_RawData
  //      after the call, regardless of the return value.
  //
  // Therefore we always write the result back to m_RawData and keep
  // the object coherent (m_nSize / m_nChannelsPerMatrix match
  // whatever m_RawData now is).
  m_RawData = (icUInt8Number *)icRealloc(m_RawData, nSize);

  if (nSize == 0) {
    // Caller explicitly asked to clear. icRealloc returned NULL after
    // freeing the old buffer - success, empty object.
    m_nSize = 0;
    m_nChannelsPerMatrix = 0;
    return true;
  }

  if (!m_RawData) {
    // Allocation failure. icRealloc already freed the old buffer.
    // Keep the object in a safe empty state.
    m_nSize = 0;
    m_nChannelsPerMatrix = 0;
    return false;
  }

  m_nSize = nNumMatrices;
  m_nChannelsPerMatrix = nChannelsPerMatrix;
  memset(m_RawData, 0, nSize);
  return true;
}


/**
****************************************************************************
* Name: CIccTagSparseMatrixArray::GetValues
* 
* Purpose: Gets values from the num array tag as floating point numbers
* 
* Args: 
*  nSize - number of data entries,
*  bZeroNew - flag to zero newly formed values
*****************************************************************************
*/
bool CIccTagSparseMatrixArray::GetSparseMatrix(CIccSparseMatrix &mtx, int nIndex, bool bInitFromData/*=true*/)
{
  if (!m_RawData || nIndex<0 || nIndex>=(int)m_nSize) {
    mtx.Reset(NULL, 0, icSparseMatrixFloatNum, false);
    return false;
  }

  icUInt32Number nBytesPerMatrix = GetBytesPerMatrix();

  return mtx.Reset(m_RawData+nIndex*GetBytesPerMatrix(), nBytesPerMatrix, icSparseMatrixFloatNum, bInitFromData);
}

bool CIccTagSparseMatrixArray::GetValues(icFloatNumber *DstVector, icUInt32Number nStart/*=0*/, icUInt32Number nVectorSize/*=1*/) const
{
  icUInt32Number nBytesPerMatrix = GetBytesPerMatrix();
  if (nVectorSize!=nBytesPerMatrix)
    return false;
  if (nStart % nBytesPerMatrix != 0)
    return false;

  // CWE-125: ">" let the matrix index equal m_nSize -- one past the last valid index
  // (0..m_nSize-1) -- so the memcpy below read a whole matrix beyond m_RawData. ">=".
  if (nStart / nBytesPerMatrix >= m_nSize)
    return false;

  memcpy(DstVector, m_RawData+nStart, nVectorSize);
  return true;
}


/**
****************************************************************************
* Name: CIccTagSparseMatrixArray::Interpolate
* 
* Purpose: Gets values from the num array tag as floating point numbers
* 
* Args: 
*  nSize - number of data entries,
*  bZeroNew - flag to zero newly formed values
*****************************************************************************
*/
bool CIccTagSparseMatrixArray::Interpolate(icFloatNumber *DstVector, icFloatNumber pos,
                                           icUInt32Number nVectorSize, icFloatNumber *zeroVals) const
{
  icUInt32Number nMatrix = m_nSize;

  if (!nMatrix || nVectorSize != GetBytesPerMatrix())
    return false;

  if (zeroVals)
    nMatrix ++;
  else if (nMatrix<=1)
    return false;

  if (pos<0.0)
    pos=0.0;
  if (pos>1.0)
    pos=1.0;
  // NaN fails both tests above and would reach the unsigned cast below
  // (undefined behaviour, #2975); treat it as 0, as CIccTagFloatNum does.
  if (std::isnan(pos))
    pos=0.0;

  icFloatNumber fpos = (icFloatNumber)(nMatrix-1) * pos;
  icUInt32Number iPos = (icUInt32Number)fpos;
  icFloatNumber x = fpos - iPos;

  if (iPos == nMatrix-1) {
    iPos--;
    x = (icFloatNumber)1.0;
  }

  icUInt8Number *lo, *hi;

  if (zeroVals) {
    if (!iPos) {
      lo = (icUInt8Number*)zeroVals;
      hi = m_RawData;
    }
    else {
      lo = &m_RawData[(iPos-1)*nVectorSize];
      hi = &lo[nVectorSize];
    }
  }
  else {
    lo = &m_RawData[iPos*nVectorSize];
    hi = &lo[nVectorSize];
  }

  CIccSparseMatrix mlo(lo, nVectorSize, icSparseMatrixFloatNum, true);
  CIccSparseMatrix mhi(hi, nVectorSize, icSparseMatrixFloatNum, true);
  CIccSparseMatrix dst((icUInt8Number*)DstVector, nVectorSize, icSparseMatrixFloatNum, false);

  if (mlo.Rows()!=mhi.Rows() || mlo.Cols()!=mhi.Cols())
    return false;

  if (!dst.Interp(1.0f-x, mlo, x, mhi))
    return false;

  return true;
}


/**
****************************************************************************
* Name: CIccTagSparseMatrixArray::ValuePos
* 
* Purpose: Gets position of a value int the num array tag
* 
* Args: 
*  DstPos - position of val in array
*  val - value to look for in array.
*  bNoZero - flag indicating whether first entry is zero
*****************************************************************************
*/
bool CIccTagSparseMatrixArray::ValuePos(icFloatNumber & /* DstPos */, icFloatNumber /* val */, bool & /* bNoZero */) const
{
  //ValuePos not supported for Sparse Matrices
  return false;
}


/**
 ****************************************************************************
 * Name: CIccTagFixedNum::CIccTagFixedNum
 * 
 * Purpose: CIccTagFixedNumConstructor
 * 
 * Args:
 *  nSize = number of data entries
 * 
 *****************************************************************************
 */
template <class T, icTagTypeSignature Tsig>
CIccTagFixedNum<T, Tsig>::CIccTagFixedNum(int nSize/*=1*/)
{
  m_nSize = nSize < 1 ? 1 : nSize;
  m_Num = (T*)calloc(m_nSize, sizeof(T));
  if (!m_Num)
    m_nSize = 0;
}


/**
 ****************************************************************************
 * Name: CIccTagFixedNum::CIccTagFixedNum
 * 
 * Purpose: Copy Constructor
 *
 * Args:
 *  ITFN = The CIccTagFixedNum object to be copied
 *****************************************************************************
 */
template <class T, icTagTypeSignature Tsig>
CIccTagFixedNum<T, Tsig>::CIccTagFixedNum(const CIccTagFixedNum<T, Tsig> &ITFN)
{
  m_nSize = ITFN.m_nSize;
  m_Num = (T*)calloc(m_nSize, sizeof(T));
  if (m_Num)
    memcpy(m_Num, ITFN.m_Num, m_nSize*sizeof(T));
  else
    m_nSize = 0;
}


/**
 ****************************************************************************
 * Name: CIccTagFixedNum::operator=
 * 
 * Purpose: Copy Operator
 *
 * Args:
 *  ITFN = The CIccTagFixedNum object to be copied
 *****************************************************************************
 */
template <class T, icTagTypeSignature Tsig>
CIccTagFixedNum<T, Tsig> &CIccTagFixedNum<T, Tsig>::operator=(const CIccTagFixedNum<T, Tsig> &ITFN)
{
  if (&ITFN == this)
    return *this;

  m_nSize = ITFN.m_nSize;

  free(m_Num);
  m_Num = (T*)calloc(m_nSize, sizeof(T));
  if (m_Num)
    memcpy(m_Num, ITFN.m_Num, m_nSize*sizeof(T));
  else
    m_nSize = 0;

  return *this;
}



/**
 ****************************************************************************
 * Name: CIccTagFixedNum::~CIccTagFixedNum
 * 
 * Purpose: Destructor
 * 
 *****************************************************************************
 */
template <class T, icTagTypeSignature Tsig>
CIccTagFixedNum<T, Tsig>::~CIccTagFixedNum()
{
  free(m_Num);
}

/**
 ****************************************************************************
 * Name: CIccTagFixedNum::GetClassName
 * 
 * Purpose: Returns the tag type class name
 * 
 *****************************************************************************
 */
template <class T, icTagTypeSignature Tsig>
const icChar* CIccTagFixedNum<T, Tsig>::GetClassName() const
{
  if (Tsig==icSigS15Fixed16ArrayType)
    return "CIccTagS15Fixed16";
  else 
    return "CIccTagU16Fixed16";
}


/**
 ****************************************************************************
 * Name: CIccTagFixedNum::Read
 * 
 * Purpose: Read in the tag contents into a data block
 * 
 * Args:
 *  size - # of bytes in tag,
 *  pIO - IO object to read tag from
 * 
 * Return: 
 *  true = successful, false = failure
 *****************************************************************************
 */
template <class T, icTagTypeSignature Tsig>
bool CIccTagFixedNum<T, Tsig>::Read(icUInt32Number size, CIccIO *pIO)
{
  icTagTypeSignature sig;

  if (sizeof(icTagTypeSignature) + 
      sizeof(icUInt32Number) + 
      sizeof(T) > size)
    return false;

  if (!pIO) {
    return false;
  }

  if (!pIO->Read32(&sig))
    return false;

  if (!pIO->Read32(&m_nReserved))
    return false;

  icUInt32Number nSize=((size-2*sizeof(icUInt32Number)) / sizeof(T));

  if (!SetSize(nSize))
    return false;

  if (pIO->Read32(m_Num, nSize) != nSize )
    return false;

  return true;
}


/**
 ****************************************************************************
 * Name: CIccTagFixedNum::Write
 * 
 * Purpose: Write the tag to a file
 * 
 * Args: 
 *  pIO - The IO object to write tag to.
 * 
 * Return: 
 *  true = succesful, false = failure
 *****************************************************************************
 */
template <class T, icTagTypeSignature Tsig>
bool CIccTagFixedNum<T, Tsig>::Write(CIccIO *pIO)
{
  icTagTypeSignature sig = GetType();

  if (!pIO)
   return false;

  if (!pIO->Write32(&sig))
   return false;

  if (!pIO->Write32(&m_nReserved))
    return false;

  if (pIO->Write32(m_Num, m_nSize) != m_nSize)
    return false;
 
  return true;
}

/**
 ****************************************************************************
 * Name: CIccTagFixedNum::Describe
 * 
 * Purpose: Dump data associated with the tag to a string
 * 
 * Args: 
 *  sDescription - string to concatenate tag dump to
 *****************************************************************************
 */
template <class T, icTagTypeSignature Tsig>
void CIccTagFixedNum<T, Tsig>::Describe(std::string &sDescription, int /* nVerboseness */)
{
  const size_t bufSize = 128;
  icChar buf[bufSize] = { 0 };

  if (m_nSize == 1 ) {
    if (Tsig==icSigS15Fixed16ArrayType) 
      snprintf(buf, bufSize, "Value = %.4lf\n", icFtoD(m_Num[0]));
    else
      snprintf(buf, bufSize, "Value = %.4lf\n", icUFtoD(m_Num[0]));
    sDescription += buf;
  }
  else {
    icUInt32Number i;

    if (Tsig==icSigS15Fixed16ArrayType && m_nSize==9) {
      sDescription += "Matrix Form:\n";
      icMatrixDump(sDescription, (icS15Fixed16Number*)m_Num);

      sDescription += "\nArrayForm:\n";
    }
    // CWE-400/CWE-834: m_nSize is derived from the tag byte size in Read() and the
    // m_Num array is allocated to match; assert an explicit ceiling so a corrupted
    // count can't drive an unbounded describe walk over the value array.
    const icUInt32Number nMaxNumArrayEntries = 0xffffff;
    if (m_nSize > nMaxNumArrayEntries)
      return;
    sDescription.reserve(sDescription.size() + m_nSize*79);

    for (i=0; i<m_nSize; i++) {
      if (Tsig==icSigS15Fixed16ArrayType)
        snprintf(buf, bufSize, "Value[%u] = %8.4lf\n", (unsigned int)i, icFtoD(m_Num[i]));
      else
        snprintf(buf, bufSize, "Value[%u] = %8.4lf\n", (unsigned int)i, icUFtoD(m_Num[i]));
      sDescription += buf;
    }
  }
}

/**
 ****************************************************************************
 * Name: CIccTagFixedNum::SetSize
 * 
 * Purpose: Sets the size of the data array.
 * 
 * Args: 
 *  nSize - number of data entries,
 *  bZeroNew - flag to zero newly formed values
 *****************************************************************************
 */
template <class T, icTagTypeSignature Tsig>
bool CIccTagFixedNum<T, Tsig>::SetSize(icUInt32Number nSize, bool bZeroNew/*=true*/)
{
  if (nSize==m_nSize)
    return true;

  m_Num = (T*)icRealloc(m_Num, nSize*sizeof(T));
  if (!m_Num) {
    m_nSize = 0;
    return false;
  }

  if (bZeroNew && m_nSize < nSize) {
    memset(&m_Num[m_nSize], 0, (nSize-m_nSize)*sizeof(T));
  }
  m_nSize = nSize;

  return true;
}

/**
****************************************************************************
* Name: CIccTagFixedNum::GetValues
* 
* Purpose: Gets values from the num array tag as floating point numbers
* 
* Args: 
*  nSize - number of data entries,
*  bZeroNew - flag to zero newly formed values
*****************************************************************************
*/
template <class T, icTagTypeSignature Tsig>
bool CIccTagFixedNum<T, Tsig>::GetValues(icFloatNumber *DstVector, icUInt32Number nStart, icUInt32Number nVectorSize) const
{
  // CWE-125: overflow-safe form of "nVectorSize+nStart > m_nSize" -- that sum of two
  // icUInt32Number can wrap for a huge nStart and slip past the guard; this cannot.
  if (nVectorSize > m_nSize || nStart > m_nSize - nVectorSize)
    return false;

  icUInt32Number i;

  switch (Tsig) {
    case icSigS15Fixed16ArrayType:
      for (i=0; i<nVectorSize; i++) {
        DstVector[i] = (icFloatNumber)icFtoD(m_Num[i+nStart]);
      }
      break;
    case icSigU16Fixed16ArrayType:
      for (i=0; i<nVectorSize; i++) {
        DstVector[i] = (icFloatNumber)icUFtoD(m_Num[i+nStart]);
      }
      break;
    default:
      return false;
  }
  return true;
}


/**
****************************************************************************
* Name: CIccTagFixedNum::Interpolate
* 
* Purpose: Gets values from the num array tag as floating point numbers
* 
* Args: 
*  nSize - number of data entries,
*  bZeroNew - flag to zero newly formed values
*****************************************************************************
*/
template <class T, icTagTypeSignature Tsig>
bool CIccTagFixedNum<T, Tsig>::Interpolate(icFloatNumber *DstVector, icFloatNumber pos,
                                           icUInt32Number nVectorSize, icFloatNumber *zeroVals) const
{
  if (nVectorSize == 0 || m_nSize == 0)
    return false;

  icUInt32Number nVector = m_nSize / nVectorSize;
  if (!nVector)
    return false;

  if (zeroVals)
    nVector ++;
  else if (nVector<=1)
    return false;

  if (pos<0.0)
    pos=0.0;
  if (pos>1.0)
    pos=1.0;
  // NaN fails both tests above and would reach the unsigned cast below
  // (undefined behaviour, #2975); treat it as 0, as CIccTagFloatNum does.
  if (std::isnan(pos))
    pos=0.0;

  icFloatNumber fpos = (icFloatNumber)(nVector-1) * pos;
  icUInt32Number iPos = (icUInt32Number)fpos;
  icFloatNumber x = fpos - iPos;

  if (iPos == nVector-1) {
    iPos--;
    x = (icFloatNumber)1.0;
  }

  T *lo, *hi;

  if (zeroVals) {
    if (!iPos) {
      lo = NULL;
      hi = m_Num;
    }
    else {
      lo = &m_Num[(iPos-1)*nVectorSize];
      hi = &lo[nVectorSize];
    }
  }
  else {
    lo = &m_Num[iPos*nVectorSize];
    hi = &lo[nVectorSize];
  }

  icUInt32Number i;

  switch (Tsig) {
    case icSigS15Fixed16ArrayType:
      if (!lo) {
        if (zeroVals) {
          for (i = 0; i < nVectorSize; i++) {
            DstVector[i] = (icFloatNumber)(zeroVals[i] * (1.0f - x) + icFtoD(hi[i]) * x);
          }
        }
        else {
          for (i = 0; i < nVectorSize; i++) {
            DstVector[i] = (icFloatNumber)(icFtoD(hi[i]) * x);
          }
        }
      }
      else {
        for (i=0; i<nVectorSize; i++) {
          DstVector[i] = (icFloatNumber)(icFtoD(lo[i])*(1.0-x) + icFtoD(hi[i])*x);
        }
      }
      break;
    case icSigU16Fixed16ArrayType:
      if (!lo) {
        if (zeroVals) {
          for (i = 0; i < nVectorSize; i++) {
            DstVector[i] = (icFloatNumber)(zeroVals[i] * (1.0 - x) + icUFtoD(hi[i]) * x);
          }
        }
        else {
          for (i = 0; i < nVectorSize; i++) {
            DstVector[i] = (icFloatNumber)(icUFtoD(hi[i]) * x);
          }
        }
      }
      else {
        for (i=0; i<nVectorSize; i++) {
          DstVector[i] = (icFloatNumber)(icUFtoD(lo[i])*(1.0-x) + icUFtoD(hi[i])*x);
        }
      }
      break;
    default:
      return false;
  }
  return true;
}

/**
****************************************************************************
* Name: CIccTagFixedNum::ValuePos
* 
* Purpose: Gets position of a value int the num array tag
* 
* Args: 
*  DstPos - position of val in array
*  val - value to look for in array.
*  bNoZero - flag indicating whether first entry is zero
*****************************************************************************
*/
template <class T, icTagTypeSignature Tsig>
bool CIccTagFixedNum<T, Tsig>::ValuePos(icFloatNumber &DstPos, icFloatNumber val, bool &bNoZero) const
{
  if(val<0.0)
    return false;

  icFloatNumber nv = 0.0;
  icFloatNumber lv = 0.0;
  switch (Tsig) {
    case icSigS15Fixed16ArrayType:
      lv = icFtoD(m_Num[0]);
      break;
    case icSigU16Fixed16ArrayType:
      lv = icUFtoD(m_Num[0]);
      break;
    default:
      return false;
  }
  bNoZero = (lv!=0.0);

  if (val<lv) {
    DstPos = val/lv - 1.0f;
    return true;
  }

  // A value equal to the first entry is at position 0. The search below finds
  // it only by interpolating towards the next entry, so a one-entry array
  // refused its own value (#3108) and a repeated first entry divided 0 by 0.
  if (val==lv) {
    DstPos = 0.0f;
    return true;
  }

  // CWE-400/CWE-834: m_nSize is bounded by the tag byte size in Read() and m_Num is
  // allocated to match; assert an explicit ceiling so a corrupted count can't drive
  // an unbounded search of the value array below.
  const icUInt32Number nMaxNumArrayEntries = 0xffffff;
  if (m_nSize > nMaxNumArrayEntries)
    return false;

  icUInt32Number i;
  for (i=1; i<m_nSize; i++, lv=nv) {
    switch (Tsig) {
      case icSigS15Fixed16ArrayType:
        nv = icFtoD(m_Num[i]);
        break;
      case icSigU16Fixed16ArrayType:
        nv = icUFtoD(m_Num[i]);
        break;
      default:
        return false;
    }
    if (val<=nv) {
      DstPos = (val-lv)/(nv-lv) + i - 1.0f;
      return true;
    }
  }

  return false;
}


//Make sure typedef classes get built
template class CIccTagFixedNum<icS15Fixed16Number, icSigS15Fixed16ArrayType>;
template class CIccTagFixedNum<icU16Fixed16Number, icSigU16Fixed16ArrayType>;


/**
 ****************************************************************************
 * Name: CIccTagNum::CIccTagNum
 * 
 * Purpose: Constructor
 * 
 * Args:
 *  nSize = number of data entries
 *****************************************************************************
 */
template <class T, icTagTypeSignature Tsig>
CIccTagNum<T, Tsig>::CIccTagNum(int nSize/*=1*/)
{
  m_nSize = nSize < 1 ? 1 : nSize;
  m_Num = (T*)calloc(m_nSize, sizeof(T));
  if (!m_Num)
    m_nSize = 0;
}


/**
 ****************************************************************************
 * Name: CIccTagNum::CIccTagNum
 * 
 * Purpose: Copy Constructor
 *
 * Args:
 *  ITNum = The CIccTagNum object to be copied
 *****************************************************************************
 */
template <class T, icTagTypeSignature Tsig>
CIccTagNum<T, Tsig>::CIccTagNum(const CIccTagNum<T, Tsig> &ITNum)
{
  m_nSize = ITNum.m_nSize;

  m_Num = (T*)calloc(m_nSize, sizeof(T));
  if (m_Num)
    memcpy(m_Num, ITNum.m_Num, m_nSize * sizeof(T));
  else
    m_nSize = 0;
}


/**
 ****************************************************************************
 * Name: CIccTagNum::operator=
 * 
 * Purpose: Copy Operator
 *
 * Args:
 *  ITNum = The CIccTagNum object to be copied
 *****************************************************************************
 */
template <class T, icTagTypeSignature Tsig>
CIccTagNum<T, Tsig> &CIccTagNum<T, Tsig>::operator=(const CIccTagNum<T, Tsig> &ITNum)
{
  if (&ITNum == this)
    return *this;

  m_nSize = ITNum.m_nSize;

  m_Num = (T*)calloc(m_nSize, sizeof(T));
  if (m_Num)
    memcpy(m_Num, ITNum.m_Num, m_nSize * sizeof(T));
  else
    m_nSize = 0;

  return *this;
}



/**
 ****************************************************************************
 * Name: CIccTagNum::~CIccTagNum
 * 
 * Purpose: Destructor
 * 
 *****************************************************************************
 */
template <class T, icTagTypeSignature Tsig>
CIccTagNum<T, Tsig>::~CIccTagNum()
{
  free(m_Num);
}

/**
 ****************************************************************************
 * Name: CIccTagNum::GetClassName
 * 
 * Purpose: Returns the tag type class name
 * 
 *****************************************************************************
 */
template <class T, icTagTypeSignature Tsig>
const icChar *CIccTagNum<T, Tsig>::GetClassName() const
{
  if (sizeof(T)==sizeof(icUInt8Number))
    return "CIccTagUInt8";
  else if (sizeof(T)==sizeof(icUInt16Number))
    return "CIccTagUInt16";
  else if (sizeof(T)==sizeof(icUInt32Number))
    return "CIccTagUInt32";
  else if (sizeof(T)==sizeof(icUInt64Number))
    return "CIccTagUInt64";
  else
    return "CIccTagNum<>";
}


/**
 ****************************************************************************
 * Name: CIccTagNum::Read
 * 
 * Purpose: Read in the tag contents into a data block
 * 
 * Args:
 *  size - # of bytes in tag,
 *  pIO - IO object to read tag from
 * 
 * Return: 
 *  true = successful, false = failure
 *****************************************************************************
 */
template <class T, icTagTypeSignature Tsig>
bool CIccTagNum<T, Tsig>::Read(icUInt32Number size, CIccIO *pIO)
{
  icTagTypeSignature sig;

  if (sizeof(icTagTypeSignature) + 
      sizeof(icUInt32Number) + 
      sizeof(T) > size)
    return false;

  if (!pIO) {
    return false;
  }

  if (!pIO->Read32(&sig))
    return false;

  if (!pIO->Read32(&m_nReserved))
    return false;

  icUInt32Number nSize=((size-2*sizeof(icUInt32Number)) / sizeof(T));

  if (!SetSize(nSize))
    return false;

  if (sizeof(T)==sizeof(icUInt8Number)) {
    if (pIO->Read8(m_Num, nSize) != nSize )
      return false;
  }
  else if (sizeof(T)==sizeof(icUInt16Number)) {
    if (pIO->Read16(m_Num, nSize) != nSize )
      return false;
  }
  else if (sizeof(T)==sizeof(icUInt32Number)) {
    if (pIO->Read32(m_Num, nSize) != nSize )
      return false;
  }
  else if (sizeof(T)==sizeof(icUInt64Number)) {
    if (pIO->Read64(m_Num, nSize) != nSize )
      return false;
  }
  else
    return false;

  return true;
}


/**
 ****************************************************************************
 * Name: CIccTagNum::Write
 * 
 * Purpose: Write the tag to a file
 * 
 * Args: 
 *  pIO - The IO object to write tag to.
 * 
 * Return: 
 *  true = succesful, false = failure
 *****************************************************************************
 */
template <class T, icTagTypeSignature Tsig>
bool CIccTagNum<T, Tsig>::Write(CIccIO *pIO)
{
  icTagTypeSignature sig = GetType();

  if (!pIO)
   return false;

  if (!pIO->Write32(&sig))
   return false;

  if (!pIO->Write32(&m_nReserved))
    return false;

  if (sizeof(T)==sizeof(icUInt8Number)) {
    if (pIO->Write8(m_Num, m_nSize) != m_nSize)
      return false;
  }
  else if (sizeof(T)==sizeof(icUInt16Number)) {
    if (pIO->Write16(m_Num, m_nSize) != m_nSize)
      return false;
  }
  else if (sizeof(T)==sizeof(icUInt32Number)) {
    if (pIO->Write32(m_Num, m_nSize) != m_nSize)
      return false;
  }
  else if (sizeof(T)==sizeof(icUInt64Number)) {
    if (pIO->Write64(m_Num, m_nSize) != m_nSize)
      return false;
  }
  else
    return false;

  return true;
}


/**
 ****************************************************************************
 * Name: CIccTagNum::Describe
 * 
 * Purpose: Dump data associated with the tag to a string
 * 
 * Args: 
 *  sDescription - string to concatenate tag dump to
 *****************************************************************************
 */
template <class T, icTagTypeSignature Tsig>
void CIccTagNum<T, Tsig>::Describe(std::string &sDescription, int /* nVerboseness */)
{
  const size_t bufSize = 128;
  icChar buf[bufSize] = {0};

  if (m_nSize == 1 ) {
    switch (sizeof(T)) {
      case 1:
        snprintf(buf, bufSize, "Value = %llu (0x%02llx)\n", (unsigned long long)m_Num[0], (unsigned long long)m_Num[0]);
        break;
      case 2:
        snprintf(buf, bufSize, "Value = %llu (0x%04llx)\n", (unsigned long long)m_Num[0], (unsigned long long)m_Num[0]);
        break;
      case 4:
        snprintf(buf, bufSize, "Value = %llu (0x%08llx)\n", (unsigned long long)m_Num[0], (unsigned long long)m_Num[0]);
        break;
      case 8:
        snprintf(buf, bufSize, "Value = %llu (0x%016llx)\n", (unsigned long long)m_Num[0], (unsigned long long)m_Num[0]);
        break;
      default:
        snprintf(buf, bufSize, "Value = %llu (0x%llx)\n", (unsigned long long)m_Num[0], (unsigned long long)m_Num[0]);
        break;
    }
    sDescription += buf;
  }
  else {
    icUInt32Number i;
    // CWE-400/CWE-834: m_nSize is derived from the tag byte size in Read() and the
    // m_Num array is allocated to match; assert an explicit ceiling so a corrupted
    // count can't drive an unbounded describe walk over the value array.
    const icUInt32Number nMaxNumArrayEntries = 0xffffff;
    if (m_nSize > nMaxNumArrayEntries)
      return;
    sDescription.reserve(sDescription.size() + m_nSize*79);

    for (i=0; i<m_nSize; i++) {
      switch (sizeof(T)) {
      case 1:
        snprintf(buf, bufSize, "Value = %llu (0x%02llx)\n", (unsigned long long)m_Num[i], (unsigned long long)m_Num[i]);
        break;
      case 2:
        snprintf(buf, bufSize, "Value = %llu (0x%04llx)\n", (unsigned long long)m_Num[i], (unsigned long long)m_Num[i]);
        break;
      case 4:
        snprintf(buf, bufSize, "Value = %llu (0x%08llx)\n", (unsigned long long)m_Num[i], (unsigned long long)m_Num[i]);
        break;
      case 8:
        snprintf(buf, bufSize, "Value = %llu (0x%016llx)\n", (unsigned long long)m_Num[i], (unsigned long long)m_Num[i]);
        break;
      default:
        snprintf(buf, bufSize, "Value = %llu (0x%llx)\n", (unsigned long long)m_Num[i], (unsigned long long)m_Num[i]);
        break;
      }
      sDescription += buf;
    }
  }
}

template <class T, icTagTypeSignature Tsig>
icValidateStatus CIccTagNum<T, Tsig>::Validate(std::string sigPath, std::string &sReport, const CIccProfile* pProfile) const
{
  icValidateStatus rv = icValidateOK;
  //Check # of channels 
  if (icGetFirstSigPathSig(sigPath) == icSigMultiplexDefaultValuesTag && 
      pProfile &&
      m_nSize != icGetMultiplexColorSpaceSamples(pProfile->m_Header.mcs)) {
    CIccInfo Info;
    std::string sSigPathName = Info.GetSigPathName(sigPath);

    sReport += icMsgValidateCriticalError;
    sReport += sSigPathName;
    sReport += " - Number of multiplex default values does not match MCS in header.\n";
    rv = icMaxStatus(rv, icValidateCriticalError);
  }

  rv = icMaxStatus(rv, CIccTagNumArray::Validate(sigPath, sReport, pProfile));

  return rv;
}

// template function specialization to handle need for %llu and %llx for 64-bit ints
template <>
void CIccTagNum<icUInt64Number, icSigUInt64ArrayType>::Describe(std::string &sDescription, int /* nVerboseness */)
{
  const size_t bufSize = 128;
  icChar buf[bufSize];

  if (m_nSize == 1 ) {
    snprintf(buf, bufSize, "Value = %llu (0x%016llx)\n", m_Num[0], m_Num[0]);
    sDescription += buf;
  }
  else {
    icUInt32Number i;
    // CWE-400/CWE-834: m_nSize is derived from the tag byte size in Read() and the
    // m_Num array is allocated to match; assert an explicit ceiling so a corrupted
    // count can't drive an unbounded describe walk (icUInt64Array specialization).
    const icUInt32Number nMaxNumArrayEntries = 0xffffff;
    if (m_nSize > nMaxNumArrayEntries)
      return;
    sDescription.reserve(sDescription.size() + m_nSize*79);

    for (i=0; i<m_nSize; i++) {
      snprintf(buf, bufSize, "Value = %llu (0x%016llx)\n", m_Num[i], m_Num[i]);
      sDescription += buf;
    }
  }
}




/**
 ****************************************************************************
 * Name: CIccTagNum::SetSize
 * 
 * Purpose: Sets the size of the data array.
 * 
 * Args: 
 *  nSize - number of data entries,
 *  bZeroNew - flag to zero newly formed values
 *****************************************************************************
 */
template <class T, icTagTypeSignature Tsig>
bool CIccTagNum<T, Tsig>::SetSize(icUInt32Number nSize, bool bZeroNew/*=true*/)
{
  if (nSize==m_nSize)
    return true;

  m_Num = (T*)icRealloc(m_Num, nSize*sizeof(T));
  if (!m_Num) {
    m_nSize = 0;
    return false;
  }

  if (bZeroNew && m_nSize < nSize) {
    memset(&m_Num[m_nSize], 0, (nSize-m_nSize)*sizeof(T));
  }
  m_nSize = nSize;

  return true;
}

/**
****************************************************************************
* Name: CIccTagNum::GetValues
* 
* Purpose: Gets values from the num array tag as floating point numbers
* 
* Args: 
*  nSize - number of data entries,
*  bZeroNew - flag to zero newly formed values
*****************************************************************************
*/
template <class T, icTagTypeSignature Tsig>
bool CIccTagNum<T, Tsig>::GetValues(icFloatNumber *DstVector, icUInt32Number nStart, icUInt32Number nVectorSize) const
{
  // CWE-125: overflow-safe bound on both the start offset and the length. The original
  // "nVectorSize+nStart > m_nSize" can wrap for a huge nStart; this form cannot, and it
  // subsumes the separate nVectorSize > m_nSize check that followed.
  if (nVectorSize > m_nSize || nStart > m_nSize - nVectorSize)
    return false;

  icUInt32Number i;
  
  switch (Tsig) {
    case icSigUInt8ArrayType:
      for (i=0; i<nVectorSize; i++) {
        DstVector[i] = icU8toF((icUInt8Number)(m_Num[i+nStart]));
      }
      break;
    case icSigUInt16ArrayType:
      for (i=0; i<nVectorSize; i++) {
        DstVector[i] = icU16toF((icUInt16Number)(m_Num[i+nStart]));
      }
      break;
    case icSigUInt32ArrayType: //Not Supported
    case icSigUInt64ArrayType: //Not Supported
    default:
      return false;
  }
  return true;
}

//Avoid casting warnings for 32 and 64 bit numbers
template <>
bool CIccTagNum<icUInt32Number, icSigUInt32ArrayType>::GetValues(icFloatNumber * /* DstVector */, icUInt32Number /* nStart */, icUInt32Number /* nVectorSize */) const
{
  return false;
}
template <>
bool CIccTagNum<icUInt64Number, icSigUInt64ArrayType>::GetValues(icFloatNumber * /* DstVector */, icUInt32Number /* nStart */, icUInt32Number /* nVectorSize */) const
{
  return false;
}

/**
****************************************************************************
* Name: CIccTagNum::Interpolate
* 
* Purpose: Gets values from the num array tag as floating point numbers
* 
* Args: 
*  nSize - number of data entries,
*  bZeroNew - flag to zero newly formed values
*****************************************************************************
*/
template <class T, icTagTypeSignature Tsig>
bool CIccTagNum<T, Tsig>::Interpolate(icFloatNumber *DstVector, icFloatNumber pos,
                                      icUInt32Number nVectorSize, icFloatNumber *zeroVals) const
{
  if (nVectorSize == 0 || m_nSize == 0)
    return false;

  icUInt32Number nVector = m_nSize / nVectorSize;
  if (!nVector)
    return false;

  if (zeroVals)
    nVector ++;
  else if (nVector<=1)
    return false;

  if (pos<0.0)
    pos=0.0;
  if (pos>1.0)
    pos=1.0;
  // NaN fails both tests above and would reach the unsigned cast below
  // (undefined behaviour, #2975); treat it as 0, as CIccTagFloatNum does.
  if (std::isnan(pos))
    pos=0.0;

  icFloatNumber fpos = (icFloatNumber)(nVector-1) * pos;
  icUInt32Number iPos = (icUInt32Number)fpos;
  icFloatNumber x = fpos - iPos;

  if (iPos == nVector-1) {
    iPos--;
    x = (icFloatNumber)1.0;
  }

  T *lo, *hi;

  // With zeroVals the zero entry is position 0 and is not stored in m_Num, so
  // stored entry k sits at position k+1, as in CIccTagFixedNum and
  // CIccTagFloatNum. This test was inverted (#3106): with zeroVals it read one
  // entry past the end of m_Num (#3085), and without it it scaled the first
  // interval from zero instead of from the first entry.
  if (zeroVals) {
    if (!iPos) {
      lo = NULL;
      hi = m_Num;
    }
    else {
      lo = &m_Num[(iPos-1)*nVectorSize];
      hi = &lo[nVectorSize];
    }
  }
  else {
    lo = &m_Num[iPos*nVectorSize];
    hi = &lo[nVectorSize];
  }
  
  icUInt32Number i;

  switch (Tsig) {
    case icSigUInt8ArrayType:
      if (!lo) {
        if (zeroVals) {
          for (i = 0; i < nVectorSize; i++) {
            DstVector[i] = zeroVals[i] * (1.0f - x) + icU8toF((icUInt8Number)hi[i]) * x;
          }
        }
        else {
          for (i = 0; i < nVectorSize; i++) {
            DstVector[i] = icU8toF((icUInt8Number)hi[i]) * x;
          }
        }
      }
      else {
        for (i=0; i<nVectorSize; i++) {
          DstVector[i] = icU8toF((icUInt8Number)lo[i])*(1.0f-x) + icU8toF((icUInt8Number)hi[i])*x;
        }
      }
      break;
    case icSigUInt16ArrayType:
      if (!lo) {
        if (zeroVals) {
          for (i = 0; i < nVectorSize; i++) {
            DstVector[i] = zeroVals[i] * (1.0f - x) + icU16toF((icUInt16Number)hi[i]) * x;
          }
        }
        else {
          for (i = 0; i < nVectorSize; i++) {
            DstVector[i] = icU16toF((icUInt16Number)hi[i]) * x;
          }
        }
      }
      else {
        for (i=0; i<nVectorSize; i++) {
          DstVector[i] = icU16toF((icUInt16Number)lo[i])*(1.0f-x) + icU16toF((icUInt16Number)hi[i])*x;
        }
      }
      break;
    case icSigUInt32ArrayType:
    case icSigUInt64ArrayType:
    default:
      return false;
  }
  return true;
}


/**
****************************************************************************
* Name: CIccTagNum::ValuePos
* 
* Purpose: Gets position of a value int the num array tag
* 
* Args: 
*  DstPos - position of val in array
*  val - value to look for in array.
*  bNoZero - flag indicating whether first entry is zero
*****************************************************************************
*/
template <class T, icTagTypeSignature Tsig>
bool CIccTagNum<T, Tsig>::ValuePos(icFloatNumber &DstPos, icFloatNumber val, bool &bNoZero) const
{
  if(val<0.0)
    return false;

  icFloatNumber nv = 0.0;
  icFloatNumber lv = 0.0;
  switch (Tsig) {
    case icSigUInt8ArrayType:
      lv = icU8toF((icUInt8Number)m_Num[0]);
      break;
    case icSigUInt16ArrayType:
      lv = icU16toF((icUInt16Number)m_Num[0]);
      break;
    case icSigUInt32ArrayType:
    case icSigUInt64ArrayType:
    default:
      return false;
  }
  bNoZero = (lv!=0.0);

  if (val<lv) {
    DstPos = val/lv - 1.0f;
    return true;
  }

  // A value equal to the first entry is at position 0. The search below finds
  // it only by interpolating towards the next entry, so a one-entry array
  // refused its own value (#3108) and a repeated first entry divided 0 by 0.
  if (val==lv) {
    DstPos = 0.0f;
    return true;
  }

  // CWE-400/CWE-834: m_nSize is bounded by the tag byte size in Read() and m_Num is
  // allocated to match; assert an explicit ceiling so a corrupted count can't drive
  // an unbounded search of the value array below.
  const icUInt32Number nMaxNumArrayEntries = 0xffffff;
  if (m_nSize > nMaxNumArrayEntries)
    return false;

  icUInt32Number i;
  for (i=1; i<m_nSize; i++, lv=nv) {
    switch (Tsig) {
      case icSigUInt8ArrayType:
        nv = icU8toF((icUInt8Number)m_Num[i]);
        break;
      case icSigUInt16ArrayType:
        nv = icU16toF((icUInt16Number)m_Num[i]);
        break;
      case icSigUInt32ArrayType:
      case icSigUInt64ArrayType:
      default:
        return false;
    }
    if (val<=nv) {
      DstPos = (val-lv)/(nv-lv) + i - 1.0f;
      return true;
    }
  }

  return false;
}

//Avoid casting warnings for 32 and 64 bit numbers
template <>
bool CIccTagNum<icUInt32Number, icSigUInt32ArrayType>::Interpolate(icFloatNumber * /* DstVector */, icFloatNumber /* pos */,
                                                                   icUInt32Number /* nVectorSize */, icFloatNumber * /* zeroVals */ ) const
{
  return false;
}
template <>
bool CIccTagNum<icUInt64Number, icSigUInt64ArrayType>::Interpolate(icFloatNumber * /* DstVector */, icFloatNumber /* pos */,
                                                                   icUInt32Number /* nVectorSize */, icFloatNumber * /* zeroVals */ ) const
{
  return false;
}

template <>
bool CIccTagNum<icUInt32Number, icSigUInt32ArrayType>::ValuePos(icFloatNumber& /* DstPos */, icFloatNumber /* val */, bool & /* bNoZero */ ) const
{
  return false;
}
template <>
bool CIccTagNum<icUInt64Number, icSigUInt64ArrayType>::ValuePos(icFloatNumber& /* DstPos */, icFloatNumber /* val */, bool & /* bNoZero */ ) const
{
  return false;
}

//Make sure typedef classes get built
template class CIccTagNum<icUInt8Number, icSigUInt8ArrayType>;
template class CIccTagNum<icUInt16Number, icSigUInt16ArrayType>;
template class CIccTagNum<icUInt32Number, icSigUInt32ArrayType>;
template class CIccTagNum<icUInt64Number, icSigUInt64ArrayType>;


/**
 ****************************************************************************
 * Name: CIccTagFloatNum::CIccTagFloatNum
 * 
 * Purpose: Constructor
 * 
 * Args:
 *  nSize = number of data entries
 *****************************************************************************
 */
template <class T, icTagTypeSignature Tsig>
CIccTagFloatNum<T, Tsig>::CIccTagFloatNum(int nSize/*=1*/)
{
  m_nSize = nSize < 1 ? 1 : nSize;
  m_Num = (T*)calloc(m_nSize, sizeof(T));
  if (!m_Num)
    m_nSize = 0;
}


/**
 ****************************************************************************
 * Name: CIccTagFloatNum::CIccTagFloatNum
 * 
 * Purpose: Copy Constructor
 *
 * Args:
 *  ITNum = The CIccTagNum object to be copied
 *****************************************************************************
 */
template <class T, icTagTypeSignature Tsig>
CIccTagFloatNum<T, Tsig>::CIccTagFloatNum(const CIccTagFloatNum<T, Tsig> &ITNum)
{
  m_nSize = ITNum.m_nSize;

  m_Num = (T*)calloc(m_nSize, sizeof(T));
  if (m_Num)
    memcpy(m_Num, ITNum.m_Num, m_nSize * sizeof(T));
  else
    m_nSize = 0;
}


/**
 ****************************************************************************
 * Name: CIccTagFloatNum::operator=
 * 
 * Purpose: Copy Operator
 *
 * Args:
 *  ITNum = The CIccTagNum object to be copied
 *****************************************************************************
 */
template <class T, icTagTypeSignature Tsig>
CIccTagFloatNum<T, Tsig> &CIccTagFloatNum<T, Tsig>::operator=(const CIccTagFloatNum<T, Tsig> &ITNum)
{
  if (&ITNum == this)
    return *this;

  m_nSize = ITNum.m_nSize;

  m_Num = (T*)calloc(m_nSize, sizeof(T));
  if (m_Num)
    memcpy(m_Num, ITNum.m_Num, m_nSize * sizeof(T));
  else
    m_nSize = 0;

  return *this;
}



/**
 ****************************************************************************
 * Name: CIccTagFloatNum::~CIccTagFloatNum
 * 
 * Purpose: Destructor
 * 
 *****************************************************************************
 */
template <class T, icTagTypeSignature Tsig>
CIccTagFloatNum<T, Tsig>::~CIccTagFloatNum()
{
  free(m_Num);
}

/**
 ****************************************************************************
 * Name: CIccTagFloatNum::GetClassName
 * 
 * Purpose: Returns the tag type class name
 * 
 *****************************************************************************
 */
template <class T, icTagTypeSignature Tsig>
const icChar *CIccTagFloatNum<T, Tsig>::GetClassName() const
{
  if (Tsig==icSigFloat16ArrayType)
    return "CIccFloat16";
  if (Tsig==icSigFloat32ArrayType)
    return "CIccFloat32";
  else if (Tsig==icSigFloat64ArrayType)
    return "CIccFloat64";
  else
    return "CIccTagFloatNum<>";
}


/**
 ****************************************************************************
 * Name: CIccTagFloatNum::Read
 * 
 * Purpose: Read in the tag contents into a data block
 * 
 * Args:
 *  size - # of bytes in tag,
 *  pIO - IO object to read tag from
 * 
 * Return: 
 *  true = successful, false = failure
 *****************************************************************************
 */
template <class T, icTagTypeSignature Tsig>
bool CIccTagFloatNum<T, Tsig>::Read(icUInt32Number size, CIccIO *pIO)
{
  icTagTypeSignature sig;

  if (Tsig==icSigFloat16ArrayType) {
    if (sizeof(icTagTypeSignature) + 
        sizeof(icUInt32Number) + 
        sizeof(icFloat16Number) > size)
      return false;
  }
  else {
    if (sizeof(icTagTypeSignature) + 
        sizeof(icUInt32Number) + 
        sizeof(T) > size)
      return false;
  }

  if (!pIO) {
    return false;
  }

  if (!pIO->Read32(&sig))
    return false;

  if (!pIO->Read32(&m_nReserved))
    return false;

  if (Tsig==icSigFloat16ArrayType) {
    icUInt32Number nSize=((size-2*sizeof(icUInt32Number)) / sizeof(icFloat16Number));

    if (!SetSize(nSize))
      return false;

    if (pIO->ReadFloat16Float(&m_Num[0], nSize) != nSize)
      return false;
  }
  else if (Tsig==icSigFloat32ArrayType) {
    icUInt32Number nSize=((size-2*sizeof(icUInt32Number)) / sizeof(icFloat32Number));

    if (!SetSize(nSize))
      return false;

    if (pIO->Read32(m_Num, nSize) != nSize )
      return false;
  }
  else if (Tsig==icSigFloat64ArrayType) {
    icUInt32Number nSize=((size-2*sizeof(icUInt32Number)) / sizeof(icFloat64Number));

    if (!SetSize(nSize))
      return false;

    if (pIO->Read64(m_Num, nSize) != nSize )
      return false;
  }
  else
    return false;

  return true;
}


/**
 ****************************************************************************
 * Name: CIccTagFloatNum::Write
 * 
 * Purpose: Write the tag to a file
 * 
 * Args: 
 *  pIO - The IO object to write tag to.
 * 
 * Return: 
 *  true = succesful, false = failure
 *****************************************************************************
 */
template <class T, icTagTypeSignature Tsig>
bool CIccTagFloatNum<T, Tsig>::Write(CIccIO *pIO)
{
  icTagTypeSignature sig = GetType();

  if (!pIO)
   return false;

  if (!pIO->Write32(&sig))
   return false;

  if (!pIO->Write32(&m_nReserved))
    return false;

  if (Tsig==icSigFloat16ArrayType) {
    if (pIO->WriteFloat16Float(m_Num, m_nSize) != m_nSize)
      return false;
  }
  else if (Tsig == icSigFloat32ArrayType) {
    if (pIO->Write32(m_Num, m_nSize) != m_nSize)
      return false;
  }
  else if (Tsig == icSigFloat64ArrayType) {
    if (pIO->Write64(m_Num, m_nSize) != m_nSize)
      return false;
  }
  else
    return false;

  return true;
}


/**
 ****************************************************************************
 * Name: CIccTagFloatNum::Describe
 * 
 * Purpose: Dump data associated with the tag to a string
 * 
 * Args: 
 *  sDescription - string to concatenate tag dump to
 *****************************************************************************
 */
template <class T, icTagTypeSignature Tsig>
void CIccTagFloatNum<T, Tsig>::Describe(std::string &sDescription, int /* nVerboseness */)
{
  const size_t bufSize = 128;
  icChar buf[bufSize] = {0};

  if (m_nSize == 1 ) {
    switch (sizeof(T)) {
      case 4:
        snprintf(buf, bufSize, "Value = %.8f\n", m_Num[0]);
        break;
      case 8:
        snprintf(buf, bufSize, "Value = %.16f\n", m_Num[0]);
        break;
      default:
        snprintf(buf, bufSize, "Value = %.f\n", m_Num[0]);
        break;
    }
    sDescription += buf;
  }
  else {
    icUInt32Number i, n;
    sDescription.reserve(sDescription.size() + m_nSize*79);

    snprintf(buf, bufSize, "Begin_Value_Array[%u]\n", (unsigned int) m_nSize);
    sDescription += buf;

    if (sizeof(T)!=8)
      n=8;
    else
      n=4;

    // CWE-400/CWE-834: m_nSize is derived from the tag byte size in Read() and the
    // m_Num array is allocated to match; assert an explicit ceiling so a corrupted
    // count can't drive an unbounded describe walk over the value array.
    const icUInt32Number nMaxNumArrayEntries = 0xffffff;
    if (m_nSize > nMaxNumArrayEntries)
      return;

    for (i=0; i<m_nSize; i++) {
      if (i&& !(i%n))
        sDescription += "\n";
       
      switch (sizeof(T)) {
      case 4:
        snprintf(buf, bufSize, " %.8f", m_Num[i]);
        break;
      case 8:
        snprintf(buf, bufSize, " %.16f", m_Num[i]);
        break;
      default:
        snprintf(buf, bufSize, " %f", m_Num[i]);
      }
      sDescription += buf;
    }
    if ((i%n)!=1)
      sDescription += "\n";
    sDescription += "End_Value_Array\n";
  }
}


/**
 ****************************************************************************
 * Name: CIccTagFloatNum::SetSize
 * 
 * Purpose: Sets the size of the data array.
 * 
 * Args: 
 *  nSize - number of data entries,
 *  bZeroNew - flag to zero newly formed values
 *****************************************************************************
 */
template <class T, icTagTypeSignature Tsig>
bool  CIccTagFloatNum<T, Tsig>::SetSize(icUInt32Number nSize, bool bZeroNew/*=true*/)
{
  if (nSize==m_nSize)
    return true;

  m_Num = (T*)icRealloc(m_Num, nSize*sizeof(T));
  if (!m_Num) {
    m_nSize = 0;
    return false;
  }

  if (bZeroNew && m_nSize < nSize) {
    memset(&m_Num[m_nSize], 0, (nSize-m_nSize)*sizeof(T));
  }
  m_nSize = nSize;

  return true;
}

/**
****************************************************************************
* Name: CIccTagFloatNum::GetValues
* 
* Purpose: Gets values from the num array tag as floating point numbers
* 
* Args: 
*  nSize - number of data entries,
*  bZeroNew - flag to zero newly formed values
*****************************************************************************
*/
template <class T, icTagTypeSignature Tsig>
bool CIccTagFloatNum<T, Tsig>::GetValues(icFloatNumber *DstVector, icUInt32Number nStart, icUInt32Number nVectorSize) const
{
  // CWE-125: bound the SOURCE read as well as the destination length. The original
  // check guarded only nVectorSize (the output write below), so a non-zero nStart let
  // m_Num[i+nStart] read past the end of the array when nStart+nVectorSize > m_nSize
  // (e.g. CIccArrayNamedColor::FindPcsColor passes a fixed nVectorSize=3 while nStart
  // steps by the device-sample count, over-reading on <3-channel device data).
  // Written nStart > m_nSize - nVectorSize rather than nStart+nVectorSize > m_nSize so
  // the sum cannot wrap (both operands are icUInt32Number); nVectorSize > m_nSize is
  // tested first so the subtraction never underflows.
  if (nVectorSize > m_nSize || nStart > m_nSize - nVectorSize)
    return false;

  icUInt32Number i;

  for (i=0; i<nVectorSize; i++) {   // always used the vector size passed in, so we don't overrun an output array
    DstVector[i] = (icFloatNumber)m_Num[i+nStart];
  }
  return true;
}


/**
****************************************************************************
* Name: CIccTagFloatNum::Interpolate
* 
* Purpose: Gets values from the num array tag as floating point numbers
* 
* Args: 
*  nSize - number of data entries,
*  bZeroNew - flag to zero newly formed values
*****************************************************************************
*/
template <class T, icTagTypeSignature Tsig>
icValidateStatus CIccTagFloatNum<T, Tsig>::Validate(std::string sigPath, std::string &sReport, const CIccProfile* pProfile) const
{
  icValidateStatus rv = icValidateOK;
  //Check # of channels 
  if (icGetFirstSigPathSig(sigPath) == icSigMultiplexDefaultValuesTag && 
    pProfile &&
    m_nSize != icGetMultiplexColorSpaceSamples(pProfile->m_Header.mcs)) {
      CIccInfo Info;
      std::string sSigPathName = Info.GetSigPathName(sigPath);

      sReport += icMsgValidateCriticalError;
      sReport += sSigPathName;
      sReport += " - Number of multiplex default values does not match MCS in header.\n";
      rv = icMaxStatus(rv, icValidateCriticalError);
  }

  rv = icMaxStatus(rv, CIccTagNumArray::Validate(sigPath, sReport, pProfile));

  return rv;
}



/**
****************************************************************************
* Name: CIccTagFloatNum::Interpolate
* 
* Purpose: Gets values from the num array tag as floating point numbers
* 
* Args: 
*  nSize - number of data entries,
*  bZeroNew - flag to zero newly formed values
*****************************************************************************
*/
template <class T, icTagTypeSignature Tsig>
bool CIccTagFloatNum<T, Tsig>::Interpolate(icFloatNumber *DstVector, icFloatNumber pos,
                                      icUInt32Number nVectorSize, icFloatNumber *zeroVals) const
{
  if (nVectorSize == 0 || m_nSize == 0)
    return false;

  icUInt32Number nVector = m_nSize / nVectorSize;
  if (!nVector)
    return false;

  if (zeroVals)
    nVector ++;
  else if (nVector<=1)
    return false;

  if (pos<0.0)
    pos=0.0;
  if (pos>1.0)
    pos=1.0;
  if (std::isnan(pos))
    pos=0.0;

  icFloatNumber fpos = (icFloatNumber)(nVector-1) * pos;
  icUInt32Number iPos = (icUInt32Number)fpos;
  icFloatNumber x = fpos - iPos;
  icFloatNumber invx = (1.0f - x);

  if (iPos == nVector-1) {
    iPos--;
    x = (icFloatNumber)1.0f;
    invx = (icFloatNumber)0.0f;
  }

  T *lo, *hi;

  if (zeroVals) {
    if (!iPos) {
      lo = NULL;
      hi = m_Num;
    }
    else {
      lo = &m_Num[(iPos-1)*nVectorSize];
      hi = &lo[nVectorSize];
    }
  }
  else {
    lo = &m_Num[iPos*nVectorSize];
    hi = &lo[nVectorSize];
  }

  icUInt32Number i;

  if (!lo) {
    if (zeroVals) {
      for (i = 0; i < nVectorSize; i++) {
        DstVector[i] = (icFloatNumber)((double)zeroVals[i] * (double)invx + (double)hi[i] * (double)x);
      }
    }
    else {
      for (i = 0; i < nVectorSize; i++) {
        DstVector[i] = (icFloatNumber)(hi[i] * x);
      }
    }
  }
  else {
    for (i=0; i<nVectorSize; i++) {
      DstVector[i] = (icFloatNumber)((double)lo[i] * (double)invx + (double)hi[i] * (double)x);
    }
  }
  return true;
}


/**
****************************************************************************
* Name: CIccTagFloatNum::ValuePos
* 
* Purpose: Gets position of a value int the num array tag
* 
* Args: 
*  DstPos - position of val in array
*  val - value to look for in array.
*  bNoZero - flag indicating whether first entry is zero
*****************************************************************************
*/
template <class T, icTagTypeSignature Tsig>
bool CIccTagFloatNum<T, Tsig>::ValuePos(icFloatNumber &DstPos, icFloatNumber val, bool &bNoZero) const
{
  if(val<0.0)
    return false;

  icFloatNumber nv = 0.0;
  icFloatNumber lv = 0.0;
  
  lv = (icFloatNumber)m_Num[0];

  bNoZero = (lv!=0.0);

  if (val<lv) {
    DstPos = val/lv - 1.0f;
    return true;
  }

  // A value equal to the first entry is at position 0. The search below finds
  // it only by interpolating towards the next entry, so a one-entry array
  // refused its own value (#3108) and a repeated first entry divided 0 by 0.
  if (val==lv) {
    DstPos = 0.0f;
    return true;
  }

  // CWE-400/CWE-834: m_nSize is bounded by the tag byte size in Read() and m_Num is
  // allocated to match; assert an explicit ceiling so a corrupted count can't drive
  // an unbounded search of the value array below.
  const icUInt32Number nMaxNumArrayEntries = 0xffffff;
  if (m_nSize > nMaxNumArrayEntries)
    return false;

  icUInt32Number i;
  for (i=1; i<m_nSize; i++, lv=nv) {
    nv = (icFloatNumber)m_Num[i];

    if (val<=nv) {
      DstPos = (val-lv)/(nv-lv) + i - 1.0f;
      return true;
    }
  }

  return false;
}


//Make sure typedef classes get built
template class CIccTagFloatNum<icFloat32Number, icSigFloat16ArrayType>;
template class CIccTagFloatNum<icFloat32Number, icSigFloat32ArrayType>;
template class CIccTagFloatNum<icFloat64Number, icSigFloat64ArrayType>;

/**
 ****************************************************************************
 * Name: CIccTagMeasurement::CIccTagMeasurement
 * 
 * Purpose: Constructor
 * 
 *****************************************************************************
 */
CIccTagMeasurement::CIccTagMeasurement()
{
  memset(&m_Data, 0, sizeof(m_Data));
  m_nMeasurementCondition = 0;
}


/**
 ****************************************************************************
 * Name: CIccTagMeasurement::CIccTagMeasurement
 * 
 * Purpose: Copy Constructor
 *
 * Args:
 *  ITM = The CIccTagMeasurement object to be copied
 *****************************************************************************
 */
CIccTagMeasurement::CIccTagMeasurement(const CIccTagMeasurement &ITM)
{
  memcpy(&m_Data, &ITM.m_Data, sizeof(m_Data));
  m_nMeasurementCondition = ITM.m_nMeasurementCondition;
}


/**
 ****************************************************************************
 * Name: CIccTagMeasurement::operator=
 * 
 * Purpose: Copy Operator
 *
 * Args:
 *  MeasTag = The CIccTagMeasurement object to be copied
 *****************************************************************************
 */
CIccTagMeasurement &CIccTagMeasurement::operator=(const CIccTagMeasurement &MeasTag)
{
  if (&MeasTag == this)
    return *this;

  memcpy(&m_Data, &MeasTag.m_Data, sizeof(m_Data));
  m_nMeasurementCondition = MeasTag.m_nMeasurementCondition;

  return *this;
}



/**
 ****************************************************************************
 * Name: CIccTagMeasurement::~CIccTagMeasurement
 * 
 * Purpose: Destructor
 * 
 *****************************************************************************
 */
CIccTagMeasurement::~CIccTagMeasurement()
{
}


/**
 ****************************************************************************
 * Name: CIccTagMeasurement::Read
 * 
 * Purpose: Read in the tag contents into a data block
 * 
 * Args:
 *  size - # of bytes in tag,
 *  pIO - IO object to read tag from
 * 
 * Return: 
 *  true = successful, false = failure
 *****************************************************************************
 */
bool CIccTagMeasurement::Read(icUInt32Number size, CIccIO *pIO)
{
  icTagTypeSignature sig;

  if (sizeof(icTagTypeSignature) + 
      sizeof(icUInt32Number) + 
      sizeof(m_Data) > size)
    return false;

  if (!pIO) {
    return false;
  }

  if (!pIO->Read32(&sig))
    return false;

  if (!pIO->Read32(&m_nReserved))
    return false;

  icUInt32Number nSize=sizeof(m_Data)/sizeof(icUInt32Number);

  if (pIO->Read32(&m_Data,nSize) != nSize)
    return false;

  // ICC.2 Table 56: bytes 36-39 are an optional measurement condition, and a
  // 36-byte tag has none.
  m_nMeasurementCondition = 0;
  if (size >= sizeof(icTagTypeSignature) + sizeof(icUInt32Number) + sizeof(m_Data) + sizeof(icUInt32Number)) {
    if (!pIO->Read32(&m_nMeasurementCondition))
      return false;
  }

  return true;
}


/**
 ****************************************************************************
 * Name: CIccTagMeasurement::Write
 * 
 * Purpose: Write the tag to a file
 * 
 * Args: 
 *  pIO - The IO object to write tag to.
 * 
 * Return: 
 *  true = succesful, false = failure
 *****************************************************************************
 */
bool CIccTagMeasurement::Write(CIccIO *pIO)
{
  icTagTypeSignature sig = GetType();

  if (!pIO)
   return false;

  if (!pIO->Write32(&sig))
   return false;

  if (!pIO->Write32(&m_nReserved))
    return false;

  icUInt32Number nSize=sizeof(m_Data)/sizeof(icUInt32Number);

  if (pIO->Write32(&m_Data,nSize) != nSize)
    return false;

  // Written only when set, so a tag without one keeps the 36-byte ICC.1 layout.
  if (m_nMeasurementCondition && !pIO->Write32(&m_nMeasurementCondition))
    return false;

  return true;
}


/**
 ****************************************************************************
 * Name: CIccTagMeasurement::Describe
 * 
 * Purpose: Dump data associated with the tag to a string
 * 
 * Args: 
 *  sDescription - string to concatenate tag dump to
 *****************************************************************************
 */
void CIccTagMeasurement::Describe(std::string &sDescription, int /* nVerboseness */)
{
  CIccInfo Fmt;
  const size_t bufSize = 128;
  icChar buf[bufSize];

   sDescription += Fmt.GetStandardObserverName(m_Data.stdObserver); sDescription += "\n";
   snprintf(buf, bufSize, "Backing measurement: X=%.4lf, Y=%.4lf, Z=%.4lf\n",
           icFtoD(m_Data.backing.X),
           icFtoD(m_Data.backing.Y),
           icFtoD(m_Data.backing.Z)); 
   sDescription += buf;
   sDescription += Fmt.GetMeasurementGeometryName(m_Data.geometry); sDescription += "\n";
   sDescription += Fmt.GetMeasurementFlareName(m_Data.flare); sDescription += "\n";
   sDescription += Fmt.GetIlluminantName(m_Data.illuminant); sDescription += "\n";
   if (m_nMeasurementCondition) {
     if (m_nMeasurementCondition <= 4)
       snprintf(buf, bufSize, "Measurement condition: M%u\n", (unsigned int)(m_nMeasurementCondition - 1));
     else
       snprintf(buf, bufSize, "Measurement condition: unknown encoding %08Xh\n", (unsigned int)m_nMeasurementCondition);
     sDescription += buf;
   }
}


/**
******************************************************************************
* Name: CIccTagMeasurement::Validate
* 
* Purpose: Check tag data validity.
* 
* Args: 
*  sig = signature of tag being validated,
*  sReport = String to add report information to
* 
* Return: 
*  icValidateStatusOK if valid, or other error status.
******************************************************************************
*/
icValidateStatus CIccTagMeasurement::Validate(std::string sigPath, std::string &sReport, const CIccProfile* pProfile/*=NULL*/) const
{
  icValidateStatus rv = CIccTag::Validate(sigPath, sReport, pProfile);

  CIccInfo Info;
  std::string sSigPathName = Info.GetSigPathName(sigPath);

  switch(m_Data.stdObserver) {
  case icStdObsUnknown:
  case icStdObs1931TwoDegrees:
  case icStdObs1964TenDegrees:
    break;

  default:
    sReport += icMsgValidateNonCompliant;
    sReport += sSigPathName;
    sReport += " - Invalid standard observer encoding.\n";
    rv = icMaxStatus(rv, icValidateNonCompliant);
  }

  switch(m_Data.geometry) {
  case icGeometryUnknown:
  case icGeometry045or450:
  case icGeometry0dord0:
    break;

  default:
    sReport += icMsgValidateNonCompliant;
    sReport += sSigPathName;
    sReport += " - Invalid measurement geometry encoding.\n";
    rv = icMaxStatus(rv, icValidateNonCompliant);
  }

  // The measurementType tables give 100% as a reference, not a reserved
  // range above it. The 0..1 requirement in ICC.2 12.2.4.2.2 is for 'mflr'.
  if (m_Data.flare > icFlare100) {
    sReport += icMsgValidateWarning;
    sReport += sSigPathName;
    sReport += " - Measurement flare exceeds 100%.\n";
    rv = icMaxStatus(rv, icValidateWarning);
  }

  // ICC.2 Table 60 adds encodings 9h-16h to ICC.1's 0h-8h.
  bool bIcc2 = pProfile && pProfile->m_Header.version >= icVersionNumberV5;

  switch(m_Data.illuminant) {
  case icIlluminantUnknown:
  case icIlluminantD50:
  case icIlluminantD65:
  case icIlluminantD93:
  case icIlluminantF2:
  case icIlluminantD55:
  case icIlluminantA:
  case icIlluminantEquiPowerE:
  case icIlluminantF8:
    break;

  case icIlluminantBlackBody:
  case icIlluminantDaylight:
  case icIlluminantB:
  case icIlluminantC:
  case icIlluminantF1:
  case icIlluminantF3:
  case icIlluminantF4:
  case icIlluminantF5:
  case icIlluminantF6:
  case icIlluminantF7:
  case icIlluminantF9:
  case icIlluminantF10:
  case icIlluminantF11:
  case icIlluminantF12:
    if (bIcc2)
      break;
    sReport += icMsgValidateNonCompliant;
    sReport += sSigPathName;
    sReport += " - Standard illuminant encoding is defined by ICC.2 only.\n";
    rv = icMaxStatus(rv, icValidateNonCompliant);
    break;

  default:
    sReport += icMsgValidateNonCompliant;
    sReport += sSigPathName;
    sReport += " - Invalid standard illuminant encoding.\n";
    rv = icMaxStatus(rv, icValidateNonCompliant);
  }

  // ICC.2 Table 61: 0 unknown, 1-4 = M0-M3.  ICC.1 has no such field.
  if (m_nMeasurementCondition) {
    if (!bIcc2) {
      sReport += icMsgValidateNonCompliant;
      sReport += sSigPathName;
      sReport += " - Measurement condition is defined by ICC.2 only.\n";
      rv = icMaxStatus(rv, icValidateNonCompliant);
    }
    else if (m_nMeasurementCondition > 4) {
      sReport += icMsgValidateNonCompliant;
      sReport += sSigPathName;
      sReport += " - Invalid measurement condition encoding.\n";
      rv = icMaxStatus(rv, icValidateNonCompliant);
    }
  }

  return rv;
}


/**
 ****************************************************************************
 * Name: CIccLocalizedUnicode::CIccLocalizedUnicode
 * 
 * Purpose: Constructor
 * 
 *****************************************************************************
 */
CIccLocalizedUnicode::CIccLocalizedUnicode()
{
  m_pBuf = (icUInt16Number*)malloc(1*sizeof(icUInt16Number));
  if (m_pBuf)
    *m_pBuf = 0;

  m_nLength = 0;
  m_nLanguageCode = icLanguageCodeEnglish;
  m_nCountryCode = icCountryCodeUSA;
}


/**
 ****************************************************************************
 * Name: CIccLocalizedUnicode::CIccLocalizedUnicode
 * 
 * Purpose: Copy Constructor
 *
 * Args:
 *  ILU = The CIccLocalizedUnicode object to be copied
 *****************************************************************************
 */
CIccLocalizedUnicode::CIccLocalizedUnicode(const CIccLocalizedUnicode& ILU)
{
  m_nLength = ILU.GetLength();
  m_pBuf = (icUInt16Number*)malloc((m_nLength+2) * sizeof(icUInt16Number));
  if (m_pBuf) {
    if (m_nLength)
      memcpy(m_pBuf, ILU.GetBuf(), m_nLength*sizeof(icUInt16Number));
    m_pBuf[m_nLength] = 0;    // safety against malformed unicode
    m_pBuf[m_nLength+1] = 0;  // safety against malformed unicode
  }
  else
    m_nLength = 0;

  m_nLanguageCode = ILU.m_nLanguageCode;
  m_nCountryCode = ILU.m_nCountryCode;
}


/**
 ****************************************************************************
 * Name: CIccLocalizedUnicode::operator=
 * 
 * Purpose: Copy Operator
 *
 * Args:
 *  UnicodeText = The CIccLocalizedUnicode object to be copied
 *****************************************************************************
 */
CIccLocalizedUnicode &CIccLocalizedUnicode::operator=(const CIccLocalizedUnicode &UnicodeText)
{
  if (&UnicodeText == this)
    return *this;

  if (SetSize(UnicodeText.GetLength())) {
    memcpy(m_pBuf, UnicodeText.GetBuf(), m_nLength*sizeof(icUInt16Number));
  }
  m_nLanguageCode = UnicodeText.m_nLanguageCode;
  m_nCountryCode = UnicodeText.m_nCountryCode;

  return *this;
}


/**
 ****************************************************************************
 * Name: CIccLocalizedUnicode::~CIccLocalizedUnicode
 * 
 * Purpose: Destructor
 * 
 *****************************************************************************
 */
CIccLocalizedUnicode::~CIccLocalizedUnicode()
{
  free(m_pBuf);
}

static bool icIsValidUtf16(const icUInt16Number *pBuf, icUInt32Number nLength)
{
  if (!pBuf && nLength)
    return false;

  for (icUInt32Number i=0; i<nLength; i++) {
    icUInt16Number ch = pBuf[i];

    if (ch >= 0xD800 && ch <= 0xDBFF) {
      if (i + 1 >= nLength)
        return false;
      icUInt16Number low = pBuf[i + 1];
      if (low < 0xDC00 || low > 0xDFFF)
        return false;
      i++;
    }
    else if (ch >= 0xDC00 && ch <= 0xDFFF) {
      return false;
    }
  }

  return true;
}

static void icAppendUtf8Byte(std::string &sText, icUInt32Number nByte)
{
  sText.push_back(static_cast<char>(nByte & 0xffu));
}

/**
 ****************************************************************************
 * Name: CIccLocalizedUnicode::GetUtf8Size
 * 
 * Purpose: Returns the size of the ANSI data buffer
 *
 *****************************************************************************
 */
icUInt32Number CIccLocalizedUnicode::GetUtf8Size()
{
  std::string str;
  GetText(str);

  return (icUInt32Number)str.size()+1;
}

/**
 ****************************************************************************
 * Name: CIccLocalizedUnicode::GetUtf8
 * 
 * Purpose: Extracts the ANSI data buffer (from UTF-16BE)
 *
 * Args:
 *  szBuf = pointer where the returned string buffer is to be stored
 *  nBufSize = size of the buffer to be extracted
 *
 * Return:
 *  Pointer to the ANSI data string
 *****************************************************************************
 */
const icChar *CIccLocalizedUnicode::GetUtf8(icChar *szBuf, icUInt32Number nBufSize)
{
  if (!szBuf || !nBufSize)
    return NULL;

  std::string str;
  GetText(str);

  if (nBufSize - 1 < str.size()) {
    memcpy(szBuf, str.c_str(), nBufSize - 1);
    szBuf[nBufSize - 1] = 0;
  }
  else {
    strcpy(szBuf, str.c_str());
  }

  return szBuf;
}

/**
****************************************************************************
* Name: CIccLocalizedUnicode::GetText
*
* Purpose: Gets text as a UTF-8 string
*
* Args:
*  sText - string to put results in
*
*****************************************************************************
*/
bool CIccLocalizedUnicode::GetText(std::string &sText)
{
  sText.clear();

  if (!m_pBuf)
    return m_nLength == 0;

  icUInt16Number* str = m_pBuf;
  icUInt16Number *str_end = m_pBuf + m_nLength;
  while (str < str_end) {
    icUInt32Number code32 = 0x0;

    //UTF-16 to UTF-32

    if (*str <= 0xD7FF || *str >= 0xE000) {
      code32 = *str;
      str++;
    }
    else if (*str <= 0xDBFF) {
      if (str + 1 >= str_end || str[1] < 0xDC00 || str[1] > 0xDFFF) {
        sText.clear();
        return false;
      }
      icUInt32Number high = (*str - 0xD800) * 0x400u;
      icUInt32Number low = str[1] - 0xDC00u;
      code32 = (low | high) + 0x10000;
      str += 2;
    }
    else {  //range dc00-dfff should only occur after a d800-dbfff
      sText.clear();
      return false;
    }

    //UTF-32 to UTF-8 -------

    if (code32 <= 0x007F) {
      icAppendUtf8Byte(sText, code32);
    }
    else if (code32 <= 0x07FF) {
      icAppendUtf8Byte(sText, ((code32 >> 6) & 0x1F) | 0xC0);
      icAppendUtf8Byte(sText, (code32 & 0x3F) | 0x80);
    }
    else if (code32 <= 0xFFFF) {
      icAppendUtf8Byte(sText, ((code32 >> 12) & 0x0F) | 0xE0);
      icAppendUtf8Byte(sText, ((code32 >> 6) & 0x3F) | 0x80);
      icAppendUtf8Byte(sText, (code32 & 0x3F) | 0x80);
    }
    else if (code32 <= 0x10FFFF) {
      icAppendUtf8Byte(sText, ((code32 >> 18) & 0x07) | 0xF0);
      icAppendUtf8Byte(sText, ((code32 >> 12) & 0x3F) | 0x80);
      icAppendUtf8Byte(sText, ((code32 >> 6) & 0x3F) | 0x80);
      icAppendUtf8Byte(sText, (code32 & 0x3F) | 0x80);
    }
  }

  return true;
}


/**
 ****************************************************************************
 * Name: CIccLocalizedUnicode::SetSize
 * 
 * Purpose: Sets the size of the string buffer.
 * 
 * Args: 
 *  nSize - length of the string
 *
 *****************************************************************************
 */
bool CIccLocalizedUnicode::SetSize(icUInt32Number nSize)
{
  if (nSize == m_nLength)
    return true;

  // Refuse pathologically large sizes. An ICC profile can never
  // legitimately require more than 16M UTF-16 code units in a single
  // localised record. Capping here also prevents the (nSize+2)*2
  // multiplication from wrapping u32 (which on the old code path
  // fed icRealloc a tiny allocation, then m_pBuf[nSize]=0 wrote far
  // past the end of the returned buffer).
  static const icUInt32Number kMaxUnicodeChars = 16u * 1024u * 1024u;
  if (nSize > kMaxUnicodeChars) {
    return false;
  }

  // Do the size math in 64-bit defensively, even with the cap above.
  size_t nBytes = (static_cast<size_t>(nSize) + 2u) * sizeof(icUInt16Number);
  m_pBuf = (icUInt16Number*)icRealloc(m_pBuf, nBytes);
  if (!m_pBuf) {
    m_nLength = 0;
    return false;
  }

  m_nLength = nSize;

  m_pBuf[nSize]=0;      // safety against malformed unicode
  m_pBuf[nSize+1]=0;    // safety against malformed unicode

  return true;
}

/**
 ****************************************************************************
 * Name: CIccLocalizedUnicode::SetText
 * 
 * Purpose: Allows text data associated with the tag to be set.
 * 
 * Args: 
 *  szText = zero terminated utf8 string to put in tag,
 *  nLanguageCode = the language code type as defined by icLanguageCode,
 *  nRegionCode = the region code type as defined by icCountryCode
 *****************************************************************************
 */
bool CIccLocalizedUnicode::SetText(const icChar *szText,
                                   icLanguageCode nLanguageCode/* = icLanguageCodeEnglish*/,
                                   icCountryCode nRegionCode/* = icCountryCodeUSA*/)
{
  if (!szText)
    szText = "";

  //first convert utf8 to unicode
  std::vector<unsigned long> unicode;
  size_t i = 0;
  while (szText[i])
  {
    unsigned long uni;
    size_t todo;
    unsigned char ch = static_cast<unsigned char>(szText[i++]);
    if (ch <= 0x7F)
    {
      uni = ch;
      todo = 0;
    }
    else if (ch <= 0xBF)
    {
      //not a UTF-8 string so use question mark
      uni = '?';
      todo = 0;
    }
    else if (ch <= 0xDF)
    {
      uni = ch & 0x1F;
      todo = 1;
    }
    else if (ch <= 0xEF)
    {
      uni = ch & 0x0F;
      todo = 2;
    }
    else if (ch <= 0xF7)
    {
      uni = ch & 0x07;
      todo = 3;
    }
    else
    {
      //not a UTF-8 string so use question mark
      uni = '?';
      todo = 0;;
    }
    for (size_t j = 0; j < todo; ++j)
    {
      if (!szText[i]) {
        uni = '?';
        break;
      }
      else {
        unsigned char ch2 = static_cast<unsigned char>(szText[i]);
        if (ch2 < 0x80 || ch2 > 0xBF) {
          //not a UTF-8 string so use question mark
          uni = '?';
          break;
        }
        else {
          i++;
          uni <<= 6;
          uni += ch2 & 0x3F;
        }
      }
    }
    if (uni >= 0xD800 && uni <= 0xDFFF) {
      //not a UTF-8 string so use question mark
      uni = '?';
    }
    else if (uni > 0x10FFFF) {
      //not a UTF-8 string so use question mark
      uni = '?';
    }
    unicode.push_back(uni);
  }

  //now convert unicode to utf16
  std::vector<unsigned short> utf16;
  for (i = 0; i < unicode.size(); ++i)
  {
    unsigned long uni = unicode[i];
    if (uni <= 0xFFFF)
    {
      utf16.push_back((unsigned short)uni);
    }
    else
    {
      uni -= 0x10000;
      utf16.push_back((unsigned short)((uni >> 10) + 0xD800));
      utf16.push_back((unsigned short)((uni & 0x3FF) + 0xDC00));
    }
  }

  icUInt16Number *pBuf;

  size_t len = utf16.size();
  if (len > (size_t)((icUInt32Number)-1))
    return false;

  if (!SetSize((icUInt32Number)len))
    return false;
  
  pBuf = m_pBuf;
  for (i=0; i<len; i++) {
    *pBuf++ = utf16[i];
  }
  *pBuf = 0;

  m_nLanguageCode = nLanguageCode;
  m_nCountryCode = nRegionCode;

  return true;
}

/**
 ****************************************************************************
 * Name: CIccLocalizedUnicode::SetText
 * 
 * Purpose: Allows text data associated with the tag to be set.
 * 
 * Args: 
 *  sszUnicode16Text = Unicode16 text to be set,
 *  nLanguageCode = the language code type as defined by icLanguageCode,
 *  nRegionCode = the region code type as defined by icCountryCode
 *****************************************************************************
 */
bool CIccLocalizedUnicode::SetText(const icUInt16Number *sszUnicode16Text,
                                   icLanguageCode nLanguageCode/* = icLanguageCodeEnglish*/,
                                   icCountryCode nRegionCode/* = icCountryCodeUSA*/)
{
  icUInt16Number empty[1] = { 0 };
  if (!sszUnicode16Text)
    sszUnicode16Text = &empty[0];

  const icUInt16Number *pBuf=sszUnicode16Text;
  icUInt32Number len;

  for (len=0; *pBuf; len++, pBuf++);

  return SetText(sszUnicode16Text, len, nLanguageCode, nRegionCode);
}

bool CIccLocalizedUnicode::SetText(const icUInt16Number *sszUnicode16Text,
                                   icUInt32Number nLength,
                                   icLanguageCode nLanguageCode/* = icLanguageCodeEnglish*/,
                                   icCountryCode nRegionCode/* = icCountryCodeUSA*/)
{
  if (!sszUnicode16Text && nLength)
    return false;

  if (sszUnicode16Text && !icIsValidUtf16(sszUnicode16Text, nLength))
    return false;

  if (!SetSize(nLength))
    return false;
  if (nLength)
    memcpy(m_pBuf, sszUnicode16Text, nLength*sizeof(icUInt16Number));

  m_nLanguageCode = nLanguageCode;
  m_nCountryCode = nRegionCode;

  return true;
}

/**
****************************************************************************
* Name: CIccLocalizedUnicode::SetText
* 
* Purpose: Allows text data associated with the tag to be set.
* 
* Args: 
*  sszUnicode32Text = Unicode32 text to be set,
*  nLanguageCode = the language code type as defined by icLanguageCode,
*  nRegionCode = the region code type as defined by icCountryCode
*****************************************************************************
*/
bool CIccLocalizedUnicode::SetText(const icUInt32Number *sszUnicode32Text,
                                   icLanguageCode nLanguageCode/* = icLanguageCodeEnglish*/,
                                   icCountryCode nRegionCode/* = icCountryCodeUSA*/)
{
  const icUInt32Number empty[1] = { 0 };
  if (!sszUnicode32Text)
    sszUnicode32Text = &empty[0];

  const icUInt32Number *pBuf=sszUnicode32Text;
  int len;

  for (len=0; *pBuf; len++, pBuf++);
  if (*pBuf)
    pBuf--;

  if (!SetSize(len*2))
    return false;

  const icUInt32Number *srcStart = sszUnicode32Text;
  icUInt16Number *dstStart = m_pBuf;
  icConvertUTF32toUTF16(&srcStart, &srcStart[len], &dstStart, &dstStart[len*2], lenientConversion);

  *dstStart=0;
  if (!SetSize((icUInt32Number)(dstStart - m_pBuf)))
    return false;

  m_nLanguageCode = nLanguageCode;
  m_nCountryCode = nRegionCode;

  return true;
}


/**
 ****************************************************************************
 * Name: CIccTagMultiLocalizedUnicode::CIccTagMultiLocalizedUnicode
 * 
 * Purpose: Constructor
 * 
 *****************************************************************************
 */
CIccTagMultiLocalizedUnicode::CIccTagMultiLocalizedUnicode()
{
  m_Strings = new(CIccMultiLocalizedUnicode);
}


/**
 ****************************************************************************
 * Name: CIccTagMultiLocalizedUnicode::CIccTagMultiLocalizedUnicode
 * 
 * Purpose: Copy Constructor
 *
 * Args:
 *  ITMLU = The CIccTagMultiLocalizedUnicode object to be copied
 *****************************************************************************
 */
CIccTagMultiLocalizedUnicode::CIccTagMultiLocalizedUnicode(const CIccTagMultiLocalizedUnicode& ITMLU)
{
  m_Strings = new(CIccMultiLocalizedUnicode);
  *m_Strings = *ITMLU.m_Strings;
}


/**
 ****************************************************************************
 * Name: CIccTagMultiLocalizedUnicode::operator=
 * 
 * Purpose: Copy Operator
 *
 * Args:
 *  MultiLocalizedTag = The CIccTagMultiLocalizedUnicode object to be copied
 *****************************************************************************
 */
CIccTagMultiLocalizedUnicode &CIccTagMultiLocalizedUnicode::operator=(const CIccTagMultiLocalizedUnicode &MultiLocalizedTag)
{
  if (&MultiLocalizedTag == this)
    return *this;

  m_Strings->clear();
  *m_Strings = *MultiLocalizedTag.m_Strings;

  return *this;
}


/**
 ****************************************************************************
 * Name: CIccTagMultiLocalizedUnicode::~CIccTagMultiLocalizedUnicode
 * 
 * Purpose: Destructor
 * 
 *****************************************************************************
 */
CIccTagMultiLocalizedUnicode::~CIccTagMultiLocalizedUnicode()
{
  delete m_Strings;
}


/**
 ****************************************************************************
 * Name: CIccTagMultiLocalizedUnicode::Read
 * 
 * Purpose: Read in the tag contents into a data block
 *
 * Since MultiLocalizedUnicode tags can be embedded in other tags
 * this function ensures that the current read pointer will be set to the
 * position just after the last name record.
 * 
 * Args:
 *  size - # of bytes in tag,
 *  pIO - IO object to read tag from
 * 
 * Return: 
 *  true = successful, false = failure
 *****************************************************************************
 */
bool CIccTagMultiLocalizedUnicode::Read(icUInt32Number size, CIccIO *pIO)
{
  icTagTypeSignature sig;
  icUInt32Number nNumRec, nRecSize;
  icLanguageCode nLanguageCode;
  icCountryCode nRegionCode;
  icUInt32Number nLength, nOffset, nNumChar;

  if (!m_Strings->empty())
    m_Strings->clear();

  if (sizeof(icTagTypeSignature) + 
      sizeof(icUInt32Number)*3 > size)
    return false;

  if (!pIO) {
    return false;
  }

  size_t nTagPos = pIO->Tell();
  
  if (!pIO->Read32(&sig) ||
      !pIO->Read32(&m_nReserved) ||
      !pIO->Read32(&nNumRec) ||
      !pIO->Read32(&nRecSize))
    return false;


  if (nRecSize!=12) { //Recognized version name records are 12 bytes each
    return false;
  }

  icUInt32Number i; 
  CIccLocalizedUnicode Unicode;

  // Hard-cap nNumRec so we neither loop forever nor overflow the bounds
  // arithmetic below. 65536 localized records is already well beyond any
  // plausible legitimate profile.
  if (nNumRec > 65536u)
    return false;

  icUInt64Number nStringDataStart =
      static_cast<icUInt64Number>(4u * sizeof(icUInt32Number)) +
      static_cast<icUInt64Number>(nNumRec) * nRecSize;
  if (nStringDataStart > size)
    return false;

  // ICC.1:2022 10.15 gives an mluc tag no length of its own, so where it ends
  // has to be worked out from its contents: after the record table, or after
  // the last string stored past it, whichever is later. A reader that embeds an
  // mluc (a profile sequence description) reads its next field from where this
  // one leaves the stream, so the end must be right. An empty string stores
  // nothing, so its record's offset does not count toward the end (#3168).
  icUInt32Number nLastPos = (icUInt32Number)nStringDataStart;
  icUInt64Number nStringBytes = 0;

  for (i=0; i<nNumRec; i++) {
    // 64-bit widened bounds check: 4*4 header + (i+1)*12 records.
    icUInt64Number headerAndRecords =
        static_cast<icUInt64Number>(4u * sizeof(icUInt32Number)) +
        (static_cast<icUInt64Number>(i) + 1u) * 12u;
    if (headerAndRecords > size)
      return false;

    pIO->Seek(nTagPos+4*sizeof(icUInt32Number) + i*12, icSeekSet);

    if (!pIO->Read16(&nLanguageCode) ||
        !pIO->Read16(&nRegionCode) ||
        !pIO->Read32(&nLength) ||
        !pIO->Read32(&nOffset))
      return false;

    if (nLength % sizeof(icUInt16Number))
      return false;

    if (nLength && static_cast<icUInt64Number>(nOffset) < nStringDataStart)
      return false;

    // 64-bit widened bounds check for the per-record string blob.
    if (static_cast<icUInt64Number>(nOffset) +
        static_cast<icUInt64Number>(nLength) > size)
      return false;

    //Find out position of the end of last named record
    if (nLength && nOffset+nLength > nLastPos)
      nLastPos = nOffset + nLength;

    // Records may share a string, as en/US and en/UK can, but each keeps a copy. Count
    // what goes beyond the extent of the strings toward the limit of the profile. That is
    // not the size, which in a profileSequenceDescType covers the rest of the tag.
    nStringBytes += nLength;
    if (nStringBytes > nLastPos && !CIccTagReadBudget::Charge(nLength))
      return false;

    nNumChar = nLength / sizeof(icUInt16Number);

    if (!Unicode.SetSize(nNumChar))
      return false;

    Unicode.m_nLanguageCode = nLanguageCode;
    Unicode.m_nCountryCode = nRegionCode;

    pIO->Seek(nTagPos+nOffset, icSeekSet);

    if (pIO->Read16(Unicode.GetBuf(), nNumChar) != nNumChar)
      return false;

    if (!icIsValidUtf16(Unicode.GetBuf(), Unicode.GetLength()))
      return false;

    m_Strings->push_back(Unicode);
  }

  CIccTagReadBudget::AddRecords(nNumRec);

  //Now seek past the last named record
  pIO->Seek(nTagPos+nLastPos, icSeekSet);

  return true;
}


/**
 ****************************************************************************
 * Name: CIccTagMultiLocalizedUnicode::Write
 * 
 * Purpose: Write the tag to a file
 * 
 * Args: 
 *  pIO - The IO object to write tag to.
 * 
 * Return: 
 *  true = succesful, false = failure
 *****************************************************************************
 */
bool CIccTagMultiLocalizedUnicode::Write(CIccIO *pIO)
{
  icTagTypeSignature sig = GetType();
  icUInt32Number nNumRec=(icUInt32Number)m_Strings->size(), nRecSize=12;
  icUInt32Number nLength;

  if (!pIO) {
    return false;
  }

  if (!pIO->Write32(&sig) ||
      !pIO->Write32(&m_nReserved) ||
      !pIO->Write32(&nNumRec) ||
      !pIO->Write32(&nRecSize))
    return false;


  icUInt32Number nPos = 4*sizeof(icUInt32Number) + nNumRec*12;

  CIccMultiLocalizedUnicode::iterator i;

  for (i=m_Strings->begin(); i!=m_Strings->end(); i++) {
    nLength = i->GetLength() * sizeof(icUInt16Number);

    if (!pIO->Write16(&i->m_nLanguageCode) ||
        !pIO->Write16(&i->m_nCountryCode) ||
        !pIO->Write32(&nLength) ||
        !pIO->Write32(&nPos))
      return false;
    nPos += nLength;
  }

  for (i=m_Strings->begin(); i!=m_Strings->end(); i++) {
    nLength = i->GetLength();

    if (nLength) {
      if (pIO->Write16(i->GetBuf(), nLength) != nLength)
        return false;
    }
  }

  return true;
}


/**
 ****************************************************************************
 * Name: CIccTagMultiLocalizedUnicode::Describe
 * 
 * Purpose: Dump data associated with the tag to a string
 * 
 * Args: 
 *  sDescription - string to concatenate tag dump to
 *****************************************************************************
 */
void CIccTagMultiLocalizedUnicode::Describe(std::string &sDescription, int /* nVerboseness */)
{
  const size_t szBufSize = 128;
  char szBuf[szBufSize];
  std::string utf8;
  CIccMultiLocalizedUnicode::iterator i;

  for (i=m_Strings->begin(); i!=m_Strings->end(); i++) {
    if (i!=m_Strings->begin())
      sDescription += "\n";

    // Bad ICCs can have unprintables...
    sDescription += "Language = ";
    icUInt8Number c0 = i->m_nLanguageCode >> 8;
    icUInt8Number c1 = i->m_nLanguageCode & 0x00FF;
    if (isprint(c0) && isprint(c1) && (c0 <= 126) && (c1 <= 126)) {
        snprintf(szBuf, szBufSize, "'%c%c'", c0, c1);
    }
    else {
      snprintf(szBuf, szBufSize, "'\?\?' (0x%04X)", i->m_nLanguageCode);
    }
    sDescription += szBuf;

    if (i->m_nCountryCode) {
        // Region Codes are optional according to ISO 
        sDescription += ", Region = ";
        c0 = i->m_nCountryCode >> 8;
        c1 = i->m_nCountryCode & 0x00FF;
        if (isprint(c0) && isprint(c1) && (c0 <= 126) && (c1 <= 126)) {
          snprintf(szBuf, szBufSize, "'%c%c'", c0, c1);
        }
        else {
          snprintf(szBuf, szBufSize, "'\?\?' (0x%04X)", i->m_nCountryCode);
        }
        sDescription += szBuf;
    }
    sDescription += "\n";

    i->GetText(utf8);
    sDescription += "\"";
    sDescription += utf8;
    sDescription += "\"\n";
  }
}


/**
******************************************************************************
* Name: CIccTagMultiLocalizedUnicode::Validate
* 
* Purpose: Check tag data validity.
* 
* Args: 
*  sig = signature of tag being validated,
*  sReport = String to add report information to
* 
* Return: 
*  icValidateStatusOK if valid, or other error status.
******************************************************************************
*/
icValidateStatus CIccTagMultiLocalizedUnicode::Validate(std::string sigPath, std::string &sReport, const CIccProfile* pProfile/*=NULL*/) const
{
  icValidateStatus rv = CIccTag::Validate(sigPath, sReport, pProfile);

  CIccInfo Info;
  std::string sSigPathName = Info.GetSigPathName(sigPath);

  if (!m_Strings->size()) {
    sReport += icMsgValidateWarning;
    sReport += sSigPathName;
    sReport += " - Empty tag!\n";
    rv = icMaxStatus(rv, icValidateWarning);
  }

  size_t recordNumber = 0;
  for (const auto &record : *m_Strings) {
    ++recordNumber;
    if (!icIsIsoLowerAlpha2(record.m_nLanguageCode)) {
      icAppendMlucIsoWarning(sReport, sSigPathName,
                             "Malformed ISO-639 language code",
                             record.m_nLanguageCode, record, recordNumber);
      rv = icMaxStatus(rv, icValidateWarning);
    }
    else if (!icIsKnownIso639Alpha2(record.m_nLanguageCode)) {
      icAppendMlucIsoWarning(sReport, sSigPathName,
                             "Unknown ISO-639 language code",
                             record.m_nLanguageCode, record, recordNumber);
      rv = icMaxStatus(rv, icValidateWarning);
    }

    if (const char *warning = icMlucCountryWarning(record.m_nCountryCode)) {
      icAppendMlucIsoWarning(sReport, sSigPathName, warning,
                             record.m_nCountryCode, record, recordNumber);
      rv = icMaxStatus(rv, icValidateWarning);
    }

    if (!icIsValidUtf16(record.GetBuf(), record.GetLength())) {
      sReport += icMsgValidateNonCompliant;
      sReport += sSigPathName;
      sReport += " - Invalid UTF-16 string data.\n";
      rv = icMaxStatus(rv, icValidateNonCompliant);
    }
  }

  return rv;
}

/**
****************************************************************************
* Name: refIccMAX::CIccTagMultiLocalizedUnicode::Find
* 
* Purpose: 
* 
* Args:
*  nLanguageCode
*  nRegionCode
*
* Return:
*  Pointer to CIccLocalizedUnicode object associated with the nLanguageCode
*  and nRegionCode or NULL if not found
*****************************************************************************
*/
CIccLocalizedUnicode *CIccTagMultiLocalizedUnicode::Find(icLanguageCode nLanguageCode /* = icLanguageCodeEnglish */,
                                                         icCountryCode nRegionCode /* = icCountryCodeUSA */)
{
  CIccMultiLocalizedUnicode::iterator i;

  for (i=m_Strings->begin(); i!=m_Strings->end(); i++) {
    if (i->m_nLanguageCode == nLanguageCode &&
      i->m_nCountryCode == nRegionCode) {
      return &(*i);
    }
  }

  return NULL;
}

/**
****************************************************************************
* Name: refIccMAX::CIccTagMultiLocalizedUnicode::SetText
* 
* Purpose: 
* 
* Args:
*  sszUnicodeText
*  nLanguageCode
*  RegionCode
*****************************************************************************
*/
void CIccTagMultiLocalizedUnicode::SetText(const icChar *szText, 
                                           icLanguageCode nLanguageCode /* = icLanguageCodeEnglish */,
                                           icCountryCode nRegionCode /* = icCountryCodeUSA */)
{
   CIccLocalizedUnicode *pText = Find(nLanguageCode, nRegionCode);

   if (!pText) {
     CIccLocalizedUnicode newText;
     newText.SetText(szText, nLanguageCode, nRegionCode);
     m_Strings->push_back(newText);
   }
   else {
     pText->SetText(szText, nLanguageCode, nRegionCode);
   }
}


/**
****************************************************************************
* Name: refIccMAX::CIccTagMultiLocalizedUnicode::SetText
* 
* Purpose: 
* 
* Args:
*  sszUnicodeText
*  nLanguageCode
*  RegionCode
*****************************************************************************
*/
bool CIccTagMultiLocalizedUnicode::SetText(const icUInt16Number *sszUnicode16Text,
                                           icLanguageCode nLanguageCode /* = icLanguageCodeEnglish */,
                                           icCountryCode nRegionCode /* = icCountryCodeUSA */)
{
  const icUInt16Number *pBuf = sszUnicode16Text;
  icUInt32Number len = 0;
  if (pBuf) {
    for (; *pBuf; len++, pBuf++);
  }
  return SetText(sszUnicode16Text, len, nLanguageCode, nRegionCode);
}

bool CIccTagMultiLocalizedUnicode::SetText(const icUInt16Number *sszUnicode16Text,
                                           icUInt32Number nLength,
                                           icLanguageCode nLanguageCode /* = icLanguageCodeEnglish */,
                                           icCountryCode nRegionCode /* = icCountryCodeUSA */)
{
  CIccLocalizedUnicode *pText = Find(nLanguageCode, nRegionCode);

  if (!pText) {
    CIccLocalizedUnicode newText;
    if (!newText.SetText(sszUnicode16Text, nLength, nLanguageCode, nRegionCode))
      return false;
    m_Strings->push_back(newText);
  }
  else {
    if (!pText->SetText(sszUnicode16Text, nLength, nLanguageCode, nRegionCode))
      return false;
  }
  return true;
}

/**
****************************************************************************
* Name: refIccMAX::CIccTagMultiLocalizedUnicode::SetText
* 
* Purpose: 
* 
* Args:
*  sszUnicodeText
*  nLanguageCode
*  RegionCode
*****************************************************************************
*/
void CIccTagMultiLocalizedUnicode::SetText(const icUInt32Number *sszUnicode32Text, 
                                           icLanguageCode nLanguageCode /* = icLanguageCodeEnglish */,
                                           icCountryCode nRegionCode /* = icCountryCodeUSA */)
{
  CIccLocalizedUnicode *pText = Find(nLanguageCode, nRegionCode);

  if (!pText) {
    CIccLocalizedUnicode newText;
    newText.SetText(sszUnicode32Text, nLanguageCode, nRegionCode);
    m_Strings->push_back(newText);
  }
  else {
    pText->SetText(sszUnicode32Text, nLanguageCode, nRegionCode);
  }
}

//
// MD: Moved Curve and LUT tags to IccTagLut.cpp (4-30-05)
//


/**
 ****************************************************************************
 * Name: CIccTagData::CIccTagData
 * 
 * Purpose: Constructor
 *
 * Args:
 *  nSize = number of data entries
 * 
 *****************************************************************************
 */
CIccTagData::CIccTagData(int nSize/*=1*/)
{
  // Clamp the signed argument, then allocate the clamped size.  The clamp used
  // to test the unsigned m_nSize, so a negative nSize skipped it and the
  // allocation failed, leaving an empty tag; and nSize 0 was recorded as 1
  // over a zero-byte allocation that Write() read one byte past (#2572).
  if (nSize < 1)
    nSize = 1;
  m_nSize = nSize;
  m_pData = (icUInt8Number*)calloc(m_nSize, sizeof(icUInt8Number));
  if (!m_pData)
    m_nSize = 0;
  m_nDataFlag = icAsciiData;
}


/**
 ****************************************************************************
 * Name: CIccTagData::CIccTagData
 * 
 * Purpose: Copy Constructor
 *
 * Args:
 *  ITD = The CIccTagData object to be copied
 *****************************************************************************
 */
CIccTagData::CIccTagData(const CIccTagData &ITD)
{
  m_nDataFlag = ITD.m_nDataFlag;
  m_nSize = ITD.m_nSize;

  m_pData = (icUInt8Number*)calloc(m_nSize, sizeof(icUInt8Number));
  if (m_pData)
    memcpy(m_pData, ITD.m_pData, sizeof(icUInt8Number)*m_nSize);
  else
    m_nSize = 0;
}


/**
 ****************************************************************************
 * Name: CIccTagData::operator=
 * 
 * Purpose: Copy Operator
 *
 * Args:
 *  DataTag = The CIccTagData object to be copied
 *****************************************************************************
 */
CIccTagData &CIccTagData::operator=(const CIccTagData &DataTag)
{
  if (&DataTag == this)
    return *this;

  m_nDataFlag = DataTag.m_nDataFlag;
  m_nSize = DataTag.m_nSize;

  free(m_pData);
  m_pData = (icUInt8Number*)calloc(m_nSize, sizeof(icUInt8Number));
  if (m_pData)
    memcpy(m_pData, DataTag.m_pData, sizeof(icUInt8Number)*m_nSize);
  else
    m_nSize = 0;

  return *this;
}


/**
 ****************************************************************************
 * Name: CIccTagData::~CIccTagData
 * 
 * Purpose: Destructor
 * 
 *****************************************************************************
 */
CIccTagData::~CIccTagData()
{
  free(m_pData);
}


/**
 ****************************************************************************
 * Name: CIccTagData::Read
 * 
 * Purpose: Read in the tag contents into a data block
 * 
 * Args:
 *  size - # of bytes in tag,
 *  pIO - IO object to read tag from
 * 
 * Return: 
 *  true = successful, false = failure
 *****************************************************************************
 */
bool CIccTagData::Read(icUInt32Number size, CIccIO *pIO)
{
  icTagTypeSignature sig;

  if (sizeof(icTagTypeSignature) + 
      sizeof(icUInt32Number) + 
      sizeof(icUInt32Number) +
      sizeof(icUInt8Number) > size)
    return false;

  if (!pIO) {
    return false;
  }

  if (!pIO->Read32(&sig))
    return false;

  if (!pIO->Read32(&m_nReserved))
    return false;

  if (!pIO->Read32(&m_nDataFlag))
    return false;

  icUInt32Number nNum = size-3*sizeof(icUInt32Number);

  if (!SetSize(nNum))
    return false;

  if (pIO->Read8(m_pData, nNum) != nNum)
    return false;

  if (IsTypeCompressed()) {
#ifdef ICC_USE_ZLIB
    // The on-disk payload of a compressed dataType tag (icCompressedData flag set)
    // is a zlib stream. Inflate it here so the in-memory m_pData holds the plaintext
    // the accessors (GetData/operator[]/Describe) expect; Write() re-deflates it
    // symmetrically. On a build without zlib the block is compiled out, so the raw
    // compressed bytes are left in m_pData and Write() re-emits them unchanged
    // (lossless pass-through rather than corrupting or dropping the tag).
    if (nNum) {
      z_stream zstr;
      memset(&zstr, 0, sizeof(zstr));

      if (inflateInit(&zstr) != Z_OK)
        return false;

      zstr.next_in = (Bytef*)m_pData;
      zstr.avail_in = nNum;

      // CWE-400: cap the inflated size so a small zlib "bomb" payload cannot drive an
      // unbounded allocation; mirrors the Describe() ceiling on tag data bytes.
      const icUInt32Number nMaxInflatedBytes = 0x10000000;
      icUtf8Vector out;
      icUtf8Vector buf(32768);
      int zstat;

      do {
        zstr.next_out = buf.data();
        zstr.avail_out = (uInt)buf.size();

        zstat = inflate(&zstr, Z_SYNC_FLUSH);

        if (zstat != Z_OK && zstat != Z_STREAM_END) {
          inflateEnd(&zstr);
          return false;
        }

        size_t n = buf.size() - zstr.avail_out;
        // Tags that overlap may each inflate that much. Count 1/64 of it toward the limit
        // of the profile, which has room for one such tag if little else counts.
        if (out.size() + n > nMaxInflatedBytes || !CIccTagReadBudget::Charge((icUInt32Number)n / 64)) {
          inflateEnd(&zstr);
          return false;
        }
        out.insert(out.end(), buf.begin(), buf.begin() + n);
      } while (zstat != Z_STREAM_END);

      inflateEnd(&zstr);

      // Replace the compressed bytes with the decompressed payload. Allocate at least
      // one byte so SetSize never hits a realloc-to-zero; m_nSize tracks the logical
      // length, which may legitimately be 0 for an empty tag.
      icUInt32Number nOut = (icUInt32Number)out.size();
      if (!SetSize(nOut ? nOut : 1, false))
        return false;
      if (nOut)
        memcpy(m_pData, &out[0], nOut);
      m_nSize = nOut;
      CIccTagReadBudget::AddWork(CIccTagReadBudget::Work(nOut));
    }
#endif
  }

  return true;
}


/**
 ****************************************************************************
 * Name: CIccTagData::Write
 * 
 * Purpose: Write the tag to a file
 * 
 * Args: 
 *  pIO - The IO object to write tag to.
 * 
 * Return: 
 *  true = succesful, false = failure
 *****************************************************************************
 */
bool CIccTagData::Write(CIccIO *pIO)
{
  icTagTypeSignature sig = GetType();

  if (!pIO)
   return false;

  if (!pIO->Write32(&sig))
   return false;

  if (!pIO->Write32(&m_nReserved))
    return false;

  if (!pIO->Write32(&m_nDataFlag))
    return false;

#ifdef ICC_USE_ZLIB
  if (IsTypeCompressed()) {
    // Symmetric with Read(): m_pData holds the plaintext, so deflate it back into the
    // zlib stream that belongs on disk for a compressed dataType tag. The enclosing
    // tag-directory writer sizes the tag from the bytes actually written here, so the
    // compressed length (!= m_nSize) is recorded correctly (same model as
    // CIccTagZipUtf8Text::Write).
    z_stream zstr;
    memset(&zstr, 0, sizeof(zstr));

    if (deflateInit(&zstr, Z_DEFAULT_COMPRESSION) != Z_OK)
      return false;

    zstr.next_in = (Bytef*)m_pData;
    zstr.avail_in = m_nSize;

    icUtf8Vector compress;
    icUtf8Vector buf(32768);
    int zstat;

    do {
      zstr.next_out = buf.data();
      zstr.avail_out = (uInt)buf.size();

      zstat = deflate(&zstr, Z_FINISH);

      if (zstat != Z_OK && zstat != Z_STREAM_END) {
        deflateEnd(&zstr);
        return false;
      }

      size_t n = buf.size() - zstr.avail_out;
      compress.insert(compress.end(), buf.begin(), buf.begin() + n);
    } while (zstat != Z_STREAM_END);

    deflateEnd(&zstr);

    size_t nCompSize = compress.size();
    if (nCompSize && pIO->Write8(&compress[0], nCompSize) != nCompSize)
      return false;

    return true;
  }
#endif

  // Uncompressed data, or a compressed tag on a non-zlib build where m_pData still
  // holds the original on-disk compressed bytes (lossless pass-through).
  if (pIO->Write8(m_pData, m_nSize) != m_nSize)
    return false;

  return true;
}


/**
 ****************************************************************************
 * Name: CIccTagData::Describe
 * 
 * Purpose: Dump data associated with the tag to a string
 * 
 * Args: 
 *  sDescription - string to concatenate tag dump to
 *****************************************************************************
 */
void CIccTagData::Describe(std::string &sDescription, int /* nVerboseness */)
{
  const size_t bufSize = 128;
  icChar buf[bufSize];

  // CWE-400/CWE-834: m_nSize is the data byte count derived from the tag byte size
  // in Read() and m_pData is allocated to match; assert an explicit ceiling so a
  // corrupted size can't drive either of the per-byte describe walks below
  // (Ascii and UTF-8 branches) past a sane limit.
  const icUInt32Number nMaxTagDataBytes = 0x10000000;
  if (m_nSize > nMaxTagDataBytes)
    return;

  sDescription = "\n";
  if (IsTypeCompressed())
    sDescription += "Compressed ";  // If data is compressed, prepend appropriate text

  // Each branch below must append (+=) rather than assign (=): assigning would
  // overwrite the leading newline and, more importantly, the "Compressed " marker
  // set just above, so a compressed data tag would never be labelled as such in
  // any dump. Keep the "\n"/"Compressed " prefix and add the data-kind label to it.
  if (m_nDataFlag == 0x01000000) {
    // Some Apple 'aapy' tags store 1 in little-endian order. The low
    // bits alone would mislabel the binary payload as ASCII (#3217).
    sDescription += "Binary data (apparent byte-swapped flag 0x01000000):\n";
    icMemDump(sDescription, m_pData, m_nSize);
  }
  else if (IsTypeAscii()) {
    sDescription += "Ascii Data:\n";

    for (int i=0; i<(int)m_nSize; i++)
      sDescription += (icChar)m_pData[i];
  }
  else if (IsTypeUtf()) {
    if (m_nSize>2 &&
        ((m_pData[0]==0xff && m_pData[1]==0xfe) ||  //UTF-16LE
         (m_pData[0]==0xfe && m_pData[1]==0xff))) { //UTF-16BE
      snprintf(buf, bufSize, "UTF-16%s Data:", m_pData[0]==0xff ? "LE" : "BE" );
      sDescription += buf;

      icMemDump(sDescription, m_pData, m_nSize);
    }
    else { //UTF-8
      sDescription += "UTF-8 Data:\n";

      for (int i=0; i<(int)m_nSize; i++)
        sDescription += (icChar)m_pData[i];
    }
  }
  else {
    if (IsTypeBinary()) {
      sDescription += "Binary Data:\n";
    }
    else {
      sDescription += "Other Data:\n";
    }

    icMemDump(sDescription, m_pData, m_nSize);
  }
  sDescription += "\n";
}

/**
 ****************************************************************************
 * Name: CIccTagData::SetSize
 * 
 * Purpose: Sets the size of the data array.
 * 
 * Args: 
 *  nSize - number of data entries,
 *  bZeroNew - flag to zero newly formed values
 *****************************************************************************
 */
bool CIccTagData::SetSize(icUInt32Number nSize, bool bZeroNew/*=true*/)
{
  if (m_nSize == nSize)
    return true;

  m_pData = (icUInt8Number*)icRealloc(m_pData, nSize*sizeof(icUInt8Number));
  if (!m_pData) {
    m_nSize = 0;
    return false;
  }

  if (bZeroNew && nSize > m_nSize) {
    memset(&m_pData[m_nSize], 0, (nSize-m_nSize)*sizeof(icUInt8Number));
  }
  m_nSize = nSize;

  return true;
}


/**
******************************************************************************
* Name: CIccTagData::Validate
* 
* Purpose: Check tag data validity.
* 
* Args: 
*  sig = signature of tag being validated,
*  sReport = String to add report information to
* 
* Return: 
*  icValidateStatusOK if valid, or other error status.
******************************************************************************
*/
icValidateStatus CIccTagData::Validate(std::string sigPath, std::string &sReport, const CIccProfile* pProfile/*=NULL*/) const
{
  icValidateStatus rv = CIccTag::Validate(sigPath, sReport, pProfile);

  CIccInfo Info;
  std::string sSigPathName = Info.GetSigPathName(sigPath);

  // CWE-400/CWE-834: m_nSize is the data byte count derived from the tag byte size
  // in Read() and m_pData is allocated to match; assert an explicit ceiling so a
  // corrupted size can't drive the per-byte Ascii scan below past a sane limit.
  const icUInt32Number nMaxTagDataBytes = 0x10000000;
  if (m_nSize > nMaxTagDataBytes) {
    sReport += icMsgValidateCriticalError;
    sReport += sSigPathName;
    sReport += " - Data size exceeds sane maximum.\n";
    return icMaxStatus(rv, icValidateCriticalError);
  }

  // ICC.1:2022 §10.7 Table 36 and ICC.2:2023 §10.2.4 Table 38 reserve
  // every flag except 0 and 1. Validate the full word even when Read()
  // and Describe() support the extension (#3282).
  if (m_nDataFlag != icAsciiData && m_nDataFlag != icBinaryData) {
    sReport += icMsgValidateNonCompliant;
    sReport += sSigPathName;
    if (m_nDataFlag == 0x01000000) {
      sReport += " - Invalid data flag 0x01000000 (apparent byte-swapped binary flag 0x00000001).\n";
    }
    else {
      char msg[80];
      snprintf(msg, sizeof(msg), " - Reserved data flag 0x%08X. Only 0 and 1 are defined.\n",
               (unsigned int)m_nDataFlag);
      sReport += msg;
    }
    return icMaxStatus(rv, icValidateNonCompliant);
  }

  if (m_nDataFlag == icAsciiData) {
    for (int i = 0; i < (int)m_nSize; i++) {
      if (m_pData[i] & 0x80) {
        sReport += icMsgValidateWarning;
        sReport += sSigPathName;
        sReport += " - Ascii Data is not just 7-bit data.\n";
        rv = icMaxStatus(rv, icValidateWarning);
        break;
      }
    }
  }

  return rv;
}


/**
 ****************************************************************************
 * Name: CIccTagDateTime::CIccTagDateTime
 * 
 * Purpose: Constructor
 * 
 *****************************************************************************
 */
CIccTagDateTime::CIccTagDateTime()
{
  memset(&m_DateTime, 0, sizeof(m_DateTime));
}


/**
 ****************************************************************************
 * Name: CIccTagDateTime::CIccTagDateTime
 * 
 * Purpose: Copy Constructor
 *
 * Args:
 *  ITDT = The CIccTagDateTime object to be copied
 *****************************************************************************
 */
CIccTagDateTime::CIccTagDateTime(const CIccTagDateTime &ITDT)
{
  memcpy(&m_DateTime, &ITDT.m_DateTime, sizeof(m_DateTime));
}


/**
 ****************************************************************************
 * Name: CIccTagDateTime::operator=
 * 
 * Purpose: Copy Operator
 *
 * Args:
 *  DateTimeTag = The CIccTagDateTime object to be copied
 *****************************************************************************
 */
CIccTagDateTime &CIccTagDateTime::operator=(const CIccTagDateTime &DateTimeTag)
{
  if (&DateTimeTag == this)
    return *this;

  memcpy(&m_DateTime, &DateTimeTag.m_DateTime, sizeof(m_DateTime));

  return *this;
}


/**
 ****************************************************************************
 * Name: CIccTagDateTime::~CIccTagDateTime
 * 
 * Purpose: Destructor
 * 
 *****************************************************************************
 */
CIccTagDateTime::~CIccTagDateTime()
{
}



/**
 ****************************************************************************
 * Name: CIccTagDateTime::Read
 * 
 * Purpose: Read in the tag contents into a data block
 * 
 * Args:
 *  size - # of bytes in tag,
 *  pIO - IO object to read tag from
 * 
 * Return: 
 *  true = successful, false = failure
 *****************************************************************************
 */
bool CIccTagDateTime::Read(icUInt32Number size, CIccIO *pIO)
{
  icTagTypeSignature sig;

  if (sizeof(icTagTypeSignature) + 
      sizeof(icUInt32Number) + 
      sizeof(icDateTimeNumber) > size)
    return false;

  if (!pIO) {
    return false;
  }

  if (!pIO->Read32(&sig))
    return false;

  if (!pIO->Read32(&m_nReserved))
    return false;


  size_t nsize = (size-2*sizeof(icUInt32Number))/sizeof(icUInt16Number);

  if (nsize > sizeof(m_DateTime) / sizeof(icUInt16Number))
    return false;

  if (pIO->Read16(&m_DateTime,nsize) != nsize)
    return false;

  return true;
}



/**
 ****************************************************************************
 * Name: CIccTagDateTime::Write
 * 
 * Purpose: Write the tag to a file
 * 
 * Args: 
 *  pIO - The IO object to write tag to.
 * 
 * Return: 
 *  true = succesful, false = failure
 *****************************************************************************
 */
bool CIccTagDateTime::Write(CIccIO *pIO)
{
  icTagTypeSignature sig = GetType();

  if (!pIO)
   return false;

  if (!pIO->Write32(&sig))
   return false;

  if (!pIO->Write32(&m_nReserved))
    return false;

  if (pIO->Write16(&m_DateTime,6) != 6)
    return false;
  
  return true;
}



/**
 ****************************************************************************
 * Name: CIccTagDateTime::Describe
 * 
 * Purpose: Dump data associated with the tag to a string
 * 
 * Args: 
 *  sDescription - string to concatenate tag dump to
 *****************************************************************************
 */
void CIccTagDateTime::Describe(std::string &sDescription, int /* nVerboseness */)
{
  const size_t bufSize = 128;
  icChar buf[bufSize];

  sDescription = "Date = ";
  snprintf(buf, bufSize, "%u-%u-%u\n", m_DateTime.month, m_DateTime.day, m_DateTime.year);
  sDescription += buf;
  
  sDescription += "Time = ";
  snprintf(buf, bufSize, "%u:%u:%u\n", m_DateTime.hours, m_DateTime.minutes, m_DateTime.seconds);
  sDescription += buf;
}


/**
******************************************************************************
* Name: CIccTagDateTime::Validate
* 
* Purpose: Check tag data validity.
* 
* Args: 
*  sig = signature of tag being validated,
*  sReport = String to add report information to
* 
* Return: 
*  icValidateStatusOK if valid, or other error status.
******************************************************************************
*/
icValidateStatus CIccTagDateTime::Validate(std::string sigPath, std::string &sReport, const CIccProfile* pProfile/*=NULL*/) const
{
  icValidateStatus rv = CIccTag::Validate(sigPath, sReport, pProfile);
  CIccInfo Info;

  rv = icMaxStatus(rv, Info.CheckData(sReport, m_DateTime));
  
  return rv;
}



/**
 ****************************************************************************
 * Name: CIccTagColorantOrder::CIccTagColorantOrder
 * 
 * Purpose: Constructor
 * 
 * Args:
 *  nSize = number of channels
 * 
 *****************************************************************************
 */
CIccTagColorantOrder::CIccTagColorantOrder(int nsize/*=1*/)
{
  m_nCount = nsize < 1 ? 1 : nsize;
  m_pData = (icUInt8Number*)calloc(m_nCount, sizeof(icUInt8Number));
  if (!m_pData)
    m_nCount = 0;
}



/**
 ****************************************************************************
 * Name: CIccTagColorantOrder::CIccTagColorantOrder
 * 
 * Purpose: Copy Constructor
 *
 * Args:
 *  ITCO = The CIccTagColorantOrder object to be copied
 *****************************************************************************
 */
CIccTagColorantOrder::CIccTagColorantOrder(const CIccTagColorantOrder &ITCO)
{
  m_nCount = ITCO.m_nCount;

  m_pData = (icUInt8Number*)calloc(m_nCount, sizeof(icUInt8Number));
  if (m_pData)
    memcpy(m_pData, ITCO.m_pData, sizeof(icUInt8Number)*m_nCount);
  else
    m_nCount = 0;
}


/**
 ****************************************************************************
 * Name: CIccTagColorantOrder::operator=
 * 
 * Purpose: Copy Operator
 *
 * Args:
 *  ColorantOrderTag = The CIccTagColorantOrder object to be copied
 *****************************************************************************
 */
CIccTagColorantOrder &CIccTagColorantOrder::operator=(const CIccTagColorantOrder &ColorantOrderTag)
{
  if (&ColorantOrderTag == this)
    return *this;

  m_nCount = ColorantOrderTag.m_nCount;

  free(m_pData);
  m_pData = (icUInt8Number*)calloc(m_nCount, sizeof(icUInt8Number));
  if (m_pData)
    memcpy(m_pData, ColorantOrderTag.m_pData, sizeof(icUInt8Number)*m_nCount);
  else
    m_nCount = 0;

  return *this;
}


/**
 ****************************************************************************
 * Name: CIccTagColorantOrder::~CIccTagColorantOrder
 * 
 * Purpose: Destructor
 * 
 *****************************************************************************
 */
CIccTagColorantOrder::~CIccTagColorantOrder()
{
  free(m_pData);
}



/**
 ****************************************************************************
 * Name: CIccTagColorantOrder::Read
 * 
 * Purpose: Read in the tag contents into a data block
 * 
 * Args:
 *  size - # of bytes in tag,
 *  pIO - IO object to read tag from
 * 
 * Return: 
 *  true = successful, false = failure
 *****************************************************************************
 */
bool CIccTagColorantOrder::Read(icUInt32Number size, CIccIO *pIO)
{
  icTagTypeSignature sig;
  icUInt32Number nCount;

  if (sizeof(icTagTypeSignature) + 
      sizeof(icUInt32Number) + 
      sizeof(icUInt32Number) > size)
    return false;

  if (!pIO) {
    return false;
  }

  if (!pIO->Read32(&sig))
    return false;

  if (!pIO->Read32(&m_nReserved))
    return false;

  if (!pIO->Read32(&nCount))
    return false;

  icUInt32Number nNum = (size - 3*sizeof(icUInt32Number))/sizeof(icUInt8Number);

  // SetSize() takes an icUInt16Number and the read below is of m_nCount, the
  // narrowed count, so a declared count above 0xffff used to load silently as
  // a shorter tag -- 65537 became one position and the rest of the element was
  // never read.  CIccTagColorantTable::Read() has always refused such a count,
  // and every JSON and XML reader of these tags now does too.
  if (nNum < nCount || nCount > 0xffff)
    return false;

  if (!SetSize((icUInt16Number)nCount))
    return false;

  if (pIO->Read8(&m_pData[0], m_nCount) != m_nCount)
    return false;

  return true;
}



/**
 ****************************************************************************
 * Name: CIccTagColorantOrder::Write
 * 
 * Purpose: Write the tag to a file
 * 
 * Args: 
 *  pIO - The IO object to write tag to.
 * 
 * Return: 
 *  true = succesful, false = failure
 *****************************************************************************
 */
bool CIccTagColorantOrder::Write(CIccIO *pIO)
{
  icTagTypeSignature sig = GetType();

  if (!pIO)
   return false;

  if (!pIO->Write32(&sig))
   return false;

  if (!pIO->Write32(&m_nReserved))
    return false;

  if (!pIO->Write32(&m_nCount))
    return false;

  if (pIO->Write8(&m_pData[0], m_nCount) != m_nCount)
    return false;
  
  return true;
}



/**
 ****************************************************************************
 * Name: CIccTagColorantOrder::Describe
 * 
 * Purpose: Dump data associated with the tag to a string
 * 
 * Args: 
 *  sDescription - string to concatenate tag dump to
 *****************************************************************************
 */
void CIccTagColorantOrder::Describe(std::string &sDescription, int /* nVerboseness */)
{
  const size_t bufSize = 128;
  icChar buf[bufSize];

  snprintf(buf, bufSize, "Colorant Count : %u\n", (unsigned int) m_nCount);
  sDescription += buf;
  sDescription += "Order of Colorants:\n";

  // CWE-400/CWE-834: Read() rejects nCount > the tag size and SetSize() caps the
  // colorant count at 0xffff, allocating m_pData to match; assert that bound
  // locally so the describe walk has an explicit upper limit.
  const icUInt32Number nMaxColorants = 0xffff;
  if (m_nCount > nMaxColorants)
    return;

  for (icUInt32Number i=0; i<m_nCount; i++) {
    snprintf(buf, bufSize, "%u\n", (unsigned int) m_pData[i]);
    sDescription += buf;
  }
}


/**
 ****************************************************************************
 * Name: CIccTagColorantOrder::SetSize
 * 
 * Purpose: Sets the size of the data array.
 * 
 * Args: 
 *  nSize - number of channels,
 *  bZeroNew - flag to zero newly formed values
 *****************************************************************************
 */
bool CIccTagColorantOrder::SetSize(icUInt16Number nSize, bool bZeroNew/*=true*/)
{
  if (m_nCount == nSize)
    return true;

  m_pData = (icUInt8Number*)icRealloc(m_pData, nSize*sizeof(icUInt8Number));
  if (!m_pData) {
    m_nCount = 0;
    return false;
  }

  if (bZeroNew && nSize > m_nCount) {
    memset(&m_pData[m_nCount], 0, (nSize - m_nCount)*sizeof(icUInt8Number));
  }

  m_nCount = nSize;

  return true;
}


/**
******************************************************************************
* Name: CIccTagColorantOrder::Validate
* 
* Purpose: Check tag data validity.
* 
* Args: 
*  sig = signature of tag being validated,
*  sReport = String to add report information to
* 
* Return: 
*  icValidateStatusOK if valid, or other error status.
******************************************************************************
*/
icValidateStatus CIccTagColorantOrder::Validate(std::string sigPath, std::string &sReport, const CIccProfile* pProfile/*=NULL*/) const
{
  icValidateStatus rv = CIccTag::Validate(sigPath, sReport, pProfile);

  CIccInfo Info;
  std::string sSigPathName = Info.GetSigPathName(sigPath);

  if (!pProfile) {
    sReport += icMsgValidateWarning;
    sReport += sSigPathName;
    sReport += " - Tag validation incomplete: Pointer to profile unavailable.\n";
    rv = icMaxStatus(rv, icValidateWarning);
    return rv;
  }

  // colorantOrderOutTag ('cloo') gives the laydown order of the colorants of
  // the header's PCS field, and is for DeviceLink profiles only (ICC.2:2023
  // 9.2.52).  colorantOrderTag follows the data colour space.  This mirrors
  // CIccTagColorantTable::Validate()'s colorantTableOutTag branch.
  if (icGetFirstSigPathSig(sigPath)==icSigColorantOrderOutTag) {
    if (pProfile->m_Header.deviceClass!=icSigLinkClass) {
      sReport += icMsgValidateNonCompliant;
      sReport += sSigPathName;
      sReport += " - Use of this tag is allowed only in DeviceLink Profiles.\n";
      rv = icMaxStatus(rv, icValidateNonCompliant);
    }
    if (m_nCount != icGetSpaceSamples(pProfile->m_Header.pcs)) {
      sReport += icMsgValidateNonCompliant;
      sReport += sSigPathName;
      sReport += " - Incorrect number of colorants.\n";
      rv = icMaxStatus(rv, icValidateNonCompliant);
    }
  }
  else if (m_nCount != icGetSpaceSamples(pProfile->m_Header.colorSpace)) {
    sReport += icMsgValidateNonCompliant;
    sReport += sSigPathName;
    sReport += " - Incorrect number of colorants.\n";
    rv = icMaxStatus(rv, icValidateNonCompliant);
  }

  return rv;
}



/**
 ****************************************************************************
 * Name: CIccTagColorantTable::CIccTagColorantTable
 * 
 * Purpose: Constructor
 * 
 * Args:
 *  nSize = number of entries
 * 
 *****************************************************************************
 */
CIccTagColorantTable::CIccTagColorantTable(int nSize/*=1*/)
{
  // A standalone colorant table has no profile header from which to obtain its
  // PCS. Lab preserves Describe()'s historical fallback; CIccProfile replaces
  // it with the profile PCS when attaching or loading colorantTableTag.
  m_PCS = icSigLabData;
  m_nCount = nSize < 1 ? 1 : nSize;

  m_pData = (icColorantTableEntry*)calloc(m_nCount, sizeof(icColorantTableEntry));
  if (!m_pData)
    m_nCount = 0;
}


/**
 ****************************************************************************
 * Name: CIccTagColorantTable::CIccTagColorantTable
 * 
 * Purpose: Copy Constructor
 *
 * Args:
 *  ITCT = The CIccTagUnknown object to be copied
 *****************************************************************************
 */
CIccTagColorantTable::CIccTagColorantTable(const CIccTagColorantTable &ITCT)
{
  m_PCS = ITCT.m_PCS;
  m_nCount = ITCT.m_nCount;

  m_pData = (icColorantTableEntry*)calloc(m_nCount, sizeof(icColorantTableEntry));
  if (m_pData)
    memcpy(m_pData, ITCT.m_pData, m_nCount*sizeof(icColorantTableEntry));
  else
    m_nCount = 0;
}


/**
 ****************************************************************************
 * Name: CIccTagColorantTable::operator=
 * 
 * Purpose: Copy Operator
 *
 * Args:
 *  ColorantTableTag = The CIccTagColorantTable object to be copied
 *****************************************************************************
 */
CIccTagColorantTable &CIccTagColorantTable::operator=(const CIccTagColorantTable &ColorantTableTag)
{
  if (&ColorantTableTag == this)
    return *this;

  m_PCS = ColorantTableTag.m_PCS;
  m_nCount = ColorantTableTag.m_nCount;

  free(m_pData);
  m_pData = (icColorantTableEntry*)calloc(m_nCount, sizeof(icColorantTableEntry));
  if (m_pData)
    memcpy(m_pData, ColorantTableTag.m_pData, m_nCount*sizeof(icColorantTableEntry));
  else
    m_nCount = 0;

  return *this;
}


/**
 ****************************************************************************
 * Name: CIccTagColorantTable::~CIccTagColorantTable
 * 
 * Purpose: Destructor
 * 
 *****************************************************************************
 */
CIccTagColorantTable::~CIccTagColorantTable()
{
  free(m_pData);
}


/**
 ****************************************************************************
 * Name: CIccTagColorantTable::Read
 * 
 * Purpose: Read in the tag contents into a data block
 * 
 * Args:
 *  size - # of bytes in tag,
 *  pIO - IO object to read tag from
 * 
 * Return: 
 *  true = successful, false = failure
 *****************************************************************************
 */
bool CIccTagColorantTable::Read(icUInt32Number size, CIccIO *pIO)
{
  icTagTypeSignature sig;
  icUInt32Number nCount;

  if (sizeof(icTagTypeSignature) + 
      sizeof(icUInt32Number) + 
      sizeof(icUInt32Number) +
      sizeof(icColorantTableEntry) > size)
    return false;

  if (!pIO) {
    return false;
  }

  if (!pIO->Read32(&sig))
    return false;

  if (!pIO->Read32(&m_nReserved))
    return false;

  if (!pIO->Read32(&nCount))
    return false;

  icUInt32Number nNum = (size - 3*sizeof(icUInt32Number))/sizeof(icColorantTableEntry);
  size_t nNum8 = sizeof(m_pData->name);
  size_t nNum16 = sizeof(m_pData->data)/sizeof(icUInt16Number);

  if (nNum < nCount || nCount > 0xffff)
    return false;
  
  if (!SetSize((icUInt16Number)nCount))
    return false;

  for (icUInt32Number i=0; i<nCount; i++) {
    if (pIO->Read8(&m_pData[i].name[0], nNum8) != nNum8)
      return false;
    m_pData[i].name[nNum8-1] = '\0';  // CFL-001: Ensure null-termination (CWE-170)

    if (pIO->Read16(&m_pData[i].data[0], nNum16) != nNum16)
      return false;
  }

  return true;
}


/**
 ****************************************************************************
 * Name: CIccTagColorantTable::Write
 * 
 * Purpose: Write the tag to a file
 * 
 * Args: 
 *  pIO - The IO object to write tag to.
 * 
 * Return: 
 *  true = succesful, false = failure
 *****************************************************************************
 */
bool CIccTagColorantTable::Write(CIccIO *pIO)
{
  icTagTypeSignature sig = GetType();

  if (!pIO)
   return false;

  if (!pIO->Write32(&sig))
   return false;

  if (!pIO->Write32(&m_nReserved))
    return false;

  if (!pIO->Write32(&m_nCount))
    return false;

  size_t nNum8 = sizeof(m_pData->name);
  size_t nNum16 = sizeof(m_pData->data)/sizeof(icUInt16Number);

  // CWE-400/CWE-834: Read() rejects nCount > 0xffff and sizes m_pData to match;
  // assert the same ceiling on m_nCount here so an object whose count was corrupted
  // through another path can't drive an unbounded write walk over m_pData.
  if (m_nCount > 0xffff)
    return false;

  for (icUInt32Number i=0; i<m_nCount; i++) {
    if (pIO->Write8(&m_pData[i].name[0],nNum8) != nNum8)
      return false;

    if (pIO->Write16(&m_pData[i].data[0],nNum16) != nNum16)
      return false;
  }

  return true;
}


/**
 ****************************************************************************
 * Name: CIccTagColorantTable::Describe
 * 
 * Purpose: Dump data associated with the tag to a string
 * 
 * Args: 
 *  sDescription - string to concatenate tag dump to
 *****************************************************************************
 */
void CIccTagColorantTable::Describe(std::string &sDescription, int /* nVerboseness */)
{
  const size_t bufSize = 128;
  icChar buf[bufSize];

  icUInt32Number i, nLen, nMaxLen=0;
  icFloatNumber Lab[3] = {0};

  // CWE-400/CWE-834: m_nCount is validated against the tag size and capped at
  // 0xffff in Read(), and m_pData is allocated to match. Guard here so a
  // corrupted/directly-constructed table can't drive an unbounded describe loop
  // or dereference a null array.
  const icUInt32Number nMaxColorants = 0xffff;
  icUInt32Number nCount = m_nCount;
  if (!m_pData)
    nCount = 0;
  else if (nCount > nMaxColorants)
    nCount = nMaxColorants;

  snprintf(buf, bufSize, "BEGIN_COLORANTS %u\n", (unsigned int) m_nCount);
  sDescription += buf;

  for (i=0; i<nCount; i++) {
    nLen = (icUInt32Number)strlen(m_pData[i].name);
    if (nLen>nMaxLen)
      nMaxLen =nLen;
  }
  sDescription += "# NAME ";

  if (m_PCS == icSigXYZData) {
    snprintf(buf, bufSize, "XYZ_X XYZ_Y XYZ_Z\n");
    sDescription += buf;
  }
  else {
    snprintf(buf, bufSize, "Lab_L Lab_a Lab_b\n");
    sDescription += buf;
  }
  for (i=0; i<nCount; i++) {
    snprintf(buf, bufSize, "%2u \"%s\"", (unsigned int) i, m_pData[i].name);
    sDescription += buf;
    memset(buf, ' ', 128);
    buf[nMaxLen + 1 - strlen(m_pData[i].name)] ='\0';
    sDescription += buf;

    if (m_PCS == icSigXYZData) {
      snprintf(buf, bufSize, "%7.4lf %7.4lf %7.4lf\n", icUSFtoD(m_pData[i].data[0]), icUSFtoD(m_pData[i].data[1]), icUSFtoD(m_pData[i].data[2]));
      sDescription += buf;
    }
    else {
      Lab[0] = icU16toF(m_pData[i].data[0]);
      Lab[1] = icU16toF(m_pData[i].data[1]);
      Lab[2] = icU16toF(m_pData[i].data[2]);
      icLabFromPcs(Lab);
      snprintf(buf, bufSize, "%7.4lf %8.4lf %8.4lf\n", Lab[0], Lab[1], Lab[2]);
      sDescription += buf;
    }
  }

}

/**
 ****************************************************************************
 * Name: CIccTagColorantTable::SetSize
 * 
 * Purpose: Sets the size of the data array.
 * 
 * Args: 
 *  nSize - number of entries,
 *  bZeroNew - flag to zero newly formed values
 *****************************************************************************
 */
bool CIccTagColorantTable::SetSize(icUInt16Number nSize, bool bZeroNew/*=true*/)
{
  if (m_nCount == nSize)
    return true;

  m_pData = (icColorantTableEntry*)icRealloc(m_pData, nSize*sizeof(icColorantTableEntry));
  if (!m_pData) {
    m_nCount = 0;
    return false;
  }

  if (bZeroNew && nSize > m_nCount) {
    memset(&m_pData[m_nCount], 0, (nSize-m_nCount)*sizeof(icColorantTableEntry));
  }
  m_nCount = nSize;

  return true;
}


/**
******************************************************************************
* Name: CIccTagColorantTable::Validate
* 
* Purpose: Check tag data validity.
* 
* Args: 
*  sig = signature of tag being validated,
*  sReport = String to add report information to
* 
* Return: 
*  icValidateStatusOK if valid, or other error status.
******************************************************************************
*/
icValidateStatus CIccTagColorantTable::Validate(std::string sigPath, std::string &sReport, const CIccProfile* pProfile/*=NULL*/) const
{
  icValidateStatus rv = CIccTag::Validate(sigPath, sReport, pProfile);

  CIccInfo Info;
  std::string sSigPathName = Info.GetSigPathName(sigPath);
  icSignature sig = icGetFirstSigPathSig(sigPath);

  if (!pProfile) {
    sReport += icMsgValidateWarning;
    sReport += sSigPathName;
    sReport += " - Tag validation incomplete: Pointer to profile unavailable.\n";
    rv = icMaxStatus(rv, icValidateWarning);
    return rv;
  }


  if (sig==icSigColorantTableOutTag) {
    if (pProfile->m_Header.deviceClass!=icSigLinkClass) {
      sReport += icMsgValidateNonCompliant;
      sReport += sSigPathName;
      sReport += " - Use of this tag is allowed only in DeviceLink Profiles.\n";
      rv = icMaxStatus(rv, icValidateNonCompliant);
    }
    if (m_nCount != icGetSpaceSamples(pProfile->m_Header.pcs)) {
      sReport += icMsgValidateNonCompliant;
      sReport += sSigPathName;
      sReport += " - Incorrect number of colorants.\n";
      rv = icMaxStatus(rv, icValidateNonCompliant);
    }
  }
  else {
    if (m_nCount != icGetSpaceSamples(pProfile->m_Header.colorSpace)) {
      sReport += icMsgValidateNonCompliant;
      sReport += sSigPathName;
      sReport += " - Incorrect number of colorants.\n";
      rv = icMaxStatus(rv, icValidateNonCompliant);
    }
  }

  return rv;
}


/**
 ****************************************************************************
 * Name: CIccTagViewingConditions::CIccTagViewingConditions
 * 
 * Purpose: Constructor
 * 
 *****************************************************************************
 */
CIccTagViewingConditions::CIccTagViewingConditions()
{
  m_XYZIllum.X = 0;
  m_XYZIllum.Y = 0;
  m_XYZIllum.Z = 0;

  m_XYZSurround.X = 0;
  m_XYZSurround.Y = 0;
  m_XYZSurround.Z = 0;

  m_illumType = icIlluminantUnknown;
}


/**
 ****************************************************************************
 * Name: CIccTagViewingConditions::CIccTagViewingConditions
 * 
 * Purpose: Copy Constructor
 *
 * Args:
 *  ITVC = The CIccTagViewingConditions object to be copied
 *****************************************************************************
 */
CIccTagViewingConditions::CIccTagViewingConditions(const CIccTagViewingConditions &ITVC)
{
  m_illumType = ITVC.m_illumType;

  memcpy(&m_XYZIllum, &ITVC.m_XYZIllum, sizeof(icXYZNumber));
  memcpy(&m_XYZSurround, &ITVC.m_XYZSurround, sizeof(icXYZNumber));
}


/**
 ****************************************************************************
 * Name: CIccTagViewingConditions::operator=
 * 
 * Purpose: Copy Operator
 *
 * Args:
 *  ViewCondTag = The CIccTagViewingConditions object to be copied
 *****************************************************************************
 */
CIccTagViewingConditions &CIccTagViewingConditions::operator=(const CIccTagViewingConditions &ViewCondTag)
{
  if (&ViewCondTag == this)
    return *this;

  m_illumType = ViewCondTag.m_illumType;

  memcpy(&m_XYZIllum, &ViewCondTag.m_XYZIllum, sizeof(icXYZNumber));
  memcpy(&m_XYZSurround, &ViewCondTag.m_XYZSurround, sizeof(icXYZNumber));

  return *this;
}


/**
 ****************************************************************************
 * Name: CIccTagViewingConditions::~CIccTagViewingConditions
 * 
 * Purpose: Destructor
 * 
 *****************************************************************************
 */
CIccTagViewingConditions::~CIccTagViewingConditions()
{
}


/**
 ****************************************************************************
 * Name: CIccTagViewingConditions::Read
 * 
 * Purpose: Read in the tag contents into a data block
 * 
 * Args:
 *  size - # of bytes in tag,
 *  pIO - IO object to read tag from
 * 
 * Return: 
 *  true = successful, false = failure
 *****************************************************************************
 */
bool CIccTagViewingConditions::Read(icUInt32Number size, CIccIO *pIO)
{
  icTagTypeSignature sig;

  if (sizeof(icTagTypeSignature) + 
      2*sizeof(icUInt32Number) + 
      2*sizeof(icXYZNumber) > size)
    return false;

  if (!pIO) {
    return false;
  }

  if (!pIO->Read32(&sig))
    return false;

  if (!pIO->Read32(&m_nReserved))
    return false;

  if (pIO->Read32(&m_XYZIllum.X, 3) != 3)
    return false;

  if (pIO->Read32(&m_XYZSurround.X, 3) != 3)
    return false;

  if (!pIO->Read32(&m_illumType))
    return false;

  return true;
}


/**
 ****************************************************************************
 * Name: CIccTagViewingConditions::Write
 * 
 * Purpose: Write the tag to a file
 * 
 * Args: 
 *  pIO - The IO object to write tag to.
 * 
 * Return: 
 *  true = succesful, false = failure
 *****************************************************************************
 */
bool CIccTagViewingConditions::Write(CIccIO *pIO)
{
  icTagTypeSignature sig = GetType();

  if (!pIO)
   return false;

  if (!pIO->Write32(&sig))
   return false;

  if (!pIO->Write32(&m_nReserved))
    return false;

  if (pIO->Write32(&m_XYZIllum.X, 3) !=3)
    return false;

  if (pIO->Write32(&m_XYZSurround.X, 3) !=3)
    return false;

  if (!pIO->Write32(&m_illumType))
    return false;

  return true;
}


/**
 ****************************************************************************
 * Name: CIccTagViewingConditions::Describe
 * 
 * Purpose: Dump data associated with the tag to a string
 * 
 * Args: 
 *  sDescription - string to concatenate tag dump to
 *****************************************************************************
 */
void CIccTagViewingConditions::Describe(std::string &sDescription, int /* nVerboseness */)
{
  const size_t bufSize = 128;
  icChar buf[bufSize];
  CIccInfo Fmt;

  snprintf(buf, bufSize, "Illuminant Tristimulus values: X = %.4lf, Y = %.4lf, Z = %.4lf\n",
               icFtoD(m_XYZIllum.X),
               icFtoD(m_XYZIllum.Y),
               icFtoD(m_XYZIllum.Z));
  sDescription += buf;

  snprintf(buf, bufSize, "Surround Tristimulus values: X = %.4lf, Y = %.4lf, Z = %.4lf\n",
               icFtoD(m_XYZSurround.X),
               icFtoD(m_XYZSurround.Y),
               icFtoD(m_XYZSurround.Z));
  sDescription += buf;

  sDescription += "Illuminant Type: ";

  sDescription += Fmt.GetIlluminantName(m_illumType);
  sDescription += "\n";

}


/**
******************************************************************************
* Name: CIccTagViewingConditions::Validate
* 
* Purpose: Check tag data validity.
* 
* Args: 
*  sig = signature of tag being validated,
*  sReport = String to add report information to
* 
* Return: 
*  icValidateStatusOK if valid, or other error status.
******************************************************************************
*/
icValidateStatus CIccTagViewingConditions::Validate(std::string sigPath, std::string &sReport, const CIccProfile* pProfile/*=NULL*/) const
{
  icValidateStatus rv = CIccTag::Validate(sigPath, sReport, pProfile);

  CIccInfo Info;
  std::string sSigPathName = Info.GetSigPathName(sigPath);

  rv = icMaxStatus(rv, Info.CheckData(sReport, m_XYZIllum, "XYZ Illuminant"));
  rv = icMaxStatus(rv, Info.CheckData(sReport, m_XYZSurround, "XYZ Surround"));

  return rv;
}


/**
 ****************************************************************************
 * Name: CIccProfileDescText::CIccProfileDescText
 * 
 * Purpose: Constructor
 * 
 *****************************************************************************
 */
CIccProfileDescText::CIccProfileDescText()
{
  m_pTag = NULL;
  m_bNeedsPading = false;
}


/**
 ****************************************************************************
 * Name: CIccProfileDescText::CIccProfileDescText
 * 
 * Purpose: Copy Constructor
 *
 * Args:
 *  IPDC = The CIccTagUnknown object to be copied
 *****************************************************************************
 */
CIccProfileDescText::CIccProfileDescText(const CIccProfileDescText &IPDC)
{
  if (IPDC.m_pTag) {
    m_pTag = IPDC.m_pTag->NewCopy();
    m_pTag->SetParentObject(this);
    m_bNeedsPading = IPDC.m_bNeedsPading;
  }
  else {
    m_pTag = NULL;
    m_bNeedsPading = false;
  }
}


/**
 ****************************************************************************
 * Name: CIccProfileDescText::operator=
 * 
 * Purpose: Copy Operator
 *
 * Args:
 *  ProfDescText = The CIccProfileDescText object to be copied
 *****************************************************************************
 */
CIccProfileDescText &CIccProfileDescText::operator=(const CIccProfileDescText &ProfDescText)
{
  if (&ProfDescText == this)
    return *this;

  if (m_pTag) {
    m_pTag->SetParentObject(nullptr);
    delete m_pTag;
  }

  if (ProfDescText.m_pTag) {
    m_pTag = ProfDescText.m_pTag->NewCopy();
    m_pTag->SetParentObject(this);
    m_bNeedsPading = ProfDescText.m_bNeedsPading;
  }
  else {
    m_pTag = NULL;
    m_bNeedsPading = false;
  }

  return *this;
}


/**
 ****************************************************************************
 * Name: CIccProfileDescText::~CIccProfileDescText
 * 
 * Purpose: Destructor
 * 
 *****************************************************************************
 */
CIccProfileDescText::~CIccProfileDescText()
{
  if (m_pTag) {
    m_pTag->SetParentObject(nullptr);
    delete m_pTag;
  }
}


/**
 ****************************************************************************
 * Name: CIccProfileDescText::SetType
 * 
 * Purpose: Sets the type of the profile description text. Could be either 
 *  a MultiLocalizedUnicodeType or a TextDescriptionType.
 * 
 * Args:
 *  nType = the tag type signature
 * 
 * Return: 
 *  true = successful, false = failure
 *****************************************************************************
 */
bool CIccProfileDescText::SetType(icTagTypeSignature nType)
{
  if (m_pTag) {
    if (m_pTag->GetType() == nType)
      return true;

    m_pTag->SetParentObject(nullptr);
    delete m_pTag;
  }

  if (nType == icSigMultiLocalizedUnicodeType ||
      nType == icSigTextDescriptionType)
    m_pTag = CIccTagCreator::CreateTag(nType);
  else
    m_pTag = NULL;

  if (m_pTag)
    m_pTag->SetParentObject(this);

  return(m_pTag != NULL);
}


/**
 ****************************************************************************
 * Name: CIccProfileDescText::SetType
 * 
 * Purpose: Gets the type of the profile description text. Could be either 
 *  a MultiLocalizedUnicodeType or a TextDescriptionType.
 * 
 *****************************************************************************
 */
icTagTypeSignature CIccProfileDescText::GetType() const
{
  if (m_pTag)
    return m_pTag->GetType();

  return icSigUnknownType;
}


/**
 ****************************************************************************
 * Name: CIccProfileDescText::Describe
 * 
 * Purpose: Dump data associated with the tag to a string
 * 
 * Args: 
 *  sDescription - string to concatenate tag dump to
 *****************************************************************************
 */
void CIccProfileDescText::Describe(std::string &sDescription, int nVerboseness)
{
  if (m_pTag)
    m_pTag->Describe(sDescription, nVerboseness);
}


/**
 ****************************************************************************
 * Name: CIccProfileDescText::Read
 * 
 * Purpose: Read in the tag contents into a data block
 * 
 * Args:
 *  size - # of bytes in tag,
 *  pIO - IO object to read tag from
 * 
 * Return: 
 *  true = successful, false = failure
 *****************************************************************************
 */
bool CIccProfileDescText::Read(icUInt32Number size, CIccIO *pIO)
{
  icTagTypeSignature sig;

  //Check for description tag type signature
  size_t nPos = pIO->Tell();

  // Set both ways: CIccTagProfileSeqDesc::Read reuses one CIccProfileDescStruct
  // for every entry, so a flag that was only ever set marked every entry after
  // the first unaligned description as non-aligned too.
  m_bNeedsPading = ((nPos&0x03) != 0);

  if (!pIO->Read32(&sig))
    return false;
  pIO->Seek(nPos, icSeekSet);

  if (sig==icSigTextDescriptionType)
    m_bNeedsPading = false;

  if (!SetType(sig)) {
    //We couldn't find it, but we may be looking in the wrong place
    //Re-Sync to a 4 byte boundary
    pIO->Sync32();

    nPos = pIO->Tell();
    if (!pIO->Read32(&sig))
      return false;
    pIO->Seek(nPos, icSeekSet);

    if (!SetType(sig)) {
      return false;
    }
  }

  if (m_pTag) {
    return m_pTag->Read(size, pIO);
  }
 
  return false;
}


/**
 ****************************************************************************
 * Name: CIccProfileDescText::Write
 * 
 * Purpose: Write the tag to a file
 * 
 * Args: 
 *  pIO - The IO object to write tag to.
 * 
 * Return: 
 *  true = succesful, false = failure
 *****************************************************************************
 */
bool CIccProfileDescText::Write(CIccIO *pIO)
{
  if (!m_pTag)
    return false;

  if (m_pTag->Write(pIO)) {
    if (m_pTag->GetType() != icSigTextDescriptionType)
      return pIO->Align32();
    else
      return true;
  }
  
  return false;
}



/**
 ****************************************************************************
 * Name: CIccProfileDescStruct::CIccProfileDescStruct
 * 
 * Purpose: Constructor
 * 
 *****************************************************************************
 */
CIccProfileDescStruct::CIccProfileDescStruct()
  : m_deviceMfg(0), m_deviceModel(0), m_attributes(0),
    m_technology(icSigUndefined)
{
}


/**
 ****************************************************************************
 * Name: CIccProfileDescStruct::CIccProfileDescStruct
 * 
 * Purpose: Copy Constructor
 *
 * Args:
 *  IPDS = The CIccProfileDescStruct object to be copied
 *****************************************************************************
 */
CIccProfileDescStruct::CIccProfileDescStruct(const CIccProfileDescStruct &IPDS)
{
  m_deviceMfg = IPDS.m_deviceMfg;
  m_deviceModel = IPDS.m_deviceModel;
  m_attributes = IPDS.m_attributes;
  m_technology = IPDS.m_technology;
  m_deviceMfgDesc = IPDS.m_deviceMfgDesc;
  m_deviceModelDesc = IPDS.m_deviceModelDesc;
}



/**
 ****************************************************************************
 * Name: CIccProfileDescStruct::operator=
 * 
 * Purpose: Copy Operator
 *
 * Args:
 *  ProfDescStruct = The CIccProfileDescStruct object to be copied
 *****************************************************************************
 */
CIccProfileDescStruct &CIccProfileDescStruct::operator=(const CIccProfileDescStruct &ProfDescStruct)
{
  if (&ProfDescStruct == this)
    return *this;

  m_deviceMfg = ProfDescStruct.m_deviceMfg;
  m_deviceModel = ProfDescStruct.m_deviceModel;
  m_attributes = ProfDescStruct.m_attributes;
  m_technology = ProfDescStruct.m_technology;
  m_deviceMfgDesc = ProfDescStruct.m_deviceMfgDesc;
  m_deviceModelDesc = ProfDescStruct.m_deviceModelDesc;

  return *this;
}



/**
 ****************************************************************************
 * Name: CIccTagProfileSeqDesc::CIccTagProfileSeqDesc
 * 
 * Purpose: Constructor
 * 
 *****************************************************************************
 */
CIccTagProfileSeqDesc::CIccTagProfileSeqDesc()
{
  m_Descriptions = new(CIccProfileSeqDesc);
}


/**
 ****************************************************************************
 * Name: CIccTagProfileSeqDesc::CIccTagProfileSeqDesc
 * 
 * Purpose: Copy Constructor
 *
 * Args:
 *  ITPSD = The CIccTagProfileSeqDesc object to be copied
 *****************************************************************************
 */
CIccTagProfileSeqDesc::CIccTagProfileSeqDesc(const CIccTagProfileSeqDesc &ITPSD)
{
  m_Descriptions = new(CIccProfileSeqDesc);
  *m_Descriptions = *ITPSD.m_Descriptions;
}


/**
 ****************************************************************************
 * Name: CIccTagProfileSeqDesc::operator=
 * 
 * Purpose: Copy Operator
 *
 * Args:
 *  ProfSeqDescTag = The CIccTagProfileSeqDesc object to be copied
 *****************************************************************************
 */
CIccTagProfileSeqDesc &CIccTagProfileSeqDesc::operator=(const CIccTagProfileSeqDesc &ProfSeqDescTag)
{
  if (&ProfSeqDescTag == this)
    return *this;

  *m_Descriptions = *ProfSeqDescTag.m_Descriptions;

  return *this;
}


/**
 ****************************************************************************
 * Name: CIccTagProfileSeqDesc::~CIccTagProfileSeqDesc
 * 
 * Purpose: Destructor
 * 
 *****************************************************************************
 */
CIccTagProfileSeqDesc::~CIccTagProfileSeqDesc()
{
  delete m_Descriptions;
}


// The smallest profile description structure that ICC.1:2022 Table 70 allows:
// 20 bytes of fixed fields (manufacturer, model, attributes, technology) and
// two complete embedded tags.  The smallest embedded tag is the 10.19
// "placeholder", a multiLocalizedUnicodeType with no records, which is 16
// bytes (type signature, reserved, record count, record size).
static const icUInt32Number kProfSeqDescFixedBytes = 20;
static const icUInt32Number kProfSeqDescMinBytesPerEntry = kProfSeqDescFixedBytes + 2*16;

// True when the four bytes at nPos are a type that CIccProfileDescText can hold.
// Leaves the IO positioned where it found it.
static bool icProfSeqDescTextTypeAt(CIccIO *pIO, int64_t nPos, int64_t nEnd)
{
  icTagTypeSignature sig;
  int64_t nSave = pIO->Tell();
  bool bFound = false;

  if (nPos >= 0 && nPos + 4 <= nEnd && pIO->Seek(nPos, icSeekSet) == nPos && pIO->Read32(&sig))
    bFound = (sig == icSigMultiLocalizedUnicodeType || sig == icSigTextDescriptionType);

  pIO->Seek(nSave, icSeekSet);
  return bFound;
}

// Step over the pad bytes that follow an embedded description tag, if there are any.
//
// CIccProfileDescText::Write follows every multiLocalizedUnicodeType with
// Align32(), the rule ICC.1:2022 7.4 gives top-level tag data, so an mluc whose
// strings leave it 2 bytes short of a 4-byte boundary is followed by 2 pad bytes.
// 10.19 says nothing about padding inside the tag either way.  The reader used
// to continue straight after the mluc.  For a manufacturer description,
// CIccProfileDescText::Read found the model description anyway by re-syncing, but
// left m_bNeedsPading set, so Validate() called the writer's own correct output
// "non-aligned".  After a model description nothing re-synced: the next entry's
// fixed fields were read 2 bytes early, giving manufacturer '??AB' for 'ABCD'
// (#3127).
//
// Not every writer pads, so the position is chosen by what follows rather than
// assumed: the next embedded tag sits nAhead bytes on, and its type signature
// has to be one CIccProfileDescText accepts.  The padded position wins when only
// it has one; otherwise the stream is left where the description ended, which
// keeps unpadded data readable and still reported as non-aligned.
static void icSkipProfSeqDescPadding(CIccIO *pIO, int64_t nStart, int64_t nEnd, icUInt32Number nAhead)
{
  int64_t nPos = pIO->Tell();
  int64_t nPad = (4 - ((nPos - nStart) & 3)) & 3;

  if (!nPad)
    return;

  if (!icProfSeqDescTextTypeAt(pIO, nPos + nAhead, nEnd) &&
      icProfSeqDescTextTypeAt(pIO, nPos + nPad + nAhead, nEnd))
    pIO->Seek(nPos + nPad, icSeekSet);
}

/**
 ****************************************************************************
 * Name: CIccTagProfileSeqDesc::Read
 *
 * Purpose: Read in the tag contents into a data block
 * 
 * Args:
 *  size - # of bytes in tag,
 *  pIO - IO object to read tag from
 * 
 * Return: 
 *  true = successful, false = failure
 *****************************************************************************
 */
bool CIccTagProfileSeqDesc::Read(icUInt32Number size, CIccIO *pIO)
{
  icTagTypeSignature sig;
  icUInt32Number nCount;

  if (!pIO) {
    return false;
  }

  size_t nStart = pIO->Tell();
  size_t nEnd = nStart + size;

  if (sizeof(icTagTypeSignature) +
      sizeof(icUInt32Number)*2 > size)
    return false;

  if (!pIO->Read32(&sig) ||
      !pIO->Read32(&m_nReserved) ||
      !pIO->Read32(&nCount))
    return false;

  if (!nCount)
    return true;

  // #3128: this compared size against sizeof(CIccProfileDescStruct), the size of
  // the C++ object (88 bytes on x86-64), not of the encoded structure.  A one-entry
  // tag holding two placeholder descriptions is 12 + 52 = 64 bytes, which Tables
  // 69 and 70 allow and which Little CMS writes for its built-in links, and it was
  // refused as "Tag has invalid structure".
  if (sizeof(icTagTypeSignature) +
    sizeof(icUInt32Number)*2 +
    kProfSeqDescMinBytesPerEntry > size)
    return false;

  icUInt32Number i;
  size_t nPos;
  CIccProfileDescStruct ProfileDescStruct;

  // Reject counts that can't possibly fit a bare-minimum record per
  // entry. Without this, a crafted nCount of ~40,000 drives ~1M nested
  // MLU allocations before per-iteration Read*() finally fails on EOF.
  if (nCount > (size - sizeof(icTagTypeSignature) - sizeof(icUInt32Number)*2) / kProfSeqDescMinBytesPerEntry)
    return false;

  for (i=0; i<nCount; i++) {

    if (!pIO->Read32(&ProfileDescStruct.m_deviceMfg) ||
        !pIO->Read32(&ProfileDescStruct.m_deviceModel) ||
        !pIO->Read64(&ProfileDescStruct.m_attributes) ||
        !pIO->Read32(&ProfileDescStruct.m_technology))
      return false;

    nPos = pIO->Tell();

    // Guard against previous iteration having advanced the cursor past
    // our tag window; otherwise (nEnd - nPos) wraps to near UINT32_MAX
    // and is passed as `size` to the nested MLU Read - a second,
    // independent overflow primitive.
    if (nPos >= nEnd)
      return false;

    if (!ProfileDescStruct.m_deviceMfgDesc.Read((icUInt32Number)(nEnd - nPos), pIO))
      return false;

    // The model description follows directly.
    icSkipProfSeqDescPadding(pIO, (int64_t)nStart, (int64_t)nEnd, 0);

    nPos = pIO->Tell();
    if (nPos >= nEnd)
      return false;
    if (!ProfileDescStruct.m_deviceModelDesc.Read((icUInt32Number)(nEnd - nPos), pIO))
      return false;

    // The next entry's manufacturer description follows its fixed fields.
    if (i + 1 < nCount)
      icSkipProfSeqDescPadding(pIO, (int64_t)nStart, (int64_t)nEnd, kProfSeqDescFixedBytes);

    m_Descriptions->push_back(ProfileDescStruct);
  }
  CIccTagReadBudget::AddRecords(nCount);

  return true;
}


/**
 ****************************************************************************
 * Name: CIccTagProfileSeqDesc::Write
 * 
 * Purpose: Write the tag to a file
 * 
 * Args: 
 *  pIO - The IO object to write tag to.
 * 
 * Return: 
 *  true = succesful, false = failure
 *****************************************************************************
 */
bool CIccTagProfileSeqDesc::Write(CIccIO *pIO)
{
  icTagTypeSignature sig = GetType();
  icUInt32Number nCount=(icUInt32Number)m_Descriptions->size();

  if (!pIO) {
    return false;
  }

  if (!pIO->Write32(&sig) ||
      !pIO->Write32(&m_nReserved) ||
      !pIO->Write32(&nCount))
    return false;

  CIccProfileSeqDesc::iterator i;

  for (i=m_Descriptions->begin(); i!=m_Descriptions->end(); i++) {

    if (!pIO->Write32(&i->m_deviceMfg) ||
        !pIO->Write32(&i->m_deviceModel) ||
        !pIO->Write64(&i->m_attributes) ||
        !pIO->Write32(&i->m_technology))
      return false;

    if (!i->m_deviceMfgDesc.Write(pIO) ||
        !i->m_deviceModelDesc.Write(pIO))
      return false;
  }

  return true;
}


/**
 ****************************************************************************
 * Name: CIccTagProfileSeqDesc::Describe
 * 
 * Purpose: Dump data associated with the tag to a string
 * 
 * Args: 
 *  sDescription - string to concatenate tag dump to
 *****************************************************************************
 */
void CIccTagProfileSeqDesc::Describe(std::string &sDescription, int nVerboseness)
{
  CIccProfileSeqDesc::iterator i;
  const size_t bufSize = 128;
  icChar buf[bufSize], buf2[28];
  icUInt32Number count=0;

  snprintf(buf, bufSize, "Number of Profile Description Structures: %zu\n", m_Descriptions->size());
  sDescription += buf;

  for (i=m_Descriptions->begin(); i!=m_Descriptions->end(); i++, count++) {
    sDescription += "\n";

    snprintf(buf, bufSize, "Profile Description Structure Number [%u] follows:\n", (unsigned int)(count+1));
    sDescription += buf;

    snprintf(buf, bufSize, "Device Manufacturer Signature: %s\n", icGetSig(buf2, bufSize, i->m_deviceMfg, false));
    sDescription += buf;

    snprintf(buf, bufSize, "Device Model Signature: %s\n", icGetSig(buf2, bufSize, i->m_deviceModel, false));
    sDescription += buf;

    snprintf(buf, bufSize, "Device Attributes: %08x%08x\n", (unsigned int)(i->m_attributes >> 32), (unsigned int)(i->m_attributes));
    sDescription += buf;

    snprintf(buf, bufSize, "Device Technology Signature: %s\n", icGetSig(buf2, bufSize, i->m_technology, false));
    sDescription += buf;

    snprintf(buf, bufSize, "Description of device manufacturer: \n");
    sDescription += buf;
    i->m_deviceMfgDesc.Describe(sDescription, nVerboseness);

    snprintf(buf, bufSize, "Description of device model: \n");
    sDescription += buf;
    i->m_deviceModelDesc.Describe(sDescription, nVerboseness);
  }
}


/**
******************************************************************************
* Name: CIccTagProfileSeqDesc::Validate
* 
* Purpose: Check tag data validity.
* 
* Args: 
*  sig = signature of tag being validated,
*  sReport = String to add report information to
* 
* Return: 
*  icValidateStatusOK if valid, or other error status.
******************************************************************************
*/
icValidateStatus CIccTagProfileSeqDesc::Validate(std::string sigPath, std::string &sReport, const CIccProfile* pProfile/*=NULL*/) const
{
  icValidateStatus rv = CIccTag::Validate(sigPath, sReport, pProfile);

  CIccInfo Info;
  const size_t bufSize = 128;
  icChar buf[bufSize];
  std::string sSigPathName = Info.GetSigPathName(sigPath);

  CIccProfileSeqDesc::iterator i;
  for (i=m_Descriptions->begin(); i!=m_Descriptions->end(); i++) {
    switch(i->m_technology) {
    case icSigUndefined:  //Technology not defined
    case icSigFilmScanner:
    case icSigDigitalCamera:
    case icSigReflectiveScanner:
    case icSigInkJetPrinter:
    case icSigThermalWaxPrinter:
    case icSigElectrophotographicPrinter:
    case icSigElectrostaticPrinter:
    case icSigDyeSublimationPrinter:
    case icSigPhotographicPaperPrinter:
    case icSigFilmWriter:
    case icSigVideoMonitor:
    case icSigVideoCamera:
    case icSigProjectionTelevision:
    case icSigCRTDisplay:
    case icSigPMDisplay:
    case icSigAMDisplay:
    // ICC.1:2022 Table 29 lists these between 'AMD ' and 'KPCD'; both Validate()
    // lists rejected them as NonCompliant because the enum had no row (#2101).
    case icSigLCDDisplay:
    case icSigOLEDDisplay:
    case icSigPhotoCD:
    case icSigPhotoImageSetter:
    case icSigGravure:
    case icSigOffsetLithography:
    case icSigSilkscreen:
    case icSigFlexography:

    // The same four ICC.1 v4.3 rows CIccTagSignature::Validate already accepts.  Without
    // them a profileSequenceDesc entry recording a legal technology was reported
    // NonCompliant here while the identical signature in a technologyTag validated, and
    // once GetSigName() names them the message read "MotionPictureFilmScanner: Unknown
    // Technology" -- naming the signature and calling it unknown in one line (#2101).
    case icSigMotionPictureFilmScanner:
    case icSigMotionPictureFilmRecorder:
    case icSigDigitalMotionPictureCamera:
    case icSigDigitalCinemaProjector:
      break;

    default:
      {
        sReport += icMsgValidateNonCompliant;
        sReport += sSigPathName;
        snprintf(buf, bufSize, " - %s: Unknown Technology.\n", Info.GetSigName(i->m_technology));
        sReport += buf;
        rv = icMaxStatus(rv, icValidateNonCompliant);
      }
    }

    if (i->m_deviceMfgDesc.m_bNeedsPading) {
      sReport += icMsgValidateNonCompliant;
      sReport += sSigPathName;

      sReport += " Contains non-aligned deviceMfgDesc text tag information\n";

      rv = icMaxStatus(rv, icValidateNonCompliant);
    }

    if (i->m_deviceModelDesc.m_bNeedsPading) {
      sReport += icMsgValidateNonCompliant;
      sReport += sSigPathName;

      sReport += " Contains non-aligned deviceModelDesc text tag information\n";

      rv = icMaxStatus(rv, icValidateNonCompliant);
    }

    // #3128: ICC.1:2022 10.19 asks for a "placeholder" when a component profile has
    // no deviceMfgDescTag or deviceModelDescTag: a multiLocalizedUnicodeType with 0 in
    // the number of names and no records.  CIccTagMultiLocalizedUnicode::Validate
    // warns "Empty tag!" on exactly that, so a sequence following the spec was
    // reported with one warning per placeholder.  A placeholder has no records, so
    // the only other check that Validate() makes on it is the base class's
    // reserved-field check, which still runs.
    CIccProfileDescText *descs[2] = { &i->m_deviceMfgDesc, &i->m_deviceModelDesc };
    const char *descNames[2] = { "deviceMfgDesc", "deviceModelDesc" };
    for (int d = 0; d < 2; d++) {
      CIccTag *pDesc = descs[d]->GetTag();
      std::string sDescPath = sigPath+icGetSigPath(GetType());
      if (!pDesc) {
        // Read() never leaves a description empty, but other builders can (the
        // JSON reader sets one only when its key is present), and Write() then
        // fails.  This used to dereference the null pointer.
        sReport += icMsgValidateCriticalError;
        sReport += sSigPathName;
        sReport += " - Missing ";
        sReport += descNames[d];
        sReport += " text tag.\n";
        rv = icMaxStatus(rv, icValidateCriticalError);
        continue;
      }
      if (pDesc->GetType() == icSigMultiLocalizedUnicodeType &&
          !((CIccTagMultiLocalizedUnicode*)pDesc)->m_Strings->size())
        rv = icMaxStatus(rv, pDesc->CIccTag::Validate(sDescPath, sReport, pProfile));
      else
        rv = icMaxStatus(rv, pDesc->Validate(sDescPath, sReport, pProfile));
    }
  }  

  return rv;
}


/**
 ****************************************************************************
 * Name: CIccResponseCurveStruct::CIccResponseCurveStruct
 * 
 * Purpose: Constructor
 * 
 * Args:
 *  nChannels = number of channels
 * 
 *****************************************************************************
 */
CIccResponseCurveStruct::CIccResponseCurveStruct(icUInt16Number nChannels/*=0*/)
{
  m_nChannels = nChannels;
  m_maxColorantXYZ = (icXYZNumber*)calloc(nChannels, sizeof(icXYZNumber));
  m_Response16ListArray = new CIccResponse16List[nChannels];
}


/**
 ****************************************************************************
 * Name: CIccResponseCurveStruct::CIccResponseCurveStruct
 * 
 * Purpose: Constructor
 *
 * Args:
 *  sig = measurement unit signature indicating the type of measurement data,
 *  nChannels = number of channels
 *****************************************************************************
 */
CIccResponseCurveStruct::CIccResponseCurveStruct(icMeasurementUnitSig sig,icUInt16Number nChannels/*=0*/)
{
  m_nChannels = nChannels;
  m_measurementUnitSig = sig;
  m_maxColorantXYZ = (icXYZNumber*)calloc(nChannels, sizeof(icXYZNumber));
  m_Response16ListArray = new CIccResponse16List[nChannels];
}

/**
 ****************************************************************************
 * Name: CIccResponseCurveStruct::CIccResponseCurveStruct
 * 
 * Purpose: Copy Constructor
 *
 * Args:
 *  IRCS = The CIccTagUnknown object to be copied
 *****************************************************************************
 */
CIccResponseCurveStruct::CIccResponseCurveStruct(const CIccResponseCurveStruct &IRCS)
{
  m_nChannels = IRCS.m_nChannels;
  m_measurementUnitSig = IRCS.m_measurementUnitSig;

  m_maxColorantXYZ = (icXYZNumber*)calloc(m_nChannels, sizeof(icXYZNumber));
  if (m_maxColorantXYZ)
    memcpy(m_maxColorantXYZ, IRCS.m_maxColorantXYZ, m_nChannels*sizeof(icXYZNumber));

  m_Response16ListArray = new CIccResponse16List[m_nChannels];
  for (icUInt32Number i=0; i<m_nChannels; i++)
    m_Response16ListArray[i] = IRCS.m_Response16ListArray[i];
}


/**
 ****************************************************************************
 * Name: CIccResponseCurveStruct::operator=
 * 
 * Purpose: Copy Operator
 *
 * Args:
 *  RespCurveStruct = The CIccResponseCurveStruct object to be copied
 *****************************************************************************
 */
CIccResponseCurveStruct &CIccResponseCurveStruct::operator=(const CIccResponseCurveStruct &RespCurveStruct)
{
  if (&RespCurveStruct == this)
    return *this;

  m_nChannels = RespCurveStruct.m_nChannels;
  m_measurementUnitSig = RespCurveStruct.m_measurementUnitSig;

  free(m_maxColorantXYZ);
  m_maxColorantXYZ = (icXYZNumber*)calloc(m_nChannels, sizeof(icXYZNumber));
  if (m_maxColorantXYZ)
    memcpy(m_maxColorantXYZ, RespCurveStruct.m_maxColorantXYZ, m_nChannels*sizeof(icXYZNumber));

  delete [] m_Response16ListArray;
  m_Response16ListArray = new CIccResponse16List[m_nChannels];
  for (icUInt32Number i=0; i<m_nChannels; i++)
    m_Response16ListArray[i] = RespCurveStruct.m_Response16ListArray[i];

  return *this;
}


/**
 ****************************************************************************
 * Name: CIccResponseCurveStruct::~CIccResponseCurveStruct
 * 
 * Purpose: Destructor
 * 
 *****************************************************************************
 */
CIccResponseCurveStruct::~CIccResponseCurveStruct()
{
  free(m_maxColorantXYZ);
  delete [] m_Response16ListArray;
}


/**
 ****************************************************************************
 * Name: CIccResponseCurveStruct::Read
 * 
 * Purpose: Read in the tag contents into a data block
 * 
 * Args:
 *  size - # of bytes in tag,
 *  pIO - IO object to read tag from
 * 
 * Return: 
 *  true = successful, false = failure
 *****************************************************************************
 */
bool CIccResponseCurveStruct::Read(icUInt32Number size, CIccIO *pIO)
{
  if (!m_nChannels)
    return false;

  // A channel may have no measurements. Those that there are get checked below.
  if (sizeof(icTagTypeSignature) + 
      m_nChannels * (sizeof(icUInt32Number) +
        sizeof(icXYZNumber)) > size)
    return false;

  if (!pIO) {
    return false;
  }
 
  if (!pIO->Read32(&m_measurementUnitSig))
    return false;

  icUInt32Number* nMeasurements = new (std::nothrow) icUInt32Number[m_nChannels];
  if (!nMeasurements)
    return false;

  if (pIO->Read32(&nMeasurements[0],m_nChannels) != m_nChannels) {
    delete[] nMeasurements;
    return false;
  }

  // The measurements must fit, or they would be read from what follows the tag
  icUInt64Number nLeft = size - sizeof(icTagTypeSignature) -
                         m_nChannels * (sizeof(icUInt32Number) + sizeof(icXYZNumber));
  for (int i = 0; i<m_nChannels; i++) {
    const icUInt64Number nBytes = (icUInt64Number)nMeasurements[i] * sizeof(icResponse16Number);
    if (nBytes > nLeft) {
      delete[] nMeasurements;
      return false;
    }
    nLeft -= nBytes;
  }

  icUInt32Number nNum32 = m_nChannels*sizeof(icXYZNumber)/sizeof(icS15Fixed16Number);
  if (pIO->Read32(&m_maxColorantXYZ[0], nNum32) != nNum32) {
    delete[] nMeasurements;
    return false;
  }

  icResponse16Number nResponse16 = {};
  CIccResponse16List nResponseList;

  for (int i = 0; i<m_nChannels; i++) {
    if (!nResponseList.empty())
      nResponseList.clear();
    for (int j=0; j<(int)nMeasurements[i]; j++) {
      if (!pIO->Read16(&nResponse16.deviceCode) ||
         !pIO->Read16(&nResponse16.reserved)   ||
         !pIO->Read32(&nResponse16.measurementValue)) {
        delete[] nMeasurements;
        return false;
      }
      nResponseList.push_back(nResponse16);
    }
    m_Response16ListArray[i] = nResponseList;
  }

  delete [] nMeasurements;
  return true;
}


/**
 ****************************************************************************
 * Name: CIccResponseCurveStruct::Write
 * 
 * Purpose: Write the tag to a file
 * 
 * Args: 
 *  pIO - The IO object to write tag to.
 * 
 * Return: 
 *  true = succesful, false = failure
 *****************************************************************************
 */
bool CIccResponseCurveStruct::Write(CIccIO *pIO)
{
  if (!m_nChannels)
    return false;
  
  icMeasurementUnitSig sig = GetMeasurementType();

  if (!pIO) {
    return false;
  }

  if (!pIO->Write32(&sig))
    return false;

  if (m_nChannels) {

    icUInt32Number* nMeasurements = new (std::nothrow) icUInt32Number[m_nChannels];
    if (!nMeasurements)
      return false;
    
    for (int i=0; i<m_nChannels; i++)
      nMeasurements[i] = (icUInt32Number)m_Response16ListArray[i].size();

    if (pIO->Write32(&nMeasurements[0],m_nChannels) != m_nChannels)
      return false;
    delete [] nMeasurements;

    icUInt32Number nNum32 = m_nChannels*sizeof(icXYZNumber)/sizeof(icS15Fixed16Number);
    if (pIO->Write32(&m_maxColorantXYZ[0], nNum32) != nNum32)
      return false;
  }
  else
    return false;

  CIccResponse16List nResponseList;
  CIccResponse16List::iterator j;

  for (int i = 0; i<m_nChannels; i++) {
    nResponseList = m_Response16ListArray[i];
    for (j=nResponseList.begin(); j!=nResponseList.end(); j++) {
      if (!pIO->Write16(&j->deviceCode) ||
         !pIO->Write16(&j->reserved)   ||
         !pIO->Write32(&j->measurementValue))
        return false;
    }
    nResponseList.clear();
  }

  return true;
}


/**
 ****************************************************************************
 * Name: CIccResponseCurveStruct::Describe
 * 
 * Purpose: Dump data associated with the tag to a string
 * 
 * Args: 
 *  sDescription - string to concatenate tag dump to
 *****************************************************************************
 */
void CIccResponseCurveStruct::Describe(std::string &sDescription, int /* nVerboseness */)
{
  const size_t bufSize = 128;
  icChar buf[bufSize];
  CIccInfo Fmt;
  CIccResponse16List nResponseList;
  CIccResponse16List::iterator j;

  sDescription += "Measurement Unit: ";
  sDescription += Fmt.GetMeasurementUnit((icSignature)GetMeasurementType()); sDescription += "\n";

  
  for (int i=0; i<m_nChannels; i++) {
    nResponseList = m_Response16ListArray[i];

    sDescription += "\n";
    snprintf(buf, bufSize, "Maximum Colorant XYZ Measurement for Channel-%d : X=%.4lf, Y=%.4lf, Z=%.4lf\n", i+1,
      icFtoD(m_maxColorantXYZ[i].X), icFtoD(m_maxColorantXYZ[i].Y), icFtoD(m_maxColorantXYZ[i].Z));
    sDescription += buf;

    snprintf(buf, bufSize, "Number of Measurements for Channel-%d : %zu\n", i+1, nResponseList.size());
    sDescription += buf;

    snprintf(buf, bufSize, "Measurement Data for Channel-%d follows:\n", i+1);
    sDescription += buf;

    for (j=nResponseList.begin(); j!=nResponseList.end(); j++) {
      snprintf(buf, bufSize, "Device Value= %u : Measurement Value= %.4lf\n", j->deviceCode, icFtoD(j->measurementValue));
      sDescription += buf;
    }
  }
}


/**
******************************************************************************
* Name: CIccResponseCurveStruct::Validate
* 
* Purpose: Check tag data validity.
* 
* Args: 
*  sig = signature of tag being validated,
*  sReport = String to add report information to
* 
* Return: 
*  icValidateStatusOK if valid, or other error status.
******************************************************************************
*/
icValidateStatus CIccResponseCurveStruct::Validate(std::string &sReport)
{
  icValidateStatus rv = icValidateOK;

  CIccInfo Info;
  std::string sSigName = Info.GetSigName(m_measurementUnitSig);
  switch(m_measurementUnitSig) {
  case icSigStatusA:
  case icSigStatusE:
  case icSigStatusI:
  case icSigStatusT:
  case icSigStatusM:
  case icSigDN:
  case icSigDNP:
  case icSigDNN:
  case icSigDNNP:
    break;

  default:
    sReport += icMsgValidateNonCompliant;
    sReport += sSigName;
    sReport += " - Unknown measurement unit signature.\n";
    rv = icMaxStatus(rv, icValidateNonCompliant);
  }

  if (!m_nChannels) {
    sReport += icMsgValidateNonCompliant;
    sReport += sSigName;
    sReport += " - Incorrect number of channels.\n";
    rv = icMaxStatus(rv, icValidateNonCompliant);
    return rv;
  }
  for (int i=0; i<m_nChannels; i++) {
    rv = icMaxStatus(rv, Info.CheckData(sReport, m_maxColorantXYZ[i], "Max Colorant XYZ"));
  }

  return rv;
}



/**
 ****************************************************************************
 * Name: CIccTagResponseCurveSet16::CIccTagResponseCurveSet16
 * 
 * Purpose: Constructor
 * 
 *****************************************************************************
 */
CIccTagResponseCurveSet16::CIccTagResponseCurveSet16()
{
  m_nChannels = 0;

  m_ResponseCurves = new(CIccResponseCurveSet);
  m_Curve = new(CIccResponseCurveSetIter);
  m_Curve->inited = false;
}


/**
 ****************************************************************************
 * Name: CIccTagResponseCurveSet16::CIccTagResponseCurveSet16
 * 
 * Purpose: Copy Constructor
 *
 * Args:
 *  ITRCS = The CIccTagResponseCurveSet16 object to be copied
 *****************************************************************************
 */
CIccTagResponseCurveSet16::CIccTagResponseCurveSet16(const CIccTagResponseCurveSet16 &ITRCS)
{
  m_nChannels = ITRCS.m_nChannels;
  m_ResponseCurves = new(CIccResponseCurveSet);
  *m_ResponseCurves = *ITRCS.m_ResponseCurves;
  m_Curve = new(CIccResponseCurveSetIter);
  *m_Curve = *ITRCS.m_Curve;
}


/**
 ****************************************************************************
 * Name: CIccTagResponseCurveSet16::operator=
 * 
 * Purpose: Copy Operator
 *
 * Args:
 *  RespCurveSet16Tag = The CIccTagResponseCurveSet16 object to be copied
 *****************************************************************************
 */
CIccTagResponseCurveSet16 &CIccTagResponseCurveSet16::operator=(const CIccTagResponseCurveSet16 &RespCurveSet16Tag)
{
  if (&RespCurveSet16Tag == this)
    return *this;

  if (!m_ResponseCurves->empty())
    m_ResponseCurves->clear();

  m_nChannels = RespCurveSet16Tag.m_nChannels;
  *m_ResponseCurves = *RespCurveSet16Tag.m_ResponseCurves;
  *m_Curve = *RespCurveSet16Tag.m_Curve;

  return *this;
}


/**
 ****************************************************************************
 * Name: CIccTagResponseCurveSet16::~CIccTagResponseCurveSet16
 * 
 * Purpose: Destructor
 * 
 *****************************************************************************
 */
CIccTagResponseCurveSet16::~CIccTagResponseCurveSet16()
{
  if (!m_ResponseCurves->empty())
    m_ResponseCurves->clear();

  delete m_ResponseCurves;
  delete m_Curve;
}


/**
 ****************************************************************************
 * Name: CIccTagResponseCurveSet16::Read
 * 
 * Purpose: Read in the tag contents into a data block
 * 
 * Args:
 *  size - # of bytes in tag,
 *  pIO - IO object to read tag from
 * 
 * Return: 
 *  true = successful, false = failure
 *****************************************************************************
 */
bool CIccTagResponseCurveSet16::Read(icUInt32Number size, CIccIO *pIO)
{
  icTagTypeSignature sig;

  if (!pIO)
    return false;
  size_t startPos = pIO->Tell();

  unsigned long headerSize = sizeof(icTagTypeSignature) +
                             sizeof(icUInt32Number) +
                             sizeof(icUInt16Number) * 2;
  if (headerSize > size)
    return false;

  if (!pIO->Read32(&sig) ||
      !pIO->Read32(&m_nReserved))
    return false;

  icUInt16Number nCountMeasmntTypes;
  
  if (!pIO->Read16(&m_nChannels) ||
      !pIO->Read16(&nCountMeasmntTypes))
    return false;
  
  if ((icUInt32Number)nCountMeasmntTypes * sizeof(icUInt32Number) > size - headerSize)
    return false;

  std::unique_ptr<icUInt32Number[]> nOffset(
    nCountMeasmntTypes ? new (std::nothrow) icUInt32Number[nCountMeasmntTypes]
                      : NULL);
  if (nCountMeasmntTypes && !nOffset)
    return false;

  if (nCountMeasmntTypes &&
      pIO->Read32(nOffset.get(), nCountMeasmntTypes) != nCountMeasmntTypes) {
    return false;
  }

  CIccResponseCurveStruct entry;
  icUInt64Number nCurveBytes = 0;

  for (icUInt16Number i=0; i<nCountMeasmntTypes; i++) {
    if ( (nOffset[i] + (size_t)4) > size) {
      return false;
    }
    // nOffset[i] is TAG-RELATIVE and is already bounded against the tag length by the
    // check above.  offsetCalc is an ABSOLUTE file position, so the only thing left to
    // bound it against is what the IO layer can address; comparing it with `size` -- the
    // tag's byte length -- rejected every ordinary profile carrying this tag.  The resp
    // tag iccFromXml writes sits at file offset 396 with size 44 and curve offset 16, so
    // this computed 412 > 44 and returned false: iccToXml and iccToJson both reported
    // "Unable to read" and iccDumpProfile reported the tag "not found", for a tag whose
    // bytes are correct (#2399).  A tag can only fail this way when its own file offset
    // exceeds its length, which is true of essentially every real tag.
    size_t offsetCalc = startPos + nOffset[i];
    if (offsetCalc > 0xFFFFFFFFULL) {
      return false;
    }
    if (pIO->Seek(startPos + nOffset[i], icSeekSet) < 0)
      return false;
    entry = CIccResponseCurveStruct(m_nChannels);
    if (!entry.Read(size-nOffset[i], pIO)) {
      return false;
    }

    // Measurement types may have the same offset, but each keeps a copy of the curves.
    // Count what goes beyond the size of the tag toward the limit of the profile.
    const icUInt32Number nRead = (icUInt32Number)(pIO->Tell() - (startPos + nOffset[i]));
    nCurveBytes += nRead;
    if (nCurveBytes > size && !CIccTagReadBudget::Charge(nRead))
      return false;

    m_ResponseCurves->push_back(entry);
  }
  m_Curve->inited = false;

  return true;
}


/**
 ****************************************************************************
 * Name: CIccTagResponseCurveSet16::Write
 * 
 * Purpose: Write the tag to a file
 * 
 * Args: 
 *  pIO - The IO object to write tag to.
 * 
 * Return: 
 *  true = succesful, false = failure
 *****************************************************************************
 */
bool CIccTagResponseCurveSet16::Write(CIccIO *pIO)
{
  if (!pIO || !m_ResponseCurves ||
      m_ResponseCurves->size() > (std::numeric_limits<icUInt16Number>::max)()) {
    return false;
  }

  icTagTypeSignature sig = GetType();
  icUInt16Number nCountMeasmntTypes = (icUInt16Number)m_ResponseCurves->size();

  size_t startPos = pIO->GetLength();

  if (!pIO->Write32(&sig) ||
      !pIO->Write32(&m_nReserved))
    return false;


  if (!pIO->Write16(&m_nChannels) ||
      !pIO->Write16(&nCountMeasmntTypes))
    return false;

  size_t offsetPos = pIO->GetLength();
  std::unique_ptr<icUInt32Number[]> nOffset(
    nCountMeasmntTypes ? new (std::nothrow) icUInt32Number[nCountMeasmntTypes]
                      : NULL);
  if (nCountMeasmntTypes && !nOffset)
    return false;

  int j;
  for (j=0; j<nCountMeasmntTypes; j++) {
    nOffset[j] = 0;
    if (!pIO->Write32(&nOffset[j]))
      return false;
  }

  CIccResponseCurveSet::iterator i;

  for (i=m_ResponseCurves->begin(), j=0; i!=m_ResponseCurves->end(); i++, j++) {
    size_t currentPos = pIO->GetLength();
    if (currentPos < startPos ||
        currentPos - startPos > (std::numeric_limits<icUInt32Number>::max)())
      return false;
    nOffset[j] = (icUInt32Number)(currentPos - startPos);
    if (!i->Write(pIO))
      return false;
  }

  size_t endPos = pIO->GetLength();

  if (pIO->Seek(offsetPos,icSeekSet)<0)
    return false;

  for (j=0; j<nCountMeasmntTypes; j++) {
    if (!pIO->Write32(&nOffset[j]))
      return false;
  }

  if (pIO->Seek(endPos,icSeekSet)<0)
    return false;

  return true;
}


/**
 ****************************************************************************
 * Name: CIccTagResponseCurveSet16::Describe
 * 
 * Purpose: Dump data associated with the tag to a string
 * 
 * Args: 
 *  sDescription - string to concatenate tag dump to
 *****************************************************************************
 */
void CIccTagResponseCurveSet16::Describe(std::string &sDescription, int nVerboseness)
{
  CIccResponseCurveSet::iterator i;
  const size_t bufSize = 128;
  icChar buf[bufSize];

  snprintf(buf, bufSize, "Number of Channels: %u\n", m_nChannels);
  sDescription += buf;

  snprintf(buf, bufSize, "Number of Measurement Types used: %zu\n", m_ResponseCurves->size() );
  sDescription += buf;

  int count = 0;
  for (i=m_ResponseCurves->begin(); i!=m_ResponseCurves->end(); i++, count++) {
     sDescription += "\n";

    snprintf(buf, bufSize, "Response Curve for measurement type [%d] follows:\n", count+1);
    sDescription += buf;

    i->Describe(sDescription, nVerboseness);
  }
}


/**
 ****************************************************************************
 * Name: CIccTagResponseCurveSet16::SetNumChannels
 * 
 * Purpose: Sets the number of channels. This will delete any prior Response
 *  curves from the set.
 * 
 * Args: 
 *  nChannels = number of channels
 *****************************************************************************
 */
void CIccTagResponseCurveSet16::SetNumChannels(icUInt16Number nChannels)
{
  m_nChannels = nChannels;

  if (!m_ResponseCurves->empty())
    m_ResponseCurves->clear();
}


/**
 ****************************************************************************
 * Name: CIccTagResponseCurveSet16::NewResponseCurves
 * 
 * Purpose: Creates and adds a new set of response curves to the list. 
 *  SetNumChannels() must be called before calling this function.
 * 
 * Args: 
 *  sig = measurement unit signature
 *****************************************************************************
 */
CIccResponseCurveStruct *CIccTagResponseCurveSet16::NewResponseCurves(icMeasurementUnitSig sig)
{
  if (!m_nChannels)
    return NULL;

  CIccResponseCurveStruct *pResponseCurveStruct;
  pResponseCurveStruct = GetResponseCurves(sig);

  if (pResponseCurveStruct)
    return pResponseCurveStruct;

  CIccResponseCurveStruct entry;
  entry = CIccResponseCurveStruct(sig, m_nChannels);
  m_ResponseCurves->push_back(entry);
  m_Curve->inited = false;

  return GetResponseCurves(sig);
}


/**
 ****************************************************************************
 * Name: CIccTagResponseCurveSet16::GetResponseCurves
 * 
 * Purpose: Returns pointer to the requested set of response curves
 * 
 * Args: 
 *  sig = measurement unit signature of the response curve set desired
 *****************************************************************************
 */
CIccResponseCurveStruct *CIccTagResponseCurveSet16::GetResponseCurves(icMeasurementUnitSig sig)
{
  if (!m_nChannels)
    return NULL;

  CIccResponseCurveSet::iterator i;

  for (i=m_ResponseCurves->begin(); i!=m_ResponseCurves->end(); i++) {
    if (i->GetMeasurementType() == sig)
      return (i->GetThis());
  }

  return NULL;
}


/**
 ****************************************************************************
 * Name: CIccTagResponseCurveSet16::GetFirstCurves
 * 
 * Purpose: Returns pointer to the first set of response curves in the list.
 * 
 *****************************************************************************
 */
CIccResponseCurveStruct *CIccTagResponseCurveSet16::GetFirstCurves()
{
  if (!m_Curve)
    return NULL;

  m_Curve->item = m_ResponseCurves->begin();
  if (m_Curve->item == m_ResponseCurves->end()) {
    m_Curve->inited = false;
    return NULL;
  }
  m_Curve->inited = true;
  return m_Curve->item->GetThis();
}


/**
 ****************************************************************************
 * Name: CIccTagResponseCurveSet16::GetNextCurves
 * 
 * Purpose: Serves as an iterator for the list containing response curves.
 *   GetFirstCurves() must be called before calling this function.
 * 
 *****************************************************************************
 */
CIccResponseCurveStruct *CIccTagResponseCurveSet16::GetNextCurves()
{
  if (!m_Curve || !m_Curve->inited)
    return NULL;

  m_Curve->item++;
  if (m_Curve->item==m_ResponseCurves->end()) {
    m_Curve->inited = false;
    return NULL;
  }
  return m_Curve->item->GetThis();
}


/**
 ****************************************************************************
 * Name: CIccTagResponseCurveSet16::GetNumResponseCurveTypes
 * 
 * Purpose: Get the number of response curve types.
 *   
 *****************************************************************************
 */
icUInt16Number CIccTagResponseCurveSet16::GetNumResponseCurveTypes() const
{
  return(icUInt16Number) m_ResponseCurves->size();
}


/**
******************************************************************************
* Name: CIccTagResponseCurveSet16::Validate
* 
* Purpose: Check tag data validity.
* 
* Args: 
*  sig = signature of tag being validated,
*  sReport = String to add report information to
* 
* Return: 
*  icValidateStatusOK if valid, or other error status.
******************************************************************************
*/
icValidateStatus CIccTagResponseCurveSet16::Validate(std::string sigPath, std::string &sReport, const CIccProfile* pProfile/*=NULL*/) const
{
  icValidateStatus rv = CIccTag::Validate(sigPath, sReport, pProfile);

  CIccInfo Info;
  std::string sSigPathName = Info.GetSigPathName(sigPath);

  if (!pProfile) {
    sReport += icMsgValidateWarning;
    sReport += sSigPathName;
    sReport += " - Tag validation incomplete: Pointer to profile unavailable.\n";
    rv = icMaxStatus(rv, icValidateWarning);
    return rv;
  }

  if (m_nChannels!=icGetSpaceSamples(pProfile->m_Header.colorSpace)) {
    sReport += icMsgValidateWarning;
    sReport += sSigPathName;
    sReport += " - Incorrect number of channels.\n";
  }

  if (!GetNumResponseCurveTypes()) {
    sReport += icMsgValidateWarning;
    sReport += sSigPathName;
    sReport += " - Empty Tag!.\n";
    rv = icMaxStatus(rv, icValidateWarning);
  }
  else {
    CIccResponseCurveSet::iterator i;
    for (i=m_ResponseCurves->begin(); i!=m_ResponseCurves->end(); i++) {
      rv = icMaxStatus(rv, i->Validate(sReport));
    }
  }

  return rv;
}


/**
 ****************************************************************************
 * Name: CIccTagSpectralDataInfo::CIccTagSpectralDataInfo
 * 
 * Purpose: Constructor
 * 
 *****************************************************************************
 */
CIccTagSpectralDataInfo::CIccTagSpectralDataInfo()
{
  m_nSig = 0;
  memset(&m_spectralRange, 0, sizeof(m_spectralRange));
  memset(&m_biSpectralRange, 0, sizeof(m_biSpectralRange));
}



/**
 ****************************************************************************
 * Name: CIccTagSpectralDataInfo::CIccTagSpectralDataInfo
 * 
 * Purpose: Copy Constructor
 *
 * Args:
 *  ITS = The CIccTagSpectralDataInfo object to be copied
 *****************************************************************************
 */
CIccTagSpectralDataInfo::CIccTagSpectralDataInfo(const CIccTagSpectralDataInfo &ITS)
{
  m_nSig = ITS.m_nSig;
  m_spectralRange = ITS.m_spectralRange;
  m_biSpectralRange = ITS.m_biSpectralRange;
}



/**
 ****************************************************************************
 * Name: CIccTagSpectralDataInfo::operator=
 * 
 * Purpose: Copy Operator
 *
 * Args:
 *  SignatureTag = The CIccTagSignature object to be copied
 *****************************************************************************
 */
CIccTagSpectralDataInfo &CIccTagSpectralDataInfo::operator=(const CIccTagSpectralDataInfo &ITS)
{
  if (&ITS == this)
    return *this;

  m_nSig = ITS.m_nSig;
  m_spectralRange = ITS.m_spectralRange;
  m_biSpectralRange = ITS.m_biSpectralRange;

  return *this;
}


/**
 ****************************************************************************
 * Name: CIccTagSpectralDataInfo::~CIccTagSpectralDataInfo
 * 
 * Purpose: Destructor
 * 
 *****************************************************************************
 */
CIccTagSpectralDataInfo::~CIccTagSpectralDataInfo()
{
}

/**
 ****************************************************************************
 * Name: CIccTagSpectralDataInfo::Read
 * 
 * Purpose: Read in the tag contents into a data block
 * 
 * Args:
 *  size - # of bytes in tag,
 *  pIO - IO object to read tag from
 * 
 * Return: 
 *  true = successful, false = failure
 *****************************************************************************
 */
bool CIccTagSpectralDataInfo::Read(icUInt32Number size, CIccIO *pIO)
{
  icTagTypeSignature sig;

  if (sizeof(icTagTypeSignature) + 2*sizeof(icUInt32Number) + 6*sizeof(icUInt16Number) > size)
    return false;

  if (!pIO) {
    m_nSig = 0; 
    memset(&m_spectralRange, 0, sizeof(m_spectralRange));
    memset(&m_biSpectralRange, 0, sizeof(m_biSpectralRange));
    return false;
  }

  if (!pIO->Read32(&sig))
    return false;

  if (!pIO->Read32(&m_nReserved))
    return false;

  if (!pIO->Read32(&m_nSig))
    return false;

  if (!pIO->Read16(&m_spectralRange.start))
    return false;

  if (!pIO->Read16(&m_spectralRange.end))
    return false;

  if (!pIO->Read16(&m_spectralRange.steps))
    return false;

  if (!pIO->Read16(&m_biSpectralRange.start))
    return false;

  if (!pIO->Read16(&m_biSpectralRange.end))
    return false;

  if (!pIO->Read16(&m_biSpectralRange.steps))
    return false;

  return true;
}

/**
 ****************************************************************************
 * Name: CIccTagSpectralDataInfo::Write
 * 
 * Purpose: Write the tag to a file
 * 
 * Args: 
 *  pIO - The IO object to write tag to.
 * 
 * Return: 
 *  true = succesful, false = failure
 *****************************************************************************
 */
bool CIccTagSpectralDataInfo::Write(CIccIO *pIO)
{
  icTagTypeSignature sig = GetType();

  if (!pIO)
   return false;

  if (!pIO->Write32(&sig))
   return false;

  if (!pIO->Write32(&m_nReserved))
    return false;

  if (!pIO->Write32(&m_nSig))
    return false;

  if (!pIO->Write16(&m_spectralRange.start))
    return false;

  if (!pIO->Write16(&m_spectralRange.end))
    return false;

  if (!pIO->Write16(&m_spectralRange.steps))
    return false;

  if (!pIO->Write16(&m_biSpectralRange.start))
    return false;

  if (!pIO->Write16(&m_biSpectralRange.end))
    return false;

  if (!pIO->Write16(&m_biSpectralRange.steps))
    return false;
  return true;
}


/**
 ****************************************************************************
 * Name: CIccTagSpectralDataInfo::Describe
 * 
 * Purpose: Dump data associated with the tag to a string
 * 
 * Args: 
 *  sDescription - string to concatenate tag dump to
 *****************************************************************************
 */
void CIccTagSpectralDataInfo::Describe(std::string &sDescription, int /* nVerboseness */)
{
  const size_t bufSize = 256;
  icChar buf[bufSize];

  sDescription += "ColorSignature: ";
  sDescription += icGetColorSigStr(buf, bufSize, m_nSig);
  sDescription += "\n";

  snprintf(buf, bufSize, "SpectralRange: start %fnm end %fnm with %d steps\n", icF16toF(m_spectralRange.start), icF16toF(m_spectralRange.end), m_spectralRange.steps);
  sDescription += buf;
  if (m_biSpectralRange.steps) {
    snprintf(buf, bufSize, "BiSpectralRange: start %fnm end %fnm with %d steps\n", icF16toF(m_spectralRange.start), icF16toF(m_spectralRange.end), m_spectralRange.steps);
    sDescription += buf;
  }
}


/**
******************************************************************************
* Name: CIccTagSpectralDataInfo::Validate
* 
* Purpose: Check tag data validity.
* 
* Args: 
*  sig = signature of tag being validated,
*  sReport = String to add report information to
* 
* Return: 
*  icValidateStatusOK if valid, or other error status.
******************************************************************************
*/
icValidateStatus CIccTagSpectralDataInfo::Validate(std::string sigPath, std::string &sReport, const CIccProfile* pProfile/*=NULL*/) const
{
  icValidateStatus rv = CIccTag::Validate(sigPath, sReport, pProfile);

  CIccInfo Info;
  std::string sSigPathName = Info.GetSigPathName(sigPath);
  icSignature sig = icGetFirstSigPathSig(sigPath);

  if (sig==icSigSpectralDataInfoTag && pProfile && pProfile->m_Header.spectralPCS) {
    const icHeader *pHdr = &pProfile->m_Header;

    if (m_nSig != pHdr->spectralPCS ||
        memcmp(&m_spectralRange, &pHdr->spectralRange, sizeof(m_spectralRange)) ||
        memcmp(&m_biSpectralRange, &pHdr->biSpectralRange, sizeof(m_biSpectralRange))) {
      sReport += icMsgValidateCriticalError;
      sReport += sSigPathName;
      sReport += " - SpectralDataInfo should be the same as the profile spectralPCS.\n";
      rv = icMaxStatus(rv, icValidateCriticalError);
    }
  }
  rv = icMaxStatus(rv, Info.CheckData(sReport, m_spectralRange, "Spectral Range"));
  if (m_biSpectralRange.steps)
    rv = icMaxStatus(rv, Info.CheckData(sReport, m_biSpectralRange, "Bispectral Range"));
  return rv;
}


/**
 ****************************************************************************
 * Name: CIccTagSpectralRange::CIccTagSpectralRange
 *
 * Purpose: Constructor
 *
 *****************************************************************************
 */
CIccTagSpectralRange::CIccTagSpectralRange()
{
  m_nReserved = 0;
  memset(&m_spectralRange, 0, sizeof(m_spectralRange));
  memset(&m_biSpectralRange, 0, sizeof(m_biSpectralRange));
}


/**
 ****************************************************************************
 * Name: CIccTagSpectralRange::CIccTagSpectralRange
 *
 * Purpose: Copy Constructor
 *
 * Args:
 *  ITSR = The CIccTagSpectralRange object to be copied
 *****************************************************************************
 */
CIccTagSpectralRange::CIccTagSpectralRange(const CIccTagSpectralRange &ITSR)
{
  m_nReserved = ITSR.m_nReserved;
  m_spectralRange = ITSR.m_spectralRange;
  m_biSpectralRange = ITSR.m_biSpectralRange;
}


/**
 ****************************************************************************
 * Name: CIccTagSpectralRange::operator=
 *
 * Purpose: Copy Operator
 *
 * Args:
 *  SpectralRangeTag = The CIccTagSpectralRange object to be copied
 *****************************************************************************
 */
CIccTagSpectralRange &CIccTagSpectralRange::operator=(const CIccTagSpectralRange &SpectralRangeTag)
{
  if (&SpectralRangeTag == this)
    return *this;

  m_nReserved = SpectralRangeTag.m_nReserved;
  m_spectralRange = SpectralRangeTag.m_spectralRange;
  m_biSpectralRange = SpectralRangeTag.m_biSpectralRange;

  return *this;
}


/**
 ****************************************************************************
 * Name: CIccTagSpectralRange::~CIccTagSpectralRange
 *
 * Purpose: Destructor
 *
 *****************************************************************************
 */
CIccTagSpectralRange::~CIccTagSpectralRange()
{
}


/**
 ****************************************************************************
 * Name: CIccTagSpectralRange::Read
 *
 * Purpose: Read in the tag contents into a data block
 *
 * Args:
 *  size - # of bytes in tag,
 *  pIO - IO object to read tag from
 *
 * Return:
 *  true = successful, false = failure
 *****************************************************************************
 */
bool CIccTagSpectralRange::Read(icUInt32Number size, CIccIO *pIO)
{
  icTagTypeSignature sig;

  // spectralRangeType is a fixed 20-byte structure (Table W): type signature,
  // 4 reserved bytes, then two icSpectralRange (6 bytes each).
  if (sizeof(icTagTypeSignature) + sizeof(icUInt32Number) + 6*sizeof(icUInt16Number) > size)
    return false;

  if (!pIO) {
    m_nReserved = 0;
    memset(&m_spectralRange, 0, sizeof(m_spectralRange));
    memset(&m_biSpectralRange, 0, sizeof(m_biSpectralRange));
    return false;
  }

  if (!pIO->Read32(&sig))
    return false;

  if (!pIO->Read32(&m_nReserved))
    return false;

  if (!pIO->Read16(&m_spectralRange.start))
    return false;

  if (!pIO->Read16(&m_spectralRange.end))
    return false;

  if (!pIO->Read16(&m_spectralRange.steps))
    return false;

  if (!pIO->Read16(&m_biSpectralRange.start))
    return false;

  if (!pIO->Read16(&m_biSpectralRange.end))
    return false;

  if (!pIO->Read16(&m_biSpectralRange.steps))
    return false;

  return true;
}


/**
 ****************************************************************************
 * Name: CIccTagSpectralRange::Write
 *
 * Purpose: Write the tag to a file
 *
 * Args:
 *  pIO - The IO object to write tag to.
 *
 * Return:
 *  true = succesful, false = failure
 *****************************************************************************
 */
bool CIccTagSpectralRange::Write(CIccIO *pIO)
{
  icTagTypeSignature sig = GetType();

  if (!pIO)
    return false;

  if (!pIO->Write32(&sig))
    return false;

  if (!pIO->Write32(&m_nReserved))
    return false;

  if (!pIO->Write16(&m_spectralRange.start))
    return false;

  if (!pIO->Write16(&m_spectralRange.end))
    return false;

  if (!pIO->Write16(&m_spectralRange.steps))
    return false;

  if (!pIO->Write16(&m_biSpectralRange.start))
    return false;

  if (!pIO->Write16(&m_biSpectralRange.end))
    return false;

  if (!pIO->Write16(&m_biSpectralRange.steps))
    return false;

  return true;
}


/**
 ****************************************************************************
 * Name: CIccTagSpectralRange::Describe
 *
 * Purpose: Dump data associated with the tag to a string
 *
 * Args:
 *  sDescription - string to concatenate tag dump to
 *****************************************************************************
 */
void CIccTagSpectralRange::Describe(std::string &sDescription, int /* nVerboseness */)
{
  const size_t bufSize = 256;
  icChar buf[bufSize];

  snprintf(buf, bufSize, "SpectralRange: start %fnm end %fnm with %d steps\n", icF16toF(m_spectralRange.start), icF16toF(m_spectralRange.end), m_spectralRange.steps);
  sDescription += buf;
  if (m_biSpectralRange.steps) {
    snprintf(buf, bufSize, "BiSpectralRange: start %fnm end %fnm with %d steps\n", icF16toF(m_biSpectralRange.start), icF16toF(m_biSpectralRange.end), m_biSpectralRange.steps);
    sDescription += buf;
  }
}


/**
******************************************************************************
* Name: CIccTagSpectralRange::Validate
*
* Purpose: Check tag data validity.
*
* Args:
*  sig = signature of tag being validated,
*  sReport = String to add report information to
*
* Return:
*  icValidateStatusOK if valid, or other error status.
******************************************************************************
*/
icValidateStatus CIccTagSpectralRange::Validate(std::string sigPath, std::string &sReport, const CIccProfile* pProfile/*=NULL*/) const
{
  icValidateStatus rv = CIccTag::Validate(sigPath, sReport, pProfile);

  CIccInfo Info;
  std::string sSigPathName = Info.GetSigPathName(sigPath);

  rv = icMaxStatus(rv, Info.CheckData(sReport, m_spectralRange, "Spectral Range"));
  if (m_biSpectralRange.steps)
    rv = icMaxStatus(rv, Info.CheckData(sReport, m_biSpectralRange, "Bispectral Range"));

  return rv;
}


/**
 ****************************************************************************
 * Name: CIccTagSpectralViewingConditions::CIccTagSpectralViewingConditions
 *
 * Purpose: Constructor
 *
 *****************************************************************************
 */
CIccTagSpectralViewingConditions::CIccTagSpectralViewingConditions()
{
  m_stdObserver = icStdObs1931TwoDegrees;
  m_observerRange.start = 0;
  m_observerRange.end = 0;
  m_observerRange.steps = 0;
  m_observer = NULL;

  m_stdIlluminant = icIlluminantD50;
  m_colorTemperature = 5000.0f;

  m_illuminantRange.start = 0;
  m_illuminantRange.end = 0;
  m_illuminantRange.steps = 0;

  m_illuminant = 0;

  m_illuminantXYZ.X = 0;
  m_illuminantXYZ.Y = 0;
  m_illuminantXYZ.Z = 0;

  m_surroundXYZ.X = 0;
  m_surroundXYZ.Y = 0;
  m_surroundXYZ.Z = 0;

  m_reserved2 = 0;
  m_reserved3 = 0;
}


/**
 ****************************************************************************
 * Name: CIccTagSpectralViewingConditions::CIccTagSpectralViewingConditions
 * 
 * Purpose: Copy Constructor
 *
 * Args:
 *  SVCT = The CIccTagSpectralViewingConditions object to be copied
 *****************************************************************************
 */
CIccTagSpectralViewingConditions::CIccTagSpectralViewingConditions(const CIccTagSpectralViewingConditions &SVCT)
{
  m_stdObserver = SVCT.m_stdObserver;
  m_observerRange = SVCT.m_observerRange;

  if (SVCT.m_observer && SVCT.m_observerRange.steps) {
    m_observer = new (std::nothrow) icFloat32Number[SVCT.m_observerRange.steps*3];
    if (m_observer) {
      memcpy(m_observer, SVCT.m_observer, SVCT.m_observerRange.steps*3*sizeof(icFloat32Number));
    }
  }
  else {
    m_observer = NULL;
  }

  m_stdIlluminant = SVCT.m_stdIlluminant;
  m_colorTemperature = SVCT.m_colorTemperature;

  if (SVCT.m_illuminant && SVCT.m_illuminantRange.steps) {
    m_illuminant = new (std::nothrow) icFloat32Number[SVCT.m_illuminantRange.steps];
    if (m_illuminant) {
      memcpy(m_illuminant, SVCT.m_illuminant, SVCT.m_illuminantRange.steps*sizeof(icFloat32Number));
    }
  }
  else {
    m_illuminant = NULL;
  }

  m_illuminantXYZ = SVCT.m_illuminantXYZ;
  m_surroundXYZ = SVCT.m_surroundXYZ;
  m_illuminantRange = SVCT.m_illuminantRange;

  m_reserved2 = SVCT.m_reserved2;
  m_reserved3 = SVCT.m_reserved3;
}


/**
 ****************************************************************************
 * Name: CIccTagSpectralViewingConditions::operator=
 * 
 * Purpose: Copy Operator
 *
 * Args:
 *  specViewCondTag = The CIccTagSpectralViewingConditions object to be copied
 *****************************************************************************
 */
CIccTagSpectralViewingConditions &CIccTagSpectralViewingConditions::operator=(const CIccTagSpectralViewingConditions &SVCT)
{
  m_stdObserver = SVCT.m_stdObserver;
  m_observerRange = SVCT.m_observerRange;

  if (SVCT.m_observer && SVCT.m_observerRange.steps) {
    m_observer = new (std::nothrow) icFloat32Number[SVCT.m_observerRange.steps*3];
    if (m_observer) {
      memcpy(m_observer, SVCT.m_observer, SVCT.m_observerRange.steps*3*sizeof(icFloat32Number));
    }
  }
  else {
    m_observer = NULL;
  }

  m_stdIlluminant = SVCT.m_stdIlluminant;
  m_colorTemperature = SVCT.m_colorTemperature;

  if (SVCT.m_illuminant && SVCT.m_illuminantRange.steps) {
    m_illuminant = new (std::nothrow) icFloat32Number[SVCT.m_illuminantRange.steps];
    if (m_illuminant) {
      memcpy(m_illuminant, SVCT.m_illuminant, SVCT.m_illuminantRange.steps*sizeof(icFloat32Number));
    }
  }
  else {
    m_illuminant = NULL;
  }

  m_illuminantXYZ = SVCT.m_illuminantXYZ;
  m_surroundXYZ = SVCT.m_surroundXYZ;
  m_illuminantRange = SVCT.m_illuminantRange;

  m_reserved2 = SVCT.m_reserved2;
  m_reserved3 = SVCT.m_reserved3;

  return *this;
}


/**
 ****************************************************************************
 * Name: CIccTagSpectralViewingConditions::~CIccTagResponseCurveSet16
 * 
 * Purpose: Destructor
 * 
 *****************************************************************************
 */
CIccTagSpectralViewingConditions::~CIccTagSpectralViewingConditions()
{
  delete [] m_observer;
  delete [] m_illuminant;
}


/**
 ****************************************************************************
 * Name: CIccTagSpectralViewingConditions::Read
 * 
 * Purpose: Read in the tag contents into a data block
 * 
 * Args:
 *  size - # of bytes in tag,
 *  pIO - IO object to read tag from
 * 
 * Return: 
 *  true = successful, false = failure
 *****************************************************************************
 */
bool CIccTagSpectralViewingConditions::Read(icUInt32Number size, CIccIO *pIO)
{
  icTagTypeSignature sig;

  //check size properly
  icUInt32Number headerSize = sizeof(icTagTypeSignature) + 
                              sizeof(icUInt32Number)*4;
  if (headerSize > size)
    return false;

  if (!pIO) {
    return false;
  }
 
  if (!pIO->Read32(&sig) ||
      !pIO->Read32(&m_nReserved))
    return false;


  if (!pIO->Read32(&m_stdObserver) ||
      !pIO->Read16(&m_observerRange.start) ||
      !pIO->Read16(&m_observerRange.end) ||
      !pIO->Read16(&m_observerRange.steps) ||
      !pIO->Read16(&m_reserved2))
    return false;

  delete [] m_observer;
  m_observer = NULL;

  icUInt32Number observerSize = 0;

  if (m_observerRange.steps) {
    icUInt32Number vals = m_observerRange.steps * 3;

    observerSize = vals * sizeof(icFloat32Number);

    if (headerSize + observerSize > size)
      return false;
    
    m_observer = new (std::nothrow) icFloat32Number[vals];
    if (!m_observer)
      return false;

    if (pIO->ReadFloat32Float(&m_observer[0], vals) != vals)
      return false;
  }

  icUInt32Number illumInfoSize = 2 * sizeof(icUInt32Number) + 4 * sizeof(icUInt16Number);
  if (headerSize + observerSize +illumInfoSize > size)
    return false;

  if (!pIO->Read32(&m_stdIlluminant) ||
      !pIO->ReadFloat32Float(&m_colorTemperature) ||
      !pIO->Read16(&m_illuminantRange.start) ||
      !pIO->Read16(&m_illuminantRange.end) ||
      !pIO->Read16(&m_illuminantRange.steps) ||
      !pIO->Read16(&m_reserved3))
    return false;


  delete [] m_illuminant;
  m_illuminant = NULL;

  icUInt32Number illuminantSize = 0;

  if (m_illuminantRange.steps) {
    icUInt32Number vals = m_illuminantRange.steps;

    illuminantSize = vals * sizeof(icFloat32Number);

    if (headerSize + observerSize + illumInfoSize + illuminantSize > size)
      return false;

    m_illuminant = new (std::nothrow) icFloat32Number[vals];
    if (!m_illuminant)
      return false;

    if (pIO->ReadFloat32Float(&m_illuminant[0], vals) != vals)
      return false;
  }
  else {
    setIlluminant(m_stdIlluminant, m_illuminantRange, NULL, m_colorTemperature);
  }

  if (headerSize + observerSize + illumInfoSize + illuminantSize + 6*sizeof(icFloat32Number) > size)
    return false;

  if (pIO->ReadFloat32Float(&m_illuminantXYZ, 3)!=3 ||
      pIO->ReadFloat32Float(&m_surroundXYZ, 3)!=3)
    return false;

  return true;
}


/**
 ****************************************************************************
 * Name: CIccTagSpectralViewingConditions::Write
 * 
 * Purpose: Write the tag to a file
 * 
 * Args: 
 *  pIO - The IO object to write tag to.
 * 
 * Return: 
 *  true = succesful, false = failure
 *****************************************************************************
 */
bool CIccTagSpectralViewingConditions::Write(CIccIO *pIO)
{
  icTagTypeSignature sig = GetType();

  if (!pIO) {
    return false;
  }

  if (!pIO->Write32(&sig) ||
      !pIO->Write32(&m_nReserved))
    return false;


  if (!pIO->Write32(&m_stdObserver) ||
      !pIO->Write16(&m_observerRange.start) ||
      !pIO->Write16(&m_observerRange.end) ||
      !pIO->Write16(&m_observerRange.steps) ||
      !pIO->Write16(&m_reserved2))
    return false;

  icUInt32Number vals = m_observerRange.steps*3;

  if (vals && m_observer)
    if (pIO->WriteFloat32Float(&m_observer[0], vals) != vals)
      return false;

  if (!pIO->Write32(&m_stdIlluminant) ||
    !pIO->WriteFloat32Float(&m_colorTemperature) ||
    !pIO->Write16(&m_illuminantRange.start) ||
    !pIO->Write16(&m_illuminantRange.end) ||
    !pIO->Write16(&m_illuminantRange.steps) ||
    !pIO->Write16(&m_reserved3))
    return false;

  vals = m_illuminantRange.steps;

  if (vals && m_illuminant)
    if (pIO->WriteFloat32Float(&m_illuminant[0], vals) != vals)
      return false;

  if (pIO->WriteFloat32Float(&m_illuminantXYZ, 3)!=3 ||
      pIO->WriteFloat32Float(&m_surroundXYZ, 3)!=3)
    return false;

  return true;
}


/**
 ****************************************************************************
 * Name: CIccTagSpectralViewingConditions::Describe
 * 
 * Purpose: Dump data associated with the tag to a string
 * 
 * Args: 
 *  sDescription - string to concatenate tag dump to
 *****************************************************************************
 */
void CIccTagSpectralViewingConditions::Describe(std::string &sDescription, int nVerboseness)
{
  const size_t bufSize = 128;
  icChar buf[bufSize];
  CIccInfo info;

  snprintf(buf, bufSize, "StdObserver: %s\n\n", info.GetStandardObserverName(m_stdObserver));
  sDescription += buf;

  snprintf(buf, bufSize, "Illuminant Tristimulus values: X = %.4lf, Y = %.4lf, Z = %.4lf\n\n",
    m_illuminantXYZ.X, m_illuminantXYZ.Y,m_illuminantXYZ.Z);
  sDescription += buf;

  if (m_observer) {
    snprintf(buf, bufSize, "Observer Functions: start=%.1fnm end=%.1fnm, steps=%d\n",
            icF16toF(m_observerRange.start), icF16toF(m_observerRange.end), m_observerRange.steps);
    sDescription += buf;

    if (nVerboseness > 75) {
        icFloat32Number *ptr = m_observer;
        int i, j;
        for (j=0; j<3; j++) {
          for (i=0; i<m_observerRange.steps; i++) {
            snprintf(buf, bufSize, " %.4f", *ptr);
            sDescription += buf;
            ptr++;
          }
          sDescription += "\n\n";
        }
    }
  }
  else {
    sDescription += "No custom Observer defined\n\n";
  }

  sDescription += "StdIlluminant Type: ";

  sDescription += info.GetIlluminantName(m_stdIlluminant);
  sDescription += "\n";

  snprintf(buf, bufSize, "Colour Temperature: %.1fK\n\n", m_colorTemperature);
  sDescription += buf;

  if (m_illuminant) {
    snprintf(buf, bufSize, "Illuminant SPD: start=%.1fm end=%.1fnm, steps=%d\n",
      icF16toF(m_illuminantRange.start), icF16toF(m_illuminantRange.end), m_illuminantRange.steps);
    sDescription += buf;
    if (nVerboseness > 75) {
        icFloat32Number *ptr = m_illuminant;
        int i;
        for (i=0; i<m_illuminantRange.steps; i++) {
          snprintf(buf, bufSize, " %.4f", *ptr);
          sDescription += buf;
          ptr++;
        }
    }
    sDescription += "\n\n";
  }
  else {
    sDescription += "No custom Observer defined\n\n";
  }

  snprintf(buf, bufSize, "Surround Tristimulus values: X = %.4lf, Y = %.4lf, Z = %.4lf\n",
    m_surroundXYZ.X, m_surroundXYZ.Y, m_surroundXYZ.Z);
  sDescription += buf;
}



/**
******************************************************************************
* Name: CIccTagSpectralViewingConditions::Validate
* 
* Purpose: Check tag data validity.
* 
* Args: 
*  sig = signature of tag being validated,
*  sReport = String to add report information to
* 
* Return: 
*  icValidateStatusOK if valid, or other error status.
******************************************************************************
*/
icValidateStatus CIccTagSpectralViewingConditions::Validate(std::string sigPath, std::string &sReport, const CIccProfile* pProfile/*=NULL*/) const
{
  icValidateStatus rv = CIccTag::Validate(sigPath, sReport, pProfile);

  CIccInfo Info;
  std::string sSigPathName = Info.GetSigPathName(sigPath);

  rv = icMaxStatus(rv, Info.CheckData(sReport, m_illuminantXYZ, sSigPathName + ":>illuminantXYZ"));
  rv = icMaxStatus(rv, Info.CheckData(sReport, m_surroundXYZ, sSigPathName + ":>surroundXYZ"));

  rv = icMaxStatus(rv, Info.CheckLuminance(sReport, m_illuminantXYZ, sSigPathName + ":>illuminantXYZ"));
  rv = icMaxStatus(rv, Info.CheckLuminance(sReport, m_surroundXYZ, sSigPathName + ":>surroundXYZ"));

  icSpectralRange range;

  if (getObserver(range)) {
    rv = icMaxStatus(rv, Info.CheckData(sReport, range, sSigPathName + ":>observerRange"));

    if (!m_observer && pProfile && pProfile->m_Header.version < icVersionNumberV5) {
      sReport += icMsgValidateNonCompliant;
      sReport += sSigPathName;
      sReport += " - Missing Observer CMF not supported by profile version!\r\n";
      rv = icMaxStatus(rv, icValidateNonCompliant);
    }
  }
  else {
    rv = icMaxStatus(rv, Info.CheckData(sReport, m_observerRange, sSigPathName + ":>observerRange"));

    sReport += icMsgValidateCriticalError;
    sReport += sSigPathName;
    sReport += " - Missing Observer CMF!\r\n";
    rv = icMaxStatus(rv, icValidateCriticalError);
  }

  if (getIlluminant(range)) {
    rv = icMaxStatus(rv, Info.CheckData(sReport, range, sSigPathName + ":>illuminantRange"));

    if (!m_illuminant && pProfile && pProfile->m_Header.version < icVersionNumberV5) {
      sReport += icMsgValidateNonCompliant;
      sReport += sSigPathName;
      sReport += " - Missing illuminant SPD not supported by profile version!\r\n";
      rv = icMaxStatus(rv, icValidateNonCompliant);
    }
  }
  else {
    rv = icMaxStatus(rv, Info.CheckData(sReport, m_illuminantRange, sSigPathName + ":>illuminantRange"));
    sReport += icMsgValidateCriticalError;
    sReport += sSigPathName;
    sReport += " - Missing Illuminant SPD!\r\n";
    rv = icMaxStatus(rv, icValidateCriticalError);
  }

  return rv;
}

icFloatNumber *CIccTagSpectralViewingConditions::applyRangeToObserver(const icSpectralRange &newRange) const
{
  int n = newRange.steps*3;
  icFloatNumber *rv = (icFloatNumber*)malloc(n*sizeof(icFloatNumber));

  if (rv) {
    CIccMatrixMath *range = CIccMatrixMath::rangeMap(m_observerRange, newRange);
    if (range) {
      range->VectorMult(rv, m_observer);
      range->VectorMult(&rv[newRange.steps], &m_observer[m_observerRange.steps]);
      range->VectorMult(&rv[newRange.steps*2], &m_observer[m_observerRange.steps*2]);
      delete range;
    }
    // rv is three consecutive rows of newRange.steps, so copying the observer in
    // wholesale is only right when the two ranges are the same length: otherwise
    // row 1 of the source lands at m_observerRange.steps while row 1 of the
    // destination begins at newRange.steps, scrambling the rows and leaving the
    // tail of rv uninitialised. The old m_observerRange.steps > newRange.steps
    // test caught only the over-write half of that. Requiring the ranges to be
    // identical is the actual precondition -- it is what a NULL used to mean
    // before rangeMap() could also fail, and matching step counts alone would
    // still silently reinterpret one wavelength span as another.
    else if (icSameSpectralRange(m_observerRange, newRange)) {
      memcpy(rv, m_observer, m_observerRange.steps*3*sizeof(icFloatNumber));
    }
    else {
      free(rv);
      return NULL;
    }
  }

  return rv;
}

CIccMatrixMath *CIccTagSpectralViewingConditions::getObserverMatrix(const icSpectralRange &newRange) const
{
  icSpectralRange observerRange;
  const icFloatNumber *observer = getObserver(observerRange);
  if (!observer || !observerRange.steps || !newRange.steps)
    return NULL;

  CIccMatrixMath *pMtx=new CIccMatrixMath(3, newRange.steps);

  CIccMatrixMath *range = CIccPcsXform::rangeMap(observerRange, newRange);
  if (range) {
    range->VectorMult(pMtx->entry(0), observer);
    range->VectorMult(pMtx->entry(1), &observer[observerRange.steps]);
    range->VectorMult(pMtx->entry(2), &observer[observerRange.steps*2]);
    delete range;
  }
  // Same row-layout precondition as applyRangeToObserver() above. This one is
  // already reachable on unfixed sources: CIccPcsXform::rangeMap() has always
  // returned NULL when SetRange() rejects the ranges, so a viewing-conditions
  // tag whose observer range cannot be mapped onto newRange already reaches this
  // branch with unequal step counts and yields a matrix that is part stale heap.
  else if (icSameSpectralRange(observerRange, newRange)) {
    memcpy(pMtx->entry(0), observer, observerRange.steps*3*sizeof(icFloatNumber));
  }
  else {
    delete pMtx;
    return NULL;
  }

  return pMtx;
}

typedef struct {
  icIlluminant illum;
  icFloatNumber spd[81];
} icIllumDef;

static icIllumDef icKnownIllums[] = {
  { icIlluminantD50,
    { 24.457147f,   27.147280f,   29.837414f,   39.547443f,   49.257472f,   52.859364f,   56.461255f,
      58.222678f,   59.984100f,   58.878685f,   57.773270f,   66.274622f,   74.775973f,   80.987003f,
      87.198034f,   88.882488f,   90.566943f,   90.947782f,   91.328622f,   93.200755f,   95.072887f,
      93.503707f,   91.934527f,   93.817670f,   95.700813f,   96.147589f,   96.594366f,   96.854869f,
      97.115372f,   99.602130f,  102.088888f,  101.418624f,  100.748359f,  101.531110f,  102.313861f,
     101.156931f,  100.000000f,   98.868725f,   97.737450f,   98.330520f,   98.923589f,   96.216919f,
      93.510248f,   95.607997f,   97.705746f,   98.498795f,   99.291845f,   99.179895f,   99.067945f,
      97.409311f,   95.750676f,   97.322057f,   98.893438f,   97.299430f,   95.705421f,   96.969799f,
      98.234177f,  100.644248f,  103.054319f,  101.119636f,   99.184954f,   93.304566f,   87.424178f,
      89.538557f,   91.652935f,   92.293256f,   92.933577f,   84.912496f,   76.891415f,   81.721450f,
      86.551486f,   89.586840f,   92.622195f,   85.443791f,   78.265387f,   67.992302f,   57.719217f,
      70.340670f,   82.962124f,   80.636096f,   78.310068f }
  },
  { icIlluminantD65,
    { 49.975500f,   52.311800f,   54.648200f,   68.701500f,   82.754900f,   87.120400f,   91.486000f,
      92.458900f,   93.431800f,   90.057000f,   86.682300f,   95.773600f,  104.865000f,  110.936000f,
     117.008000f,  117.410000f,  117.812000f,  116.336000f,  114.861000f,  115.392000f,  115.923000f,
     112.367000f,  108.811000f,  109.082000f,  109.354000f,  108.578000f,  107.802000f,  106.296000f,
     104.790000f,  106.239000f,  107.689000f,  106.047000f,  104.405000f,  104.225000f,  104.046000f,
     102.023000f,  100.000000f,   98.167100f,   96.334200f,   96.061100f,   95.788000f,   92.236800f,
      88.685600f,   89.345900f,   90.006200f,   89.802600f,   89.599100f,   88.648900f,   87.698700f,
      85.493600f,   83.288600f,   83.493900f,   83.699200f,   81.863000f,   80.026800f,   80.120700f,
      80.214600f,   81.246200f,   82.277800f,   80.281000f,   78.284200f,   74.002700f,   69.721300f,
      70.665200f,   71.609100f,   72.979000f,   74.349000f,   67.976500f,   61.604000f,   65.744800f,
      69.885600f,   72.486300f,   75.087000f,   69.339800f,   63.592700f,   55.005400f,   46.418200f,
      56.611800f,   66.805400f,   65.094100f,   63.382800f }
  },
  { icIlluminantD93,
    { 92.424314f,   92.694368f,   92.964422f,  111.383899f,  129.803377f,  135.801152f,  141.798926f,
     141.447583f,  141.096240f,  133.975439f,  126.854638f,  135.602812f,  144.350987f,  149.960021f,
     155.569056f,  154.184112f,  152.799168f,  148.783207f,  144.767246f,  143.338753f,  141.910261f,
     136.139746f,  130.369231f,  128.545220f,  126.721209f,  124.329813f,  121.938418f,  117.937629f,
     113.936841f,  114.043847f,  114.150853f,  111.519464f,  108.888075f,  107.474441f,  106.060808f,
     103.030404f,  100.000000f,   97.314129f,   94.628259f,   93.347855f,   92.067450f,   88.659570f,
      85.251689f,   84.758623f,   84.265557f,   83.380599f,   82.495642f,   80.837162f,   79.178681f,
      76.519588f,   73.860495f,   73.447089f,   73.033684f,   71.360089f,   69.686495f,   69.189247f,
      68.692000f,   68.742482f,   68.792965f,   67.049716f,   65.306467f,   61.725711f,   58.144955f,
      58.497707f,   58.850460f,   60.339599f,   61.828738f,   56.573774f,   51.318811f,   54.969052f,
      58.619293f,   60.929241f,   63.239189f,   58.464199f,   53.689209f,   46.273925f,   38.858642f,
      47.398674f,   55.938706f,   54.609104f,   53.279502f,
    }
  },
  { icIlluminantA,
    { 9.7951f,   10.8996f,   12.0853f,   13.3543f,   14.7080f,   16.1480f,   17.6753f,   19.2907f,
     20.9950f,   22.7883f,   24.6709f,   26.6425f,   28.7027f,   30.8508f,   33.0859f,   35.4068f,
     37.8121f,   40.3002f,   42.8693f,   45.5174f,   48.2423f,   51.0418f,   53.9132f,   56.8539f,
     59.8611f,   62.9320f,   66.0635f,   69.2525f,   72.4959f,   75.7903f,   79.1326f,   82.5193f,
     85.9470f,   89.4124f,   92.9120f,   96.4423f,  100.0000f,  103.5820f,  107.1840f,  110.8030f,
    114.4360f,  118.0800f,  121.7310f,  125.3860f,  129.0430f,  132.6970f,  136.3460f,  139.9880f,
    143.6180f,  147.2350f,  150.8360f,  154.4180f,  157.9790f,  161.5160f,  165.0280f,  168.5100f,
    171.9630f,  175.3830f,  178.7690f,  182.1180f,  185.4290f,  188.7010f,  191.9310f,  195.1180f,
    198.2610f,  201.3590f,  204.4090f,  207.4110f,  210.3650f,  213.2680f,  216.1200f,  218.9200f,
    221.6670f,  224.3610f,  227.0000f,  229.5850f,  232.1150f,  234.5890f,  237.0080f,  239.3700f,
    241.6750f, }
  },
};
#define NUM_KNOWN_ILLUM (sizeof(icKnownIllums)/sizeof(icKnownIllums[0]))

static icSpectralRange icKnownIllumObsRange = { icRange380nm, icRange780nm, 81 };

const icFloatNumber *CIccTagSpectralViewingConditions::getIlluminant(icSpectralRange &illumRange) const
{
  if (!m_illuminant || !m_illuminantRange.steps) {
    for (size_t i = 0; i < NUM_KNOWN_ILLUM; i++) {
      if (m_stdIlluminant == icKnownIllums[i].illum) {
        illumRange = icKnownIllumObsRange;
        return &icKnownIllums[i].spd[0];
      }
    }
  }

  illumRange = m_illuminantRange;
  return m_illuminant;
}

bool CIccTagSpectralViewingConditions::setIlluminant(icIlluminant illumId, const icSpectralRange &illumRange, const icFloatNumber *illum, icFloatNumber illumCCT/* = 0.0f*/)
{
  m_stdIlluminant = illumId;
  m_colorTemperature = illumCCT;

  delete[] m_illuminant;
  m_illuminant = nullptr;

  m_illuminantRange = illumRange;

  if (illumRange.steps && illum) {
    icUInt32Number size = illumRange.steps;
    m_illuminant = new (std::nothrow) icFloatNumber[size];
    if (m_illuminant)
      memcpy(m_illuminant, illum, size * sizeof(icFloatNumber)); // Retained memcpy
    else {
      memset(&m_illuminantRange, 0, sizeof(m_illuminantRange));
      return false;
    }
  } else {
    if (!illum)
      memset(&m_illuminantRange, 0, sizeof(m_illuminantRange));

    m_illuminant = nullptr;
  }

  return true;
}

bool CIccTagSpectralViewingConditions::setIlluminant(icFloatNumber *pWhiteXYZ)
{
  icSpectralRange zeroRange;
  memset(&zeroRange, 0, sizeof(zeroRange));
  icFloatNumber white[3] = {0};
  white[0] = pWhiteXYZ[0] / pWhiteXYZ[1];
  white[1] = 1.0;
  white[2] = pWhiteXYZ[2] / pWhiteXYZ[1];

  if (!pWhiteXYZ || !icNotZero(pWhiteXYZ[1])) {
    setIlluminant(icIlluminantUnknown, zeroRange, NULL);
    return false;
  }

  if (m_stdObserver == icStdObs1931TwoDegrees) {
    if ((icIsNear(white[0], icD50XYZ[0]) && icIsNear(white[2], icD50XYZ[2])) ||
        (icIsNear(white[0], 0.9642f, 0.0001f) && icIsNear(white[2], 0.8251f, 0.0001f))) {
      return setIlluminant(icIlluminantD50, zeroRange, NULL, 5000);
    }
    else if (icIsNear(white[0], 0.9505f, 0.0001f) && icIsNear(white[2], 1.0888f, 0.0001f)) {
      return setIlluminant(icIlluminantD65, zeroRange, NULL, 6504);
    }
  }
//   else if (m_stdObserver == icStdObs1964TenDegrees) {
//     setIlluminant(icIlluminantUnknown, zeroRange, NULL);
//     return false;
//   }

  setIlluminant(icIlluminantUnknown, zeroRange, NULL);
  return false;
}

typedef struct {
  icStandardObserver obs;
  icFloatNumber cmf[81*3];
} icObserverDef;

static icObserverDef icKnownObservers[] = {
  { icStdObs1931TwoDegrees,
    { 0.001368f,    0.002236f,    0.004243f,    0.007650f,    0.014310f,    0.023190f,    0.043510f,
      0.077630f,    0.134380f,    0.214770f,    0.283900f,    0.328500f,    0.348280f,    0.348060f,
      0.336200f,    0.318700f,    0.290800f,    0.251100f,    0.195360f,    0.142100f,    0.095640f,
      0.057950f,    0.032010f,    0.014700f,    0.004900f,    0.002400f,    0.009300f,    0.029100f,
      0.063270f,    0.109600f,    0.165500f,    0.225750f,    0.290400f,    0.359700f,    0.433450f,
      0.512050f,    0.594500f,    0.678400f,    0.762100f,    0.842500f,    0.916300f,    0.978600f,
      1.026300f,    1.056700f,    1.062200f,    1.045600f,    1.002600f,    0.938400f,    0.854450f,
      0.751400f,    0.642400f,    0.541900f,    0.447900f,    0.360800f,    0.283500f,    0.218700f,
      0.164900f,    0.121200f,    0.087400f,    0.063600f,    0.046770f,    0.032900f,    0.022700f,
      0.015840f,    0.011359f,    0.008111f,    0.005790f,    0.004109f,    0.002899f,    0.002049f,
      0.001440f,    0.001000f,    0.000690f,    0.000476f,    0.000332f,    0.000235f,    0.000166f,
      0.000117f,    0.000083f,    0.000059f,    0.000042f,
      0.000039f,    0.000064f,    0.000120f,    0.000217f,    0.000396f,    0.000640f,    0.001210f,
      0.002180f,    0.004000f,    0.007300f,    0.011600f,    0.016840f,    0.023000f,    0.029800f,
      0.038000f,    0.048000f,    0.060000f,    0.073900f,    0.090980f,    0.112600f,    0.139020f,
      0.169300f,    0.208020f,    0.258600f,    0.323000f,    0.407300f,    0.503000f,    0.608200f,
      0.710000f,    0.793200f,    0.862000f,    0.914850f,    0.954000f,    0.980300f,    0.994950f,
      1.000000f,    0.995000f,    0.978600f,    0.952000f,    0.915400f,    0.870000f,    0.816300f,
      0.757000f,    0.694900f,    0.631000f,    0.566800f,    0.503000f,    0.441200f,    0.381000f,
      0.321000f,    0.265000f,    0.217000f,    0.175000f,    0.138200f,    0.107000f,    0.081600f,
      0.061000f,    0.044580f,    0.032000f,    0.023200f,    0.017000f,    0.011920f,    0.008210f,
      0.005723f,    0.004102f,    0.002929f,    0.002091f,    0.001484f,    0.001047f,    0.000740f,
      0.000520f,    0.000361f,    0.000249f,    0.000172f,    0.000120f,    0.000085f,    0.000060f,
      0.000042f,    0.000030f,    0.000021f,    0.000015f,
      0.006450f,    0.010550f,    0.020050f,    0.036210f,    0.067850f,    0.110200f,    0.207400f,
      0.371300f,    0.645600f,    1.039050f,    1.385600f,    1.622960f,    1.747060f,    1.782600f,
      1.772110f,    1.744100f,    1.669200f,    1.528100f,    1.287640f,    1.041900f,    0.812950f,
      0.616200f,    0.465180f,    0.353300f,    0.272000f,    0.212300f,    0.158200f,    0.111700f,
      0.078250f,    0.057250f,    0.042160f,    0.029840f,    0.020300f,    0.013400f,    0.008750f,
      0.005750f,    0.003900f,    0.002750f,    0.002100f,    0.001800f,    0.001650f,    0.001400f,
      0.001100f,    0.001000f,    0.000800f,    0.000600f,    0.000340f,    0.000240f,    0.000190f,
      0.000100f,    0.000050f,    0.000030f,    0.000020f,    0.000010f,    0.000000f,    0.000000f,
      0.000000f,    0.000000f,    0.000000f,    0.000000f,    0.000000f,    0.000000f,    0.000000f,
      0.000000f,    0.000000f,    0.000000f,    0.000000f,    0.000000f,    0.000000f,    0.000000f,
      0.000000f,    0.000000f,    0.000000f,    0.000000f,    0.000000f,    0.000000f,    0.000000f,
      0.000000f,    0.000000f,    0.000000f,    0.000000f }
    },
  { icStdObs1964TenDegrees,
    { 0.000160f,    0.000662f,    0.002362f,    0.007242f,    0.019110f,    0.043400f,    0.084736f,
      0.140638f,    0.204492f,    0.264737f,    0.314679f,    0.357719f,    0.383734f,    0.386726f,
      0.370702f,    0.342957f,    0.302273f,    0.254085f,    0.195618f,    0.132349f,    0.080507f,
      0.041072f,    0.016172f,    0.005132f,    0.003816f,    0.015444f,    0.037465f,    0.071358f,
      0.117749f,    0.172953f,    0.236491f,    0.304213f,    0.376772f,    0.451584f,    0.529826f,
      0.616053f,    0.705224f,    0.793832f,    0.878655f,    0.951162f,    1.014160f,    1.074300f,
      1.118520f,    1.134300f,    1.123990f,    1.089100f,    1.030480f,    0.950740f,    0.856297f,
      0.754930f,    0.647467f,    0.535110f,    0.431567f,    0.343690f,    0.268329f,    0.204300f,
      0.152568f,    0.112210f,    0.081261f,    0.057930f,    0.040851f,    0.028623f,    0.019941f,
      0.013842f,    0.009577f,    0.006605f,    0.004553f,    0.003145f,    0.002175f,    0.001506f,
      0.001045f,    0.000727f,    0.000508f,    0.000356f,    0.000251f,    0.000178f,    0.000126f,
      0.000090f,    0.000065f,    0.000046f,    0.000033f,
      0.000017f,    0.000072f,    0.000253f,    0.000769f,    0.002004f,    0.004509f,    0.008756f,
      0.014456f,    0.021391f,    0.029497f,    0.038676f,    0.049602f,    0.062077f,    0.074704f,
      0.089456f,    0.106256f,    0.128201f,    0.152761f,    0.185190f,    0.219940f,    0.253589f,
      0.297665f,    0.339133f,    0.395379f,    0.460777f,    0.531360f,    0.606741f,    0.685660f,
      0.761757f,    0.823330f,    0.875211f,    0.923810f,    0.961988f,    0.982200f,    0.991761f,
      0.999110f,    0.997340f,    0.982380f,    0.955552f,    0.915175f,    0.868934f,    0.825623f,
      0.777405f,    0.720353f,    0.658341f,    0.593878f,    0.527963f,    0.461834f,    0.398057f,
      0.339554f,    0.283493f,    0.228254f,    0.179828f,    0.140211f,    0.107633f,    0.081187f,
      0.060281f,    0.044096f,    0.031800f,    0.022602f,    0.015905f,    0.011130f,    0.007749f,
      0.005375f,    0.003718f,    0.002565f,    0.001768f,    0.001222f,    0.000846f,    0.000586f,
      0.000407f,    0.000284f,    0.000199f,    0.000140f,    0.000098f,    0.000070f,    0.000050f,
      0.000036f,    0.000025f,    0.000018f,    0.000013f,
      0.000705f,    0.002928f,    0.010482f,    0.032344f,    0.086011f,    0.197120f,    0.389366f,
      0.656760f,    0.972542f,    1.282500f,    1.553480f,    1.798500f,    1.967280f,    2.027300f,
      1.994800f,    1.900700f,    1.745370f,    1.554900f,    1.317560f,    1.030200f,    0.772125f,
      0.570060f,    0.415254f,    0.302356f,    0.218502f,    0.159249f,    0.112044f,    0.082248f,
      0.060709f,    0.043050f,    0.030451f,    0.020584f,    0.013676f,    0.007918f,    0.003988f,
      0.001091f,    0.000000f,    0.000000f,    0.000000f,    0.000000f,    0.000000f,    0.000000f,
      0.000000f,    0.000000f,    0.000000f,    0.000000f,    0.000000f,    0.000000f,    0.000000f,
      0.000000f,    0.000000f,    0.000000f,    0.000000f,    0.000000f,    0.000000f,    0.000000f,
      0.000000f,    0.000000f,    0.000000f,    0.000000f,    0.000000f,    0.000000f,    0.000000f,
      0.000000f,    0.000000f,    0.000000f,    0.000000f,    0.000000f,    0.000000f,    0.000000f,
      0.000000f,    0.000000f,    0.000000f,    0.000000f,    0.000000f,    0.000000f,    0.000000f,
      0.000000f,    0.000000f,    0.000000f,    0.000000f, }
  },
};
#define NUM_KNOWN_OBSERVERS (sizeof(icKnownObservers)/sizeof(icKnownObservers[0]))


const icFloatNumber *CIccTagSpectralViewingConditions::getObserver(icSpectralRange &observerRange) const
{
  if (!m_observer || !m_observerRange.steps) {
    for (size_t i = 0; i < NUM_KNOWN_OBSERVERS; i++) {
      if (m_stdObserver == icKnownObservers[i].obs) {
        observerRange = icKnownIllumObsRange;
        return &icKnownObservers[i].cmf[0];
      }
    }
  }

  observerRange = m_observerRange;
  return m_observer;
}

bool CIccTagSpectralViewingConditions::setObserver(icStandardObserver observerId, const icSpectralRange &observerRange, const icFloatNumber *observer)
{
  m_stdObserver = observerId;
  m_observerRange = observerRange;
  delete [] m_observer;

  if (observerRange.steps && observer) {
    icUInt32Number size = observerRange.steps * 3;
    m_observer = new (std::nothrow) icFloatNumber[size];
    if (m_observer)
      memcpy(m_observer, observer, size*sizeof(icFloatNumber));
    else {
      memset(&m_observerRange, 0, sizeof(m_observerRange));
      return false;
    }
  }
  else {
    if (!observer)
      memset(&m_observerRange, 0, sizeof(m_observerRange));

    m_observer = NULL;
  }

  return true;
}


bool icGetTagText(const CIccTag *pTag, std::string &text)
{
  if (!pTag) {
    text = "";
    return false;
  }
  switch (pTag->GetType()) {
    case icSigTextType:
    {
      CIccTagText *pTextTag = (CIccTagText*)pTag;
      const char *szText = pTextTag->GetText();
      if (szText) {
        text = szText;
        return true;
      }
    }
    text = "";
    return false;

    case icSigUtf8TextType:
    {
      CIccTagUtf8Text *pTextTag = (CIccTagUtf8Text*)pTag;
      const char *szText = (const char*)pTextTag->GetText();
      if (szText) {
        text = szText;
        return true;
      }
    }
    text = "";
    return false;

    case icSigZipUtf8TextType:
    {
      CIccTagZipUtf8Text *pTextTag = (CIccTagZipUtf8Text*)pTag;
      bool rv = pTextTag->GetText(text);
      return rv;
    }

    case icSigUtf16TextType:
    {
      CIccTagUtf16Text *pTextTag = (CIccTagUtf16Text*)pTag;
      const icChar *szText = pTextTag->GetText(text);
      if (szText)
        return true;
    }
    return false;

    case icSigTextDescriptionType:
    {
      CIccTagTextDescription *pTextTag = (CIccTagTextDescription*)pTag;
      const char *szText = pTextTag->GetText();
      if (szText) {
        text = szText;
        return true;
      }
    }
    text = "";
    return false;

    case icSigMultiLocalizedUnicodeType:
    {
      CIccTagMultiLocalizedUnicode *pTextTag = (CIccTagMultiLocalizedUnicode*)pTag;
      CIccLocalizedUnicode *pText = pTextTag->Find();
      if (pText) {
        bool rv = pText->GetText(text);
        return rv;
      }
    }
    text = "";
    return false;

    default:
      text = "";
      return false;
  }
}


/**
****************************************************************************
* Name: CIccEmbeddedHeightImage::CIccEmbeddedHeightImage
*
* Purpose: Constructor
*
* Args:
*  nSize =size of embedded image
*
*****************************************************************************
*/
CIccTagEmbeddedHeightImage::CIccTagEmbeddedHeightImage(int nSize/*=1*/)
{
  // Same as CIccTagData: clamp nSize, then allocate the clamped size (#2572).
  if (nSize < 1)
    nSize = 1;
  m_nSize = nSize;
  m_pData = (icUInt8Number*)calloc(m_nSize, sizeof(icUInt8Number));
  if (!m_pData)
    m_nSize = 0;
  m_nSeamlesIndicator = 0;
  m_nEncodingFormat = icPngImageType;
  m_fMetersMinPixelValue = 0;
  m_fMetersMaxPixelValue = 0;
}


/**
****************************************************************************
* Name: CIccTagEmbeddedHeightImage::CIccTagEmbeddedHeightImage
*
* Purpose: Copy Constructor
*
* Args:
*  ITD = The CIccEmbeddedHeightImage object to be copied
*****************************************************************************
*/
CIccTagEmbeddedHeightImage::CIccTagEmbeddedHeightImage(const CIccTagEmbeddedHeightImage &IEHI)
{
  m_nSeamlesIndicator = IEHI.m_nSeamlesIndicator;
  m_nEncodingFormat = IEHI.m_nEncodingFormat;
  m_fMetersMinPixelValue = IEHI.m_fMetersMinPixelValue;
  m_fMetersMaxPixelValue = IEHI.m_fMetersMaxPixelValue;
  m_nSize = IEHI.m_nSize;

  m_pData = (icUInt8Number*)calloc(m_nSize, sizeof(icUInt8Number));
  if (m_pData)
    memcpy(m_pData, IEHI.m_pData, sizeof(icUInt8Number)*m_nSize);
  else
    m_nSize = 0;
}


/**
****************************************************************************
* Name: CIccTagEmbeddedHeightImage::operator=
*
* Purpose: Copy Operator
*
* Args:
*  DataTag = The CIccTagData object to be copied
*****************************************************************************
*/
CIccTagEmbeddedHeightImage &CIccTagEmbeddedHeightImage::operator=(const CIccTagEmbeddedHeightImage &HeightImageTag)
{
  if (&HeightImageTag == this)
    return *this;

  m_nSeamlesIndicator = HeightImageTag.m_nSeamlesIndicator;
  m_nEncodingFormat = HeightImageTag.m_nEncodingFormat;
  m_fMetersMinPixelValue = HeightImageTag.m_fMetersMinPixelValue;
  m_fMetersMaxPixelValue = HeightImageTag.m_fMetersMaxPixelValue;
  m_nSize = HeightImageTag.m_nSize;

  free(m_pData);
  m_pData = (icUInt8Number*)calloc(m_nSize, sizeof(icUInt8Number));
  if (m_pData)
    memcpy(m_pData, HeightImageTag.m_pData, sizeof(icUInt8Number)*m_nSize);
  else
    m_nSize = 0;

  return *this;
}


/**
****************************************************************************
* Name: CIccTagEmbeddedHeightImage::~CIccTagEmbeddedHeightImage
*
* Purpose: Destructor
*
*****************************************************************************
*/
CIccTagEmbeddedHeightImage::~CIccTagEmbeddedHeightImage()
{
  free(m_pData);
}


/**
****************************************************************************
* Name: CIccTagEmbeddedHeightImage::Read
*
* Purpose: Read in the tag contents into a data block
*
* Args:
*  size - # of bytes in tag,
*  pIO - IO object to read tag from
*
* Return:
*  true = successful, false = failure
*****************************************************************************
*/
bool CIccTagEmbeddedHeightImage::Read(icUInt32Number size, CIccIO *pIO)
{
  icTagTypeSignature sig;

  if (sizeof(icTagTypeSignature) +
    sizeof(icUInt32Number) +
    sizeof(icUInt32Number) +
    sizeof(icUInt32Number) +
    sizeof(icFloat32Number) +
    sizeof(icFloat32Number) +
    sizeof(icUInt8Number) > size)
    return false;

  if (!pIO) {
    return false;
  }

  if (!pIO->Read32(&sig))
    return false;

  if (!pIO->Read32(&m_nReserved))
    return false;

  if (!pIO->Read32(&m_nSeamlesIndicator))
    return false;

  if (!pIO->Read32(&m_nEncodingFormat))
    return false;

  if (!pIO->ReadFloat32Float(&m_fMetersMinPixelValue))
    return false;

  if (!pIO->ReadFloat32Float(&m_fMetersMaxPixelValue))
    return false;

  icUInt32Number nNum = size - 6 * sizeof(icUInt32Number);

  if (!SetSize(nNum))
    return false;

  if (pIO->Read8(m_pData, nNum) != nNum)
    return false;

  return true;
}


/**
****************************************************************************
* Name: CIccTagEmbeddedHeightImage::Write
*
* Purpose: Write the tag to a file
*
* Args:
*  pIO - The IO object to write tag to.
*
* Return:
*  true = succesful, false = failure
*****************************************************************************
*/
bool CIccTagEmbeddedHeightImage::Write(CIccIO *pIO)
{
  icTagTypeSignature sig = GetType();

  if (!pIO)
    return false;

  // A zero-byte image used to be written as a 24-byte tag, which Read() above
  // refuses (it needs at least one image byte), so the saved profile could not
  // be opened again.  There is no form of it that loads (#2572).
  if (!m_nSize)
    return false;

  if (!pIO->Write32(&sig))
    return false;

  if (!pIO->Write32(&m_nReserved))
    return false;

  if (!pIO->Write32(&m_nSeamlesIndicator))
    return false;

  if (!pIO->Write32(&m_nEncodingFormat))
    return false;

  if (!pIO->WriteFloat32Float(&m_fMetersMinPixelValue))
    return false;

  if (!pIO->WriteFloat32Float(&m_fMetersMaxPixelValue))
    return false;

  if (pIO->Write8(m_pData, m_nSize) != m_nSize)
    return false;

  return true;
}


/**
****************************************************************************
* Name: CIccTagEmbeddedHeightImage::Describe
*
* Purpose: Dump data associated with the tag to a string
*
* Args:
*  sDescription - string to concatenate tag dump to
*****************************************************************************
*/
void CIccTagEmbeddedHeightImage::Describe(std::string &sDescription, int /* nVerboseness */)
{
  const size_t bufSize = 128;
  icChar buf[bufSize];

  snprintf(buf, bufSize, "\nSeamlessIndicater: %u\n", (unsigned int) m_nSeamlesIndicator);
  sDescription += buf;

  switch (m_nEncodingFormat) {
  case icPngImageType:
    strcpy(buf, "EncodingFormat: PNG\n");
    break;
  case icTiffImageType:
    strcpy(buf, "EncodingFormat: TIFF\n");
    break;
  default:
    snprintf(buf, bufSize, "EncodingFormat: %u", (unsigned int) m_nEncodingFormat);
    break;
  }
  sDescription += buf;

  snprintf(buf, bufSize, "Height minimum pixel: %.4fmeters\n", m_fMetersMinPixelValue);
  snprintf(buf, bufSize, "Height maximum pixel: %.4fmeters\n", m_fMetersMaxPixelValue);

  sDescription += "\nImage Data:\n";

  // CWE-400/CWE-834: m_nSize is the image byte count derived from the tag byte size
  // in Read() and m_pData is allocated to match; assert an explicit ceiling so a
  // corrupted size can't drive an unbounded per-byte hex dump of the image data.
  const icUInt32Number nMaxImageDataBytes = 0x10000000;
  if (m_nSize > nMaxImageDataBytes)
    return;

  for (int i = 0; i<(int)m_nSize; i++) {
    if (!(i & 0x1f))
      sDescription += "\n";
    snprintf(buf, bufSize, "%02X", m_pData[i]);
    sDescription += buf;
  }
  sDescription += "\n";
}

/**
****************************************************************************
* Name: CIccTagEmbeddedHeightImage::SetSize
*
* Purpose: Sets the size of the data array.
*
* Args:
*  nSize - number of data entries,
*  bZeroNew - flag to zero newly formed values
*****************************************************************************
*/
bool CIccTagEmbeddedHeightImage::SetSize(icUInt32Number nSize, bool bZeroNew/*=true*/)
{
  if (m_nSize == nSize)
    return true;

  m_pData = (icUInt8Number*)icRealloc(m_pData, nSize * sizeof(icUInt8Number));
  if (!m_pData) {
    m_nSize = 0;
    return false;
  }

  if (bZeroNew && nSize > m_nSize) {
    memset(&m_pData[m_nSize], 0, (nSize - m_nSize) * sizeof(icUInt8Number));
  }
  m_nSize = nSize;

  return true;
}


/**
******************************************************************************
* Name: CIccTagEmbeddedHeightImage::Validate
*
* Purpose: Check tag data validity.
*
* Args:
*  sig = signature of tag being validated,
*  sReport = String to add report information to
*
* Return:
*  icValidateStatusOK if valid, or other error status.
******************************************************************************
*/
icValidateStatus CIccTagEmbeddedHeightImage::Validate(std::string sigPath, std::string &sReport, const CIccProfile* pProfile/*=NULL*/) const
{
  icValidateStatus rv = CIccTag::Validate(sigPath, sReport, pProfile);

  CIccInfo Info;
  std::string sSigPathName = Info.GetSigPathName(sigPath);

  switch (m_nSeamlesIndicator) {
  case 0:
  case 1:
    break;
  default:
    sReport += icMsgValidateNonCompliant;
    sReport += sSigPathName;
    sReport += " - Invalid data flag Seamless Indicator.\n";
    rv = icMaxStatus(rv, icValidateNonCompliant);
  }

  switch (m_nEncodingFormat) {
  case icPngImageType:
  case icTiffImageType:
    break;
  default:
    sReport += icMsgValidateNonCompliant;
    sReport += sSigPathName;
    sReport += " - Invalid data flag Encoding Image Type.\n";
    rv = icMaxStatus(rv, icValidateNonCompliant);
  }

  return rv;
}



/**
****************************************************************************
* Name: CIccTagEmbeddedNormalImage::CIccTagEmbeddedNormalImage
*
* Purpose: Constructor
*
* Args:
*  nSize =size of embedded image
*
*****************************************************************************
*/
CIccTagEmbeddedNormalImage::CIccTagEmbeddedNormalImage(int nSize/*=1*/)
{
  // Same as CIccTagData: clamp nSize, then allocate the clamped size (#2572).
  if (nSize < 1)
    nSize = 1;
  m_nSize = nSize;
  m_pData = (icUInt8Number*)calloc(m_nSize, sizeof(icUInt8Number));
  if (!m_pData)
    m_nSize = 0;
  m_nSeamlesIndicator = 0;
  m_nEncodingFormat = icPngImageType;
}


/**
****************************************************************************
* Name: CIccTagEmbeddedNormalImage::CIccTagEmbeddedNormalImage
*
* Purpose: Copy Constructor
*
* Args:
*  ITD = The CIccEmbeddedNormalImage object to be copied
*****************************************************************************
*/
CIccTagEmbeddedNormalImage::CIccTagEmbeddedNormalImage(const CIccTagEmbeddedNormalImage &IENI)
{
  m_nSeamlesIndicator = IENI.m_nSeamlesIndicator;
  m_nEncodingFormat = IENI.m_nEncodingFormat;
  m_nSize = IENI.m_nSize;

  m_pData = (icUInt8Number*)calloc(m_nSize, sizeof(icUInt8Number));
  if (m_pData)
    memcpy(m_pData, IENI.m_pData, sizeof(icUInt8Number)*m_nSize);
  else
    m_nSize = 0;
}


/**
****************************************************************************
* Name: CIccTagEmbeddedNormalImage::operator=
*
* Purpose: Copy Operator
*
* Args:
*  DataTag = The CIccTagData object to be copied
*****************************************************************************
*/
CIccTagEmbeddedNormalImage &CIccTagEmbeddedNormalImage::operator=(const CIccTagEmbeddedNormalImage &NormalImageTag)
{
  if (&NormalImageTag == this)
    return *this;

  m_nSeamlesIndicator = NormalImageTag.m_nSeamlesIndicator;
  m_nEncodingFormat = NormalImageTag.m_nEncodingFormat;
  m_nSize = NormalImageTag.m_nSize;

  free(m_pData);
  m_pData = (icUInt8Number*)calloc(m_nSize, sizeof(icUInt8Number));
  if (m_pData)
    memcpy(m_pData, NormalImageTag.m_pData, sizeof(icUInt8Number)*m_nSize);
  else
    m_nSize = 0;

  return *this;
}


/**
****************************************************************************
* Name: CIccTagEmbeddedNormalImage::~CIccTagEmbeddedNormalImage
*
* Purpose: Destructor
*
*****************************************************************************
*/
CIccTagEmbeddedNormalImage::~CIccTagEmbeddedNormalImage()
{
  free(m_pData);
}


/**
****************************************************************************
* Name: CIccTagEmbeddedNormalImage::Read
*
* Purpose: Read in the tag contents into a data block
*
* Args:
*  size - # of bytes in tag,
*  pIO - IO object to read tag from
*
* Return:
*  true = successful, false = failure
*****************************************************************************
*/
bool CIccTagEmbeddedNormalImage::Read(icUInt32Number size, CIccIO *pIO)
{
  icTagTypeSignature sig;

  if (sizeof(icTagTypeSignature) +
    sizeof(icUInt32Number) +
    sizeof(icUInt32Number) +
    sizeof(icUInt32Number) +
    sizeof(icUInt8Number) > size)
    return false;

  if (!pIO) {
    return false;
  }

  if (!pIO->Read32(&sig))
    return false;

  if (!pIO->Read32(&m_nReserved))
    return false;

  if (!pIO->Read32(&m_nSeamlesIndicator))
    return false;

  if (!pIO->Read32(&m_nEncodingFormat))
    return false;

  icUInt32Number nNum = size - 4 * sizeof(icUInt32Number);

  if (!SetSize(nNum))
    return false;

  if (pIO->Read8(m_pData, nNum) != nNum)
    return false;

  return true;
}


/**
****************************************************************************
* Name: CIccTagEmbeddedNormalImage::Write
*
* Purpose: Write the tag to a file
*
* Args:
*  pIO - The IO object to write tag to.
*
* Return:
*  true = succesful, false = failure
*****************************************************************************
*/
bool CIccTagEmbeddedNormalImage::Write(CIccIO *pIO)
{
  icTagTypeSignature sig = GetType();

  if (!pIO)
    return false;

  // Same as CIccTagEmbeddedHeightImage::Write: a zero-byte image has no form
  // Read() accepts (#2572).
  if (!m_nSize)
    return false;

  if (!pIO->Write32(&sig))
    return false;

  if (!pIO->Write32(&m_nReserved))
    return false;

  if (!pIO->Write32(&m_nSeamlesIndicator))
    return false;

  if (!pIO->Write32(&m_nEncodingFormat))
    return false;

  if (pIO->Write8(m_pData, m_nSize) != m_nSize)
    return false;

  return true;
}


/**
****************************************************************************
* Name: CIccTagEmbeddedNormalImage::Describe
*
* Purpose: Dump data associated with the tag to a string
*
* Args:
*  sDescription - string to concatenate tag dump to
*****************************************************************************
*/
void CIccTagEmbeddedNormalImage::Describe(std::string &sDescription, int /* nVerboseness */)
{
  const size_t bufSize = 128;
  icChar buf[bufSize];

  snprintf(buf, bufSize, "\nSeamlessIndicater: %u\n", (unsigned int)m_nSeamlesIndicator);
  sDescription += buf;

  switch (m_nEncodingFormat) {
  case icPngImageType:
    strcpy(buf, "EncodingFormat: PNG\n");
    break;
  case icTiffImageType:
    strcpy(buf, "EncodingFormat: TIFF\n");
    break;
  default:
    snprintf(buf, bufSize, "EncodingFormat: %u", (unsigned int)m_nEncodingFormat);
    break;
  }
  sDescription += buf;

  sDescription += "\nImage Data:\n";

  // CWE-400/CWE-834: m_nSize is the image byte count derived from the tag byte size
  // in Read() and m_pData is allocated to match; assert an explicit ceiling so a
  // corrupted size can't drive an unbounded per-byte hex dump of the image data.
  const icUInt32Number nMaxImageDataBytes = 0x10000000;
  if (m_nSize > nMaxImageDataBytes)
    return;

  for (int i = 0; i < (int)m_nSize; i++) {
    if (!(i & 0x1f))
      sDescription += "\n";
    snprintf(buf, bufSize, "%02X", m_pData[i]);
    sDescription += buf;
  }
  sDescription += "\n";
}

/**
****************************************************************************
* Name: CIccTagEmbeddedNormalImage::SetSize
*
* Purpose: Sets the size of the data array.
*
* Args:
*  nSize - number of data entries,
*  bZeroNew - flag to zero newly formed values
*****************************************************************************
*/
bool CIccTagEmbeddedNormalImage::SetSize(icUInt32Number nSize, bool bZeroNew/*=true*/)
{
  if (m_nSize == nSize)
    return true;

  m_pData = (icUInt8Number*)icRealloc(m_pData, nSize * sizeof(icUInt8Number));
  if (!m_pData) {
    m_nSize = 0;
    return false;
  }

  if (bZeroNew && nSize > m_nSize) {
    memset(&m_pData[m_nSize], 0, (nSize - m_nSize) * sizeof(icUInt8Number));
  }
  m_nSize = nSize;

  return true;
}


/**
******************************************************************************
* Name: CIccTagEmbeddedNormalImage::Validate
*
* Purpose: Check tag data validity.
*
* Args:
*  sig = signature of tag being validated,
*  sReport = String to add report information to
*
* Return:
*  icValidateStatusOK if valid, or other error status.
******************************************************************************
*/
icValidateStatus CIccTagEmbeddedNormalImage::Validate(std::string sigPath, std::string &sReport, const CIccProfile* pProfile/*=NULL*/) const
{
  icValidateStatus rv = CIccTag::Validate(sigPath, sReport, pProfile);

  CIccInfo Info;
  std::string sSigPathName = Info.GetSigPathName(sigPath);

  switch (m_nSeamlesIndicator) {
  case 0:
  case 1:
    break;
  default:
    sReport += icMsgValidateNonCompliant;
    sReport += sSigPathName;
    sReport += " - Invalid data flag Seamless Indicator.\n";
    rv = icMaxStatus(rv, icValidateNonCompliant);
  }

  switch (m_nEncodingFormat) {
  case icPngImageType:
    if (m_nSize > 4 && m_pData) {
      unsigned char PNGhdr[] = { 'P', 'N', 'G' };
      if (memcmp(m_pData+1, PNGhdr, 3)) {
        sReport += icMsgValidateNonCompliant;
        sReport += sSigPathName;
        sReport += " - Non-PNG file stored as Embedded image.\n";
        rv = icMaxStatus(rv, icValidateNonCompliant);
      }
    }
    break;
  case icTiffImageType:
    if (m_nSize > 4 && m_pData) {
      unsigned char IIhdr[] = { 'I', 'I', 42, 0 };
      unsigned char MMhdr[] = { 'M', 'M', 0, 42 };

      if (memcmp(m_pData, IIhdr, 4) && memcmp(m_pData, MMhdr, 4)) {
        sReport += icMsgValidateNonCompliant;
        sReport += sSigPathName;
        sReport += " - Non-TIFF file stored as Embedded image.\n";
        rv = icMaxStatus(rv, icValidateNonCompliant);
      }
    }
    break;
  default:
    sReport += icMsgValidateNonCompliant;
    sReport += sSigPathName;
    sReport += " - Invalid data flag Encoding Image Type.\n";
    rv = icMaxStatus(rv, icValidateNonCompliant);
  }

  return rv;
}



#ifdef USEICCDEVNAMESPACE
} //namespace iccDEV
#endif
