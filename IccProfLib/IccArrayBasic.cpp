/** @file
    File:       IccArrayBasic.cpp

    Contains:   Implementation of the IIccArray class and basic inherited classes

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
#include <new>
#include <set>
#include "IccArrayBasic.h"
#include "IccStructBasic.h"
#include "IccUtil.h"
#include "IccArrayFactory.h"

#ifndef __min
#include <algorithm>
using std::min;
#define __min min
#endif

#ifdef USEICCDEVNAMESPACE
namespace iccDEV {
#endif


CIccArrayUnknown::CIccArrayUnknown(CIccTagArray *pTagArray, icArraySignature sigArray)
{
  m_pTagArray = pTagArray;
  m_pTag = pTagArray;
  m_sig = sigArray;
}


CIccArrayUnknown::~CIccArrayUnknown()
{

}


IIccArray* CIccArrayUnknown::NewCopy(CIccTagArray *pTagArray) const
{
  CIccArrayUnknown *rv = new (std::nothrow) CIccArrayUnknown(pTagArray, m_sig);

  return rv;
}


void CIccArrayUnknown::Describe(std::string &sDescription, int /* nVerboseness */) const
{
    sDescription += "\nCIccArrayUnknown::Describe()\n";
}


icValidateStatus CIccArrayUnknown::Validate(std::string sigPath, std::string &sReport, const CIccProfile* pProfile) const
{
  icValidateStatus rv = icValidateOK;

  if (m_pTag) {
    icUInt32Number i;
    char sig[20];
    CIccInfo info;
    char msg[128];

    snprintf(msg, sizeof(msg),
             " - Unknown tag array type %s with %u entries; validating array sub-tags.\n",
             icGetSig(sig, sizeof(sig), m_sig), (unsigned int)m_pTag->GetSize());
    sReport += icMsgValidateWarning;
    sReport += info.GetSigPathName(sigPath);
    sReport += msg;
    rv = icMaxStatus(rv, icValidateWarning);

    std::set<CIccTag*> checked; // entries may share a tag
    for (i=0; i<m_pTag->GetSize(); i++) {
      CIccTag *pTag = m_pTag->GetIndex(i);
      if (!pTag) {
        rv = icMaxStatus(rv, icValidateWarning);
        const size_t bufSize = 80;
        char buf[bufSize];
        snprintf(buf, bufSize, "Tag at index %u is NULL\n", (unsigned int)i);
        sReport += buf;
      }
      else {
        if (checked.insert(pTag).second)
          rv = icMaxStatus(rv, pTag->Validate(sigPath+icGetSigPath(pTag->GetType()), sReport, pProfile));
      }
    }
  }
  else {
    sReport += "Array Handler not connected to CIccTagArray object!";

    rv = icValidateWarning;
  }

  return rv;
}


CIccArrayColorantInfo::CIccArrayColorantInfo(CIccTagArray *pTagArray)
  : CIccArrayUnknown(pTagArray, icSigColorantInfoArray)
{
}


CIccArrayColorantInfo::~CIccArrayColorantInfo()
{

}


IIccArray* CIccArrayColorantInfo::NewCopy(CIccTagArray *pTagArray) const
{
  CIccArrayColorantInfo *rv = new (std::nothrow) CIccArrayColorantInfo(pTagArray);

  return rv;
}


void CIccArrayColorantInfo::Describe(std::string &sDescription, int /* nVerboseness */) const
{
    sDescription += "\nCIccArrayColorantInfo::Describe()\n";
}


icValidateStatus CIccArrayColorantInfo::Validate(std::string sigPath, std::string &sReport, const CIccProfile* pProfile) const
{
  icValidateStatus rv = icValidateOK;

  if (m_pTag) {
    icUInt32Number i;
    std::set<CIccTag*> checked; // entries may share a tag

    for (i = 0; i < m_pTag->GetSize(); i++) {
      CIccTag *pTag = m_pTag->GetIndex(i);
      if (!pTag) {
        rv = icMaxStatus(rv, icValidateWarning);
        const size_t bufSize = 80;
        char buf[bufSize];
        snprintf(buf, bufSize, "Tag at index %u is NULL\n", (unsigned int)i);
        sReport += buf;
      }
      else {
        if (pTag->GetTagStructType() != icSigColorantInfoStruct) {
          rv = icMaxStatus(rv, icValidateCriticalError);
            const size_t bufSize = 80;
            char buf[bufSize];
          snprintf(buf, bufSize, "Tag at index %u is not a colorantInfoStruct\n", (unsigned int)i);
          sReport += buf;
        }
        if (checked.insert(pTag).second)
          rv = icMaxStatus(rv, pTag->Validate(sigPath + icGetSigPath(pTag->GetType()), sReport, pProfile));
      }
    }
  }
  else {
    sReport += "Array Handler not connected to CIccTagArray object!";

    rv = icValidateWarning;
  }

  return rv;
}


