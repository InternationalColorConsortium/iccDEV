/** @file
    File:       IccProfile.h

    Contains:   Header for implementation of the CIccProfile class.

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
// -Initial implementation by Max Derhak 5-15-2003
//
//////////////////////////////////////////////////////////////////////

#if !defined(_ICCPROFILE_H)
#define _ICCPROFILE_H

#include "IccDefs.h"
#include "IccPcc.h"
#include "IccObject.h"
#include <list>
#include <string>
#include <vector>

#if defined(__cplusplus) && defined(USEICCDEVNAMESPACE)
namespace iccDEV {
#endif

#ifdef __cplusplus

class CIccTag;
class CIccIO;
class CIccMemIO;

/**
 **************************************************************************
 * Type: Structure
 * 
 * Purpose: 
 *  This structure stores all the information of an individual tag 
 *  including the header information (tag signature, offset and size).
 **************************************************************************
 */
struct IccTagEntry
{

  icTag TagInfo;
  CIccTag* pTag;
};

/**
 **************************************************************************
 * Type: List
 * 
 * Purpose: List of all the tag entries.
 *
 **************************************************************************
 */
typedef std::list<IccTagEntry> TagEntryList;

// What a profile has read for the tags it holds, see CIccTagReadBudget
struct IccTagReadCount
{
  icUInt64Number nRead = 0;  // size of the tags it holds
  icUInt64Number nExtra = 0; // counted toward the limit
};

/**
 * Bounds the data read through the tables of profiles, tagStructType, tagArrayType and
 * multiProcessElementsType and its elements when entries overlap. Entries with different
 * offsets are read apart, so many that cover the same bytes multiply the memory. Only
 * what goes beyond the size of the profile or tag that holds the table counts, which
 * without overlap is nothing. One made while another exists on the thread shares its
 * limit. A profile may load its tags one at a time, so it keeps its count in pCount.
 */
class CIccTagReadBudget
{
public:
  explicit CIccTagReadBudget(icUInt64Number nSize, IccTagReadCount *pCount=NULL);
  ~CIccTagReadBudget();

  // Counts one entry to read, false when that is over the limit
  bool Add(icUInt32Number nBytes);

  // Counts data in a tag that is read again because it overlaps, false when that is
  // over the limit; without a budget there is none
  static bool Charge(icUInt64Number nBytes);

  // Entries with the same offset share one tag, which takes no memory, but what walks
  // them (text, XML, JSON, copies) meets it at each one. With arrays in arrays that
  // multiplies at every level. So what is read adds to the work of a walk, as does what a
  // tag repeats in itself, and an entry that shares a tag counts the work of that tag
  // toward the limit. That is 1/16 of its size, so entries that share a plain tag up to 64
  // times always fit. Records count apart, since empty ones take much more to write or
  // copy than their size.
  static icUInt64Number Work(icUInt32Number nBytes) { return 16 + nBytes / 16; }
  static icUInt64Number GetWork();
  static void AddWork(icUInt64Number nWork);
  static void AddRecords(icUInt32Number nRecords) { AddWork((icUInt64Number)nRecords * 4); }
  static bool Repeat(icUInt64Number nWork);

private:
  static bool Take(icUInt64Number nBytes);

  CIccTagReadBudget(const CIccTagReadBudget &);
  CIccTagReadBudget &operator=(const CIccTagReadBudget &);

  icUInt64Number m_nSize;
  icUInt64Number m_nRead;
  icUInt64Number m_nLeft; // when this was made
  IccTagReadCount *m_pCount;
  bool m_bOutermost;
};

/**
 * Finds the entries of a tag directory that have the same offset, which share one
 * tag. The entries must stay in the list while this exists.
 */
class CIccTagOffsets
{
public:
  explicit CIccTagOffsets(TagEntryList &entries) : m_entries(entries) {}

  // Sets the tag of every entry with the offset
  void SetTag(icUInt32Number offset, CIccTag *pTag);

private:
  TagEntryList &m_entries;
  std::vector<IccTagEntry*> m_sorted; // by offset, made by the first SetTag()
};

/**
 **************************************************************************
 * Type: Structure
 * 
 * Purpose: Contains pointer to a tag.
 **************************************************************************
 */
