/** @file
    File:       IccTagDictTag.cpp

    Contains:   Implementation of prototype dictType Tag

    Version:    V1

    Copyright:  � see ICC Software License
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
// -Initial implementation by Max Derhak Jun-26-2009
//
//////////////////////////////////////////////////////////////////////

#ifdef WIN32
#pragma warning( disable: 4786) //disable warning in <list.h>
#endif

#include <cstdio>
#include <cmath>
#include <cstring>
#include <cstdlib>
//#include <codecvt>
#include <locale>
#include <new>
#include "IccTagDict.h"
#include "IccUtil.h"
#include "IccIO.h"
#include "IccConvertUTF.h"
#include "IccProfile.h"


//MSVC 6.0 doesn't support std::string correctly so we disable support in this case
#ifndef ICC_UNSUPPORTED_TAG_DICT


/*=============================================================================
* CLASS CIccDictEntry
*=============================================================================*/

/**
******************************************************************************
* Name: CIccDictEntry::CIccDictEntry
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
CIccDictEntry::CIccDictEntry()
{
  m_sName = new std::wstring();
  m_sValue = new std::wstring();
  m_pNameLocalized = NULL;
  m_pValueLocalized = NULL;
  m_bValueSet = false;
}

/**
******************************************************************************
* Name: CIccDictEntry::CIccDictEntry
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
CIccDictEntry::CIccDictEntry(const CIccDictEntry& IDE)
{
  m_sName = new std::wstring();
  m_sValue = new std::wstring();

  *m_sName = *IDE.m_sName;
  m_bValueSet = IDE.m_bValueSet;
  *m_sValue = *IDE.m_sValue;

  if (IDE.m_pNameLocalized) {
    m_pNameLocalized = (CIccTagMultiLocalizedUnicode*)IDE.m_pNameLocalized->NewCopy();
    m_pNameLocalized->SetParentObject(this);
  }
  else
    m_pNameLocalized = NULL;

  if (IDE.m_pValueLocalized) {
    m_pValueLocalized = (CIccTagMultiLocalizedUnicode*)IDE.m_pValueLocalized->NewCopy();
    m_pValueLocalized->SetParentObject(this);
  }
  else
    m_pValueLocalized = NULL;
}

/**
******************************************************************************
* Name: CIccDictEntry::operator=
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
CIccDictEntry &CIccDictEntry::operator=(const CIccDictEntry &IDE)
{
  if (&IDE == this)
    return *this;

  if (m_pNameLocalized) {
    m_pNameLocalized->SetParentObject(nullptr);
    delete m_pNameLocalized;
  }

  if (m_pValueLocalized) {
    m_pValueLocalized->SetParentObject(nullptr);
    delete m_pValueLocalized;
  }

  *m_sName = *IDE.m_sName;
  m_bValueSet = IDE.m_bValueSet;
  *m_sValue = *IDE.m_sValue;

  if (IDE.m_pNameLocalized) {
    m_pNameLocalized = (CIccTagMultiLocalizedUnicode*)IDE.m_pNameLocalized->NewCopy();
    m_pNameLocalized->SetParentObject(this);
  }
  else
    m_pNameLocalized = NULL;

  if (IDE.m_pValueLocalized) {
    m_pValueLocalized = (CIccTagMultiLocalizedUnicode*)IDE.m_pValueLocalized->NewCopy();
    m_pValueLocalized->SetParentObject(this);
  }
  else
    m_pValueLocalized = NULL;

  return *this;
}

/**
******************************************************************************
* Name: CIccDictEntry::~CIccDictEntry
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
CIccDictEntry::~CIccDictEntry()
{
  delete m_sName;
  delete m_sValue;
  if (m_pNameLocalized) {
    m_pNameLocalized->SetParentObject(nullptr);
    delete m_pNameLocalized;
  }
  if (m_pValueLocalized) {
    m_pValueLocalized->SetParentObject(nullptr);
    delete m_pValueLocalized;
  }
}

/**
******************************************************************************
* Name: wstringToUTF8Converter
*
* Purpose: convert wstring to UTF8 string for display
*
* Args: std::wstring
*
* Return: std::string
******************************************************************************/
static
std::string wstringToUTF8Converter( std::wstring &input )
{

#if 1
  // #2526: the entry text holds UTF-16 code units, one per wchar_t, on every
  // platform.  The UTF-32 arm this function had for a 32-bit wchar_t encoded
  // each half of a surrogate pair on its own, so iccDumpProfile printed six
  // bytes of CESU-8 for a character above U+FFFF.  icWCharToUtf8 handles
  // both widths.  Building the result from c_str() keeps the old behaviour at
  // an embedded NUL: the text is still cut there.
  std::string buf;
  icWCharToUtf8(buf, input.c_str(), input.size());
  return std::string(buf.c_str());
#else
// deprecated implementation that still works for now, but is marked for removal in C++26
// saving this, just in case the new code fails in testing
  using convert_type = std::codecvt_utf8<wchar_t>;
  std::wstring_convert<convert_type, wchar_t> converter;
  return converter.to_bytes( input );
#endif

}


