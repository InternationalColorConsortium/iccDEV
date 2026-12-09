/** @file
    File:       IccMpeSpectral.cpp

    Contains:   Implementation of Basic Multi Processing Elements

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
// -Initial implementation by Max Derhak 1-30-2006
//
//////////////////////////////////////////////////////////////////////

#ifdef WIN32
#pragma warning( disable: 4786) //disable warning in <list.h>
#endif

#include <cstdio>
#include <cmath>
#include <cstring>
#include <cstdlib>
#include <limits>
#include <memory>
#include <new>
#include "IccMpeBasic.h"
#include "IccMpeSpectral.h"
#include "IccIO.h"
#include <map>
#include "IccMatrixMath.h"
#include "IccUtil.h"
#include "IccCAM.h"

namespace {
  const size_t kMaxDescribeSamples = 4096;
}

#ifdef USEICCDEVNAMESPACE
namespace iccDEV {
#endif

/**
 ******************************************************************************
 * Name: CIccMpeSpectralMatrix::CIccMpeSpectralMatrix
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccMpeSpectralMatrix::CIccMpeSpectralMatrix()
{
  m_nReserved = 0;
  m_nReserved2 = 0;
  m_nInputChannels = m_nOutputChannels = 0;
  m_size = 0;
  m_pMatrix = NULL;
  m_pOffset = NULL;
  m_pWhite = NULL;

  m_Range.start=0;
  m_Range.end=0;
  m_Range.steps=0;

  m_pApplyMtx = NULL;
}


/**
 ******************************************************************************
 * Name: CIccMpeSpectralMatrix::CIccMpeSpectralMatrix
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccMpeSpectralMatrix::CIccMpeSpectralMatrix(const CIccMpeSpectralMatrix &matrix)
{
  m_nReserved = matrix.m_nReserved;
  m_nReserved2 = matrix.m_nReserved2;

  m_nInputChannels = matrix.m_nInputChannels;
  m_nOutputChannels = matrix.m_nOutputChannels;

  m_Range = matrix.m_Range;

  m_size = matrix.m_size;
  if(matrix.m_pMatrix) {
    int num = m_size * sizeof(icFloatNumber);
    m_pMatrix = (icFloatNumber*)malloc(num);
    if (m_pMatrix)
      memcpy(m_pMatrix, matrix.m_pMatrix, num);
  }
  else
    m_pMatrix = NULL;

  if (matrix.m_pOffset) {
    int num = m_Range.steps * sizeof(icFloatNumber);
    m_pOffset = (icFloatNumber*)malloc(num);
    if (m_pOffset)
      memcpy(m_pOffset, matrix.m_pOffset, num);
  }
  else
    m_pOffset = NULL;

  if (matrix.m_pWhite) {
    int num = m_Range.steps * sizeof(icFloatNumber);
    m_pWhite = (icFloatNumber*)malloc(num);
    if (m_pWhite)
      memcpy(m_pWhite, matrix.m_pWhite, num);
  }
  else
    m_pWhite = NULL;

  m_pApplyMtx = NULL;
}

/**
 ******************************************************************************
 * Name: &CIccMpeSpectralMatrix::operator=
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
void CIccMpeSpectralMatrix::copyData(const CIccMpeSpectralMatrix &matrix)
{
  // Assigning an element to itself must not disturb it.  Every buffer below is
  // released and then re-copied out of the source, which is this same object.
  // That is not a read through freed memory: malloc() has already overwritten
  // the member by the time the memcpy reads the source pointer, so the copy is
  // the new block onto itself and the element keeps its shape while silently
  // losing its CONTENTS.  std::sort and any dedup loop assign an element to
  // itself, and copyData() is the whole body of operator=.  Guarding here
  // rather than in the three operator= bodies that reach this one also covers
  // the callers that are not assignment operators.
  if (this == &matrix)
    return;

  m_nReserved = matrix.m_nReserved;
  m_nReserved2 = matrix.m_nReserved2;

  m_nInputChannels = matrix.m_nInputChannels;
  m_nOutputChannels = matrix.m_nOutputChannels;

  m_Range = matrix.m_Range;

  free(m_pMatrix);

  m_size = matrix.m_size;
  if (matrix.m_pMatrix) {
    int num = m_size * sizeof(icFloatNumber);
    m_pMatrix = (icFloatNumber*)malloc(num);
    if (m_pMatrix)
      memcpy(m_pMatrix, matrix.m_pMatrix, num);
  }
  else
    m_pMatrix = NULL;

  free(m_pOffset);

  if (matrix.m_pOffset) {
    int num = m_Range.steps * sizeof(icFloatNumber);
    m_pOffset = (icFloatNumber*)malloc(num);
    if (m_pOffset)
      memcpy(m_pOffset, matrix.m_pOffset, num);
  }
  else
    m_pOffset = NULL;

  free(m_pWhite);

  if (matrix.m_pWhite) {
    int num = m_Range.steps * sizeof(icFloatNumber);
    m_pWhite = (icFloatNumber*)malloc(num);
    if (m_pWhite)
      memcpy(m_pWhite, matrix.m_pWhite, num);
  }
  else
    m_pWhite = NULL;

  // The apply matrix belongs to this element, was built by Begin() out of the
  // buffers being replaced above, and is deleted by the destructor.  Dropping
  // the pointer without releasing it orphans it; SetSize() already releases it
  // the same way before it resets.
  delete m_pApplyMtx;
  m_pApplyMtx = NULL;
}

/**
 ******************************************************************************
 * Name: CIccMpeSpectralMatrix::~CIccMpeSpectralMatrix
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccMpeSpectralMatrix::~CIccMpeSpectralMatrix()
{
  free(m_pMatrix);
  free(m_pOffset);
  free(m_pWhite);
  delete m_pApplyMtx;
}


/**
 ******************************************************************************
 * Name: CIccMpeSpectralMatrix::SetSize
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
bool CIccMpeSpectralMatrix::SetSize(icUInt16Number nInputChannels, icUInt16Number nOutputChannels, const icSpectralRange &range)
{
  const icUInt64Number nVectors = GetType() == icSigEmissionMatrixElemType
    ? nInputChannels : nOutputChannels;
  const icUInt64Number requiredSamples = (nVectors + 1) * range.steps;
  const icUInt64Number serializedHeaderSize =
    sizeof(icElemTypeSignature) + sizeof(icUInt32Number) +
    6 * sizeof(icUInt16Number);
  const icUInt64Number maxSerializedSamples =
    ((std::numeric_limits<icUInt32Number>::max)() - serializedHeaderSize) /
    sizeof(icFloatNumber);

  // The required white and matrix data must remain representable by the
  // 32-bit element-size contract. This is a format limit, not an
  // implementation cap; the optional offset does not reject a valid input.
  if (requiredSamples > maxSerializedSamples)
    return false;

  free(m_pMatrix);
  m_pMatrix = NULL;

  free(m_pWhite);
  m_pWhite = NULL;

  free(m_pOffset);
  m_pOffset = NULL;

  delete m_pApplyMtx;
  m_pApplyMtx = NULL;

  m_nInputChannels = nInputChannels;
  m_nOutputChannels = nOutputChannels;
  m_Range = range;

  m_size = (icUInt32Number)numVectors() * range.steps;

  m_pMatrix = (icFloatNumber*)calloc(m_size, sizeof(icFloatNumber));
  m_pOffset = (icFloatNumber*)calloc(range.steps, sizeof(icFloatNumber));
  m_pWhite = (icFloatNumber*)calloc(range.steps, sizeof(icFloatNumber));

  if (!m_pMatrix || !m_pOffset || !m_pWhite) {
    m_size = 0;
    return false;
  }

  return true;
}

/**
 ******************************************************************************
 * Name: CIccMpeSpectralMatrix::Describe
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
void CIccMpeSpectralMatrix::Describe(std::string &sDescription, int /* nVerboseness */)
{
  const size_t bufSize = 81;
  icChar buf[bufSize];
  int i, j;
  icFloatNumber *data = m_pMatrix;

  snprintf(buf, bufSize, "BEGIN_%s %d %d \n", GetDescribeName(), m_nInputChannels, m_nOutputChannels);
  sDescription += buf;

  snprintf(buf, bufSize, "RANGE %f %f %d\n", icF16toF(m_Range.start), icF16toF(m_Range.end), m_Range.steps);
  sDescription += buf;

  size_t rangeSteps = static_cast<size_t>(m_Range.steps);
  size_t describeSteps = rangeSteps < kMaxDescribeSamples ? rangeSteps : kMaxDescribeSamples;

  sDescription += "White\n";
  if (m_pWhite) {
    for (j=0; j<(int)describeSteps; j++) {
      if (j)
        sDescription += " ";
      snprintf(buf, bufSize, "%12.8lf", m_pWhite[j]);
      sDescription += buf;
    }
    if (describeSteps < rangeSteps)
      sDescription += " ...";
  }
  sDescription += "\n";

  sDescription += "BLACK_OFFSET\n";
  if (m_pOffset) {
    for (j=0; j<(int)describeSteps; j++) {
      if (j)
        sDescription += " ";
      snprintf(buf, bufSize, "%12.8lf", m_pOffset[j]);
      sDescription += buf;
    }
    if (describeSteps < rangeSteps)
      sDescription += " ...";
  }
  sDescription += "\n";

  if (data) {
    icUInt16Number nVectors = numVectors();

    sDescription += "CHANNEL_DATA\n";
    // SetSize allocates numVectors() * range.steps floats in row-major order.
    icFloatNumber *end = m_pMatrix + m_size;
    size_t steps = rangeSteps;
    for (j=0; j<(int)nVectors && data < end; j++) {
      size_t remaining = static_cast<size_t>(end - data);
      size_t rowCount = remaining < steps ? remaining : steps;
      size_t describeCount = rowCount > describeSteps ? describeSteps : rowCount;
      for (i=0; i<(int)describeCount; i++) {
        if (i)
          sDescription += " ";
        snprintf(buf, bufSize, "%12.8lf", data[i]);
        sDescription += buf;
      }
      if (describeCount < steps)
        sDescription += " ...";
      sDescription += "\n";
      data += rowCount;
    }
  }

  snprintf(buf, bufSize, "END_%s\n", GetDescribeName());
  sDescription += buf;
}

