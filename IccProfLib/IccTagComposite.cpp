/** @file
    File:       IccTagComposite.cpp

    Contains:   Implementation of Struct and Array Tags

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

#include <algorithm>
#include <cstdio>
#include <cmath>
#include <cstring>
#include <cstdlib>
#include <new>
#include <functional>
#include <map>
#include <set>
#include "IccTagComposite.h"
#include "IccStructBasic.h"
#include "IccUtil.h"
#include "IccIO.h"
#include "IccStructFactory.h"
#include "IccArrayFactory.h"

// Guard against attacker-crafted profiles that nest composite tags
// (tagArrayType / tagStructType) arbitrarily deep. CIccTagArray::Read and
// CIccTagStruct::Read each create their element tags (CIccTagCreator::CreateTag
// / CIccTag::Create) and call pTag->Read() on them; an element may itself be a
// composite tag, so the two functions mutually recurse (an array of structs of
// arrays of ...) with one native C++ stack frame per nesting level and only
// ~24 attacker bytes needed per level. With no depth cap this exhausts the call
// stack and crashes the process (SIGSEGV) before any validation/describe runs.
// The existing per-level caps (kMaxArrayEntries, the struct dir-size check)
// bound the WIDTH of a single level, NOT the nesting DEPTH. A single shared
// thread_local counter caps both entry points because they recurse into each
// other. This mirrors the embedded-profile depth guard in IccTagEmbedIcc.cpp
// (kMaxEmbeddedProfileDepth=8); 30 levels is far beyond any legitimate profile
// while staying well clear of the smallest (~1 MB Emscripten/wasm) stack.
// CIccTagArray::Validate and CIccTagStruct::Validate recurse the same way and
// use the same counter, since a tree built in memory has not been through
// Read() (#3086).
namespace {
  static thread_local int s_compositeTagDepth = 0;
  static const int kMaxCompositeTagDepth = 30;

  struct CompositeDepthGuard {
    CompositeDepthGuard()  { ++s_compositeTagDepth; }
    ~CompositeDepthGuard() { --s_compositeTagDepth; }
    bool TooDeep() const { return s_compositeTagDepth > kMaxCompositeTagDepth; }
  };
}

// Holds the counts for the tables that this thread is validating
static thread_local CIccSharedTagCheck *s_pSharedTagCheck = NULL;

// In a path, icGetFirstSigPathSig() skips leading ICC5 entries, so below those the first
// signature is that of the entry.
CIccSharedTagCheck::CIccSharedTagCheck(const std::string &sigPath)
  : m_sigPath(sigPath),
    m_first(icGetFirstSigPathSig(sigPath)),
    m_bEntryFirst(sigPath.empty() || m_first == icSigEmbeddedV5ProfileTag),
    m_pPrevious(s_pSharedTagCheck),
    m_pCounts(sigPath.empty() || !m_pPrevious ? this : m_pPrevious),
    m_nRule(m_bEntryFirst ? 0 : m_pCounts->GetRule(m_first))
{
  s_pSharedTagCheck = m_pCounts;
}

CIccSharedTagCheck::~CIccSharedTagCheck()
{
  s_pSharedTagCheck = m_pPrevious;
}

// Two rules for each first signature that the library knows, and two for all others
size_t CIccSharedTagCheck::GetRule(icSignature first)
{
  if (!CIccTagCreator::GetTagSigName((icTagSignature)first))
    first = 0;
  return 2 * m_rules.emplace(first, m_rules.size()).first->second;
}

bool CIccSharedTagCheck::IsNew(const CIccTag *pTag, icSignature sig, std::string &sReport)
{
  const icTagTypeSignature type = pTag->GetType();
  if ((type == icSigTagStructType || type == icSigTagArrayType || type == icSigEmbeddedProfileType) &&
      !m_checked.emplace(pTag, m_bEntryFirst ? sig : m_first).second)
    return false;

  Use &use = m_pCounts->m_uses[pTag];
  const size_t nRule = (m_bEntryFirst ? m_pCounts->GetRule(sig) : m_nRule) +
                       (sig == icSigMediaWhitePointTag ? 1 : 0);
  if (nRule >= use.rules.size())
    use.rules.resize(nRule + 1);
  if (!use.rules[nRule]) {
    use.rules[nRule] = true;
    return true;
  }

  if (use.nRepeats >= kMaxRepeats) {
    if (use.nRepeats == kMaxRepeats) {
      CIccInfo Info;
      sReport += icMsgValidateInformation;
      sReport += Info.GetSigPathName(m_sigPath + icGetSigPath(sig));
      sReport += " - Shares its tag with many other entries. It is not checked again for this one and similar ones.\n";
      use.nRepeats++;
    }
    return false;
  }
  use.nRepeats++;
  return true;
}

void IIccStruct::Describe(std::string &sDescription, int nVerboseness) const
{
  if (m_pTagStruct) {
    const size_t bufSize = 256;
    char buf[bufSize];
    CIccInfo info;

    snprintf(buf, bufSize, "BEGIN UNKNOWN_TAG_STRUCT ");
    sDescription += buf;
    sDescription += info.GetStructSigName(m_pTagStruct->GetTagStructType());
    sDescription += "\n\n";

    TagEntryList::iterator i;
    TagEntryList *pList = m_pTagStruct->GetElemList();
    for (i=pList->begin(); i!=pList->end(); i++) {
      i->pTag->Describe(sDescription, nVerboseness);
    }

    sDescription += "\n";
    snprintf(buf, bufSize, "END TAG_STRUCT\n");
    sDescription += buf;
    sDescription += "\n";
  }
}

TagEntryList* IIccStruct::getTagEntries() const
{
  if (m_pTagStruct)
    return m_pTagStruct->m_ElemEntries;

  return NULL;
}


/**
 ******************************************************************************
 * Name: CIccTagStruct::CIccTagStruct
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccTagStruct::CIccTagStruct()
{
  m_ElemEntries = new(TagEntryList);
  m_ElemVals = new(TagPtrList);
  m_pStruct = NULL;
}

/**
 ******************************************************************************
 * Name: CIccTagStruct::CIccTagStruct
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccTagStruct::CIccTagStruct(const CIccTagStruct &subTags)
{
  m_sigStructType = subTags.m_sigStructType;
  m_ElemEntries = new(TagEntryList);
  m_ElemVals = new(TagPtrList);

  CopyElems(subTags);

  if (subTags.m_pStruct) {
    m_pStruct = subTags.m_pStruct->NewCopy(this);
  }
  else {
    m_pStruct = NULL;
  }
}

/**
 ******************************************************************************
 * Name: CIccTagStruct::CopyElems
 *
 * Purpose: Deep-copy the element entry and value lists from another struct,
 *  preserving the ownership invariant that an entry's pTag aliases the
 *  matching (owned) m_ElemVals pointer.  m_ElemVals owns the tag objects;
 *  copying each list independently would create a second set of objects
 *  that Cleanup() never frees.
 *
 * Args:
 *  subTags - source struct to copy elements from
 ******************************************************************************/
