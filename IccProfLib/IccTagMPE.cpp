/** @file
    File:       IccTagMpe.cpp

    Contains:   Implementation of MultiProcessElementType Tag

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
// -Initial implementation by Max Derhak 1-30-2006
//
//////////////////////////////////////////////////////////////////////

#ifdef WIN32
#pragma warning( disable: 4786) //disable warning in <list.h>
#endif

#include <cstdio>
#include <cmath>
#include <cstring>
#include <cstdlib>
#include "IccTagMPE.h"
#include "IccIO.h"
#include "IccMpeCalc.h"  // shared MAX_CALC_ELEMENTS element-count cap
#include "IccMpeFactory.h"
#include <map>
#include <set>
#include <new>
#include "IccUtil.h"
#include "IccProfile.h"

#ifdef USEICCDEVNAMESPACE
namespace iccDEV {
#endif

IIccExtensionMpe::~IIccExtensionMpe()
{
}

/**
 ******************************************************************************
 * Name: CIccApplyMpe::CIccApplyMpe
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccApplyMpe::CIccApplyMpe(CIccMultiProcessElement *pElem)
{
  m_pElem = pElem;
  m_pApplyTag = NULL;

  // Resolved here rather than per pixel; see IsAcsElem(). An element's ACS-ness
  // is fixed once the list is read, so this is a load-time property.
  m_bIsAcs = pElem ? pElem->IsAcs() : false;
}


/**
 ******************************************************************************
 * Name: CIccApplyMpe::~CIccApplyMpe
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccApplyMpe::~CIccApplyMpe()
{
}


/**
 ******************************************************************************
 * Name: CIccMultiProcessElement::Create
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccMultiProcessElement* CIccMultiProcessElement::Create(icElemTypeSignature sig)
{
  return CIccMpeCreator::CreateElement(sig);
}

/**
 ******************************************************************************
 * Name: CIccMultiProcessElement::GetNewApply()
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
******************************************************************************/
CIccApplyMpe* CIccMultiProcessElement::GetNewApply( CIccApplyTagMpe * /* 'pApplyTag */ )
{
  return new CIccApplyMpe(this);
}


/**
 ******************************************************************************
 * Name: CIccMpeUnknown::CIccMpeUnknown
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccMpeUnknown::CIccMpeUnknown()
{
   m_sig = icSigUnknownElemType;
   m_nReserved = 0;
   m_nInputChannels = 0;
   m_nOutputChannels = 0;
   m_nSize = 0;
   m_pData = 0;
}

/**
 ******************************************************************************
 * Name: CIccMpeUnknown::CIccMpeUnknown
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccMpeUnknown::CIccMpeUnknown(const CIccMpeUnknown &elem)
{
   m_sig = elem.m_sig;
   m_nReserved = elem.m_nReserved;
   m_nInputChannels = elem.m_nInputChannels;
   m_nOutputChannels = elem.m_nOutputChannels;
   m_nSize = elem.m_nSize;
   if (m_nSize) {
     m_pData = (icUInt8Number*)malloc(m_nSize);
     if (m_pData)
       memcpy(m_pData, elem.m_pData, m_nSize);
   }
   else
     m_pData = NULL;
}

/**
 ******************************************************************************
 * Name: CIccMpeUnknown::operator=
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccMpeUnknown &CIccMpeUnknown::operator=(const CIccMpeUnknown &elem)
{
  free(m_pData);

  m_sig = elem.m_sig;
  m_nReserved = elem.m_nReserved;
  m_nInputChannels = elem.m_nInputChannels;
  m_nOutputChannels = elem.m_nOutputChannels;
  m_nSize = elem.m_nSize;
  if (m_nSize) {
    m_pData = (icUInt8Number*)malloc(m_nSize);
    if (m_pData)
       memcpy(m_pData, elem.m_pData, m_nSize);
  }
  else
    m_pData = NULL;

  return (*this);
}

/**
 ******************************************************************************
 * Name: CIccMpeUnknown::~CIccMpeUnknown
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccMpeUnknown::~CIccMpeUnknown()
{
  free(m_pData);
}

/**
******************************************************************************
* Name: CIccMpeUnknown::SetType
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
void CIccMpeUnknown::SetType(icElemTypeSignature sig)
{
  m_sig = sig;
}

/**
******************************************************************************
* Name: CIccMpeUnknown::Describe
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
void CIccMpeUnknown::SetChannels(icUInt16Number nInputChannels, icUInt16Number nOutputChannels)
{
  m_nInputChannels = nInputChannels;
  m_nOutputChannels = nOutputChannels;
}

/**
 ******************************************************************************
 * Name: CIccMpeUnknown::Describe
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
void CIccMpeUnknown::Describe(std::string &sDescription, int nVerboseness)
{
  const size_t bufSize = 128;
  icChar buf[bufSize], sigbuf[40];

  snprintf(buf, bufSize, "Unknown Element(%s) Type of %u Bytes.",
          icGetSig(sigbuf, 40, m_sig), (unsigned int) m_nSize);
  sDescription += buf;

  if (nVerboseness > 50) {
    sDescription += "\n\nData Follows:\n";

    icMemDump(sDescription, m_pData, m_nSize);
  }
}

/**
 ******************************************************************************
 * Name: CIccMpeUnknown::SetDataSize
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
bool CIccMpeUnknown::SetDataSize(icUInt32Number nSize, bool /* bZeroData =true */)
{
  bool rv = true;
  free(m_pData);

  // Prevent excessive allocation - limit to 256MB for unknown MPE data
  const icUInt32Number MAX_MPE_UNKNOWN_SIZE = 268435456; // 256 MB
  if (nSize > MAX_MPE_UNKNOWN_SIZE) {
    m_pData = NULL;
    m_nSize = 0;
    return false;
  }

  m_nSize = nSize;
  if (m_nSize) {
    m_pData = (icUInt8Number*)malloc(m_nSize);
    if (!m_pData) {
      rv = false;
      m_nSize = 0;
    }
  }
  else
    m_pData = NULL;

  return rv;
}