/**
 ******************************************************************************
 * Name: CIccMpeSpectralMatrix::Read
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
bool CIccMpeSpectralMatrix::Read(icUInt32Number size, CIccIO *pIO)
{
  icElemTypeSignature sig;
  
  icUInt32Number headerSize = sizeof(icElemTypeSignature) + 
    sizeof(icUInt32Number) + 
    sizeof(icUInt16Number) + 
    sizeof(icUInt16Number) +
    sizeof(icUInt16Number) +
    sizeof(icUInt16Number) +
    sizeof(icUInt16Number) +
    sizeof(icUInt16Number);

  if (headerSize > size)
    return false;

  if (!pIO) {
    return false;
  }

  icUInt16Number nInputChannels, nOutputChannels;
  icSpectralRange range;

  if (!pIO->Read32(&sig))
    return false;

  if (!pIO->Read32(&m_nReserved))
    return false;

  if (!pIO->Read16(&nInputChannels))
    return false;

  if (!pIO->Read16(&nOutputChannels))
    return false;

  if (nInputChannels < 1 || nOutputChannels != 3)
    return false;

  if (!pIO->Read16(&range.start))
    return false;

  if (!pIO->Read16(&range.end))
    return false;

  if (!pIO->Read16(&range.steps))
    return false;

  if (range.steps < 2)
    return false;

  if (!pIO->Read16(&m_nReserved2))
    return false;

  // SetSize() allocates the complete matrix before the reads below validate
  // its serialized samples. Reject dimensions that cannot fit the enclosing
  // element first. An emission matrix stores one vector per input channel;
  // the inverse form stores one vector per output channel. Both require a
  // white vector, while the offset vector is optional.
  const icUInt64Number nVectors = GetType() == icSigEmissionMatrixElemType
    ? nInputChannels : nOutputChannels;
  const icUInt64Number requiredBytes =
    (nVectors + 1) * range.steps * sizeof(icFloatNumber);
  if (requiredBytes > size - headerSize)
    return false;

  if (!SetSize(nInputChannels, nOutputChannels, range))
    return false;
  if (!m_pWhite || !m_pMatrix || !m_pOffset)
    return false;

  if (size<headerSize + (int)range.steps*sizeof(icFloatNumber))
    return false;

  //Read White data
  if (pIO->ReadFloat32Float(m_pWhite, range.steps)!=range.steps)
    return false;

  if (size<headerSize + (int)range.steps*sizeof(icFloatNumber) + m_size * sizeof(icFloatNumber))
    return false;

  //Read Matrix data
  if (pIO->ReadFloat32Float(m_pMatrix, m_size)!= m_size)
    return false;

  if (size>=headerSize + 2*(int)range.steps*sizeof(icFloatNumber) + m_size * sizeof(icFloatNumber)) {
    if (pIO->ReadFloat32Float(m_pOffset, range.steps)!=range.steps)
      return false;
  }
  else {
    memset(m_pOffset, 0, (int)range.steps*sizeof(icFloatNumber));
  }
  
  return true;
}

/**
 ******************************************************************************
 * Name: CIccMpeSpectralMatrix::Write
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
bool CIccMpeSpectralMatrix::Write(CIccIO *pIO)
{
  icElemTypeSignature sig = GetType();

  if (!pIO)
    return false;

  if (!pIO->Write32(&sig))
    return false;

  if (!pIO->Write32(&m_nReserved))
    return false;

  if (!pIO->Write16(&m_nInputChannels))
    return false;

  if (!pIO->Write16(&m_nOutputChannels))
    return false;

  if (!pIO->Write16(&m_Range.start))
    return false;

  if (!pIO->Write16(&m_Range.end))
    return false;

  if (!pIO->Write16(&m_Range.steps))
    return false;

  if (!pIO->Write16(&m_nReserved2))
    return false;

  if (m_pWhite) {
    if (pIO->WriteFloat32Float(m_pWhite, m_Range.steps)!=m_Range.steps)
      return false;
  }
  else if (m_Range.steps) {
    return false;
  }

  if (m_pMatrix) {
    if (pIO->WriteFloat32Float(m_pMatrix, m_size)!= m_size)
      return false;
  }

  //Write Constant data
  if (m_pOffset) {
    if (pIO->WriteFloat32Float(m_pOffset, m_Range.steps)!=m_Range.steps)
      return false;
  }

  return true;
}

/**
 ******************************************************************************
 * Name: CIccMpeSpectralMatrix::Validate
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
icValidateStatus CIccMpeSpectralMatrix::Validate(std::string sigPath, std::string &sReport, const CIccTagMultiProcessElement* pMPE/*=NULL*/, const CIccProfile *pProfile/*=NULL*/) const
{
  std::string mpeSigPath = sigPath + icGetSigPath(GetType());
  icValidateStatus rv = CIccMultiProcessElement::Validate(sigPath, sReport, pMPE, pProfile);
  
  if (m_Range.steps < 2) {
    CIccInfo Info;
    std::string sSigPathName = Info.GetSigPathName(mpeSigPath);

    sReport += icMsgValidateCriticalError;
    sReport += sSigPathName;
    sReport += " - Cannot have fewer than two spectral range steps!\n";
    rv = icMaxStatus(rv, icValidateCriticalError);
  }

  if (m_nInputChannels < 1) {
    CIccInfo Info;
    std::string sSigPathName = Info.GetSigPathName(mpeSigPath);

    sReport += icMsgValidateCriticalError;
    sReport += sSigPathName;
    sReport += " - Cannot have zero Input Channels!\n";
    rv = icMaxStatus(rv, icValidateCriticalError);
  }

  if (m_nOutputChannels != 3) {
    CIccInfo Info;
    std::string sSigPathName = Info.GetSigPathName(mpeSigPath);

    sReport += icMsgValidateCriticalError;
    sReport += sSigPathName;
    sReport += " - Output Channels must be 3!\n";
    rv = icMaxStatus(rv, icValidateCriticalError);
  }

  if (!m_pWhite) {
    CIccInfo Info;
    std::string sSigPathName = Info.GetSigPathName(mpeSigPath);

    sReport += icMsgValidateCriticalError;
    sReport += sSigPathName;
    sReport += " - Has Empty White data!\n";
    rv = icMaxStatus(rv, icValidateCriticalError);
  }

  if (!m_pMatrix) {
    CIccInfo Info;
    std::string sSigPathName = Info.GetSigPathName(mpeSigPath);

    sReport += icMsgValidateCriticalError;
    sReport += sSigPathName;
    sReport += " - Has Empty Matrix data!\n";
    rv = icMaxStatus(rv, icValidateCriticalError);
  }

  if (!m_pOffset) {
    CIccInfo Info;
    std::string sSigPathName = Info.GetSigPathName(mpeSigPath);

    sReport += icMsgValidateCriticalError;
    sReport += sSigPathName;
    sReport += " - Has Empty Matrix Constant data!\n";
    rv = icMaxStatus(rv, icValidateCriticalError);
  }

  if (m_Range.start>= m_Range.end || m_Range.steps < 2) {
    CIccInfo Info;
    std::string sSigPathName = Info.GetSigPathName(mpeSigPath);

    sReport += icMsgValidateCriticalError;
    sReport += sSigPathName;
    sReport += " - Has an invalid spectral range!\n";
    rv = icMaxStatus(rv, icValidateCriticalError);
  }

  return rv;
}