/**
******************************************************************************
* Name: CIccDictEntry::Describe
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
void CIccDictEntry::Describe(std::string &sDescription, int nVerboseness)
{
  std::wstring ws;

  sDescription += "BEGIN DICT_ENTRY\nName=";
  ws.assign(m_sName->begin(), m_sName->end());
  sDescription += wstringToUTF8Converter(ws);
  sDescription += "\nValue=";
  ws.assign(m_sValue->begin(), m_sValue->end());
  sDescription += wstringToUTF8Converter(ws);
  sDescription += "\n";

  if (m_pNameLocalized) {
    sDescription += "BEGIN NAME_LOCALIZATION\n";
    m_pNameLocalized->Describe(sDescription, nVerboseness);
    sDescription += "END NAME_LOCALIZATION\n";
  }
  if (m_pValueLocalized) {
    sDescription += "BEGIN VALUE_LOCALIZATION\n";
    m_pValueLocalized->Describe(sDescription, nVerboseness);
    sDescription += "END VALUE_LOCALIZATION\n";
  }
  sDescription += "END DICT_ENTRY\n";
}


/**
******************************************************************************
* Name: CIccDictEntry::PosRecSize
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
icUInt32Number CIccDictEntry::PosRecSize()
{
  if (m_pValueLocalized)
    return 32;
  if (m_pNameLocalized)
    return 24;
  return 16;
}


bool CIccDictEntry::SetValue(std::wstring sValue)
{
  bool rv = m_bValueSet && !m_sValue->empty();

  *m_sValue = sValue;
  m_bValueSet = true;
  return rv;
}

/**
******************************************************************************
* Name: CIccDictEntry::SetNameLocalized
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
bool CIccDictEntry::SetNameLocalized(CIccTagMultiLocalizedUnicode *pNameLocalized)
{
  bool rv;

  // GetNameLocalized() hands this member out -- the header says so explicitly --
  // so SetNameLocalized(GetNameLocalized()) is reachable.  Releasing first would
  // free the object being installed and then write through it in
  // SetParentObject() below, a heap use-after-free WRITE measured under ASan.
  // Returning whether a value was held keeps the documented result for both the
  // NULL and the non-NULL alias.
  if (m_pNameLocalized == pNameLocalized)
    return m_pNameLocalized != NULL;

  if (m_pNameLocalized) {
    m_pNameLocalized->SetParentObject(nullptr);
    delete m_pNameLocalized;
    rv = true;
  }
  else
    rv = false;

  m_pNameLocalized = pNameLocalized;
  if (pNameLocalized)
    pNameLocalized->SetParentObject(this);

  return rv;
}


/**
******************************************************************************
* Name: CIccDictEntry::SetValueLocalized
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
bool CIccDictEntry::SetValueLocalized(CIccTagMultiLocalizedUnicode *pValueLocalized)
{
  bool rv;

  // Same contract as SetNameLocalized above: GetValueLocalized() hands the
  // member out, so reinstalling it must not release it first.
  if (m_pValueLocalized == pValueLocalized)
    return m_pValueLocalized != NULL;

  if (m_pValueLocalized) {
    m_pValueLocalized->SetParentObject(nullptr);
    delete m_pValueLocalized;
    rv = true;
  }
  else
    rv = false;

  m_pValueLocalized = pValueLocalized;
  if (pValueLocalized)
    pValueLocalized->SetParentObject(this);

  return rv;
}

/*=============================================================================
 * CLASS CIccTagDict
 *============================================================================*/