/**
 ******************************************************************************
 * Name: CIccMpeUnknown::Read
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
bool CIccMpeUnknown::Read(icUInt32Number nSize, CIccIO *pIO)
{
  icUInt32Number nHeaderSize = sizeof(icUInt32Number) + 
    sizeof(icUInt32Number) + 
    sizeof(icUInt16Number) + 
    sizeof(icUInt16Number);

  if (nHeaderSize > nSize)
    return false;

  if (!pIO) {
    return false;
  }

  if (!pIO->Read32(&m_sig))
    return false;

  if (!pIO->Read32(&m_nReserved))
    return false;

  if (!pIO->Read16(&m_nInputChannels))
    return false;

  if (!pIO->Read16(&m_nOutputChannels))
    return false;

  icUInt32Number nDataSize = nSize - nHeaderSize;

  if (nDataSize) {
    if (!SetDataSize(nDataSize, false))
      return false;

    if (pIO->Read8(m_pData, nDataSize)!= nDataSize)
      return false;
  }

  return true;
}

/**
 ******************************************************************************
 * Name: CIccMpeUnknown::Write
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
bool CIccMpeUnknown::Write(CIccIO *pIO)
{
  if (!pIO)
    return false;

  //icUInt32Number elemStart = pIO->Tell();

  if (!pIO->Write32(&m_sig))
    return false;

  if (!pIO->Write32(&m_nReserved))
    return false;

  if (!pIO->Write16(&m_nInputChannels))
    return false;

  if (!pIO->Write16(&m_nOutputChannels))
    return false;

  if (m_nSize) {
    if (pIO->Write8(m_pData, m_nSize)!= m_nSize)
      return false;
  }

  return true;
}

/**
 ******************************************************************************
 * Name: CIccMpeUnknown::Validate
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
icValidateStatus CIccMpeUnknown::Validate(std::string sigPath, std::string &sReport, const CIccTagMultiProcessElement* /* pMPE =NULL */, const CIccProfile * /* pProfile =NULL */) const
{
  CIccInfo Info;
  icChar buf[40];
  std::string sSigPathName = Info.GetSigPathName(sigPath);

  sReport += icMsgValidateCriticalError;
  sReport += sSigPathName;
  sReport += " - Contains unknown processing element type (";
  icGetSig(buf, 40, m_sig, true);
  sReport += buf;
  sReport += ").\n";

  return icValidateCriticalError;
}


/**
 ******************************************************************************
 * Name: CIccProcessElement::Validate
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
icValidateStatus CIccMultiProcessElement::Validate(std::string sigPath, std::string &sReport, const CIccTagMultiProcessElement* /* pMPE =NULL */, const CIccProfile * /* pProfile =NULL */) const
{
  icValidateStatus rv = icValidateOK;

  CIccInfo Info;
  std::string sSigPathName = Info.GetSigPathName(sigPath+icGetSigPath(GetType()));

  // In the four CLUT elements, byte 7 of the reserved field is an
  // interpolationHintType (ICC.2:2023 clause 4.2.5 Table 1; Tables 113, 114,
  // 117 and 122), and only bytes 4-6 are reserved.
  icUInt32Number nReserved = m_nReserved;
  switch (GetType()) {
  case icSigCLutElemType:
  case icSigExtCLutElemType:
  case icSigEmissionCLUTElemType:
  case icSigReflectanceCLUTElemType:
    if ((nReserved & 0xFF) > 2) {
      sReport += icMsgValidateNonCompliant;
      sReport += sSigPathName;
      sReport += " - Invalid interpolation hint.\n";
      rv = icValidateNonCompliant;
    }
    nReserved &= 0xFFFFFF00;
    break;

  default:
    break;
  }

  if (nReserved!=0) {
    sReport += icMsgValidateNonCompliant;
    sReport += sSigPathName;
    sReport += " - Reserved Value must be zero.\n";

    rv = icValidateNonCompliant;
  }

  return rv;
}


/**
 ******************************************************************************
 * Name: CIccDblPixelBuffer::CIccDblPixelBuffer
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccDblPixelBuffer::CIccDblPixelBuffer()
{
  m_nMaxChannels = 0;
  m_nLastNumChannels = 0;
  m_pixelBuf1 = NULL;
  m_pixelBuf2 = NULL;
}


/**
 ******************************************************************************
 * Name: CIccDblPixelBuffer::CIccDblPixelBuffer
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccDblPixelBuffer::CIccDblPixelBuffer(const CIccDblPixelBuffer &buf)
{
  m_nLastNumChannels = 0;
  m_nMaxChannels = buf.m_nMaxChannels;
  if (m_nMaxChannels) {
    m_pixelBuf1 = (icFloatNumber*)malloc(m_nMaxChannels*sizeof(icFloatNumber));
    if (m_pixelBuf1)
      memcpy(m_pixelBuf1, buf.m_pixelBuf1, m_nMaxChannels*sizeof(icFloatNumber));

    m_pixelBuf2 = (icFloatNumber*)malloc(m_nMaxChannels*sizeof(icFloatNumber));
    if (m_pixelBuf2)
      memcpy(m_pixelBuf2, buf.m_pixelBuf2, m_nMaxChannels*sizeof(icFloatNumber));
  }
  else {
    m_pixelBuf1 = NULL;;
    m_pixelBuf2 = NULL;
  }
}


/**
 ******************************************************************************
 * Name: CIccDblPixelBuffer::CIccDblPixelBuffer
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccDblPixelBuffer& CIccDblPixelBuffer::operator=(const CIccDblPixelBuffer &buf)
{
  Clean();

  m_nMaxChannels = buf.m_nMaxChannels;
  if (m_nMaxChannels) {
    m_pixelBuf1 = (icFloatNumber*)malloc(m_nMaxChannels*sizeof(icFloatNumber));
    if (m_pixelBuf1)
      memcpy(m_pixelBuf1, buf.m_pixelBuf1, m_nMaxChannels*sizeof(icFloatNumber));

    m_pixelBuf2 = (icFloatNumber*)malloc(m_nMaxChannels*sizeof(icFloatNumber));
    if (m_pixelBuf2)
      memcpy(m_pixelBuf2, buf.m_pixelBuf2, m_nMaxChannels*sizeof(icFloatNumber));
  }
  else {
    m_pixelBuf1 = NULL;;
    m_pixelBuf2 = NULL;
  }

  return *this;
}

/**
 ******************************************************************************
 * Name: CIccDblPixelBuffer::~CIccDblPixelBuffer
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccDblPixelBuffer::~CIccDblPixelBuffer()
{
  Clean();
}


/**
 ******************************************************************************
 * Name: CIccDblPixelBuffer::CIccDblPixelBuffer
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
void CIccDblPixelBuffer::Clean()
{
  free(m_pixelBuf1);
  m_pixelBuf1 = NULL;

  free(m_pixelBuf2);
  m_pixelBuf2 = NULL;
    
  m_nMaxChannels = 0;
  m_nLastNumChannels = 0;
}

/**
 ******************************************************************************
 * Name: CIccDblPixelBuffer::CIccDblPixelBuffer
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
bool CIccDblPixelBuffer::Begin()
{
  m_pixelBuf1 = (icFloatNumber*)calloc(m_nMaxChannels, sizeof(icFloatNumber));
  m_pixelBuf2 = (icFloatNumber*)calloc(m_nMaxChannels, sizeof(icFloatNumber));

  return (!m_nMaxChannels || (m_pixelBuf1!=NULL && m_pixelBuf2!=NULL));
}


/**
******************************************************************************
* Name: CIccApplyTagMpe::CIccApplyTagMpe
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
CIccApplyTagMpe::CIccApplyTagMpe(CIccTagMultiProcessElement *pTag)
{
  m_pTag = pTag;
  m_list = NULL;
}


/**
******************************************************************************
* Name: CIccApplyTagMpe::~CIccApplyTagMpe
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
CIccApplyTagMpe::~CIccApplyTagMpe()
{
  if (m_list) {
    // Several positions can share one apply object.
    std::set<CIccApplyMpe*> deleted;
    CIccApplyMpeList::iterator i;

    for (i=m_list->begin(); i!=m_list->end(); i++) {
      if (deleted.insert(i->ptr).second)
        delete i->ptr;
    }

    delete m_list;
  }
}


/**
******************************************************************************
* Name: CIccApplyTagMpe::CIccApplyTagMpe
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
bool CIccApplyTagMpe::AppendElem(CIccMultiProcessElement *pElem)
{
  if (!m_list)
    m_list = new (std::nothrow) CIccApplyMpeList();

  if (!m_list)
    return false;

  // The positions run one after the other, so those that list one element use
  // one apply object, as successive pixels do.
  CIccApplyMpe *&pApply = m_applies[pElem];
  if (!pApply)
    pApply = pElem->GetNewApply(this);

  if (!pApply)
    return false;

  CIccApplyMpePtr ptr;

  ptr.ptr = pApply;
  m_list->push_back(ptr);

  return true;
}


/**
 ******************************************************************************
 * Name: CIccTagMultiProcessElement::CIccTagMultiProcessElement
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccTagMultiProcessElement::CIccTagMultiProcessElement(icUInt16Number nInputChannels/* =0 */, icUInt16Number nOutputChannels/* =0 */)
{
  m_nReserved = 0;
  m_list = NULL;
  m_nProcElements = 0;
  m_position = NULL;
  m_nBufChannels = 0;

  m_nInputChannels = nInputChannels;
  m_nOutputChannels = nOutputChannels;

  m_pAppliedPCC = NULL;
  m_pProfilePCC = NULL;

  m_pCmmEnvVarLookup = NULL;
}