/**
 ******************************************************************************
 * Name: CIccMpeEmissionMatrix::Begin
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
bool CIccMpeEmissionMatrix::Begin(icElemInterp /* nInterp */, CIccTagMultiProcessElement *pMPE)
{
  if (!m_pOffset ||!pMPE || !m_pMatrix || m_nOutputChannels != 3)
    return false;

  IIccProfileConnectionConditions *pAppliedPCC = pMPE->GetAppliedPCC();
  if (!pAppliedPCC)
    return false;
 
  const CIccTagSpectralViewingConditions *pSVC = pAppliedPCC->getPccViewingConditions();
  if (!pSVC)
    return false;

  CIccMatrixMath observer(3, m_Range.steps);
  icFloat32Number *pSrc, *pMtx;

  if (!pAppliedPCC->getEmissiveObserver(m_Range, m_pWhite, observer.entry(0)))
    return false;

  //convert m_Matrix emission values to a matrix of XYZ column vectors
  m_pApplyMtx = new (std::nothrow) CIccMatrixMath(3,m_nInputChannels);

  if (!m_pApplyMtx)
    return false;

  icFloatNumber xyz[3];
  int i;

  pSrc = m_pMatrix;
  pMtx = m_pApplyMtx->entry(0);
  for (i=0; i<m_nInputChannels; i++) {
    observer.VectorMult(xyz, pSrc);
    pSrc += m_Range.steps;

    pMtx[0] = xyz[0];
    pMtx[m_nInputChannels] = xyz[1];
    pMtx[2*m_nInputChannels] = xyz[2];
    pMtx++;
  }

  //Now convert offset emission to XYZ offset
  observer.VectorMult(m_xyzOffset, m_pOffset);

  return true;
}

/**
 ******************************************************************************
 * Name: CIccMpeEmissionMatrix::Apply
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
void CIccMpeEmissionMatrix::Apply(CIccApplyMpe * /* pApply */, icFloatNumber *dstPixel, const icFloatNumber *srcPixel) const
{
  // No null test: Begin() returns false when m_pApplyMtx could not be built, and
  // an element whose Begin() failed is never applied. The former else branch
  // zeroed the output for a state that cannot reach here.
  m_pApplyMtx->VectorMult(dstPixel, srcPixel);
  dstPixel[0] += m_xyzOffset[0];
  dstPixel[1] += m_xyzOffset[1];
  dstPixel[2] += m_xyzOffset[2];
}


/**
 ******************************************************************************
 * Name: CIccMpeInvEmissionMatrix::Begin
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
bool CIccMpeInvEmissionMatrix::Begin(icElemInterp /* nInterp */, CIccTagMultiProcessElement *pMPE)
{
  if (!m_pOffset ||!pMPE || !m_pMatrix || m_nInputChannels != 3 || m_nOutputChannels != 3)
    return false;

  IIccProfileConnectionConditions *pAppliedPCC = pMPE->GetAppliedPCC();
  if (!pAppliedPCC)
    return false;
 
  const CIccTagSpectralViewingConditions *pSVC = pAppliedPCC->getPccViewingConditions();
  if (!pSVC)
    return false;

  CIccMatrixMath observer(3, m_Range.steps);
  icFloat32Number *pSrc, *pMtx;

  if (!pAppliedPCC->getEmissiveObserver(m_Range, m_pWhite, observer.entry(0)))
    return false;

  observer.VectorMult(m_xyzOffset, m_pOffset);

  //convert m_Matrix emission values to a matrix of XYZ column vectors
  m_pApplyMtx = new (std::nothrow) CIccMatrixMath(3,m_nInputChannels);

  if (!m_pApplyMtx)
    return false;

  icFloatNumber xyz[3];
  int i;

  pSrc = m_pMatrix;
  pMtx = m_pApplyMtx->entry(0);
  for (i=0; i<m_nInputChannels; i++) {
    observer.VectorMult(xyz, pSrc);
    pSrc += m_Range.steps;

    pMtx[0] = xyz[0];
    pMtx[m_nInputChannels] = xyz[1];
    pMtx[2*m_nInputChannels] = xyz[2];
    pMtx++;
  }

  m_pApplyMtx->Invert();

  return true;
}

/**
 ******************************************************************************
 * Name: CIccMpeInvEmissionMatrix::Apply
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
void CIccMpeInvEmissionMatrix::Apply(CIccApplyMpe * /* pApply */, icFloatNumber *dstPixel, const icFloatNumber *srcPixel) const
{
  // No null test, for the same reason as CIccMpeEmissionMatrix::Apply above.
  icFloatNumber xyz[3];
  xyz[0] = srcPixel[0] - m_xyzOffset[0];
  xyz[1] = srcPixel[1] - m_xyzOffset[1];
  xyz[2] = srcPixel[2] - m_xyzOffset[2];
  m_pApplyMtx->VectorMult(dstPixel, xyz);
}

/**
 ******************************************************************************
 * Name: CIccMpeInvEmissionMatrix::Validate
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
icValidateStatus CIccMpeInvEmissionMatrix::Validate(std::string sigPath, std::string &sReport, const CIccTagMultiProcessElement* pMPE/*=NULL*/, const CIccProfile *pProfile/*=NULL*/) const
{
  std::string mpeSigPath = sigPath + icGetSigPath(GetType());
  icValidateStatus rv = CIccMpeSpectralMatrix::Validate(sigPath, sReport, pMPE, pProfile);

  if (m_nInputChannels != 3) {
    CIccInfo Info;
    std::string sSigPathName = Info.GetSigPathName(mpeSigPath);

    sReport += icMsgValidateCriticalError;
    sReport += sSigPathName;
    sReport += " - Input Channels must be 3!\n";
    rv = icMaxStatus(rv, icValidateCriticalError);
  }

  return rv;
}

static icFloatNumber NoClip(icFloatNumber v)
{
  return v;
}