typedef struct {CIccTag *ptr;} IccTagPtr;

/**
 **************************************************************************
 * Type: List
 * 
 * Purpose: List of pointers to the tags.
 *  
 **************************************************************************
 */
typedef std::list<IccTagPtr> TagPtrList;

typedef enum {
  icVersionBasedID,
  icAlwaysWriteID,
  icNeverWriteID,
}icProfileIDSaveMethod;

/**
 **************************************************************************
 * Type: Class
 * 
 * Purpose: 
 *  This is the base class for an ICC profile. All the operations 
 *  on a profile is done using this object.
 **************************************************************************
 */
class ICCPROFLIB_API CIccProfile : public IIccProfileConnectionConditions, public IIccObject
{
public:
  CIccProfile();
  CIccProfile(const CIccProfile &Profile);
  CIccProfile &operator=(const CIccProfile &Profile);
  virtual CIccProfile* NewCopy() const { return new CIccProfile(*this); }
  virtual CIccProfile* NewProfile() const { return new CIccProfile(); }

  virtual ~CIccProfile();

  virtual const char *GetClassName()  const { return "CIccProfile"; }
  virtual const char *GetObjectType() const { return GetClassName(); }
  virtual const CIccProfile* GetParentProfile() const { return m_pParent; }

  CIccTag* FindTag(icSignature sig);
  CIccTag* FindTag(IccTagEntry &entry);
  const CIccTag* FindTagConst(icSignature sig) const;
  CIccTag* FindTagOfType(icSignature tagSig, icTagTypeSignature typeSig);

  bool AttachTag(icSignature sig, CIccTag *pTag);
  bool DeleteTag(icSignature sig);
  CIccMemIO* GetTagIO(icSignature sig); //caller should delete returned result
	bool ReadTags(CIccProfile* pProfile); // will read in all the tags using the IO of the passed profile
	bool FindAllTags(); // will load every not-yet-loaded tag one level deep (no descent into nested
	                    // embedded profiles, and no revisiting of an already-loaded entry), attempting
	                    // every remaining tag even if some fail; returns true iff all succeeded, and
	                    // false if there was no IO to load from and something was still unloaded, if
	                    // any load attempted here failed, or if the IO position could not be read
	                    // or restored

  bool Attach(CIccIO *pIO, bool bUseSubProfile=false);
  bool Detach();
  bool HasIO() { return m_pAttachIO != NULL;  }

  void CopyAttach(CIccProfile* pProfile, bool bSharedIO=false);

  bool Read(CIccIO *pIO, bool bUseSubProfile=false);
  icValidateStatus ReadValidate(CIccIO *pIO, std::string &sReport);
  bool Write(CIccIO *pIO, icProfileIDSaveMethod nWriteId=icVersionBasedID);

  bool ReadProfileID(icProfileID &profileID); //works if HasIO() is true 

  bool ReadPccTags();

  void InitHeader();
  icValidateStatus Validate(std::string &sReport, std::string sSigPath="", const CIccProfile *pParentProfile=NULL) const;
  // The step of Validate() that checks each tag's type against the types its
  // signature allows.  Public so that a caller reporting on tag types alone,
  // as PAWG check C3 does, need not take Validate()'s whole report (#2080).
  icValidateStatus CheckTagTypes(std::string &sReport) const;

  icUInt16Number GetSpaceSamples() const;
  icUInt16Number GetParentSpaceSamples() const;
  icColorSpaceSignature GetParentColorSpace() const { return m_parentColorSpace; }

  bool AreTagsUnique() const;
	bool IsTagPresent(icSignature sig) const { return (GetTag(sig)!=NULL); }

  // Tag inventory only. Matrix/TRC profiles can also supply transforms.
  // ICC.2 sections 8.3-8.5 check the forward and reverse sets separately.
  bool HasDeviceToPcsTransform() const;
  bool HasPcsToDeviceTransform() const;

