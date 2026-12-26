/** @file
File:       IccEval.cpp

Contains:   Implementation of the CIccProfile Evaluation utilites.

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

#include <cmath>
#include "IccEval.h"
#include "IccTag.h"

#ifdef USEICCDEVNAMESPACE
namespace iccDEV {
#endif

//static const icFloatNumber SMALLNUM = (icFloatNumber)0.0001; // currently unused
//static const icFloatNumber LESSTHANONE = (icFloatNumber)(1.0 - SMALLNUM); // currently unused

// A profile round trip walks an nGran^ndim grid of device samples, running two
// CMM Apply() calls at every node.  That count explodes geometrically with the
// channel count: a 6-channel profile at the default granularity of 33 is 33^6
// ~= 1.3 billion samples and the evaluation runs for over an hour before it
// returns -- a CWE-400 uncontrolled-resource-consumption hazard reachable from
// the iccRoundTrip tool with any high-channel (or fuzzer-crafted) profile.
// In practice no real workflow round-trips a grid this dense: such profiles do
// not exist in the wild beyond ~4 channels (the embedded A2B grid alone would
// be prohibitively large), so capping the total sample budget rejects nothing
// legitimate.  A 4-channel CMYK round trip at gran 33 is 33^4 ~= 1.19M, safely
// under the cap; 5+ channels at the default granularity exceed it.
static const icUInt32Number icMaxRoundTripSamples = 2000000;

// icGetSpaceSamples() can report up to 16 device channels for the colour-space
// signatures accepted below.  Keep the input pixel and the dimensionality guard
// tied to the same limit: the previous 15-element input array was written at
// index 15 while evaluating a valid 16-channel ICC.2 profile.
static const int icMaxRoundTripDeviceSamples = 16;

// Return true when nGran^ndim would exceed icMaxRoundTripSamples, evaluated
// without overflowing icUInt32Number: the running product is compared against
// the cap divided by nGran before each multiply, so the product itself never
// wraps.  nGran < 2 is also rejected -- it is a degenerate granularity that
// would make the stepsize 1/(nGran-1) below divide by zero, and never reflects
// a real sampling request.
static bool icRoundTripSamplesExceedCap(icUInt8Number nGran, int nDim)
{
  if (nGran < 2 || nDim < 1)
    return true;

  icUInt32Number nSamples = 1;
  for (int i = 0; i < nDim; i++) {
    if (nSamples > icMaxRoundTripSamples / nGran)
      return true;
    nSamples *= nGran;
  }
  return false;
}

icStatusCMM CIccEvalCompare::EvaluateProfile(CIccProfile *pProfile, icUInt8Number nGran/* =0 */,
                                             icRenderingIntent nIntent/* =icUnknownIntent */, icXformInterp nInterp/* =icInterpLinear */,
                                             bool buseMpeTags/* =true */)
{
  if (!pProfile)
  {
    return icCmmStatCantOpenProfile;
  }

  // The round trip below builds a device->PCS transform and its inverse, so it is
  // defined only for the four classes that carry that pair.  An abstract,
  // deviceLink, namedColor or encoding profile is perfectly valid, it simply has
  // nothing to round trip -- reporting icCmmStatInvalidProfile here made
  // iccRoundTrip print "Invalid profile" for such profiles and left no way to
  // tell that apart from a genuinely damaged one (#1843).
  if (pProfile->m_Header.deviceClass!=icSigInputClass &&
    pProfile->m_Header.deviceClass!=icSigDisplayClass &&
    pProfile->m_Header.deviceClass!=icSigOutputClass &&
    pProfile->m_Header.deviceClass!=icSigColorSpaceClass)
  {
    return icCmmStatUnsupportedProfileClass;
  }

  // Connect the round-trip CMMs through the profile's native PCS.  Forcing the
  // connection space to Lab for an XYZ-PCS profile inserts a gratuitous XYZ<->Lab
  // conversion pair (the L* cube root and its inverse) into every transform leg --
  // wasted math, and numerically lossy at high chroma where the round trip should
  // be exactly invertible.  Use XYZ directly when the profile PCS is XYZ; otherwise
  // Lab.  Either way the comparison below is still performed in L*a*b*.
  const bool bXyzConnect = (pProfile->m_Header.pcs == icSigXYZData);
  const icColorSpaceSignature connSpace = bXyzConnect ? icSigXYZData : icSigLabData;
  CIccCmm dev2Lab(icSigUnknownData, connSpace);
  CIccCmm Lab2Dev2Lab(connSpace, connSpace, false);
  icXformLutType nLutType = buseMpeTags ? icXformLutColor : icXformLutColorimetric;

  icStatusCMM result;

  result = dev2Lab.AddXform(*pProfile, nIntent, nInterp, NULL, nLutType, buseMpeTags);

  if (result!=icCmmStatOk) {
    return result;
  }

  result = dev2Lab.Begin();
  if (result != icCmmStatOk) {
    return result;
  }

  result = Lab2Dev2Lab.AddXform(*pProfile, nIntent, nInterp, NULL, nLutType, buseMpeTags);
  if (result != icCmmStatOk) {
    // Only this call builds the reverse leg. Without a B2A/B2D tag,
    // spaces other than RGB and gray have no matrix/TRC fallback and
    // fail here instead of in Begin() (#3217).
    if (result == icCmmStatBadXform &&
        pProfile->m_Header.deviceClass == icSigInputClass &&
        pProfile->m_Header.colorSpace != icSigRgbData &&
        pProfile->m_Header.colorSpace != icSigGrayData &&
        !pProfile->HasPcsToDeviceTransform()) {
      return icCmmStatProfileMissingTag;
    }
    return result;
  }

  result = Lab2Dev2Lab.AddXform(*pProfile, nIntent, nInterp, NULL, nLutType, buseMpeTags);
  if (result != icCmmStatOk) {
    return result;
  }

  result = Lab2Dev2Lab.Begin();
  if (result != icCmmStatOk) {
    return result;
  }

  icFloatNumber sPixel[icMaxRoundTripDeviceSamples];
  icFloatNumber devPcs[15], roundPcs1[15], roundPcs2[15];

  const int ndim = icGetSpaceSamples(pProfile->m_Header.colorSpace);
  // safety, and add hints for static analysis
  if (ndim < 1)
    return icCmmStatUnsupported;
  if (ndim > icMaxRoundTripDeviceSamples)
    return icCmmStatTooManySamples;

  // determine granularity
  if (!nGran)
  {
    CIccTag* pTag = (CIccTag*)pProfile->FindTag( icSigAToB0Tag+(nIntent==icAbsoluteColorimetric ? icRelativeColorimetric : nIntent) );
    if ( !pTag || (ndim == 3) || !(pTag->IsMBBType()) )   // ccox - Why is ndim == 3 tested here?
    {
      nGran = 33;
    }
    else {
      CIccMBB *lutTag = (CIccMBB *)pTag;  // we now know the tag is at least MBB type
      CIccCLUT* pClut = lutTag->GetCLUT();
      if (pClut)
        nGran = pClut->GridPoints()+2;
      else
        nGran = 33;
    }
  }

  // nGran is now resolved (passed in, or derived from the A2B grid / default 33).
  // Refuse the evaluation when the resulting nGran^ndim sample count would blow
  // past the budget -- otherwise the sampling loop below runs effectively
  // forever for wide device spaces.  See issue #1405 (CWE-400).
  if (icRoundTripSamplesExceedCap(nGran, ndim))
    return icCmmStatTooManySamples;

  // ccox - what the heck are we trying to do with steps? We don't really use the values.
  const icFloatNumber stepsize = (icFloatNumber)(1.0/(icFloatNumber)(nGran-1));
  const icFloatNumber nstart = 0.0;
  const icFloatNumber nEnd = (icFloatNumber)(1.0+stepsize/2.0);
  icFloatNumber steps[icMaxRoundTripDeviceSamples + 1];
  for (int j = 0; j < icMaxRoundTripDeviceSamples + 1; j++) {
    steps[j] = nstart;
  }

  while ( steps[0] == nstart ) {
    for(int j=0; j<ndim; j++) {
      sPixel[j] = icMin(steps[j+1],1.0);
    }
    steps[ndim] = (steps[ndim]+stepsize);
    
    // NOTE - if i == 0, then we cannot access steps[i-1], but steps[0] should always be zero
    for(int i=ndim; i>0; i--) {
      if ( steps[i] > nEnd ) {
        steps[i] = nstart;
        steps[i-1] = (steps[i-1]+stepsize);
      }
      else break;
    }

    dev2Lab.Apply(devPcs, sPixel); //Convert device value to pcs from input table
    Lab2Dev2Lab.Apply(roundPcs1, devPcs);  //First round trip gets color into output gamut
    Lab2Dev2Lab.Apply(roundPcs2, roundPcs1);  //Second round trip find reproducibility error

    // Decode the PCS samples to actual L*a*b* for the dE comparison.  When the
    // connection space is XYZ the samples are internal XYZ, so undo the internal
    // scaling (icXyzFromPcs) and convert XYZ->Lab; otherwise they are internal Lab.
    if (bXyzConnect) {
      icXyzFromPcs(devPcs);    icXYZtoLab(devPcs);
      icXyzFromPcs(roundPcs1); icXYZtoLab(roundPcs1);
      icXyzFromPcs(roundPcs2); icXYZtoLab(roundPcs2);
    }
    else {
      icLabFromPcs(devPcs);
      icLabFromPcs(roundPcs1);
      icLabFromPcs(roundPcs2);
    }

    Compare(sPixel, devPcs, roundPcs1, roundPcs2);
  }
  
  return icCmmStatOk;
}

icStatusCMM CIccEvalCompare::EvaluateProfile(const icChar *szProfilePath, icUInt8Number nGrid/* =0 */, icRenderingIntent nIntent/* =icUnknownIntent */, 
                                             icXformInterp nInterp/* =icInterpLinear */, bool buseMpeTags/* =true */)
{
  CIccProfile *pProfile = ReadIccProfile(szProfilePath);

  if (!pProfile) 
    return icCmmStatCantOpenProfile;

  icStatusCMM result = EvaluateProfile(pProfile, nGrid, nIntent, nInterp, buseMpeTags);

  delete pProfile;

  return result;
}

#ifdef USEICCDEVNAMESPACE
} //namespace iccDEV
#endif