// Copy each element once, so positions that share one still do in the copy.
static void icCopyElements(CIccMultiProcessElementList &dst, const CIccMultiProcessElementList &src,
                           CIccTagMultiProcessElement *pParent)
{
  std::map<const CIccMultiProcessElement*, CIccMultiProcessElement*> copies;

  for (const auto &elem : src) {
    CIccMultiProcessElementPtr ptr;
    CIccMultiProcessElement *&pCopy = copies[elem.ptr];
    if (!pCopy) {
      pCopy = (CIccMultiProcessElement*)elem.ptr->NewCopy();
      pCopy->SetParentObject(pParent);
    }
    ptr.ptr = pCopy;
    dst.push_back(ptr);
  }
}

/**
 ******************************************************************************
 * Name: CIccTagMultiProcessElement::CIccTagMultiProcessElement
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccTagMultiProcessElement::CIccTagMultiProcessElement(const CIccTagMultiProcessElement &lut)
{
  m_position = NULL;
  m_list = NULL;
  m_nProcElements = 0;
    
  m_nReserved = lut.m_nReserved;

  if (lut.m_list) {
    m_list = new CIccMultiProcessElementList();

    icCopyElements(*m_list, *lut.m_list, this);
  }
  m_nInputChannels = lut.m_nInputChannels;
  m_nOutputChannels = lut.m_nOutputChannels;

  // #2699/#2703: m_nBufChannels was the one member this constructor left
  // uninitialised. Begin() sets it from the element list, but returns early for
  // an empty list, so a copied tag with no elements reached GetNewApply() and
  // sized its CIccDblPixelBuffer from garbage (MemorySanitizer, via
  // CIccProfile's copy constructor -> NewCopy()). Copied like the other cached
  // Begin() state below; for a tag never begun it is the constructor's 0.
  m_nBufChannels = lut.m_nBufChannels;

  if (lut.m_nProcElements && lut.m_position) {
    m_position = (icPositionNumber*)malloc(lut.m_nProcElements*sizeof(icPositionNumber));
    if (m_position) {
      memcpy(m_position, lut.m_position, lut.m_nProcElements*sizeof(icPositionNumber));
    }
    m_nProcElements = lut.m_nProcElements;
  }

  m_pAppliedPCC = lut.m_pAppliedPCC;
  m_pProfilePCC = lut.m_pProfilePCC;

  m_pCmmEnvVarLookup = lut.m_pCmmEnvVarLookup;
}

/**
 ******************************************************************************
 * Name: &operator=
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccTagMultiProcessElement &CIccTagMultiProcessElement::operator=(const CIccTagMultiProcessElement &lut)
{
  // Clean() below frees the element list and positions before they are copied
  // from lut, so assigning a tag to itself used to empty it.
  if (&lut == this)
    return *this;

  Clean();

  m_nReserved = lut.m_nReserved;

  if (lut.m_list) {
    m_list = new CIccMultiProcessElementList();

    icCopyElements(*m_list, *lut.m_list, this);
  }
  m_nInputChannels = lut.m_nInputChannels;
  m_nOutputChannels = lut.m_nOutputChannels;

  // Same as the copy constructor (#2699). Clean() does not reset it, so without
  // this an assigned tag kept the buffer width of whatever it held before.
  m_nBufChannels = lut.m_nBufChannels;

  if (lut.m_nProcElements && lut.m_position) {
    m_position = (icPositionNumber*)malloc(lut.m_nProcElements*sizeof(icPositionNumber));
    if (m_position) {
      memcpy(m_position, lut.m_position, lut.m_nProcElements*sizeof(icPositionNumber));
    }
    m_nProcElements = lut.m_nProcElements;
  }

  m_pAppliedPCC = lut.m_pAppliedPCC;
  m_pProfilePCC = lut.m_pProfilePCC;

  m_pCmmEnvVarLookup = lut.m_pCmmEnvVarLookup;

  return *this;
}

/**
 ******************************************************************************
 * Name: CIccTagMultiProcessElement::~CIccTagMultiProcessElement
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccTagMultiProcessElement::~CIccTagMultiProcessElement()
{
  Clean();
}

typedef std::map<CIccMultiProcessElement*, icPositionNumber> CIccLutPtrMap;
typedef std::map<icUInt32Number, CIccMultiProcessElement*> CIccLutOffsetMap;

static bool icGetWritePosition(int64_t base, int64_t start, int64_t end, icPositionNumber &position)
{
  const int64_t maxU32 = 0xffffffffLL;

  if (base < 0 || start < base || end <= start)
    return false;
  if (start - base > maxU32 || end - start > maxU32)
    return false;

  position.offset = (icUInt32Number)(start - base);
  position.size = (icUInt32Number)(end - start);
  return true;
}

/**
 ******************************************************************************
 * Name: CIccTagMultiProcessElement::Clean
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
void CIccTagMultiProcessElement::Clean()
{
  if (m_list) {
    CIccLutPtrMap map;
    CIccMultiProcessElementList::iterator i;

    for (i=m_list->begin(); i!=m_list->end(); i++) {
      if (!map[i->ptr].offset) {
        map[i->ptr].offset = 1;
        i->ptr->SetParentObject(nullptr);
        delete i->ptr;
      }
    }

    delete m_list;
    m_list = NULL;
  }

  free(m_position);
  m_position = NULL;

  m_nProcElements = 0;
}

/**
 ******************************************************************************
 * Name: CIccTagMultiProcessElement::IsSupported
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
bool CIccTagMultiProcessElement::IsSupported()
{
  if (m_list) {
    CIccMultiProcessElementList::iterator i;

    for (i=m_list->begin(); i!=m_list->end(); i++) {
      if (!i->ptr->IsSupported())
        return false;
    }
  }

  return true;
}



/**
 ******************************************************************************
 * Name: CIccTagMultiProcessElement::Describe
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
void CIccTagMultiProcessElement::Describe(std::string &sDescription, int nVerboseness)
{
  const size_t bufSize = 128;
  icChar buf[bufSize];

  snprintf(buf, bufSize, "BEGIN MULTI_PROCESS_ELEMENT_TAG %d %d\n", m_nInputChannels, m_nOutputChannels);
  sDescription += buf;
  sDescription += "\n";

  CIccMultiProcessElementList::iterator i;
  std::map<const CIccMultiProcessElement*, int> first;
  int j;

  if (m_list) {
    for (j=0, i=m_list->begin(); i!=m_list->end(); j++, i++) {
      snprintf(buf, bufSize, "PROCESS_ELEMENT #%d\n", j+1);
      sDescription += buf;
      const int nFirst = first.emplace(i->ptr, j+1).first->second;
      if (nFirst <= j) {
        snprintf(buf, bufSize, "Same as PROCESS_ELEMENT #%d\n", nFirst);
        sDescription += buf;
      }
      else
        i->ptr->Describe(sDescription, nVerboseness);
      sDescription += "\n";
    }
  }
  sDescription += "END MULTI_PROCESS_ELEMENT_TAG\n";
}

/**
 ******************************************************************************
 * Name: CIccTagMultiProcessElement::Attach
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
void CIccTagMultiProcessElement::Attach(CIccMultiProcessElement *pElement)
{
  if (!m_list) {
    m_list = new CIccMultiProcessElementList();
  }

  CIccMultiProcessElementPtr ptr;

  ptr.ptr = pElement;

  m_list->push_back(ptr);
  pElement->SetParentObject(this);
}

/**
******************************************************************************
* Name: CIccTagMultiProcessElement::Insert
*
* Purpose:
*
* Args:
*
* Return:
******************************************************************************/
void CIccTagMultiProcessElement::Insert(CIccMultiProcessElement *pElement)
{
  if (!m_list) {
    m_list = new CIccMultiProcessElementList();
  }

  CIccMultiProcessElementPtr ptr;

  ptr.ptr = pElement;

  m_list->push_front(ptr);
  pElement->SetParentObject(this);
}