CIccArrayNamedColor::CIccArrayNamedColor(CIccTagArray *pTagArray)
  : CIccArrayUnknown(pTagArray, icSigNamedColorArray)
{
  m_list = new icNamedColorStructList;

  m_nDeviceSamples = 0;
  m_nPcsSamples = 0;
  m_nSpectralSamples = 0;
  m_spectralRange = m_biSpectralRange = {};
  m_csPcs = icSigUnknownData;
  m_csDevice = icSigUnknownData;
  m_pZeroTint = NULL;
  m_csSpectralPcs = icSigNoSpectralData;
}


CIccArrayNamedColor::~CIccArrayNamedColor()
{
  delete m_list;
}


IIccArray* CIccArrayNamedColor::NewCopy(CIccTagArray *pTagArray) const
{
  CIccArrayNamedColor *rv = new (std::nothrow) CIccArrayNamedColor(pTagArray);

  if (rv) {
    rv->m_csPcs = m_csPcs;
    rv->m_csDevice = m_csDevice;
    rv->m_csSpectralPcs = m_csSpectralPcs;
    rv->m_spectralRange = m_spectralRange;
    rv->m_biSpectralRange = m_biSpectralRange;
  }

  return rv;
}


void CIccArrayNamedColor::Describe(std::string &sDescription, int /* nVerboseness */) const
{
    sDescription += "\nCIccArrayNamedColor::Describe()\n";
}


void CIccArrayNamedColor::SetColorSpaces(icColorSpaceSignature csPcs, icColorSpaceSignature csDevice, 
                                         icColorSpaceSignature csSpectralPcs/* =icSigNoSpectralData */,
                                         const icSpectralRange *pSpectralRange /* = NULL */,
                                         const icSpectralRange *pBiSpectralRange /* = NULL */)
{
  m_csPcs = csPcs;
  m_csDevice = csDevice;
  m_csSpectralPcs = csSpectralPcs;
  if (pSpectralRange)
    m_spectralRange = *pSpectralRange;
  else
    memset(&m_spectralRange, 0, sizeof(m_spectralRange));

  if (pBiSpectralRange)
    m_biSpectralRange = *pBiSpectralRange;
  else
    memset(&m_biSpectralRange, 0, sizeof(m_biSpectralRange));

  m_nDeviceSamples = icGetSpaceSamples(m_csDevice);
  m_nPcsSamples = icGetSpaceSamples(m_csPcs);
  m_nSpectralSamples = icGetSpaceSamples((icColorSpaceSignature)m_csSpectralPcs);
}

bool CIccArrayNamedColor::Begin()
{
  m_pZeroTint = (CIccStructNamedColor*)icGetTagStructHandlerOfType(m_pTag->GetIndex(0), icSigTintZeroStruct);

  m_list->clear();

  int i, n=m_pTag->GetSize();
  for (i=1; i<n; i++) {
    CIccStructNamedColor *pNamedColor = (CIccStructNamedColor*)icGetTagStructHandlerOfType(m_pTag->GetIndex(i), icSigNamedColorStruct);
    if (pNamedColor) {
      std::string name = pNamedColor->getName();
      if (!name.empty())
        (*m_list)[name] = pNamedColor;
    }
  }

  return true;
}

CIccStructNamedColor* CIccArrayNamedColor::FindColor(const icChar *szColor) const
{
  std::string name(szColor);

  icNamedColorStructList::const_iterator i;
  i=m_list->find(name);
  if (i!=m_list->end())
    return i->second;

  return NULL;
}

