/** @file
    File:       IccProfile.cpp

    Contains:   Implementation of the CIccProfile class.

    Version:    V1

    Copyright:  see ICC Software License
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
#endif
#include <ctime>
#include <cstring>
#include <cmath>
#include <map>
#include <vector>
#include <unordered_map>
#include <algorithm>
#include <new>
#include <limits>
#include "IccProfile.h"
#include "IccTag.h"
#include "IccArrayBasic.h"
#include "IccTagComposite.h"
#include "IccIO.h"
#include "IccUtil.h"
#include "IccMatrixMath.h"
#include "IccMD5.h"


#ifdef USEICCDEVNAMESPACE
namespace iccDEV {
#endif

//////////////////////////////////////////////////////////////////////
// Construction/Destruction
//////////////////////////////////////////////////////////////////////

/**
 **************************************************************************
 * Name: CIccProfile::CIccProfile
 * 
 * Purpose: 
 *  Constructor
 **************************************************************************
 */
CIccProfile::CIccProfile()
{
  m_pAttachIO = NULL;
  m_bSharedIO = false;
  memset(&m_Header, 0, sizeof(m_Header));

  m_parentColorSpace = icSigNoColorData;
}

/**
 **************************************************************************
 * Name: CIccProfile::CIccProfile
 * 
 * Purpose: 
 *  Copy Constructor. The copy constructor makes the copy of the 
 *  CIccProfile object in it's present state. It DOES NOT make a 
 *  copy of the m_pAttachIO member variable. Any operation with the
 *  IO object should be done before making a copy.
 * 
 * Args:
 *  Profile = CIccProfile object which is to be copied.
 **************************************************************************
 */
CIccProfile::CIccProfile(const CIccProfile &Profile)
{
  m_pAttachIO = NULL;
  memset(&m_Header, 0, sizeof(m_Header));
  memcpy(&m_Header, &Profile.m_Header, sizeof(m_Header));
  m_parentColorSpace = Profile.m_parentColorSpace;
  m_tagReads = Profile.m_tagReads;

  std::map<const CIccTag*, CIccTag*> copies;

  if (!Profile.m_TagVals.empty()) {
    TagPtrList::const_iterator i;
    IccTagPtr tagptr = {0};
    for (i=Profile.m_TagVals.begin(); i!=Profile.m_TagVals.end(); i++) {
      tagptr.ptr = i->ptr->NewCopy();
      m_TagVals.push_back(tagptr);
      copies[i->ptr] = tagptr.ptr;
      tagptr.ptr->SetParentObject(this);
    }
  }

  if (!Profile.m_Tags.empty()) {
    TagEntryList::const_iterator i;
    IccTagEntry entry = {};
    for (i=Profile.m_Tags.begin(); i!=Profile.m_Tags.end(); i++) {
      //Make sure that tag entry values point to shared tags in m_TagVals
      const auto copy = copies.find(i->pTag);
      entry.pTag = copy != copies.end() ? copy->second : NULL;

      memcpy(&entry.TagInfo, &i->TagInfo, sizeof(icTag));
      m_Tags.push_back(entry);
    }
  }

  m_pAttachIO = NULL;  
}

/**
 **************************************************************************
 * Name: CIccProfile::operator=
 * 
 * Purpose: 
 *  Copy Operator. The copy operator makes the copy of the 
 *  CIccProfile object in it's present state. It DOES NOT make a 
 *  copy of the m_pAttachIO member variable. Any operation with the
 *  IO object should be done before making a copy.
 * 
 * Args:
 *  Profile = CIccProfile object which is to be copied.
 **************************************************************************
 */
CIccProfile &CIccProfile::operator=(const CIccProfile &Profile)
{
  if (&Profile == this)
    return *this;

  Cleanup();

  memcpy(&m_Header, &Profile.m_Header, sizeof(m_Header));
  m_parentColorSpace = Profile.m_parentColorSpace;
  m_tagReads = Profile.m_tagReads;

  std::map<const CIccTag*, CIccTag*> copies;

  if (!Profile.m_TagVals.empty()) {
    TagPtrList::const_iterator i;
    IccTagPtr tagptr = {0};
    for (i=Profile.m_TagVals.begin(); i!=Profile.m_TagVals.end(); i++) {
      tagptr.ptr = i->ptr->NewCopy();
      m_TagVals.push_back(tagptr);
      copies[i->ptr] = tagptr.ptr;
      tagptr.ptr->SetParentObject(this);
    }
  }

  if (!Profile.m_Tags.empty()) {
    TagEntryList::const_iterator i;
    IccTagEntry entry = {};
    for (i=Profile.m_Tags.begin(); i!=Profile.m_Tags.end(); i++) {
      //Make sure that tag entry values point to shared tags in m_TagVals
      const auto copy = copies.find(i->pTag);
      entry.pTag = copy != copies.end() ? copy->second : NULL;

      memcpy(&entry.TagInfo, &i->TagInfo, sizeof(icTag));
      m_Tags.push_back(entry);
    }
  }

  m_pAttachIO = NULL;

  return *this;  
}

/**
 **************************************************************************
 * Name: CIccProfile::CIccProfile
 * 
 * Purpose: 
 *  Destructor
 **************************************************************************
 */
CIccProfile::~CIccProfile()
{
  Cleanup();
}

/**
 ***************************************************************************
 * Name: CIccProfile::Cleanup
 * 
 * Purpose: Detach from a pending IO object
 ***************************************************************************
 */
void CIccProfile::Cleanup()
{
  if (!m_bSharedIO) {
    delete m_pAttachIO;
  }
  m_pAttachIO = nullptr;
  //Clearing m_pAttachIO without clearing m_bSharedIO left a formerly-shared
  //profile claiming to share an IO it no longer has. Detach() then took its
  //shared branch and reported true having done nothing, and with the tag
  //notification below hoisted above that branch, the stale flag would decide
  //which release path a reused profile takes. Restoring the flag to its
  //constructor default on release is the same rule CIccXform::DetachAll()
  //(IccCmm.cpp) follows for m_bOwnsProfile. operator= needs no separate reset
  //- it calls Cleanup() before copying anything.
  m_bSharedIO = false;

  TagPtrList::iterator i;

  //Tags are destroyed below, so they need no DetachIO() notification here:
  //~CIccTagEmbeddedProfile deletes its inner profile outright. Deleting
  //m_pAttachIO first is safe because the inner profile's CIccEmbedIO was
  //attached with bOwnIO false, so releasing it never touches what it wrapped.

  for (i=m_TagVals.begin(); i!=m_TagVals.end(); i++) {
    delete i->ptr;
  }
  m_Tags.clear();
  m_TagVals.clear();
  m_tagReads = IccTagReadCount();
  memset(&m_Header, 0, sizeof(m_Header));
  m_parentColorSpace = icSigNoColorData;
}

/**
 ****************************************************************************
 * Name: CIccProfile::GetTag
 * 
 * Purpose: Get a tag entry with a given signature
 * 
 * Args: 
 *  sig - signature id to find in tag directory
 * 
 * Return: 
 *  Pointer to desired tag directory entry, or NULL if not found.
 *****************************************************************************
 */
IccTagEntry* CIccProfile::GetTag(icSignature sig) const
{
  TagEntryList::const_iterator i;

  for (i=m_Tags.begin(); i!=m_Tags.end(); i++) {
    if (i->TagInfo.sig==(icTagSignature)sig)
      return (IccTagEntry*)&(i->TagInfo);
  }

  return NULL;
}


/**
 ****************************************************************************
 * Name: CIccProfile::GetTag
 *
 * Purpose: Get a tag entry with a given signature
 *
 * Args:
 *  sig - signature id to find in tag directory
 *  pParentProfile is pointer to parent object of embedded profile
 *
 * Return:
 *  Pointer to desired tag directory entry, or NULL if not found.
 *****************************************************************************
 */
IccTagEntry* CIccProfile::GetTag(icSignature sig, const CIccProfile *pParentProfile) const
{
  TagEntryList::const_iterator i;

  for (i = m_Tags.begin(); i != m_Tags.end(); i++) {
    if (i->TagInfo.sig == (icTagSignature)sig)
      return (IccTagEntry*)&(i->TagInfo);
  }

  if (pParentProfile)
    return pParentProfile->GetTag(sig);

  return NULL;
}


/**
 ******************************************************************************
 * Name: CIccProfile::AreTagsUnique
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
bool CIccProfile::AreTagsUnique() const
{
  typedef std::unordered_map<icTagSignature,int> tag_lookup_map;
  tag_lookup_map tag_lookup;
  
  int n;
  TagEntryList::const_iterator i;
  
  for (n=0, i = m_Tags.begin(); i != m_Tags.end(); ++i, n++) {
    // check for a previous tag with the same sig/type
    tag_lookup_map::const_iterator found = tag_lookup.find(i->TagInfo.sig);
    if ( found != tag_lookup.end() ) {
      return false;
    } else {
      // else this is the first of this type seen, so insert it into our list
      tag_lookup[i->TagInfo.sig] = n;
    }
  }

  return true;
}


/**
******************************************************************************
* Name: CIccProfile::GetTag
* 
* Purpose: Finds the first tag entry that points to the indicated tag object
* 
* Args: 
*  pTag - pointer to tag object desired to be found
* 
* Return: 
*  pointer to first tag directory entry that points to the desired tag object,
*  or NULL if tag object is not pointed to by any tag directory entries.
*******************************************************************************
*/
IccTagEntry* CIccProfile::GetTag(CIccTag *pTag) const
{
  TagEntryList::const_iterator i;

  for (i=m_Tags.begin(); i!=m_Tags.end(); i++) {
    if (i->pTag==pTag)
      return (IccTagEntry*)&(i->TagInfo);
  }

  return NULL;
}


/**
 ******************************************************************************
 * Name: CIccProfile::FindTag
 * 
 * Purpose: Finds the tag object associated with the directory entry with the
 *  given signature.  If the profile object is attached to an IO object then
 *  the tag may need to be loaded first.
 *  This has to do a search of the tag list, and may be slow.
 *
 * Args: 
 *  sig - tag signature to find in profile
 * 
 * Return: 
 *  The desired tag object, or NULL if unable to find in the directory or load
 *  tag object.
 *******************************************************************************
 */
CIccTag* CIccProfile::FindTag(icSignature sig)
{
  IccTagEntry *pEntry = GetTag(sig);
  if (pEntry)
    return FindTag( *pEntry );
  else
    return NULL;
}


/**
 ******************************************************************************
 * Name: CIccProfile::FindTag
 * 
 * Purpose: Return the tag object associated with the directory entry given,
 *  and load if the profile object is attached to an IO object.
 *  This is faster when iterating tags, to avoid O(N^2) behavior.
 *
 * Args: 
 *  entry - IccTagEntry for this tag
 *
 * Return: 
 *  The desired tag object, or NULL if unable to load the tag object.
 *
 *******************************************************************************
 */
CIccTag* CIccProfile::FindTag(IccTagEntry &entry)
{
  if (!entry.pTag && m_pAttachIO)
    LoadTag(&entry, m_pAttachIO);
  return entry.pTag;
}

/**
 ******************************************************************************
 * Name: CIccProfile::FindTagConst
 *
 * Purpose: Finds the loaded tag object associated with the directory entry
 *  with the given signature.  
 *
 * Args:
 *  sig - tag signature to find in profile
 *
 * Return:
 *  The desired tag object, or NULL if unable to find the loaded tag.
 *******************************************************************************
 */
const CIccTag* CIccProfile::FindTagConst(icSignature sig) const
{
  IccTagEntry* pEntry = GetTag(sig);

  if (pEntry) {
    return pEntry->pTag;
  }

  return NULL;
}


/**
 ******************************************************************************
 * Name: CIccProfile::FindTagOfType
 * 
 * Purpose: Finds the tag object associated with the directory entry with the
 *  given signature that has a given tag type signature..  
 *  If the profile object is attached to an IO object then the tag may need to
 *  be loaded first.
 * 
 * Args: 
 *  tagSig - tag signature to find in profile
 *  typeSig - tag signature to find in profile
 * 
 * Return: 
 *  The desired tag object that has the desired tag type signature, or NULL if 
 *  unable to find in the directory, load tag object, or the tag has the
 *  wrong tag type signature.
 *******************************************************************************
 */
CIccTag* CIccProfile::FindTagOfType(icSignature tagSig, icTagTypeSignature typeSig)
{
  CIccTag *pTag = FindTag(tagSig);

  if (pTag && pTag->GetType()==typeSig)
    return pTag;

  return NULL;
}



/**
******************************************************************************
* Name: CIccProfile::GetTagIO
* 
* Purpose: Finds the tag directory entry with the given signature and returns
*  a CIccIO object that can be used to read the tag data stored in the profile.
*  This only works if the profile is still connected to the file IO object.
* 
* Args: 
*  sig - tag signature to find in profile
* 
* Return: 
*  A CIccIO object that can be used to read the tag data from the file.
*  Note: the caller is responsible for deleting the returned CIccIO object.
*******************************************************************************
*/
CIccMemIO* CIccProfile::GetTagIO(icSignature sig)
{
  IccTagEntry *pEntry = GetTag(sig);

  if (pEntry && m_pAttachIO) {
    CIccMemIO *pIO = new (std::nothrow) CIccMemIO;

    if (!pIO)
      return NULL;
    
    if (!pIO->Alloc(pEntry->TagInfo.size)) {
      delete pIO;
      return NULL;
    }

    if (m_pAttachIO->Seek(pEntry->TagInfo.offset, icSeekSet) != pEntry->TagInfo.offset) {
      delete pIO;
      return NULL;
    }
    
    const size_t expected_length = pIO->GetLength();
    size_t read_length = m_pAttachIO->Read8(pIO->GetData(), expected_length);
    if (read_length == expected_length)
      return pIO;
    else {
      delete pIO;
      return NULL;
    }
  }

  return NULL;
}


// colorantTableType carries no encoding field of its own, so the profile decides
// how its values are read.  ICC.1:2022 9.2.20 gives colorantTableOutTag PCSLAB
// unconditionally, and 9.2.19 gives colorantTableTag "PCSXYZ or PCSLAB values.
// When used in DeviceLink profiles only the PCSLAB values shall be permitted."
// The header PCS field cannot answer the DeviceLink case: 8.6 sets it to the data
// colour space of the last profile in the sequence, which is a device space, so a
// DeviceLink that spells XYZ there would have its Lab colorants read as XYZ.
static icColorSpaceSignature icGetColorantTablePCS(const icHeader &header,
                                                   icSignature sig)
{
  if (sig == icSigColorantTableOutTag)
    return icSigLabData;

  if (header.deviceClass == icSigLinkClass)
    return icSigLabData;

  return header.pcs;
}

/**
 ******************************************************************************
 * Name: CIccProfile::AttachTag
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
bool CIccProfile::AttachTag(icSignature sig, CIccTag *pTag)
{
  IccTagEntry *pEntry = GetTag(sig);

  if (pEntry) {
    if (pEntry->pTag == pTag)
      return true;

    return false;
  }

  if (pTag->GetType() == icSigColorantTableType &&
      (sig == icSigColorantTableTag || sig == icSigColorantTableOutTag)) {
    // GetType() is virtual, so confirm the object before setting its PCS.
    CIccTagColorantTable *pColorants = dynamic_cast<CIccTagColorantTable*>(pTag);
    if (pColorants)
      pColorants->SetPCS(icGetColorantTablePCS(m_Header, sig));
  }

  IccTagEntry Entry = {};
  Entry.TagInfo.sig = (icTagSignature)sig;
  Entry.TagInfo.offset = 0;
  Entry.TagInfo.size = 0;
  Entry.pTag = pTag;

  m_Tags.push_back(Entry);

  TagPtrList::iterator i;

  for (i=m_TagVals.begin(); i!=m_TagVals.end(); i++)
    if (i->ptr == pTag)
      break;

  if (i==m_TagVals.end()) {
    IccTagPtr TagPtr = {};
    TagPtr.ptr = pTag;
    m_TagVals.push_back(TagPtr);
    pTag->SetParentObject(this);
  }

  return true;
}


/**
 ******************************************************************************
 * Name: CIccProfile::DeleteTag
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
bool CIccProfile::DeleteTag(icSignature sig)
{
  TagEntryList::iterator i;

  for (i=m_Tags.begin(); i!=m_Tags.end(); i++) {
    if (i->TagInfo.sig==(icTagSignature)sig)
      break;
  }
  if (i!=m_Tags.end()) {
    CIccTag *pTag = i->pTag;
    m_Tags.erase(i);

    if (pTag && !GetTag(pTag)) {
      DetachTag(pTag);
      delete pTag;
    }
    return true;
  }

  return false;
}


/**
******************************************************************************
* Name: CIccProfile::ConnectSubProfile
*
* Purpose: This checks for a embedded profile tag and creates a CIccIO object
* for purposes of reading embedded profile in tag
*
* Args:
*  pIO - pointer to IO object to use to 
*  bOwnIO - flag to indicate whether returned IO object should own pIO (pIO closed when returned object closed).
*
* Return:
*  the IO object (file) if there is an embedded profile.
*  NULL if there is no embedded profile.
*******************************************************************************
*/
CIccIO* CIccProfile::ConnectSubProfile(CIccIO *pIO, bool bOwnIO) const
{
  if (!pIO)
    return NULL;

  TagEntryList::const_iterator i;
  const size_t ioLength = pIO->GetLength();

  for (i = m_Tags.begin(); i != m_Tags.end(); i++) {
    if (i->TagInfo.sig == icSigEmbeddedV5ProfileTag && i->TagInfo.size>2*sizeof(icUInt32Number)) {
      // ReadBasic() records directory entries before their extents are checked
      // by LoadTag().  ConnectSubProfile() runs before LoadTag(), so validate the
      // embedded tag against the actual IO extent before using its declared size
      // as the length of a CIccEmbedIO view.
      if (i->TagInfo.size > ioLength ||
          i->TagInfo.offset > ioLength - i->TagInfo.size)
        continue;

      if (pIO->Seek(i->TagInfo.offset, icSeekSet) != i->TagInfo.offset)
        return NULL;
      icTagTypeSignature sig=(icTagTypeSignature)0, extra;

      if (pIO->Read32(&sig) && pIO->Read32(&extra) && sig == icSigEmbeddedProfileType) {
        CIccEmbedIO *pEmbedIO = new (std::nothrow) CIccEmbedIO();
        if (!pEmbedIO)
          return NULL;
        
        if (pEmbedIO->Attach(pIO, i->TagInfo.size - 2 * sizeof(icUInt32Number), bOwnIO))
          return pEmbedIO;

        // Attach failed; release the IO wrapper so it is not leaked. Attach()
        // has already taken bOwnIO, so detach first: the caller goes on to use
        // pIO, and deleting the wrapper would otherwise close it.
        pEmbedIO->Detach();
        delete pEmbedIO;
      }
    }
  }

  return NULL;
}


/**
 ******************************************************************************
 * Name: CIccProfile::Attach
 * 
 * Purpose: This allows for deferred IO with a profile.  The profile header and
 *  tag directory will be read, but tag data will not be read.  The IO object
 *  will remain attached to the profile for the purpose of reading data in as
 *  needed.
 * 
 * Args: 
 *  pIO - pointer to IO object to begin reading profile file with.
 * 
 * Return: 
 *  true - the IO object (file) is an ICC profile, and the CIccProfile object
 *    is now attached to the object,
 *  false - the IO object (file) is not an ICC profile.
 *******************************************************************************
 */
bool CIccProfile::Attach(CIccIO *pIO, bool bUseSubProfile/*=false*/)
{
  if (m_Tags.size())
    Cleanup();

  if (!ReadBasic(pIO)) {
    Cleanup();
    return false;
  }

  if (bUseSubProfile) {
    CIccIO *pSubIO = ConnectSubProfile(pIO, true);

    if (pSubIO) {
      icColorSpaceSignature parentColorSpace = m_Header.colorSpace;

      Cleanup();
      m_parentColorSpace = parentColorSpace;
      if (!ReadBasic(pSubIO)) {
        Cleanup();
        // The wrapper owns pIO, but a failed Attach() leaves pIO to the caller,
        // which deletes it (OpenIccProfile). Detach, then free the wrapper,
        // which leaked before (#3176).
        static_cast<CIccEmbedIO*>(pSubIO)->Detach();
        delete pSubIO;
        return false;
      }
      pIO = pSubIO;
    }
  }

  //Attach() takes ownership - Cleanup() deletes m_pAttachIO unless the profile
  //is marked as sharing it - so the sharing flag has to be cleared here too,
  //not just in Cleanup(). Attach() only calls Cleanup() when tags are already
  //present, so a profile that had borrowed an IO (CopyAttach(p, true)) and was
  //then attached to one of its own kept the flag set and never freed the IO it
  //now owned. Confirmed as a 48-byte LeakSanitizer leak before this line.
  //Same rule as CIccXform::DetachAll() (IccCmm.cpp) restoring m_bOwnsProfile:
  //taking or releasing a resource resets the flag that says who owns it.
  m_bSharedIO = false;
  m_pAttachIO = pIO;

  return true;
}

/**
******************************************************************************
* Name: CIccProfile::Detach
* 
* Purpose: Discontinues the use of defferred IO with a profile.  This can be done
*  once all the information needed for performing a transform has been extracted
*  from the profile.
* 
* Args: 
*  true - If an IO object was attached to the profile
*  false - if no IO object was attached to the profile
*******************************************************************************
*/
bool CIccProfile::Detach()
{
  //Reproduces the previous return contract exactly, so that the notification
  //loop can be hoisted above the branch split below: the only case that
  //returned false was neither owning nor sharing an IO. Owning returned true,
  //and sharing returned true whether or not m_pAttachIO was set.
  if (!m_pAttachIO && !m_bSharedIO)
    return false;

  //Notify before either release. A tag holding IO derived from this profile's
  //IO - today only CIccTagEmbeddedProfile, whose inner profile is attached to
  //a CIccEmbedIO wrapping this IO - was left advertising HasIO() true over a
  //released IO when the shared branch ran, because that branch never reached
  //this loop.
  //
  //The child is released whether this profile owns the IO or borrowed it,
  //which is what the library already does elsewhere: CIccXform::DetachAll()
  //(IccCmm.cpp) drops m_pProfile regardless of m_bOwnsProfile, and
  //CIccFileIO::Detach() (IccIO.cpp) drops a borrowed FILE* outright. The
  //sharing flag governs who deletes, not whether a borrower may keep reading -
  //see ShareProfile()'s "so it won't be deleted" (IccCmm.h/IccCmm.cpp) - and
  //the borrowed IO is still dropped rather than deleted below. A borrower has
  //no way to observe when the lender closes what it lent.
  //
  //Running the loop while the IO is still alive is what makes the inner
  //profile's own Detach() safe; see CIccTagEmbeddedProfile::DetachIO().
  //
  //Gated on m_pAttachIO, not on m_bSharedIO: CopyAttach(p, true) where p had
  //no IO leaves this profile flagged as sharing with nothing attached, and
  //there is then no IO being released for a tag to be holding a view of.
  //Notifying anyway would tear down an inner profile that SetProfile() gave
  //its own independently attached IO - DetachIO() detaches whatever the origin
  //of that IO - which the pre-fix shared branch never did.
  if (m_pAttachIO) {
    TagEntryList::iterator i;

    for (i = m_Tags.begin(); i != m_Tags.end(); i++) {
      if (i->pTag)
        i->pTag->DetachIO();
    }
  }

  if (m_bSharedIO) {
    //Borrowed IO belongs to the profile that lent it, so it is dropped, never
    //deleted.
    m_pAttachIO = NULL;
    m_bSharedIO = false;

    return true;
  }

  delete m_pAttachIO;

  m_pAttachIO = NULL;
  return true;
}