/**
 ******************************************************************************
 * Name: CIccTagDict::CIccTagDict
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccTagDict::CIccTagDict()
{
    m_tagSize = m_tagStart = 0;
    m_bBadAlignment = false;

  m_Dict = new CIccNameValueDict;
}

/**
 ******************************************************************************
 * Name: CIccTagDict::CIccTagDict
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccTagDict::CIccTagDict(const CIccTagDict &dict)
{
  m_tagSize = m_tagStart = 0;
  m_bBadAlignment = false;
  m_Dict = new CIccNameValueDict;

  CIccNameValueDict::iterator i;
  CIccDictEntryPtr ptr = {};

  for (i=dict.m_Dict->begin(); i!=dict.m_Dict->end(); i++) {
    ptr.ptr = new CIccDictEntry(*i->ptr);

    m_Dict->push_back(ptr);
  }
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
CIccTagDict &CIccTagDict::operator=(const CIccTagDict &dict)
{
  if (&dict == this)
    return *this;

  Cleanup();

  CIccNameValueDict::iterator i;
  CIccDictEntryPtr ptr = {};

  for (i=dict.m_Dict->begin(); i!=dict.m_Dict->end(); i++) {
    ptr.ptr = new CIccDictEntry(*i->ptr);

    m_Dict->push_back(ptr);
  }

  return *this;
}

/**
 ******************************************************************************
 * Name: CIccTagDict::~CIccTagDict
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccTagDict::~CIccTagDict()
{
  Cleanup();
  delete m_Dict;
}


/**
******************************************************************************
* Name: CIccTagDict::MaxPosRecSize;
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
icUInt32Number CIccTagDict::MaxPosRecSize()
{

  icUInt32Number rv = 16;

  CIccNameValueDict::iterator i;
  CIccDictEntry ptr;

  for (i=m_Dict->begin(); i!=m_Dict->end(); i++) {
    if (i->ptr->PosRecSize() > rv)
      rv = i->ptr->PosRecSize();
  }

  return rv;
}


/**
 ******************************************************************************
 * Name: CIccTagDict::Describe
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
void CIccTagDict::Describe(std::string &sDescription, int nVerboseness)
{
  const size_t bufSize = 128;
  icChar buf[bufSize];

  snprintf(buf, bufSize, "BEGIN DICT_TAG\n");
  sDescription += buf;

  CIccNameValueDict::iterator i;
  for (i=m_Dict->begin(); i!=m_Dict->end(); i++) {
    sDescription += "\n";

    i->ptr->Describe(sDescription, nVerboseness);
  }

  snprintf(buf, bufSize, "\nEND DICT_TAG\n");
  sDescription += buf;
}

typedef struct
{
  icPositionNumber posName;
  icPositionNumber posValue;
  icPositionNumber posNameLocalized;
  icPositionNumber posValueLocalized;
} icDictRecordPos;


/**
 ******************************************************************************
 * Name: CIccTagDict::Read
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
bool CIccTagDict::Read(icUInt32Number size, CIccIO *pIO)
{
  icTagTypeSignature sig;

  m_tagSize = size;
  
  icUInt32Number headerSize = sizeof(icTagTypeSignature) + 
    sizeof(icUInt32Number) + 
    sizeof(icUInt32Number) +
    sizeof(icUInt32Number);

  if (headerSize > size)
    return false;

  if (!pIO) {
    return false;
  }

  Cleanup();

  m_tagStart = (icUInt32Number) pIO->Tell();

  if (!pIO->Read32(&sig))
    return false;

  if (!pIO->Read32(&m_nReserved))
    return false;

  icUInt32Number count, reclen, i;

  if (!pIO->Read32(&count))
    return false;

  if (!pIO->Read32(&reclen))
    return false;

  if (reclen!=16 && reclen!=24 && reclen!=32)
    return false;

  // 64-bit widened bounds check. On wasm32 (size_t == u32) the product
  // `count * reclen` can otherwise wrap, bypassing the guard and letting
  // the subsequent calloc under-allocate while the Read loop writes
  // `count` records into it.
  icUInt64Number tableBytes =
      static_cast<icUInt64Number>(count) * reclen;
  if (static_cast<icUInt64Number>(headerSize) + tableBytes > size)
    return false;

  // Defensive upper cap: no legitimate dict tag has 2^20 entries.
  static const icUInt32Number kMaxDictEntries = 0x100000;
  if (count > kMaxDictEntries)
    return false;

  icDictRecordPos *pos = (icDictRecordPos*)calloc(count, sizeof(icDictRecordPos));
  if (!pos)
    return false;

  //Read TagDir
  for (i=0; i<count; i++) {
    if (!pIO->Read32(&pos[i].posName.offset) ||
        !pIO->Read32(&pos[i].posName.size) ||
        !pIO->Read32(&pos[i].posValue.offset) ||
        !pIO->Read32(&pos[i].posValue.size)) {
      free(pos);
      return false;
    }

    if (reclen>=24) {
      if (!pIO->Read32(&pos[i].posNameLocalized.offset) ||
          !pIO->Read32(&pos[i].posNameLocalized.size)) {
        free(pos);
        return false;
      }
      if (reclen>=32) {
        if (!pIO->Read32(&pos[i].posValueLocalized.offset) ||
            !pIO->Read32(&pos[i].posValueLocalized.size)) {
          free(pos);
          return false;
        }
      }
    }

    if ((pos[i].posName.offset & 0x3) ||
        (pos[i].posValue.offset & 0x3) ||
        (pos[i].posNameLocalized.offset & 0x3) ||
        (pos[i].posValueLocalized.offset & 0x3))
      m_bBadAlignment = true;

    // ICC.1:2022 Table 38 keeps every string and mluc element in the storage
    // area after the record table. An offset inside the header or the table
    // read record bytes as text: name offset 16, size 2 loaded U+0000 as the
    // name and validated clean (#3130). The tableBytes check above bounds
    // this sum by size. A present item with size 0 stores nothing, so its
    // offset is not tested.
    const icUInt64Number storageStart = static_cast<icUInt64Number>(headerSize) + tableBytes;
    if ((pos[i].posName.size && pos[i].posName.offset < storageStart) ||
        (pos[i].posValue.size && pos[i].posValue.offset < storageStart) ||
        (pos[i].posNameLocalized.offset && pos[i].posNameLocalized.offset < storageStart) ||
        (pos[i].posValueLocalized.offset && pos[i].posValueLocalized.offset < storageStart)) {
      free(pos);
      return false;
    }
  }

  icUInt32Number bufsize = 128, num;
  icUnicodeChar *buf = (icUnicodeChar*)malloc(bufsize);
  CIccDictEntryPtr ptr = {};
  std::wstring str;

  icUInt64Number nTextBytes = 0;

  for (i=0; i<count; i++) {
    // Records may share their text, but each keeps a copy. Count what goes beyond the
    // size of the tag toward the limit of the profile.
    const icPositionNumber *items[] = { &pos[i].posName, &pos[i].posValue,
                                        &pos[i].posNameLocalized, &pos[i].posValueLocalized };
    for (const icPositionNumber *item : items) {
      // One that does not fit in the tag is refused below, before it is read
      if (!item->offset || item->size > size || item->offset > size - item->size)
        continue;
      nTextBytes += item->size;
      if (nTextBytes > size && !CIccTagReadBudget::Charge(item->size)) {
        free(pos);
        free(buf);
        return false;
      }
    }

    ptr.ptr = new (std::nothrow) CIccDictEntry();
    if (!ptr.ptr)
      return false;

    //GetName
    if (pos[i].posName.offset) {
      if (!pos[i].posName.size) {
        // #2527: this called SetValue, copied from the empty-value branch
        // below, so an entry with an empty name and no value read back with
        // an empty value that Write then stored.
        str.clear();
        ptr.ptr->GetName() = str;
      }
      else {
        // UTF-16BE needs an even byte count. An odd size was halved, which
        // dropped the last character: 31 bytes read "ManufacturerNam" and
        // validated clean (#3129). The value string below refuses odd sizes.
        if (pos[i].posName.size > size || pos[i].posName.offset > size - pos[i].posName.size ||
            !pos[i].posName.size || (pos[i].posName.size&1)) {
          free(pos);
          free(buf);
          delete ptr.ptr;
          return false;
        }

        //Make sure we have buf large enough for the string
        if (bufsize < pos[i].posName.size) {
          bufsize = pos[i].posName.size;
          buf = (icUnicodeChar*)icRealloc(buf, bufsize);
          if (!buf) {
            free(pos);
            delete ptr.ptr;
            return false;
          }
        }

        if (pIO->Seek(m_tagStart+pos[i].posName.offset, icSeekSet)<0) {
          free(pos);
          free(buf);
          delete ptr.ptr;
          return false;
        }

        num = pos[i].posName.size / sizeof(icUnicodeChar);
        if (pIO->Read16(buf, num)!= num) {
          free(pos);
          free(buf);
          delete ptr.ptr;
          return false;
        }
        str.assign(&buf[0], &buf[num]);
        ptr.ptr->GetName() = str;
      }
    }

    //GetValue
    if (pos[i].posValue.offset) {
      if (!pos[i].posValue.size) {
        str.clear();
        ptr.ptr->SetValue(str);
      }
      else {
        if (pos[i].posValue.size > size || pos[i].posValue.offset > size - pos[i].posValue.size ||
            (pos[i].posValue.size&1)) {
            free(pos);
            free(buf);
            delete ptr.ptr;
            return false;
        }

        //Make sure we have buf large enough for the string
        if (bufsize < pos[i].posValue.size) {
          bufsize = pos[i].posValue.size;
          buf = (icUnicodeChar*)icRealloc(buf, bufsize);
          if (!buf) {
            free(pos);
            delete ptr.ptr;
            return false;
          }
        }

        if (pIO->Seek(m_tagStart+pos[i].posValue.offset, icSeekSet)<0) {
          free(pos);
          free(buf);
          delete ptr.ptr;
          return false;
        }

        num = pos[i].posValue.size / sizeof(icUnicodeChar);
        if (pIO->Read16(buf, num)!=num) {
          free(pos);
          free(buf);
          delete ptr.ptr;
          return false;
        }
        str.assign(&buf[0], &buf[num]);
        ptr.ptr->SetValue(str);
      }
    }

    //Get NameLocalized
    if (pos[i].posNameLocalized.offset) {
      if (pos[i].posNameLocalized.size > size || pos[i].posNameLocalized.offset > size - pos[i].posNameLocalized.size ||
          pos[i].posNameLocalized.size < sizeof(icSignature)) {
        free(pos);
        free(buf);
        delete ptr.ptr;
        return false;
      }

      if (pIO->Seek(m_tagStart+pos[i].posNameLocalized.offset, icSeekSet)<0) {
        free(pos);
        free(buf);
        delete ptr.ptr;
        return false;
      }

      icTagTypeSignature textSig = (icTagTypeSignature)0;
      if (!pIO->Read32(&textSig, 1)) {
        free(pos);
        free(buf);
        delete ptr.ptr;
        return false;
      }

      if (textSig != icSigMultiLocalizedUnicodeType) {
        free(pos);
        free(buf);
        delete ptr.ptr;
        return false;
      }

      if (pIO->Seek(m_tagStart+pos[i].posNameLocalized.offset, icSeekSet)<0) {
        free(pos);
        free(buf);
        delete ptr.ptr;
        return false;
      }

      CIccTagMultiLocalizedUnicode *pTag = new (std::nothrow) CIccTagMultiLocalizedUnicode();

      if (!pTag || !pTag->Read(pos[i].posNameLocalized.size, pIO)) {
        free(pos);
        free(buf);
        delete ptr.ptr;
        delete pTag;
        return false;
      }

      ptr.ptr->SetNameLocalized(pTag);
    }

    //Get ValueLocalized
    if (pos[i].posValueLocalized.offset) {
      if (pos[i].posValueLocalized.size > size || pos[i].posValueLocalized.offset > size - pos[i].posValueLocalized.size ||
        pos[i].posValueLocalized.size < sizeof(icSignature)) {
          free(pos);
          free(buf);
          delete ptr.ptr;
          return false;
      }

      if (pIO->Seek(m_tagStart+pos[i].posValueLocalized.offset, icSeekSet)<0) {
        free(pos);
        free(buf);
        delete ptr.ptr;
        return false;
      }

      icTagTypeSignature textSig = (icTagTypeSignature)0;
      if (!pIO->Read32(&textSig, 1)) {
        free(pos);
        free(buf);
        delete ptr.ptr;
        return false;
      }

      if (textSig != icSigMultiLocalizedUnicodeType) {
        free(pos);
        free(buf);
        delete ptr.ptr;
        return false;
      }

      if (pIO->Seek(m_tagStart+pos[i].posValueLocalized.offset, icSeekSet)<0) {
        free(pos);
        free(buf);
        delete ptr.ptr;
        return false;
      }

      CIccTagMultiLocalizedUnicode *pTag = new (std::nothrow) CIccTagMultiLocalizedUnicode();

      if (!pTag || !pTag->Read(pos[i].posValueLocalized.size, pIO)) {
        free(pos);
        free(buf);
        delete ptr.ptr;
        delete pTag;
        return false;
      }

      ptr.ptr->SetValueLocalized(pTag);
    }

    m_Dict->push_back(ptr);
  }

  free(pos);
  free(buf);
  CIccTagReadBudget::AddRecords(count);

  return true;
}

/**
 ******************************************************************************
 * Name: CIccTagDict::Write
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
bool CIccTagDict::Write(CIccIO *pIO)
{
  icTagTypeSignature sig = GetType();

  if (!pIO)
    return false;

  m_tagStart = (icUInt32Number) pIO->Tell();

  if (!pIO->Write32(&sig))
    return false;

  if (!pIO->Write32(&m_nReserved))
    return false;

  CIccNameValueDict::iterator i, j;
  icUInt32Number count;
  icUInt8Number zbuf[32];
  
  memset(zbuf, 0, 32);

  for (count=0, i=m_Dict->begin(); i!= m_Dict->end(); i++) {
    if (i->ptr)
      count++;
  }

  pIO->Write32(&count);

  icUInt32Number recSize = MaxPosRecSize();
  pIO->Write32(&recSize);

  icDictRecordPos *pos = (icDictRecordPos*)calloc(count, sizeof(icDictRecordPos));
  if (!pos)
    return false;

  icUInt32Number n;
  size_t dirpos = pIO->Tell();

  //Write Unintialized Dict rec offset array
  for (i=m_Dict->begin(); i!= m_Dict->end(); i++) {
    if (i->ptr) {
      pIO->Write8(zbuf, recSize);
    }
  }

  icUnicodeChar c;
  std::wstring::const_iterator chrptr;
  //Write Dict records
  for (n=0, i=m_Dict->begin(); i!= m_Dict->end(); i++) {
    if (i->ptr) {
      pos[n].posName.offset = (icUInt32Number)( pIO->Tell()-m_tagStart );

      for(chrptr = i->ptr->GetName().begin(); chrptr!=i->ptr->GetName().end(); chrptr++) {
        c=(icUnicodeChar)*chrptr;
        pIO->Write16(&c, 1);
      }
      pos[n].posName.size = (icUInt32Number)(pIO->Tell()-m_tagStart - pos[n].posName.offset);
      pIO->Align32();

      if (i->ptr->IsValueSet()) {
        pos[n].posValue.offset = (icUInt32Number)(pIO->Tell()-m_tagStart);
        for(chrptr = i->ptr->ValueBegin(); chrptr!=i->ptr->ValueEnd(); chrptr++) {
          c=(icUnicodeChar)*chrptr;
          pIO->Write16(&c, 1);
        }
        pos[n].posValue.size = (icUInt32Number)(pIO->Tell()-m_tagStart - pos[n].posValue.offset);
        pIO->Align32();
      }

      if (recSize>16 && i->ptr->GetNameLocalized()) {
        pos[n].posNameLocalized.offset = (icUInt32Number)(pIO->Tell()-m_tagStart);
        i->ptr->GetNameLocalized()->Write(pIO);
        pos[n].posNameLocalized.size = (icUInt32Number)(pIO->Tell()-m_tagStart - pos[n].posNameLocalized.offset);
        pIO->Align32();
      }

      if (recSize>24 && i->ptr->GetValueLocalized()) {
        pos[n].posValueLocalized.offset = (icUInt32Number)(pIO->Tell()-m_tagStart);
        i->ptr->GetValueLocalized()->Write(pIO);
        pos[n].posValueLocalized.size = (icUInt32Number)(pIO->Tell()-m_tagStart - pos[n].posValueLocalized.offset);
        pIO->Align32();
      }
      n++;
    }
  }
  size_t endpos = pIO->Tell();

  pIO->Seek(dirpos, icSeekSet);

  //Write TagDir with offsets and sizes
  for (n=0, i=m_Dict->begin(); i!= m_Dict->end(); i++) {
    if (i->ptr) {
      pIO->Write32(&pos[n].posName.offset);
      pIO->Write32(&pos[n].posName.size);
      pIO->Write32(&pos[n].posValue.offset);
      pIO->Write32(&pos[n].posValue.size);
      if (recSize>16) {
        pIO->Write32(&pos[n].posNameLocalized.offset);
        pIO->Write32(&pos[n].posNameLocalized.size);
        if (recSize>24) {
          pIO->Write32(&pos[n].posValueLocalized.offset);
          pIO->Write32(&pos[n].posValueLocalized.size);
        }
      }
    }
    n++;
  }
  pIO->Seek(endpos, icSeekSet);

  free(pos);

  return true;
}


/**
 ******************************************************************************
 * Name: CIccTagDict::Validate
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
icValidateStatus CIccTagDict::Validate(std::string sigPath, std::string &sReport,
                                           const CIccProfile* pProfile /*=NULL*/) const
{ 
  icValidateStatus rv = CIccTag::Validate(sigPath, sReport, pProfile);

  CIccInfo Info;
  std::string sSigPathName = Info.GetSigPathName(sigPath);

  // Check for duplicate tags
  if (!AreNamesUnique()) {
    sReport += icMsgValidateWarning;
    sReport += sSigPathName;
    sReport += " - There are duplicate names.\n";
    rv =icMaxStatus(rv, icValidateWarning);
  }

  if (!AreNamesNonzero()) {
    sReport += icMsgValidateWarning;
    sReport += sSigPathName;
    sReport += " - There zero-length names.\n";
    rv =icMaxStatus(rv, icValidateWarning);
  }

  // Check for duplicate tags
  if (m_bBadAlignment) {
    sReport += icMsgValidateWarning;
    sReport += sSigPathName;
    sReport += " - Some Data elements are not aligned correctly\n";
    rv =icMaxStatus(rv, icValidateWarning);
  }

  // The display elements are mluc tags, so they carry the same language and
  // region code checks as a top-level one. Nothing validated them: qz/ZZ in
  // a localized name passed clean (#3135). Same path form as psid entries.
  CIccNameValueDict::const_iterator nvp;
  for (nvp = m_Dict->begin(); nvp != m_Dict->end(); nvp++) {
    CIccDictEntry *nv = nvp->ptr;
    if (!nv)
      continue;
    if (nv->GetNameLocalized())
      rv = icMaxStatus(rv, nv->GetNameLocalized()->Validate(sigPath + icGetSigPath(GetType()), sReport, pProfile));
    if (nv->GetValueLocalized())
      rv = icMaxStatus(rv, nv->GetValueLocalized()->Validate(sigPath + icGetSigPath(GetType()), sReport, pProfile));
  }

  return rv;
}