/**
 ******************************************************************************
 * Name: CIccTagMultiProcessElement::Read
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
bool CIccTagMultiProcessElement::Read(icUInt32Number size, CIccIO *pIO)
{
  icTagTypeSignature sig;
  
  icUInt32Number headerSize = sizeof(icUInt32Number) + 
    sizeof(icUInt32Number) + 
    sizeof(icUInt16Number) +
    sizeof(icUInt16Number) +
    sizeof(icUInt32Number);

  if (headerSize > size)
    return false;

  if (!pIO) {
    return false;
  }

  Clean();

  int64_t tagStart = pIO->Tell();
  if (tagStart < 0)
    return false;

  if (!pIO->Read32(&sig))
    return false;

  if (!pIO->Read32(&m_nReserved))
    return false;

  if (!pIO->Read16(&m_nInputChannels))
    return false;

  if (!pIO->Read16(&m_nOutputChannels))
    return false;

  if (!pIO->Read32(&m_nProcElements))
    return false;

  // CWE-400/CWE-834: m_nProcElements is a 32-bit count read straight from the
  // profile with no ICC.2-imposed maximum. Reject counts at or above the shared
  // MAX_CALC_ELEMENTS cap (IccMpeCalc.h) before sizing m_position[] so a corrupt
  // or hostile count cannot force an unbounded allocation; the byte-size check
  // immediately below is the tighter, authoritative bound. ">= reject": a valid
  // count is strictly less than the cap.
  if (m_nProcElements >= MAX_CALC_ELEMENTS)
    return false;

  if ( (headerSize + (icUInt64Number)m_nProcElements*sizeof(icPositionNumber)) > size)
    return false;

  m_list = new (std::nothrow) CIccMultiProcessElementList();

  if (!m_list)
    return false;

  m_position = (icPositionNumber*)calloc(m_nProcElements, sizeof(icPositionNumber));

  if (!m_position)
    return false;

  CIccLutOffsetMap loadedElements;
  std::map<icUInt32Number, icUInt64Number> work; // of each of them

  // One for all the calculators in the tag, which may share data with each other
  CIccCalcReadBudget budget(size);
  icUInt64Number nElemBytes = 0;

  icUInt32Number i;
  // CWE-400/CWE-834: m_nProcElements is rejected at >= MAX_CALC_ELEMENTS above and
  // m_position[] is sized to match, so this position-table read never exceeds the
  // allocation. Mirror the cap in the loop condition so the bound is explicit at the
  // point of iteration (a valid count is strictly less than the cap).
  for (i=0; i<m_nProcElements && i<MAX_CALC_ELEMENTS; i++) {
    if (!pIO->Read32(&m_position[i].offset))
      return false;
    if (!pIO->Read32(&m_position[i].size))
      return false;
  }

  CIccMultiProcessElementPtr ptr;
  icElemTypeSignature sigElem;

  // CWE-400/CWE-834: same m_nProcElements bound as the position-table read above;
  // mirror MAX_CALC_ELEMENTS inline so the element-load walk has an explicit cap.
  for (i=0; i<m_nProcElements && i<MAX_CALC_ELEMENTS; i++) {
    if (m_position[i].size > size || m_position[i].offset > size - m_position[i].size) {
      return false;
    }

    //Use hash to cache offset duplication
    CIccMultiProcessElement *element = loadedElements[m_position[i].offset];
    if (!element) {
      int64_t pos = tagStart + m_position[i].offset;

      if (pIO->Seek(pos, icSeekSet)!= pos) {
        return false;
      }

      if (!pIO->Read32(&sigElem)) {
        return false;
      }
      
      if (pIO->Seek(pos, icSeekSet)!= pos) {
        return false;
      }

      // Elements only add up to more than the tag when they overlap. They are read
      // apart, so count what goes beyond the tag, also toward the limit of the
      // profile. A calculator counts itself for the first.
      nElemBytes += m_position[i].size;
      if (nElemBytes > size &&
          (!CIccTagReadBudget::Charge(m_position[i].size) ||
           (sigElem != icSigCalculatorElemType &&
            !CIccCalcReadBudget::Charge(m_position[i].size)))) {
        return false;
      }

      element = CIccMultiProcessElement::Create(sigElem);
      if (!element) {
        return false;
      }

      const icUInt64Number nWork = CIccTagReadBudget::GetWork();
      if (!element->Read(m_position[i].size, pIO)) {
        delete element;
        return false;
      }

      loadedElements[m_position[i].offset] = element;
      work[m_position[i].offset] = CIccTagReadBudget::GetWork() - nWork +
                                   CIccTagReadBudget::Work(m_position[i].size);
    }
    else {
      CIccTagReadBudget::AddWork(work[m_position[i].offset]);
    }
    ptr.ptr = element;

    m_list->push_back(ptr);
    element->SetParentObject(this);
  }

  return true;
}

/**
 ******************************************************************************
 * Name: CIccTagMultiProcessElement::Write
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
bool CIccTagMultiProcessElement::Write(CIccIO *pIO)
{
  icTagTypeSignature sig = GetType();

  if (!pIO)
    return false;

  int64_t tagStart = pIO->Tell();
  if (tagStart < 0)
    return false;

  if (!pIO->Write32(&sig))
    return false;

  if (!pIO->Write32(&m_nReserved))
    return false;

  if (!pIO->Write16(&m_nInputChannels))
    return false;

  if (!pIO->Write16(&m_nOutputChannels))
    return false;

  if (m_list) {
    m_nProcElements = (icUInt32Number)m_list->size();
  }
  else {
    m_nProcElements = 0;
  }
  
  if (!pIO->Write32(&m_nProcElements))
    return false;

  if (m_nProcElements) {
    int64_t offsetPos = pIO->Tell();
    if (offsetPos < tagStart)
      return false;

    free(m_position);
    m_position = (icPositionNumber*)calloc(m_nProcElements, sizeof(icPositionNumber));

    if (!m_position)
      return false;

    //Write an empty position table
    icUInt32Number j, zeros[2] = { 0, 0 };
    // CWE-400/CWE-834: m_nProcElements mirrors m_list->size() (a Read-capped or
    // programmatically bounded element list); mirror MAX_CALC_ELEMENTS inline so the
    // placeholder-table write has an explicit upper bound.
    for (j=0; j<m_nProcElements && j<MAX_CALC_ELEMENTS; j++) {
      if (pIO->Write32(zeros, 2)!=2)
        return false;
    }

    CIccLutPtrMap map;
    CIccMultiProcessElementList::iterator i;
    icPositionNumber position;

    //Write out each process element
    for (j=0, i=m_list->begin(); i!=m_list->end(); i++, j++) {
      if (map.find(i->ptr)==map.end()) {
        int64_t start = pIO->Tell();
        if (start < tagStart)
          return false;

        if (!i->ptr->Write(pIO))
          return false;

        int64_t end = pIO->Tell();
        if (!icGetWritePosition(tagStart, start, end, position))
          return false;

        if (!pIO->Align32())
          return false;

        map[i->ptr] = position;
      }
      m_position[j] = map[i->ptr];
    }

    int64_t endPos = pIO->Tell();
    if (endPos < offsetPos)
      return false;

    if (pIO->Seek(offsetPos, icSeekSet)<0)
      return false;

    // CWE-400/CWE-834: same m_nProcElements bound as the placeholder write above;
    // mirror MAX_CALC_ELEMENTS inline on the final position-table write.
    for (j=0; j<m_nProcElements && j<MAX_CALC_ELEMENTS; j++) {
      if (!pIO->Write32(&m_position[j].offset))
        return false;
      if (!pIO->Write32(&m_position[j].size))
        return false;
    }

    if (pIO->Seek(endPos, icSeekSet)<0)
      return false;
  }

  return true;
}

/**
******************************************************************************
* Name: CIccTagMultiProcessElement::GetElement
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
CIccMultiProcessElement *CIccTagMultiProcessElement::GetElement(int nIndex)
{
  if (!m_list)
    return NULL;

  CIccMultiProcessElementList::iterator i;
  int j;

  for(i=m_list->begin(), j=0; j<nIndex && i!=m_list->end(); i++, j++);

  if (i!=m_list->end())
    return i->ptr;

  return NULL;
}

/**
 ******************************************************************************
 * Name: CIccTagMultiProcessElement::NumElements
 *
 * Purpose:
 *
 * Args:
 *
 * Return:
 ******************************************************************************/