/**
******************************************************************************
* Name: CIccProfile::CopyAttach
*
* Purpose: Allows a copy of a profile object to share the IO of another object
*  The shared object does not own the shared IO so it will not be deleted when
*  detached.
*
* Args:
*  pProfile - pointer to a profile to get a copy of the shared IO (if null then
*             shared IO is disconnected)
*  bShareIO - flag indicating whether pAttachedIO should be considered shared
*******************************************************************************
*/

void CIccProfile::CopyAttach(CIccProfile* pProfile, bool bSharedIO)
{
  if (!pProfile) {
    //This is the release path the library actually exercises - IccCmm.cpp
    //borrows the caller's IO with CopyAttach(&Profile, true) and gives it
    //back with CopyAttach(nullptr) - yet it dropped the IO without telling
    //the tags, so a fix confined to Detach() would never reach it. Notify on
    //the same terms Detach() does, while the borrowed IO is still alive, and
    //gated on m_pAttachIO for the same reason: with nothing attached there is
    //no released IO for a tag to be holding a view of.
    if (m_pAttachIO) {
      TagEntryList::iterator i;

      for (i = m_Tags.begin(); i != m_Tags.end(); i++) {
        if (i->pTag)
          i->pTag->DetachIO();
      }
    }

    //Note this drops m_pAttachIO without deleting it even when this profile
    //owned it, so a caller doing Attach(io) then CopyAttach(nullptr) leaks io;
    //the else branch below has the same gap when it overwrites a live IO.
    //Pre-existing and left alone deliberately - making either path delete would
    //change what CopyAttach() means for existing callers, which is a separate
    //decision from the tag notification added above.
    m_pAttachIO = nullptr;
    m_bSharedIO = false;
  }
  else {
    m_pAttachIO = pProfile->m_pAttachIO;
    m_bSharedIO = bSharedIO;
  }
}

/**
******************************************************************************
* Name: CIccProfile::loadTags
*
* Purpose: Shared implementation behind ReadTags() and FindAllTags(). Resolves
*  the IO to use (m_pAttachIO, or the passed profile's if it has one),
*  short-circuits when there is no IO (successful iff every tag is already
*  loaded), and otherwise saves the IO position, loops LoadTag over m_Tags,
*  and restores the position on every path.
*
* Args:
*  pProfile - profile whose m_pAttachIO should be preferred, or NULL to use
*   this object's own m_pAttachIO,
*  mode - icLoadTagsFull: pass bReadAll=true to LoadTag() (recursively pulling
*   the whole nested tree of embedded profiles), abort and return false as soon
*   as one LoadTag call fails, and revisit (i.e. call LoadTag(), which for an
*   already-loaded entry means CIccTag::ReadAll()) an entry that already
*   carries a tag object -- ReadTags()' behavior.
*   icLoadTagsShallow: pass bReadAll=false, never abort, and skip an entry that
*   already carries a tag object entirely rather than revisiting it -- at one
*   level such an entry is already fully satisfied, and LoadTag()'s
*   already-loaded branch calls CIccTag::ReadAll() unconditionally regardless
*   of bReadAll, so revisiting it would still recurse into a nested embedded
*   profile's full tree -- FindAllTags()' behavior.
*
* Return:
*  true - every tag was already loaded or was successfully loaded by this call,
*  false - no IO object attached and something was still unloaded, or (in
*   icLoadTagsFull mode) a LoadTag call failed, or (in icLoadTagsShallow mode)
*   at least one attempted LoadTag call failed, or the IO position could not be
*   restored.
*******************************************************************************
*/
bool CIccProfile::loadTags(CIccProfile *pProfile, IccLoadTagsMode mode)
{
	CIccIO *pIO = m_pAttachIO;

	if (pProfile && pProfile->m_pAttachIO) {
		pIO = pProfile->m_pAttachIO;
	}

  TagEntryList::iterator i;
  //If there is no IO handle then loading is successful if they have all been
  //loaded in
  if (!pIO) {
    for (i = m_Tags.begin(); i != m_Tags.end(); i++) {
      if (!i->pTag) {
        return false;
      }
    }
		return true;
	}

  int64_t pos = pIO->Tell();
  if (pos < 0)
    return false;

  const bool bReadAll = (mode == icLoadTagsFull);
  const bool bStopOnError = (mode == icLoadTagsFull);
  const bool bSkipLoaded = (mode == icLoadTagsShallow);

  CIccTagOffsets offsets(m_Tags);
  bool bAllOk = true;
	for (i=m_Tags.begin(); i!=m_Tags.end(); i++) {
		if (bSkipLoaded && i->pTag) {
			// Already satisfied at one level -- do NOT call LoadTag() here. Its
			// already-loaded branch would call CIccTag::ReadAll() unconditionally,
			// which for a loaded CIccTagEmbeddedProfile entry recurses into the
			// nested profile's full tree regardless of bReadAll. This is what makes
			// a second FindAllTags() call on an already-loaded profile safe.
			continue;
		}

		if (!LoadTag((IccTagEntry*)&(i->TagInfo), pIO, bReadAll, &offsets)) {
			if (bStopOnError) {
				pIO->Seek(pos, icSeekSet);
				return false;
			}
			bAllOk = false;
		}
	}

	return pIO->Seek(pos, icSeekSet) >= 0 && bAllOk;
}

/**
******************************************************************************
* Name: CIccProfile::ReadTags
*
* Purpose: This will read the all the tags from the IO object into the
*  CIccProfile object. The IO object must have been attached before
*		calling this function.
*
* Return:
*  true - CIccProfile object now contains all tag data,
*  false - No IO object attached or tags cannot be read.
*******************************************************************************
*/
bool CIccProfile::ReadTags(CIccProfile* pProfile)
{
  static thread_local unsigned int readTagsDepth = 0;
  static const unsigned int maxReadTagsDepth = 8;

  if (readTagsDepth >= maxReadTagsDepth)
    return false;

  class ReadTagsDepthGuard {
  public:
    ReadTagsDepthGuard(unsigned int &depth) : m_depth(depth) { m_depth++; }
    ~ReadTagsDepthGuard() { m_depth--; }
  private:
    unsigned int &m_depth;
  } depthGuard(readTagsDepth);

  return loadTags(pProfile, icLoadTagsFull);
}

/**
******************************************************************************
* Name: CIccProfile::FindAllTags
*
* Purpose: Loads every not-yet-loaded tag in m_Tags one level deep, using this
*  object's own attached IO. Never descends into nested embedded profiles
*  (unlike ReadTags(), which recursively pulls the whole nested tree), and
*  never revisits an entry that already carries a tag object -- an
*  already-loaded entry is left exactly as it is, so a second call on an
*  already-fully-loaded profile does nothing (in particular, it does not
*  descend into a nested embedded profile the first call merely attached).
*  Unlike ReadTags(), a single unreadable tag does not abort the rest: every
*  remaining tag is attempted regardless of earlier failures, so one malformed
*  tag costs only its own entry.
*
* Return:
*  true - every tag is loaded: either they all already were, or every load
*   attempted by this call succeeded.
*  false - there was no IO to load from and at least one tag was still
*   unloaded, or at least one load attempted by this call failed, or the IO
*   position could not be read or restored.  Tags that did load are loaded
*   either way.
*******************************************************************************
*/
bool CIccProfile::FindAllTags()
{
	return loadTags(NULL, icLoadTagsShallow);
}

/**
 ******************************************************************************
 * Name: CIccProfile::Read
 * 
 * Purpose: This will read the entire ICC profile from the IO object into the
 *  CIccProfile object
 * 
 * Args: 
 *  pIO - pointer to IO object to read ICC profile from
 *  bUseSubProfile - will attempt to open a sub-profile if present
 *
 * Return: 
 *  true - the IO object (file) is an ICC profile, and the CIccProfile object
 *   now contains all its data,
 *  false - the IO object (file) is not an ICC profile.
 *******************************************************************************
 */
bool CIccProfile::Read(CIccIO *pIO, bool bUseSubProfile/*=false*/)
{
  //Cleanup() releases IO left over from a previous use, but it only runs when
  //tags are present. A profile that borrowed an IO before it had any tags
  //(CopyAttach(p, true)) therefore carried that borrowed pointer into this
  //read, where HasIO() reporting true makes CIccTagEmbeddedProfile::Read()
  //take its deferred branch and attach an inner profile over pIO - an IO this
  //call's caller owns and typically destroys on return, leaving the inner
  //profile dangling. Release it here on the same ownership terms Cleanup()
  //uses. Attach() carries the same guard and clears the flag where it takes
  //ownership.
  if (m_Tags.size()) {
    Cleanup();
  }
  else {
    if (!m_bSharedIO)
      delete m_pAttachIO;
    m_pAttachIO = nullptr;
    m_bSharedIO = false;
  }

  if (!ReadBasic(pIO)) {
    Cleanup();
    return false;
  }

  // Transient sub-profile IO wrapper. ConnectSubProfile is called here with
  // bOwnIO=false, so this wrapper does not own pIO; it only proxies reads while
  // the (embedded) tags are loaded into memory. It must be deleted before every
  // return below, otherwise the wrapper object itself is leaked.
  CIccIO *pSubIO = NULL;

  if (bUseSubProfile) {
    pSubIO = ConnectSubProfile(pIO, false);

    if (pSubIO) {
      icColorSpaceSignature parentColorSpace = m_Header.colorSpace;
      Cleanup();
      m_parentColorSpace = parentColorSpace;
      if (!ReadBasic(pSubIO)) {
        Cleanup();
        delete pSubIO;
        return false;
      }
      pIO = pSubIO;
    }
  }

  CIccTagOffsets offsets(m_Tags);
  TagEntryList::iterator i;

  for (i=m_Tags.begin(); i!=m_Tags.end(); i++) {
    if (!LoadTag((IccTagEntry*)&(i->TagInfo), pIO, false, &offsets)) {
      Cleanup();
      delete pSubIO;
      return false;
    }
  }

  delete pSubIO;
  return true;
}

static icValidateStatus CheckProfileLayout(const CIccProfile &profile, CIccIO *pIO,
                                           std::string &sReport, icValidateStatus paddingStatus);

// Explain a rejected namedColor2Type without interpreting any legacy records.
// ICC.1:2001-04, Table 57: 84 header bytes, 32 name bytes, three 16-bit
// PCS coordinates and an optional set of 16-bit device coordinates per entry.
static std::string NamedColor2LayoutError(CIccIO *pIO, const icTag &tag,
                                         icColorSpaceSignature space)
{
  const size_t headerBytes = 84;
  const size_t length = pIO->GetLength();
  // The records may be truncated. Only the header must fit in the file to
  // compare its count with the capacity declared in the tag table.
  if (tag.offset < sizeof(icHeader) || tag.size < headerBytes ||
      tag.offset > length || headerBytes > length - tag.offset)
    return {};

  const int64_t pos = pIO->Tell();
  if (pos < 0 || pIO->Seek(tag.offset, icSeekSet) != tag.offset)
    return {};

  icUInt32Number fields[5];
  const size_t words = pIO->Read32(fields, 5);
  if (pIO->Seek(pos, icSeekSet) != pos || words != 5 || fields[0] != icSigNamedColor2Type)
    return {};

  const icUInt32Number count = fields[3], coords = fields[4];
  const icUInt64Number entryBytes = 38 + 2 * static_cast<icUInt64Number>(coords);
  const icUInt64Number capacity = (tag.size - headerBytes) / entryBytes;
  const bool tooManyEntries = count > CIccTagNamedColor2::kMaxReadEntries;
  const bool tooManyCoords = coords > CIccTagNamedColor2::kMaxReadDeviceCoords;
  if (!tooManyEntries && !tooManyCoords && count <= capacity)
    return {};

  std::string detail = "ncl2 declares " + std::to_string(count) + " colours and " +
    std::to_string(coords) + " device coordinates per colour.";
  if (tooManyEntries)
    detail += " The reader supports at most " + std::to_string(CIccTagNamedColor2::kMaxReadEntries) +
      " colours.";
  if (tooManyCoords)
    detail += " The reader supports at most " + std::to_string(CIccTagNamedColor2::kMaxReadDeviceCoords) +
      " device coordinates per colour.";
  if (count > capacity)
    detail += " The " + std::to_string(tag.size) + "-byte tag fits at most " +
      std::to_string(capacity) + " entries of " + std::to_string(entryBytes) + " bytes.";

  // CIccTagNamedColor2::Validate checks channel agreement after a successful read.
  const icUInt32Number channels = icGetSpaceSamples(space);
  if (coords && channels && coords != channels)
    detail += " The profile data colour space has " + std::to_string(channels) + " channels.";
  return detail;
}

/**
******************************************************************************
* Name: CIccProfile::ReadValidate
* 
* Purpose: This will read the entire ICC profile from the IO object into the
*  CIccProfile object
* 
* Args: 
*  pIO - pointer to IO object to read ICC profile from
*  sReport - string to put validation report info into. String should be initialized
*  before calling
* 
* Return: 
*  icValidateOK if file can be read, bad status otherwise.
*******************************************************************************
*/
icValidateStatus CIccProfile::ReadValidate(CIccIO *pIO, std::string &sReport)
{
  icValidateStatus rv = icValidateOK;

  //Same stale-borrowed-IO release as Read() above - this entry point carries
  //the identical tags-only Cleanup() guard.
  if (m_Tags.size()) {
    Cleanup();
  }
  else {
    if (!m_bSharedIO)
      delete m_pAttachIO;
    m_pAttachIO = nullptr;
    m_bSharedIO = false;
  }

  if (!ReadBasic(pIO)) {
    sReport += icMsgValidateCriticalError;
    sReport += " - Unable to read profile!**\n\tProfile has invalid structure!\n";
    Cleanup();

    return icValidateCriticalError;
  }

  // Check profile header
  if (!CheckFileSize(pIO)) {
    sReport += icMsgValidateNonCompliant;
    sReport += "Bad Header File Size\n";
    rv = icMaxStatus(rv, icValidateNonCompliant);
  }

  CIccInfo Info;
  icProfileID profileID;
  // check if bytes 84..89 are zero, if not we assume a profile id
  if (Info.IsProfileIDCalculated(&m_Header.profileID)) {
      CalcProfileID(pIO, &profileID);
      // if the provided and the calculated profileid missmatch
      if (memcmp((char *) profileID.ID8, (char *) m_Header.profileID.ID8, 16) != 0) {
          if (m_Header.version >= icVersionNumberV4) { // error with bad profile ID on v4.x.y profiles (or higher)
              sReport += icMsgValidateNonCompliant;
              sReport += "Bad Profile ID\n";
              rv = icMaxStatus(rv, icValidateNonCompliant);
          } else { // on older profiles the reserved bytes are (mis-)interpreted as profile id
              sReport += icMsgValidateWarning;
              sReport += "Version 2 profile has non-zero reserved data that doesn't match calculated Profile ID\n";
              rv = icMaxStatus(rv, icValidateWarning);
          }
      } else { // the provided and the calculated profileid match
          if (m_Header.version < icVersionNumberV4) { // the profileid should only be used in v4.x.y profiles (or higher)
              sReport += icMsgValidateWarning;
              sReport += "Version 2 profile has non-zero reserved data that matches calculated Profile ID\n";
              rv = icMaxStatus(rv, icValidateWarning);
          }
      }
  }

  CIccTagOffsets offsets(m_Tags);
  TagEntryList::iterator i;

  for (i=m_Tags.begin(); i!=m_Tags.end(); i++) {
    if ((i->TagInfo.offset % 4) != 0) {
        sReport += icMsgValidateNonCompliant;
        sReport += Info.GetTagSigName(i->TagInfo.sig);
        sReport += " - Offset is not aligned on 4-byte boundary!\n";

        rv = icMaxStatus(rv, icValidateNonCompliant);
    }
    if (!LoadTag((IccTagEntry*)&(i->TagInfo), pIO, false, &offsets)) {
      sReport += icMsgValidateCriticalError;
      std::string detail;
      if (i->TagInfo.sig == icSigNamedColor2Tag)
        detail = NamedColor2LayoutError(pIO, i->TagInfo, m_Header.colorSpace);
      if (detail.empty())
        sReport += " - ";
      sReport += Info.GetTagSigName(i->TagInfo.sig);
      sReport += " - Tag has invalid structure!";
      if (!detail.empty())
        sReport += " " + detail;
      sReport += "\n";

      rv = icMaxStatus(rv, icValidateCriticalError);
    }
  }

  // Structural layout checks (inter-tag padding, overlaps, trailing data) that
  // the per-tag and header checks don't cover.
  rv = icMaxStatus(rv, CheckProfileLayout(*this, pIO, sReport, icValidateNonCompliant));

  if (rv==icValidateCriticalError)
    Cleanup();

  return rv;
}


/**
 ******************************************************************************
 * Name: CIccProfile::Write
 * 
 * Purpose: Write the data associated with the CIccProfile object to an IO
 *  IO object.
 * 
 * Args: 
 *  pIO - pointer to IO object to write data to
 * 
 * Return: 
 *  true - success, false - failure
 *******************************************************************************
 */
bool CIccProfile::Write(CIccIO *pIO, icProfileIDSaveMethod nWriteId)
{
  if (!pIO)
    return false;

  //Write Header
  if (pIO->Seek(0, icSeekSet)<0 ||
      !pIO->Write32(&m_Header.size) ||
      !pIO->Write32(&m_Header.cmmId) ||
      !pIO->Write32(&m_Header.version) ||
      !pIO->Write32(&m_Header.deviceClass) ||
      !pIO->Write32(&m_Header.colorSpace) ||
      !pIO->Write32(&m_Header.pcs) ||
      !pIO->Write16(&m_Header.date.year) ||
      !pIO->Write16(&m_Header.date.month) ||
      !pIO->Write16(&m_Header.date.day) ||
      !pIO->Write16(&m_Header.date.hours) ||
      !pIO->Write16(&m_Header.date.minutes) ||
      !pIO->Write16(&m_Header.date.seconds) ||
      !pIO->Write32(&m_Header.magic) ||
      !pIO->Write32(&m_Header.platform) ||
      !pIO->Write32(&m_Header.flags) ||
      !pIO->Write32(&m_Header.manufacturer) ||
      !pIO->Write32(&m_Header.model) ||
      !pIO->Write64(&m_Header.attributes) ||
      !pIO->Write32(&m_Header.renderingIntent) ||
      !pIO->Write32(&m_Header.illuminant.X) ||
      !pIO->Write32(&m_Header.illuminant.Y) ||
      !pIO->Write32(&m_Header.illuminant.Z) ||
      !pIO->Write32(&m_Header.creator) ||
      pIO->Write8(&m_Header.profileID, sizeof(m_Header.profileID))!=sizeof(m_Header.profileID) ||
      !pIO->Write32(&m_Header.spectralPCS) ||
      !pIO->Write16(&m_Header.spectralRange.start) ||
      !pIO->Write16(&m_Header.spectralRange.end) ||
      !pIO->Write16(&m_Header.spectralRange.steps) ||
      !pIO->Write16(&m_Header.biSpectralRange.start) ||
      !pIO->Write16(&m_Header.biSpectralRange.end) ||
      !pIO->Write16(&m_Header.biSpectralRange.steps) ||
      !pIO->Write32(&m_Header.mcs) ||
      !pIO->Write32(&m_Header.deviceSubClass) ||
      pIO->Write8(&m_Header.reserved[0], sizeof(m_Header.reserved))!=sizeof(m_Header.reserved)) {
    return false;
  }

  TagEntryList::iterator i;
  icUInt32Number count;

  for (count=0, i=m_Tags.begin(); i!= m_Tags.end(); i++) {
    if (i->pTag)
      count++;
  }

  if (!pIO->Write32(&count))
    return false;

  size_t dirpos = pIO->GetLength();
  if (dirpos > (size_t)std::numeric_limits<int64_t>::max())
    return false;

  //Write Unintialized TagDir
  for (i=m_Tags.begin(); i!= m_Tags.end(); i++) {
    if (i->pTag) {
      i->TagInfo.offset = 0;
      i->TagInfo.size = 0;

      if (!pIO->Write32(&i->TagInfo.sig) ||
          !pIO->Write32(&i->TagInfo.offset) ||
          !pIO->Write32(&i->TagInfo.size))
        return false;
    }
  }

  // The first entry that holds each tag, which the others share
  std::map<const CIccTag*, const IccTagEntry*> first;

  //Write Tags
  for (i=m_Tags.begin(); i!= m_Tags.end(); i++) {
    if (i->pTag) {
      const IccTagEntry *pFirst = first.emplace(i->pTag, &*i).first->second;

      if (pFirst == &*i) {
        size_t tagOffset = pIO->GetLength();
        if (tagOffset > (size_t)std::numeric_limits<icUInt32Number>::max())
          return false;

        i->TagInfo.offset = (icUInt32Number)tagOffset;
				if (pIO->Seek(tagOffset, icSeekSet)<0)
					return false;
				
        if (!i->pTag->Write(pIO))
          return false;

        size_t tagEnd = pIO->GetLength();
        if (tagEnd < tagOffset ||
            tagEnd - tagOffset > (size_t)std::numeric_limits<icUInt32Number>::max())
          return false;
        i->TagInfo.size = (icUInt32Number)(tagEnd - tagOffset);

        if (!pIO->Align32())
          return false;
      }
      else {
        i->TagInfo.offset = pFirst->TagInfo.offset;
        i->TagInfo.size = pFirst->TagInfo.size;
      }
    }
  }

  if (pIO->Seek((int64_t)dirpos, icSeekSet)<0)
    return false;

  //Write TagDir with offsets and sizes
  for (i=m_Tags.begin(); i!= m_Tags.end(); i++) {
    if (i->pTag) {
      if (!pIO->Write32(&i->TagInfo.sig) ||
          !pIO->Write32(&i->TagInfo.offset) ||
          !pIO->Write32(&i->TagInfo.size))
        return false;
    }
  }

  //Update header with size
  size_t profileSize = pIO->GetLength();
  if (profileSize > (size_t)std::numeric_limits<icUInt32Number>::max())
    return false;
  m_Header.size = (icUInt32Number)profileSize;
  if (pIO->Seek(0, icSeekSet)<0 ||
      !pIO->Write32(&m_Header.size))
    return false;

  bool bWriteId;

  switch (nWriteId) {
    case icVersionBasedID:
    default:
      bWriteId = (m_Header.version>=icVersionNumberV4);
      break;
    case icAlwaysWriteID:
      bWriteId = true;
      break;
    case icNeverWriteID:
      bWriteId = false;
  }
  if (m_Header.deviceClass==icSigColorEncodingClass) {
    bWriteId = false;
  }

  //Write the profile ID if version 4 profile
  if(bWriteId) {
    CalcProfileID(pIO, &m_Header.profileID);
    if (pIO->Seek(84, icSeekSet)<0 ||
        pIO->Write8(&m_Header.profileID, sizeof(m_Header.profileID))!=sizeof(m_Header.profileID))
      return false;
  }

  return true;
}

bool CIccProfile::ReadProfileID(icProfileID &profileID)
{
  if (!m_pAttachIO) {
    memset(&profileID, 0, sizeof(profileID));
    return false;
  }

  CalcProfileID(m_pAttachIO, &profileID);

  return true;
}


bool CIccProfile::ReadPccTags()
{
  FindTag(icSigStandardToCustomPccTag);
  FindTag(icSigCustomToStandardPccTag);
  FindTag(icSigSpectralViewingConditionsTag);

  return true;
}


/**
 ******************************************************************************
 * Name: CIccProfile::InitHeader
 * 
 * Purpose: Initializes the data to be written in the profile header.
 * 
 *******************************************************************************
 */