/**
 ***************************************************************************
 * Name: CIccTagDict::Cleanup
 * 
 * Purpose: Detach from a pending IO object
 ***************************************************************************
 */
void CIccTagDict::Cleanup()
{
  CIccNameValueDict::iterator i;

  for (i=m_Dict->begin(); i!=m_Dict->end(); i++) {
    delete i->ptr;
  }
  m_Dict->clear();
}

/**
******************************************************************************
* Name: CIccTagDict::AreNamesUnique
* 
* Purpose: For each tag it checks to see if any other tags have the same
*  signature.
* 
* 
* Return: 
*  true if all tags have unique signatures, or false if there are duplicate
*  tag signatures.
*******************************************************************************
*/
bool CIccTagDict::AreNamesUnique() const
{
  CIccNameValueDict::const_iterator i, j;

  for (i=m_Dict->begin(); i!=m_Dict->end(); i++) {
    j=i;
    for (j++; j!= m_Dict->end(); j++) {
      if (i->ptr->GetName() == j->ptr->GetName())
        return false;
    }
  }

  return true;
}

/**
******************************************************************************
* Name: CIccTagDict::AreNamesNonzero
* 
* Purpose: For each tag it checks to see if any other tags have the same
*  signature.
* 
* 
* Return: 
*  true if all tags have unique signatures, or false if there are duplicate
*  tag signatures.
*******************************************************************************
*/
bool CIccTagDict::AreNamesNonzero() const
{
  CIccNameValueDict::const_iterator i, j;

  for (i=m_Dict->begin(); i!=m_Dict->end(); i++) {
    if (i->ptr->GetName().empty())
      return false;
  }

return true;
}