/**
 ******************************************************************************
 * Name: CIccMpeSpectralCLUT::CIccMpeSpectralCLUT
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccMpeSpectralCLUT::CIccMpeSpectralCLUT()
{
  m_nInputChannels = 0;
  m_nOutputChannels = 0;

  m_nReserved = 0;

  m_Range.start = 0;
  m_Range.end = 0;
  m_Range.steps = 0;

  m_nStorageType = icValueTypeFloat32;
  m_flags = 0;

  m_pCLUT = NULL;
  m_pApplyCLUT = NULL;
  m_pWhite = NULL;
}

/**
 ******************************************************************************
 * Name: CIccMpeSpectralCLUT::CIccMpeSpectralCLUT
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccMpeSpectralCLUT::CIccMpeSpectralCLUT(const CIccMpeSpectralCLUT &clut)
{
  if (clut.m_pCLUT)
    m_pCLUT = new CIccCLUT(*clut.m_pCLUT);
  else
    m_pCLUT = NULL;

  if (clut.m_pApplyCLUT)
    m_pApplyCLUT = new CIccCLUT(*clut.m_pApplyCLUT);
  else
    m_pApplyCLUT = NULL;

  if (clut.m_pWhite) {
    m_pWhite = (icFloatNumber *)malloc((int)clut.m_Range.steps*sizeof(icFloatNumber));
    if (m_pWhite)
      memcpy(m_pWhite, clut.m_pWhite, clut.m_Range.steps*sizeof(icFloatNumber));
  }
  else
    m_pWhite = NULL;

  m_nReserved = clut.m_nReserved;
  m_nInputChannels = clut.m_nInputChannels;
  m_nOutputChannels = clut.m_nOutputChannels;

  m_Range = clut.m_Range;
  m_nStorageType = clut.m_nStorageType;
  m_flags = clut.m_flags;
}

/**
 ******************************************************************************
 * Name: &CIccMpeSpectralCLUT::operator=
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
void CIccMpeSpectralCLUT::copyData(const CIccMpeSpectralCLUT &clut)
{
  // As in CIccMpeSpectralMatrix::copyData above, but this one is worse: the
  // three releases happen before anything is read, so the copy constructor
  // below dereferences the table this call just freed.  CIccMpeCLUT::operator=
  // already opens with the same guard.
  if (this == &clut)
    return;

  delete m_pCLUT;
  delete m_pApplyCLUT;
  free(m_pWhite);

  if (clut.m_pCLUT)
    m_pCLUT = new CIccCLUT(*clut.m_pCLUT);
  else
    m_pCLUT = NULL;

  if (clut.m_pApplyCLUT)
    m_pApplyCLUT = new CIccCLUT(*clut.m_pApplyCLUT);
  else
    m_pApplyCLUT = NULL;

  if (clut.m_pWhite) {
    m_pWhite = (icFloatNumber *)malloc((int)clut.m_Range.steps*sizeof(icFloatNumber));
    if (m_pWhite)
      memcpy(m_pWhite, clut.m_pWhite, clut.m_Range.steps*sizeof(icFloatNumber));
  }
  else
    m_pWhite = NULL;

  m_nReserved = clut.m_nReserved;
  m_nInputChannels = clut.m_nInputChannels;
  m_nOutputChannels = clut.m_nOutputChannels;

  m_Range = clut.m_Range;
  m_nStorageType = clut.m_nStorageType;
  m_flags = clut.m_flags;
}

/**
 ******************************************************************************
 * Name: CIccMpeSpectralCLUT::~CIccMpeSpectralCLUT
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccMpeSpectralCLUT::~CIccMpeSpectralCLUT()
{
  delete m_pCLUT;
  delete m_pApplyCLUT;
  free(m_pWhite);
}

/**
 ******************************************************************************
 * Name: CIccMpeSpectralCLUT::SetCLUT
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
void CIccMpeSpectralCLUT::SetData(CIccCLUT *pCLUT, icUInt16Number nStorageType, 
                                  const icSpectralRange &range, icFloatNumber *pWhite,
                                  icUInt16Number nOutputChannels)
{
  // GetCLUT() and GetWhite() both hand a member out, so SetData() must not
  // release either one when it is handed back the pointer it already holds.
  // Only the release is skipped; everything the call refreshes still runs.
  if (m_pCLUT != pCLUT)
    delete m_pCLUT;

  m_pCLUT = pCLUT;
  if (pCLUT) {
    pCLUT->SetClipFunc(NoClip);
    m_nInputChannels = pCLUT->GetInputDim();
    m_nOutputChannels = nOutputChannels;
  }

  m_nStorageType = nStorageType;

  // The apply table is a second CIccCLUT this element owns, built by Begin()
  // and handed out by the public GetApplyCLUT().  m_pCLUT holds pCLUT by now,
  // so this test is "the caller did not just hand us the apply table": when it
  // did, releasing it here would leave m_pCLUT dangling for the destructor.
  // Skipping the release is leak-free -- the two alias, so ownership has simply
  // passed to m_pCLUT, and the source table this call installs is stale as an
  // apply table either way.
  if (m_pApplyCLUT != m_pCLUT)
    delete m_pApplyCLUT;
  m_pApplyCLUT = NULL;

  m_Range = range;

  if (m_pWhite != pWhite)
    free(m_pWhite);

  m_pWhite = pWhite;
}

/**
 ******************************************************************************
 * Name: CIccMpeSpectralCLUT::Describe
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
void CIccMpeSpectralCLUT::Describe(std::string &sDescription, int nVerboseness)
{
  if (m_pCLUT) {
    m_pCLUT->DumpLut(sDescription, GetDescribeName(), icSigUnknownData, icSigUnknownData, nVerboseness);
  }
}


/**
******************************************************************************
* Name: CIccMpeSpectralCLUT::Read
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
bool CIccMpeSpectralCLUT::Read(icUInt32Number size, CIccIO *pIO)
{
  icTagTypeSignature sig;

  icUInt32Number headerSize = sizeof(icTagTypeSignature) + 
    sizeof(icUInt32Number) + 
    sizeof(icUInt32Number) + 
    sizeof(icUInt16Number) + 
    sizeof(icUInt16Number) + 
    sizeof(icUInt16Number) +
    sizeof(icUInt16Number) +
    sizeof(icUInt16Number) +
    sizeof(icUInt16Number) +
    16 * sizeof(icUInt8Number);

  if (headerSize > size)
    return false;

  const icUInt32Number dataSize = size - headerSize;
  // A zero size selects CIccCLUT::Init()'s unbounded programmatic form. A
  // serialized element must contain samples after its fixed header.
  if (!dataSize)
    return false;

  if (!pIO) {
    return false;
  }

  if (!pIO->Read32(&sig))
    return false;

  if (!pIO->Read32(&m_nReserved))
    return false;

  if (!pIO->Read16(&m_nInputChannels))
    return false;

  if (!pIO->Read16(&m_nOutputChannels))
    return false;

  if (m_nInputChannels < 1 || m_nOutputChannels < 1)
    return false;

  // m_nInputChannels is a 16-bit field taken straight from the profile, and it
  // is narrowed to icUInt8Number when the CLUT is constructed below. The bound
  // that matters here is therefore not only CIccCLUT's 16-input maximum but the
  // cast: a declared 256 truncates to 0 and a declared 257 truncates to 1, so
  // the count this element reports through NumInputChannels() stops describing
  // the CLUT that backs it. The out-of-range values are already refused, if only
  // by accident -- Init() below rejects an m_nInput of 0 or >16, leaves m_pData
  // NULL, and the GetData(0) check that follows turns that into a failed Read.
  // The truncating ones are not: 257 produces a readable element advertising 257
  // input channels over a one-dimensional CLUT, and because
  // icNumColorSpaceChannels() is the low 16 bits of the colour space signature,
  // a header can declare a 257-channel N-channel space and satisfy the
  // inputSamples == NumInputChannels() equality in CIccXformMpe::Begin. The
  // element then applies, reading channel 0 and silently discarding the other
  // 256. Bound the field before the cast, as CIccMpeCLUT::Read (IccMpeBasic.cpp)
  // and CIccMpeExtCLUT::Read already do, so the count and the CLUT cannot
  // disagree.
  if (m_nInputChannels > 16)
    return false;

  if (!pIO->Read32(&m_flags))
    return false;

  if (!pIO->Read16(&m_Range.start))
    return false;

  if (!pIO->Read16(&m_Range.end))
    return false;

  if (!pIO->Read16(&m_Range.steps))
    return false;

  if (m_Range.steps < 2)
    return false;

  if (!pIO->Read16(&m_nStorageType))
    return false;

  icUInt8Number gridPoints[16];

  if (pIO->Read8(gridPoints, 16)!=16) {
    return false;
  }

  m_pCLUT = new (std::nothrow) CIccCLUT((icUInt8Number)m_nInputChannels, (icUInt16Number)m_Range.steps, 4);

  if (!m_pCLUT)
    return false;

  m_pCLUT->SetClipFunc(NoClip);
  icUInt32Number nBytesPerSample = icGetStorageTypeBytes(m_nStorageType);
  
  if (!nBytesPerSample)
    return false;

  // The GetData(0) check below has been catching this failure by side effect --
  // Init() leaves m_pData NULL when it refuses, and GetData(0) is &m_pData[0].
  // Say it directly, so the rejection does not depend on GetData()'s current
  // shape, and so the reason a malformed CLUT is refused appears at the point of
  // refusal. CIccMpeExtCLUT::Read in IccMpeBasic.cpp already reads this way.
  if (!m_pCLUT->Init(gridPoints, dataSize, nBytesPerSample))
    return false;

  icFloatNumber *pData = m_pCLUT->GetData(0);

  if (!pData)
    return false;

  size_t nPoints = (size_t)m_pCLUT->NumPoints()*(int)m_Range.steps;

  switch(m_nStorageType) {
    case icValueTypeUInt8:
      if (pIO->ReadUInt8Float(pData,nPoints)!= nPoints)
        return false;
      break;

    case icValueTypeUInt16:
      if (pIO->ReadUInt16Float(pData,nPoints)!= nPoints)
        return false;
      break;

    case icValueTypeFloat16:
      if (pIO->ReadFloat16Float(pData,nPoints)!= nPoints)
        return false;
      break;

    case icValueTypeFloat32:
      if (pIO->ReadFloat32Float(pData,nPoints)!= nPoints)
        return false;
      break;

    default:
      return false;
  }
  
  size_t nHeaderAndSamples = nPoints * nBytesPerSample + headerSize;
  if (nHeaderAndSamples > (size_t)size)
    return false;

  if (m_Range.steps * nBytesPerSample + nHeaderAndSamples > (size_t)size)
    return false;

  m_pWhite = (icFloatNumber *)malloc((int)m_Range.steps*sizeof(icFloatNumber));
  if (!m_pWhite)
    return false;

  switch(m_nStorageType) {
    case icValueTypeUInt8:
      if (pIO->ReadUInt8Float(m_pWhite,m_Range.steps)!= m_Range.steps)
        return false;
      break;

    case icValueTypeUInt16:
      if (pIO->ReadUInt16Float(m_pWhite,m_Range.steps)!= m_Range.steps)
        return false;
      break;

    case icValueTypeFloat16:
      if (pIO->ReadFloat16Float(m_pWhite,m_Range.steps)!= m_Range.steps)
        return false;
      break;

    case icValueTypeFloat32:
      if (pIO->ReadFloat32Float(m_pWhite,m_Range.steps)!= m_Range.steps)
        return false;
      break;

    default:
      return false;
  }


  return true;
}

/**
******************************************************************************
* Name: CIccMpeSpectralCLUT::Write
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
bool CIccMpeSpectralCLUT::Write(CIccIO *pIO)
{
  icElemTypeSignature sig = GetType();

  if (!pIO)
    return false;

  if (!pIO->Write32(&sig))
    return false;

  if (!pIO->Write32(&m_nReserved))
    return false;

  if (!pIO->Write16(&m_nInputChannels))
    return false;

  if (!pIO->Write16(&m_nOutputChannels))
    return false;

  if (!pIO->Write32(&m_flags))
    return false;

  if (!pIO->Write16(&m_Range.start))
    return false;

  if (!pIO->Write16(&m_Range.end))
    return false;

  if (!pIO->Write16(&m_Range.steps))
    return false;

  if (!pIO->Write16(&m_nStorageType))
    return false;

  if (m_pCLUT) {
    icUInt8Number gridPoints[16];
    int i;

    for (i=0; i<16; i++)
      gridPoints[i] = m_pCLUT->GridPoint(i);

    if (pIO->Write8(gridPoints, 16)!=16)
      return false;

    icFloatNumber *pData = m_pCLUT->GetData(0);
    size_t nPoints = (size_t)m_pCLUT->NumPoints()*(int)m_Range.steps;

    switch(m_nStorageType) {
    case icValueTypeUInt8:
      if (pIO->WriteUInt8Float(pData,nPoints)!= nPoints)
        return false;
      break;

    case icValueTypeUInt16:
      if (pIO->WriteUInt16Float(pData,nPoints)!= nPoints)
        return false;
      break;

    case icValueTypeFloat16:
      if (pIO->WriteFloat16Float(pData,nPoints)!= nPoints)
        return false;
      break;

    case icValueTypeFloat32:
      if (pIO->WriteFloat32Float(pData,nPoints)!= nPoints)
        return false;
      break;

    default:
      return false;
    }
  }

  if (m_pWhite) {
    switch(m_nStorageType) {
    case icValueTypeUInt8:
      if (pIO->WriteUInt8Float(m_pWhite, m_Range.steps)!= m_Range.steps)
        return false;
      break;

    case icValueTypeUInt16:
      if (pIO->WriteUInt16Float(m_pWhite, m_Range.steps)!= m_Range.steps)
        return false;
      break;

    case icValueTypeFloat16:
      if (pIO->WriteFloat16Float(m_pWhite, m_Range.steps)!= m_Range.steps)
        return false;
      break;

    case icValueTypeFloat32:
      if (pIO->WriteFloat32Float(m_pWhite, m_Range.steps)!= m_Range.steps)
        return false;
      break;

    default:
      return false;
    }
  }
  else if (m_Range.steps) {
    return false;
  }

  return true;
}

/**
******************************************************************************
* Name: CIccMpeSpectralCLUT::GetNewApply
*
* Purpose:
*
* Args:
*
* Return:
******************************************************************************/
CIccApplyMpe* CIccMpeSpectralCLUT::GetNewApply(CIccApplyTagMpe* /* pApplyTag */)
{
  // Apply() interpolates m_pApplyCLUT, the colorimetric CLUT Begin() builds,
  // so the interpolation scratch must come from it too.  m_pCLUT is the
  // spectral CLUT as read and is never begun, so its node table is empty: the
  // scratch built from it was zero bytes, and InterpND() -- used from seven
  // inputs up -- wrote past it (#2870).  Without m_pApplyCLUT there is nothing
  // Apply() could use.
  if (!m_pApplyCLUT) {
    return NULL;
  }

  CIccApplyCLUT* pApply = m_pApplyCLUT->GetNewApply();
  if (!pApply)
    return NULL;

  CIccApplyMpeSpectralCLUT* rv = new (std::nothrow) CIccApplyMpeSpectralCLUT(this, pApply);
  if (!rv)
    delete pApply;

  return rv;
}