  //Implement the IIccProfileConnectionConditions interface.
  //
  // For an abstract profile that carries a devicePccTag ('dpcc'), the iccMAX
  // extended device colour space amendment (9.2.x+1 / 12.2.y) replaces these
  // profile-level connection conditions with the matching members of the tag's
  // profileConnectionConditionsStructure. Each getter prefers the structure
  // member (via getDevicePccElem) and falls back to the profile's own tag, so
  // every consumer of the PCC interface picks up the replacement automatically.
  virtual const CIccTagSpectralViewingConditions *getPccViewingConditions();
  virtual CIccTagMultiProcessElement *getCustomToStandardPcc();
  virtual CIccTagMultiProcessElement *getStandardToCustomPcc();
  virtual icIlluminant getPccIlluminant();
  virtual icFloatNumber getPccCCT();
  virtual icStandardObserver getPccObserver();
  virtual void getNormIlluminantXYZ(icFloatNumber *pXYZ);
  virtual void getLumIlluminantXYZ(icFloatNumber *pXYZ);
  virtual bool getMediaWhiteXYZ(icFloatNumber *pXYZ);
  
  bool calcNormIlluminantXYZ(icFloatNumber *pXYZ, IIccProfileConnectionConditions *pObservingPCC);
  bool calcLumIlluminantXYZ(icFloatNumber *pXYZ, IIccProfileConnectionConditions *pObservingPCC);
  bool calcMediaWhiteXYZ(icFloatNumber *pXYZ, IIccProfileConnectionConditions *pObservingPCC);

protected:
  friend class CIccTagEmbeddedProfile;

  // Return the member sub-tag of the given signature/type from this profile's
  // devicePccTag ('dpcc') profileConnectionConditionsStructure, or NULL when the
  // profile is not an abstract iccMAX profile, has no devicePccTag, or the member
  // is absent. Used by the PCC interface getters to apply the extended device
  // colour space amendment's connection-condition replacements (#626 / #1559).
  CIccTag* getDevicePccElem(icSignature sigMember, icTagTypeSignature sigType);

  void Cleanup();
  IccTagEntry* GetTag(icSignature sig) const;
  IccTagEntry* GetTag(icSignature sig, const CIccProfile* pParent) const;
  IccTagEntry* GetTag(CIccTag *pTag) const;
  bool ReadBasic(CIccIO *pIO);
  // A loop that loads every tag passes one CIccTagOffsets to all its calls, so that
  // LoadTag() need not search the whole table for the entries that share the tag.
  bool LoadTag(IccTagEntry *pTagEntry, CIccIO *pIO, bool bReadAll=false, CIccTagOffsets *pOffsets=NULL);

  // Selects loadTags()'s shared-loop behavior. Kept as a named enum rather than a
  // second or third bool: LoadTag()'s "already loaded" branch calls
  // CIccTag::ReadAll() unconditionally, ignoring the bReadAll argument entirely
  // (IccProfLib/IccProfile.cpp, CIccProfile::LoadTag: "if (pTagEntry->pTag) return
  // pTagEntry->pTag->ReadAll();"). For a loaded CIccTagEmbeddedProfile entry that
  // recurses into the embedded profile's full tree. So "revisit an already-loaded
  // entry, or skip it" is a real third axis, independent of bReadAll -- folding it
  // into bReadAll (or adding a fourth bool) is exactly how this bug would recur.
  enum IccLoadTagsMode
  {
    // ReadTags(): bReadAll=true, abort on the first failed LoadTag, and revisit
    // (ReadAll()) an already-loaded entry -- required so a partially-loaded tree
    // (e.g. one Attach()ed but not yet read) gets completed on a later call.
    icLoadTagsFull,

    // FindAllTags(): bReadAll=false, never abort, and never revisit an
    // already-loaded entry. At one level, an entry that already carries a tag
    // object is fully satisfied -- there is nothing left to do for it -- and
    // revisiting it would recurse into a nested embedded profile via
    // CIccTag::ReadAll(), which is exactly the unbounded descent this exists to
    // avoid (e.g. a second call after the first already loaded every entry).
    icLoadTagsShallow
  };

  // Shared body for ReadTags()/FindAllTags(): resolves the IO to use, short-circuits
  // when there is no IO, saves/restores the IO position around the load loop, and
  // (per mode) either aborts on the first LoadTag failure and revisits already-loaded
  // entries, or skips already-loaded entries and attempts every remaining tag
  // regardless of earlier failures.
  bool loadTags(CIccProfile *pProfile, IccLoadTagsMode mode);
  bool DetachTag(CIccTag *pTag);

