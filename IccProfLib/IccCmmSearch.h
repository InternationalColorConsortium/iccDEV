/** @file
    File:       IccCmm.h

    Contains:   Header file for implementation of the CIccCmm class.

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
 // -Added support for Monochrome ICC profile apply by Rohit Patil 12-03-2008
 // -Integrate changes for PCS adjustment by George Pawle 12-09-2008
 //
 //////////////////////////////////////////////////////////////////////

#if !defined(_ICCCMMSEARCH_H)
#define _ICCCMMSEARCH_H

#include "IccCmm.h"
#include "IccSearch.h"
#include <vector>

#if defined(USEICCDEVNAMESPACE)
namespace iccDEV {
#endif


typedef std::shared_ptr<CIccCmm> CIccCmmPtr;
typedef std::vector<CIccCmmPtr> CIccCmmPtrArray;
typedef std::vector<IIccProfileConnectionConditions*> CIccPccPtrArray;
typedef std::vector<icFloatVector> CIccPixelArray;

/**
**************************************************************************
* Type: Class
*
* Purpose: Defines a class that provides an interface for applying pixel
*  transformations through a CIccCmmSearch cmm.
*
**************************************************************************
*/
class ICCPROFLIB_API CIccApplyCmmSearch : public CIccApplyCmm, public CIccMinSearch
{
  friend class CIccCmmSearch;
public:
  virtual ~CIccApplyCmmSearch();

  virtual icFloatNumber costFunc(CIccSearchVec& point);

  virtual bool boundsCheck(const CIccSearchVec& point, icFloatNumber& boundsCost) const;

  virtual icStatusCMM Apply(icFloatNumber* DstPixel, const icFloatNumber* SrcPixel);

  //Make sure that when DstPixel==SrcPixel the sizeof DstPixel is less than size of SrcPixel
  virtual icStatusCMM Apply(icFloatNumber* DstPixel, const icFloatNumber* SrcPixel, icUInt32Number nPixels);

  // Get the cost associated with applying SrcPixel through the search chain.
  //
  // Runs the inverse search to find device values that best match SrcPixel
  // across the attached Profile Connection Conditions (PCCs), then evaluates
  // the search's cost function at that found point.
  //
  // The cost is the PCC-weighted average of color differences (a la Euclidean
  // distance in each PCC's PCS space) between the target appearance and the
  // appearance the found device values produce under each PCC.  When the
  // PCC list spans multiple observer/illuminant conditions, this cost is
  // the unavoidable residual after the optimizer has done its best to find
  // a non-metameric match; in that role it functions as an index of
  // metamerism for the input reflectance/PCS value (lower = better match
  // across all observation conditions; 0 = perfect match everywhere; large
  // values indicate the target requires a metameric trade-off that the
  // optimizer cannot fully resolve).
  //
  // dCost is set to a non-negative value on success and to -1 on failure.
  // Returns icCmmStatOk on success.
  virtual icStatusCMM GetApplyCost(icFloatNumber& dCost, const icFloatNumber* SrcPixel);

  bool IsReady() const { return m_bReady; }

  protected:
  CIccApplyCmmSearch(CIccCmm* pCmm);

  CIccPixelArray m_mid_data;
  icFloatVector m_pixel;
  icFloatVector m_startPixel;
  size_t m_nApply;
  size_t m_nCostApply;
  icUInt16Number m_nSamples;

  bool m_bUnitBounds;
  icFloatVector m_minBounds;
  icFloatVector m_maxBounds;

  bool m_bNeedPcsToLab;
  bool m_bReady;
  CIccApplyCmm* m_pMidToDstApply;
  std::vector<CIccApplyCmm*> m_srcToMidApply;
  std::vector<CIccApplyCmm*> m_dstToMidApply;
};



class ICCPROFLIB_API CIccCmmSearch : public CIccCmm
{
  friend class CIccApplyCmmSearch;
public:
  CIccCmmSearch(bool bUseBounds=true, icFloatNumber overBoundsCost = 1.0e6, const icFloatVector &minBounds=icFloatVector(), const icFloatVector &maxBounds=icFloatVector());
  virtual ~CIccCmmSearch();

  //Must make two or three calls to some form of AddXform() before calling Begin()
  virtual icStatusCMM AddXform(CIccProfile* pProfile,
    icRenderingIntent nIntent = icUnknownIntent,
    icXformInterp nInterp = icInterpLinear,
    IIccProfileConnectionConditions* pPcc = NULL,
    icXformLutType nLutType = icXformLutColor,
    bool bUseD2BxB2DxTags = true,
    CIccCreateXformHintManager* pHintManager = NULL);  //Note: profile will be owned by the CMM
  virtual icStatusCMM AddXform(CIccProfile* /*pProfile*/,
    CIccTag* /*pXformTag*/,
    icRenderingIntent /*nIntent = icUnknownIntent*/,
    icXformInterp /*nInterp = icInterpLinear*/,
    IIccProfileConnectionConditions* /*pPcc = NULL*/,
    bool /*bUseD2BxB2DxTags = false*/,
    CIccCreateXformHintManager* /*pHintManager = NULL*/) { return icCmmStatUnsupported; }