/**
 ******************************************************************************
 * Name: CIccMpeEmissionCLUT::Apply
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
void CIccMpeSpectralCLUT::Apply(CIccApplyMpe *pApply, icFloatNumber *dstPixel, const icFloatNumber *srcPixel) const
{
  const CIccCLUT *pCLUT = m_pApplyCLUT;

  switch(m_interpType) {
  case ic1dInterp:
    pCLUT->Interp1d(dstPixel, srcPixel);
    break;
  case ic2dInterp:
    pCLUT->Interp2d(dstPixel, srcPixel);
    break;
  case ic3dInterpTetra:
    pCLUT->Interp3dTetra(dstPixel, srcPixel);
    break;
  case ic3dInterp:
    pCLUT->Interp3d(dstPixel, srcPixel);
    break;
  case ic4dInterp:
    pCLUT->Interp4d(dstPixel, srcPixel);
    break;
  case ic5dInterp:
    pCLUT->Interp5d(dstPixel, srcPixel);
    break;
  case ic6dInterp:
    pCLUT->Interp6d(dstPixel, srcPixel);
    break;
  case icNdInterp:
    CIccApplyMpeSpectralCLUT* pClutApply = (CIccApplyMpeSpectralCLUT*)pApply;
    pCLUT->InterpND(dstPixel, srcPixel, pClutApply->m_pApply);
    break;
  }
}


/**
 ******************************************************************************
 * Name: CIccMpeSpectralCLUT::Validate
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
icValidateStatus CIccMpeSpectralCLUT::Validate(std::string sigPath, std::string &sReport, const CIccTagMultiProcessElement* pMPE/*=NULL*/, const CIccProfile *pProfile/*=NULL*/) const
{
  std::string mpeSigPath = sigPath + icGetSigPath(GetType());
  icValidateStatus rv = CIccMultiProcessElement::Validate(sigPath, sReport, pMPE, pProfile);

  if (m_nStorageType>icMaxValueType) {
    CIccInfo Info;
    std::string sSigPathName = Info.GetSigPathName(mpeSigPath);

    sReport += icMsgValidateCriticalError;
    sReport += sSigPathName;
    sReport += " - Invalid storageType value!\n";
    return icMaxStatus(rv, icValidateCriticalError);
  }

  if (!m_pCLUT) {
    CIccInfo Info;
    std::string sSigPathName = Info.GetSigPathName(mpeSigPath);

    sReport += icMsgValidateCriticalError;
    sReport += sSigPathName;
    sReport += " - Has No CLUT!\n";
    rv = icMaxStatus(rv, icValidateCriticalError);
  }

  if (!m_pWhite) {
    CIccInfo Info;
    std::string sSigPathName = Info.GetSigPathName(mpeSigPath);

    sReport += icMsgValidateCriticalError;
    sReport += sSigPathName;
    sReport += " - Has Empty White data!\n";
    rv = icMaxStatus(rv, icValidateCriticalError);
  }

  if (m_Range.steps < 2) {
    CIccInfo Info;
    std::string sSigPathName = Info.GetSigPathName(mpeSigPath);

    sReport += icMsgValidateCriticalError;
    sReport += sSigPathName;
    sReport += " - Cannot have fewer than two spectral range steps!\n";
    rv = icMaxStatus(rv, icValidateCriticalError);
  }

  if (m_Range.start>= m_Range.end || m_Range.steps < 2) {
    CIccInfo Info;
    std::string sSigPathName = Info.GetSigPathName(mpeSigPath);

    sReport += icMsgValidateCriticalError;
    sReport += sSigPathName;
    sReport += " - Has an invalid spectral range!\n";
    rv = icMaxStatus(rv, icValidateCriticalError);
  }

  return rv;
}

/**
**************************************************************************
* Name: CIccApplyMpeSpectralCLUT::CIccApplyMpeSpectralCLUT
*
* Purpose:
*  Constructor
**************************************************************************
*/
CIccApplyMpeSpectralCLUT::CIccApplyMpeSpectralCLUT(CIccMultiProcessElement* pElem, CIccApplyCLUT* pApply) : CIccApplyMpe(pElem)
{
  m_pApply = pApply;
}


/**
**************************************************************************
* Name: CIccApplyMpeSpectralCLUT::~CIccApplyMpeSpectralCLUT
*
* Purpose:
*  Destructor
**************************************************************************
*/
CIccApplyMpeSpectralCLUT::~CIccApplyMpeSpectralCLUT()
{
  delete m_pApply;
}