void CIccTagStruct::CopyElems(const CIccTagStruct &subTags)
{
  // Map each source value pointer to its owned copy so the entry list can
  // alias the same copies instead of allocating leaked duplicates.
  std::map<CIccTag*, CIccTag*> copyMap;

  if (!subTags.m_ElemVals->empty()) {
    TagPtrList::const_iterator i;
    for (i=subTags.m_ElemVals->begin(); i!=subTags.m_ElemVals->end(); i++) {
      IccTagPtr tagptr;
      tagptr.ptr = i->ptr ? i->ptr->NewCopy() : NULL;
      m_ElemVals->push_back(tagptr);
      copyMap[i->ptr] = tagptr.ptr;
      if (tagptr.ptr)
        tagptr.ptr->SetParentObject(this);
    }
  }

  if (!subTags.m_ElemEntries->empty()) {
    TagEntryList::const_iterator i;
    for (i=subTags.m_ElemEntries->begin(); i!=subTags.m_ElemEntries->end(); i++) {
      IccTagEntry entry;
      std::map<CIccTag*, CIccTag*>::iterator f = copyMap.find(i->pTag);
      if (f != copyMap.end()) {
        entry.pTag = f->second;   // alias the already-copied (owned) object
      }
      else {
        // Entry not present in the value list; make an owned copy and
        // register it so Cleanup() frees it.
        entry.pTag = i->pTag ? i->pTag->NewCopy() : NULL;
        if (entry.pTag) {
          IccTagPtr tagptr;
          tagptr.ptr = entry.pTag;
          m_ElemVals->push_back(tagptr);
          copyMap[i->pTag] = entry.pTag;
          entry.pTag->SetParentObject(this);
        }
      }
      memcpy(&entry.TagInfo, &i->TagInfo, sizeof(icTag));
      m_ElemEntries->push_back(entry);
    }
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
CIccTagStruct &CIccTagStruct::operator=(const CIccTagStruct &subTags)
{
  if (&subTags == this)
    return *this;

  Cleanup();

  m_sigStructType = subTags.m_sigStructType;

  CopyElems(subTags);

  if (subTags.m_pStruct)
    m_pStruct = subTags.m_pStruct->NewCopy(this);
  else
    m_pStruct = NULL;

  return *this;
}

/**
 ******************************************************************************
 * Name: CIccTagStruct::~CIccTagStruct
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccTagStruct::~CIccTagStruct()
{
  Cleanup();

  delete m_ElemEntries;
  delete m_ElemVals;
  delete m_pStruct;
}


/**
 ******************************************************************************
 * Name: CIccTagStruct::SetTagStructType
 *
 * Purpose:
 *
 * Args:
 *
 * Return:
 ******************************************************************************/
bool CIccTagStruct::SetTagStructType(icStructSignature sig)
{
  delete m_pStruct;

  m_sigStructType = sig;
  m_pStruct = CIccStructCreator::CreateStruct(m_sigStructType, this);

  return m_pStruct != NULL;
}

/**
 ******************************************************************************
 * Name: CIccTagStruct::ParseMem
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccTagStruct* CIccTagStruct::ParseMem(icUInt8Number *pMem, icUInt32Number size)
{
  CIccMemIO IO;

  if (!IO.Attach(pMem, size))
    return NULL;

  CIccTagStruct *pTags = new (std::nothrow) CIccTagStruct;
  if (!pTags)
    return NULL;

  if (!pTags->Read(size, &IO)) {
    delete pTags;
    return NULL;
  }

  return pTags;
}


/**
 ******************************************************************************
 * Name: CIccTagStruct::Describe
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
void CIccTagStruct::Describe(std::string &sDescription, int nVerboseness)
{
  std::string name;
  CIccStructCreator::GetStructSigName(name, m_sigStructType);

  sDescription += "BEGIN STRUCT \"";
  sDescription += name + "\"\n";

  if (m_pStruct) {
    m_pStruct->Describe(sDescription, nVerboseness);
  }
  else {
    IIccStruct *pStruct = CIccStructCreator::CreateStruct(m_sigStructType, this);
    if (pStruct) {
      pStruct->Describe(sDescription, nVerboseness);
      delete pStruct;
    }
    else {
      CIccStructUnknown structHandler(this);

      structHandler.Describe(sDescription, nVerboseness);
    }
  }
  sDescription += "END STRUCT \"";
  sDescription += name + "\"\n";
}


/**
 ******************************************************************************
 * Name: CIccTagStruct::Read
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
bool CIccTagStruct::Read(icUInt32Number size, CIccIO *pIO)
{
  // Bound recursion depth across the array<->struct composite Read paths
  // (see CompositeDepthGuard above): a struct element may be another struct
  // or array, so LoadElem -> pTag->Read can re-enter here unboundedly.
  CompositeDepthGuard depthGuard;
  if (depthGuard.TooDeep())
    return false;

  icTagTypeSignature sig;

  m_tagSize = size;
  
  icUInt32Number headerSize = sizeof(icTagTypeSignature) + 
    sizeof(icUInt32Number) + 
    sizeof(icStructSignature) +
    sizeof(icUInt32Number);

  if (headerSize > size)
    return false;

  if (!pIO)
    return false;

  Cleanup();

  m_tagStart = (icUInt32Number) pIO->Tell();
  
  // Make sure the tag size is somewhat reasonable
  // NOTE - ccox - it would be nice to cache the file length instead of calculating it per tag
  if (size > pIO->GetLength())
    return false;

  if (!pIO->Read32(&sig))
    return false;

  if (!pIO->Read32(&m_nReserved))
    return false;

  icStructSignature sigStructType;

  if (!pIO->Read32(&sigStructType))
    return false;

  SetTagStructType(sigStructType);

  icUInt32Number count, i;
  IccTagEntry TagEntry;

  TagEntry.pTag = NULL;

  if (!pIO->Read32(&count))
    return false;

  if (headerSize + (icUInt64Number)count*sizeof(icUInt32Number)*3 > size)
    return false;

  //Read TagDir
  for (i=0; i<count; i++) {
    if (!pIO->Read32(&TagEntry.TagInfo.sig) ||
        !pIO->Read32(&TagEntry.TagInfo.offset) ||
        !pIO->Read32(&TagEntry.TagInfo.size)) {
      return false;
    }
    m_ElemEntries->push_back(TagEntry);
  }

  CIccTagOffsets offsets(*m_ElemEntries);
  CIccTagReadBudget budget(size);
  std::map<CIccTag*, icUInt64Number> work;
  for (auto &entry : *m_ElemEntries) {
    if (entry.pTag) { // shared with an entry before this one
      if (!CIccTagReadBudget::Repeat(work[entry.pTag])) {
        Cleanup();
        return false;
      }
      continue;
    }

    const icUInt64Number nWork = CIccTagReadBudget::GetWork();
    if (!budget.Add(entry.TagInfo.size) || !LoadElem(&entry, pIO, offsets)) {
      Cleanup();
      return false;
    }
    CIccTagReadBudget::AddWork(CIccTagReadBudget::Work(entry.TagInfo.size));
    work[entry.pTag] = CIccTagReadBudget::GetWork() - nWork;
  }

  return true;
}

/**
 ******************************************************************************
 * Name: CIccTagStruct::Write
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
bool CIccTagStruct::Write(CIccIO *pIO)
{
  icTagTypeSignature sig = GetType();

  if (!pIO)
    return false;

  m_tagStart = (icUInt32Number) pIO->Tell();

  if (!pIO->Write32(&sig))
    return false;

  if (!pIO->Write32(&m_nReserved))
    return false;

  if (!pIO->Write32(&m_sigStructType))
    return false;

  TagEntryList::iterator i;
  icUInt32Number count;

  for (count=0, i=m_ElemEntries->begin(); i!= m_ElemEntries->end(); i++) {
    if (i->pTag)
      count++;
  }

  pIO->Write32(&count);

  size_t dirpos = pIO->Tell();

  //Write Unintialized TagDir
  for (i=m_ElemEntries->begin(); i!= m_ElemEntries->end(); i++) {
    if (i->pTag) {
      i->TagInfo.offset = 0;
      i->TagInfo.size = 0;

      pIO->Write32(&i->TagInfo.sig);
      pIO->Write32(&i->TagInfo.offset);
      pIO->Write32(&i->TagInfo.size);
    }
  }

  // The first entry that holds each tag, which the others share
  std::map<const CIccTag*, const IccTagEntry*> first;

  //Write Tags
  for (i=m_ElemEntries->begin(); i!= m_ElemEntries->end(); i++) {
    if (i->pTag) {
      const IccTagEntry *pFirst = first.emplace(i->pTag, &*i).first->second;

      if (pFirst == &*i) {
        i->TagInfo.offset = (icUInt32Number) pIO->GetLength();
        i->pTag->Write(pIO);
        i->TagInfo.size = (icUInt32Number)( pIO->GetLength() - i->TagInfo.offset);
        i->TagInfo.offset -= m_tagStart;

        pIO->Align32();
      }
      else {
        i->TagInfo.offset = pFirst->TagInfo.offset;
        i->TagInfo.size = pFirst->TagInfo.size;
      }
    }
  }
  size_t epos = pIO->Tell();

  pIO->Seek(dirpos, icSeekSet);

  //Write TagDir with offsets and sizes
  for (i=m_ElemEntries->begin(); i!= m_ElemEntries->end(); i++) {
    if (i->pTag) {
      pIO->Write32(&i->TagInfo.sig);
      pIO->Write32(&i->TagInfo.offset);
      pIO->Write32(&i->TagInfo.size);
    }
  }

  pIO->Seek(epos, icSeekSet);


  return true;
}


/**
 ******************************************************************************
 * Name: CIccTagStruct::Validate
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
icValidateStatus CIccTagStruct::Validate(std::string sigPath, std::string &sReport,
                                           const CIccProfile* pProfile /*=NULL*/) const
{ 
  icValidateStatus rv = CIccTag::Validate(sigPath, sReport, pProfile);

  CIccInfo Info;
  std::string sSigPathName = Info.GetSigPathName(sigPath);

  // Validation recurses through nested composites as Read() does, but a struct
  // built in memory (by the JSON reader, for one) never passed Read()'s depth
  // cap (#3086).
  CompositeDepthGuard depthGuard;
  if (depthGuard.TooDeep()) {
    sReport += icMsgValidateCriticalError;
    sReport += sSigPathName;
    sReport += " - Tag struct nesting is too deep to validate.\n";
    return icMaxStatus(rv, icValidateCriticalError);
  }

  // Check for duplicate tags
  if (!AreElemsUnique()) {
    sReport += icMsgValidateWarning;
    sReport += sSigPathName;
    sReport += " - There are duplicate elements.\n";
    rv =icMaxStatus(rv, icValidateWarning);
  }

  if (m_pStruct) {  //Should call GetStructHandler before validate to get 
    rv = icMaxStatus(rv, m_pStruct->Validate(sigPath, sReport, pProfile));
  }
  else {
    sReport += "Unknown tag struct type - Validating struct sub-tags\n";
    rv = icMaxStatus(rv, icValidateWarning);

    // Per Tag tests
    CIccSharedTagCheck shared(sigPath);
    TagEntryList::iterator i;
    for (i = m_ElemEntries->begin(); i != m_ElemEntries->end(); i++) {
      if (shared.IsNew(i->pTag, i->TagInfo.sig, sReport))
        rv = icMaxStatus(rv, i->pTag->Validate(sigPath + icGetSigPath(i->TagInfo.sig), sReport, pProfile));
    }
  }

  return rv;
}

/**
 ***************************************************************************
 * Name: CIccTagStruct::Cleanup
 * 
 * Purpose: Detach from a pending IO object
 ***************************************************************************
 */
void CIccTagStruct::Cleanup()
{
  TagPtrList::iterator i;

  for (i=m_ElemVals->begin(); i!=m_ElemVals->end(); i++) {
    if (i->ptr) {
      i->ptr->SetParentObject(nullptr);
      delete i->ptr;
    }
  }
  m_ElemEntries->clear();
  m_ElemVals->clear();

  delete m_pStruct;
  m_pStruct = NULL;
  m_sigStructType = icSigUndefinedStruct;
}

/**
 ****************************************************************************
 * Name: CIccTagStruct::GetElem
 * 
 * Purpose: Get a tag entry with a given signature
 * 
 * Args: 
 *  sig - signature id to find in tag structure
 * 
 * Return: 
 *  Pointer to desired tag struct entry, or NULL if not found.
 *****************************************************************************
 */
IccTagEntry* CIccTagStruct::GetElem(icSignature sig) const
{
  TagEntryList::const_iterator i;

  for (i=m_ElemEntries->begin(); i!=m_ElemEntries->end(); i++) {
    if (i->TagInfo.sig==sig)
      return (IccTagEntry*)&(i->TagInfo);
  }

  return NULL;
}


/**
 ******************************************************************************
 * Name: CIccTagStruct::AreElemsUnique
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
bool CIccTagStruct::AreElemsUnique() const
{
  std::set<icTagSignature> sigs;

  for (const auto &entry : *m_ElemEntries) {
    if (!sigs.insert(entry.TagInfo.sig).second)
      return false;
  }

  return true;
}


/**
******************************************************************************
* Name: CIccTagStruct::GetElem
* 
* Purpose: Finds the first tag entry that points to the indicated tag object
* 
* Args: 
*  pTag - pointer to tag object desired to be found
* 
* Return: 
*  pointer to first tag struct entry that points to the desired tag object,
*  or NULL if tag object is not pointed to by any tag struct entries.
*******************************************************************************
*/
IccTagEntry* CIccTagStruct::GetElem(CIccTag *pTag) const
{
  TagEntryList::const_iterator i;

  for (i=m_ElemEntries->begin(); i!=m_ElemEntries->end(); i++) {
    if (i->pTag==pTag)
      return (IccTagEntry*)&(i->TagInfo);
  }

  return NULL;
}


/**
 ******************************************************************************
 * Name: CIccTagStruct::FindElem
 * 
 * Purpose: Finds the tag object associated with the struct entry with the
 *  given signature. 
 * 
 * Args: 
 *  sig - element signature to find
 * 
 * Return: 
 *  The desired tag object, or NULL if unable to find in the struct
 *******************************************************************************
 */
CIccTag* CIccTagStruct::FindElem(icSignature sig)
{
  IccTagEntry *pEntry = GetElem(sig);

  if (pEntry) {
    return pEntry->pTag;
  }

  return NULL;
}

/**
******************************************************************************
* Name: CIccTagStruct::FindElemOfType
* 
* Purpose: Finds the tag object associated with the struct entry with the
*  given signature that has a specific tag type. 
* 
* Args: 
*  sig - element signature to find
*  sigType - signature of desired tag type
* 
* Return: 
*  The desired tag object, or NULL if unable to find in the struct
*******************************************************************************
*/
CIccTag* CIccTagStruct::FindElemOfType(icSignature sig, icTagTypeSignature sigType)
{
  IccTagEntry *pEntry = GetElem(sig);

  if (pEntry && pEntry->pTag && pEntry->pTag->GetType()==sigType) {
    return pEntry->pTag;
  }

  return NULL;
}


/**
******************************************************************************
* Name: CIccTagStruct::GetElemNumberValue
* 
* Purpose: Returns the number value associated with the first entry of a
*  CIccTagNumberArray based tag with the given signature. 
* 
* Args: 
*  sig - subtag signature to find
*  defaultValue - value to use if the tag cannot be found, or is not a number tag
* 
* Return: 
*  The tags value or defaultValue if unable to find subtag in the struct or if the
*  subtag is not a CIccTagNumberArray based tag.
*******************************************************************************
*/
icFloatNumber CIccTagStruct::GetElemNumberValue(icSignature sig, icFloatNumber defaultValue/* =0 */)
{
  CIccTag *pTag = FindElem(sig);

  if (!pTag || !pTag->IsNumArrayType())
    return defaultValue;

  CIccTagNumArray *pNumArray = (CIccTagNumArray*)pTag;
  icFloatNumber rv = defaultValue;

  pNumArray->GetValues(&rv, 0, 1);

  return rv;
}

/**
 ******************************************************************************
 * Name: CIccTagStruct::AttachTag
 * 
 * Purpose: Assign a tag object to a directory entry in the profile.  This
 *  will assume ownership of the tag object.
 * 
 * Args: 
 *  sig - signature of tag 'name' to use to assign tag object with,
 *  pTag - pointer to tag object to attach to profile.
 * 
 * Return: 
 *  true = tag assigned to profile,
 *  false - tag not assigned to profile (tag already exists).  
 *******************************************************************************
 */
bool CIccTagStruct::AttachElem(icSignature sig, CIccTag *pTag)
{
  IccTagEntry *pEntry = GetElem(sig);

  if (pEntry) {
    if (pEntry->pTag == pTag)
      return true;

    return false;
  }

  IccTagEntry Entry;
  Entry.TagInfo.sig = (icTagSignature)sig;
  Entry.TagInfo.offset = 0;
  Entry.TagInfo.size = 0;
  Entry.pTag = pTag;

  m_ElemEntries->push_back(Entry);

  TagPtrList::iterator i;

  for (i=m_ElemVals->begin(); i!=m_ElemVals->end(); i++)
    if (i->ptr == pTag)
      break;

  if (i==m_ElemVals->end()) {
    IccTagPtr TagPtr;
    TagPtr.ptr = pTag;
    m_ElemVals->push_back(TagPtr);
    pTag->SetParentObject(this);
  }

  return true;
}


/**
 ******************************************************************************
 * Name: CIccTagStruct::DeleteSubTag
 * 
 * Purpose: Delete tag directory entry with given signature.  If no other tag
 *  directory entries use the tag object, the tag object will also be deleted.
 * 
 * Args: 
 *  sig - signature of tag directory entry to remove
 * 
 * Return: 
 *  true - desired tag directory entry was found and deleted,
 *  false - desired tag directory entry was not found
 *******************************************************************************
 */
bool CIccTagStruct::DeleteElem(icSignature sig)
{
  TagEntryList::iterator i;

  for (i=m_ElemEntries->begin(); i!=m_ElemEntries->end(); i++) {
    if (i->TagInfo.sig==sig)
      break;
  }
  if (i!=m_ElemEntries->end()) {
    CIccTag *pTag = i->pTag;
    m_ElemEntries->erase(i);

    if (!GetElem(pTag)) {
      DetachElem(pTag);
      delete pTag;
    }
    return true;
  }

  return false;
}


/**
 ******************************************************************************
 * Name: CIccTagStruct::LoadSubTag
 * 
 * Purpose: This will load from the indicated IO object and associate a tag
 *  object to a tag directory entry.  Nothing happens if tag directory entry
 *  is associated with a tag object.
 * 
 * Args: 
 *  pTagEntry - pointer to tag directory entry,
 *  pIO - pointer to IO object to read tag object data from,
 *  offsets - finds the entries with the offset of pTagEntry, which share its tag
 * 
 * Return: 
 *  true - tag directory object associated with tag directory entry,
 *  false - failure
 *******************************************************************************
 */
bool CIccTagStruct::LoadElem(IccTagEntry *pTagEntry, CIccIO *pIO, CIccTagOffsets &offsets)
{
  if (!pTagEntry)
    return false;

  if (pTagEntry->pTag)
    return true;

  icUInt32Number headerSize = sizeof(icTagTypeSignature) + 
    sizeof(icUInt32Number) + 
    sizeof(icUInt32Number);

  // make sure we avoid 32 bit overflow when calculating the size to be read
  size_t temp = pTagEntry->TagInfo.offset + (size_t)pTagEntry->TagInfo.size;
  if (pTagEntry->TagInfo.offset < headerSize ||
      !pTagEntry->TagInfo.size ||
      temp > (size_t)m_tagSize) {
    return false;
  }

  icTagTypeSignature sigType;

  icUInt32Number offset = pTagEntry->TagInfo.offset + m_tagStart;

  //First we need to get the tag type to create the right kind of tag
  if (pIO->Seek(offset, icSeekSet)!=offset)
    return false;

  if (!pIO->Read32(&sigType))
    return false;

  CIccTag *pTag = CIccTag::Create(sigType);

  if (!pTag)
    return false;

  //Now seek back to where the tag starts so the created tag object can read
  //in its data.
  //First we need to get the tag type to create the right kind of tag
  if (pIO->Seek(offset, icSeekSet)!=offset) {
    delete pTag;
    return false;
  }

  if (!pTag->Read(pTagEntry->TagInfo.size, pIO)) {
    delete pTag;
    return false;
  }

  pTagEntry->pTag = pTag;

  IccTagPtr TagPtr;

  TagPtr.ptr = pTag;

  m_ElemVals->push_back(TagPtr);
  pTag->SetParentObject(this);

  offsets.SetTag(pTagEntry->TagInfo.offset, pTag);

  return true;
}


/**
 ******************************************************************************
 * Name: CIccTagStruct::DetachSubTag
 * 
 * Purpose: Remove association of a tag object from all tag directory entries.
 *  Associated tag directory entries will be removed from the tag directory.
 *  The tag object is NOT deleted from memory, but is considered to be
 *  no longer associated with the CIccTagStruct object.  The caller assumes
 *  ownership of the tag object.
 * 
 * Args: 
 *  pTag - pointer to tag object unassociated with the profile object
 * 
 * Return: 
 *  true - tag object found and unassociated with profile object,
 *  false - tag object not found
 *******************************************************************************
 */
bool CIccTagStruct::DetachElem(CIccTag *pTag)
{
  if (!pTag)
    return false;
  
  TagPtrList::iterator i;

  for (i=m_ElemVals->begin(); i!=m_ElemVals->end(); i++) {
    if (i->ptr == pTag)
      break;
  }

  if (i==m_ElemVals->end())
    return false;

  m_ElemVals->erase(i);

  TagEntryList::iterator j;
  for (j=m_ElemEntries->begin(); j!=m_ElemEntries->end();) {
    if (j->pTag == pTag) {
      j=m_ElemEntries->erase(j);
    }
    else
      j++;
  }
  return true;
}


/**
****************************************************************************
* Name: CIccTagStruct::GetStructHandler
* 
* Purpose: Get struct object handler
* 
* Args: 
* 
* Return: 
*  Pointer to a IIccStruct object handler for the associated struct type
*****************************************************************************
*/
IIccStruct* CIccTagStruct::GetStructHandler()
{
  if (!m_pStruct) {

    m_pStruct = CIccStructCreator::CreateStruct(m_sigStructType, this);
  }
  return m_pStruct;
}


/**
******************************************************************************
* Name: CIccTagArray::CIccTagArray
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
CIccTagArray::CIccTagArray()
{
  m_TagVals = NULL;
  m_nSize = 0;
  m_pArray = NULL;
  m_sigArrayType = icSigUnknownArray;
}

/**
******************************************************************************
* Name: CIccTagArray::CIccTagArray
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
CIccTagArray::CIccTagArray(icArraySignature sigArrayType/* =icSigUndefinedArray */)
{
  m_TagVals = NULL;
  m_nSize = 0;

  m_pArray = NULL;
  SetTagArrayType(sigArrayType);
}