void CIccProfile::InitHeader()
{
  m_Header.size = 0;
  m_Header.cmmId = icSigIccDEV;
  m_Header.version=icVersionNumberV4;
  m_Header.deviceClass = (icProfileClassSignature)0;
  m_Header.colorSpace = (icColorSpaceSignature)0;
  m_Header.pcs = icSigLabData;
  
  struct tm timeBuf;
  struct tm *newtime = &timeBuf;
  time_t long_time;

  time( &long_time );                /* Get time as long integer. */
  newtime = gmtime_r( &long_time, newtime );

  m_Header.date.year = newtime->tm_year+1900;
  m_Header.date.month = newtime->tm_mon+1;
  m_Header.date.day = newtime->tm_mday;
  m_Header.date.hours = newtime->tm_hour;
  m_Header.date.minutes = newtime->tm_min;
  m_Header.date.seconds = newtime->tm_sec;

  m_Header.magic = icMagicNumber;
  m_Header.platform = (icPlatformSignature)0;
  m_Header.flags = 0;
  m_Header.manufacturer=0;
  m_Header.model=0;
  m_Header.attributes=0;
  m_Header.renderingIntent=icPerceptual;
  m_Header.illuminant.X = icDtoF((icFloatNumber)0.9642);
  m_Header.illuminant.Y = icDtoF((icFloatNumber)1.0000);
  m_Header.illuminant.Z = icDtoF((icFloatNumber)0.8249);
  m_Header.creator = icSigIccDEV;
  m_Header.spectralPCS = icSigNoSpectralData;
  m_Header.spectralRange.start = 0;
  m_Header.spectralRange.end = 0;
  m_Header.spectralRange.steps = 0;
  m_Header.biSpectralRange.start = 0;
  m_Header.biSpectralRange.end = 0;
  m_Header.biSpectralRange.steps = 0;

  memset(&m_Header.profileID, 0, sizeof(m_Header.profileID));
  memset(&m_Header.reserved[0], 0, sizeof(m_Header.reserved));
}


/**
 *****************************************************************************
 * Name: CIccProfile::ReadBasic
 * 
 * Purpose: Read in ICC header and tag directory entries.
 * 
 * Args: 
 *  pIO - pointer to IO object to read data with
 * 
 * Return: 
 *  true - valid ICC header and tag directory, false - failure
 ******************************************************************************
 */
bool CIccProfile::ReadBasic(CIccIO *pIO)
{
  m_tagReads = IccTagReadCount();

  // Defense-in-depth: peek the magic field before reading the full
  // 128-byte header. Random / non-ICC files that happen to pass
  // upstream heuristics are otherwise walked through every header
  // field + profileID hash before being rejected.
  {
    icInt64Number startPos = pIO->Tell();
    if (startPos < 0)
      return false;

    icUInt32Number magic = 0;
    if (pIO->Seek(startPos + 36, icSeekSet) < 0 ||
        !pIO->Read32(&magic) ||
        magic != icMagicNumber) {
      if (pIO->Seek(startPos, icSeekSet) < 0)
        return false;
      return false;
    }
    if (pIO->Seek(startPos, icSeekSet) < 0)
      return false;
  }

  //Read Header
  if (pIO->Seek(0, icSeekSet)<0 ||
      !pIO->Read32(&m_Header.size) ||
      !pIO->Read32(&m_Header.cmmId) ||
      !pIO->Read32(&m_Header.version) ||
      !pIO->Read32(&m_Header.deviceClass) ||
      !pIO->Read32(&m_Header.colorSpace) ||
      !pIO->Read32(&m_Header.pcs) ||
      !pIO->Read16(&m_Header.date.year) ||
      !pIO->Read16(&m_Header.date.month) ||
      !pIO->Read16(&m_Header.date.day) ||
      !pIO->Read16(&m_Header.date.hours) ||
      !pIO->Read16(&m_Header.date.minutes) ||
      !pIO->Read16(&m_Header.date.seconds) ||
      !pIO->Read32(&m_Header.magic) ||
      !pIO->Read32(&m_Header.platform) ||
      !pIO->Read32(&m_Header.flags) ||
      !pIO->Read32(&m_Header.manufacturer) ||
      !pIO->Read32(&m_Header.model) ||
      !pIO->Read64(&m_Header.attributes) ||
      !pIO->Read32(&m_Header.renderingIntent) ||
      !pIO->Read32(&m_Header.illuminant.X) ||
      !pIO->Read32(&m_Header.illuminant.Y) ||
      !pIO->Read32(&m_Header.illuminant.Z) ||
      !pIO->Read32(&m_Header.creator) ||
      pIO->Read8(&m_Header.profileID, sizeof(m_Header.profileID))!=sizeof(m_Header.profileID) ||
      !pIO->Read32(&m_Header.spectralPCS) ||
      !pIO->Read16(&m_Header.spectralRange.start) ||
      !pIO->Read16(&m_Header.spectralRange.end) ||
      !pIO->Read16(&m_Header.spectralRange.steps) ||
      !pIO->Read16(&m_Header.biSpectralRange.start) ||
      !pIO->Read16(&m_Header.biSpectralRange.end) ||
      !pIO->Read16(&m_Header.biSpectralRange.steps) ||
      !pIO->Read32(&m_Header.mcs) ||
      !pIO->Read32(&m_Header.deviceSubClass) || 
      pIO->Read8(&m_Header.reserved[0], sizeof(m_Header.reserved))!=sizeof(m_Header.reserved)) {
    return false;
  }

  if (m_Header.magic != icMagicNumber)
    return false;

  icUInt32Number count, i;
  IccTagEntry TagEntry = {};

  TagEntry.pTag = NULL;

  if (!pIO->Read32(&count))
    return false;

  // Bound `count` against the IO's actual length. Without this check a
  // crafted count field can drive m_Tags into unbounded growth on a
  // short profile body (OOM on native, wasm abort in browser builds).
  //
  // We intentionally don't cross-check against m_Header.size: that
  // field is attacker-controlled (read from the file a few lines back)
  // and, for legitimate round-trip flows that InitHeader() + Write()
  // to a memory IO, it stays 0 until Write patches it up.
  // pIO->GetLength() is the ground truth.
  icUInt64Number minProfileBytes =
      132u + static_cast<icUInt64Number>(count) * 12u;
  icUInt64Number ioBytes = static_cast<icUInt64Number>(pIO->GetLength());
  if (minProfileBytes > ioBytes) {
    return false;
  }

  //Read TagDir
  for (i=0; i<count; i++) {
    if (!pIO->Read32(&TagEntry.TagInfo.sig) ||
        !pIO->Read32(&TagEntry.TagInfo.offset) ||
        !pIO->Read32(&TagEntry.TagInfo.size)) {
      return false;
    }
    m_Tags.push_back(TagEntry);
  }


  return true;
}


/**
 ******************************************************************************
 * Name: CIccProfile::LoadTag
 * 
 * Purpose: This will load from the indicated IO object and associate a tag
 *  object to a tag directory entry.  Nothing happens if tag directory entry
 *  is associated with a tag object.
 * 
 * Args: 
 *  pTagEntry - pointer to tag directory entry,
 *  pIO - pointer to IO object to read tag object data from
 * 
 * Return: 
 *  true - tag directory object associated with tag directory entry,
 *  false - failure
 *******************************************************************************
 */
bool CIccProfile::LoadTag(IccTagEntry *pTagEntry, CIccIO *pIO, bool bReadAll/*=false*/,
                          CIccTagOffsets *pOffsets/*=NULL*/)
{
  if (!pTagEntry)
    return false;

  CIccTagReadBudget budget(pIO->GetLength(), &m_tagReads);

  if (pTagEntry->pTag)
    return pTagEntry->pTag->ReadAll();

  // if the tag claims to be inside the header, or zero length, return an error
  if (pTagEntry->TagInfo.offset<sizeof(m_Header) ||
    !pTagEntry->TagInfo.size) {
    return false;
  }
  
  // if the tag claims to be longer than the actual file, return an error
  // NOTE - ccox - it would be nice to cache the file length instead of calculating it per tag
  if ( pTagEntry->TagInfo.size > pIO->GetLength() || pTagEntry->TagInfo.offset > pIO->GetLength() - pTagEntry->TagInfo.size)
    return false;

  if (!budget.Add(pTagEntry->TagInfo.size))
    return false;

  icTagTypeSignature sigType;

  //First we need to get the tag type to create the right kind of tag
  if (pIO->Seek(pTagEntry->TagInfo.offset, icSeekSet)!= pTagEntry->TagInfo.offset)
    return false;

  if (!pIO->Read32(&sigType))
    return false;

  CIccTag *pTag = CIccTag::Create(sigType);

  if (!pTag)
    return false;

  //Now seek back to where the tag starts so the created tag object can read
  //in its data.
  if (pIO->Seek(pTagEntry->TagInfo.offset, icSeekSet)!= pTagEntry->TagInfo.offset) {
    delete pTag;
    return false;
  }

  if (!pTag->Read(pTagEntry->TagInfo.size, pIO, this)) {
    delete pTag;
    return false;
  }

  if (bReadAll) {
    if (!pTag->ReadAll()) {
      delete pTag;
      return false;
    }
  }

  switch(pTagEntry->TagInfo.sig) {
  case icSigColorantTableTag:
  case icSigColorantTableOutTag:
    if (pTag->GetType() == icSigColorantTableType)
      ((CIccTagColorantTable*)pTag)->SetPCS(
        icGetColorantTablePCS(m_Header, pTagEntry->TagInfo.sig));
    break;

  case icSigAToB0Tag:
  case icSigAToB1Tag:
  case icSigAToB2Tag:
  case icSigAToB3Tag:
    if (pTag->IsMBBType())
      ((CIccMBB*)pTag)->SetColorSpaces(m_Header.colorSpace, m_Header.pcs);
    break;

  case icSigBToA0Tag:
  case icSigBToA1Tag:
  case icSigBToA2Tag:
  case icSigBToA3Tag:
    if (pTag->IsMBBType())
      ((CIccMBB*)pTag)->SetColorSpaces(m_Header.pcs, m_Header.colorSpace);
    break;
  
  case icSigGamutTag:
    if (pTag->IsMBBType())
      ((CIccMBB*)pTag)->SetColorSpaces(m_Header.pcs, icSigGamutData);
    break;

  // The preview tags map the PCS to the PCS, as the XML and JSON readers
  // already record (#3181).
  case icSigPreview0Tag:
  case icSigPreview1Tag:
  case icSigPreview2Tag:
    if (pTag->IsMBBType())
      ((CIccMBB*)pTag)->SetColorSpaces(m_Header.pcs, m_Header.pcs);
    break;

  case icSigNamedColorTag:
  case icSigNamedColor2Tag:
    if (pTag->GetTagArrayType()==icSigNamedColorArray) {
      CIccArrayNamedColor *pNamed = (CIccArrayNamedColor*)icGetTagArrayHandler(pTag);
      if (pNamed)
        pNamed->SetColorSpaces(m_Header.pcs, m_Header.colorSpace,
                               m_Header.spectralPCS,
                               &m_Header.spectralRange,
                               &m_Header.biSpectralRange);
    }
    else if (pTag->GetType()==icSigNamedColor2Type) {
      ((CIccTagNamedColor2*)pTag)->SetColorSpaces(m_Header.pcs, m_Header.colorSpace);
    }
    break;

  default:
    break;
  }

  pTagEntry->pTag = pTag;

  IccTagPtr TagPtr = {};

  TagPtr.ptr = pTag;

  m_TagVals.push_back(TagPtr);
  pTag->SetParentObject(this);

  // Only now, so that a tag that cannot be read, which may be asked for many times,
  // takes nothing from the others. What it read again because of an overlap, and what it
  // counted for a large buffer, does stay in the count, or many such tags could take very
  // long.
  m_tagReads.nRead += pTagEntry->TagInfo.size;

  if (pOffsets) {
    pOffsets->SetTag(pTagEntry->TagInfo.offset, pTag);
    return true;
  }

  TagEntryList::iterator i;

  for (i=m_Tags.begin(); i!= m_Tags.end(); i++) {
    if (i->TagInfo.offset == pTagEntry->TagInfo.offset &&
        i->pTag != pTag)
      i->pTag = pTag; 
  }
  
  return true;
}

static thread_local bool s_bTagReadBudget = false;
static thread_local icUInt64Number s_nTagReadLeft = 0;
static thread_local icUInt64Number s_nTagWork = 0; // only differences matter

CIccTagReadBudget::CIccTagReadBudget(icUInt64Number nSize, IccTagReadCount *pCount)
  : m_nSize(nSize), m_nRead(pCount ? pCount->nRead : 0), m_pCount(pCount), m_bOutermost(!s_bTagReadBudget)
{
  if (m_bOutermost) {
    const icUInt64Number nLimit = nSize * 4 + 4 * 1024 * 1024;
    const icUInt64Number nExtra = pCount ? pCount->nExtra : 0;
    s_bTagReadBudget = true;
    s_nTagReadLeft = nExtra < nLimit ? nLimit - nExtra : 0;
  }
  m_nLeft = s_nTagReadLeft;
}

CIccTagReadBudget::~CIccTagReadBudget()
{
  if (m_pCount)
    m_pCount->nExtra += m_nLeft - s_nTagReadLeft;
  if (m_bOutermost)
    s_bTagReadBudget = false;
}

bool CIccTagReadBudget::Add(icUInt32Number nBytes)
{
  m_nRead += nBytes;
  return m_nRead <= m_nSize || Take(nBytes);
}

bool CIccTagReadBudget::Charge(icUInt64Number nBytes)
{
  s_nTagWork += nBytes / 16;
  return Take(nBytes);
}

bool CIccTagReadBudget::Take(icUInt64Number nBytes)
{
  if (!s_bTagReadBudget)
    return true;
  if (nBytes > s_nTagReadLeft)
    return false;
  s_nTagReadLeft -= nBytes;
  return true;
}

icUInt64Number CIccTagReadBudget::GetWork()
{
  return s_nTagWork;
}

void CIccTagReadBudget::AddWork(icUInt64Number nWork)
{
  s_nTagWork += nWork;
}

bool CIccTagReadBudget::Repeat(icUInt64Number nWork)
{
  if (!Take(nWork))
    return false;
  s_nTagWork += nWork;
  return true;
}

void CIccTagOffsets::SetTag(icUInt32Number offset, CIccTag *pTag)
{
  if (m_sorted.empty()) {
    m_sorted.reserve(m_entries.size());
    for (auto &entry : m_entries)
      m_sorted.push_back(&entry);
    std::sort(m_sorted.begin(), m_sorted.end(), [](const IccTagEntry *a, const IccTagEntry *b) {
      return a->TagInfo.offset < b->TagInfo.offset;
    });
  }

  auto i = std::lower_bound(m_sorted.begin(), m_sorted.end(), offset, [](const IccTagEntry *pEntry, icUInt32Number nOffset) {
    return pEntry->TagInfo.offset < nOffset;
  });
  for (; i != m_sorted.end() && (*i)->TagInfo.offset == offset; ++i)
    (*i)->pTag = pTag;
}


/**
 ******************************************************************************
 * Name: CIccProfile::DetachTag
 * 
 * Purpose: Remove association of a tag object from all tag directory entries.
 *  Associated tag directory entries will be removed from the tag directory.
 *  The tag object is NOT deleted from memory, but is considered to be
 *  no longer associated with the CIccProfile object.  The caller assumes
 *  ownership of the tag object.
 * 
 * Args: 
 *  pTag - pointer to tag object unassociate with the profile object
 * 
 * Return: 
 *  true - tag object found and unassociated with profile object,
 *  false - tag object not found
 *******************************************************************************
 */
bool CIccProfile::DetachTag(CIccTag *pTag)
{
  if (!pTag)
    return false;
  
  TagPtrList::iterator i;

  for (i=m_TagVals.begin(); i!=m_TagVals.end(); i++) {
    if (i->ptr == pTag)
      break;
  }

  if (i==m_TagVals.end())
    return false;

  pTag->SetParentObject(nullptr);
  m_TagVals.erase(i);

  TagEntryList::iterator j;
  for (j=m_Tags.begin(); j!=m_Tags.end();) {
    if (j->pTag == pTag) {
      j=m_Tags.erase(j);
    }
    else
      j++;
  }
  return true;
}


/**
****************************************************************************
* Name: CIccProfile::CheckLinkPcsSpace
*
* Purpose: Validates the PCS field of a profile class whose PCS carries a device
*  colour space rather than a colorimetric one.  ICC.1 8.2/Table 19 for DeviceLink
*  and ICC.2 7.2.9 for DeviceLink and MultiplexLink both say the value of the PCS
*  shall be the appropriate data colour space, i.e. the B-side (output) space that
*  the link produces.
*
*  A DeviceLink PCS holds the B-side connection (output) colour space. As with the
*  data colour space (#1359), the iccMAX N-channel spaces (ncXXXX) and 'LMS ' are
*  only valid for v5/iccMAX; IsValidSpace() is version-blind, so gate them by major
*  version for v2/v4 DeviceLink profiles and report the raw value rather than the
*  friendly descriptor when an iccMAX-only space appears on a v2/v4 profile.
*
*  Shared with MultiplexLink since #2563.  A MultiplexLink is v5-only, so the v2/v4
*  arms below cannot fire for one, but the test is written once rather than copied
*  so the two classes cannot drift apart.
*
* Return:
*  icValidateOK if valid, or other error status.
*****************************************************************************
*/
icValidateStatus CIccProfile::CheckLinkPcsSpace(std::string &sReport) const
{
  icValidateStatus rv = icValidateOK;

  const size_t bufSize = 128;
  icChar buf[bufSize];
  CIccInfo Info;

  bool bValidPcs = Info.IsValidSpace(m_Header.pcs);
  bool bIccMaxOnlyPcs = (m_Header.pcs==icSigLmsData) ||
                        (icGetColorSpaceType(m_Header.pcs)==icSigNChannelData);
  if (m_Header.version<icVersionNumberV5 && bIccMaxOnlyPcs)
    bValidPcs = false;

  if (!bValidPcs) {
    sReport += icMsgValidateCriticalError;
    if (m_Header.version<icVersionNumberV5 && bIccMaxOnlyPcs)
      snprintf(buf, bufSize, " - Invalid pcs colour space (0x%08X) for a v2/v4 profile; only iccMAX (v5) permits this!\n", (unsigned int)m_Header.pcs);
    else
      snprintf(buf, bufSize, " - %s: Unknown pcs colour space!\n", Info.GetColorSpaceSigName(m_Header.pcs));
    sReport += buf;
    rv = icMaxStatus(rv, icValidateCriticalError);
  }

  return rv;
}