CIccStructNamedColor* CIccArrayNamedColor::FindDeviceColor(const icFloatNumber *pDevColor) const
{
  // CWE-400/CWE-834: m_nDeviceSamples is the device color space's sample count
  // (icGetSpaceSamples) and sizes both temp[] and the caller's pDevColor[]; assert
  // an explicit upper bound so a corrupted value can't drive an unbounded walk or
  // oversized allocation. Device channels never exceed nMaxDeviceSamples.
  const icUInt32Number nMaxDeviceSamples = 0xffff;
  if (m_nDeviceSamples > nMaxDeviceSamples)
    return NULL;

  icFloatNumber *temp = new (std::nothrow) icFloatNumber[m_nDeviceSamples];

  if (!temp)
    return NULL;

  icUInt32Number j;
  icUInt32Number tagSize = m_pTag->GetSize();
  for (icUInt32Number i=1; i<tagSize; i++) {
    CIccStructNamedColor *pNamedColor = (CIccStructNamedColor*)icGetTagStructHandlerOfType(m_pTag->GetIndex(i), icSigNamedColorStruct);
    if (pNamedColor) {
      CIccTag *pTag = pNamedColor->GetElem(icSigNmclDeviceDataMbr);
      if (pTag && pTag->IsNumArrayType()) {
        CIccTagNumArray *v = (CIccTagNumArray*)pTag;
        if (!m_nDeviceSamples) continue;
        icUInt32Number sampleCount = v->GetNumValues()/m_nDeviceSamples;
        if (sampleCount &&
            v->GetValues(temp, (sampleCount-1)*m_nDeviceSamples, m_nDeviceSamples)) {

          for (j=0; j<m_nDeviceSamples; j++) {
            if (temp[j]!=pDevColor[j])
              break;
          }
          // A match is every sample equal.  Testing sampleCount here instead
          // returned the first colour whose tint ramp happened to have as many
          // steps as the device has channels, whatever its values (#2879).
          if (j==m_nDeviceSamples) {
            delete [] temp;
            return pNamedColor;
          }
        }
      }
    }
  }
  delete[] temp;
  return NULL;
}

CIccStructNamedColor* CIccArrayNamedColor::FindPcsColor(const icFloatNumber *pPCS, icFloatNumber dMinDE/*=1000.0*/) const
{
  icFloatNumber dCalcDE, dLeastDE=dMinDE;
  icFloatNumber pLabIn[3], pLab[3];
  CIccStructNamedColor* leastDEindex = NULL;

  if (m_csPcs != icSigLabData) {
    icXYZtoLab(pLabIn,pPCS);
  }
  else {
    memcpy(pLabIn, pPCS, 3*sizeof(icFloatNumber));
  }

  // The colours are compared by their PCS member, a three-sample XYZ or Lab
  // value per tint step.  This read the device member with the device stride
  // instead, and on a gray profile -- one device value per step -- the three
  // value read failed and left pLab uninitialised for icDeltaE() (#2879).
  if (m_nPcsSamples != 3)
    return NULL;

  icUInt32Number tagSize = m_pTag->GetSize();
  for (icUInt32Number i=1; i<tagSize; i++) {
    CIccStructNamedColor *pNamedColor = (CIccStructNamedColor*)icGetTagStructHandlerOfType(m_pTag->GetIndex(i), icSigNamedColorStruct);
    if (pNamedColor) {
      CIccTag *pTag = pNamedColor->GetElem(icSigNmclPcsDataMbr);
      if (pTag && pTag->IsNumArrayType()) {
        CIccTagNumArray *v = (CIccTagNumArray*)pTag;
        icUInt32Number sampleCount = v->GetNumValues()/m_nPcsSamples;
        if (sampleCount && v->GetValues(pLab, (sampleCount-1)*m_nPcsSamples, m_nPcsSamples)) {
          // Stored in the array's PCS; compare in Lab, as pLabIn is.
          if (m_csPcs != icSigLabData)
            icXYZtoLab(pLab, pLab);

          dCalcDE = icDeltaE(pLabIn, pLab);

          if (dCalcDE<dMinDE && dCalcDE<dLeastDE) {
            dLeastDE = dCalcDE;
            leastDEindex = pNamedColor;
          }
        }
      }
    }
  }

  return leastDEindex;
}

CIccStructNamedColor* CIccArrayNamedColor::FindSpectralColor(const icFloatNumber *pSpec, icFloatNumber dMinRMS/*=1000.0*/) const
{
  icFloatNumber dCalcRMS, dLeastRMS=dMinRMS;
  CIccStructNamedColor* leastRMSindex = NULL;

  icFloatNumber *temp = new (std::nothrow) icFloatNumber[m_nSpectralSamples];

  if (!temp)
    return NULL;

  icUInt32Number tagSize = m_pTag->GetSize();
  for (icUInt32Number i=1; i<tagSize; i++) {
    CIccStructNamedColor *pNamedColor = (CIccStructNamedColor*)icGetTagStructHandlerOfType(m_pTag->GetIndex(i), icSigNamedColorStruct);
    if (pNamedColor) {
      // The spectral member, not the device member (#2879).
      CIccTag *pTag = pNamedColor->GetElem(icSigNmclSpectralDataMbr);
      if (pTag && pTag->IsNumArrayType()) {
        CIccTagNumArray *v = (CIccTagNumArray*)pTag;
        if (!m_nSpectralSamples) continue;
        icUInt32Number sampleCount = v->GetNumValues()/m_nSpectralSamples;
        if (sampleCount &&
            v->GetValues(temp, (sampleCount-1)*m_nSpectralSamples, m_nSpectralSamples)) {

          dCalcRMS = icRmsDif(pSpec, temp, m_nSpectralSamples);

          if (dCalcRMS<dMinRMS && dCalcRMS<dLeastRMS) {
            dLeastRMS = dCalcRMS;
            leastRMSindex = pNamedColor;
          }
        }
      }
    }
  }

  delete[] temp;

  return leastRMSindex;
}