/**
******************************************************************************
* Name: CIccTagArray::CIccTagArray
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
CIccTagArray::CIccTagArray(const CIccTagArray &tagAry)
{
  m_TagVals = NULL;
  m_nSize = 0;
  // CWE-400/CWE-834: a well-formed source satisfies m_nSize == allocated
  // (m_TagVals), with m_nSize bounded by Read()'s 2^20 entry cap and matched
  // by SetSize(). Clamp the copy to the same explicit upper limit Describe()
  // and Cleanup() use, and walk the clamped local rather than the field, so a
  // corrupted source count can't drive an unbounded allocation/copy here. Real
  // arrays (<= 2^20 from Read) are always below this bound and never clamped.
  const icUInt32Number nMaxArrayEntries = 0xffffff;
  icUInt32Number nCopy = (tagAry.m_nSize > nMaxArrayEntries) ? nMaxArrayEntries : tagAry.m_nSize;
  if (nCopy) {
    m_TagVals = new IccTagPtr[nCopy];

    icUInt32Number i;
    for (i=0; i<nCopy; i++) {
      if (tagAry.m_TagVals[i].ptr)
        m_TagVals[i].ptr = tagAry.m_TagVals[i].ptr->NewCopy();
      else
        m_TagVals[i].ptr = NULL;
    }
    m_nSize = nCopy;
  }
  m_sigArrayType = tagAry.m_sigArrayType;

  if (tagAry.m_pArray)
    m_pArray = tagAry.m_pArray->NewCopy(this);
  else
    m_pArray = NULL;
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
CIccTagArray &CIccTagArray::operator=(const CIccTagArray &tagAry)
{
  if (&tagAry == this)
    return *this;

  Cleanup();

  m_TagVals = NULL;
  m_nSize = 0;
  // CWE-400/CWE-834: mirror the copy-constructor guard above - clamp the copy
  // to the same explicit upper limit Describe()/Cleanup() use and walk the
  // clamped local rather than the field, so a corrupted source count can't
  // drive an unbounded allocation/copy. Real arrays (<= 2^20 from Read) never
  // reach this bound.
  const icUInt32Number nMaxArrayEntries = 0xffffff;
  icUInt32Number nCopy = (tagAry.m_nSize > nMaxArrayEntries) ? nMaxArrayEntries : tagAry.m_nSize;
  if (nCopy) {
    m_TagVals = new IccTagPtr[nCopy];

    icUInt32Number i;
    for (i=0; i<nCopy; i++) {
      if (tagAry.m_TagVals[i].ptr)
        m_TagVals[i].ptr = tagAry.m_TagVals[i].ptr->NewCopy();
      else
        m_TagVals[i].ptr = NULL;
    }
    m_nSize = nCopy;
  }

  m_sigArrayType = tagAry.m_sigArrayType;

  if (tagAry.m_pArray)
    m_pArray = tagAry.m_pArray->NewCopy(this);
  else
    m_pArray = NULL;

  return *this;
}

/**
******************************************************************************
* Name: CIccTagArray::~CIccTagArray
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
CIccTagArray::~CIccTagArray()
{
  Cleanup();
}


/**
******************************************************************************
* Name: CIccTagArray::~SetTagArrayType
*
* Purpose:
*   Set the signature of the tag array type.  This also sets the m_pArray
*   to allow array type specific handling to be utilized.
*
* Args:
*   sig - signature of array type
*
* Return:
*   true if sig is a recognized array type, false otherwise
******************************************************************************/
bool CIccTagArray::SetTagArrayType(icArraySignature sig)
{
  delete m_pArray;

  m_sigArrayType = sig;
  m_pArray = CIccArrayCreator::CreateArray(m_sigArrayType, this);

  return (m_pArray != NULL) || (m_sigArrayType == icSigUtf8TextTypeArray);
}