/**
****************************************************************************
* Name: CIccProfile::CheckHeader
*
* Purpose: Validates profile header.
*
* Return:
*  icValidateOK if valid, or other error status.
*****************************************************************************
*/
icValidateStatus CIccProfile::CheckHeader(std::string &sReport, const CIccProfile *pParentProfile) const
{
  icValidateStatus rv = icValidateOK;

  const size_t bufSize = 128;
  icChar buf[bufSize];
  CIccInfo Info;

  switch(m_Header.deviceClass) {
  case icSigInputClass:
  case icSigDisplayClass:
  case icSigOutputClass:
  case icSigLinkClass:
  case icSigColorSpaceClass:
  case icSigAbstractClass:
  case icSigNamedColorClass:
    break;

  case icSigColorEncodingClass:
  case icSigMultiplexIdentificationClass:
  case icSigMultiplexVisualizationClass:
  case icSigMultiplexLinkClass:
    if (m_Header.version<icVersionNumberV5) {
      CIccInfo classInfo;
      sReport += icMsgValidateCriticalError;
      snprintf(buf, bufSize, " - %s not supported in Version %s profiles!\n", classInfo.GetProfileClassSigName(m_Header.deviceClass),
                                                                      Info.GetVersionName(m_Header.version));
      sReport += buf;
      rv = icMaxStatus(rv, icValidateCriticalError);
    }
    break;

  default:
    sReport += icMsgValidateCriticalError;
    snprintf(buf, bufSize, " - %s: Unknown profile class!\n", Info.GetProfileClassSigName(m_Header.deviceClass));
    sReport += buf;
    rv = icMaxStatus(rv, icValidateCriticalError);
  }


  if (m_Header.deviceClass==icSigMultiplexIdentificationClass ||
      m_Header.deviceClass==icSigMultiplexLinkClass ||
      m_Header.deviceClass==icSigMultiplexVisualizationClass) {
    if (icGetColorSpaceType(m_Header.mcs)!=icSigSrcMCSChannelData) {
      sReport += icMsgValidateCriticalError;
      sReport += " - Invalid MCS designator\n";
      rv = icMaxStatus(rv, icValidateCriticalError);
    }
  }
  else if (m_Header.mcs != icSigNoMCSData && m_Header.deviceClass != icSigInputClass && !pParentProfile) {
    sReport += icMsgValidateNonCompliant;
    sReport += " - Invalid MCS designator for device class\n";
    rv = icMaxStatus(rv, icValidateNonCompliant);
  }
 
  // ICC.2-2023 7.2.8, for abstract profiles: "If set to zero the spectral PCS
  // signature and spectral range fields shall be used to define the A side of
  // the transform."  Only an AToB0Tag has an A side.  8.9 lets an abstract
  // profile carry an AToB0Tag, a DToB0Tag, or both, so with a zero data colour
  // space the spectral PCS and spectral range must both be set whenever an
  // AToB0Tag is present, and are not needed for a DToB0Tag alone (#2725,
  // maintainer ruling).  The zero data colour space itself is accepted below.
  if (m_Header.version>=icVersionNumberV5 &&
      m_Header.deviceClass==icSigAbstractClass &&
      m_Header.colorSpace==icSigNoColorData &&
      GetTag(icSigAToB0Tag) &&
      (!m_Header.spectralPCS || !m_Header.spectralRange.steps)) {
    sReport += icMsgValidateCriticalError;
    sReport += " - Abstract profile with a zero data colour space and an AToB0Tag has no spectral PCS and spectral range to define the A side.\n";
    rv = icMaxStatus(rv, icValidateCriticalError);
  }

  // ICC.2-2023 7.2.9, for abstract profiles: "When the profile/device class is
  // an Abstract profile and the value of the PCS field is zero, the data field
  // is non-zero, and the spectral PCS signature is non-zero then the abstract
  // transform shall be defined by the DToB0 tag with the D side of the
  // transform defined by the colorimetric colour space defined by the data
  // field".  8.9: "Colour transformations using abstract profiles are
  // performed from PCS to PCS", so that D side is a PCS: 'XYZ ' or 'Lab '
  // (Table 16), or a spectral colour space, since the Extended Device Colour
  // Space amendment (passed by the ICC Steering Committee 30 October 2025;
  // #626, #1558) added the Table 21 signatures to Table 15.  7.2.9 predates
  // the amendment; the reading given on #2756 is that its "colorimetric" is
  // to be deleted so the clause covers both forms.  Any other Table 15
  // signature is not a PCS and is refused here.  Spectral signatures and
  // unknown values are left to the data colour space block below, which
  // accepts the former with a range and reports the latter once; IsValidSpace()
  // is false for both.  The DToB0Tag itself is required in CheckRequiredTags().
  if (m_Header.version>=icVersionNumberV5 &&
      m_Header.deviceClass==icSigAbstractClass &&
      !m_Header.pcs &&
      m_Header.colorSpace!=icSigNoColorData &&
      m_Header.spectralPCS &&
      m_Header.colorSpace!=icSigXYZData &&
      m_Header.colorSpace!=icSigLabData &&
      Info.IsValidSpace(m_Header.colorSpace)) {
    sReport += icMsgValidateCriticalError;
    sReport += " - Abstract profile with a zero PCS: data colour space ";
    sReport += Info.GetColorSpaceSigName(m_Header.colorSpace);
    sReport += " is neither a colorimetric PCS (XYZ, Lab) nor a spectral colour space, so it cannot define the D side of the DToB0Tag.\n";
    rv = icMaxStatus(rv, icValidateCriticalError);
  }

  // ICC.2 7.2.8: "For MultiplexLink and MultiplexVisualization profiles the data
  // colour space signature shall be zero."  A MultiplexLink identifies its device
  // channels through the MCS, exactly as MultiplexVisualization does, so the zero
  // data colour space is conforming and must not be reported as an unknown space.
  // MultiplexVisualization was already exempt here and MultiplexLink was not, so a
  // conforming MLNK profile drew a critical "Unknown colour space!" (#2563).
  // MultiplexIdentification is not exempt: a MID's data colour space names the
  // device space it identifies.
  //
  // NamedColor and Abstract profiles are exempt because a single data colour
  // space does not describe either (#2725, maintainer ruling):
  //  - NamedColor: the active data is carried in the namedColorTag, not in AToB
  //    or BToA tags, so there is no A side for the field to describe.  (8.10:
  //    "There might be multiple NamedColor profiles to account for different
  //    consumables or multiple named colour vendors.")
  //  - Abstract: ICC.2-2023 8.9, "This profile represents an abstract transform
  //    and does not represent any device model."  7.2.8 permits zero here: "If
  //    set to zero the spectral PCS signature and spectral range fields shall be
  //    used to define the A side of the transform."  Abstract was not on this
  //    list, so a v5 abstract profile with a zero data colour space drew a
  //    critical "NoData: Unknown colour space!".
  // A non-zero data colour space on either class is still checked below.
  if (m_Header.colorSpace!=icSigNoColorData ||
        m_Header.version<icVersionNumberV5 ||
        (m_Header.deviceClass!=icSigNamedColorClass &&
         m_Header.deviceClass!=icSigAbstractClass &&
         m_Header.deviceClass!=icSigMultiplexLinkClass &&
         m_Header.deviceClass!=icSigMultiplexVisualizationClass)) {
    // A v2/v4 profile's data colour space must be one of the signatures
    // positively enumerated in ICC.1 (v4.4.0.0) 7.2.6 / Table 19.  Two families
    // of signature are *only* legal for iccMAX (v5) and must be rejected on a
    // v2/v4 profile: the zero "no data" space (0x00000000) and the N-channel
    // spaces ncXXXX (introduced by iccMAX 7.2.8 / Table 15 for MultiplexLink,
    // MultiplexVisualization and abstract profiles).  'LMS ' is also in Table 15
    // and not in ICC.1.  IsValidSpace() is version-blind and accepts these for
    // any version, so gate them here by major version.
    bool bValidSpace = Info.IsValidSpace(m_Header.colorSpace);
    bool bIccMaxOnlySpace = (m_Header.colorSpace==icSigNoColorData) ||
                            (m_Header.colorSpace==icSigLmsData) ||
                            (icGetColorSpaceType(m_Header.colorSpace)==icSigNChannelData);
    if (m_Header.version<icVersionNumberV5 && bIccMaxOnlySpace)
      bValidSpace = false;

    if (!bValidSpace) {
      // A spectral colour space signature (Table 21) is permitted as the data
      // colour space of a v5 profile.  Before the Extended Device Colour Space
      // amendment to ICC.2-2023 (passed by the ICC Steering Committee 30
      // October 2025; implemented by #1558 for #626) iccDEV accepted that form
      // only on an abstract profile carrying a DToB0 tag, and it still accepts
      // that one without a range.  The amendment (7.2.8) allows a spectral
      // device colour space for every class, with its spectral range defined by
      // a deviceSpectralRangeTag ('dsrn') or, when that tag is absent, by the
      // header spectral/bi-spectral range fields (7.2.22/7.2.23); a spectral
      // space with neither is rejected.  The three Testing/SpecRef abstract
      // fixtures (#2756) carry the header range and pass either way.
      bool bV5Spectral = (m_Header.version>=icVersionNumberV5 && Info.IsValidSpectralSpace(m_Header.colorSpace));
      bool bAbstractSpectral = bV5Spectral && m_Header.deviceClass==icSigAbstractClass && IsTagPresent(icSigDToB0Tag);
      bool bDeviceSpectral = bV5Spectral && (IsTagPresent(icSigDeviceSpectralRangeTag) ||
                                             m_Header.spectralRange.steps);
      if (!(bAbstractSpectral || bDeviceSpectral)) {
        sReport += icMsgValidateCriticalError;
        // For an iccMAX-only space on a v2/v4 profile report the raw value
        // rather than the friendly descriptor: GetColorSpaceSigName() renders
        // 0x00000000 as "NoData", which would imply a legitimate (v5-only)
        // space on a profile where it is simply invalid.  Other unrecognised
        // signatures keep the existing "Unknown ..." wording.
        if (m_Header.version<icVersionNumberV5 && bIccMaxOnlySpace)
          snprintf(buf, bufSize, " - Invalid data colour space (0x%08X) for a v2/v4 profile; only iccMAX (v5) permits this!\n", (unsigned int)m_Header.colorSpace);
        else
          snprintf(buf, bufSize, " - %s: Unknown colour space!\n", Info.GetColorSpaceSigName(m_Header.colorSpace));
        sReport += buf;
        rv = icMaxStatus(rv, icValidateCriticalError);
      }
    }
  }

  if (m_Header.deviceClass==icSigMultiplexIdentificationClass) {
    // A MultiplexIdentification profile has no B-side connection: it names the
    // device space it identifies in the data colour space field, and its PCS
    // field shall be zero.
    if (m_Header.pcs!=icSigNoColorData) {
      sReport += icMsgValidateNonCompliant;
      snprintf(buf, bufSize, "Invalid PCS designator for %s\n", Info.GetProfileClassSigName(m_Header.deviceClass));
      sReport += buf;
      rv = icMaxStatus(rv, icValidateNonCompliant);
    }
  }
  else if (m_Header.deviceClass==icSigMultiplexLinkClass) {
    // ICC.2 7.2.9: for a DeviceLink or a MultiplexLink "the value of the PCS shall
    // be the appropriate data colour space".  A MultiplexLink carries its device
    // (B-side) output space here, because 7.2.8 requires its data colour space
    // field to be zero.  Before #2563 this class shared the MID test above, which
    // demanded the opposite - a zero PCS - so a conforming MLNK profile was
    // reported NonCompliant for the very field the text tells it to fill in.
    rv = icMaxStatus(rv, CheckLinkPcsSpace(sReport));
  }
  else if (m_Header.deviceClass==icSigColorEncodingClass) {
    if (m_Header.cmmId ||
      m_Header.pcs ||
      m_Header.date.day || m_Header.date.month || m_Header.date.year ||
      m_Header.date.hours || m_Header.date.minutes || m_Header.date.seconds ||
      m_Header.platform ||
      m_Header.flags ||
      m_Header.manufacturer ||
      m_Header.model ||
      m_Header.attributes ||
      m_Header.renderingIntent ||
      m_Header.illuminant.X || m_Header.illuminant.Y || m_Header.illuminant.Z ||
      m_Header.creator ||
      m_Header.profileID.ID32[0] || m_Header.profileID.ID32[1] || 
      m_Header.profileID.ID32[2] || m_Header.profileID.ID32[3] ||
      m_Header.spectralPCS ||
      m_Header.spectralRange.start || m_Header.spectralRange.end || m_Header.spectralRange.steps ||
      m_Header.biSpectralRange.start || m_Header.biSpectralRange.end || m_Header.biSpectralRange.steps
      ) {
      sReport += icMsgValidateNonCompliant;
      snprintf(buf, bufSize, " - Encoding Class has non-zero Header data were zeros are required!\n");
      sReport += buf;
      rv = icMaxStatus(rv, icValidateNonCompliant);
    }
  }
  else {
    if (m_Header.deviceClass==icSigLinkClass) {
      rv = icMaxStatus(rv, CheckLinkPcsSpace(sReport));
    }
    else {
      switch(m_Header.pcs) {
        case icSigNoColorData:
        case icSigXYZData:
        case icSigLabData:
          break;

        default:
          sReport += icMsgValidateCriticalError;
          snprintf(buf, bufSize, " - %s: Invalid pcs colour space!\n", Info.GetColorSpaceSigName(m_Header.pcs));
          sReport += buf;
          rv = icMaxStatus(rv, icValidateCriticalError);
          break;
      }

      if (m_Header.spectralPCS && m_Header.version<icVersionNumberV5) {
        sReport += icMsgValidateNonCompliant;
        snprintf(buf, bufSize, " - Spectral PCS usage in version %s ICC profile!\n", Info.GetVersionName(m_Header.version));
        sReport += buf;
        rv = icMaxStatus(rv, icValidateNonCompliant);
      }

      switch(icGetColorSpaceType(m_Header.spectralPCS)) {
        case icSigNoSpectralData:
          if (m_Header.spectralRange.start ||
              m_Header.spectralRange.end ||
              m_Header.spectralRange.steps ||
              m_Header.biSpectralRange.start ||
              m_Header.biSpectralRange.end ||
              m_Header.biSpectralRange.steps) {
                sReport += icMsgValidateWarning;
                snprintf(buf, bufSize, "%s - Spectral PCS wavelengths defined with no spectral PCS!\n", Info.GetColorSpaceSigName(m_Header.pcs));
                sReport += buf;
                rv = icMaxStatus(rv, icValidateWarning);
          }
          break;

// ERROR - case type is not part of enum!
        case icSigBiSpectralReflectanceData:
        case icSigSparseMatrixReflectanceData:
          if (icGetColorSpaceType(m_Header.spectralPCS)==icSigBiSpectralReflectanceData) {
            if (icNumColorSpaceChannels(m_Header.spectralPCS)!=(icUInt32Number)m_Header.biSpectralRange.steps * m_Header.spectralRange.steps) {
              sReport += icMsgValidateCriticalError;
              sReport += "Number of channels defined for spectral PCS do not match spectral range definitions.\n";
              rv = icMaxStatus(rv, icValidateCriticalError);
            }
          }

          if (icF16toF(m_Header.biSpectralRange.end)<=icF16toF(m_Header.biSpectralRange.start)) {
            sReport += icMsgValidateCriticalError;
            snprintf(buf, bufSize, "end BiDir Spectral PCS wavelength must be larger than start BiDir Spectral PCS wavelength!\n");
            sReport += buf;
            rv = icMaxStatus(rv, icValidateCriticalError);
          }

          if (m_Header.biSpectralRange.steps<2) {
            sReport += icMsgValidateCriticalError;
            snprintf(buf, bufSize, "%d: Must have more 2 or more BiDir spectral wavelength steps!\n", m_Header.biSpectralRange.steps);
            sReport += buf;
            rv = icMaxStatus(rv, icValidateCriticalError);
          }
          if (icF16toF(m_Header.spectralRange.end)<=icF16toF(m_Header.spectralRange.start)) {
            sReport += icMsgValidateCriticalError;
            snprintf(buf, bufSize, "end Spectral PCS wavelength must be larger than start Spectral PCS wavelength!\n");
            sReport += buf;
            rv = icMaxStatus(rv, icValidateCriticalError);
          }
          if (m_Header.spectralRange.steps<2) {
            sReport += icMsgValidateCriticalError;
            snprintf(buf, bufSize, "%d: Must have more 2 or more spectral wavelength steps!\n", m_Header.spectralRange.steps);
            sReport += buf;
            rv = icMaxStatus(rv, icValidateCriticalError);
          }
          break;

        case icSigReflectanceSpectralData:
        case icSigTransmisionSpectralData:
        case icSigRadiantSpectralData:
          if (icNumColorSpaceChannels(m_Header.spectralPCS)!=m_Header.spectralRange.steps) {
            sReport += icMsgValidateCriticalError;
            sReport += "Number of channels defined for spectral PCS do not match spectral range definition.\n";
            rv = icMaxStatus(rv, icValidateCriticalError);
          }
          if (icF16toF(m_Header.spectralRange.end)<=icF16toF(m_Header.spectralRange.start)) {
            sReport += icMsgValidateCriticalError;
            snprintf(buf, bufSize, "end Spectral PCS wavelength must be larger than start Spectral PCS wavelength!\n");
            sReport += buf;
            rv = icMaxStatus(rv, icValidateCriticalError);
          }

          if (m_Header.spectralRange.steps<2) {
            sReport += icMsgValidateCriticalError;
            snprintf(buf, bufSize, "%d: Must have more 2 or more spectral wavelength steps!\n", m_Header.spectralRange.steps);
            sReport += buf;
            rv = icMaxStatus(rv, icValidateCriticalError);
          }
          if (m_Header.biSpectralRange.start ||
              m_Header.biSpectralRange.end ||
              m_Header.biSpectralRange.steps) {
            sReport += icMsgValidateCriticalError;
            icChar spectralSig[16];
            snprintf(buf, bufSize, "Bi-spectral PCS range must be zero for spectral PCS %s.\n",
                     icGetColorSigStr(spectralSig, sizeof(spectralSig), m_Header.spectralPCS));
            sReport += buf;
            rv = icMaxStatus(rv, icValidateCriticalError);
          }
          break;

        default:
          sReport += icMsgValidateCriticalError;
          snprintf(buf, bufSize, "%s: Invalid spectral PCS colour space!\n", Info.GetColorSpaceSigName((icColorSpaceSignature)m_Header.spectralPCS));
          sReport += buf;
          rv = icMaxStatus(rv, icValidateCriticalError);
          break;
      }

      if (m_Header.pcs==icSigNoColorData && m_Header.spectralPCS==icSigNoSpectralData) {
        sReport += icMsgValidateCriticalError;
        snprintf(buf, bufSize, "Both Colorimetric PCS or Spectral PCS are not defined!\n");
        sReport += buf;
        rv = icMaxStatus(rv, icValidateCriticalError);
      }

    }
  }

  // The checks below do not depend on the profile class.  ColorEncodingSpace
  // requires these fields to be zero and tests that itself above.  Every other
  // class runs them: MultiplexIdentification and MultiplexLink used to skip them,
  // because they sat in the final else of the chain above (#2563).
  if (m_Header.deviceClass!=icSigColorEncodingClass) {
    rv = icMaxStatus(rv, Info.CheckData(sReport, m_Header.date, "Header date"));

    switch(m_Header.platform) {
    case icSigMacintosh:
    case icSigMicrosoft:
    case icSigSolaris:
    case icSigSGI:
    case icSigTaligent:
    case icSigUnknownPlatform:
      break;
    
    default:
      sReport += icMsgValidateWarning;
      snprintf(buf, bufSize, "%s: Unknown platform signature.\n", Info.GetPlatformSigName(m_Header.platform));
      sReport += buf;
      rv = icMaxStatus(rv, icValidateWarning);
    }

    // ICC.1:2022 7.2.11 (Table 21) and ICC.2:2023 7.2.13 (Table 18)
    // reserve the low 16 bits for ICC. The upper half is bits 16 through 31.
    if(m_Header.version<icVersionNumberV5 && m_Header.flags & 0x0000FFFC) {
        sReport += icMsgValidateNonCompliant;
        sReport += "Reserved profile flags (bits 2-15) are non-zero.\n";
        rv = icMaxStatus(rv, icValidateNonCompliant);
    }
    else if (m_Header.flags & 0x0000FFF0) {
      sReport += icMsgValidateNonCompliant;
      sReport += "Reserved profile flags (bits 4-15) are non-zero.\n";
      rv = icMaxStatus(rv, icValidateNonCompliant);
    }

    if(m_Header.flags & 0xFFFF0000) {
        sReport += icMsgValidateWarning;
        sReport += "Vendor-specific profile flags (bits 16-31) are non-zero.\n";
        rv = icMaxStatus(rv, icValidateWarning);
    }

    // Report on various bits of device attributes as per ICC.1 Table 22, which
    // reserves bits 4-31, and ICC.2 Table 19, which defines bits 4-7 and reserves 8-31.
    if (m_Header.version < icVersionNumberV5 && m_Header.attributes & 0xFFFFFFF0) {
        sReport += icMsgValidateNonCompliant;
        sReport += "Reserved device attributes (bits 4-31) are non-zero.\n";
        rv = icMaxStatus(rv, icValidateNonCompliant);
    }
    else if (m_Header.version >= icVersionNumberV5 && m_Header.attributes & 0xFFFFFF00) {
        sReport += icMsgValidateNonCompliant;
        sReport += "Reserved device attributes (bits 8-31) are non-zero.\n";
        rv = icMaxStatus(rv, icValidateNonCompliant);
    }
    if(m_Header.attributes & 0xFFFFFFFF00000000ULL) {
        sReport += icMsgValidateWarning;
        sReport += "Vendor-specific device attributes (bits 32-63) are non-zero.\n";
        rv = icMaxStatus(rv, icValidateWarning);
    }

    icUInt8Number  bcdpair = (icUInt8Number)(m_Header.version >> 24);
    bool bInvalidVersionBcd =
        ((bcdpair >> 4) > 9) || ((bcdpair & 0x0F) > 9) ||
        ((((m_Header.version & 0x00FF0000) >> 20) & 0x0F) > 9) ||
        ((((m_Header.version & 0x00FF0000) >> 16) & 0x0F) > 9);

    if (bInvalidVersionBcd) {
        sReport += icMsgValidateWarning;
        snprintf(buf, bufSize, "Version number 0x%08X contains non-BCD digit(s).\n", static_cast<unsigned int>(m_Header.version));
        sReport += buf;
        rv = icMaxStatus(rv, icValidateWarning);
    }

    // Report on unusual version (stored as BCD)
    if (bcdpair<0x05 && (m_Header.version & 0x0000FFFF)) {
        sReport += icMsgValidateWarning;
        sReport += "Version number bytes 10 and 11 are reserved but non-zero.\n";
        rv = icMaxStatus(rv, icValidateWarning);
    }
    switch (bcdpair) {
    case 0x02:
        bcdpair = (icUInt8Number)((m_Header.version & 0x00FF0000) >> 16);
        if ((bcdpair > 0x40) || (bcdpair & 0x0F)) {
            sReport += icMsgValidateWarning;
            sReport += "Version 2 minor number is unexpected.\n";
            rv = icMaxStatus(rv, icValidateWarning);
        }
        break;
    case 0x04:
        bcdpair = (icUInt8Number)((m_Header.version & 0x00FF0000) >> 16);
        if ((bcdpair > 0x40) || (bcdpair & 0x0F)) {
            sReport += icMsgValidateWarning;
            sReport += "Version 4 minor number is unexpected.\n";
            rv = icMaxStatus(rv, icValidateWarning);
        }
        break;
    case 0x05:
        bcdpair = (icUInt8Number)((m_Header.version & 0x00FF0000) >> 16);
        if ((bcdpair > 0x10) || (bcdpair & 0x0F)) {
            sReport += icMsgValidateWarning;
            sReport += "Version 5 minor number is unexpected.\n";
            rv = icMaxStatus(rv, icValidateWarning);
        }
        break;
    default:
        sReport += icMsgValidateWarning;
        snprintf(buf, bufSize, "Major version number (%d) is unexpected.\n", ((bcdpair >> 4) * 10 + (bcdpair & 0x0F)));
        sReport += buf;
        rv = icMaxStatus(rv, icValidateWarning);
    }

    switch((icCmmSignature)m_Header.cmmId) {
    //Account for registered CMM's as well:
    case icSigUnknownCmm:
    case icSigAdobe:
    case icSigAgfa:
    case icSigApple:
    case icSigApple_Mistake:
    case icSigColorGear:
    case icSigColorGearLite:
    case icSigColorGearC:
    case icSigECO3:
    case icSigEFI:
    case icSigExactScan:
    case icSigFujiFilm:
    case icSigHarlequinRIP:
    case icSigArgyllCMS:
    case icSigLogoSync:
    case icSigHeidelberg:
    case icSigLinoColor:
    case icSigMonaco:
    case icSigLittleCMS:
    case icSigKodak:
    case icSigKonicaMinolta:
    case icSigWindowsCMS:
    case icSigMutoh:
    case icSigRefIccMAX:
    case icSigDemoIccMAX:
	case icSigIccDEV:
    case icSigRolfGierling:
    case icSigSampleICC:
    case icSigToshiba:
    case icSigTheImagingFactory:
    case icSigVivo:
    case icSigWareToGo:
    case icSigZoran:
    case icSigOnyxGraphics:
    case icSigReprointelligence:
    case icSigICC:
      break;

    default:
      sReport += icMsgValidateWarning;
      snprintf(buf, bufSize, "%s: Unregistered CMM signature.\n", Info.GetCmmSigName((icCmmSignature)m_Header.cmmId));
      sReport += buf;
      rv = icMaxStatus(rv, icValidateWarning);
    }

    // ICC.1:2022 7.2.15 (Table 23) and ICC.2:2023 7.2.17 (Table 20)
    // define 0 through 3. Compare the whole uInt32Number so the high 16
    // bits must also be zero.
    if (m_Header.renderingIntent > icAbsoluteColorimetric) {
      sReport += icMsgValidateCriticalError;
      snprintf(buf, bufSize, "%s: Unknown rendering intent!\n", Info.GetRenderingIntentName((icRenderingIntent)m_Header.renderingIntent));
      sReport += buf;
      rv = icMaxStatus(rv, icValidateCriticalError);
    }

    rv = icMaxStatus(rv, Info.CheckData(sReport, m_Header.illuminant, "Header Illuminant"));
    const bool isD50 = icIsIllumD50Approx(m_Header.illuminant);
    if (m_Header.version < icVersionNumberV5 && !isD50) {
      // Non-D50 here is non-critical: the PCS is D50-adapted by definition, so
      // the illuminant header field is informational and a CMM can ignore a
      // non-D50 value. Report as a warning rather than non-compliant.
      sReport += icMsgValidateWarning;
      sReport += "Non D50 Illuminant XYZ values";
      sReport +="\r\n";
      rv = icMaxStatus(rv, icValidateWarning);
    }
    else if (m_Header.version >= icVersionNumberV5 && m_Header.deviceClass == icSigLinkClass) {
      // ICC.2:2023 7.2.18 applies to the header even though a DeviceLink
      // uses the PCS field for its output colour space (7.2.9).
      if (!isD50 && !GetTag(icSigSpectralViewingConditionsTag, pParentProfile)) {
        sReport += icMsgValidateNonCompliant;
        sReport += "DeviceLink with a non-D50 PCS illuminant requires spectralViewingConditionsTag (svcn).\n";
        rv = icMaxStatus(rv, icValidateNonCompliant);
      }

      // Bit 0 identifies embedding in a file, not the type of container.
      if (!pParentProfile && (m_Header.flags & icEmbeddedProfileTrue)) {
        sReport += icMsgValidateWarning;
        sReport += "DeviceLink marked as embedded. Verify the container, as ICC.2 section 8.6 prohibits embedding in images.\n";
        rv = icMaxStatus(rv, icValidateWarning);
      }
    }
  }

  int sum=0, num = sizeof(m_Header.reserved) / sizeof(m_Header.reserved[0]);
  for (int i=0; i<num; i++) {
    sum += m_Header.reserved[i];
  }
  if (sum) {
    sReport += icMsgValidateNonCompliant;
    sReport += "Reserved value must be zero.\n";
    rv = icMaxStatus(rv, icValidateNonCompliant);
  }

  return rv;
}


