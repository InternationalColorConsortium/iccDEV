/** @file
File:       IccTagComposite.h

Contains:   Header for implementation of CIccTagStruct and CIccTagArray
and supporting classes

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
////////////////////////////////////////////////////////////////////// 
// HISTORY:
//
// -June 8, 2011 
//  Initial prototype development
//
//////////////////////////////////////////////////////////////////////

#ifndef _ICCTAGCOMPOSITE_H
#define _ICCTAGCOMPOSITE_H

#include "IccProfile.h"
#include "IccTag.h"
#include "IccDefs.h"
#include "IccUtil.h"
#include <memory>
#include <list>
#include <map>
#include <set>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#ifdef USEICCDEVNAMESPACE
namespace iccDEV {
#endif

class ICCPROFLIB_API CIccTagStruct;
class ICCPROFLIB_API CIccTagArray;

/**
****************************************************************************
* Class: IIccStruct
* 
* Purpose: The interface for Tag Struct handler
*****************************************************************************
*/
class ICCPROFLIB_API IIccStruct
{
public:
  virtual ~IIccStruct() {}
  virtual IIccStruct* NewCopy(CIccTagStruct *pNewTagStruct) const = 0;

  virtual void Describe(std::string &sDescription, int nVerboseness) const;

  virtual const icChar *GetClassName() const = 0;
  virtual const icChar *GetDisplayName() const = 0;

  CIccTagStruct* GetTagStruct() { return m_pTagStruct; }

  virtual std::string GetElemName(icSignature sigElem) const = 0;
  virtual icSignature GetElemSig(const icChar *szElemName) const = 0;

  virtual icValidateStatus Validate(std::string sigPath, std::string &sReport, const CIccProfile* pProfile = NULL) const = 0;

protected:

  TagEntryList *getTagEntries() const;

  CIccTagStruct *m_pTagStruct;
};


/**
****************************************************************************
* Class: IIccArray
* 
* Purpose: The interface for Tag Array handler
*****************************************************************************
*/
class ICCPROFLIB_API IIccArray
{
public:
  IIccArray() : m_pTagArray(NULL) {}
  virtual ~IIccArray() {}
  virtual IIccArray* NewCopy(CIccTagArray *pNewTagArray) const = 0;

  virtual void Describe(std::string & /*sDescription*/, int /*nVerboseness*/) const { }

  virtual const icChar *GetClassName() const = 0;

  virtual icValidateStatus Validate(std::string sigPath, std::string &sReport, const CIccProfile* pProfile=NULL) const = 0; 

  CIccTagArray* GetTagArray() { return m_pTagArray; }

protected:
  CIccTagArray *m_pTagArray;
};


/**
****************************************************************************
* Class: CIccTagStruct
* 
* Purpose: The general purpose Tag Struct type tag 
*****************************************************************************
*/
class ICCPROFLIB_API CIccTagStruct : public CIccTag
{
  friend class IIccStruct;
public:
  CIccTagStruct();
  CIccTagStruct(const CIccTagStruct &lut);
  CIccTagStruct &operator=(const CIccTagStruct &lut);
  virtual CIccTag *NewCopy() const { return new CIccTagStruct(*this);}
  virtual ~CIccTagStruct();

  static CIccTagStruct *ParseMem(icUInt8Number *pMem, icUInt32Number size);

  virtual icTagTypeSignature GetType() const { return icSigTagStructType; }
  virtual icStructSignature GetTagStructType() const { return m_sigStructType; }

  virtual bool SetTagStructType(icStructSignature sig);

  virtual const icChar *GetClassName() const { return "CIccTagStruct"; }

  virtual void Describe(std::string &sDescription, int nVerboseness);

  virtual bool Read(icUInt32Number size, CIccIO *pIO);
  virtual bool Write(CIccIO *pIO);

  virtual icValidateStatus Validate(std::string sigPath, std::string &sReport, const CIccProfile* pProfile=NULL) const;

  TagEntryList *GetElemList() { return m_ElemEntries; }

  CIccTag* FindElem(icSignature sig);
  CIccTag* FindElemOfType(icSignature sig, icTagTypeSignature sigType);

  icFloatNumber GetElemNumberValue(icSignature sig, icFloatNumber defaultValue=0);

  bool AttachElem(icSignature sig, CIccTag *pTag);
  bool DeleteElem(icSignature sig);

  bool AreElemsUnique() const;

  static std::string GetElemName(icTagSignature sig, icStructSignature sigThis);

  IIccStruct *GetStructHandler();

protected:
  IIccStruct *m_pStruct; //Note: The CIccTagStruct will delete the m_pStruct in destructor

  void Cleanup();
  void CopyElems(const CIccTagStruct &subTags);
  IccTagEntry* GetElem(icSignature sig) const;
  IccTagEntry* GetElem(CIccTag *pTag) const;

  bool LoadElem(IccTagEntry *pTagEntry, CIccIO *pIO, CIccTagOffsets &offsets);
  bool DetachElem(CIccTag *pTag);
  