/**
******************************************************************************
* Name: CIccTagArray::AreAllOftype
* 
* Purpose: 
*   checks if all array elements have type signature sigTagType
* Args: 
*   sigTagType
* Return: 
*   true if all elements are of type sigTagType, false otherwise
******************************************************************************/
bool CIccTagArray::AreAllOfType(icTagTypeSignature sigTagType)
{
  icUInt32Number i;
  for (i=0; i<m_nSize; i++) {
    CIccTag *pTag = GetIndex(i);
    if (!pTag || pTag->GetType()!=sigTagType)
      return false;
  }

  return true;
}


/**
******************************************************************************
* Name: CIccTagArray::Describe
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
void CIccTagArray::Describe(std::string &sDescription, int nVerboseness)
{
  std::string name;
  const size_t bufSize = 128;
  icChar buf[bufSize];
  CIccInfo info;

 // IIccArray *pArrayObj = GetArrayHandler();       // unused, appears to be a memory leak
  CIccArrayCreator::GetArraySigName(name, m_sigArrayType);

  sDescription += "BEGIN TAG_ARRAY \"";
  sDescription += name;
  sDescription += "\"\n\n";

  icUInt32Number i;

  // CWE-400/CWE-834: Read() bounds m_nSize by the tag byte size (count*sizeof
  // (icPositionNumber) <= size) and SetSize() allocates m_TagVals to match; assert
  // an explicit upper limit so the describe walk can't run unbounded.
  const icUInt32Number nMaxArrayEntries = 0xffffff;
  if (m_nSize > nMaxArrayEntries)
    return;

  std::map<CIccTag*, icUInt32Number> described;
  for (i=0; i<m_nSize; i++) {
    if (i)
      sDescription += "\n";
    snprintf(buf, bufSize, "BEGIN INDEX[%u]\n", (unsigned int) i);
    sDescription +=  buf;
    
    if (m_TagVals[i].ptr) {
      // Entries may share a tag, which is described once, as in a curve set.
      const icUInt32Number nFirst = described.emplace(m_TagVals[i].ptr, i).first->second;
      if (nFirst < i) {
        snprintf(buf, bufSize, "Same as INDEX[%u]\n", (unsigned int) nFirst);
        sDescription += buf;
      }
      else {
        m_TagVals[i].ptr->Describe(sDescription, nVerboseness);
      }
    }
    snprintf(buf, bufSize, "END INDEX[%u]\n", (unsigned int) i);
    sDescription += buf;
  }

  sDescription += "\n";
  sDescription += "END TAG_ARRAY \"";
  sDescription += name;
  sDescription += "\"\n";
}


/**
******************************************************************************
* Name: CIccTagArray::Read
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
bool CIccTagArray::Read(icUInt32Number size, CIccIO *pIO)
{
  // Bound recursion depth across the array<->struct composite Read paths
  // (see CompositeDepthGuard above): an array element may be another array
  // or struct, so the CreateTag + pTag->Read loop below can re-enter here
  // unboundedly on a deeply-nested tagArrayType chain.
  CompositeDepthGuard depthGuard;
  if (depthGuard.TooDeep())
    return false;

  icTagTypeSignature sig;

  // ICC.2:2023 Table 72: type, reserved, array identifier and count.
  const icUInt32Number headerSize = sizeof(icTagTypeSignature) +
    sizeof(icUInt32Number) + sizeof(icArraySignature) + sizeof(icUInt32Number);

  if (headerSize > size)
    return false;

  if (!pIO) {
    return false;
  }

  Cleanup();

  size_t nTagStart = pIO->Tell();

  if (!pIO->Read32(&sig))
    return false;

  icArraySignature sigArrayType;

  if (!pIO->Read32(&m_nReserved) ||
      !pIO->Read32(&sigArrayType))
    return false;

  SetTagArrayType(sigArrayType);

  icUInt32Number count, i;

  if (!pIO->Read32(&count))
    return false;

  // 64-bit widened bounds check so attacker-controlled `count` can't
  // wrap the multiplication on wasm32 (size_t == u32) and bypass the
  // guard before `new icPositionNumber[count]` is attempted. Mirror
  // the u64 pattern already in CIccTagStruct::Read above.
  static const icUInt32Number kMaxArrayEntries = 0x100000;  // 2^20
  if (count > kMaxArrayEntries)
    return false;
  icUInt64Number tableBytes =
      static_cast<icUInt64Number>(count) * sizeof(icPositionNumber);
  if (static_cast<icUInt64Number>(headerSize) + tableBytes > size)
    return false;

  if (count) {
    icPositionNumber *tagPos = new (std::nothrow) icPositionNumber[count];
    if (!tagPos)
      return false;

    if (!SetSize(count)) {
      delete[] tagPos;
      return false;
    }

    for (i=0; i<count; i++) {
      if (!pIO->Read32(&tagPos[i].offset) ||
          !pIO->Read32(&tagPos[i].size)) {
        delete [] tagPos;
        return false;
      }
    }

    // The first entry at each offset, which the others share, and the work it takes
    struct First { icUInt32Number nIndex; icUInt64Number nWork; };
    std::map<icUInt32Number, First> first;
    CIccTagReadBudget budget(size);

    for (i=0; i<count; i++) {
      // Write() represents an empty slot with two zeroes. A partial
      // position must not be silently converted into an empty slot.
      if (!tagPos[i].offset && !tagPos[i].size) {
        m_TagVals[i].ptr = NULL;
        continue;
      }
      if (!tagPos[i].offset || !tagPos[i].size) {
        delete [] tagPos;
        return false;
      }

      First &shared = first.emplace(tagPos[i].offset, First{i, 0}).first->second;

      if (shared.nIndex<i) {
        if (!CIccTagReadBudget::Repeat(shared.nWork)) {
          delete [] tagPos;
          return false;
        }
        m_TagVals[i].ptr = m_TagVals[shared.nIndex].ptr;
      }
      else {
        if (tagPos[i].size > size || tagPos[i].offset > size - tagPos[i].size ||
            !budget.Add(tagPos[i].size)) {
          delete [] tagPos;
          return false;
        }
        pIO->Seek(nTagStart + tagPos[i].offset, icSeekSet);

        icTagTypeSignature tagSig;
        if (!pIO->Read32(&tagSig)) {
          delete [] tagPos;
          return false;
        }
        pIO->Seek(nTagStart + tagPos[i].offset, icSeekSet);

        CIccTag *pTag = CIccTagCreator::CreateTag(tagSig);
        if (pTag) {
          const icUInt64Number nWork = CIccTagReadBudget::GetWork();
          if (!pTag->Read(tagPos[i].size, pIO)) {
            delete pTag;
            delete [] tagPos;
            return false;
          }
          CIccTagReadBudget::AddWork(CIccTagReadBudget::Work(tagPos[i].size));
          shared.nWork = CIccTagReadBudget::GetWork() - nWork;
          m_TagVals[i].ptr = pTag;
        }
        else {
          delete [] tagPos;
          return false;
        }
      }
    }

    delete [] tagPos;
  }  

  return true;
}

/**
******************************************************************************
* Name: CIccTagArray::Write
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
bool CIccTagArray::Write(CIccIO *pIO)
{
  icTagTypeSignature sig = GetType();

  if (!pIO)
    return false;

  size_t nTagStart = pIO->Tell();

  if (!pIO->Write32(&sig))
    return false;

  if (!pIO->Write32(&m_nReserved))
    return false;

  if (!pIO->Write32(&m_sigArrayType))
    return false;

  if (!pIO->Write32(&m_nSize))
    return false;

  if (m_nSize) {
    icUInt32Number i, j;

    size_t pos = pIO->Tell();

    //Write Unintialized TagPosition block
    icUInt32Number zero = 0;
    for (i=0; i<m_nSize; i++) {
      if (!pIO->Write32(&zero) || !pIO->Write32(&zero))
        return false;
    }
    icPositionNumber *tagPos = new (std::nothrow) icPositionNumber[m_nSize];
    if (!tagPos)
      return false;

    // The first entry that holds each tag, which the others share
    std::map<const CIccTag*, icUInt32Number> first;

    //Write Tags
    for (i=0; i<m_nSize; i++) {
      if (m_TagVals[i].ptr) {
        j = first.emplace(m_TagVals[i].ptr, i).first->second;

        if (j<i) {
          tagPos[i].offset = tagPos[j].offset;
          tagPos[i].size = tagPos[j].size;
        }
        else {
          tagPos[i].offset = (icUInt32Number)(pIO->Tell() - nTagStart);
          if (!m_TagVals[i].ptr->Write(pIO)) {
            delete [] tagPos;
            return false;
          }
          tagPos[i].size = (icUInt32Number)( pIO->Tell() - nTagStart - tagPos[i].offset );
          pIO->Align32();
        }
      }
      else {
        tagPos[i].offset = 0;
        tagPos[i].size = 0;
      }
    }
    size_t endPos = pIO->Tell();

    //Update TagPosition block
    pIO->Seek(pos, icSeekSet);
    for (i=0; i<m_nSize; i++) {
      if (!pIO->Write32(&tagPos[i].offset) ||
          !pIO->Write32(&tagPos[i].size)) {
          delete [] tagPos;
          return false;
      }
    }
    delete[] tagPos;
    pIO->Seek(endPos, icSeekSet);
  }

  return true;
}


/**
 ****************************************************************************
 * Name: CIccTagArray::SetSize
 * 
 * Purpose: Sets the size of the tag array.
 * 
 * Args: 
 *  nSize - number of tag entries,
 *****************************************************************************
 */