bool CIccArrayNamedColor::GetDeviceTint(icFloatNumber *dstColor,
                                        const CIccStructNamedColor *pColor, 
                                        icFloatNumber tint/*=1.0f*/,
                                        icNamedColorlMemberSignature sig/*=icSigDeviceNmClrMember*/) const
{
  CIccTagNumArray *pZero;

  if (m_pZeroTint)
    pZero = m_pZeroTint->GetNumArray(sig);
  else
    pZero = NULL;

  if (!pColor)
    return false;

  return pColor->GetTint(dstColor, tint, pZero, sig, m_nDeviceSamples);
}


bool CIccArrayNamedColor::GetPcsTint(icFloatNumber *dstColor,
                                     const CIccStructNamedColor *pColor, 
                                     icFloatNumber tint/*=1.0f*/,
                                     icNamedColorlMemberSignature sig/*=icSigPcsNmClrMember*/) const
{
  CIccTagNumArray *pZero;

  if (m_pZeroTint)
    pZero = m_pZeroTint->GetNumArray(sig);
  else
    pZero = NULL;

  if (!pColor)
    return false;

  return pColor->GetTint(dstColor, tint, pZero, sig, m_nPcsSamples);
}

bool CIccArrayNamedColor::GetSpectralTint(icFloatNumber *dstColor,
                                          const CIccStructNamedColor *pColor, 
                                          icFloatNumber tint/*=1.0f*/,
                                          icNamedColorlMemberSignature sig/*=icSigSpectralNmClrMember*/) const
{
  CIccTagNumArray *pZero;

  if (m_pZeroTint)
    pZero = m_pZeroTint->GetNumArray(sig);
  else
    pZero = NULL;

  if (!pColor)
    return false;

  return pColor->GetTint(dstColor, tint, pZero, sig, m_nSpectralSamples);
}