icUInt32Number CIccTagMultiProcessElement::NumElements() const
{
  return m_list ? (icUInt32Number)(m_list->size()) : 0;
}

/**
 ******************************************************************************
 * Name: CIccTagMultiProcessElement::GetNextElemIterator
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
void CIccTagMultiProcessElement::GetNextElemIterator(CIccMultiProcessElementList::iterator &itr)
{
  itr++;
}

/**
******************************************************************************
* Name: CIccTagMultiProcessElement::IsLateBinding
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
bool CIccTagMultiProcessElement::IsLateBinding() const
{
  if (!m_list)
    return false;

  CIccMultiProcessElementList::const_iterator i;

  for (i = m_list->begin(); i!= m_list->end(); i++) {
    if (i->ptr->IsLateBinding()) {
      return true;
    }
  }

  return false;
}

/**
******************************************************************************
* Name: CIccTagMultiProcessElement::IsLateBindingReflectance
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
bool CIccTagMultiProcessElement::IsLateBindingReflectance() const
{
  if (!m_list)
    return false;

  CIccMultiProcessElementList::const_iterator i;

  for (i = m_list->begin(); i!= m_list->end(); i++) {
    if (i->ptr->IsLateBindingReflectance()) {
      return true;
    }
  }

  return false;
}

// Whether the elements stay within MAX_CALC_APPLY_COST, MAX_CALC_BEGIN_COST and
// MAX_CALC_APPLY_TEMPS. An element in several positions is applied in each, but
// begun once, with one set of temporaries.
static bool icIsCostValid(const CIccMultiProcessElementList &list)
{
  icUInt64Number nApplyCost = 0, nBeginCost = 0, nTemps = 0;
  std::map<CIccMultiProcessElement*, icUInt32Number> costs;

  for (const auto &elem : list) {
    auto it = costs.find(elem.ptr);
    if (it == costs.end()) {
      it = costs.emplace(elem.ptr, icGetMpeApplyCost(elem.ptr)).first;
      nBeginCost += icGetMpeBeginCost(elem.ptr);
      nTemps += icGetMpeApplyTemps(elem.ptr);
    }
    nApplyCost += it->second;
    if (nApplyCost > MAX_CALC_APPLY_COST || nBeginCost > MAX_CALC_BEGIN_COST ||
        nTemps > MAX_CALC_APPLY_TEMPS)
      return false;
  }
  return true;
}

/**
 ******************************************************************************
 * Name: CIccTagMultiProcessElement::Begin
 * 
 * Purpose: 
 *  Initialize for application of processing element
 * 
 * Args: 
 *  nInterp defines interpolation to use for N-Dimensional LUTs
 *  pPCC provides Profile Connection Conditions (only expected to be valid during call to Begin)
 * 
 * Return: 
 *  true if initialization successful, false if not
 ******************************************************************************/
bool CIccTagMultiProcessElement::Begin(icElemInterp nInterp /*=icElemInterpLinear*/,
                                       IIccProfileConnectionConditions *pProfilePCC /*= NULL*/,
                                       IIccProfileConnectionConditions *pAppliedPCC /*= NULL*/,
                                       IIccCmmEnvVarLookup *pCmmEnvVarLookup /*= NULL*/)
{
  if (!m_list || !m_list->size()) {
    // #2699: an empty list needs no apply buffer. The width is reset here too,
    // not only computed below: a tag that was begun with elements and has since
    // been emptied or re-read would otherwise keep the old width.
    m_nBufChannels = 0;

    if (m_nInputChannels != m_nOutputChannels)
      return false;
    else
      return true;
  }

  if (!icIsCostValid(*m_list))
    return false;

  m_pProfilePCC = pProfilePCC;
  m_pAppliedPCC = pAppliedPCC;
  m_pCmmEnvVarLookup = pCmmEnvVarLookup;

  CIccMultiProcessElementList::iterator i;

  m_nBufChannels=0;

  //Now we initialize each processing element checking channel matching as we go
  CIccMultiProcessElement *last=NULL;
  std::set<CIccMultiProcessElement*> begun;
  i = m_list->begin();
  if (i->ptr->NumInputChannels() != m_nInputChannels)
    return false;

  for (; i!= m_list->end(); i++) {
    if (last) {
      if (i->ptr->NumInputChannels() != last->NumOutputChannels())
        return false;
    }
    last = i->ptr;

    if (last) {
      if (m_nBufChannels < last->NumOutputChannels())
        m_nBufChannels = last->NumOutputChannels();

      // Several positions can share one element.
      if (begun.insert(last).second && !last->Begin(nInterp, this))
        return false;
    }
  }

  //The output channels must match
  if (last && last->NumOutputChannels() != m_nOutputChannels)
    return false;

  m_pAppliedPCC = NULL;
  m_pProfilePCC = NULL;

  return true;
}