bool CIccTagArray::SetSize(icUInt32Number nSize)
{
  if (!m_nSize) {
    m_TagVals = new (std::nothrow) IccTagPtr[nSize];
    if (!m_TagVals) {
      m_nSize = 0;
      return false;
    }
    memset(m_TagVals, 0, nSize*sizeof(IccTagPtr));
  }
  else {
    if (nSize<=m_nSize)
      return true;
      
    // We need to grow the array, and keep the existing values.
    // This would be much easier with a std::vector
    auto oldArray = m_TagVals;
    m_TagVals = new (std::nothrow) IccTagPtr[nSize];
    if (!m_TagVals) {
      delete[] oldArray;
      m_nSize = 0;
      return false;
    }
    // copy old values
    memcpy( m_TagVals, oldArray, m_nSize*sizeof(IccTagPtr) );
    // zero newly added values
    memset( &m_TagVals[m_nSize], 0, (nSize-m_nSize)*sizeof(IccTagPtr) );
    // delete old array (does NOT delete values)
    delete[] oldArray;
  }
  m_nSize = nSize;
  return true;
}


/**
******************************************************************************
* Name: CIccTagArray::Validate
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
icValidateStatus CIccTagArray::Validate(std::string sigPath, std::string &sReport,
                                         const CIccProfile* pProfile /*=NULL*/) const
{ 
  icValidateStatus rv = CIccTag::Validate(sigPath, sReport, pProfile);

  CIccInfo Info;
  std::string sigAryPath = sigPath + icGetSigPath(m_sigArrayType);

  // See CIccTagStruct::Validate() (#3086).
  CompositeDepthGuard depthGuard;
  if (depthGuard.TooDeep()) {
    sReport += icMsgValidateCriticalError;
    sReport += Info.GetSigPathName(sigPath);
    sReport += " - Tag array nesting is too deep to validate.\n";
    return icMaxStatus(rv, icValidateCriticalError);
  }

  // CWE-400/CWE-834: m_nSize is bounded by Read()'s 2^20 entry cap and matched
  // by SetSize(), but assert the same explicit upper limit Describe()/Cleanup()
  // use before the element-validation walks below, so a corrupted count can't
  // drive them unbounded. A count this large only arises from corruption (Read
  // caps well below it), so report it as a critical error rather than walking.
  const icUInt32Number nMaxArrayEntries = 0xffffff;
  if (m_nSize > nMaxArrayEntries) {
    sReport += icMsgValidateCriticalError;
    sReport += Info.GetSigPathName(sigPath);
    sReport += " - Tag array entry count exceeds sane maximum.\n";
    return icMaxStatus(rv, icValidateCriticalError);
  }

  if (m_pArray) {  //Should call GetArrayHandler before validate to get
    rv = icMaxStatus(rv, m_pArray->Validate(sigPath, sReport, pProfile));
  }
  else if (m_sigArrayType==icSigUtf8TextTypeArray) { //UTF8 text arrays are known
    //Check # of channels 
    if (icGetFirstSigPathSig(sigPath) == icSigMultiplexTypeArrayTag && 
        pProfile &&
        m_nSize != icGetMultiplexColorSpaceSamples(pProfile->m_Header.mcs)) {
      std::string sSigPathName = Info.GetSigPathName(sigPath);

      sReport += icMsgValidateCriticalError;
      sReport += sSigPathName;
      sReport += " - Number of multiplex channel names does not match MCS in header.\n";
      rv = icMaxStatus(rv, icValidateCriticalError);
    }
    icUInt32Number i;
    std::set<CIccTag*> checked; // entries may share a tag
    for (i=0; i<m_nSize; i++) {
      // Read() preserves an empty (0, 0) position as a null pointer.
      if (m_TagVals[i].ptr) {
        // #1726: every element of a utf8TextTypeArray must itself be a utf8Type
        // text tag. This is kept strict (utf8Type only, not the zip-compressed
        // zut8Type) to agree with the MCS runtime: CIccPcsXform::Connect requires
        // AreAllOfType(icSigUtf8TextType) and casts each entry to CIccTagUtf8Text
        // (IccCmm.cpp), so an array we declared conformant while carrying a zut8Type
        // element could never actually form an MCS link. Flag a wrong element type,
        // reporting the offending index, before recursing into its own Validate.
        icTagTypeSignature elemType = m_TagVals[i].ptr->GetType();
        if (elemType != icSigUtf8TextType) {
          char buf[128];
          snprintf(buf, sizeof(buf),
                   " - UTF-8 text array element at index %u is not a utf8Type text tag.\n",
                   (unsigned int)i);
          sReport += icMsgValidateCriticalError;
          sReport += Info.GetSigPathName(sigPath);
          sReport += buf;
          rv = icMaxStatus(rv, icValidateCriticalError);
        }
        if (checked.insert(m_TagVals[i].ptr).second)
          rv = icMaxStatus(rv, m_TagVals[i].ptr->Validate(sigAryPath, sReport, pProfile));
      }
    }
  }
  else {
    icUInt32Number i;
    std::set<CIccTag*> checked;
    sReport += "Unknown tag array type - Validating array sub-tags\n";
    rv = icMaxStatus(rv, icValidateWarning);

    for (i=0; i<m_nSize; i++) {
      // Skip empty slots as in the UTF-8 branch above.
      if (m_TagVals[i].ptr && checked.insert(m_TagVals[i].ptr).second)
        rv = icMaxStatus(rv, m_TagVals[i].ptr->Validate(sigAryPath, sReport, pProfile));
    }
  }

  return rv;
}