/**
****************************************************************************
* Name: CIccProfile::CheckTagExclusion
* 
* Purpose: Some tags does not have a defined interpretation for a profile 
*           of a specific class. This function does these tests.
* 
* Return: 
*  true if test successful, else false.
*****************************************************************************
*/
bool CIccProfile::CheckTagExclusion(std::string &sReport) const
{
  bool rv = true;

  CIccInfo Info;
  const size_t bufSize = 128;
  icChar buf[bufSize];
  snprintf(buf, bufSize, "%s", Info.GetSigName(m_Header.deviceClass));
  if (m_Header.deviceClass!=icSigInputClass && m_Header.deviceClass!=icSigDisplayClass &&
      m_Header.deviceClass != icSigColorEncodingClass) {
    if (GetTag(icSigGrayTRCTag) || GetTag(icSigRedTRCTag) || GetTag(icSigGreenTRCTag) ||
       GetTag(icSigBlueTRCTag) || GetTag(icSigRedColorantTag) || GetTag(icSigGreenColorantTag) ||
       GetTag(icSigBlueColorantTag) ||
       (GetTag(icSigCicpTag) &&
        (m_Header.deviceClass != icSigColorSpaceClass ||
         m_Header.version < icVersionNumberV4_4 || m_Header.version >= icVersionNumberV5)))
    {
      sReport += icMsgValidateWarning;
      sReport += buf;
      sReport += "Tag exclusion test failed.\n";
      rv = false;
    }
  }

  switch(m_Header.deviceClass) {
  case icSigNamedColorClass:
    {
      if (GetTag(icSigAToB0Tag) || GetTag(icSigAToB1Tag) || GetTag(icSigAToB2Tag) ||
        GetTag(icSigBToA0Tag) || GetTag(icSigBToA1Tag) || GetTag(icSigBToA2Tag) ||
        GetTag(icSigProfileSequenceDescTag) || GetTag(icSigGamutTag))
      {
        sReport += icMsgValidateWarning;
        sReport += buf;
        sReport += "Tag exclusion test failed.\n";
        rv = false;
      }
      break;
    }

  case icSigMultiplexIdentificationClass:
  case icSigMultiplexLinkClass:
  case icSigMultiplexVisualizationClass:
    {
      if (GetTag(icSigAToB0Tag) || GetTag(icSigAToB1Tag) || GetTag(icSigAToB2Tag) ||
        GetTag(icSigBToA0Tag) || GetTag(icSigBToA1Tag) || GetTag(icSigBToA2Tag) ||
        GetTag(icSigProfileSequenceDescTag) || GetTag(icSigGamutTag) || GetTag(icSigNamedColor2Tag) || GetTag(icSigNamedColorTag))
      {
        sReport += icMsgValidateWarning;
        sReport += buf;
        sReport += "Tag exclusion test failed.\n";
        rv = false;
      }
      break;
    }
  case icSigAbstractClass:
    {
      if (GetTag(icSigNamedColor2Tag) || GetTag(icSigNamedColorTag) ||
        GetTag(icSigAToB1Tag) || GetTag(icSigAToB2Tag) ||
        GetTag(icSigBToA1Tag) || GetTag(icSigBToA2Tag) || GetTag(icSigGamutTag))
      {
        sReport += icMsgValidateWarning;
        sReport += buf;
        sReport += "Tag exclusion test failed.\n";
        rv = false;
      }
      break;
    }

  case icSigLinkClass:
    {
      if (GetTag(icSigMediaWhitePointTag) || GetTag(icSigNamedColor2Tag) || GetTag(icSigNamedColorTag) ||
        GetTag(icSigAToB1Tag) || GetTag(icSigAToB2Tag) ||
        GetTag(icSigBToA1Tag) || GetTag(icSigBToA2Tag) || GetTag(icSigGamutTag))
      {
        sReport += icMsgValidateWarning;
        sReport += buf;
        sReport += "Tag exclusion test failed.\n";
        rv = false;
      }
      break;
    }

  default:
    {
    }
  }

  return rv;
}


/**
****************************************************************************
* Name: CIccProfile::CheckTagTypes
* 
* Purpose: Check if tags have allowed tag types.
* 
* Return: 
*  icValidateOK if valid, or other error status.
*****************************************************************************
*/
icValidateStatus CIccProfile::CheckTagTypes(std::string &sReport) const
{
  icValidateStatus rv = icValidateOK;

  const size_t bufSize = 128;
  icChar buf[bufSize];
  CIccInfo Info;
  
  TagEntryList::const_iterator i;
  bool bV2TypeInV4 = false;
  for (i = m_Tags.begin(); i != m_Tags.end(); ++i) {
    icTagSignature tagsig = i->TagInfo.sig;

    icTagTypeSignature typesig = icSigUnknownType;
    icStructSignature structSig = icSigUnknownStruct;
    icArraySignature arraySig = icSigUnknownArray;

    // missing the internal tag data would cause a problem, issue #322
    if (i->pTag) {
      typesig = i->pTag->GetType();
      structSig = i->pTag->GetTagStructType();
      arraySig = i->pTag->GetTagArrayType();
    }

    snprintf(buf, bufSize, "%s", Info.GetSigName(tagsig));
    if (!IsTypeValid(tagsig, typesig, structSig, arraySig)) {
      // An invalid tag type that is actually an ICC v2-era type appearing in a
      // profile declaring v4 or later almost always means the version number is
      // wrong (a v2 profile mislabeled as v4), not that the tag data is corrupt.
      // The data is usable, so report it as a warning with version context
      // rather than flagging it non-compliant.
      bool bVersionLegacyType =
        (m_Header.version >= icVersionNumberV4) &&
        (typesig == icSigTextDescriptionType ||
         (typesig == icSigTextType && tagsig == icSigCopyrightTag));

      if (bVersionLegacyType) {
        sReport += icMsgValidateWarning;
        sReport += buf;
        snprintf(buf, bufSize, " %s: ICC v2 tag type not valid in the declared profile version.\n",
                 Info.GetTagTypeSigName(typesig));
        sReport += buf;
        rv = icMaxStatus(rv, icValidateWarning);
        bV2TypeInV4 = true;
      }
      else {
        sReport += icMsgValidateNonCompliant;
        sReport += buf;
        snprintf(buf,bufSize, " %s: Invalid tag type (Might be critical!).\n", Info.GetTagTypeSigName(typesig));
        sReport += buf;
        rv = icMaxStatus(rv, icValidateNonCompliant);
      }
    }
  }

  if (bV2TypeInV4) {
    snprintf(buf, bufSize,
             "Profile declares version %s but uses ICC v2 tag types; the profile version number may be incorrect.\n",
             Info.GetVersionName(m_Header.version));
    sReport += icMsgValidateWarning;
    sReport += buf;
    rv = icMaxStatus(rv, icValidateWarning);
  }

  return rv;
}


/**
****************************************************************************
* Name: CIccProfile::IsTypeValid
* 
* Purpose: Check if tags have allowed tag types.
* 
* Return: 
*  true if valid, else false.
*****************************************************************************
*/
bool CIccProfile::IsTypeValid(icTagSignature tagSig, icTagTypeSignature typeSig, 
                              icStructSignature structSig/*=icSigUnknownStruct*/,
                              icArraySignature arraySig/*=icSigUnknownStruct*/) const
{
  switch(tagSig) {
    // A to B tags
  case icSigAToB0Tag:
  case icSigAToB1Tag:
  case icSigAToB2Tag:
    {
      switch(typeSig) {
      // ICC.2 AToB0-2Tag do not list lut8Type or lut16Type; those are ICC.1
      // types (#3065).
      case icSigLut8Type:
      case icSigLut16Type:
        return m_Header.version < icVersionNumberV5;

      case icSigLutAtoBType:
        if (m_Header.version >= icVersionNumberV4)
          return true;
        else
          return false;

      case icSigMultiProcessElementType:
        if (m_Header.version >= icVersionNumberV5)
          return true;
        else
          return false;

      // ICC.2:2023 9.2.1-9.2.4 permit lutAToBType or multiProcessElementsType
      // only.  A brdfTransformStructure belongs in the BRDF parameter tags, so
      // a tagStructType falls to the default and is refused (#3080).

      default:
        return false;
      }
    }

  case icSigAToB3Tag:
    {
      if (m_Header.version < icVersionNumberV5)
        return false;

      switch(typeSig) {
        // ICC.2 AToB3Tag does not list lut8Type or lut16Type (#3065).
        case icSigLut8Type:
        case icSigLut16Type:
          return false;

        case icSigLutAtoBType:
          if (m_Header.version >= icVersionNumberV4)
            return true;
          else
            return false;

        case icSigMultiProcessElementType:
          if (m_Header.version >= icVersionNumberV5)
            return true;
          else
            return false;

        // No tagStructType here either: ICC.2:2023 9.2.4 (#3080).

        default:
          return false;
      }
    }

    // B to A tags
  case icSigBToA0Tag:
  case icSigBToA1Tag:
  case icSigBToA2Tag:
  case icSigGamutTag:
  case icSigPreview0Tag:
  case icSigPreview1Tag:
  case icSigPreview2Tag:  
    {
      switch(typeSig) {
      // ICC.2 BToA0-2Tag do not list lut8Type or lut16Type (#3065).  gamutTag
      // and the preview tags are ICC.1 tags.
      case icSigLut8Type:
      case icSigLut16Type:
        if (m_Header.version >= icVersionNumberV5 &&
            (tagSig == icSigBToA0Tag || tagSig == icSigBToA1Tag ||
             tagSig == icSigBToA2Tag))
          return false;
        return true;

      // ICC.1 preview0Tag (device to PCS to device) also permits lutAToBType;
      // preview1Tag, preview2Tag and gamutTag do not (#3065).
      case icSigLutAtoBType:
        return tagSig == icSigPreview0Tag &&
               m_Header.version >= icVersionNumberV4;

      case icSigLutBtoAType:
        if (m_Header.version >= icVersionNumberV4)
          return true;
        else
          return false;

      case icSigMultiProcessElementType:
        if (m_Header.version >= icVersionNumberV5)
          return true;
        else
          return false;

//       case icSigTagStructType:
//         if (m_Header.version >= icVersionNumberV5 &&
//           structSig==icSigBRDFStruct)
//           return true;
//         else
//           return false;

      default:
        return false;
      }
    }

  case icSigBToA3Tag:
    {
      if (m_Header.version < icVersionNumberV5)
        return false;

      switch(typeSig) {
        // ICC.2 BToA3Tag does not list lut8Type or lut16Type (#3065).
        case icSigLut8Type:
        case icSigLut16Type:
          return false;

        case icSigLutBtoAType:
          if (m_Header.version >= icVersionNumberV4)
            return true;
          else
            return false;

        case icSigMultiProcessElementType:
          if (m_Header.version >= icVersionNumberV5)
            return true;
          else
            return false;

          //       case icSigTagStructType:
          //         if (m_Header.version >= icVersionNumberV5 &&
          //           structSig==icSigBRDFStruct)
          //           return true;
          //         else
          //           return false;

        default:
          return false;
      }
    }

  // ICC.1 defines DToB3Tag and BToD3Tag alongside DToB0-2 and BToD0-2; they
  // used to share the v5-only row below (#3065).
  case icSigDToB0Tag:
  case icSigDToB1Tag:
  case icSigDToB2Tag:
  case icSigDToB3Tag:
  case icSigBToD0Tag:
  case icSigBToD1Tag:
  case icSigBToD2Tag:
  case icSigBToD3Tag:
    {
      if (m_Header.version < icVersionNumberV4_2)
        return false; 

      if (typeSig!=icSigMultiProcessElementType)
        return false;
      return true;
    }

  case icSigAToM0Tag:
  case icSigMToA0Tag:
  case icSigMToB0Tag:
  case icSigMToB1Tag:
  case icSigMToB2Tag:
  case icSigMToB3Tag:
  case icSigMToS0Tag:
  case icSigMToS1Tag:
  case icSigMToS2Tag:
  case icSigMToS3Tag:
  case icSigBRDFAToB0Tag:
  case icSigBRDFAToB1Tag:
  case icSigBRDFAToB2Tag:
  case icSigBRDFAToB3Tag:
  case icSigBRDFDToB0Tag:
  case icSigBRDFDToB1Tag:
  case icSigBRDFDToB2Tag:
  case icSigBRDFDToB3Tag:
    {
      if (m_Header.version < icVersionNumberV5)
        return false; 

      if (typeSig!=icSigMultiProcessElementType)
        return false;
      return true;
    }


  case icSigGamutBoundaryDescription0Tag:
  case icSigGamutBoundaryDescription1Tag:
  case icSigGamutBoundaryDescription2Tag:
  case icSigGamutBoundaryDescription3Tag:
    {
      if (typeSig!=icSigGamutBoundaryDescType)
        return false;
      return true;
    }

  case icSigBrdfColorimetricParameter0Tag:
  case icSigBrdfColorimetricParameter1Tag:
  case icSigBrdfColorimetricParameter2Tag:
  case icSigBrdfColorimetricParameter3Tag:
  case icSigBrdfSpectralParameter0Tag:
  case icSigBrdfSpectralParameter1Tag:
  case icSigBrdfSpectralParameter2Tag:
  case icSigBrdfSpectralParameter3Tag:
  // ICC.2:2023 9.2.30 to 9.2.37
  case icSigBRDFMToB0Tag:
  case icSigBRDFMToB1Tag:
  case icSigBRDFMToB2Tag:
  case icSigBRDFMToB3Tag:
  case icSigBRDFMToS0Tag:
  case icSigBRDFMToS1Tag:
  case icSigBRDFMToS2Tag:
  case icSigBRDFMToS3Tag:
  {
      if (structSig==icSigBRDFStruct)
        return true;
      else
        return false;
    }

    // Matrix column tags - XYZ types
  case icSigBlueMatrixColumnTag:
  case icSigGreenMatrixColumnTag:
  case icSigRedMatrixColumnTag:
  case icSigLuminanceTag:
  case icSigMediaWhitePointTag:
  case icSigMediaBlackPointTag:
    {
      if (typeSig!=icSigXYZType) {
        return false;
      }
      else return true;
    }

    // TRC tags
  case icSigBlueTRCTag:
  case icSigGreenTRCTag:
  case icSigRedTRCTag:
  case icSigGrayTRCTag:
    {
      switch(typeSig) {
      case icSigCurveType:
      case icSigParametricCurveType:
        return true;

      default:
        return false;
      }
    }

  case icSigCalibrationDateTimeTag:
    {
      if (typeSig!=icSigDateTimeType)
        return false;
      else return true;
    }

  case icSigCharTargetTag:
    {
      if (m_Header.version >= icVersionNumberV5) {
        if (typeSig != icSigUtf8TextType &&
            typeSig != icSigZipUtf8TextType)
          return false;
        return true;
      }
      else {
        if (typeSig != icSigTextType)
          return false;
        return true;
      }
    }

  case icSigChromaticAdaptationTag:
    {
      if (typeSig!=icSigS15Fixed16ArrayType)
        return false;
      else return true;
    }

  case icSigChromaticityTag:
    {
      if (typeSig!=icSigChromaticityType)
        return false;
      else return true;
    }

  case icSigCicpTag:
    {
      if (typeSig != icSigCicpType)
        return false;
      else if (m_Header.version < icVersionNumberV4_4)
        return false;

      return true;
    }

  case icSigColorantInfoTag:
  case icSigColorantInfoOutTag:
  {
    //if (arraySig == icSigColorantInfoArray)
    //  return true;
    //else return true;
    return true;
  }

  case icSigColorantOrderTag:
  case icSigColorantOrderOutTag:
    {
      if (typeSig!=icSigColorantOrderType)
        return false;
      else return true;
    }

  case icSigColorantTableTag:
  case icSigColorantTableOutTag:
    {
      if (typeSig!=icSigColorantTableType)
        return false;
      else return true;
    }

    // Multi-localized Unicode type tags
  case icSigCopyrightTag:
    {
      // ICC.2 9.2.56 permits multiLocalizedUnicodeType, textType and utf8Type.
      if (m_Header.version>=icVersionNumberV5) {
        if (typeSig!=icSigMultiLocalizedUnicodeType &&
            typeSig!=icSigTextType &&
            typeSig!=icSigUtf8TextType)
          return false;
        else return true;
      }
      else if (m_Header.version>=icVersionNumberV4) {
        if (typeSig!=icSigMultiLocalizedUnicodeType)
          return false;
        else return true;
      }
      else {
        if (typeSig!=icSigTextType)
          return false;
        else return true;
      }
    }

  case icSigCxFTag:
    {
      if (m_Header.version >= icVersionNumberV5) {
        if (typeSig != icSigUtf8TextType &&
            typeSig != icSigZipUtf8TextType)
          return false;
        return true;
      }
      else {
        if (typeSig != icSigUtf8TextType &&
            typeSig != icSigZipUtf8TextType &&
            typeSig != icSigZipXMLType &&
            typeSig != icSigZipXmlType)
          return false;
        return true;
      }
    }

  case icSigColorSpaceNameTag:
    {
      if (typeSig!=icSigUtf8TextType)
        return false;
      return true;	  
    }

  case icSigReferenceNameTag:
    {
      if (typeSig!=icSigUtf8TextType)
        return false;
      return true;	  	  
    }

  case icSigColorEncodingParamsTag:
    {
      if (m_Header.version >= icVersionNumberV5 &&
          structSig==icSigColorEncodingParamsSruct)
        return true;

      return false;
    }

  case icSigViewingCondDescTag:
  case icSigDeviceMfgDescTag:
  case icSigDeviceModelDescTag:
  case icSigProfileDescriptionTag:
    {
      if (m_Header.version>=icVersionNumberV4) {
        if (typeSig!=icSigMultiLocalizedUnicodeType)
          return false;
        else return true;
      }
      else {
        if (typeSig!=icSigTextDescriptionType)
          return false;
        else return true;
      }
    }

  case icSigMeasurementTag:
    {
      if (typeSig!=icSigMeasurementType)
        return false;
      else return true;
    }

  // ICC.2-2023 8.10 (#2562): each spelling of the named colour tag belongs to one
  // version.  The other version's spelling is an unrecognized tag there, so it is
  // not type-checked here; CheckRequiredTags reports the missing tag instead.
  case icSigNamedColorTag:
    {
      if (m_Header.version < icVersionNumberV5)
        return true;

      // 13.2.1: a tagArrayType whose array type identifier is 'ncol'.
      return arraySig==icSigNamedColorArray;
    }

  case icSigNamedColor2Tag:
    {
      if (m_Header.version >= icVersionNumberV5)
        return true;

      return typeSig==icSigNamedColor2Type;
    }

  case icSigOutputResponseTag:
    {
      if (typeSig!=icSigResponseCurveSet16Type)
        return false;
      else return true;
    }

  case icSigProfileSequenceDescTag:
    {
      if (typeSig!=icSigProfileSequenceDescType)
        return false;
      else return true;
    }

  case icSigTechnologyTag:
  case icSigPerceptualRenderingIntentGamutTag:
  case icSigSaturationRenderingIntentGamutTag:
    {
      if (typeSig!=icSigSignatureType)
        return false;
      else return true;
    }

  case icSigSpectralViewingConditionsTag:
    // ICC.2:2023 9.2.111 specifies a single permitted tag type.
    return typeSig == icSigSpectralViewingConditionsType;

  case icSigViewingConditionsTag:
    {
      if (typeSig!=icSigViewingConditionsType)
        return false;
      else return true;
    }

  case icSigMultiplexTypeArrayTag:
    {
      if (typeSig!=icSigTagArrayType || 
          arraySig!=icSigUtf8TextTypeArray)
        return false;
      else
        return true;
    }

  case icSigMultiplexDefaultValuesTag:
    {
      if (typeSig!=icSigUInt8ArrayType &&
          typeSig!=icSigUInt16ArrayType &&
          typeSig!=icSigFloat16ArrayType &&
          typeSig!=icSigFloat32ArrayType)
        return false;
      else
        return true;
    }

  case icSigSurfaceMapTag:
  {
    if (typeSig != icSigEmbeddedHeightImageType && typeSig != icSigEmbeddedNormalImageType)
      return false;
    else return true;
  }

  case icSigDeviceSpectralRangeTag:
    {
      // Extended device colour space amendment (9.2.x): the deviceSpectralRangeTag
      // carries a spectralRangeType and is only defined for iccMAX (v5) profiles.
      if (m_Header.version >= icVersionNumberV5 && typeSig==icSigSpectralRangeType)
        return true;
      else
        return false;
    }

  case icSigDevicePccTag:
    {
      // Extended device colour space amendment (9.2.x+1): the devicePccTag carries
      // a tagStructType of profileConnectionConditionsStructure ('pcc ').
      if (m_Header.version >= icVersionNumberV5 &&
          typeSig==icSigTagStructType && structSig==icSigProfileConnectionConditionsStruct)
        return true;
      else
        return false;
    }

  // Public tags with one permitted type.  Without a row they took the
  // private-tag default and accepted any type (#3065).
  case icSigMetaDataTag:
    return typeSig == icSigDictType;

  case icSigProfileSequceIdTag:
    return typeSig == icSigProfileSequceIdType;

  case icSigColorimetricIntentImageStateTag:
    return typeSig == icSigSignatureType;

  case icSigHeadroomAdaptiveGainCurveTag:
    // ICC.1 HAGC amendment 1.1-1.2. The payload remains opaque.
    return typeSig == icSigHeadroomAdaptiveGainCurveType;

  //The Private Tag case
  default:
    {
      return true;
    }
  }
}


/**
 ****************************************************************************
 * Name: CIccProfile::HasDeviceToPcsTransform
 *
 * Purpose: Report whether the profile carries one or more of the device-to-PCS
 *  transform tags ICC.2-2023 8.3, 8.4, 8.5 and 8.8 offer: AToB0-3 and DToB0-3.
 *
 * Return: true if at least one is present.
 *****************************************************************************
 */
bool CIccProfile::HasDeviceToPcsTransform() const
{
  return GetTag(icSigAToB0Tag) || GetTag(icSigAToB1Tag) ||
         GetTag(icSigAToB2Tag) || GetTag(icSigAToB3Tag) ||
         GetTag(icSigDToB0Tag) || GetTag(icSigDToB1Tag) ||
         GetTag(icSigDToB2Tag) || GetTag(icSigDToB3Tag);
}


/**
 ****************************************************************************
 * Name: CIccProfile::HasPcsToDeviceTransform
 *
 * Purpose: Report whether the profile carries one or more of the PCS-to-device
 *  transform tags ICC.2-2023 8.4, 8.5 and 8.8 require: BToA0-3 and BToD0-3.
 *
 * Return: true if at least one is present.
 *****************************************************************************
 */
bool CIccProfile::HasPcsToDeviceTransform() const
{
  return GetTag(icSigBToA0Tag) || GetTag(icSigBToA1Tag) ||
         GetTag(icSigBToA2Tag) || GetTag(icSigBToA3Tag) ||
         GetTag(icSigBToD0Tag) || GetTag(icSigBToD1Tag) ||
         GetTag(icSigBToD2Tag) || GetTag(icSigBToD3Tag);
}


/**
 ****************************************************************************
 * Name: CIccProfile::CheckRequiredTags
 * 
 * Purpose: Check if the Profile has the required tags 
 *  for the specified Profile/Device class.
 * 
 * Return: 
 *  icValidateOK if valid, or other error status.
 *****************************************************************************
 */