/**
 ****************************************************************************
 * Name: CIccTagDict::Get
 * 
 * Purpose: Get a dictionary entry with a given name
 * 
 * Args: 
 *  sName - name to find in dictionary
 * 
 * Return: 
 *  Pointer to desired dictionary entry, or NULL if not found.
 *****************************************************************************
 */
CIccDictEntry* CIccTagDict::Get(std::wstring sName) const
{
  CIccNameValueDict::const_iterator i;

  for (i=m_Dict->begin(); i!=m_Dict->end(); i++) {
    if (i->ptr->GetName() == sName)
      return i->ptr;
  }

  return NULL;
}

/**
****************************************************************************
* Name: CIccTagDict::Get
* 
* Purpose: Get a dictionary entry with a given name
* 
* Args: 
*  sName - name to find in dictionary
* 
* Return: 
*  Pointer to desired dictionary entry, or NULL if not found.
*****************************************************************************
*/
CIccDictEntry* CIccTagDict::Get(const icUnicodeChar *szName) const
{
  std::wstring sName;
  while(*szName)
    sName += *szName++;

  return Get(sName);
}


/**
****************************************************************************
* Name: CIccTagDict::Get
* 
* Purpose: Get a dictionary entry with a given name
* 
* Args: 
*  sName - name to find in dictionary
* 
* Return: 
*  Pointer to desired dictionary entry, or NULL if not found.
*****************************************************************************
*/
CIccDictEntry* CIccTagDict::Get(const char *szName) const
{
  std::wstring sName(szName, szName+strlen(szName));

  return Get(sName);
}