/**
 ******************************************************************************
 * Name: CIccMpeEmissionCLUT::Begin
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
bool CIccMpeEmissionCLUT::Begin(icElemInterp nInterp, CIccTagMultiProcessElement *pMPE)
{
  if (!m_pCLUT || !m_pWhite || m_pCLUT->GetOutputChannels()!=m_Range.steps || m_nOutputChannels!=3)
    return false;

  // The element's declared input channel count and the dimensionality of the
  // CLUT backing it must agree. Read() now bounds the count before the narrowing
  // cast that builds the CLUT, but Read() is not the only constructor: the XML
  // parser sets m_nInputChannels straight from the InputChannels attribute
  // (capped at 0xFFFF by icXmlParseChannels) and then lets icCLutFromXml()
  // narrow the same value to icUInt8Number independently, so a declared 257
  // yields a one-dimensional CLUT under an element still claiming 257. Checking
  // it here covers every route in, because Begin() is what the apply path calls
  // whatever built the object.
  if (m_pCLUT->GetInputDim() != m_nInputChannels)
    return false;

  switch (m_nInputChannels) {
  case 1:
    m_interpType = ic1dInterp;
    break;
  case 2:
    m_interpType = ic2dInterp;
    break;
  case 3:
    if (nInterp==icElemInterpTetra)
      m_interpType = ic3dInterpTetra;
    else
      m_interpType = ic3dInterp;
    break;
  case 4:
    m_interpType = ic4dInterp;
    break;
  case 5:
    m_interpType = ic5dInterp;
    break;
  case 6:
    m_interpType = ic6dInterp;
    break;
  default:
    m_interpType = icNdInterp;
    break;
  }

  IIccProfileConnectionConditions *pAppliedPCC = pMPE->GetAppliedPCC();
  if (!pAppliedPCC)
    return false;

  const CIccTagSpectralViewingConditions *pSVC = pAppliedPCC->getPccViewingConditions();
  if (!pSVC)
    return false;

  CIccMatrixMath observer(3, m_Range.steps);

  if (!pAppliedPCC->getEmissiveObserver(m_Range, m_pWhite, observer.entry(0)))
    return false;

  delete m_pApplyCLUT;

  m_pApplyCLUT = new (std::nothrow) CIccCLUT((icUInt8Number)m_nInputChannels, (icUInt16Number)m_nOutputChannels, 4);

  if (!m_pApplyCLUT) {
    return false;
  }

  m_pApplyCLUT->SetClipFunc(NoClip);

  // Unlike the Read() path, nothing here checks the pointers Init() is
  // responsible for: pDst below is used as the destination of the VectorMult()
  // loop without a NULL test, so a refused Init() writes through NULL on the
  // first node rather than failing. The apply CLUT is built at the same
  // dimensionality and grid as m_pCLUT, so an Init() that refuses here means the
  // two have diverged; refusing Begin() is the only correct answer.
  if (!m_pApplyCLUT->Init(m_pCLUT->GridPointArray()))
    return false;

  icFloatNumber *pSrc = m_pCLUT->GetData(0);
  icFloatNumber *pDst = m_pApplyCLUT->GetData(0);

  if (!pSrc || !pDst)
    return false;

  icFloatNumber xyzW[3];
  icUInt32Number i;

  observer.VectorMult(xyzW, m_pWhite);

  //bool bUseAbsolute = (m_flags & icRelativeSpectralData)!=0;
  bool bLab = (m_flags & icLabSpectralData) != 0;

  for (i=0; i<m_pCLUT->NumPoints(); i++) {
    observer.VectorMult(pDst, pSrc);
    if (bLab) {
      icXYZtoLab(pDst, pDst, xyzW);
    }

    pSrc += m_Range.steps;
    pDst += m_nOutputChannels;
  }

  if (!m_pApplyCLUT->Begin())
    return false;

  return true;
}


/**
 ******************************************************************************
 * Name: CIccMpeReflectanceCLUT::Begin
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
bool CIccMpeReflectanceCLUT::Begin(icElemInterp nInterp, CIccTagMultiProcessElement *pMPE)
{
  if (!m_pCLUT || !m_pWhite ||
      m_Range.steps < 2 || m_Range.start >= m_Range.end ||
      m_pCLUT->GetOutputChannels()!=m_Range.steps || m_nOutputChannels!=3)
    return false;

  // The element's declared input channel count and the dimensionality of the
  // CLUT backing it must agree. Read() now bounds the count before the narrowing
  // cast that builds the CLUT, but Read() is not the only constructor: the XML
  // parser sets m_nInputChannels straight from the InputChannels attribute
  // (capped at 0xFFFF by icXmlParseChannels) and then lets icCLutFromXml()
  // narrow the same value to icUInt8Number independently, so a declared 257
  // yields a one-dimensional CLUT under an element still claiming 257. Checking
  // it here covers every route in, because Begin() is what the apply path calls
  // whatever built the object.
  if (m_pCLUT->GetInputDim() != m_nInputChannels)
    return false;

  switch (m_nInputChannels) {
  case 1:
    m_interpType = ic1dInterp;
    break;
  case 2:
    m_interpType = ic2dInterp;
    break;
  case 3:
    if (nInterp==icElemInterpTetra)
      m_interpType = ic3dInterpTetra;
    else
      m_interpType = ic3dInterp;
    break;
  case 4:
    m_interpType = ic4dInterp;
    break;
  case 5:
    m_interpType = ic5dInterp;
    break;
  case 6:
    m_interpType = ic6dInterp;
    break;
  default:
    m_interpType = icNdInterp;
    break;
  }

  IIccProfileConnectionConditions *pAppliedPCC = pMPE->GetAppliedPCC();
  if (!pAppliedPCC)
    return false;

  const CIccTagSpectralViewingConditions *pSVC = pAppliedPCC->getPccViewingConditions();
  if (!pSVC)
    return false;

  icSpectralRange illumRange;
  const icFloatNumber *illum = pSVC->getIlluminant(illumRange);

  if (!illum || illumRange.steps < 2 || illumRange.start >= illumRange.end)
    return false;

  CIccMatrixMath observer(3, illumRange.steps);

  if (!pAppliedPCC->getEmissiveObserver(illumRange, illum, observer.entry(0)))
    return false;

  //
  icFloatNumber xyzi[3];

  //apply illuminant to observer and calculate XYZ of illuminant
  icFloatNumber *pObs = observer.entry(0);
  int i, j;
  for (i=0; i<3; i++) {
    xyzi[i] = 0.0;
    for (j=0; j<illumRange.steps; j++) {
      *pObs *= illum[j];
      xyzi[i] += *pObs;
      pObs++;
    }
  }

  //concatenate reflectance range mapping to observer+illuminant
  bool mapFailed = false;
  std::unique_ptr<CIccMatrixMath> rangeRef(CIccMatrixMath::rangeMap(m_Range, illumRange, &mapFailed));
  std::unique_ptr<CIccMatrixMath> mappedApplyMtx;
  const CIccMatrixMath *pApplyMtx = &observer;

  // Falling through to the unmapped observer treats a 3 x illumRange.steps
  // matrix as though it were m_Range.steps wide, and the VectorMult() calls
  // below feed it m_Range.steps-long reflectance vectors. That equivalence held
  // while a NULL return meant only "the ranges are identical"; a failed mapping
  // now returns NULL too, so it has to be rejected rather than absorbed.
  if (mapFailed)
    return false;

  if (rangeRef) {
    // Mult() allocates a new product and leaves both operands untouched, so
    // scoped owners release both matrices on every return. Mult() also returns
    // NULL when the operand shapes disagree, which the old code passed straight
    // to VectorMult() below.
    mappedApplyMtx.reset(rangeRef->Mult(&observer));
    rangeRef.reset();

    if (!mappedApplyMtx)
      return false;

    pApplyMtx = mappedApplyMtx.get();
  }

  delete m_pApplyCLUT;

  m_pApplyCLUT = new (std::nothrow) CIccCLUT((icUInt8Number)m_nInputChannels, (icUInt16Number)m_nOutputChannels, 4);

  if (!m_pApplyCLUT)
    return false;

  m_pApplyCLUT->SetClipFunc(NoClip);

  // As in CIccMpeEmissionCLUT::Begin above: pDst is written through without a
  // NULL test, so Init()'s refusal has to stop us here.
  if (!m_pApplyCLUT->Init(m_pCLUT->GridPointArray()))
    return false;

  icFloatNumber *pSrc = m_pCLUT->GetData(0);
  icFloatNumber *pDst = m_pApplyCLUT->GetData(0);

  if (!pSrc || !pDst)
    return false;

  icFloatNumber xyzW[3];

  pApplyMtx->VectorMult(xyzW, m_pWhite);

  // ICC.2:2023 11.2.12: the media white -> illuminant white normalization of
  // Formulae (43) to (46) applies "for relative colorimetric processing (when
  // the Absolute flag is zero)". Bit 0 of the flags is icAbsoluteSpectralData;
  // this used to mask with icRelativeSpectralData, which is 0, so the test was
  // always false and every element took the relative path whatever its Flags
  // said (#2520). With the flag set, the product below is left as it is: the
  // observer was normalized against the illuminant by getEmissiveObserver(),
  // so a perfect reflector comes out at Y = 1. Formula (41) prints its k as
  // 1 / sum(cy,i * wi); that difference is not addressed here.
  bool bUseAbsolute = (m_flags & icAbsoluteSpectralData)!=0;
  bool bLab = (m_flags & icLabSpectralData) != 0;

  // Only read under the same !bUseAbsolute test that fills it. While that test
  // was constant, the compiler could see the array was always set; now that it
  // is not, GCC 15's -Wmaybe-uninitialized cannot connect the two tests (an
  // -Werror failure under LTO), so start from 1.0, which is "no adaptation".
  icFloatNumber xyzscale[3] = {1.0f, 1.0f, 1.0f};
  if (!bUseAbsolute) {
    xyzscale[0] = xyzW[0] != 0.0f ? xyzi[0] / xyzW[0] : 0.0f;
    xyzscale[1] = xyzW[1] != 0.0f ? xyzi[1] / xyzW[1] : 0.0f;
    xyzscale[2] = xyzW[2] != 0.0f ? xyzi[2] / xyzW[2] : 0.0f;
  }

  for (i=0; i<(int)m_pCLUT->NumPoints(); i++) {
    pApplyMtx->VectorMult(pDst, pSrc);

    if (!bUseAbsolute) {
      pDst[0] *= xyzscale[0];
      pDst[1] *= xyzscale[1];
      pDst[2] *= xyzscale[2];
    }

    if (bLab) {
      icXYZtoLab(pDst, pDst, xyzi);
    }

    pSrc += m_Range.steps;
    pDst += m_nOutputChannels;
  }

  if (!m_pApplyCLUT->Begin())
    return false;

  return true;
}


/**
 ******************************************************************************
 * Name: CIccMpeSpectralObserver::CIccMpeSpectralObserver
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccMpeSpectralObserver::CIccMpeSpectralObserver()
{
  m_nReserved = 0;
  m_nInputChannels = m_nOutputChannels = 0;
  m_pWhite = NULL;

  m_Range.start=0;
  m_Range.end=0;
  m_Range.steps=0;

  // Neither this constructor nor the two copy paths below used to touch
  // m_flags, so an observer that was never Read() from a file, and every copy
  // of one, carried whatever the allocator left there. Apply() already read
  // the Lab bit from it, and since #2520 bit 0 selects absolute processing
  // too. The spectral CLUT constructors set and copy it the same way.
  m_flags = 0;

  m_pApplyMtx = NULL;
}


/**
 ******************************************************************************
 * Name: CIccMpeSpectralObserver::CIccMpeSpectralObserver
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccMpeSpectralObserver::CIccMpeSpectralObserver(const CIccMpeSpectralObserver &matrix)
{
  m_nReserved = matrix.m_nReserved;

  m_nInputChannels = matrix.m_nInputChannels;
  m_nOutputChannels = matrix.m_nOutputChannels;

  m_Range = matrix.m_Range;

  // See the default constructor (#2520). This is the path a profile copy
  // takes: CIccProfile's copy constructor copies each tag, and the MPE tag
  // copies each element with NewCopy(), as CIccCmm::AddXform(CIccProfile&)
  // does.
  m_flags = matrix.m_flags;

  if (matrix.m_pWhite) {
    int num = m_Range.steps*sizeof(icFloatNumber);
    m_pWhite = (icFloatNumber*)malloc(num);
    if (m_pWhite)
      memcpy(m_pWhite, matrix.m_pWhite, num);
  }
  else
    m_pWhite = NULL;

  m_pApplyMtx = NULL;
}

/**
 ******************************************************************************
 * Name: &CIccMpeSpectralObserver::operator=
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
void CIccMpeSpectralObserver::copyData(const CIccMpeSpectralObserver &matrix)
{
  // Same self-assignment contract as the two copyData() above: m_pWhite is
  // freed and re-copied out of this same object, which loses the white point.
  if (this == &matrix)
    return;

  m_nReserved = matrix.m_nReserved;

  m_nInputChannels = matrix.m_nInputChannels;
  m_nOutputChannels = matrix.m_nOutputChannels;

  m_Range = matrix.m_Range;

  // As in the copy constructor (#2520); operator= comes through here.
  m_flags = matrix.m_flags;

  free(m_pWhite);

  if (matrix.m_pWhite) {
    int num = m_Range.steps*sizeof(icFloatNumber);
    m_pWhite = (icFloatNumber*)malloc(num);
    if (m_pWhite)
      memcpy(m_pWhite, matrix.m_pWhite, num);
  }
  else
    m_pWhite = NULL;

  // Same ownership as CIccMpeSpectralMatrix::copyData above: release the apply
  // matrix rather than just dropping the pointer to it.
  delete m_pApplyMtx;
  m_pApplyMtx = NULL;
}

/**
 ******************************************************************************
 * Name: CIccMpeSpectralObserver::~CIccMpeSpectralObserver
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccMpeSpectralObserver::~CIccMpeSpectralObserver()
{
  free(m_pWhite);
  delete m_pApplyMtx;
}


/**
 ******************************************************************************
 * Name: CIccMpeSpectralObserver::SetSize
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
bool CIccMpeSpectralObserver::SetSize(icUInt16Number nInputChannels, icUInt16Number nOutputChannels, const icSpectralRange &range)
{
  free(m_pWhite);
  m_pWhite = NULL;

  delete m_pApplyMtx;
  m_pApplyMtx = NULL;

  m_nInputChannels = nInputChannels;
  m_nOutputChannels = nOutputChannels;
  m_Range = range;

  m_pWhite = (icFloatNumber*)calloc(range.steps, sizeof(icFloatNumber));

  if (!m_pWhite)
    return false;

  return true;
}

/**
 ******************************************************************************
 * Name: CIccMpeSpectralObserver::Describe
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
void CIccMpeSpectralObserver::Describe(std::string &sDescription, int /* nVerboseness */)
{
  const size_t bufSize = 81;
  icChar buf[bufSize];
  int j;
  size_t rangeSteps = static_cast<size_t>(m_Range.steps);
  size_t describeSteps = rangeSteps > kMaxDescribeSamples ? kMaxDescribeSamples : rangeSteps;

  snprintf(buf, bufSize, "BEGIN_%s %d %d \n", GetDescribeName(), m_nInputChannels, m_nOutputChannels);
  sDescription += buf;

  snprintf(buf, bufSize, "RANGE %f %f %d\n", icF16toF(m_Range.start), icF16toF(m_Range.end), m_Range.steps);
  sDescription += buf;

  sDescription += "White\n";
  if (m_pWhite) {
    for (j=0; j<(int)describeSteps; j++) {
      if (j)
        sDescription += " ";
      snprintf(buf, bufSize, "%12.8lf", m_pWhite[j]);
      sDescription += buf;
    }
    if (describeSteps < rangeSteps)
      sDescription += " ...";
  }
  sDescription += "\n";

  snprintf(buf, bufSize, "END_%s\n", GetDescribeName());
  sDescription += buf;
}