icValidateStatus CIccArrayNamedColor::Validate(std::string sigPath, std::string &sReport, const CIccProfile* pProfile) const
{
  icValidateStatus rv = icValidateOK;

  if (m_pTag) {
    icUInt32Number i, n = m_pTag->GetSize();
    CIccTag *pSubTag;
    int nBad = 0;

    if (n<1) {
      sReport += "NamedColor array must have at least 1 entry\n";
      rv = icMaxStatus(rv, icValidateCriticalError);
    }

    // ICC.2:2023 12.2.5.2.5: nmclNameMbr holds the colour's unique name.
    // Begin() keys the lookup by getName(), the text up to its first NUL, so
    // two entries that compare equal there cannot both be found (#3117).
    std::map<std::string, icUInt32Number> names;
    std::set<CIccTag*> checked; // entries may share a tag

    for (i=0; i<n; i++) {
      pSubTag = m_pTag->GetIndex(i);
      if (pSubTag) {
        icStructSignature sig = pSubTag->GetTagStructType();
        if (!((i && sig==icSigNamedColorStruct) || (!i && sig==icSigTintZeroStruct))) {
          nBad++;
        }
        else {
         CIccTagStruct *pTag = (CIccTagStruct*)pSubTag;
         CIccStructNamedColor *pColor = (CIccStructNamedColor*)pTag->GetStructHandler();

         if (pColor) {
           CIccTagNumArray *pArray, *pTint;
           const size_t strSize = 256;
           char str[strSize];

           if (i) {
             std::string name = pColor->getName();
             if (!name.empty()) {
               std::map<std::string, icUInt32Number>::const_iterator dup = names.find(name);
               if (dup != names.end()) {
                 snprintf(str, strSize, "NamedColor[%u] has the same name as NamedColor[%u]\n",
                          (unsigned int)i, (unsigned int)dup->second);
                 sReport += str;
                 rv = icMaxStatus(rv, icValidateNonCompliant);
               }
               else
                 names[name] = i;
             }
           }

           pTint = pColor->GetNumArray(icSigNmclTintMbr);

           pArray = pColor->GetNumArray(icSigNmclDeviceDataMbr);
           if (pArray && m_nDeviceSamples) {
             icUInt32Number sampleCount = pArray->GetNumValues()/m_nDeviceSamples;

             if (sampleCount<1) {
               snprintf(str, strSize, "Insufficient device samples in NamedColor[%u]\n", (unsigned int)i);
               sReport += str;
               rv = icMaxStatus(rv, icValidateCriticalError);
             }
             else if (pArray->GetNumValues() != sampleCount*m_nDeviceSamples) {
               snprintf(str, strSize, "Number of Device samples isn't an even multiple of Device samples in NamedColor[%u]!\n", (unsigned int)i);
               sReport += str;
               rv = icMaxStatus(rv, icValidateCriticalError);
             }
             if (pTint && pTint->GetNumValues()!=sampleCount) {
               snprintf(str, strSize, "Number of device samples doesn't match tint values in NamedColor[%u]\n", (unsigned int)i);
               sReport += str;
               rv = icMaxStatus(rv, icValidateCriticalError);
             }
           }

           pArray = pColor->GetNumArray(icSigNmclPcsDataMbr);
           if (pArray && m_nPcsSamples) {
             icUInt32Number sampleCount = pArray->GetNumValues()/m_nPcsSamples;

             if (sampleCount<1) {
               snprintf(str, strSize, "Insufficient PCS samples in NamedColor[%u]\n", (unsigned int)i);
               sReport += str;
               rv = icMaxStatus(rv, icValidateCriticalError);
             }
             else if (pArray->GetNumValues() != sampleCount*m_nPcsSamples) {
               snprintf(str, strSize, "Number of PCS samples isn't an even multiple of PCS samples in NamedColor[%u]!\n", (unsigned int)i);
               sReport += str;
               rv = icMaxStatus(rv, icValidateCriticalError);
             }
             if (pTint && pTint->GetNumValues()!=sampleCount) {
               snprintf(str, strSize, "Number of PCS samples doesn't match tint values in NamedColor[%u]\n", (unsigned int)i);
               sReport += str;
               rv = icMaxStatus(rv, icValidateCriticalError);
             }
           }

           pArray = pColor->GetNumArray(icSigNmclSpectralDataMbr);
           if (pArray) {
             if (pArray->IsMatrixArray()) {
               CIccTagSparseMatrixArray *pArrayTag = (CIccTagSparseMatrixArray *) pArray;

               if (pArrayTag->GetChannelsPerMatrix()!= m_nSpectralSamples) {
                 snprintf(str, strSize, "Incompatible SpectralPcs samples in NamedColor[%u]\n", (unsigned int)i);
                 sReport += str;
                 rv = icMaxStatus(rv, icValidateCriticalError);
               }
             }
             else if (m_nSpectralSamples) {
               icUInt32Number sampleCount = pArray->GetNumValues()/m_nSpectralSamples;

               if (sampleCount<1) {
                 snprintf(str, strSize, "Insufficient SpectralPcs samples in NamedColor[%u]\n", (unsigned int)i);
                 sReport += str;
                 rv = icMaxStatus(rv, icValidateCriticalError);
               }
               else if (pArray->GetNumValues() != sampleCount*m_nSpectralSamples) {
                 snprintf(str, strSize, "Number of spectral samples isn't an even multiple of spectral PCS samples in Namedcolor[%u]!\n", (unsigned int)i);
                 sReport += str;
                 rv = icMaxStatus(rv, icValidateCriticalError);
               }
               if (pTint && pTint->GetNumValues()!=sampleCount) {
                 snprintf(str, strSize, "Number of SpectralPCS samples doesn't match tint values in NamedColor[%u]\n", (unsigned int)i);
                 sReport += str;
                 rv = icMaxStatus(rv, icValidateCriticalError);
               }
             }
           }
         }

        }
        if (checked.insert(pSubTag).second)
          rv = icMaxStatus(rv, pSubTag->Validate(sigPath, sReport, pProfile));
      }
      else {
        nBad++;
      }
    }
    if (nBad) {
      sReport += "NamedColor array has invalid tag struct entries!\n";
      rv = icMaxStatus(rv, icValidateCriticalError);
    }
  }

  return rv;
}


#ifdef USEICCDEVNAMESPACE
} //namespace iccDEV
#endif
