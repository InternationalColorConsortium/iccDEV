/** @file
    File:       IccProfSeqId.cpp

    Contains:   Implementation of prototype profileSequenceIdentifier Tag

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
// -Initial implementation by Max Derhak Oct-21-2006
//
//////////////////////////////////////////////////////////////////////

#ifdef WIN32
#pragma warning( disable: 4786) //disable warning in <list.h>
#endif

#include <cstdio>
#include <cmath>
#include <cstring>
#include <cstdlib>
#include <new>
#include <limits>
#include <memory>
#include "IccTagProfSeqId.h"
#include "IccUtil.h"
#include "IccIO.h"
#include "IccProfile.h"

/**
****************************************************************************
* Name: sampleICC::CIccProfileIdDesc::CIccProfileIdDesc
* 
* Purpose: 
* 
* Args:
*
* Return:
*  
*****************************************************************************
*/
CIccProfileIdDesc::CIccProfileIdDesc()
{
  memset(&m_profileID, 0, sizeof(m_profileID));
}


/**
****************************************************************************
* Name: sampleICC::CIccProfileIdDesc::CIccProfileIdDesc
* 
* Purpose: 
* 
* Args:
*  CIccProfile &profile
*
* Return:
*  
*****************************************************************************
*/
CIccProfileIdDesc::CIccProfileIdDesc(CIccProfile &profile)
{
  m_profileID = profile.m_Header.profileID;
  CIccTag *pTag = profile.FindTag(icSigProfileDescriptionTag);

  if (pTag) {
    switch (pTag->GetType()) {
      case icSigMultiLocalizedUnicodeType:
      {
        m_desc = *((CIccTagMultiLocalizedUnicode*)pTag);
      }
      break;

      case icSigTextDescriptionType:
      {
        CIccTagTextDescription *pText = (CIccTagTextDescription*)pTag;

        m_desc.SetText(pText->GetText());
      }
      break;

      case icSigTextType:
      {
        CIccTagText *pText = (CIccTagText*)pTag;

        m_desc.SetText(pText->GetText());
      }
      break;

      default:
        break;
    }
  }
}


/**
****************************************************************************
* Name: sampleICC::CIccProfileIdDesc::CIccProfileIdDesc
* 
* Purpose: 
* 
* Args:
*  icProfileID id
*  CIccMultiLocalizedUnicode desc
*
* Return:
*  
*****************************************************************************
*/
CIccProfileIdDesc::CIccProfileIdDesc(icProfileID id, CIccTagMultiLocalizedUnicode desc)
{
  m_profileID = id;
  m_desc = desc;
}


/**
****************************************************************************
* Name: sampleICC::CIccProfileIdDesc::CIccProfileIdDesc
* 
* Purpose: 
* 
* Args:
*  const CIccProfileIdDesc &pid
*
* Return:
*  
*****************************************************************************
*/
CIccProfileIdDesc::CIccProfileIdDesc(const CIccProfileIdDesc &pid)
{
  m_profileID = pid.m_profileID;
  m_desc = pid.m_desc;
}


/**
****************************************************************************
* Name: sampleICC::CIccProfileIdDesc::operator=
* 
* Purpose: 
* 
* Args:
*  const CIccProfileIdDesc &pid
*
* Return:
*  CIccProfileIdDesc & 
*****************************************************************************
*/
CIccProfileIdDesc &CIccProfileIdDesc::operator=(const CIccProfileIdDesc &pid)
{
  if (&pid == this)
    return *this;

  m_profileID = pid.m_profileID;
  m_desc = pid.m_desc;

  return *this;
}


/**
****************************************************************************
* Name: sampleICC::CIccProfileIdDesc::Describe
* 
* Purpose: 
* 
* Args:
*  std::string &sDescription
*
* Return:
*  void 
*****************************************************************************
*/
void CIccProfileIdDesc::Describe(std::string &sDescription, int nVerboseness)
{
  std::string Dump;

  sDescription += "ProfileID:\n";

  size_t i;
  const size_t bufSize = 20;
  char buf[bufSize];
  for (i=0; i<sizeof(icProfileID); i++) {
    if (i && i%4==0)
      sDescription += " ";
    snprintf(buf, bufSize, "%02x", m_profileID.ID8[i]);
    sDescription += buf;
  }
  sDescription += "\n";

  sDescription += "Description:\n";
  m_desc.Describe(sDescription, nVerboseness);

  sDescription += "\n";
}


/**
****************************************************************************
* Name: sampleICC::CIccProfileIdDesc::Read
* 
* Purpose: 
* 
* Args:
*  icUInt32Number size
*  CIccIO *pIO
*
* Return:
*  bool 
*****************************************************************************
*/
bool CIccProfileIdDesc::Read(icUInt32Number size, CIccIO *pIO)
{
  if (sizeof (icProfileID) > size)
    return false;

  if (pIO->Read8(&m_profileID, sizeof(icProfileID))!=sizeof(icProfileID))
    return false;

  if (!m_desc.Read(size - sizeof(icProfileID), pIO))
    return false;

  return true;
}