  icStructSignature m_sigStructType;

  icUInt32Number m_tagStart;
  icUInt32Number m_tagSize;
  
  TagEntryList *m_ElemEntries;

  TagPtrList *m_ElemVals;
};


/**
****************************************************************************
* Class: CIccTagArray
* 
* Purpose: The Tag Array tag 
*****************************************************************************
*/
class ICCPROFLIB_API CIccTagArray : public CIccTag
{
public:
  CIccTagArray();
  CIccTagArray(icArraySignature sigArrayType);
  CIccTagArray(const CIccTagArray &lut);
  CIccTagArray &operator=(const CIccTagArray &lut);
  virtual CIccTag *NewCopy() const { return new CIccTagArray(*this);}
  virtual ~CIccTagArray();

  static CIccTagArray *ParseMem(icUInt8Number *pMem, icUInt32Number size);

  virtual icTagTypeSignature GetType() const { return icSigTagArrayType; }
  virtual icArraySignature GetTagArrayType() const { return m_sigArrayType; }

  virtual bool SetTagArrayType(icArraySignature sig);

  bool AreAllOfType(icTagTypeSignature sigTagType);

  virtual const icChar *GetClassName() const { return "CIccTagArray"; }

  virtual void Describe(std::string &sDescription, int nVerboseness);

  virtual bool Read(icUInt32Number size, CIccIO *pIO);
  virtual bool Write(CIccIO *pIO);

  virtual icValidateStatus Validate(std::string sigPath, std::string &sReport, const CIccProfile* pProfile=NULL) const;

  bool AttachTag(icUInt32Number nIndex, CIccTag *pTag);
  CIccTag * DetachTag(icUInt32Number nIndex, bool bDeleteFlag=false);

  CIccTag *GetIndex(icUInt32Number index) const;
  CIccTag *operator[](icUInt32Number index) const { return GetIndex(index); }

  /// Returns the size of the data array
  icUInt32Number GetSize() const { return m_nSize; }
  bool SetSize(icUInt32Number nSize);

  IIccArray* GetArrayHandler();

protected:
  IIccArray *m_pArray;  //Note: The CIccTagArray will delete the m_pArray in destructor

  void Cleanup();
  
  icArraySignature m_sigArrayType;

  icUInt32Number m_nSize;
  IccTagPtr *m_TagVals;
};

/**
 * Decides which entries of a table have their tag validated, since many may share one.
 *
 * Validating a struct, array or embedded profile again for each of them multiplies at
 * every level. What such a tag holds is checked against the first signature of the path,
 * so once for each of those is enough.
 *
 * Other rules may use the first signature too, if the library knows it, and one uses the
 * name of the entry itself, for the media white point. Where neither differs, neither does
 * the result. Only kMaxRepeats of those repeats are validated for a tag, or the time would
 * grow with the number of entries times the size of the tag. The repeats are counted
 * across nested tables, since a struct that is validated again checks its members again.
 */
class CIccSharedTagCheck
{
public:
  // sigPath is the path of the table. Empty, for a profile that is not embedded, it starts
  // a count of its own.
  explicit CIccSharedTagCheck(const std::string &sigPath);
  ~CIccSharedTagCheck();
  CIccSharedTagCheck(const CIccSharedTagCheck&) = delete;
  CIccSharedTagCheck &operator=(const CIccSharedTagCheck&) = delete;

  // True when the tag has to be validated for the entry sig. The report gets a line for the
  // first repeat of a tag that is not.
  bool IsNew(const CIccTag *pTag, icSignature sig, std::string &sReport);

private:
  static const unsigned int kMaxRepeats = 16;

  struct Use
  {
    std::vector<bool> rules;  // those that the tag was validated with
    unsigned int nRepeats = 0;
  };

  size_t GetRule(icSignature first);

  const std::string m_sigPath;
  const icSignature m_first;  // signature of the path
  const bool m_bEntryFirst;   // the first signature is that of the entry instead
  CIccSharedTagCheck *const m_pPrevious;
  CIccSharedTagCheck *const m_pCounts;  // holds the two maps below for nested tables
  std::map<icSignature, size_t> m_rules;
  std::unordered_map<const CIccTag*, Use> m_uses;
  const size_t m_nRule;
  std::set<std::pair<const CIccTag*, icSignature>> m_checked;
};

ICCPROFLIB_API IIccStruct* icGetTagStructHandler(CIccTag* pTag);
ICCPROFLIB_API IIccStruct* icGetTagStructHandlerOfType(CIccTag* pTag, icStructSignature sig);
ICCPROFLIB_API IIccArray* icGetTagArrayHandler(CIccTag* pTag);
ICCPROFLIB_API IIccArray* icGetTagArrayHandlerOfType(CIccTag* pTag, icStructSignature sig);


#ifdef USEICCDEVNAMESPACE
}
#endif

#endif //_ICCTAGCOMPOSITE_H