/**
***************************************************************************
* Name: CIccTagArray::Cleanup
* 
* Purpose: Detach from a pending IO object
***************************************************************************
*/
void CIccTagArray::Cleanup()
{
  icUInt32Number i;
  CIccTag* pTag;

  // CWE-400/CWE-834: m_TagVals is allocated to m_nSize by SetSize() (count bounded
  // by the tag byte size in Read); clamp the cleanup walks to that bound so a
  // corrupted count can't drive an unbounded or out-of-range walk.
  const icUInt32Number nMaxArrayEntries = 0xffffff;
  icUInt32Number nSize = (m_nSize > nMaxArrayEntries) ? nMaxArrayEntries : m_nSize;

  // Sorting puts the entries that share a tag next to each other.
  if (m_TagVals)
    std::sort(m_TagVals, m_TagVals + nSize, [](const IccTagPtr &a, const IccTagPtr &b) {
      return std::less<CIccTag*>()(a.ptr, b.ptr);
    });

  for (i=0; i<nSize; i++) {
    pTag = m_TagVals[i].ptr;
    if (pTag && (i+1 == nSize || m_TagVals[i+1].ptr != pTag)) {
      pTag->SetParentObject(nullptr);
      delete pTag;
    }
  }

  delete[] m_TagVals;
  m_TagVals = nullptr;

  m_nSize = 0;

  delete m_pArray;
  m_pArray = NULL;
  m_sigArrayType = icSigUndefinedArray;
}