/**
 ******************************************************************************
 * Name: CIccMpeSpectralObserver::Read
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
bool CIccMpeSpectralObserver::Read(icUInt32Number size, CIccIO *pIO)
{
  icElemTypeSignature sig;
  
  icUInt32Number headerSize = sizeof(icElemTypeSignature) + 
    sizeof(icUInt32Number) + 
    sizeof(icUInt16Number) + 
    sizeof(icUInt16Number) +
    sizeof(icUInt16Number) +
    sizeof(icUInt16Number) +
    sizeof(icUInt16Number) +
    sizeof(icUInt16Number);

  if (headerSize > size)
    return false;

  if (!pIO) {
    return false;
  }

  icUInt16Number nInputChannels, nOutputChannels;
  icSpectralRange range;

  if (!pIO->Read32(&sig))
    return false;

  if (!pIO->Read32(&m_nReserved))
    return false;

  if (!pIO->Read16(&nInputChannels))
    return false;

  if (!pIO->Read16(&nOutputChannels))
    return false;

  if (nInputChannels < 1 || nOutputChannels != 3)
    return false;

  if (!pIO->Read16(&range.start))
    return false;

  if (!pIO->Read16(&range.end))
    return false;

  if (!pIO->Read16(&range.steps))
    return false;

  if (range.steps < 2)
    return false;

  if (!pIO->Read16(&m_flags))
    return false;

  if (!SetSize(nInputChannels, nOutputChannels, range))
    return false;

  if (!m_pWhite )
    return false;

  if (size<headerSize + (int)range.steps*sizeof(icFloatNumber))
    return false;

  //Read White data
  if (pIO->ReadFloat32Float(m_pWhite, range.steps)!=range.steps)
    return false;

  return true;
}

/**
 ******************************************************************************
 * Name: CIccMpeSpectralObserver::Write
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
bool CIccMpeSpectralObserver::Write(CIccIO *pIO)
{
  icElemTypeSignature sig = GetType();

  if (!pIO)
    return false;

  if (!pIO->Write32(&sig))
    return false;

  if (!pIO->Write32(&m_nReserved))
    return false;

  if (!pIO->Write16(&m_nInputChannels))
    return false;

  if (!pIO->Write16(&m_nOutputChannels))
    return false;

  if (!pIO->Write16(&m_Range.start))
    return false;

  if (!pIO->Write16(&m_Range.end))
    return false;

  if (!pIO->Write16(&m_Range.steps))
    return false;

  if (!pIO->Write16(&m_flags))
    return false;

  if (m_pWhite) {
    if (pIO->WriteFloat32Float(m_pWhite, m_Range.steps)!=m_Range.steps)
      return false;
  }
  else if (m_Range.steps) {
    return false;
  }

  return true;
}

void CIccMpeSpectralObserver::Apply(CIccApplyMpe * /* pApply */, icFloatNumber *dstPixel, const icFloatNumber *srcPixel) const
{
  if (m_pApplyMtx) {
    icFloatNumber xyz[3];
    m_pApplyMtx->VectorMult(xyz, srcPixel);

    // Same flag test as CIccMpeReflectanceCLUT::Begin() (#2520). Both observer
    // elements share this Apply(): for the reflectance observer m_xyzscale holds
    // the media white adaptation of Formulae (51) to (54); for the emission
    // observer it is 1.0, because getEmissiveObserver() has already applied the
    // relative k of Formula (26). Begin() leaves m_xyzscale unset when the flag
    // is set, so it must not be read on that path.
    bool bUseAbsolute = (m_flags & icAbsoluteSpectralData)!=0;
    bool bLab = (m_flags & icLabSpectralData) != 0;

    if (!bUseAbsolute) {
      xyz[0] *= m_xyzscale[0];
      xyz[1] *= m_xyzscale[1];
      xyz[2] *= m_xyzscale[2];
    }

    if (bLab) {
      icXYZtoLab(dstPixel, xyz, m_xyzw);
    }
    else {
      memcpy(dstPixel, xyz, 3*sizeof(icFloatNumber));
    }
  }
}