  void SetDstInitProfile(CIccProfile* pProfile,
    icRenderingIntent nIntent,
    icXformInterp nInterp,
    IIccProfileConnectionConditions* pPcc,
    icXformLutType nLutType,
    bool bUseD2BxB2DxTags);
  void SetDstInitProfile(CIccProfile* pProfile,
    icRenderingIntent nIntent,
    icXformInterp nInterp,
    IIccProfileConnectionConditions* pPcc,
    icXformLutType nLutType,
    bool bUseD2BxB2DxTags,
    bool bAdjustPcsLuminance);

  //Note ownership of pPCC object is passed to the CMM on success (it will delete these objects)
  icStatusCMM AttachPCC(IIccProfileConnectionConditions* pPCC, icFloatNumber dWeight);

  //The Begin function should be called before Apply or GetNewApplyCmm()
  virtual icStatusCMM Begin(bool bAllocNewApply = true, bool bUsePcsConversion = false);

  //Get an additional Apply CMM object to apply pixels with.  The Apply object should be deleted by the caller.
  virtual CIccApplyCmm* GetNewApplyCmm(icStatusCMM& status);

  //Call to Detach and remove all pending IO objects attached to the profiles used by the CMM. Should be called only after Begin()
  virtual icStatusCMM RemoveAllIO();

  ///Returns the number of profiles/transforms added 
  virtual icUInt32Number GetNumXforms() const { return m_nAttached; }
  CIccProfile* GetSourceProfile() const { return m_pSrcProfile; }

  virtual void IterateXforms(IXformIterator* /*pIterater*/) const {}

  //The search writes destination-profile device values, but its own m_Xforms
  //stays empty, so the base version returns the header PCS signature. The
  //first xform of m_dst_to_mid applies the destination profile in the input
  //direction, so its source space names how those values are encoded
  //(icSigDevXYZData/icSigDevLabData for a non-abstract XYZ/Lab profile).
  virtual icColorSpaceSignature GetLastXformDest()
  {
    if (!m_dst_to_mid.empty() && m_dst_to_mid[0])
      return m_dst_to_mid[0]->GetFirstXformSource();
    return m_nDestSpace;
  }


  // Compute the search cost for SrcPixel through this CMM.
  //
  // Convenience wrapper that forwards to the underlying CIccApplyCmmSearch
  // instance bound to this CMM.  See CIccApplyCmmSearch::GetApplyCost for
  // the full description: the value returned in dCost is the PCC-weighted
  // average residual after the inverse search has found the best device-value match
  // for SrcPixel, and for multi-PCC chains it functions as an index of
  // metamerism (lower = closer match across all observation conditions;
  // 0 = perfect match everywhere; large values indicate the target requires
  // a metameric trade-off that no single device value can resolve).
  //
  // dCost is set to a non-negative value on success and to -1 on failure.
  // Returns icCmmStatOk on success, icCmmStatBad if Begin() has not been
  // called. Not thread-safe — shares state on m_pApply with Apply() and
  // other entry points; callers must serialize.
  virtual icStatusCMM GetApplyCost(icFloatNumber& dCost, const icFloatNumber* SrcPixel);

protected:

  icStatusCMM AddDstInitXform(CIccCmm* pCmm);

  int m_nAttached=0;
  bool m_bUsesBounds;
  icFloatNumber m_fOverBoundsCost;
  icFloatVector m_minBounds;
  icFloatVector m_maxBounds;

  bool m_bNeedPcsToLab;
  
  CIccProfile* m_pSrcProfile = nullptr;
  icRenderingIntent m_nSrcIntent;
  icXformInterp m_nSrcInterp;
  IIccProfileConnectionConditions* m_pSrcPcc = nullptr;
  icXformLutType m_nSrcLutType;
  bool m_bSrcUseD2BxB2DxTags;
  bool m_bSrcUseHToS = true;
  bool m_bSrcUseBPC = false;
  bool m_bSrcAdjustPcsLuminance = false;

  CIccProfile* m_pDstProfile=nullptr;
  icRenderingIntent m_nDstIntent;
  icXformInterp m_nDstInterp;
  IIccProfileConnectionConditions* m_pDstPcc = nullptr;
  icXformLutType m_nDstLutType;
  bool m_bDstUseD2BxB2DxTags;
  bool m_bDstUseHToS = true;
  bool m_bDstUseBPC = false;
  bool m_bDstAdjustPcsLuminance = false;

  CIccProfile* m_pDstInitProfile = nullptr;
  icRenderingIntent m_nDstInitIntent;
  icXformInterp m_nDstInitInterp;
  IIccProfileConnectionConditions* m_pDstInitPcc = nullptr;
  icXformLutType m_nDstInitLutType;
  bool m_bDstInitUseD2BxB2DxTags;
  bool m_bDstInitAdjustPcsLuminance = false;

  CIccProfile* m_pMidProfile=nullptr;
  icRenderingIntent m_nMidIntent;
  icXformInterp m_nMidInterp;
  IIccProfileConnectionConditions* m_pMidPcc = nullptr;
  icXformLutType m_nMidLutType;
  bool m_bMidUseD2BxB2DxTags;
  bool m_bMidUseHToS = true;
  bool m_bMidUseBPC = false;
  bool m_bMidAdjustPcsLuminance = false;

  CIccCmmPtrArray m_dst_to_mid;
  CIccCmmPtrArray m_src_to_mid;
  CIccCmmPtr m_mid_to_dst; //initial

  CIccPccPtrArray m_pcc;
  std::vector<icFloatNumber> m_weight;
};

#if defined(USEICCDEVNAMESPACE)
}; //namespace iccDEV
#endif


#endif