  CIccIO* ConnectSubProfile(CIccIO *pIO, bool bOwnIO) const;

  // Profile Validation functions
  icValidateStatus CheckRequiredTags(std::string &sReport, const CIccProfile *pParentProfile = NULL) const;
  bool CheckTagExclusion(std::string &sReport) const;
  icValidateStatus CheckHeader(std::string &sReport, const CIccProfile *pParentProfile = NULL) const;
  // Validates a PCS field that carries a device colour space rather than a
  // colorimetric one: DeviceLink (ICC.1 8.2) and MultiplexLink (ICC.2 7.2.9).
  icValidateStatus CheckLinkPcsSpace(std::string &sReport) const;
  bool IsTypeValid(icTagSignature tagSig, icTagTypeSignature typeSig,
                   icStructSignature structSig=icSigUndefinedStruct,
                   icArraySignature arraySig=icSigUndefinedArray) const;
  bool CheckFileSize(CIccIO *pIO) const;
  icValidateStatus CheckTagLayout(CIccIO *pIO, std::string &sReport) const;


public:

  icHeader m_Header;
  TagEntryList m_Tags;

protected:

  CIccIO *m_pAttachIO;
  bool m_bSharedIO = false;
  IccTagReadCount m_tagReads;

  TagPtrList m_TagVals;

  icColorSpaceSignature m_parentColorSpace = icSigNoColorData;
  const CIccProfile *m_pParent = nullptr;
};

ICCPROFLIB_API CIccProfile *ReadIccProfile(const icChar *szFilename, bool bUseSubProfile=false);
ICCPROFLIB_API CIccProfile *ReadIccProfile(const icUInt8Number *pMem, icUInt32Number nSize, bool bUseSubProfile=false);
ICCPROFLIB_API CIccProfile *OpenIccProfile(const icChar *szFilename, bool bUseSubProfile=false);
ICCPROFLIB_API CIccProfile *OpenIccProfile(const icUInt8Number *pMem, icUInt32Number nSize, bool bUseSubProfile=false);  //pMem must be available for entire life of returned CIccProfile Object

ICCPROFLIB_API CIccProfile *ValidateIccProfile(CIccIO *pIO, std::string &sReport, icValidateStatus &nStatus);
ICCPROFLIB_API CIccProfile *ValidateIccProfile(const icChar *szFilename, std::string &sReport, icValidateStatus &nStatus);
ICCPROFLIB_API CIccProfile *ValidateIccProfile(const icUInt8Number* pMem, icUInt32Number nSize, std::string& sReport, icValidateStatus& nStatus);

bool ICCPROFLIB_API SaveIccProfile(const icChar *szFilename, CIccProfile *pIcc, icProfileIDSaveMethod nWriteId=icVersionBasedID);
bool ICCPROFLIB_API SaveIccProfile(FILE *f, CIccProfile *pIcc, icProfileIDSaveMethod nWriteId = icVersionBasedID);

void ICCPROFLIB_API CalcProfileID(CIccIO *pIO, icProfileID *profileID);
bool ICCPROFLIB_API CalcProfileID(const icChar *szFilename, icProfileID *profileID);

#ifdef WIN32
ICCPROFLIB_API CIccProfile *ReadIccProfile(const icWChar *szFilename, bool bUseSubProfile=false);
ICCPROFLIB_API CIccProfile *OpenIccProfile(const icWChar *szFilename, bool bUseSubProfile=false);
ICCPROFLIB_API CIccProfile *ValidateIccProfile(const icWChar *szFilename, std::string &sReport, icValidateStatus &nStatus);
bool ICCPROFLIB_API SaveIccProfile(const icWChar *szFilename, CIccProfile *pIcc, icProfileIDSaveMethod nWriteId=icVersionBasedID);
bool ICCPROFLIB_API CalcProfileID(const icWChar *szFilename, icProfileID *profileID);
#endif


typedef CIccProfile* CIccProfilePtr;

#endif //__cplusplus

#ifdef USEICCDEVNAMESPACE
} //namespace iccDEV
#endif

#endif // !defined(_ICCPROFILE_H)