/**
 ******************************************************************************
 * Name: CIccMpeSpectralObserver::Validate
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
icValidateStatus CIccMpeSpectralObserver::Validate(std::string sigPath, std::string &sReport, const CIccTagMultiProcessElement* pMPE/*=NULL*/, const CIccProfile *pProfile/*=NULL*/) const
{
  std::string mpeSigPath = sigPath + icGetSigPath(GetType());
  icValidateStatus rv = CIccMultiProcessElement::Validate(sigPath, sReport, pMPE, pProfile);
  
  if (m_Range.steps < 2) {
    CIccInfo Info;
    std::string sSigPathName = Info.GetSigPathName(mpeSigPath);

    sReport += icMsgValidateCriticalError;
    sReport += sSigPathName;
    sReport += " - Cannot have fewer than two spectral range steps!\n";
    rv = icMaxStatus(rv, icValidateCriticalError);
  }

  if (m_nInputChannels < 1) {
    CIccInfo Info;
    std::string sSigPathName = Info.GetSigPathName(mpeSigPath);

    sReport += icMsgValidateCriticalError;
    sReport += sSigPathName;
    sReport += " - Cannot have zero Input Channels!\n";
    rv = icMaxStatus(rv, icValidateCriticalError);
  }

  if (m_nOutputChannels != 3) {
    CIccInfo Info;
    std::string sSigPathName = Info.GetSigPathName(mpeSigPath);

    sReport += icMsgValidateCriticalError;
    sReport += sSigPathName;
    sReport += " - Output Channels must be 3!\n";
    rv = icMaxStatus(rv, icValidateCriticalError);
  }

  if (!m_pWhite) {
    CIccInfo Info;
    std::string sSigPathName = Info.GetSigPathName(mpeSigPath);

    sReport += icMsgValidateCriticalError;
    sReport += sSigPathName;
    sReport += " - Has Empty White data!\n";
    rv = icMaxStatus(rv, icValidateCriticalError);
  }


  if (m_Range.start>= m_Range.end || m_Range.steps < 2) {
    CIccInfo Info;
    std::string sSigPathName = Info.GetSigPathName(mpeSigPath);

    sReport += icMsgValidateCriticalError;
    sReport += sSigPathName;
    sReport += " - Has an invalid spectral range!\n";
    rv = icMaxStatus(rv, icValidateCriticalError);
  }

  return rv;
}


/**
 ******************************************************************************
 * Name: CIccMpeEmissionObserver::Begin
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
bool CIccMpeEmissionObserver::Begin(icElemInterp /* nInterp */, CIccTagMultiProcessElement *pMPE)
{
  if (!m_pWhite || m_nInputChannels!=m_Range.steps || m_nOutputChannels!=3)
    return false;

  IIccProfileConnectionConditions *pAppliedPCC = pMPE->GetAppliedPCC();
  if (!pAppliedPCC)
    return false;

  const CIccTagSpectralViewingConditions *pSVC = pAppliedPCC->getPccViewingConditions();
  if (!pSVC)
    return false;

  m_pApplyMtx = new (std::nothrow) CIccMatrixMath(3, m_Range.steps);

  if (!m_pApplyMtx)
    return false;

  if (!pAppliedPCC->getEmissiveObserver(m_Range, m_pWhite, m_pApplyMtx->entry(0)))
    return false;

  m_pApplyMtx->VectorMult(m_xyzw, m_pWhite);

  // getEmissiveObserver() has already scaled the observer by the relative k of
  // ICC.2:2023 Formula (26), so the white emission comes out at Y = 1 and
  // Apply() has no further normalization to do: it multiplies by 1.0. This used
  // to assign m_xyzscale[0] three times, and no constructor initializes the
  // array, so Apply() multiplied Y and Z by whatever the allocator had left
  // there (#2520). The Absolute flag (k = 1) is still not honoured here,
  // because getEmissiveObserver() always applies the relative k.
  m_xyzscale[0] = 1.0;
  m_xyzscale[1] = 1.0;
  m_xyzscale[2] = 1.0;

  return true;
}


/**
 ******************************************************************************
 * Name: CIccMpeReflectanceObserver::Begin
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
bool CIccMpeReflectanceObserver::Begin(icElemInterp /* nInterp */, CIccTagMultiProcessElement *pMPE)
{
  if (!m_pWhite ||
      m_Range.steps < 2 || m_Range.start >= m_Range.end ||
      m_nInputChannels!=m_Range.steps || m_nOutputChannels!=3)
    return false;

  IIccProfileConnectionConditions *pAppliedPCC = pMPE->GetAppliedPCC();
  if (!pAppliedPCC)
    return false;

  const CIccTagSpectralViewingConditions *pSVC = pAppliedPCC->getPccViewingConditions();
  if (!pSVC)
    return false;

  icSpectralRange illumRange;
  const icFloatNumber *illum = pSVC->getIlluminant(illumRange);

  if (!illum || illumRange.steps < 2 || illumRange.start >= illumRange.end)
    return false;

  CIccMatrixMath observer(3, illumRange.steps);

  if (!pAppliedPCC->getEmissiveObserver(illumRange, illum, observer.entry(0)))
    return false;

  //
  //apply illuminant to observer and calculate XYZ of illuminant
  icFloatNumber *pObs = observer.entry(0);
  int i, j;
  for (i=0; i<3; i++) {
    m_xyzw[i] = 0.0;
    for (j=0; j<illumRange.steps; j++) {
      *pObs *= illum[j];
      m_xyzw[i] += *pObs;
      pObs++;
    }
  }

  //concatenate reflectance range mapping to observer+illuminant
  // Same three problems as the CLUT variant above: a failed mapping must not be
  // mistaken for "ranges already match", rangeRef is leaked once Mult() has
  // copied what it needs, and Mult() can hand back NULL.
  bool mapFailed = false;
  CIccMatrixMath *rangeRef = CIccMatrixMath::rangeMap(m_Range, illumRange, &mapFailed);

  if (mapFailed)
    return false;

  // Released before being overwritten, matching what CIccMpeReflectanceCLUT::Begin()
  // does with m_pApplyCLUT: Begin() may be called more than once on the same element,
  // and the previous matrix was simply dropped. NULL on the first pass (every
  // constructor initialises it so), which delete handles.
  delete m_pApplyMtx;

  if (!rangeRef)
    m_pApplyMtx = new (std::nothrow) CIccMatrixMath(observer);
  else {
    m_pApplyMtx = rangeRef->Mult(&observer);
    delete rangeRef;
  }

  if (!m_pApplyMtx)
    return false;

  icFloatNumber xyzm[3];

  m_pApplyMtx->VectorMult(xyzm, m_pWhite);

  // ICC.2:2023 11.2.13, as in CIccMpeReflectanceCLUT::Begin() (#2520): the
  // media white adaptation of Formulae (51) to (54) applies only when the
  // Absolute flag is zero. When it is set, m_xyzscale is left unset and
  // Apply() does not read it.
  bool bUseAbsolute = (m_flags & icAbsoluteSpectralData)!=0;
  //bool bLab = (m_flags & icLabSpectralData) != 0;

  if (!bUseAbsolute) {
    m_xyzscale[0] = xyzm[0] != 0.0f ? m_xyzw[0] / xyzm[0] : 0.0f;
    m_xyzscale[1] = xyzm[1] != 0.0f ? m_xyzw[1] / xyzm[1] : 0.0f;
    m_xyzscale[2] = xyzm[2] != 0.0f ? m_xyzw[2] / xyzm[2] : 0.0f;
  }

  return true;
}

#ifdef USEICCDEVNAMESPACE
} //namespace iccDEV
#endif