/**
****************************************************************************
* Name: CIccTagArray::GetIndex
* 
* Purpose: Get a tag entry with a given index
* 
* Args: 
*  nIndex - index of tag in array
* 
* Return: 
*  Pointer to desired tag entry, or NULL if not found.
*****************************************************************************
*/
CIccTag* CIccTagArray::GetIndex(icUInt32Number nIndex) const
{
  // Two bugs: `>` should be `>=` (reads one past array), and m_TagVals
  // can be NULL when SetSize(0) was never called (Read guards SetSize
  // behind `if (count)` at ~line 1262; zero-length array leaves the
  // pointer at its default NULL). CIccArrayNamedColor::Begin /
  // FindColor call GetIndex(0) unconditionally, so this is reachable
  // from CMM apply time.
  if (!m_TagVals || nIndex>=m_nSize)
    return NULL;

  return m_TagVals[nIndex].ptr;
}


/**
****************************************************************************
* Name: CIccTagArray::AttachTag
* 
* Purpose: Get a tag entry with a given signature
* 
* Args: 
*  nIndex - index of tag in array
* 
* Return: 
*  Pointer to desired tag struct entry, or NULL if not found.
*****************************************************************************
*/
bool CIccTagArray::AttachTag(icUInt32Number nIndex, CIccTag *pTag)
{
  if (!m_TagVals || nIndex>=m_nSize || !pTag) {
    return false;
  }

  if (m_TagVals[nIndex].ptr && m_TagVals[nIndex].ptr != pTag) {
    return false;
  }

  m_TagVals[nIndex].ptr = pTag;
  pTag->SetParentObject(this);
  return true;
}