/**
****************************************************************************
* Name: CIccTagDict::GetValue
* 
* Purpose: Get a value associated with a given name
* 
* Args: 
*  sName - name to find in dictionary
* 
* Return: 
*  Pointer to desired dictionary entry, or NULL if not found.
*****************************************************************************
*/
std::wstring CIccTagDict::GetValue(std::wstring sName, bool *bIsSet) const
{
  CIccDictEntry *de = Get(sName);

  if (de) {
  
    if (bIsSet)
      *bIsSet = de->IsValueSet();

    return de->GetValue();
  }

  if (bIsSet)
    *bIsSet = false;

  std::wstring str;
  return str;
}

/**
****************************************************************************
* Name: CIccTagDict::GetValue
* 
* Purpose: Get a value associated with a given name
* 
* Args: 
*  szName - name to find in dictionary
* 
* Return: 
*  Pointer to desired dictionary entry, or NULL if not found.
*****************************************************************************
*/
std::wstring CIccTagDict::GetValue(const icUnicodeChar *szName, bool *bIsSet) const
{
  std::wstring sName;
  while(*szName)
    sName += *szName++;

  return GetValue(sName, bIsSet);
}

/**
****************************************************************************
* Name: CIccTagDict::GetValue
* 
* Purpose: Get a value associated with a given name
* 
* Args: 
*  szName - name to find in dictionary
* 
* Return: 
*  Pointer to desired dictionary entry, or NULL if not found.
*****************************************************************************
*/
std::wstring CIccTagDict::GetValue(const char *szName, bool *bIsSet) const
{
  std::wstring sName(szName, szName+strlen(szName));

  return GetValue(sName, bIsSet);
}

