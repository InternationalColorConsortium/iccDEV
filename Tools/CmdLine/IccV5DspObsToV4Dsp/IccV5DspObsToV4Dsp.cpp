/*
    File:       iccV5DspObsToV4Dsp.cpp

    Contains:   Convert an ICCVersion5 display and observer profiles to ICCVersion4 display profile

    Version:    V1

    Copyright:  (c) see below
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
// -Initial implementation by Max Derhak 10-11-2023
//
//////////////////////////////////////////////////////////////////////


#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include "IccProfile.h"
#include "IccTag.h"
#include "IccTagMPE.h"
#include "IccTagLut.h"
#include "IccMpeBasic.h"
#include "IccMpeSpectral.h"
#include "IccUtil.h"
#include "IccProfLibVer.h"
#include "IccFileUtil.h"
#include <memory>


// we aren't sharing these, so they could be unique_ptr
typedef std::shared_ptr<CIccProfile> CIccProfileSharedPtr;
typedef std::shared_ptr<CIccApplyTagMpe> CICCApplyMPEPtr;


void Usage() {
    printf("Usage: iccV5DspObsToV4Dsp inputV5.icc inputObserverV5.icc outputV4.icc\n");
    printf("Convert an ICCVersion5 display and observer to ICCVersion4 display profile,\n");
    printf("allowing version5 profiles to be used by legacy applications.\n");
    printf("\tinputV5.icc: input version5 display profile\n");
    printf("\tinputObserverV5.icc: input version5 observer profile\n");
    printf("\toutputV4.icc: output version4 display profile\n");
    printf("Built with IccProfLib version " ICCPROFLIBVER "\n");
}


// Fit the observer's RGB primaries to the display white. The emission matrix
// adds the black offset on every call, but a v4 matrix has no offset term.
static bool DisplayMatrix(const CIccMultiProcessElement *emission, CIccApplyMpe *apply,
                          icFloatNumber matrix[9])
{
  const icFloatNumber zero[3] = { 0, 0, 0 }, one[3] = { 1, 1, 1 };
  icFloatNumber black[3], white[3];
  emission->Apply(apply, black, zero);
  emission->Apply(apply, white, one);
  if (!std::isfinite(white[1]) || white[1] <= 0)
    return false;

  const icFloatNumber normalized[3] = { white[0]/white[1], 1, white[2]/white[1] };
  for (int col=0; col<3; col++) {
    icFloatNumber rgb[3] = {}, xyz[3];
    rgb[col] = 1;
    emission->Apply(apply, xyz, rgb);
    for (int row=0; row<3; row++)
      matrix[3*row+col] = xyz[row] - black[row];
  }

  // Preserve each primary's chromaticity and count black once in full white.
  icFloatNumber inverse[9], scale[3];
  memcpy(inverse, matrix, sizeof(inverse));
  if (!icMatrixInvert3x3(inverse))
    return false;
  icVectorApplyMatrix3x3(scale, inverse, normalized);
  for (int i=0; i<9; i++)
    matrix[i] *= scale[i%3];
  return true;
}

// ICC.1:2010 Annex E.3. The display white may differ from the observer's
// reference white. Adapt the residual after c2sp. A nonlinear PCC can only
// be approximated by sampling the three primaries in a matrix/TRC profile.
static bool AdaptDisplay(CIccProfile &profile, icFloatNumber matrix[9],
                         const CIccTagMultiProcessElement *c2sp, CIccApplyTagMpe *apply)
{
  icFloatNumber pcs[9];
  for (int col=0; col<3; col++) {
    const icFloatNumber in[3] = { matrix[col], matrix[col+3], matrix[col+6] };
    icFloatNumber out[3];
    c2sp->Apply(apply, out, in);
    for (int row=0; row<3; row++)
      pcs[3*row+col] = out[row];
  }

  const icXYZNumber &white = profile.m_Header.illuminant;
  const icFloatNumber d50[3] = { icFtoD(white.X), icFtoD(white.Y), icFtoD(white.Z) };
  icFloatNumber bradford[9] = {
     0.8951f,  0.2664f, -0.1614f,
    -0.7502f,  1.7135f,  0.0367f,
     0.0389f, -0.0685f,  1.0296f
  };
  icFloatNumber cones[9], target[3];
  icMatrixMultiply3x3(cones, bradford, pcs);
  icVectorApplyMatrix3x3(target, bradford, d50);
  for (int row=0; row<3; row++) {
    icFloatNumber *p = cones + 3*row;
    const icFloatNumber sum = p[0] + p[1] + p[2];
    if (!(sum > 0))
      return false;
    for (int col=0; col<3; col++)
      p[col] *= target[row] / sum;
  }
  if (!icMatrixInvert3x3(bradford) || !icMatrixInvert3x3(matrix))
    return false;
  icMatrixMultiply3x3(pcs, bradford, cones);

  // Record the complete linear mapping from the observed primaries to
  // their adapted PCS values, including the sampled PCC (9.2.15).
  icFloatNumber chad[9];
  icMatrixMultiply3x3(chad, pcs, matrix);
  icS15Fixed16Number encoded[9], encodedChad[9];
  for (int i=0; i<9; i++) {
    if (!std::isfinite(pcs[i]) || pcs[i] < -32768 || pcs[i] >= 32768 ||
        !std::isfinite(chad[i]) || chad[i] < -32768 || chad[i] >= 32768)
      return false;
    encoded[i] = icDtoF64(pcs[i]);
    encodedChad[i] = icDtoF64(chad[i]);
    chad[i] = icFtoD(encodedChad[i]);
  }
  if (!icMatrixInvert3x3(chad))
    return false;

  // Keep RGB(1,1,1) exactly at the encoded PCS illuminant after rounding.
  for (int row=0; row<3; row++) {
    icS15Fixed16Number *p = encoded + 3*row;
    const icInt64Number delta = (icInt64Number)icDtoF(d50[row]) - p[0] - p[1] - p[2];
    const icInt64Number value = p[row] + delta;
    if (delta < -1 || delta > 1 || value < INT32_MIN || value > INT32_MAX)
      return false;
    p[row] = (icS15Fixed16Number)value;
  }
  for (int i=0; i<9; i++)
    pcs[i] = icFtoD(encoded[i]);
  if (!icMatrixInvert3x3(pcs))
    return false;

  const icSignature tags[3] = { icSigRedColorantTag, icSigGreenColorantTag, icSigBlueColorantTag };
  for (int col=0; col<3; col++) {
    CIccTagXYZ *primary = new CIccTagXYZ;
    (*primary)[0] = { encoded[col], encoded[col+3], encoded[col+6] };
    profile.AttachTag(tags[col], primary);
  }
  CIccTagXYZ *wtpt = new CIccTagXYZ;
  (*wtpt)[0] = white; // ICC.1:2010 9.2.34
  profile.AttachTag(icSigMediaWhitePointTag, wtpt);
  CIccTagS15Fixed16 *adaptation = new CIccTagS15Fixed16(9);
  for (int i=0; i<9; i++)
    (*adaptation)[i] = encodedChad[i];
  profile.AttachTag(icSigChromaticAdaptationTag, adaptation);
  return true;
}

/**
 ******************************************************************************
 * iccV5DspObsToV4Dsp -- STRICT INPUT CONTRACT
 *
 * This tool performs exactly ONE conversion (see Usage() above):
 *
 *     iccV5DspObsToV4Dsp  inputV5.icc  inputObserverV5.icc  outputV4.icc
 *
 *   inputV5.icc         : an ICC v5 *display* profile carrying SPECTRAL data --
 *                         an AToB1 multiProcessElement of exactly
 *                         [CurveSetElement, EmissionMatrixElement], 3->3 (the
 *                         spectral emission of the R/G/B primaries + white).
 *   inputObserverV5.icc : an ICC v5 *observer* / Profile Connection Conditions
 *                         profile (ColorSpace class) -- a spectralViewingConditions
 *                         tag (observer colour-matching functions + illuminant)
 *                         and a customToStandardPcc multiProcessElement, 3->3.
 *
 * It emits a plain v4.3 RGB matrix/TRC *display* profile (PCSXYZ): the display's
 * spectral emission is integrated against the observer to yield the rXYZ/gXYZ/bXYZ
 * colorants and the media white point (M*(1,1,1)) in the standard D50 PCS, and the
 * display tone response becomes rTRC/gTRC/bTRC.
 *
 * Because only this one output shape is ever produced, the implementation is
 * deliberately narrow: any input not satisfying the contract above is REJECTED
 * (return -2), never coerced.  Do not broaden the accepted inputs without
 * revisiting the construction in main().
 ******************************************************************************
 */