icValidateStatus CIccProfile::CheckRequiredTags(std::string &sReport, const CIccProfile *pParentProfile) const
{
  if (m_Tags.size() <= 0) {
    sReport += icMsgValidateCriticalError;
    sReport += "No tags present.\n";
    return icValidateCriticalError;
  }

  icValidateStatus rv = icValidateOK;

  icProfileClassSignature sig = m_Header.deviceClass;

  if (m_Header.deviceClass==icSigColorEncodingClass) {
    if (!GetTag(icSigReferenceNameTag)) {
      sReport += icMsgValidateNonCompliant;
      sReport += "Required tags missing.\n";
      rv = icMaxStatus(rv, icValidateNonCompliant);
    }
    else {
      // The referenceNameTag decides what else is required (ICC.2:2023,
      // ColorEncodingSpace profile, 8.7; referenceNameTag, 9.2.108;
      // colorSpaceNameTag, 9.2.50).  "ISO 22028-1" means the profile defines the
      // encoding itself, so colorEncodingParamsTag and colorSpaceNameTag are both
      // required.  Any other name is a registry encoding, where colorSpaceNameTag
      // is optional but, when present, shall contain the same text.  Only the
      // presence of referenceNameTag was checked before (#1993).
      const CIccTag *pRefTag = FindTagConst(icSigReferenceNameTag);
      const CIccTag *pNameTag = FindTagConst(icSigColorSpaceNameTag);
      const icUChar *szRef = (pRefTag && pRefTag->GetType()==icSigUtf8TextType) ?
                               ((const CIccTagUtf8Text*)pRefTag)->GetText() : NULL;
      const icUChar *szName = (pNameTag && pNameTag->GetType()==icSigUtf8TextType) ?
                                ((const CIccTagUtf8Text*)pNameTag)->GetText() : NULL;

      if (szRef && !strcmp((const char*)szRef, "ISO 22028-1")) {
        if (!GetTag(icSigColorEncodingParamsTag)) {
          sReport += icMsgValidateNonCompliant;
          sReport += "referenceNameTag is \"ISO 22028-1\" but colorEncodingParamsTag is missing.\n";
          rv = icMaxStatus(rv, icValidateNonCompliant);
        }
        if (!pNameTag) {
          sReport += icMsgValidateNonCompliant;
          sReport += "referenceNameTag is \"ISO 22028-1\" but colorSpaceNameTag is missing.\n";
          rv = icMaxStatus(rv, icValidateNonCompliant);
        }
      }
      else if (szRef && szName && strcmp((const char*)szRef, (const char*)szName)) {
        sReport += icMsgValidateNonCompliant;
        sReport += "colorSpaceNameTag does not contain the same text as referenceNameTag.\n";
        rv = icMaxStatus(rv, icValidateNonCompliant);
      }
    }
    return rv;
  }
  else {
    if (!pParentProfile && (!GetTag(icSigProfileDescriptionTag, pParentProfile) ||
        !GetTag(icSigCopyrightTag, pParentProfile))) {
         sReport += icMsgValidateNonCompliant;
         sReport += "Required tags missing.\n";
         rv = icMaxStatus(rv, icValidateNonCompliant);
    }

    if (sig != icSigLinkClass && sig != icSigMultiplexIdentificationClass && sig != icSigMultiplexLinkClass) {
      if ((m_Header.version<icVersionNumberV5 || m_Header.pcs != 0) && !GetTag(icSigMediaWhitePointTag, pParentProfile)) {
        sReport += icMsgValidateCriticalError;
        sReport += "Media white point tag missing.\n";
        rv = icMaxStatus(rv, icValidateCriticalError);
      }
    }
  }

  if (m_Header.version<icVersionNumberV5) {
    switch(sig) {
      case icSigInputClass:
        if (m_Header.colorSpace == icSigGrayData) {
          if (!GetTag(icSigGrayTRCTag)) {
            sReport += icMsgValidateCriticalError;
            sReport += "Gray TRC tag missing.\n";
            rv = icMaxStatus(rv, icValidateCriticalError);
          }
        }
        else {
          if (!GetTag(icSigAToB0Tag)) {
            if (!GetTag(icSigRedMatrixColumnTag) || !GetTag(icSigGreenMatrixColumnTag) ||
               !GetTag(icSigBlueMatrixColumnTag) || !GetTag(icSigRedTRCTag) ||
               !GetTag(icSigGreenTRCTag) || !GetTag(icSigBlueTRCTag)) {
                 sReport += icMsgValidateCriticalError;
                 sReport += "Critical tag(s) missing.\n";
                 rv = icMaxStatus(rv, icValidateCriticalError);
               }
          }
        }
        break;

      case icSigDisplayClass:
        if (m_Header.colorSpace == icSigGrayData) {
          if (!GetTag(icSigGrayTRCTag)) {
            sReport += icMsgValidateCriticalError;
            sReport += "Gray TRC tag missing.\n";
            rv = icMaxStatus(rv, icValidateCriticalError);
          }
        }
        else {
          if (!GetTag(icSigAToB0Tag) || !GetTag(icSigBToA0Tag)) {
            if (!GetTag(icSigRedMatrixColumnTag) || !GetTag(icSigGreenMatrixColumnTag) ||
               !GetTag(icSigBlueMatrixColumnTag) || !GetTag(icSigRedTRCTag) ||
               !GetTag(icSigGreenTRCTag) || !GetTag(icSigBlueTRCTag)) {
                 sReport += icMsgValidateCriticalError;
                 sReport += "Critical tag(s) missing.\n";
                 rv = icMaxStatus(rv, icValidateCriticalError);
               }
          }
        }
        break;

      case icSigOutputClass:
        if (m_Header.colorSpace == icSigGrayData) {
          if (!GetTag(icSigGrayTRCTag)) {
            sReport += icMsgValidateCriticalError;
            sReport += "Gray TRC tag missing.\n";
            rv = icMaxStatus(rv, icValidateCriticalError);
          }
        }
        else {
          if (!GetTag(icSigAToB0Tag) || !GetTag(icSigBToA0Tag) ||
             !GetTag(icSigAToB1Tag) || !GetTag(icSigBToA1Tag) ||
             !GetTag(icSigAToB2Tag) || !GetTag(icSigBToA2Tag)) {
               sReport += icMsgValidateCriticalError;
               sReport += "Critical tag(s) missing.\n";
               rv = icMaxStatus(rv, icValidateCriticalError);
             }

          if (!GetTag(icSigGamutTag) && m_Header.version < icVersionNumberV5) {
            sReport += icMsgValidateNonCompliant;
            sReport += "Gamut tag missing.\n";
            rv = icMaxStatus(rv, icValidateNonCompliant);
          }

          if (m_Header.version >= icVersionNumberV4) {
            switch (m_Header.colorSpace) {
              case icSig2colorData:
              case icSig3colorData:
              case icSig4colorData:
              case icSig5colorData:
              case icSig6colorData:
              case icSig7colorData:
              case icSig8colorData:
              case icSig9colorData:
              case icSig10colorData:
              case icSig11colorData:
              case icSig12colorData:
              case icSig13colorData:
              case icSig14colorData:
              case icSig15colorData:
                if (!GetTag(icSigColorantTableTag)) {
                  sReport += icMsgValidateNonCompliant;
                  sReport += "xCLR output profile is missing colorantTableTag\n";
                  rv = icMaxStatus(rv, icValidateNonCompliant);
                }
                break;

              default:
                break;
            }
          }
        }
        break;

      case icSigLinkClass:
        if (!GetTag(icSigAToB0Tag) || !GetTag(icSigProfileSequenceDescTag)) {
          sReport += icMsgValidateCriticalError;
          sReport += "Critical tag(s) missing.\n";
          rv = icMaxStatus(rv, icValidateCriticalError);
        }

        if (icIsSpaceCLR(m_Header.colorSpace)) {
          if (!GetTag(icSigColorantTableTag)) {
            sReport += icMsgValidateNonCompliant;
            sReport += "Required tag(s) missing.\n";
            rv = icMaxStatus(rv, icValidateNonCompliant);
          }
        }

        if (icIsSpaceCLR(m_Header.pcs)) {
          if (!GetTag(icSigColorantTableOutTag)) {
            sReport += icMsgValidateNonCompliant;
            sReport += "Required tag(s) missing.\n";
            rv = icMaxStatus(rv, icValidateNonCompliant);
          }
        }
        break;

      case icSigColorSpaceClass:
        if (!GetTag(icSigAToB0Tag) || !GetTag(icSigBToA0Tag)) {
          sReport += icMsgValidateCriticalError;
          sReport += "Critical tag(s) missing.\n";
          rv = icMaxStatus(rv, icValidateCriticalError);
        }
        break;

      case icSigAbstractClass:
        if (!GetTag(icSigAToB0Tag)) {
          sReport += icMsgValidateCriticalError;
          sReport += "Critical tag(s) missing.\n";
          rv = icMaxStatus(rv, icValidateCriticalError);
        }
        break;

      case icSigNamedColorClass:
        if (!GetTag(icSigNamedColor2Tag)) {
          sReport += icMsgValidateCriticalError;
          sReport += "Critical tag(s) missing.\n";
          rv = icMaxStatus(rv, icValidateCriticalError);
        }

        break;

      default:
        sReport += icMsgValidateCriticalError;
        sReport += "Unknown Profile Class.\n";
        rv = icMaxStatus(rv, icValidateCriticalError);
        break;
    }
  }
  else {
    switch(sig) {
      case icSigInputClass:
        // A profile whose only PCS is spectral has the same required tags.
        if (m_Header.pcs || m_Header.spectralPCS) {
          if (m_Header.colorSpace == icSigGrayData) {
            if (!HasDeviceToPcsTransform() && !GetTag(icSigGrayTRCTag)) {
              sReport += icMsgValidateCriticalError;
              sReport += "Critical tag(s) missing.\n";
              rv = icMaxStatus(rv, icValidateCriticalError);
            }
          }
          else {
            // ICC.2-2023 8.3: one or more of AToB0-3 or DToB0-3.  AToB2 and the
            // four DToB tags were absent from this test.
            if (!HasDeviceToPcsTransform()) {
              if (!GetTag(icSigRedMatrixColumnTag) || !GetTag(icSigGreenMatrixColumnTag) ||
                !GetTag(icSigBlueMatrixColumnTag) || !GetTag(icSigRedTRCTag) ||
                !GetTag(icSigGreenTRCTag) || !GetTag(icSigBlueTRCTag)) {
                  sReport += icMsgValidateCriticalError;
                  sReport += "Critical tag(s) missing.\n";
                  rv = icMaxStatus(rv, icValidateCriticalError);
              }
            }
          }
        }
        break;

      case icSigDisplayClass:
        // A profile whose only PCS is spectral has the same required tags.
        if (m_Header.pcs || m_Header.spectralPCS) {
          if (m_Header.colorSpace == icSigGrayData) {
            // ICC.2-2023 8.4: one or more A-side tags and one or more B-side tags.
            if ((!HasDeviceToPcsTransform() || !HasPcsToDeviceTransform()) &&
                !GetTag(icSigGrayTRCTag)) {
              sReport += icMsgValidateCriticalError;
              sReport += "Critical tag(s) missing.\n";
              rv = icMaxStatus(rv, icValidateCriticalError);
            }
          }
          else {
            // ICC.2-2023 8.4: one or more A-side tags and one or more B-side tags.
            if (!HasDeviceToPcsTransform() || !HasPcsToDeviceTransform()) {
              if (!GetTag(icSigRedMatrixColumnTag) || !GetTag(icSigGreenMatrixColumnTag) ||
                !GetTag(icSigBlueMatrixColumnTag) || !GetTag(icSigRedTRCTag) ||
                !GetTag(icSigGreenTRCTag) || !GetTag(icSigBlueTRCTag)) {
                  sReport += icMsgValidateCriticalError;
                  sReport += "Critical tag(s) missing.\n";
                  rv = icMaxStatus(rv, icValidateCriticalError);
              }
            }
          }
        }
        break;

      case icSigOutputClass:
        // A profile whose only PCS is spectral has the same required tags.
        if (m_Header.pcs || m_Header.spectralPCS) {
          if (m_Header.colorSpace == icSigGrayData) {
            // ICC.2-2023 8.5: one or more A-side tags and one or more B-side tags.
            if ((!HasDeviceToPcsTransform() || !HasPcsToDeviceTransform()) &&
                !GetTag(icSigGrayTRCTag)) {
              sReport += icMsgValidateCriticalError;
              sReport += "Critical tag(s) missing.\n";
              rv = icMaxStatus(rv, icValidateCriticalError);
            }
          }
          else {
            // ICC.2-2023 8.5: one or more A-side tags and one or more B-side tags.
            if (!HasDeviceToPcsTransform() || !HasPcsToDeviceTransform()) {
                sReport += icMsgValidateCriticalError;
                sReport += "Critical tag(s) missing.\n";
                rv = icMaxStatus(rv, icValidateCriticalError);
            }

            if (!GetTag(icSigGamutTag) && m_Header.version < icVersionNumberV5) {
              sReport += icMsgValidateNonCompliant;
              sReport += "Gamut tag missing.\n";
              rv = icMaxStatus(rv, icValidateNonCompliant);
            }

            if (m_Header.version >= 0x04000000L) {
              switch (m_Header.colorSpace) {
              case icSig2colorData:
              case icSig3colorData:
              case icSig4colorData:
              case icSig5colorData:
              case icSig6colorData:
              case icSig7colorData:
              case icSig8colorData:
              case icSig9colorData:
              case icSig10colorData:
              case icSig11colorData:
              case icSig12colorData:
              case icSig13colorData:
              case icSig14colorData:
              case icSig15colorData:
                // ICC.2-2023 8.5 names colorantInfoTag "a recommended tag" for
                // an xCLR or ncXXXX colour space, and never requires
                // colorantTableTag, which it does not name here at all.  A
                // recommendation is not a conformance requirement, so this warns
                // rather than reporting non-compliance, and either tag satisfies
                // it.
                if (!GetTag(icSigColorantInfoTag) && !GetTag(icSigColorantTableTag)) {
                  sReport += icMsgValidateWarning;
                  sReport += "xCLR output profile has neither the recommended colorantInfoTag nor a colorantTableTag\n";
                  rv = icMaxStatus(rv, icValidateWarning);
                }
                break;

              default:
                break;
              }
            }
          }
        }
        break;

      case icSigLinkClass:
        // ICC.2:2023 8.6 requires AToB0 or DToB0. For xCLR and ncXXXX
        // endpoints it recommends colorantInfo[Out]Tag. The legacy
        // colorantTable[Out]Tag requirements apply to ICC.1 links only.
        if (!GetTag(icSigAToB0Tag) && !GetTag(icSigDToB0Tag)){
          sReport += icMsgValidateCriticalError;
          sReport += "Critical tag(s) missing.\n";
          rv = icMaxStatus(rv, icValidateCriticalError);
        }
        break;

      case icSigColorSpaceClass:
        // ICC.2-2023 8.8: one or more of AToB0-3 or DToB0-3, and one or more of
        // BToA0-3 or BToD0-3.  Only AToB0/1/3 and BToA0/1/3 were accepted, and
        // a profile whose only PCS is spectral was not checked.
        if (m_Header.pcs || m_Header.spectralPCS) {
          if (!HasDeviceToPcsTransform() || !HasPcsToDeviceTransform()) {
            sReport += icMsgValidateCriticalError;
            sReport += "Critical tag(s) missing.\n";
            rv = icMaxStatus(rv, icValidateCriticalError);
          }
        }
        break;

      case icSigAbstractClass:
        // ICC.2-2023 8.9: one or more of AToB0Tag, DToB0Tag.  AToB3Tag was
        // accepted in place of DToB0Tag, and a profile whose only PCS is
        // spectral was not checked.
        //
        // ICC.2-2023 7.2.9 narrows that for one header: "When the
        // profile/device class is an Abstract profile and the value of the PCS
        // field is zero, the data field is non-zero, and the spectral PCS
        // signature is non-zero then the abstract transform shall be defined by
        // the DToB0 tag".  The same clause says "The PCS for AToBx/BToAx tags
        // shall always be defined by the PCS field", so with a zero PCS an
        // AToB0Tag has no B side and cannot stand in for the DToB0Tag.  The
        // maintainers confirmed the DToB0Tag is normatively required there.  The
        // enclosing test already guarantees a non-zero spectral PCS whenever
        // the PCS field is zero, so the third condition needs no test of its own.
        if (m_Header.pcs || m_Header.spectralPCS) {
          bool bNeedDToB0 = !m_Header.pcs && m_Header.colorSpace;
          if (!GetTag(icSigDToB0Tag) && (bNeedDToB0 || !GetTag(icSigAToB0Tag))) {
            sReport += icMsgValidateCriticalError;
            sReport += "Critical tag(s) missing.\n";
            rv = icMaxStatus(rv, icValidateCriticalError);
          }
        }
        break;

      case icSigNamedColorClass:
        // ICC.2-2023 8.10 (#2562): a v5 NamedColor profile shall contain
        // namedColorTag.  namedColor2Tag is ICC.1's spelling and at v5 is
        // an unrecognized tag, not a substitute for it.
        if (!GetTag(icSigNamedColorTag)) {
          sReport += icMsgValidateCriticalError;
          sReport += "Critical tag(s) missing.\n";
          rv = icMaxStatus(rv, icValidateCriticalError);
        }
        break;

      case icSigMultiplexIdentificationClass:
        // ICC.2-2023 8.11 lists AToM0Tag and multiplexTypeArrayTag as two
        // separate "shall" bullets, so both are required, not either.
        if (!GetTag(icSigAToM0Tag) || !GetTag(icSigMultiplexTypeArrayTag)) {
          sReport += icMsgValidateCriticalError;
          sReport += "Critical tag missing.\n";
          rv = icMaxStatus(rv, icValidateCriticalError);
        }
        break;

      case icSigMultiplexVisualizationClass:
        // ICC.2-2023 8.13: one or more of MToB0-3 or MToS0-3, AND a
        // multiplexTypeArrayTag.  Only MToB0 and MToS0 were accepted here.
        if ((!GetTag(icSigMToB0Tag) && !GetTag(icSigMToB1Tag) &&
             !GetTag(icSigMToB2Tag) && !GetTag(icSigMToB3Tag) &&
             !GetTag(icSigMToS0Tag) && !GetTag(icSigMToS1Tag) &&
             !GetTag(icSigMToS2Tag) && !GetTag(icSigMToS3Tag)) ||
            !GetTag(icSigMultiplexTypeArrayTag)) {
          sReport += icMsgValidateCriticalError;
          sReport += "Critical tag(s) missing.\n";
          rv = icMaxStatus(rv, icValidateCriticalError);
        }
        break;

      case icSigMultiplexLinkClass:
        // ICC.2-2023 8.12 lists MToA0Tag and multiplexTypeArrayTag as two
        // separate "shall" bullets, so both are required, not either.
        if (!GetTag(icSigMToA0Tag) || !GetTag(icSigMultiplexTypeArrayTag)) {
          sReport += icMsgValidateCriticalError;
          sReport += "Critical tag(s) missing.\n";
          rv = icMaxStatus(rv, icValidateCriticalError);
        }
        break;

      default:
        sReport += icMsgValidateCriticalError;
        sReport += "Unknown Profile Class.\n";
        rv = icMaxStatus(rv, icValidateCriticalError);
        break;
    }

  }

  if (!CheckTagExclusion(sReport)) {
    rv = icMaxStatus(rv, icValidateWarning);
  }

  return rv;
}

/**
 *****************************************************************************
 * Name: CIccProfile::CheckFileSize()
 * 
 * Purpose: Check the declared profile size and, from v4 onward, final alignment.
 * 
 * Args: 
 * 
 * Return: 
 *  true - size matches,
 *  false - size mismatches
 ******************************************************************************
 */
bool CIccProfile::CheckFileSize(CIccIO *pIO) const
{
  if (!pIO)
    return false;

  int64_t curPos = pIO->Tell();
  if (curPos < 0)
    return false;

  if (pIO->Seek(0, icSeekEnd) < 0)
    return false;

  int64_t endPos = pIO->Tell();
  if (endPos < 0) {
    pIO->Seek(curPos, icSeekSet);
    return false;
  }

  if (pIO->Seek(curPos, icSeekSet) < 0)
    return false;

  if ((uint64_t)endPos > (uint64_t)std::numeric_limits<size_t>::max())
    return false;

  size_t FileSize = (size_t)endPos;

  if (!FileSize)
    return false;

  if (FileSize != m_Header.size)
    return false;

  // ICC.1:2001-12, clause 6 includes the last tag in the padding requirement.
  return m_Header.version < icVersionNumberV4 || FileSize % 4 == 0;
}


/**
 ****************************************************************************
 * Name: CIccProfile::CheckTagLayout
 *
 * Purpose: Validate the structural layout of the tag table - areas the header
 *  and per-tag checks do not cover: padding between tags (up to three bytes,
 *  zero in v4 and later), overlapping tag data, and unused data after the last
 *  tag. These are non-critical: the profile is usable, but its layout deviates
 *  from the specification.
 *
 * Args:
 *  pIO - IO object positioned on the profile (used to inspect pad bytes and to
 *        determine the file size)
 *  sReport - string to append validation findings to
 *
 * Return:
 *  icValidateOK, or a warning / non-compliant status.
 *****************************************************************************
 */
icValidateStatus CIccProfile::CheckTagLayout(CIccIO *pIO, std::string &sReport) const
{
  // Loading an embedded profile rejects overlaps but tolerates padding warnings.
  return CheckProfileLayout(*this, pIO, sReport, icValidateWarning);
}