/**
****************************************************************************
* Name: CIccTagDict::GetNameLocalized
* 
* Purpose: Get a localized name information associated with a given name
* 
* Args: 
*  sName - name to find in dictionary
* 
* Return: 
*  localized information for name
*****************************************************************************
*/
CIccTagMultiLocalizedUnicode* CIccTagDict::GetNameLocalized(std::wstring sName) const
{
  CIccDictEntry *de = Get(sName);

  if (de)
    return de->GetNameLocalized();

  return NULL;
}

/**
****************************************************************************
* Name: CIccTagDict::GetNameLocalized
* 
* Purpose: Get a localized name information associated with a given name
* 
* Args: 
*  sName - name to find in dictionary
* 
* Return: 
*  localized information for name
*****************************************************************************
*/
CIccTagMultiLocalizedUnicode* CIccTagDict::GetNameLocalized(const icUnicodeChar *szName) const
{
  std::wstring sName;
  while(*szName)
    sName += *szName++;

  return GetNameLocalized(sName);
}

/**
****************************************************************************
* Name: CIccTagDict::GetNameLocalized
* 
* Purpose: Get a localized name information associated with a given name
* 
* Args: 
*  sName - name to find in dictionary
* 
* Return: 
*  localized information for name
*****************************************************************************
*/

CIccTagMultiLocalizedUnicode* CIccTagDict::GetNameLocalized(const char *szName) const
{
  std::wstring sName(szName, szName+strlen(szName));

  return GetNameLocalized(sName);
}


/**
****************************************************************************
* Name: CIccTagDict::GetValueLocalized
* 
* Purpose: Get a localized name information for value associated with a given name
* 
* Args: 
*  sName - name to find in dictionary
* 
* Return: 
*  localized information for name's value
*****************************************************************************
*/
CIccTagMultiLocalizedUnicode* CIccTagDict::GetValueLocalized(std::wstring sName) const
{
  CIccDictEntry *de = Get(sName);

  if (de)
    return de->GetValueLocalized();

  return NULL;
}

/**
****************************************************************************
* Name: CIccTagDict::GetValueLocalized
* 
* Purpose: Get a localized name information for value associated with a given name
* 
* Args: 
*  sName - name to find in dictionary
* 
* Return: 
*  localized information for name's value
*****************************************************************************
*/
CIccTagMultiLocalizedUnicode* CIccTagDict::GetValueLocalized(const icUnicodeChar *szName) const
{
  std::wstring sName;
  while(*szName)
    sName += *szName++;

  return GetValueLocalized(sName);
}

/**
****************************************************************************
* Name: CIccTagDict::GetValueLocalized
* 
* Purpose: Get a localized name information for value associated with a given name
* 
* Args: 
*  sName - name to find in dictionary
* 
* Return: 
*  localized information for name's value
*****************************************************************************
*/

CIccTagMultiLocalizedUnicode* CIccTagDict::GetValueLocalized(const char *szName) const
{
  std::wstring sName(szName, szName+strlen(szName));

  return GetValueLocalized(sName);
}