/**
****************************************************************************
* Name: sampleICC::CIccProfileIdDesc::Write
* 
* Purpose: 
* 
* Args:
*  CIccIO *pIO
*
* Return:
*  bool 
*****************************************************************************
*/
bool CIccProfileIdDesc::Write(CIccIO *pIO)
{
  return pIO &&
         pIO->Write8(&m_profileID, sizeof(icProfileID)) == sizeof(icProfileID) &&
         m_desc.Write(pIO);
}


/**
****************************************************************************
* Name: CIccProfileIdDesc::Validate
* 
* Purpose: 
* 
* Args:
*  std::string &sReport
*
* Return:
*  icValidateStatus 
*****************************************************************************
*/
icValidateStatus CIccProfileIdDesc::Validate(std::string sigPath, std::string &sReport, const CIccProfile* pProfile) const
{
  return m_desc.Validate(sigPath, sReport, pProfile);
}



/**
 ******************************************************************************
 * Name: CIccTagProfileSequenceId::CIccTagProfileSequenceId
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccTagProfileSequenceId::CIccTagProfileSequenceId()
{
  m_list = new CIccProfileIdDescList();
}

/**
 ******************************************************************************
 * Name: CIccTagProfileSequenceId::CIccTagProfileSequenceId
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccTagProfileSequenceId::CIccTagProfileSequenceId(const CIccTagProfileSequenceId &psi)
{
  m_list = new CIccProfileIdDescList();

  *m_list = *psi.m_list;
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
CIccTagProfileSequenceId &CIccTagProfileSequenceId::operator=(const CIccTagProfileSequenceId &psi)
{
  if (&psi == this)
    return *this;

  *m_list = *psi.m_list;

  return *this;
}

/**
 ******************************************************************************
 * Name: CIccTagProfileSequenceId::~CIccTagProfileSequenceId
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccTagProfileSequenceId::~CIccTagProfileSequenceId()
{
  delete m_list;
}


/**
 ******************************************************************************
 * Name: CIccTagProfileSequenceId::ParseMem
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccTagProfileSequenceId* CIccTagProfileSequenceId::ParseMem(icUInt8Number *pMem, icUInt32Number size)
{
  CIccMemIO IO;

  if (!IO.Attach(pMem, size))
    return NULL;

  CIccTagProfileSequenceId *pProSeqId = new (std::nothrow) CIccTagProfileSequenceId;
  if (!pProSeqId)
    return NULL;

  if (!pProSeqId->Read(size, &IO)) {
    delete pProSeqId;
    return NULL;
  }

  return pProSeqId;
}


/**
 ******************************************************************************
 * Name: CIccTagProfileSequenceId::Describe
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
void CIccTagProfileSequenceId::Describe(std::string &sDescription, int nVerboseness)
{
  const size_t bufSize = 128;
  icChar buf[bufSize];

  snprintf(buf, bufSize, "BEGIN ProfileSequenceIdentification_TAG\n");
  sDescription += buf;
  sDescription += "\n";

  int i;
  CIccProfileIdDescList::iterator j;
  for (i=0, j=m_list->begin(); j!=m_list->end(); i++, j++) {
    snprintf(buf, bufSize, "ProfileDescription_%d:\n", i+1);
    sDescription += buf;
    j->Describe(sDescription, nVerboseness);
  }

  snprintf(buf, bufSize, "END ProfileSequenceIdentification_TAG\n");
  sDescription += buf;
  sDescription += "\n";
}


/**
 ******************************************************************************
 * Name: CIccTagProfileSequenceId::Read
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
bool CIccTagProfileSequenceId::Read(icUInt32Number size, CIccIO *pIO)
{
  icUInt32Number headerSize = sizeof(icTagTypeSignature) + 
    sizeof(icUInt32Number) + 
    sizeof(icUInt32Number);

  if (headerSize > size)
    return false;

  if (!pIO) {
    return false;
  }

  m_list->clear();

  icUInt32Number sig;
  size_t tagStart = pIO->Tell();

  if (!pIO->Read32(&sig))
    return false;

  if (!pIO->Read32(&m_nReserved))
    return false;

  icUInt32Number count, i;

  if (!pIO->Read32(&count))
    return false;

  if (headerSize + (icUInt64Number)count*sizeof(icUInt32Number)*2 > size)
    return false;

  if (!count) {
    return true;
  }

  icPositionNumber *pos = new (std::nothrow) icPositionNumber[count];
  if (!pos)
    return false;

  //Read TagDir
  for (i=0; i<count; i++) {
    if (!pIO->Read32(&pos[i].offset) ||
        !pIO->Read32(&pos[i].size)) {
      delete [] pos;
      return false;
    }
  }

  CIccProfileIdDesc pid;
  icUInt64Number nBytes = 0;

  for (i=0; i<count; i++) {
    if (pos[i].size > size || pos[i].offset > size - pos[i].size) {
      delete [] pos;
      return false;
    }

    // Positions may share an identifier, but each entry keeps a copy. Count what goes
    // beyond the size of the tag toward the limit of the profile.
    nBytes += pos[i].size;
    if (nBytes > size && !CIccTagReadBudget::Charge(pos[i].size)) {
      delete [] pos;
      return false;
    }
    pIO->Seek(tagStart + pos[i].offset, icSeekSet);

    if (!pid.Read(pos[i].size, pIO)) {
      delete [] pos;
      return false;
    }

    m_list->push_back(pid);
  }
  CIccTagReadBudget::AddRecords(count);

  delete [] pos;

  return true;
}

/**
 ******************************************************************************
 * Name: CIccTagProfileSequenceId::Write
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
bool CIccTagProfileSequenceId::Write(CIccIO *pIO)
{
  icTagTypeSignature sig = GetType();

  if (!pIO)
    return false;

  if (m_list->size() > (std::numeric_limits<icUInt32Number>::max)())
    return false;
  icUInt32Number count = (icUInt32Number)m_list->size();

  int64_t tagStart = pIO->Tell();
  if (tagStart < 0)
    return false;

  if (!pIO->Write32(&sig))
    return false;

  if (!pIO->Write32(&m_nReserved))
    return false;

  if (!pIO->Write32(&count))
    return false;

  std::unique_ptr<icPositionNumber[]> pos(
    count ? new (std::nothrow) icPositionNumber[count] : NULL);
  if (count && !pos)
    return false;

  int64_t dirpos = pIO->Tell();
  if (dirpos < 0)
    return false;

  //Write Unintialized TagDir
  for (icUInt32Number i=0; i<count; i++) {
    pos[i].offset = 0;
    pos[i].size = 0;
    if (!pIO->Write32(&pos[i].offset) || !pIO->Write32(&pos[i].size))
      return false;
  }

  CIccProfileIdDescList::iterator j;

  //Write Tags
  icUInt32Number i;
  for (i=0, j=m_list->begin(); j!= m_list->end(); i++, j++) {
    int64_t start = pIO->Tell();
    if (start < tagStart ||
        (uint64_t)(start - tagStart) > (std::numeric_limits<icUInt32Number>::max)())
      return false;

    if (!j->Write(pIO))
      return false;
    int64_t end = pIO->Tell();
    if (end < start ||
        (uint64_t)(end - start) > (std::numeric_limits<icUInt32Number>::max)())
      return false;
    pos[i].offset = (icUInt32Number)(start - tagStart);
    pos[i].size = (icUInt32Number)(end - start);

    if (!pIO->Align32())
      return false;
  }

  int64_t endpos = pIO->Tell();
  if (endpos < 0)
    return false;

  if (pIO->Seek(dirpos, icSeekSet) < 0)
    return false;

  //Write TagDir with offsets and sizes
  for (i=0; i<count; i++) {
    if (!pIO->Write32(&pos[i].offset) || !pIO->Write32(&pos[i].size))
      return false;
  }

  if (pIO->Seek(endpos, icSeekSet) < 0)
    return false;

  return true;
}


/**
 ******************************************************************************
 * Name: CIccTagProfileSequenceId::Validate
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
icValidateStatus CIccTagProfileSequenceId::Validate(std::string sigPath, std::string &sReport,
                                           const CIccProfile* pProfile /*=NULL*/) const
{ 
  icValidateStatus rv = CIccTag::Validate(sigPath, sReport, pProfile);

  CIccInfo Info;
  std::string sSigName = Info.GetSigPathName(sigPath);

  CIccProfileIdDescList::iterator i;
  
  for (i=m_list->begin(); i!=m_list->end(); i++) {
    rv = icMaxStatus(rv, i->Validate(sigPath+icGetSigPath(GetType()), sReport, pProfile));
  }

  return rv;
}


/**
****************************************************************************
* Name: sampleICC::CIccTagProfileSequenceId::AddProfileDescription
* 
* Purpose: 
* 
* Args:
*  CIccProfileIdDesc &profileDesc
*
* Return:
*  bool 
*****************************************************************************
*/
bool CIccTagProfileSequenceId::AddProfileDescription(const CIccProfileIdDesc &profileDesc)
{
  m_list->push_back(profileDesc);

  return true;
}


/**
****************************************************************************
* Name: sampleICC::CIccTagProfileSequenceId::GetFirst
* 
* Purpose: 
* 
* Args:
*
* Return:
*  CIccProfileIdDesc * 
*****************************************************************************
*/
CIccProfileIdDesc *CIccTagProfileSequenceId::GetFirst()
{
  if (m_list->size())
    return &(*(m_list->begin()));

  return NULL;
}


/**
****************************************************************************
* Name: sampleICC::CIccTagProfileSequenceId::GetLast
* 
* Purpose: 
* 
* Args:
*
* Return:
*  CIccProfileIdDesc * 
*****************************************************************************
*/
CIccProfileIdDesc *CIccTagProfileSequenceId::GetLast()
{
  if (m_list->size())
    return &(*(m_list->rbegin()));

  return NULL;
}