static icValidateStatus CheckProfileLayout(const CIccProfile &profile, CIccIO *pIO,
                                           std::string &sReport, icValidateStatus paddingStatus)
{
  icValidateStatus rv = icValidateOK;
  if (!pIO || profile.m_Tags.empty())
    return rv;

  CIccInfo Info;
  char buf[256];

  // File size (save/restore IO position so we don't disturb the caller).
  size_t fileSize = 0;
  int64_t savePos = pIO->Tell();
  if (savePos >= 0 && pIO->Seek(0, icSeekEnd) >= 0) {
    int64_t endPos = pIO->Tell();
    if (endPos >= 0 && (uint64_t)endPos <= (uint64_t)std::numeric_limits<size_t>::max())
      fileSize = (size_t)endPos;
    pIO->Seek(savePos, icSeekSet);
  }

  // End of the tag directory: 128-byte header + 4-byte tag count + 12 bytes per
  // directory entry. Tag data must not overlap this region and the first tag
  // should follow it with minimal padding.
  icUInt32Number tagCount = (icUInt32Number)profile.m_Tags.size();
  icUInt32Number tagDirEnd = 128 + 4 + tagCount * 12;

  // Sort entries by offset and size: the directory order is not guaranteed
  // ascending, and grouping identical extents makes shared-data detection below
  // constant-time instead of repeatedly scanning every preceding tag.
  struct LayoutEntry { icUInt32Number offset; icUInt32Number size; icTagSignature sig; };
  std::vector<LayoutEntry> ents;
  ents.reserve(tagCount);
  for (const auto &tag : profile.m_Tags) {
    LayoutEntry e = { tag.TagInfo.offset, tag.TagInfo.size, tag.TagInfo.sig };
    ents.push_back(e);
  }
  std::sort(ents.begin(), ents.end(),
            [](const LayoutEntry &a, const LayoutEntry &b) {
              return a.offset < b.offset ||
                     (a.offset == b.offset && a.size < b.size);
            });

  // prevEnd tracks the furthest byte occupied so far (the "frontier"), not just
  // the previous tag's end, so a tag fully contained within an earlier one does
  // not move the reference boundary backwards and skew later gap/overlap checks.
  icUInt32Number prevEnd = tagDirEnd;
  std::string prevName = "the tag directory";

  // ICC.1:2001-04 6.2.2-3 leaves v2 pad values undefined. From v4 on,
  // stop at the next four-byte boundary, next tag, or end of the profile.
  auto checkPadding = [&](size_t limit) {
    limit = std::min<size_t>(limit, profile.m_Header.size);
    if (profile.m_Header.version < icVersionNumberV4 || limit <= prevEnd)
      return;
    const size_t count = std::min<size_t>(limit - prevEnd, (4 - prevEnd % 4) % 4);
    icUInt8Number pad[3] = {};
    if (!count || pIO->Seek(prevEnd, icSeekSet) < 0 || pIO->Read8(pad, count) != count)
      return;
    if (pad[0] || pad[1] || pad[2]) {
      sReport += paddingStatus == icValidateWarning ? icMsgValidateWarning : icMsgValidateNonCompliant;
      snprintf(buf, sizeof(buf), "Tag %s padding bytes (offset %u, %u bytes) are not all zero.\n",
               prevName.c_str(), (unsigned)prevEnd, (unsigned)count);
      sReport += buf;
      rv = icMaxStatus(rv, paddingStatus);
    }
  };

  for (size_t k = 0; k < ents.size(); ++k) {
    icUInt32Number off = ents[k].offset;
    icUInt32Number sz  = ents[k].size;
    // Clamp instead of wrapping if a (malformed) tag claims data past 4 GB so
    // the layout comparisons below stay monotonic. A wrapped end could only
    // mislead a report message, never index memory, but clamping keeps it sane.
    icUInt32Number end = (sz > 0xFFFFFFFFu - off) ? 0xFFFFFFFFu : off + sz;
    std::string name = Info.GetTagSigName(ents[k].sig);

    if (off > prevEnd) {
      icUInt32Number gap = off - prevEnd;
      // Padding between tagged elements must be no more than three bytes.
      if (gap > 3) {
        sReport += icMsgValidateWarning;
        snprintf(buf, sizeof(buf), "%u bytes of unexpected data between %s and %s.\n",
                 gap, prevName.c_str(), name.c_str());
        sReport += buf;
        rv = icMaxStatus(rv, icValidateWarning);
      }
      checkPadding(std::min<size_t>(off, fileSize));
    }
    else if (off < prevEnd) {
      // Multiple tag directory entries are permitted to share a single block of
      // tag data (e.g. AToB0/AToB1/AToB2 pointing at one common LUT). Per
      // ICC.1:2022 section 7.3.1: "The tag table may contain multiple tags
      // signatures that all reference the same tag data element offset, allowing
      // efficient reuse of tag data elements. In such cases, both the offset and
      // size of the tag data elements in the tag table shall be the same." Such
      // an entry re-occupies an already-counted extent rather than overlapping a
      // different one, so it is compliant. A partial overlap (same start but a
      // different size, or a straddling offset) is not shared data and remains
      // non-compliant.
      bool bSharedData = k && ents[k - 1].offset == off &&
                              ents[k - 1].size == sz;
      if (!bSharedData) {
        // Tag data overlaps the preceding element (or the tag directory).
        sReport += icMsgValidateNonCompliant;
        snprintf(buf, sizeof(buf), " - %s overlaps %s.\n", name.c_str(), prevName.c_str());
        sReport += buf;
        rv = icMaxStatus(rv, icValidateNonCompliant);
      }
    }

    // Advance the frontier only when this tag extends it (see prevEnd note).
    if (end > prevEnd) {
      prevEnd = end;
      prevName = name;
    }
  }

  // Unused data after the last tag (allow up to three bytes of final padding).
  checkPadding(fileSize);
  if (fileSize > prevEnd && fileSize - prevEnd > 3) {
    sReport += icMsgValidateWarning;
    snprintf(buf, sizeof(buf), " - %lu bytes of data after the last tag.\n",
             (unsigned long)(fileSize - prevEnd));
    sReport += buf;
    rv = icMaxStatus(rv, icValidateWarning);
  }

  if (savePos >= 0)
    pIO->Seek(savePos, icSeekSet);

  return rv;
}


/**
 ****************************************************************************
 * Name: CIccProfile::Validate
 * 
 * Purpose: Check the data integrity of the profile, and conformance to
 *  the ICC specification
 * 
 * Args:
 *  sReport = String to put report into
 * 
 * Return: 
 *  icValidateOK if profile is valid, warning/error level otherwise
 *****************************************************************************
 */
icValidateStatus CIccProfile::Validate(std::string &sReport, std::string sSigPath/*=""*/, const CIccProfile *pParentProfile) const
{
  icValidateStatus rv = icValidateOK;

  //Check header
  rv = icMaxStatus(rv, CheckHeader(sReport, pParentProfile));

  // Check for duplicate tags
  if (!AreTagsUnique()) {
    sReport += icMsgValidateWarning;
    sReport += " - There are duplicate tags.\n";
    rv =icMaxStatus(rv, icValidateWarning);
  }

  // Check Required Tags which includes exclusion tests
  rv = icMaxStatus(rv, CheckRequiredTags(sReport, pParentProfile));

  // Per Tag tests
  rv = icMaxStatus(rv, CheckTagTypes(sReport));
  CIccSharedTagCheck shared(sSigPath);
  TagEntryList::const_iterator i;
  for (i=m_Tags.begin(); i!=m_Tags.end(); i++) {
    if (i->pTag && shared.IsNew(i->pTag, i->TagInfo.sig, sReport)) // should we give an error if pTag is NULL/Not loaded?
      rv = icMaxStatus(rv, i->pTag->Validate(sSigPath + icGetSigPath(i->TagInfo.sig), sReport, this));
  }

  return rv;
}

/**
 ****************************************************************************
 * Name: CIccProfile::GetSpaceSamples
 * 
 * Purpose: Get the number of device channels from the data color space
 * 
 * Return: Number of device channels.
 *  
 *****************************************************************************
 */
icUInt16Number CIccProfile::GetSpaceSamples() const
{
  return (icUInt16Number)icGetSpaceSamples(m_Header.colorSpace);
}


/**
 ****************************************************************************
 * Name: CIccProfile::GetParentSpaceSamples
 *
 * Purpose: Get the number of device channels from the parent's data color space
 *
 * Return: Number of parent's device channels.
 *
 *****************************************************************************
 */
icUInt16Number CIccProfile::GetParentSpaceSamples() const
{
  return (icUInt16Number)icGetSpaceSamples(m_parentColorSpace);
}


/**
 ****************************************************************************
 * Name: CIccProfile::getDevicePccElem
 *
 * Purpose: Look up a member sub-tag of this profile's devicePccTag ('dpcc')
 *  profileConnectionConditionsStructure. The extended device colour space
 *  amendment (9.2.x+1 / 12.2.y) lets an abstract profile carry alternate
 *  replacement profile connection conditions in this structure; the PCC
 *  interface getters consult it before the profile's own PCC tags.
 *
 * Args:
 *  sigMember = the 'pcc ' member signature to retrieve,
 *  sigType   = the required tag type of that member
 *
 * Return: the member tag, or NULL when no replacement applies.
 *****************************************************************************
 */
CIccTag* CIccProfile::getDevicePccElem(icSignature sigMember, icTagTypeSignature sigType)
{
  // The devicePccTag is only defined for abstract iccMAX (v5) profiles.
  if (m_Header.version < icVersionNumberV5 || m_Header.deviceClass != icSigAbstractClass)
    return NULL;

  CIccTag *pTag = FindTag(icSigDevicePccTag);
  if (!pTag || pTag->GetTagStructType() != icSigProfileConnectionConditionsStruct)
    return NULL;

  return ((CIccTagStruct*)pTag)->FindElemOfType(sigMember, sigType);
}


/**
 ****************************************************************************
 * Name: CIccProfile::getPccViewingConditions
 *
 * Purpose: Get the spectral viewing conditions for profile connection,
 *  preferring a devicePccTag svcn member when present (#626 / #1559).
 *  getPccIlluminant/CCT/Observer and getNormIlluminantXYZ/getLumIlluminantXYZ
 *  all derive from this getter, so overriding it here also applies the dpcc
 *  illuminant/observer (and the iXYZ PCS illuminant, 12.2.y.2.1) to them.
 *****************************************************************************
 */
const CIccTagSpectralViewingConditions *CIccProfile::getPccViewingConditions()
{
  // Replacement svcn from the devicePccTag structure, else the profile's own svcn.
  CIccTag *pElem = getDevicePccElem(icSigPccSpectralViewingConditionsMbr, icSigSpectralViewingConditionsType);
  if (pElem)
    return (const CIccTagSpectralViewingConditions*)pElem;

  return (const CIccTagSpectralViewingConditions*)FindTagOfType(icSigSpectralViewingConditionsTag,
                                                                icSigSpectralViewingConditionsType);
}


/**
 ****************************************************************************
 * Name: CIccProfile::getCustomToStandardPcc
 *
 * Purpose: Get the custom-to-standard PCC transform, preferring a devicePccTag
 *  c2sp member when present (#626 / #1559).
 *****************************************************************************
 */
CIccTagMultiProcessElement *CIccProfile::getCustomToStandardPcc()
{
  // Replacement c2sp from the devicePccTag structure, else the profile's own c2sp tag.
  CIccTag *pElem = getDevicePccElem(icSigPccCustomToStandardPccMbr, icSigMultiProcessElementType);
  if (pElem)
    return (CIccTagMultiProcessElement*)pElem;

  return (CIccTagMultiProcessElement*)FindTagOfType(icSigCustomToStandardPccTag, icSigMultiProcessElementType);
}


/**
 ****************************************************************************
 * Name: CIccProfile::getStandardToCustomPcc
 *
 * Purpose: Get the standard-to-custom PCC transform, preferring a devicePccTag
 *  s2cp member when present (#626 / #1559).
 *****************************************************************************
 */
CIccTagMultiProcessElement *CIccProfile::getStandardToCustomPcc()
{
  // Replacement s2cp from the devicePccTag structure, else the profile's own s2cp tag.
  CIccTag *pElem = getDevicePccElem(icSigPccStandardToCustomPccMbr, icSigMultiProcessElementType);
  if (pElem)
    return (CIccTagMultiProcessElement*)pElem;

  return (CIccTagMultiProcessElement*)FindTagOfType(icSigStandardToCustomPccTag, icSigMultiProcessElementType);
}


/**
 ****************************************************************************
 * Name: CIccProfile::getPccIlluminant
 * 
 * Purpose: Get the Illuminant associated with profile connection.
 * 
 * Return: The illuminant type associated with profile connection.
 *  
 *****************************************************************************
 */
icIlluminant CIccProfile::getPccIlluminant()
{
  if (m_Header.version<icVersionNumberV5)
    return icIlluminantD50;

  const CIccTagSpectralViewingConditions *pCond = getPccViewingConditions();

  if (!pCond) {
    if (icIsIllumD50Approx(m_Header.illuminant))
      return icIlluminantD50;
    else
      return icIlluminantUnknown;
  }

  return pCond->getStdIllumiant();
}



/**
 ****************************************************************************
 * Name: CIccProfile::getPccCCT
 * 
 * Purpose: Get the Correlated Color Temperature associated with profile connection.
 * 
 * Return: The Correlated Color Temperature associated with profile connection.
 *  
 *****************************************************************************
 */
icFloatNumber CIccProfile::getPccCCT()
{
  if (m_Header.version<icVersionNumberV5)
    return 5000.f;

  const CIccTagSpectralViewingConditions *pCond = getPccViewingConditions();

  if (!pCond) {
    if (icIsIllumD50Approx(m_Header.illuminant))
      return 5000.0f;
    else
      return 0.0;
  }

  return pCond->getIlluminantCCT();
}


/**
 ****************************************************************************
 * Name: CIccProfile::getPccObserver
 * 
 * Purpose: Get the observer type associated with profile connection.
 * 
 * Return: The observer type associated with profile connection.
 *  
 *****************************************************************************
 */
icStandardObserver CIccProfile::getPccObserver()
{
  if (m_Header.version<icVersionNumberV5)
    return icStdObs1931TwoDegrees;

  const CIccTagSpectralViewingConditions *pCond = getPccViewingConditions();
  if (!pCond) {
    if (icIsIllumD50Approx(m_Header.illuminant))
      return icStdObs1931TwoDegrees;
    else
      return icStdObsUnknown;
  }

  return pCond->getStdObserver();
}

/**
 ****************************************************************************
 * Name: CIccProfile::getNormIlluminantXYZ
 * 
 * Purpose: Get the Normalized XYZ coordinates for the illuminant and observer
 *  associated with profile connection.
 * 
 *****************************************************************************
 */
void CIccProfile::getNormIlluminantXYZ(icFloatNumber *pXYZ)
{
  const CIccTagSpectralViewingConditions *pCond = getPccViewingConditions();
  if (!pCond) {
    if (m_Header.version < icVersionNumberV5) {
      memcpy(pXYZ, icD50XYZ, 3*sizeof(icFloatNumber));
    }
    else {
      pXYZ[0] = icFtoD(m_Header.illuminant.X);
      pXYZ[1] = icFtoD(m_Header.illuminant.Y);
      pXYZ[2] = icFtoD(m_Header.illuminant.Z);
    }
  }
  else {
    if (pCond->isStandardPcc()) {
      memcpy(pXYZ, icD50XYZ, 3 * sizeof(icFloatNumber));
    }
    else {
      icFloatNumber illumY = pCond->m_illuminantXYZ.Y;
      if (icNotZero(illumY)) {
        pXYZ[0] = pCond->m_illuminantXYZ.X / illumY;
        pXYZ[1] = 1.0f;
        pXYZ[2] = pCond->m_illuminantXYZ.Z / illumY;
      }
      else {
        pXYZ[0] = 0.0f;
        pXYZ[1] = 0.0f;
        pXYZ[2] = 0.0f;
      }
    }
  }
}

/**
****************************************************************************
* Name: CIccProfile::getLumIlluminantXYZ
*
* Purpose: Get the XYZ Luminance coordinates (in cd/m^2 units) for the
* illuminant and observer associated with profile connection.
*
*****************************************************************************
*/
void CIccProfile::getLumIlluminantXYZ(icFloatNumber *pXYZ)
{
  const CIccTagSpectralViewingConditions *pCond = getPccViewingConditions();
  if (!pCond) { 
    const CIccTagXYZ *pXYZTag = (CIccTagXYZ*) FindTagOfType(icSigLuminanceTag, icSigXYZType);
    if (pXYZTag) {
      icFloatNumber Y = icFtoD((*pXYZTag)[0].Y);

      pXYZ[0] = icFtoD(m_Header.illuminant.X) * Y;
      pXYZ[1] = icFtoD(m_Header.illuminant.Y) * Y;
      pXYZ[2] = icFtoD(m_Header.illuminant.Z) * Y;
    }
    else { // No Luminance Tag so just use default luminance
      pXYZ[0] = icFtoD(m_Header.illuminant.X) * icDefaultLuminance;
      pXYZ[1] = icFtoD(m_Header.illuminant.Y) * icDefaultLuminance;
      pXYZ[2] = icFtoD(m_Header.illuminant.Z) * icDefaultLuminance;
    }
  }
  else {
    pXYZ[0] = pCond->m_illuminantXYZ.X;
    pXYZ[1] = pCond->m_illuminantXYZ.Y;
    pXYZ[2] = pCond->m_illuminantXYZ.Z;
  }
}

/**
 ****************************************************************************
 * Name: CIccProfile::getMediaWhiteXYZ
 * 
 * Purpose: Get the Media White point XYZ coordinates for the illuminant and observer
 *  associated with observing profile connection conditions.
 * 
 *****************************************************************************
 */
bool CIccProfile::getMediaWhiteXYZ(icFloatNumber *pXYZ)
{
  // Prefer a devicePccTag mwpt member when present; it replaces the profile's
  // mediaWhitePointTag for an abstract profile (#626 / #1559, spec 12.2.y.2.2).
  CIccTag *pTag = getDevicePccElem(icSigPccMediaWhitePointMbr, icSigXYZType);
  if (!pTag)
    pTag = FindTag(icSigMediaWhitePointTag);
  if (pTag && pTag->GetType()==icSigXYZType) {
    CIccTagXYZ *pXYZTag = (CIccTagXYZ*)pTag;
    icXYZNumber *pMediaXYZ = pXYZTag->GetXYZ(0);
    pXYZ[0] = icFtoD(pMediaXYZ->X);
    pXYZ[1] = icFtoD(pMediaXYZ->Y);
    pXYZ[2] = icFtoD(pMediaXYZ->Z);

    return true;
  }
  else { //No media white point so use illuminant
    pXYZ[0] = icFtoD(m_Header.illuminant.X);
    pXYZ[1] = icFtoD(m_Header.illuminant.Y);
    pXYZ[2] = icFtoD(m_Header.illuminant.Z);

    return false;
  }
}

/**
 ****************************************************************************
 * Name: CIccProfile::calcLumIlluminantXYZ
 * 
 * Purpose: Get the  XYZ Luminance coordinates (in cd/m^2 units) for the
 * illuminant and observer associated with profile connection.
 *
 * This assumes that the illuminant is not normalized and values for each
 * wavelength are expressed in terms of (cd/m^2)
 * 
 *****************************************************************************
 */
bool CIccProfile::calcLumIlluminantXYZ(icFloatNumber *pXYZ, IIccProfileConnectionConditions * /* pObservingPCC */)
{
  const CIccTagSpectralViewingConditions *pCond = getPccViewingConditions();

  if (pCond) {
    icSpectralRange illuminantRange;
    const icFloatNumber *illuminant = pCond->getIlluminant(illuminantRange);
    if (!illuminant) {
      // FALLBACK FOR AN OFF-SPEC INPUT (#3066). The viewing conditions name a
      // custom illuminant but carry no spectral power distribution, which
      // ICC.2:2023 does not provide for: "The illuminant is specified both by
      // its illuminant type as well as its power distribution function"
      // (spectralViewingConditionsType). No clause says what to compute here,
      // so this is a robustness choice, not a spec requirement. The function
      // used to return without writing pXYZ, and
      // CIccCombinedConnectionConditions cached uninitialised values
      // (MemorySanitizer).
      //
      // It reports what getLumIlluminantXYZ() reports for the same conditions:
      // the tag's un-normalised illuminantXYZ. That route was chosen over the
      // header PCS illuminant scaled by icDefaultLuminance because:
      //  - ICC.2 A.1.10 takes luminance from "the CIE Y value of the illuminant
      //    field of the spectralViewingConditions tag", and the 160 cd/m^2
      //    default only "when such tags are not available". Here the tag is
      //    present.
      //  - The cached value then agrees with the uncached getter. When the
      //    applied conditions are the profile's own, it also agrees with the
      //    reflectance branch of CIccCombinedConnectionConditions, which reads
      //    this field directly.
      //  - A zero illuminant stays zero instead of being replaced by D50, the
      //    contract #958 set.
      // The return value stays false: nothing was computed from spectral data.
      //
      // Known limits, left for the #3066 follow-up issue:
      //  - Like the spectral computation below, this reads the profile's own
      //    viewing conditions (getPccViewingConditions()) and ignores
      //    pObservingPCC. When a different PCC is applied, its conditions do
      //    not reach this fallback, though A.1.10 lets them override the
      //    luminance.
      //  - The no-observer case below still falls back to the header
      //    illuminant times icDefaultLuminance, which is not the rule above.
      //    It is a different off-spec input that already writes a defined
      //    value. It is not part of this report, and changing it would change
      //    the output for profiles that convert today, so it is left as it was.
      getLumIlluminantXYZ(pXYZ);
      return false;
    }

    CIccMatrixMath *obs = pCond->getObserverMatrix(illuminantRange);

    if (!obs) {
      pXYZ[0] = icFtoD(m_Header.illuminant.X) * icDefaultLuminance;
      pXYZ[1] = icFtoD(m_Header.illuminant.Y) * icDefaultLuminance;
      pXYZ[2] = icFtoD(m_Header.illuminant.Z) * icDefaultLuminance;

      return false;
    }

    obs->VectorScale(illuminant);

    pXYZ[0] = 683.0f * obs->RowSum(0);
    pXYZ[1] = 683.0f * obs->RowSum(1);
    pXYZ[2] = 683.0f * obs->RowSum(2);

    delete obs;

    return true;
  }
  else {
    pXYZ[0] = icFtoD(m_Header.illuminant.X) * icDefaultLuminance;
    pXYZ[1] = icFtoD(m_Header.illuminant.Y) * icDefaultLuminance;
    pXYZ[2] = icFtoD(m_Header.illuminant.Z) * icDefaultLuminance;

    return false;
  }
}

/**
****************************************************************************
* Name: CIccProfile::calcNormIlluminantXYZ
*
* Purpose: Get the Normalized XYZ coordinates for the illuminant and observer
*  associated with profile connection.
*
*****************************************************************************
*/
bool CIccProfile::calcNormIlluminantXYZ(icFloatNumber *pXYZ, IIccProfileConnectionConditions * /* pObservingPCC */)
{
  const CIccTagSpectralViewingConditions *pCond = getPccViewingConditions();

  if (pCond) {
    icSpectralRange illuminantRange;
    const icFloatNumber *illuminant = pCond->getIlluminant(illuminantRange);
    if (!illuminant) {
      // FALLBACK FOR AN OFF-SPEC INPUT (#3066); see calcLumIlluminantXYZ() for
      // the spec text and the full reasoning. A custom illuminant without a
      // spectral power distribution is not provided for by ICC.2:2023, so this
      // only makes the output defined: it used to be left unwritten and cached
      // uninitialised.
      //
      // It reports what getNormIlluminantXYZ() reports for the same conditions:
      // the tag's illuminantXYZ normalised to Y = 1, or zeros when its Y is
      // zero. ICC.2 7.2.18 also makes the header PCS illuminant a carrier of
      // this colorimetry ("as computed using the illuminant and observer
      // values specified in the spectralViewingConditions tag"), and in a
      // consistent profile the two agree. The tag's value is used so that the
      // cached and uncached values agree when they don't (and the reflectance
      // and non-reflectance paths too, when the applied conditions are the
      // profile's own), and so that a zero illuminant is not replaced by D50
      // (#958).
      //
      // The same known limits apply (see calcLumIlluminantXYZ()). The
      // pObservingPCC argument is ignored. The no-observer case below still
      // returns the header illuminant, D50 included when the tag's illuminant
      // is zero. That is left as it was, outside this report.
      getNormIlluminantXYZ(pXYZ);
      return false;
    }

    CIccMatrixMath *obs = pCond->getObserverMatrix(illuminantRange);

    if (!obs) {
      pXYZ[0] = icFtoD(m_Header.illuminant.X);
      pXYZ[1] = icFtoD(m_Header.illuminant.Y);
      pXYZ[2] = icFtoD(m_Header.illuminant.Z);

      return false;
    }

    obs->VectorScale(illuminant);
    icFloatNumber illumY = obs->RowSum(1);
    if (!std::isfinite((double)illumY) || !icNotZero(illumY)) {
      pXYZ[0] = 0.0f;
      pXYZ[1] = 0.0f;
      pXYZ[2] = 0.0f;
      delete obs;
      return false;
    }
    obs->Scale(1.0f / illumY);

    pXYZ[0] = obs->RowSum(0);
    pXYZ[1] = obs->RowSum(1);
    pXYZ[2] = obs->RowSum(2);

    delete obs;

    return true;
  }
  else {
    pXYZ[0] = icFtoD(m_Header.illuminant.X);
    pXYZ[1] = icFtoD(m_Header.illuminant.Y);
    pXYZ[2] = icFtoD(m_Header.illuminant.Z);

    return false;
  }
}

/**
 ****************************************************************************
 * Name: CIccProfile::calcMediaWhiteXYZ
 * 
 * Purpose: Get the Media White point XYZ coordinates for the illuminant and observer
 *  associated with observing profile connection conditions.
 * 
 *****************************************************************************
 */