/**
******************************************************************************
* Name: CIccTagDict::Remove
* 
* Purpose: Remove a name value pair from the dictionary
*
* Args:
*  sName = the name to look for in the dictionary
* 
* Return: 
*  true if sName exists and was removed, or false otherwise
*******************************************************************************
*/
bool CIccTagDict::Remove(std::wstring sName)
{
  CIccNameValueDict::iterator i;

  for (i=m_Dict->begin(); i!=m_Dict->end(); i++) {
    if (i->ptr->GetName() == sName) {
      delete i->ptr;
      m_Dict->erase(i);
      return true;
    }
  }

  return false;
}


/**
******************************************************************************
* Name: CIccTagDict::Remove
* 
* Purpose: Remove a name value pair from the dictionary
*
* Args:
*  sName = the name to look for in the dictionary
* 
* Return: 
*  true if sName exists and was remove , or false otherwise
*******************************************************************************
*/
bool CIccTagDict::Remove(const icUnicodeChar *szName)
{
  std::wstring sName;
  while(*szName)
    sName += *szName++;

  return Remove(sName);

}


/**
******************************************************************************
* Name: CIccTagDict::Remove
* 
* Purpose: Remove a name value pair from the dictionary
*
* Args:
*  sName = the name to look for in the dictionary
* 
* Return: 
*  true if sName exists and was remove , or false otherwise
*******************************************************************************
*/
bool CIccTagDict::Remove(const char *szName)
{
  std::wstring sName(szName, szName+strlen(szName));

  return Remove(sName);
}


/**
******************************************************************************
* Name: CIccTagDict::Set
* 
* Purpose: Associate a value with a name in the dictionary
*
* Args:
*  sName = the name to look for in the dictionary
*  sValue = value to associate with sName
*  bUnset = flag to indicate that value has not been set (no data for value in tag)
* 
* Return: 
*  true if value associate with sName was changed, or false if no change
*******************************************************************************
*/
bool CIccTagDict::Set(std::wstring sName, std::wstring sValue, bool bUnSet)
{
  CIccDictEntry *de = Get(sName);

  if (de) {
    if (de->GetValue()==sValue && de->IsValueSet() && !bUnSet)
      return false;
  }
  else {
    de = new (std::nothrow) CIccDictEntry;
    if (!de)
      return false;
    de->GetName() = sName;

    CIccDictEntryPtr ptr = {};
    ptr.ptr = de;
    m_Dict->push_back(ptr);
  }

  if (sValue.empty() && bUnSet)
    de->UnsetValue();
  else
    de->SetValue(sValue);

  return true;
}

bool CIccTagDict::Set(const icUnicodeChar *szName, const icUnicodeChar *szValue)
{
  std::wstring sName;
  while(*szName)
    sName += *szName++;

  std::wstring sValue;

  if (szValue) {
    // Advance the pointer: this appended the first code unit forever (#3136).
    while(*szValue)
      sValue += *szValue++;

    return Set(sName, sValue, false);
  }

  return Set(sName, sValue, true);
}

bool CIccTagDict::Set(const char *szName, const char *szValue)
{
  std::wstring sName(szName, szName+strlen(szName));
  std::wstring sValue;

  if (szValue) {
    sValue.assign(szValue, szValue+strlen(szValue));

    return Set(sName, sValue, false);
  }

  return Set(sName, sValue, true);
}

bool CIccTagDict::SetNameLocalized(std::wstring sName, CIccTagMultiLocalizedUnicode *pTag)
{
  CIccDictEntry *de = Get(sName);

  if (!de) {
    de = new (std::nothrow) CIccDictEntry;
    if (!de)
      return false;
    de->GetName() = sName;

    CIccDictEntryPtr ptr = {};
    ptr.ptr = de;
    m_Dict->push_back(ptr);
  }

  return de->SetNameLocalized(pTag);
}

bool CIccTagDict::SetNameLocalized(const icUnicodeChar *szName, CIccTagMultiLocalizedUnicode *pTag)
{
  std::wstring sName;
  while(*szName)
    sName += *szName++;

  return SetNameLocalized(sName, pTag);
}

bool CIccTagDict::SetNameLocalized(const char *szName, CIccTagMultiLocalizedUnicode *pTag)
{
  std::wstring sName;
  while(*szName)
    sName += *szName++;

  return SetNameLocalized(sName, pTag);
}

bool CIccTagDict::SetValueLocalized(std::wstring sName, CIccTagMultiLocalizedUnicode *pTag)
{
  CIccDictEntry *de = Get(sName);

  if (!de) {
    de = new (std::nothrow) CIccDictEntry;
    if (!de)
      return false;
    de->GetName() = sName;

    CIccDictEntryPtr ptr = {};
    ptr.ptr = de;
    m_Dict->push_back(ptr);
  }

  return de->SetValueLocalized(pTag);
}

bool CIccTagDict::SetValueLocalized(const icUnicodeChar *szName, CIccTagMultiLocalizedUnicode *pTag)
{
  std::wstring sName;
  while(*szName)
    sName += *szName++;

  return SetValueLocalized(sName, pTag);
}

bool CIccTagDict::SetValueLocalized(const char *szName, CIccTagMultiLocalizedUnicode *pTag)
{
  std::wstring sName(szName, szName+strlen(szName));

  return SetValueLocalized(sName, pTag);
}

#endif //ICC_UNSUPPORTED_TAG_DICT