/**
******************************************************************************
* Name: CIccTagMultiProcessElement::ElementIndex
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
icInt32Number CIccTagMultiProcessElement::ElementIndex(CIccMultiProcessElement *pElem)
{
  CIccMultiProcessElementList::iterator i;
  icInt32Number n;

  for (n=0, i=m_list->begin(); i!= m_list->end(); i++, n++) {
    if (i->ptr == pElem)
      break;
  }
  if (i==m_list->end())
    n=-1;

  return n;
}

CIccMultiProcessElementList::iterator CIccTagMultiProcessElement::GetFirstElem()
{
  return m_list->begin();
}

CIccMultiProcessElementList::iterator CIccTagMultiProcessElement::GetLastElem()
{
  return m_list->end();
}


/**
******************************************************************************
* Name: CIccTagMultiProcessElement::GetNewApply
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
CIccApplyTagMpe *CIccTagMultiProcessElement::GetNewApply()
{
  CIccApplyTagMpe *pApply = new (std::nothrow) CIccApplyTagMpe(this);

  if (!pApply)
    return NULL;

  CIccDblPixelBuffer *pApplyBuf = pApply->GetBuf();
  pApplyBuf->UpdateChannels(m_nBufChannels);
  if (!pApplyBuf->Begin()) {
    delete pApply;
    return NULL;
  }

  if (!m_list || !m_list->size())
    return pApply;

  CIccMultiProcessElementList::iterator i, last;
  last = GetLastElem();
  for (i=GetFirstElem(); i!=last;) {
    // A missing element would leave Apply() running the elements either side
    // of it back to back, each feeding the next a buffer sized for the
    // element that is not there (#2870).
    if (!pApply->AppendElem(i->ptr)) {
      delete pApply;
      return NULL;
    }

    GetNextElemIterator(i);
  }

  return pApply;
}

//#define DEBUG_MPE_APPLY

#ifdef DEBUG_MPE_APPLY
static void DumpMpeApplyPixe(int nCount, const icFloatNumber* pPixel, icUInt16Number nSamples)
{
  printf("Mpe%d:", nCount);
  for (icUInt16Number i = 0; i < nSamples; i++) {
    if (i)
      printf(",");
    printf(" %.3f", pPixel[i]);
  }
  printf("\n");
}
#endif

/**
 ******************************************************************************
 * Name: CIccTagMultiProcessElement::Apply
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
void CIccTagMultiProcessElement::Apply(CIccApplyTagMpe *pApply, icFloatNumber *pDestPixel, const icFloatNumber *pSrcPixel) const
{
  if (!pApply || !pApply->GetList() || !pApply->GetList()->size()) {
    memcpy(pDestPixel, pSrcPixel, m_nInputChannels*sizeof(icFloatNumber));
    return;
  }

#ifdef DEBUG_MPE_APPLY
  int nCount = 0;
  printf("Start of MPE APPLY\n");
  DumpMpeApplyPixe(nCount++, pSrcPixel, m_nInputChannels);
#endif

  CIccDblPixelBuffer *pApplyBuf = pApply->GetBuf();
  CIccApplyMpeIter i = pApply->begin();
  CIccApplyMpeIter next;

  next = i;
  next++;

  if (next==pApply->end()) {
    //Elements rely on pDestPixel != pSrcPixel
    if (pSrcPixel==pDestPixel) {
      i->ptr->Apply(pApplyBuf->GetDstBuf(), pSrcPixel);
      memcpy(pDestPixel, pApplyBuf->GetDstBuf(), m_nOutputChannels*sizeof(icFloatNumber));
    }
    else {
      i->ptr->Apply(pDestPixel, pSrcPixel);
    }
#ifdef DEBUG_MPE_APPLY
    DumpMpeApplyPixe(nCount++, pSrcPixel, m_nInputChannels);
#endif
  }
  else {
    i->ptr->Apply(pApplyBuf->GetDstBuf(), pSrcPixel);

#ifdef DEBUG_MPE_APPLY
    DumpMpeApplyPixe(nCount++, pApplyBuf->GetDstBuf(), m_nInputChannels);
#endif

    i++;
    next++;
    pApplyBuf->Switch();

    while (next != pApply->end()) {
      // Cached at apply-object construction; this used to be GetElem() plus a
      // virtual IsAcs() for every middle element of every pixel, paid whether or
      // not the chain contains any ACS element at all.
      //
      // The apply list itself is deliberately left intact rather than having ACS
      // elements filtered out of it: Apply() only skips them in the middle of the
      // chain, so a first or last ACS element is applied, and omitting them would
      // change which element occupies those positions. No profile in the corpus
      // has an ACS element and no test exercises CIccMpeAcs, so that change could
      // not have been verified.
      if (!i->ptr->IsAcsElem()) {
        i->ptr->Apply(pApplyBuf->GetDstBuf(), pApplyBuf->GetSrcBuf());

#ifdef DEBUG_MPE_APPLY
        DumpMpeApplyPixe(nCount++, pApplyBuf->GetDstBuf(), m_nInputChannels);
#endif

        pApplyBuf->Switch();
      }

      i++;
      next++;
    }

    i->ptr->Apply(pDestPixel, pApplyBuf->GetSrcBuf());

#ifdef DEBUG_MPE_APPLY
    DumpMpeApplyPixe(nCount++, pDestPixel, m_nInputChannels);
#endif

  }

#ifdef DEBUG_MPE_APPLY
  printf("End MPE Apply\n\n");
#endif

}


/**
 ******************************************************************************
 * Name: CIccTagMultiProcessElement::Validate
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
icValidateStatus CIccTagMultiProcessElement::Validate(std::string sigPath, std::string &sReport,
                                           const CIccProfile* pProfile /*=NULL*/) const
{ 
  icValidateStatus rv = icValidateOK;

  CIccInfo Info;
  std::string sSigPathName = Info.GetSigPathName(sigPath);
  bool bMatchChannels = true;

  // An element list that is absent or empty carries no transform of its own.  The
  // rest of this class already assigns that state a single, well defined meaning,
  // and the two branches below report it at the level that meaning warrants.
  if (!m_list || !m_list->size()) {
    if (m_nInputChannels != m_nOutputChannels) {
      // Nothing can bridge the channel-count change: Begin() refuses this shape
      // outright (returns false above the element walk) and Apply()'s empty-list
      // path copies m_nInputChannels samples into a buffer sized for a different
      // output width.  The tag is unusable, so this stays a critical error.
      sReport += icMsgValidateCriticalError;
      sReport += sSigPathName;
      sReport += " No processing elements and input and output channels do not match!\n";
      rv = icMaxStatus(rv, icValidateCriticalError);
    }
    else {
      // Equal channel counts: this is the identity transform, and it is a defined
      // state rather than an unfinished one.  Read() accepts a zero element count,
      // Write() emits one, Begin() returns true without building an apply list, and
      // Apply() memcpy()s source to destination.  Reporting a concern about a shape
      // the library implements deliberately gave no reader an action to take, while
      // pushing 79 of the reference profiles under Testing/ into the warning cohort
      // (148 messages) and burying findings that do need attention.  Report it as
      // information and leave rv alone; the text is retained so existing log scans
      // still surface the tag.
      sReport += icMsgValidateInformation;
      sReport += sSigPathName;
      sReport += " No processing elements - equal channel counts, applied as an identity transform.\n";
    }
  }
  else if (!icIsCostValid(*m_list)) {
    sReport += icMsgValidateCriticalError;
    sReport += sSigPathName;
    sReport += " - The processing elements need too much work or memory and cannot be applied.\n";
    rv = icMaxStatus(rv, icValidateCriticalError);
  }

  if (!pProfile) {
    sReport += icMsgValidateWarning;
    sReport += sSigPathName;
    sReport += " - Tag validation incomplete: Pointer to profile unavailable.\n";
    rv = icMaxStatus(rv, icValidateWarning);
    return rv;
  }
  icUInt32Number nInput, nOutput;

  //Check # of channels 
  switch(icGetFirstSigPathSig(sigPath)) {
    case icSigAToB0Tag:
    case icSigAToB1Tag:
    case icSigAToB2Tag:
    case icSigAToB3Tag:
      {
        // icGetDataSpaceSamples(): a v5 abstract profile with a zero data colour
        // space takes its A side from the spectral PCS (7.2.8, #2725).
        nInput = icGetDataSpaceSamples(&pProfile->m_Header);
        if (m_nInputChannels != nInput) {
          sReport += icMsgValidateCriticalError;
          sReport += sSigPathName;
          sReport += " - Incorrect number of input channels.\n";
          rv = icMaxStatus(rv, icValidateCriticalError);
        }

        nOutput = icGetSpaceSamples(pProfile->m_Header.pcs);
        if (m_nOutputChannels != nOutput) {
          sReport += icMsgValidateCriticalError;
          sReport += sSigPathName;
          sReport += " - Incorrect number of output channels.\n";
          rv = icMaxStatus(rv, icValidateCriticalError);
        }

        break;
      }
    case icSigBToA0Tag:
    case icSigBToA1Tag:
    case icSigBToA2Tag:
    case icSigBToA3Tag:
      {
        nInput = icGetSpaceSamples(pProfile->m_Header.pcs);
        if (m_nInputChannels!=nInput) {
          sReport += icMsgValidateCriticalError;
          sReport += sSigPathName;
          sReport += " - Incorrect number of input channels.\n";
          rv = icMaxStatus(rv, icValidateCriticalError);
        }

        nOutput = icGetSpaceSamples(pProfile->m_Header.colorSpace);
        if (m_nOutputChannels!=nOutput) {
          sReport += icMsgValidateCriticalError;
          sReport += sSigPathName;
          sReport += " - Incorrect number of output channels.\n";
          rv = icMaxStatus(rv, icValidateCriticalError);
        }

        break;
      }
    case icSigDToB0Tag:
    case icSigDToB1Tag:
    case icSigDToB2Tag:
    case icSigDToB3Tag:
      {
        // icGetDataSpaceSamples(): a v5 abstract profile with a zero data colour
        // space takes its A side from the spectral PCS (7.2.8, #2725).
        nInput = icGetDataSpaceSamples(&pProfile->m_Header);
        if (m_nInputChannels != nInput) {
          sReport += icMsgValidateCriticalError;
          sReport += sSigPathName;
          sReport += " - Incorrect number of input channels.\n";
          rv = icMaxStatus(rv, icValidateCriticalError);
        }

        nOutput = icGetSpectralSpaceSamples(&pProfile->m_Header);
        if (m_nOutputChannels != nOutput) {
          sReport += icMsgValidateCriticalError;
          sReport += sSigPathName;
          sReport += " - Incorrect number of output channels.\n";
          rv = icMaxStatus(rv, icValidateCriticalError);
        }

        break;
      }
    case icSigBToD0Tag:
    case icSigBToD1Tag:
    case icSigBToD2Tag:
    case icSigBToD3Tag:
      {
        nInput = icGetSpectralSpaceSamples(&pProfile->m_Header);
        if (m_nInputChannels!=nInput) {
          sReport += icMsgValidateCriticalError;
          sReport += sSigPathName;
          sReport += " - Incorrect number of input channels.\n";
          rv = icMaxStatus(rv, icValidateCriticalError);
        }

        nOutput = icGetSpaceSamples(pProfile->m_Header.colorSpace);
        if (m_nOutputChannels!=nOutput) {
          sReport += icMsgValidateCriticalError;
          sReport += sSigPathName;
          sReport += " - Incorrect number of output channels.\n";
          rv = icMaxStatus(rv, icValidateCriticalError);
        }

        break;
      }
    case icSigHToS0Tag:
    case icSigHToS1Tag:
    case icSigHToS2Tag:
    case icSigHToS3Tag:
      {
        nInput = icGetSpaceSamples(pProfile->m_Header.pcs);
        if (m_nInputChannels != nInput) {
          sReport += icMsgValidateCriticalError;
          sReport += sSigPathName;
          sReport += " - Incorrect number of input channels.\n";
          rv = icMaxStatus(rv, icValidateCriticalError);
        }

        nOutput = icGetSpaceSamples(pProfile->m_Header.pcs);
        if (m_nOutputChannels != nOutput) {
          sReport += icMsgValidateCriticalError;
          sReport += sSigPathName;
          sReport += " - Incorrect number of output channels.\n";
          rv = icMaxStatus(rv, icValidateCriticalError);
        }

        break;
      }
    case icSigCustomToStandardPccTag:
    case icSigStandardToCustomPccTag:
      {
        if (m_nInputChannels != 3) {
          sReport += icMsgValidateCriticalError;
          sReport += sSigPathName;
          sReport += " - Incorrect number of input channels.\n";
          rv = icMaxStatus(rv, icValidateCriticalError);
        }

        if (m_nOutputChannels != 3) {
          sReport += icMsgValidateCriticalError;
          sReport += sSigPathName;
          sReport += " - Incorrect number of output channels.\n";
          rv = icMaxStatus(rv, icValidateCriticalError);
        }

        break;
      }
    case icSigBRDFAToB0Tag:
    case icSigBRDFAToB1Tag:
    case icSigBRDFAToB2Tag:
    case icSigBRDFAToB3Tag:
      {
        switch(icGetFirstSigPathSig(sigPath)) {
          case icSigBrdfTransformMbr:
            //TODO: Initialize input and output
            //nInput = nOutput = 0;
            break;

          case icSigBrdfLightTransformMbr:
            //TODO: Initialize input and output
            //nInput = nOutput = 0;
            break;

          case icSigBrdfOutputTransformMbr:
            //TODO: Initialize input and output
            //nInput = nOutput = 0;
            break;

          default:
            break;
        }
        break;
      }
    case icSigBRDFDToB0Tag:
    case icSigBRDFDToB1Tag:
    case icSigBRDFDToB2Tag:
    case icSigBRDFDToB3Tag:
      {
        switch(icGetFirstSigPathSig(sigPath)) {
          case icSigBrdfTransformMbr:
            //TODO: Initialize input and output
            //nInput = nOutput = 0;
            break;

          case icSigBrdfLightTransformMbr:
            //TODO: Initialize input and output
            //nInput = nOutput = 0;
            break;

          case icSigBrdfOutputTransformMbr:
            //TODO: Initialize input and output
            //nInput = nOutput = 0;
            break;

          default:
            break;
        }
        break;
      }

    case icSigMToA0Tag:
      {
        nInput = icGetMultiplexColorSpaceSamples(pProfile->m_Header.mcs);
        if (m_nInputChannels != nInput) {
          sReport += icMsgValidateCriticalError;
          sReport += sSigPathName;
          sReport += " - Incorrect number of input channels.\n";
          rv = icMaxStatus(rv, icValidateCriticalError);
        }

        // The A-side of an MToA0 transform is the profile's device space.  For a
        // MultiplexLink that space is named by the PCS field, because ICC.2 7.2.8
        // requires the data colour space field to be zero and 7.2.9 puts the
        // output space in the PCS (#2563).  Reading the data colour space here
        // gave a conforming MLNK profile an expected output count of zero, so
        // every such profile was reported as having the wrong channel count.
        // Every other class that can carry an MToA0 names its device space in the
        // data colour space field, so that stays the source for them.
        nOutput = (pProfile->m_Header.deviceClass==icSigMultiplexLinkClass)
                    ? icGetSpaceSamples(pProfile->m_Header.pcs)
                    : icGetSpaceSamples(pProfile->m_Header.colorSpace);
        if (m_nOutputChannels != nOutput) {
          sReport += icMsgValidateCriticalError;
          sReport += sSigPathName;
          sReport += " - Incorrect number of output channels.\n";
          rv = icMaxStatus(rv, icValidateCriticalError);
        }

        break;
      }

    case icSigAToM0Tag:
      {
        nInput = icGetSpaceSamples(pProfile->m_Header.colorSpace);
        if (m_nInputChannels != nInput) {
          sReport += icMsgValidateCriticalError;
          sReport += sSigPathName;
          sReport += " - Incorrect number of input channels.\n";
          rv = icMaxStatus(rv, icValidateCriticalError);
        }

        nOutput = icGetMultiplexColorSpaceSamples(pProfile->m_Header.mcs);
        if (m_nOutputChannels != nOutput) {
          sReport += icMsgValidateCriticalError;
          sReport += sSigPathName;
          sReport += " - Incorrect number of output channels.\n";
          rv = icMaxStatus(rv, icValidateCriticalError);
        }

        break;
      }

    case icSigMToB0Tag:
    case icSigMToB1Tag:
    case icSigMToB2Tag:
    case icSigMToB3Tag:
    {
        nInput = icGetMultiplexColorSpaceSamples(pProfile->m_Header.mcs);
        if (m_nInputChannels != nInput) {
          sReport += icMsgValidateCriticalError;
          sReport += sSigPathName;
          sReport += " - Incorrect number of input channels.\n";
          rv = icMaxStatus(rv, icValidateCriticalError);
        }

        nOutput = icGetSpaceSamples(pProfile->m_Header.pcs);
        if (m_nOutputChannels != nOutput) {
          sReport += icMsgValidateCriticalError;
          sReport += sSigPathName;
          sReport += " - Incorrect number of output channels.\n";
          rv = icMaxStatus(rv, icValidateCriticalError);
        }

        break;
      }

    case icSigMToS0Tag:
    case icSigMToS1Tag:
    case icSigMToS2Tag:
    case icSigMToS3Tag:
    {
        nInput = icGetMultiplexColorSpaceSamples(pProfile->m_Header.mcs);
        if (m_nInputChannels != nInput) {
          sReport += icMsgValidateCriticalError;
          sReport += sSigPathName;
          sReport += " - Incorrect number of input channels.\n";
          rv = icMaxStatus(rv, icValidateCriticalError);
        }

        nOutput = icGetSpectralSpaceSamples(&pProfile->m_Header);
        if (m_nOutputChannels != nOutput) {
          sReport += icMsgValidateCriticalError;
          sReport += sSigPathName;
          sReport += " - Incorrect number of output channels.\n";
          rv = icMaxStatus(rv, icValidateCriticalError);
        }

        break;
      }

    default:
      sReport += icMsgValidateWarning;
      sReport += sSigPathName;
      sReport += " - Unknown tag - Cannot validate input and output channels!\n";
      rv = icMaxStatus(rv, icValidateWarning);
      bMatchChannels = false;
      break;
  }

  if (!m_list || !m_list->size()) {
    return rv;
  }

  CIccMultiProcessElementList::iterator i = m_list->begin();
  CIccMultiProcessElement *last=NULL;
  std::set<const CIccMultiProcessElement*> checked;  // a shared element needs one check

  if (bMatchChannels && i->ptr->NumInputChannels() != m_nInputChannels) {
    sReport += icMsgValidateCriticalError;
    sReport += sSigPathName;
    sReport += "Mis-matching number of input channels in first process element!\n";
    return icValidateCriticalError;
  }

  for (; i!= m_list->end(); i++) {
    if (last) {
      if (i->ptr->NumInputChannels() != last->NumOutputChannels()) {
        sReport += icMsgValidateCriticalError;
        sReport += sSigPathName;

        sReport += "(";
        sReport += last->GetClassName();
        sReport += "->";
        sReport += i->ptr->GetClassName();

        sReport += " Mis-matching number of channels in last process element!\n";
        return icValidateCriticalError;
      }
    }
    last = i->ptr;

    if (last && checked.insert(last).second) {
        rv = icMaxStatus(rv, last->Validate(sigPath+icGetSigPath(GetType()), sReport, this, pProfile));

        // The interpolation hint in byte 7 of a CLUT element is ICC.2's; ICC.1
        // Table 63 reserves all of bytes 4-7.
        if (pProfile && pProfile->m_Header.version < icVersionNumberV5 &&
            last->GetType() == icSigCLutElemType && (last->m_nReserved & 0xFF)) {
          sReport += icMsgValidateNonCompliant;
          sReport += Info.GetSigPathName(sigPath+icGetSigPath(GetType())+icGetSigPath(last->GetType()));
          sReport += " - Reserved Value must be zero; the interpolation hint is defined by ICC.2 only.\n";
          rv = icMaxStatus(rv, icValidateNonCompliant);
        }
    }
  }

  if (bMatchChannels && last && last->NumOutputChannels() != m_nOutputChannels) {
    sReport += icMsgValidateCriticalError;
    sReport += sSigPathName;
    sReport += " Mis-matching number of output channels!\n";
    return icValidateCriticalError;
  }

  return rv;
}

#ifdef USEICCDEVNAMESPACE
} //namespace iccDEV
#endif