bool CIccProfile::calcMediaWhiteXYZ(icFloatNumber *pXYZ, IIccProfileConnectionConditions *pObservingPCC)
{
  const CIccTagSpectralViewingConditions *pView = pObservingPCC->getPccViewingConditions();
  CIccTag *pTag;
  bool rv = true;

  pTag = FindTag(icSigSpectralWhitePointTag);

  if (!pView || !pTag) { //Use profile's definition of Media White Point
getmediaXYZ:
    pTag = FindTag(icSigMediaWhitePointTag);
    if (pTag && pTag->GetType()==icSigXYZType) {
      CIccTagXYZ *pXYZTag = (CIccTagXYZ*)pTag;
      icXYZNumber *pMediaXYZ = pXYZTag->GetXYZ(0);
      pXYZ[0] = icFtoD(pMediaXYZ->X);
      pXYZ[1] = icFtoD(pMediaXYZ->Y);
      pXYZ[2] = icFtoD(pMediaXYZ->Z);
      return rv;
    }
    else { //No media white point so use illuminant
      pXYZ[0] = icFtoD(m_Header.illuminant.X);
      pXYZ[1] = icFtoD(m_Header.illuminant.Y);
      pXYZ[2] = icFtoD(m_Header.illuminant.Z);
      return false;
    }
  }
  else if (pTag->IsNumArrayType()) { //pView contains observer and illuminant && spectral white point is available
    CIccTagNumArray *pNumTag = (CIccTagNumArray*)pTag;
    icSignature sig =m_Header.spectralPCS;
    icSpectralRange range = m_Header.spectralRange;
    icSpectralRange birange = m_Header.biSpectralRange;

    rv = false;

    if (!sig) {
      pTag = FindTag(icSigSpectralDataInfoTag);
      if (pTag && pTag->GetType()==icSigSpectralDataInfoType) {
        CIccTagSpectralDataInfo *pInfo = (CIccTagSpectralDataInfo *)pTag;
        sig = pInfo->m_nSig;
        range = pInfo->m_spectralRange;
        birange = pInfo->m_biSpectralRange;
      }
    }

    icUInt32Number samples = icGetSpaceSamples((icColorSpaceSignature)sig);
    icFloatNumber *pWhite;

    // GetValues() declares nStart = 0 and nVectorSize = 1 as defaults, so the
    // single-argument call this used to make copied exactly one value into a
    // buffer sized for the whole spectrum. Everything downstream -- VectorMult()
    // against the reflectance observer, getEmissiveObserver()'s k accumulation --
    // then read all `samples` entries, so samples - 1 uninitialised heap floats
    // were folded into the media white point and out through the returned XYZ.
    // Asking for the whole vector and honouring the result fixes both halves.
    if (samples && pNumTag->GetNumValues()>=samples) {
      pWhite = new (std::nothrow) icFloatNumber[samples];
      if (!pWhite || !pNumTag->GetValues(pWhite, 0, samples)) {
        delete [] pWhite;
        goto getmediaXYZ;
      }
    }
    else {
      goto getmediaXYZ;
    }

    // Both spectral branches below pair pWhite with an observer dimensioned from
    // range.steps, while pWhite was allocated from samples. Those are the same
    // length only when the range describes the vector that was just read, and a
    // profile can disagree with itself here: Testing/Display/LaserProjector.icc
    // declares a 401-channel radiant signature in its spectralDataInfo tag and a
    // 31-step range in the same tag, so the 3 x 31 observer was applied to a
    // 401-entry white vector and returned a denormal XYZ as success.
    //
    // Restricted to these two signature types on purpose. icGetSpaceSamples()
    // reports bispectral and sparse-matrix spaces as steps * birange.steps --
    // 1271 == 31 * 41 for Testing/Named/FluorescentNamedColor.icc -- so equality
    // is the wrong test for them. They are neither reflectance nor radiant and
    // fall through to the media white point tag below regardless.
    if ((icIsSameColorSpaceType(sig, icSigReflectanceSpectralData) ||
         icIsSameColorSpaceType(sig, icSigRadiantSpectralData)) &&
        range.steps != samples) {
      delete [] pWhite;
      goto getmediaXYZ;
    }

    if (icIsSameColorSpaceType(sig, icSigReflectanceSpectralData)) {
      CIccMatrixMath *pMtx = pObservingPCC->getReflectanceObserver(range);

      // getReflectanceObserver() returns NULL for any PCC it cannot build an
      // observer from -- no viewing conditions tag, a missing or degenerate
      // illuminant or observer, ranges that cannot be mapped onto each other,
      // or a zero luminance row sum. All of those are reachable from a
      // malformed profile, so fall through to the tag-based white point rather
      // than dereferencing the result.
      if (!pMtx) {
        delete [] pWhite;
        goto getmediaXYZ;
      }

      pMtx->VectorMult(pXYZ, pWhite);
      delete pMtx;
      delete [] pWhite;

      return true;
    }
    else if (icIsSameColorSpaceType(sig, icSigRadiantSpectralData)) {
      CIccMatrixMath obs(3,range.steps);

      // getEmissiveObserver() fills obs only on the paths that succeed; when it
      // rejects the viewing conditions -- no observer, an unmappable range, or a
      // zero white-scaling constant k -- it returns NULL having written nothing.
      // The constructor does not zero its coefficients either, so ignoring the
      // result left VectorMult() multiplying pWhite by 3 * range.steps floats of
      // uninitialised heap and reporting the product as the media white point.
      if (!pObservingPCC->getEmissiveObserver(range, pWhite, obs.entry(0))) {
        delete [] pWhite;
        goto getmediaXYZ;
      }

      obs.VectorMult(pXYZ, pWhite);
      delete [] pWhite;

      return true;
    }
    else {
      delete [] pWhite;
      goto getmediaXYZ;

    }
  }
  else {
    goto getmediaXYZ;
  }
}


//////////////////////////////////////////////////////////////////////
//  Function Definitions
//////////////////////////////////////////////////////////////////////

/**
 *****************************************************************************
 * Name: ReadIccProfile
 * 
 * Purpose: Read an ICC profile file.
 * 
 * Args: 
 *  szFilename - zero terminated string with filename of ICC profile to read 
 *  bUseSubProfile - will attempt to open a subprofile if present
 *
 * Return: 
 *  Pointer to ICC profile object, or NULL on failure
 ******************************************************************************
 */
CIccProfile* ReadIccProfile(const icChar *szFilename, bool bUseSubProfile/*=false*/)
{
  CIccFileIO *pFileIO = new (std::nothrow) CIccFileIO;
  if (!pFileIO)
    return NULL;

  if (!pFileIO->Open(szFilename, "rb")) {
    delete pFileIO;
    return NULL;
  }

  CIccProfile *pIcc = new (std::nothrow) CIccProfile;
  if (!pIcc) {
    delete pFileIO;
    return NULL;
  }

  if (!pIcc->Read(pFileIO, bUseSubProfile)) {
    delete pIcc;
    delete pFileIO;
    return NULL;
  }
  delete pFileIO;

  return pIcc;
}


#ifdef WIN32
/**
*****************************************************************************
* Name: ReadIccProfile
* 
* Purpose: Read an ICC profile file.
* 
* Args: 
*  szFilename - zero terminated string with filename of ICC profile to read 
*  bUseSubProfile - will attempt to open a subprofile if present
*
* Return: 
*  Pointer to icc profile object, or NULL on failure
******************************************************************************
*/
CIccProfile* ReadIccProfile(const icWChar *szFilename, bool bUseSubProfile/*=false*/)
{
  CIccFileIO *pFileIO = new (std::nothrow) CIccFileIO;
  if (!pFileIO)
    return NULL;

  if (!pFileIO->Open(szFilename, L"rb")) {
    delete pFileIO;
    return NULL;
  }

  CIccProfile *pIcc = new (std::nothrow) CIccProfile;
  if (!pIcc) {
    delete pFileIO;
    return NULL;
  }

  // Pass the sub-profile request on, as the narrow-filename reader does (#3065).
  if (!pIcc->Read(pFileIO, bUseSubProfile)) {
    delete pIcc;
    delete pFileIO;
    return NULL;
  }
  delete pFileIO;

  return pIcc;
}

#endif

/**
*****************************************************************************
* Name: ReadIccProfile
* 
* Purpose: Read an ICC profile file.
* 
* Args: 
*  pMem = pointer to memory containing profile data
*  nSize = size of memory related to profile
*  bUseSubProfile - will attempt to open a subprofile if present
*
* Return: 
*  Pointer to icc profile object, or NULL on failure
******************************************************************************
*/
CIccProfile* ReadIccProfile(const icUInt8Number *pMem, icUInt32Number nSize, bool bUseSubProfile/*=false*/)
{
  // bUseSubProfile used to be accepted and ignored here, so this reader alone
  // returned the outer profile when the caller asked for the embedded v5 one;
  // the file readers and both OpenIccProfile() forms pass it on (#3065 item 18).
  CIccMemIO *pMemIO = new (std::nothrow) CIccMemIO();
  if (!pMemIO)
    return NULL;

  if (!pMemIO->Attach((icUInt8Number*)pMem, nSize)) {
    delete pMemIO;
    return NULL;
  }

  CIccProfile *pIcc = new (std::nothrow) CIccProfile;
  if (!pIcc) {
    delete pMemIO;
    return NULL;
  }

  if (!pIcc->Read(pMemIO, bUseSubProfile)) {
    delete pIcc;
    delete pMemIO;
    return NULL;
  }
  delete pMemIO;

  return pIcc;
}


/**
 ******************************************************************************
 * Name: OpenIccProfile
 * 
 * Purpose: Open an ICC profile file.  This will only read the profile header
 *  and tag directory.  Loading of actual tags will be deferred until the
 *  tags are actually referenced by FindTag().
 * 
 * Args: 
 *  szFilename - zero terminated string with filename of ICC profile to read
 *  bUseSubProfile - will attempt to open a subprofile if present
 * 
 * Return: 
 *  Pointer to icc profile object, or NULL on failure
 *******************************************************************************
 */
CIccProfile* OpenIccProfile(const icChar *szFilename, bool bUseSubProfile/*=false*/)
{
  CIccFileIO *pFileIO = new (std::nothrow) CIccFileIO;
  if (!pFileIO)
    return NULL;

  if (!pFileIO->Open(szFilename, "rb")) {
    delete pFileIO;
    return NULL;
  }

  CIccProfile *pIcc = new (std::nothrow) CIccProfile;
  if (!pIcc) {
    delete pFileIO;
    return NULL;
  }

  if (!pIcc->Attach(pFileIO, bUseSubProfile)) {
    delete pIcc;
    delete pFileIO;
    return NULL;
  }

  return pIcc;
}

#ifdef WIN32
/**
******************************************************************************
* Name: OpenIccProfile
* 
* Purpose: Open an ICC profile file.  This will only read the profile header
*  and tag directory.  Loading of actual tags will be deferred until the
*  tags are actually referenced by FindTag().
* 
* Args: 
*  szFilename - zero terminated string with filename of ICC profile to read 
*  bUseSubProfile - will attempt to open a subprofile if present
*
* Return: 
*  Pointer to icc profile object, or NULL on failure
*******************************************************************************
*/
CIccProfile* OpenIccProfile(const icWChar *szFilename, bool bUseSubProfile/*=false*/)
{
  CIccFileIO *pFileIO = new (std::nothrow) CIccFileIO;
  if (!pFileIO)
    return NULL;

  if (!pFileIO->Open(szFilename, L"rb")) {
    delete pFileIO;
    return NULL;
  }

  CIccProfile *pIcc = new (std::nothrow) CIccProfile;
  if (!pIcc) {
    delete pFileIO;
    return NULL;
  }

  if (!pIcc->Attach(pFileIO, bUseSubProfile)) {
    delete pIcc;
    delete pFileIO;
    return NULL;
  }

  return pIcc;
}
#endif

/**
******************************************************************************
* Name: OpenIccProfile
* 
* Purpose: Open an ICC profile file.  This will only read the profile header
*  and tag directory.  Loading of actual tags will be deferred until the
*  tags are actually referenced by FindTag().
* 
* Args: 
*  pMem = pointer to memory containing profile data
*  nSize = size of memory related to profile
*  bUseSubProfile = flag to indicate that to use embedded subprofile
* 
* Return: 
*  Pointer to icc profile object, or NULL on failure
*******************************************************************************
*/
CIccProfile* OpenIccProfile(const icUInt8Number *pMem, icUInt32Number nSize, bool bUseSubProfile/*=false*/)
{
  CIccMemIO *pMemIO = new (std::nothrow) CIccMemIO;
  if (!pMemIO)
    return NULL;

  if (!pMemIO->Attach((icUInt8Number*)pMem, nSize)) {
    delete pMemIO;
    return NULL;
  }

  CIccProfile *pIcc = new (std::nothrow) CIccProfile;
  if (!pIcc) {
    delete pMemIO;
    return NULL;
  }

  if (!pIcc->Attach(pMemIO, bUseSubProfile)) {
    delete pIcc;
    delete pMemIO;
    return NULL;
  }

  return pIcc;
}

/**
******************************************************************************
* Name: ValidateIccProfile
* 
* Purpose: Open an ICC profile file.  This will only read the profile header
*  and tag directory.  Loading of actual tags will be deferred until the
*  tags are actually referenced by FindTag().
* 
* Args: 
*  pIO - Handle to IO access object (Not ValidateIccProfile assumes ownership of this object)
*  sReport - std::string to put report into
*  nStatus - return status value
* 
* Return: 
*  Pointer to icc profile object, or NULL on failure
*******************************************************************************
*/
CIccProfile* ValidateIccProfile(CIccIO *pIO, std::string &sReport, icValidateStatus &nStatus)
{
  if (!pIO) {
    sReport = icMsgValidateCriticalError;
    sReport += " - ";
    sReport += "- Invalid I/O Handle\n";
    delete pIO;
    return NULL;
  }

  CIccProfile *pIcc = new (std::nothrow) CIccProfile;

  if (!pIcc) {
    delete pIO;
    return NULL;
  }

  nStatus = pIcc->ReadValidate(pIO, sReport);

  if (nStatus>=icValidateCriticalError) {
    delete pIcc;
    delete pIO;
    return NULL;
  }

  delete pIO;

  nStatus = pIcc->Validate(sReport);

  return pIcc;
}

#ifdef WIN32
/**
******************************************************************************
* Name: ValidateIccProfile
* 
* Purpose: Open an ICC profile file.  This will only read the profile header
*  and tag directory.  Loading of actual tags will be deferred until the
*  tags are actually referenced by FindTag().
* 
* Args: 
*  szFilename - zero terminated string with filename of ICC profile to read 
*  sReport - std::string to put report into
*  nStatus - return status value
* 
* Return: 
*  Pointer to icc profile object, or NULL on failure
*******************************************************************************
*/
CIccProfile* ValidateIccProfile(const icWChar *szFilename, std::string &sReport, icValidateStatus &nStatus)
{
  CIccFileIO *pFileIO = new (std::nothrow) CIccFileIO;
  if (!pFileIO)
    return NULL;

  if (!pFileIO->Open(szFilename, L"rb")) {
    delete pFileIO;
    return NULL;
  }

  return ValidateIccProfile(pFileIO, sReport, nStatus);
}
#endif


/**
******************************************************************************
* Name: ValidateIccProfile
* 
* Purpose: Open an ICC profile file.  This will only read the profile header
*  and tag directory.  Loading of actual tags will be deferred until the
*  tags are actually referenced by FindTag().
* 
* Args: 
*  szFilename - zero terminated string with filename of ICC profile to read 
*  sReport - std::string to put report into
*  nStatus - return status value
* 
* Return: 
*  Pointer to icc profile object, or NULL on failure
*******************************************************************************
*/
CIccProfile* ValidateIccProfile(const icChar *szFilename, std::string &sReport, icValidateStatus &nStatus)
{
  CIccFileIO *pFileIO = new (std::nothrow) CIccFileIO;
  if (!pFileIO)
    return NULL;

  if (!pFileIO->Open(szFilename, "rb")) {
    sReport = icMsgValidateCriticalError;
    sReport += " - ";
    sReport += szFilename;
    sReport += "- Invalid Filename\n";
    delete pFileIO;
    return NULL;
  }

  CIccProfile *pIcc = new (std::nothrow) CIccProfile;
  if (!pIcc) {
    delete pFileIO;
    return NULL;
  }

  nStatus = pIcc->ReadValidate(pFileIO, sReport);

  if (nStatus>=icValidateCriticalError) {
    delete pIcc;
    delete pFileIO;
    return NULL;
  }

  delete pFileIO;

  nStatus = icMaxStatus(nStatus, pIcc->Validate(sReport));

  return pIcc;
}


/**
******************************************************************************
* Name: ValidateIccProfile
*
* Purpose: Open an ICC profile file.  This will only read the profile header
*  and tag directory.  Loading of actual tags will be deferred until the
*  tags are actually referenced by FindTag().
*
* Args:
*  pMem = pointer to memory containing profile data
*  nSize = size of memory related to profile
*  sReport - std::string to put report into
*  nStatus - return status value
*
* Return:
*  Pointer to icc profile object, or NULL on failure
*******************************************************************************
*/
CIccProfile* ValidateIccProfile(const icUInt8Number* pMem, icUInt32Number nSize, std::string& sReport, icValidateStatus& nStatus)
{
  CIccMemIO* pMemIO = new (std::nothrow) CIccMemIO;
  if (!pMemIO)
    return NULL;

  if (!pMemIO->Attach((icUInt8Number*)pMem, nSize)) {
    sReport = icMsgValidateCriticalError;
    sReport += " - Unable to attach IO access to memory block.";
    delete pMemIO;
    return NULL;
  }

  CIccProfile* pIcc = new (std::nothrow) CIccProfile;
  if (!pIcc) {
    delete pMemIO;
    return NULL;
  }

  nStatus = pIcc->ReadValidate(pMemIO, sReport);

  if (nStatus >= icValidateCriticalError) {
    delete pIcc;
    delete pMemIO;
    return NULL;
  }

  delete pMemIO;

  nStatus = icMaxStatus(nStatus, pIcc->Validate(sReport));

  return pIcc;
}


/**
 ******************************************************************************
 * Name: SaveIccProfile
 * 
 * Purpose: Save an ICC profile file.  
 * 
 * Args: 
 *  szFilename - zero terminated string with filename of ICC profile to create
 * 
 * Return: 
 *  true = success, false = failure
 *******************************************************************************
 */
bool SaveIccProfile(const icChar *szFilename, CIccProfile *pIcc, icProfileIDSaveMethod nWriteId)
{
  CIccFileIO FileIO;

  if (!pIcc)
    return false;

  if (!FileIO.Open(szFilename, "w+b")) {
    return false;
  }

  if (!pIcc->Write(&FileIO, nWriteId)) {
    FileIO.Close();
    return false;
  }

  if (!FileIO.Flush()) {
    FileIO.Close();
    return false;
  }

  if (!FileIO.CloseFile()) {
    return false;
  }

  return true;
}

/**
******************************************************************************
* Name: SaveIccProfile
*
* Purpose: Save an ICC profile file.
*
* Args:
*  f - handle to file io stream (closed outside of this function)
*
* Return:
*  true = success, false = failure
*******************************************************************************
*/
bool SaveIccProfile(FILE *f, CIccProfile *pIcc, icProfileIDSaveMethod nWriteId)
{
  CIccFileIO FileIO;

  if (!pIcc)
    return false;

  if (!FileIO.Attach(f)) {
    return false;
  }

  if (!pIcc->Write(&FileIO, nWriteId)) {
    return false;
  }

  if (!FileIO.Flush()) {
    return false;
  }

  FileIO.Detach();

  return true;
}

#ifdef WIN32
/**
******************************************************************************
* Name: SaveIccProfile
* 
* Purpose: Save an ICC profile file.  
* 
* Args: 
*  szFilename - zero terminated string with filename of ICC profile to create
* 
* Return: 
*  true = success, false = failure
*******************************************************************************
*/
bool SaveIccProfile(const icWChar *szFilename, CIccProfile *pIcc, icProfileIDSaveMethod nWriteId)
{
  CIccFileIO FileIO;

  if (!pIcc)
    return false;

  if (!FileIO.Open(szFilename, L"w+b")) {
    return false;
  }

  if (!pIcc->Write(&FileIO, nWriteId)) {
    FileIO.Close();
    return false;
  }

  if (!FileIO.Flush()) {
    FileIO.Close();
    return false;
  }

  if (!FileIO.CloseFile()) {
    return false;
  }

  return true;
}
#endif

/**
 ****************************************************************************
 * Name: CalcProfileID
 * 
 * Purpose: Calculate the Profile ID using MD5 Fingerprinting method. 
 * 
 * Args: 
 *  pIO = The CIccIO object,
 *  pProfileID = array where the profileID will be stored
 *
 ****************************************************************************
 */
void CalcProfileID(CIccIO *pIO, icProfileID *pProfileID)
{
  icUInt32Number nBlock;
  MD5_CTX context;
  icUInt8Number buffer[1024] = {0};

  if (!pIO || !pProfileID)
    return;
  memset(pProfileID, 0, sizeof(*pProfileID));

  //remember where we are
  int64_t pos = pIO->Tell();
  if (pos < 0)
    return;

  //Get length and set up to read entire file
  size_t len = pIO->GetLength();
  if (pIO->Seek(0, icSeekSet) < 0) {
    pIO->Seek(pos, icSeekSet);
    return;
  }

  //read file updating checksum as we go
  icMD5Init(&context);
  nBlock = 0;
  while(len) {
    size_t request = len < sizeof(buffer) ? len : sizeof(buffer);
    size_t num = pIO->Read8(&buffer[0], request);
    if (num == 0)
        break;              // can't give a useful error here, but we need to break the infinite loop
    if (!nBlock) {  // Zero out 3 header contents in Profile ID calculation
      memset(buffer+44, 0, 4); //Profile flags
      memset(buffer+64, 0, 4);  //Rendering Intent
      memset(buffer+84, 0, 16); //Profile Id
    }
    icMD5Update(&context,buffer, (unsigned int) num);
    nBlock++;
    len -= num;
  }
  icMD5Final(&pProfileID->ID8[0],&context);

  //go back where we were
  pIO->Seek(pos, icSeekSet);
}

/**
 ****************************************************************************
 * Name: CalcProfileID
 * 
 * Purpose: Calculate the Profile ID using MD5 Fingerprinting method. 
 * 
 * Args: 
 *  szFileName = name of the file whose profile ID has to be calculated,
 *  pProfileID = array where the profileID will be stored
 *****************************************************************************
 */
bool CalcProfileID(const icChar *szFilename, icProfileID *pProfileID)
{
  CIccFileIO FileIO;

  if (!FileIO.Open(szFilename, "rb")) {
    memset(pProfileID, 0, sizeof(icProfileID));
    return false;
  }

  CalcProfileID(&FileIO, pProfileID);
  return true;
}

#ifdef WIN32
/**
****************************************************************************
* Name: CalcProfileID
* 
* Purpose: Calculate the Profile ID using MD5 Fingerprinting method. 
* 
* Args: 
*  szFileName = name of the file whose profile ID has to be calculated,
*  pProfileID = array where the profileID will be stored
*****************************************************************************
*/
bool CalcProfileID(const icWChar *szFilename, icProfileID *pProfileID)
{
  CIccFileIO FileIO;

  if (!FileIO.Open(szFilename, L"rb")) {
    memset(pProfileID, 0, sizeof(icProfileID));
    return false;
  }

  CalcProfileID(&FileIO, pProfileID);
  return true;
}
#endif


#ifdef USEICCDEVNAMESPACE
} //namespace iccDEV
#endif