int main(int argc, char* argv[])
{
  if (argc < 4) {   // name + 3 arguments
    Usage();
    return 0;
  }

  // #2414: all three operands are echoed by the twelve diagnostics below, so a
  // path carrying terminal control sequences reached the console verbatim
  // (#2406).  Sanitized once here; ReadIccProfile/SaveIccProfile still get the
  // real paths.
  std::string dspName = icSanitizeConsoleText(argv[1]);
  std::string pccName = icSanitizeConsoleText(argv[2]);
  std::string outName = icSanitizeConsoleText(argv[3]);

  CIccProfileSharedPtr dspIcc( ReadIccProfile(argv[1], true) );

  if (!dspIcc) {
    printf("Unable to parse '%s'\n", dspName.c_str());
    return -2;
  }

  if (dspIcc->m_Header.version < icVersionNumberV5 ||
    dspIcc->m_Header.deviceClass != icSigDisplayClass) {
    printf("%s is not a V5 display profile\n", dspName.c_str());
    return -2;
  }

  // Per the input contract the display must be RGB: the output is an RGB
  // matrix/TRC profile built from three (1,0,0)/(0,1,0)/(0,0,1) primaries below,
  // so a non-RGB data colour space cannot be honoured.
  if (dspIcc->m_Header.colorSpace != icSigRgbData) {
    printf("%s is not an RGB display profile (data colour space must be 'RGB ')\n", dspName.c_str());
    return -2;
  }

  auto *pTagIn = static_cast<CIccTagMultiProcessElement*>(
    dspIcc->FindTagOfType(icSigAToB1Tag, icSigMultiProcessElementType));

  if (!pTagIn) {
    printf("%s doesn't have an AToB1Tag of type mulitProcessElementType\n", dspName.c_str());
    return -2;
  }

  const CIccMultiProcessElement *curveMpe, *matrixMpe;

  if (pTagIn->NumElements() != 2 ||
      pTagIn->NumInputChannels() != 3 ||
      pTagIn->NumOutputChannels() != 3 ||
      ((curveMpe = pTagIn->GetElement(0))==nullptr) ||
        curveMpe->GetType()!= icSigCurveSetElemType ||
      ((matrixMpe = pTagIn->GetElement(1))==nullptr) ||
        matrixMpe->GetType()!=icSigEmissionMatrixElemType) {
    printf("%s doesn't have a spectral emission AToB1Tag\n", dspName.c_str());
    return -2;
  }

  CIccProfileSharedPtr pccIcc( ReadIccProfile(argv[2]) );

  if (!pccIcc) {
    printf("Unable to parse '%s'\n", pccName.c_str());
    return -2;
  }

  // The observer input is a v5 Profile Connection Conditions profile, which the
  // ICC spec carries as a ColorSpace-class ('spac') profile (subclass 'pcc ').
  if (pccIcc->m_Header.version < icVersionNumberV5 ||
    pccIcc->m_Header.deviceClass != icSigColorSpaceClass) {
    printf("%s is not a V5 observer (ColorSpace-class PCC) profile\n", pccName.c_str());
    return -2;
  }

  const auto *pTagSvcn = static_cast<const CIccTagSpectralViewingConditions*>(
    pccIcc->FindTagOfType(icSigSpectralViewingConditionsTag, icSigSpectralViewingConditionsType));
  auto *pTagC2S = static_cast<CIccTagMultiProcessElement*>(
    pccIcc->FindTagOfType(icSigCustomToStandardPccTag, icSigMultiProcessElementType));

  // Require both PCC pieces the conversion actually uses: a customToStandardPcc
  // 3->3 transform, and a spectralViewingConditions tag that carries a usable
  // observer (its colour-matching functions are integrated against the display
  // emission below).  Checking getObserver() here turns a would-be cryptic
  // failure in EmissionMatrix::Begin into a clear up-front rejection.
  icSpectralRange obsRange;
  if (!pTagSvcn ||
    !pTagC2S ||
    pTagC2S->NumInputChannels() != 3 ||
    pTagC2S->NumOutputChannels() != 3 ||
    !pTagSvcn->getObserver(obsRange) ||
    !obsRange.steps) {
    printf("%s doesn't have Profile Connection Conditions (observer + customToStandardPcc)\n", pccName.c_str());
    return -2;
  }

  if (!pTagIn->Begin(icElemInterpLinear, dspIcc.get(), pccIcc.get())) {
    printf("bad tagIn in %s\n", dspName.c_str());
    return -2;
  }

  CICCApplyMPEPtr pApplyMpe( pTagIn->GetNewApply() );
  if (!pApplyMpe) {
    printf("Unable to apply the AToB1Tag of %s\n", dspName.c_str());
    return -2;
  }

  auto applyList = pApplyMpe->GetList();
  auto applyIter = applyList->begin();
  auto curveApply = applyIter->ptr;
  applyIter++;
  auto mtxApply = applyIter->ptr;

  if (!pTagC2S->Begin(icElemInterpLinear, pccIcc.get())) {
    printf("bad transform c2s in %s\n", pccName.c_str());
    return -2;
  }
  
  // Without an apply object, Apply() copies its input and the conversion is lost.
  CICCApplyMPEPtr pApplyC2S( pTagC2S->GetNewApply() );
  if (!pApplyC2S) {
    printf("Unable to apply the customToStandardPcc transform of %s\n", pccName.c_str());
    return -2;
  }

  CIccProfilePtr pIcc( new CIccProfile() );

  pIcc->InitHeader();
  pIcc->m_Header.deviceClass = icSigDisplayClass;
  pIcc->m_Header.version = icVersionNumberV4_3;
  // The output is an RGB device profile whose connection space is XYZ: a
  // matrix/TRC display profile is PCSXYZ-only (ICC.1:2010 8.4.3). InitHeader() leaves
  // colorSpace = 0 (NoData) and pcs = the icSigLabData default, so without these
  // two assignments the tool emits a header its own validator rejects (#1359
  // flags colorSpace = 0 as a critical error) and which cannot be round-tripped
  // (#1371).  Set them to match the rTRC/gTRC/bTRC + rXYZ/gXYZ/bXYZ tags below.
  pIcc->m_Header.colorSpace = icSigRgbData;
  pIcc->m_Header.pcs        = icSigXYZData;

  const CIccTag *pDesc = dspIcc->FindTag(icSigProfileDescriptionTag);

  CIccTagMultiLocalizedUnicode* pDspText = new CIccTagMultiLocalizedUnicode();
  std::string text;
  if (!icGetTagText(pDesc, text))
    text = std::string("Display profile from '") + argv[1] + "' and PCC '" + argv[2] + "'";
  pDspText->SetText(text.c_str());

  // pointer ownership is passed to the profile
  pIcc->AttachTag(icSigProfileDescriptionTag, pDspText);

  pDspText = new CIccTagMultiLocalizedUnicode();
  pDspText->SetText("Copyright (C) 2025 International Color Consortium");

  // pointer ownership is passed to the profile
  pIcc->AttachTag(icSigCopyrightTag, pDspText);

  CIccTagCurve* pTrcR = new CIccTagCurve(2048);
  CIccTagCurve* pTrcG = new CIccTagCurve(2048);
  CIccTagCurve* pTrcB = new CIccTagCurve(2048);

  icFloatNumber in[3], out[3];
  for (icUInt16Number i=0; i<2048; i++) {
    in[0] = in[1] = in[2] = (icFloatNumber)i / 2047.0f;
    curveMpe->Apply(curveApply, out, in);
    (*pTrcR)[i] = out[0];
    (*pTrcG)[i] = out[1];
    (*pTrcB)[i] = out[2];
  }
  // pointer ownership is passed to the profile
  pIcc->AttachTag(icSigRedTRCTag, pTrcR);
  pIcc->AttachTag(icSigGreenTRCTag, pTrcG);
  pIcc->AttachTag(icSigBlueTRCTag, pTrcB);

  icFloatNumber matrix[9];
  if (!DisplayMatrix(matrixMpe, mtxApply, matrix) ||
      !AdaptDisplay(*pIcc, matrix, pTagC2S, pApplyC2S.get())) {
    printf("Cannot adapt display %s to D50 with observer %s\n", dspName.c_str(), pccName.c_str());
    delete pIcc;
    return -2;
  }

  if (!SaveIccProfile(argv[3], pIcc)) {
    printf("Unable to create %s\n", outName.c_str());
    delete pIcc;
    return -1;
  }
  printf("%s successfully created\n", outName.c_str());
  delete pIcc;

  return 0;
 }