/**
****************************************************************************
* Name: CIccTagArray::DetachTag
* 
* Purpose: Detach tag value at given index
* 
* Args: 
*  nIndex - index of tag in array
*  bDeleteFlag - flag indicating detached tag should be deleted
* 
* Return: 
*  Pointer to Detached tag struct entry, or NULL if not found or deleted.
*****************************************************************************
*/
CIccTag * CIccTagArray::DetachTag(icUInt32Number nIndex, bool bDeleteFlag)
{
   if (!m_TagVals || nIndex>=m_nSize)
     return NULL;

   CIccTag *rv = m_TagVals[nIndex].ptr;
   m_TagVals[nIndex].ptr = NULL;

   if (rv)
     rv->SetParentObject(nullptr);

   if (bDeleteFlag) {
     delete rv;
     rv = NULL;
   }

   return rv;
}


/**
****************************************************************************
* Name: CIccTagArray::GetArrayHandler
* 
* Purpose: Get Array object handler
* 
* Args: 
* 
* Return: 
*  Pointer to an Array object handler for the associated array type
*****************************************************************************
*/
IIccArray *CIccTagArray::GetArrayHandler()
{
  if (!m_pArray) {
    m_pArray = CIccArrayCreator::CreateArray(m_sigArrayType, this);
  }

  return m_pArray;
}


IIccStruct *icGetTagStructHandler(CIccTag *pTag)
{
  if (!pTag)
    return NULL;
  if (pTag->GetType()!=icSigTagStructType)
    return NULL;

  CIccTagStruct *pStruct = (CIccTagStruct*)pTag;

  return pStruct->GetStructHandler();
}

IIccStruct *icGetTagStructHandlerOfType(CIccTag* pTag, icStructSignature sig)
{
  if (!pTag)
    return NULL;

  if (pTag->GetTagStructType()==sig)
    return icGetTagStructHandler(pTag);

  return NULL;
}

IIccArray *icGetTagArrayHandler(CIccTag *pTag)
{
  if (!pTag)
    return NULL;
  if (pTag->GetType()!=icSigTagArrayType)
    return NULL;

  CIccTagArray *pArray = (CIccTagArray*)pTag;

  return pArray->GetArrayHandler();
}

IIccArray *icGetTagArrayHandlerOfType(CIccTag* pTag, icArraySignature sig)
{
  if (!pTag)
    return NULL;

  if (pTag->GetTagArrayType()==sig)
    return icGetTagArrayHandler(pTag);

  return NULL;
}
