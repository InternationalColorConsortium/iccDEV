/** @file
    File:       IccMpeBasic.cpp

    Contains:   Implementation of Basic Multi Processing Elements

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
// -Initial implementation by Max Derhak 1-30-2006
//
//////////////////////////////////////////////////////////////////////

#ifdef WIN32
#pragma warning( disable: 4786) //disable warning in <list.h>
#endif

#include <algorithm>
#include <cstdio>
#include <cmath>
#include <cfloat>
#include <cstring>
#include <cstdlib>
#include <functional>
#include <new>
#include <vector>
#include <memory>
#include <limits>
#include "IccMpeBasic.h"
#include "IccIO.h"
#include <map>
#include <set>
#include "IccUtil.h"
#include "IccProfile.h"
#include "IccCAM.h"
#include "IccMpeCalc.h"

#ifdef USEICCDEVNAMESPACE
namespace iccDEV {
#endif

/**
 ******************************************************************************
 * Name: CIccFormulaCurveSegment::CIccFormulaCurveSegment
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccFormulaCurveSegment::CIccFormulaCurveSegment(icFloatNumber start, icFloatNumber end)
{
  m_nReserved = 0;
  m_nReserved2 = 0;
  m_startPoint = start;
  m_endPoint = end;

  m_nFunctionType = 0;
  m_nShortcutType = 0;
  m_nParameters = 0;
  m_params = NULL;
}

/**
 ******************************************************************************
 * Name: CIccFormulaCurveSegment::CIccFormulaCurveSegment
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccFormulaCurveSegment::CIccFormulaCurveSegment(const CIccFormulaCurveSegment &seg)
{
  m_nReserved = seg.m_nReserved;
  m_nReserved2 = seg.m_nReserved2;
  m_startPoint = seg.m_startPoint;
  m_endPoint = seg.m_endPoint;

  m_nFunctionType = seg.m_nFunctionType;
  m_nShortcutType = seg.m_nShortcutType;
  m_nParameters = seg.m_nParameters;

  if (seg.m_params) {
    m_params = (icFloatNumber*)malloc(m_nParameters*sizeof(icFloatNumber));
    if (m_params)
      memcpy(m_params, seg.m_params, m_nParameters*sizeof(icFloatNumber));
  }
  else
    m_params = NULL;
}

/**
 ******************************************************************************
 * Name: &CIccFormulaCurveSegment::operator=
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccFormulaCurveSegment &CIccFormulaCurveSegment::operator=(const CIccFormulaCurveSegment &seg)
{
  free(m_params);

  m_nReserved = seg.m_nReserved;
  m_nReserved2 = seg.m_nReserved2;
  m_startPoint = seg.m_startPoint;
  m_endPoint = seg.m_endPoint;

  m_nFunctionType = seg.m_nFunctionType;
  m_nShortcutType = seg.m_nShortcutType;
  m_nParameters = seg.m_nParameters;
  if (seg.m_params) {
    m_params = (icFloatNumber*)malloc(m_nParameters*sizeof(icFloatNumber));
    if (m_params)
      memcpy(m_params, seg.m_params, m_nParameters*sizeof(icFloatNumber));
  }
  else
    m_params = NULL;

  return (*this);
}

/**
 ******************************************************************************
 * Name: CIccFormulaCurveSegment::~CIccFormulaCurveSegment
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccFormulaCurveSegment::~CIccFormulaCurveSegment()
{
  free(m_params);
}

/**
 ******************************************************************************
 * Name: CIccFormulaCurveSegment::Describe
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
void CIccFormulaCurveSegment::Describe(std::string &sDescription, int /* nVerboseness */)
{
  const size_t bufSize = 256;
  icChar buf[bufSize];

  sDescription += "Segment [";
  if (m_startPoint==icMinFloat32Number)
    sDescription += "-Infinity, ";
  else {
  snprintf(buf, bufSize, "%.8f, ", m_startPoint);
  sDescription += buf;
  }
  if (m_endPoint==icMaxFloat32Number)
    sDescription += "+Infinity";
  else {
  snprintf(buf, bufSize, "%.8f", m_endPoint);
  sDescription += buf;
  }
  snprintf(buf, bufSize, "]\nFunctionType: %04Xh\n", m_nFunctionType);
  sDescription += buf;

  switch(m_nFunctionType) {
  case 0x0000:
    if (icIsNear(m_params[1], 0.0) && icIsNear(m_params[2], 0.0))
      snprintf(buf, bufSize, "Y = %.8f\n\n", m_params[3]);
    else if (icIsNear(m_params[0], 1.0) && icIsNear(m_params[1], 1.0) &&
             icIsNear(m_params[2], 0.0) && icIsNear(m_params[3], 0.0))
      snprintf(buf, bufSize, "Y = X\n\n");
    else if (icIsNear(m_params[0], 1.0) && icIsNear(m_params[2], 0.0))
      snprintf(buf, bufSize, "Y = %.8f * X + %.8f\n\n",
              m_params[1], m_params[3]);
    else
      snprintf(buf, bufSize, "Y = (%.8f * X + %.8f)^%.4f + %.8f\n\n",
              m_params[1], m_params[2], m_params[0], m_params[3]);
    sDescription += buf;
    return;

  case 0x0001:
    snprintf(buf, bufSize, "Y = %.8f * log (%.8f * (X ^ %.8f)  + %.8f) + %.8f\n\n",
            m_params[1], m_params[2], m_params[0], m_params[3], m_params[4]);
    sDescription += buf;
    return;

  case 0x0002:
    snprintf(buf, bufSize, "Y = %.8f * (%.8f ^ (%.8f * X + %.8f)) + %.8f\n\n",
            m_params[0], m_params[1], m_params[2], m_params[3], m_params[4]);
    sDescription += buf;
    return;

  case 0x0003:
    if (icIsNear(m_params[1],0.0) && icIsNear(m_params[2], 0.0))
      snprintf(buf, bufSize, "Y = %.8f\n\n", m_params[3]);
    else if (icIsNear(m_params[0], 1.0) && icIsNear(m_params[1], 1.0) &&
             icIsNear(m_params[2], 1.0) && icIsNear(m_params[3], 0.0) &&
             icIsNear(m_params[4], 0.0))
      snprintf(buf, bufSize, "Y = X\n\n");
    else if (icIsNear(m_params[0], 1.0) && icIsNear(m_params[1], 1.0) &&
             icIsNear(m_params[3], 0.0))
      snprintf(buf, bufSize, "Y = %.8f * X + %.8f\n\n",
              m_params[2], m_params[3]);
    else if (icIsNear(m_params[0], 1.0) && icIsNear(m_params[2], 1.0) &&
             icIsNear(m_params[3], 0.0))
      snprintf(buf, bufSize, "Y = %.8f * X + %.8f\n\n",
      m_params[1], m_params[3]);
    else
      snprintf(buf, bufSize, "Y = %8f * (%.8f * X + %.8f)^%.4f + %.8f\n\n",
              m_params[1], m_params[2], m_params[3], m_params[0], m_params[4]);
    sDescription += buf;
    return;

  case 0x0004:
    if (!icIsNear(m_params[0], 1.0))
      snprintf(buf, bufSize, "Y = %.8f * ln(%.8f * X^%8.f - %.8f) + %.8f\n\n",
        m_params[1], m_params[4], m_params[0], m_params[2], m_params[3]);
    else
      snprintf(buf, bufSize, "Y = %.8f * ln(%.8f * X - %.8f) + %.8f\n\n",
        m_params[1], m_params[4], m_params[2], m_params[3]);

    sDescription += buf;
    return;

  case 0x0005:
    if (!icIsNear(m_params[0], 1.0))
      snprintf(buf, bufSize, "Y = %.8f * exp((%.8f * X^%.8f - %.8f) / %.8f) + %.8f\n\n",
        m_params[5], m_params[4], m_params[0], m_params[3], m_params[1], m_params[2]);
    else
      snprintf(buf, bufSize, "Y = %.8f * exp((%.8f * X - %.8f) / %.8f) + %.8f\n\n",
        m_params[5], m_params[4], m_params[3], m_params[1], m_params[2]);

    sDescription += buf;
    return;

  case 0x0006:
    if (!icIsNear(m_params[1], 1.0))
      snprintf(buf, bufSize, "Y = %.8f * (max[(%.8f * X^%.8f - %.8f), 0] / (%.8f - %.8f * X^%.8f))^%.8f\n\n",
        m_params[5], m_params[6], m_params[1], m_params[2], m_params[3], m_params[4], m_params[1], m_params[0]);
    else
      snprintf(buf, bufSize, "Y = %.8f * (max[(%.8f * X - %.8f), 0] / (%.8f - %.8f * X))^%.8f\n\n",
        m_params[5], m_params[6], m_params[2], m_params[3], m_params[4], m_params[0]);
    sDescription += buf;
    return;

  case 0x0007:
    if (!icIsNear(m_params[1], 1.0))
      snprintf(buf, bufSize, "Y = %.8f * ((%.8f + %.8f * X^%.8f) / (1 + %.8f * X^%.8f))^%.8f\n\n",
        m_params[5], m_params[2], m_params[3], m_params[1], m_params[4], m_params[1], m_params[0]);
    else
      snprintf(buf, bufSize, "Y = %.8f * ((%.8f + %.8f * X) / (1 + %.8f * X))^%.8f\n\n",
        m_params[5], m_params[2], m_params[3], m_params[4], m_params[0]);
    sDescription += buf;
    return;

  default:
    int i;
    snprintf(buf, bufSize, "Unknown Function with %d parameters:\n\n", m_nParameters);
    sDescription += buf;

    for (i=0; i<m_nParameters; i++) {
      snprintf(buf, bufSize, "Param[%d] = %.8lf\n\n", i, m_params[i]);
      sDescription += buf;
    }
  }
}


/**
 ******************************************************************************
 * Name: CIccFormulaCurveSegment::SetFunction
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
void CIccFormulaCurveSegment::SetFunction(icUInt16Number functionType, icUInt8Number num_parameters, icFloatNumber *parameters)
{
  free(m_params);

  if (num_parameters) {
    m_params = (icFloatNumber*)malloc(num_parameters * sizeof(icFloatNumber));
    if (m_params)
      memcpy(m_params, parameters, num_parameters * sizeof(icFloatNumber));
  }
  else
    m_params = NULL;

  m_nFunctionType = functionType;
  m_nParameters = num_parameters;
}

/**
 ******************************************************************************
 * Name: CIccFormulaCurveSegment::Read
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
bool CIccFormulaCurveSegment::Read(size_t size, CIccIO *pIO)
{
  icCurveSegSignature sig;

  size_t headerSize = sizeof(icTagTypeSignature) + 
    sizeof(icUInt32Number) + 
    sizeof(icUInt16Number) + 
    sizeof(icUInt16Number);

  if (headerSize > size)
    return false;

  if (!pIO) {
    return false;
  }

  if (!pIO->Read32(&sig))
    return false;

  if (!pIO->Read32(&m_nReserved))
    return false;

  if (!pIO->Read16(&m_nFunctionType))
    return false;

  if (!pIO->Read16(&m_nReserved2))
    return false;

  free(m_params);
  m_params = NULL;

  switch(m_nFunctionType) {
    case 0x0000:
      m_nParameters = 4;
      break;

    case 0x0001:
    case 0x0002:
    case 0x0003:
    case 0x0004:
      m_nParameters = 5;
      break;

    case 0x0005:
    case 0x0007:
      m_nParameters = 6;
      break;

    case 0x0006:
      m_nParameters = 7;
      break;

    default:
      return false;
  }

  if (m_nParameters) {

    m_params = (icFloatNumber*)malloc(m_nParameters * sizeof(icFloatNumber));
    if (!m_params)
      return false;

    if (pIO->ReadFloat32Float(m_params, m_nParameters)!= m_nParameters) {
      return false;
    }
  }
  else
    m_params = NULL;

  return true;
}

/**
 ******************************************************************************
 * Name: CIccFormulaCurveSegment::Write
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
bool CIccFormulaCurveSegment::Write(CIccIO *pIO)
{
  icCurveSegSignature sig = GetType();

  if (!pIO)
    return false;

  if (!pIO->Write32(&sig))
    return false;

  if (!pIO->Write32(&m_nReserved))
    return false;

  if (!pIO->Write16(&m_nFunctionType))
    return false;

  if (!pIO->Write16(&m_nReserved2))
    return false;

  switch(m_nFunctionType) {
    case 0x0000:
      if (m_nParameters!=4)
        return false;
      break;

    case 0x0001:
    case 0x0002:
    case 0x0003:
    case 0x0004:
      if (m_nParameters!=5)
        return false;
      break;

    case 0x0005:
    case 0x0007:
      if (m_nParameters != 6)
        return false;
      break;

    case 0x0006:
      if (m_nParameters != 7)
        return false;
      break;
  }

  if (m_nParameters) {
    if (pIO->WriteFloat32Float(m_params, m_nParameters)!=m_nParameters)
      return false;
  }

  return true;
}

/**
 ******************************************************************************
 * Name: icFormulaParamsNonFinite
 *
 * Purpose: Report whether any formula segment parameter is NaN or infinite.
 *
 * Args:
 *  params = the parameters, may be NULL when nParams is 0
 *  nParams = the number of parameters
 *
 * Return: true if a parameter is not finite
 ******************************************************************************/
static bool icFormulaParamsNonFinite(const icFloatNumber *params, icUInt8Number nParams)
{
  for (icUInt8Number i = 0; i < nParams; i++) {
    if (!std::isfinite(params[i]))
      return true;
  }
  return false;
}

/**
 ******************************************************************************
 * Name: CIccFormulaCurveSegment::Begin
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
bool CIccFormulaCurveSegment::Begin(CIccCurveSegment * /* pPrevSeg = NULL */ )
{
  switch (m_nFunctionType) {
  case 0x0000:
    if (!m_params || m_nParameters<4)
      return false;

    if (icIsNear(m_params[0], 1.0)) { //don't apply gamma
      if (icIsNear(m_params[2], 0.0) && icIsNear(m_params[3], 0.0))
        m_nShortcutType = 1;
      else if (icIsNear(m_params[2], 0.0))
        m_nShortcutType = 2;
      else if (icIsNear(m_params[3], 0.0))
        m_nShortcutType = 3;
      else
        m_nShortcutType = 4;
    }
    else {
      m_nShortcutType = 0;
    }
    break;  // and return true below

  case 0x0001:
    if (!m_params || m_nParameters<5)
      return false;
    break;  // and return true below

  case 0x0002:
  case 0x0003:
    // Types 2 and 3 both take five parameters (ICC.2-2023 Table 111: a, b, c,
    // d, e and gamma, a, b, c, d), and neither has a shortcut, so 2 falls into
    // 3 and 3 stops here. Falling on into 4 would be wrong: case 4 derives
    // m_nShortcutType from m_params[0] for a different formula, and Apply()
    // never reads it for type 3. (#2731 resolves the "TODO - was this supposed
    // to fall through" that stood here: no.)
    if (!m_params || m_nParameters < 5)
      return false;
    break;  // and return true below

  case 0x0004:
    if (!m_params || m_nParameters < 5)
      return false;

    if (icIsNear(m_params[0], 1.0)) { //don't apply gamma
      m_nShortcutType = 1;
    }
    else {
      m_nShortcutType = 0;
    }
    break;  // and return true below

  case 0x0005:
    if (!m_params || m_nParameters < 6)
      return false;

    if (icIsNear(m_params[0], 1.0)) { //don't apply gamma
      m_nShortcutType = 1;
    }
    else {
      m_nShortcutType = 0;
    }
    break;  // and return true below

  case 0x0006:
    if (!m_params || m_nParameters < 7)
      return false;

    if (icIsNear(m_params[1], 1.0)) { //don't apply gamma
      m_nShortcutType = 1;
    }
    else {
      m_nShortcutType = 0;
    }
    break;  // and return true below

  case 0x0007:
    if (!m_params || m_nParameters < 6)
      return false;

    if (icIsNear(m_params[1], 1.0)) { //don't apply gamma
      m_nShortcutType = 1;
    }
    else {
      m_nShortcutType = 0;
    }
    break;  // and return true below

  default:
    return false;
  }

  if (icFormulaParamsNonFinite(m_params, m_nParameters))
    return false;

  return true;
}

static icFloatNumber clipPow(double v, double g)
{
  if (v <= 0)
    return 0;
  return (icFloatNumber)pow(v, g);
}

/**
 ******************************************************************************
 * Name: icFormulaPow
 *
 * Purpose: pow() for a formula segment, without the NaN a negative base gives
 *  under a fractional exponent.
 *
 *  ICC.1-2022 Table 60 and ICC.2-2023 Table 111 require a segment to give
 *  float32Number values over its whole range, and a first or last segment
 *  reaches -inf or +inf.  A negative base under a fractional exponent is
 *  given the value at zero instead, the rule icParametricPow() applies to a
 *  parametricCurveType (#2544).  An integer exponent was always finite for a
 *  negative base and is left alone, so a gamma of 1.0 still passes negative
 *  values.
 *
 *  Type 3 keeps clipPow(), which also zeroes a negative base under an
 *  integer exponent.
 *
 * Args:
 *  base = the power's base: X, aX + b, or the ratio in types 6 and 7
 *  g = the exponent
 *
 * Return: base raised to g, a negative base under a fractional exponent
 *  counting as zero.
 ******************************************************************************/
static double icFormulaPow(double base, double g)
{
  if (base < 0.0 && g != floor(g))
    base = 0.0;

  return pow(base, g);
}

/**
 ******************************************************************************
 * Name: icFormulaLogArg
 *
 * Purpose: The argument a formula segment passes to log() or log10(), without
 *  the NaN a negative argument gives or the -inf of zero.
 *
 *  Types 1 and 4 take the logarithm of b * X^g + c and d * X^g - b, which
 *  parameters can put at or below zero for part of a segment.  Such an
 *  argument is given the smallest positive float instead, so the logarithm
 *  is large and negative but finite.  A NaN argument, which only an infinity
 *  already in the expression makes, is passed through.
 *
 * Args:
 *  arg = the logarithm's argument
 *
 * Return: arg, or FLT_MIN when arg is zero or negative.
 ******************************************************************************/
static double icFormulaLogArg(double arg)
{
  if (arg <= 0.0)
    return FLT_MIN;

  return arg;
}

/**
 ******************************************************************************
 * Name: CIccFormulaCurveSegment::Apply
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
icFloatNumber CIccFormulaCurveSegment::Apply(icFloatNumber v) const
{
  switch (m_nFunctionType) {
  case 0x0000:
    //Y = (a * X + b) ^ g  + c        : g a b c
    switch (m_nShortcutType) {
    case 0:
    default:
      return (icFloatNumber)(icFormulaPow(m_params[1] * v + m_params[2], m_params[0]) + m_params[3]);
    case 1:
      return (m_params[1] * v);
    case 2:
      return (m_params[1] * v + m_params[3]);
    case 3:
      return (m_params[1] * v + m_params[2]);
    case 4:
      return (m_params[1] * v + m_params[2] + m_params[3]);
    }

  case 0x0001:
    // Y = a * log (b * X^g + c) + d      : g a b c d
    return (icFloatNumber)(m_params[1] * log10(icFormulaLogArg(m_params[2] * icFormulaPow(v, m_params[0]) + m_params[3])) + m_params[4]);

  case 0x0002:
    //Y = a * b^(c*X+d) + e               : a b c d e
    return (icFloatNumber)(m_params[0] * icFormulaPow(m_params[1], m_params[2] * v + m_params[3]) + m_params[4]);

  case 0x0003:
    //Y = a * (b * X + c) ^ g  + d        : g a b c d
    // clipPow() rather than icFormulaPow(): it also zeroes a negative base
    // under an integer exponent, and BT2100HlgNarrow's g = 2 segments over
    // (-inf, 0.5] would change from 0 to their squared value below zero.
    return (icFloatNumber)(m_params[1] * clipPow(m_params[2] * v + m_params[3], m_params[0]) + m_params[4]);

  case 0x0004:
    //Y = a * ln(d * X^g - b) + c         : g a b c d
    if (m_nShortcutType != 1)
      return (icFloatNumber)(m_params[1] * log(icFormulaLogArg(m_params[4] * icFormulaPow(v, m_params[0]) - m_params[2])) + m_params[3]);
    else
      return (icFloatNumber)(m_params[1] * log(icFormulaLogArg(m_params[4] * v - m_params[2])) + m_params[3]);

  case 0x0005:
    //Y = e * exp((d * X^g - c) / a) + b  : g a b c d e
    if (m_params[1] == 0.0)
      return (icFloatNumber)m_params[2];
    if (m_nShortcutType != 1)
      return (icFloatNumber)(m_params[5] * exp((m_params[4] * icFormulaPow(v, m_params[0]) - m_params[3]) / m_params[1]) + m_params[2]);
    else
      return (icFloatNumber)(m_params[5] * exp((m_params[4] * v - m_params[3]) / m_params[1]) + m_params[2]);

  case 0x0006:
    //Y = d * (max(e * X^g - a, 0)/(b - c * X^g))^w  : w g a b c d e
    if (m_nShortcutType!=1) {
      icFloatNumber denom6 = (icFloatNumber)(m_params[3] - m_params[4] * icFormulaPow(v, m_params[1]));
      if (denom6 == 0.0f)
        return 0;
      return (icFloatNumber)(m_params[5] * icFormulaPow(icMax((icFloatNumber)(m_params[6] * icFormulaPow(v, m_params[1]) - m_params[2]), 0.0f) /
                                               denom6, m_params[0]));
    }
    else { //m_nShortcutType == 1
      icFloatNumber denom6s = (icFloatNumber)(m_params[3] - m_params[4] * v);
      if (denom6s == 0.0f)
        return 0;
      return (icFloatNumber)(m_params[5] * icFormulaPow(icMax((icFloatNumber)(m_params[6] * v - m_params[2]), 0.0f) /
                                               denom6s, m_params[0]));
    }

  case 0x0007:
    //Y = d * ((a + b * X^g)/(1 + c * X^g)) ^ w     : w g a b c d
    if (m_nShortcutType != 1) {
      icFloatNumber denom7 = (icFloatNumber)(1.0 + m_params[4] * icFormulaPow(v, m_params[1]));
      if (denom7 == 0.0f)
        return 0;
      return (icFloatNumber)(m_params[5] * icFormulaPow((m_params[2] + m_params[3] * icFormulaPow(v, m_params[1])) /
                                               denom7, m_params[0]));
    }
    else { //m_nShortcutType == 1
      icFloatNumber denom7s = (icFloatNumber)(1.0 + m_params[4] * v);
      if (denom7s == 0.0f)
        return 0;
      return (icFloatNumber)(m_params[5] * icFormulaPow((m_params[2] + m_params[3] * v) /
                                               denom7s, m_params[0]));
    }
  }

  //Shouldn't get here!
  return v;
}

/**
 ******************************************************************************
 * Domain problems CIccFormulaCurveSegment::Validate() reports, one bit each.
 ******************************************************************************/
enum icFormulaDomainFlag {
  icFormulaNegativeBase     = 0x01,  // negative base under a fractional exponent
  icFormulaLogNotPositive   = 0x02,  // logarithm of zero or a negative value
  icFormulaZeroNegativePow  = 0x04,  // zero raised to a negative exponent
  icFormulaZeroDenominator  = 0x08,  // type 6 or 7 denominator of zero
  icFormulaClipPow          = 0x10   // type 3 power with no value, clipPow() gives 0
};

/**
 ******************************************************************************
 * Name: icFormulaCheckPow
 *
 * Purpose: icFormulaPow(), recording in flags the domain problems it meets.
 ******************************************************************************/
static double icFormulaCheckPow(double base, double g, icUInt32Number &flags)
{
  if (base < 0.0 && g != floor(g)) {
    flags |= icFormulaNegativeBase;
    base = 0.0;
  }
  if (base == 0.0 && g < 0.0)
    flags |= icFormulaZeroNegativePow;

  return pow(base, g);
}

/**
 ******************************************************************************
 * Name: icFormulaCheckLog
 *
 * Purpose: icFormulaLogArg(), recording in flags an argument that is not
 *  positive.
 ******************************************************************************/
static double icFormulaCheckLog(double arg, icUInt32Number &flags)
{
  if (arg <= 0.0)
    flags |= icFormulaLogNotPositive;

  return icFormulaLogArg(arg);
}

static icFloatNumber icFormulaFloatMulAdd(icFloatNumber a, icFloatNumber v, icFloatNumber b)
{
  volatile icFloatNumber product = (icFloatNumber)(a * v);
  return (icFloatNumber)(product + b);
}

/**
 ******************************************************************************
 * Name: icFormulaDomainAt
 *
 * Purpose: Follow a formula segment's expression at v as Apply() does, and
 *  return the domain problems met on the way.  The gamma-of-1.0 shortcuts
 *  Begin() selects skip the power and do their arithmetic in float, so they
 *  are followed here too: a sum that is zero in float is zero to Apply().
 *
 * Args:
 *  nType = function type, 0 to 7
 *  p = the function's parameters, at least as many as it reads
 *  v = the input value
 *  nDenomSign = for types 6 and 7, the sign of the denominator (-1, 0 or 1)
 *   where the numerator is not zero, else 0
 *
 * Return: icFormulaDomainFlag bits.
 ******************************************************************************/
static icUInt32Number icFormulaDomainAt(icUInt16Number nType, const icFloatNumber *p, icFloatNumber v,
                                        int &nDenomSign)
{
  icUInt32Number flags = 0;
  nDenomSign = 0;

  switch (nType) {
  case 0x0000:
    if (!icIsNear(p[0], 1.0))
      icFormulaCheckPow(p[1] * v + p[2], p[0], flags);
    break;

  case 0x0001:
    icFormulaCheckLog(p[2] * icFormulaCheckPow(v, p[0], flags) + p[3], flags);
    break;

  case 0x0002:
    icFormulaCheckPow(p[1], p[2] * v + p[3], flags);
    break;

  case 0x0003:
    {
      // clipPow() gives 0 for any base <= 0.  Only where the formula itself
      // has no value is reported, not where it has one clipPow() replaces.
      double base = p[2] * v + p[3];
      if ((base < 0.0 && p[0] != floor(p[0])) || (base == 0.0 && p[0] < 0.0))
        flags |= icFormulaClipPow;
    }
    break;

  case 0x0004:
    if (icIsNear(p[0], 1.0))
      icFormulaCheckLog(icFormulaFloatMulAdd(p[4], v, -p[2]), flags);
    else
      icFormulaCheckLog(p[4] * icFormulaCheckPow(v, p[0], flags) - p[2], flags);
    break;

  case 0x0005:
    if (p[1] != 0.0 && !icIsNear(p[0], 1.0))
      icFormulaCheckPow(v, p[0], flags);
    break;

  case 0x0006:
    {
      // A numerator max() holds at zero has no pole where the denominator is
      // zero; Apply() gives 0 on both sides.
      icFloatNumber num, denom;
      if (icIsNear(p[1], 1.0)) {
        num = icMax(icFormulaFloatMulAdd(p[6], v, -p[2]), 0.0f);
        denom = icFormulaFloatMulAdd(-p[4], v, p[3]);
      }
      else {
        double x = icFormulaCheckPow(v, p[1], flags);
        num = icMax((icFloatNumber)(p[6] * x - p[2]), 0.0f);
        denom = (icFloatNumber)(p[3] - p[4] * x);
      }
      if (num > 0.0f)
        nDenomSign = denom < 0.0f ? -1 : denom > 0.0f ? 1 : 0;
      if (denom == 0.0f) {
        if (num > 0.0f)
          flags |= icFormulaZeroDenominator;
      }
      else {
        icFormulaCheckPow(num / denom, p[0], flags);
      }
    }
    break;

  case 0x0007:
    {
      double num;
      icFloatNumber denom;
      if (icIsNear(p[1], 1.0)) {
        num = icFormulaFloatMulAdd(p[3], v, p[2]);
        denom = icFormulaFloatMulAdd(p[4], v, 1.0f);
      }
      else {
        double x = icFormulaCheckPow(v, p[1], flags);
        num = p[2] + p[3] * x;
        denom = (icFloatNumber)(1.0 + p[4] * x);
      }
      if (num != 0.0)
        nDenomSign = denom < 0.0f ? -1 : denom > 0.0f ? 1 : 0;
      if (denom == 0.0f) {
        if (num != 0.0)
          flags |= icFormulaZeroDenominator;
      }
      else {
        icFormulaCheckPow(num / denom, p[0], flags);
      }
    }
    break;
  }

  return flags;
}

/**
 ******************************************************************************
 * Name: icFormulaDomainAddRoot
 *
 * Purpose: Add x and the floats either side of it to a list of values to
 *  test, keeping those inside [lo, hi].
 ******************************************************************************/
static void icFormulaDomainAddRoot(std::vector<icFloatNumber> &xs, double x, icFloatNumber lo, icFloatNumber hi)
{
  if (!std::isfinite(x) || x < lo || x > hi)
    return;

  icFloatNumber f = (icFloatNumber)x;
  const icFloatNumber cand[3] = { f, std::nextafter(f, icMinFloat32Number), std::nextafter(f, icMaxFloat32Number) };
  for (int i = 0; i < 3; i++) {
    if (cand[i] >= lo && cand[i] <= hi)
      xs.push_back(cand[i]);
  }
}

/**
 ******************************************************************************
 * Name: icFormulaDomainAddPowRoot
 *
 * Purpose: Add the values of X, on either side of zero, where X^g equals r.
 ******************************************************************************/
static void icFormulaDomainAddPowRoot(std::vector<icFloatNumber> &xs, double r, double g,
                                      icFloatNumber lo, icFloatNumber hi)
{
  if (!std::isfinite(r) || g == 0.0)
    return;

  double m = icIsNear((icFloatNumber)g, 1.0) ? fabs(r) : pow(fabs(r), 1.0 / g);
  icFormulaDomainAddRoot(xs, m, lo, hi);
  icFormulaDomainAddRoot(xs, -m, lo, hi);
}

/**
 ******************************************************************************
 * Name: icFormulaDomain
 *
 * Purpose: Find the domain problems a formula segment meets anywhere in the
 *  inputs it is applied to.
 *
 *  ICC.1-2022 Table 60 and ICC.2-2023 Table 111 require a segment to give
 *  float32Number values over its whole range, and ICC.1-2022 4.3 excludes
 *  infinities and NaN from float32Number.  Apply() gives a value where the
 *  formula has none (#2547), and this reports each place it has to.
 *
 *  An infinity is reported where it comes from a pole: zero raised to a
 *  negative power, or a denominator of zero.  Overflow is not: a segment
 *  running to -inf or +inf with a slope or power above 1 overflows near
 *  icMaxFloat32Number, and most tracked profiles have one.
 *
 *  The range is not sampled.  Each expression is continuous and monotonic
 *  between the input's endpoints, zero, and the inputs where a base, a
 *  logarithm's argument, a denominator or type 6's max() term reaches zero,
 *  so a problem inside the range shows at one of those inputs or at a float
 *  next to it.  A segment's start is exclusive: Apply() takes a value at a
 *  breakpoint from the segment that ends there.  The first segment of a
 *  binary profile starts at icMinFloat32Number, which is kept.
 *
 * Args:
 *  nType = function type, 0 to 7
 *  p = the function's parameters, as many as it reads
 *  start, end = the segment's start and end points
 *
 * Return: icFormulaDomainFlag bits.
 ******************************************************************************/
static icUInt32Number icFormulaDomain(icUInt16Number nType, const icFloatNumber *p,
                                      icFloatNumber start, icFloatNumber end)
{
  icFloatNumber lo = start <= icMinFloat32Number ? icMinFloat32Number : std::nextafter(start, icMaxFloat32Number);
  icFloatNumber hi = end;
  if (!(lo <= hi))
    return 0;

  std::vector<icFloatNumber> xs;
  xs.push_back(lo);
  xs.push_back(hi);
  icFormulaDomainAddRoot(xs, 0.0, lo, hi);

  switch (nType) {
  case 0x0000:
    if (p[1] != 0.0)
      icFormulaDomainAddRoot(xs, -(double)p[2] / p[1], lo, hi);
    break;
  case 0x0001:
    if (p[2] != 0.0)
      icFormulaDomainAddPowRoot(xs, -(double)p[3] / p[2], p[0], lo, hi);
    break;
  case 0x0002:
    if (p[2] != 0.0)
      icFormulaDomainAddRoot(xs, -(double)p[3] / p[2], lo, hi);
    break;
  case 0x0003:
    if (p[2] != 0.0)
      icFormulaDomainAddRoot(xs, -(double)p[3] / p[2], lo, hi);
    break;
  case 0x0004:
    if (p[4] != 0.0)
      icFormulaDomainAddPowRoot(xs, (double)p[2] / p[4], p[0], lo, hi);
    break;
  case 0x0006:
    if (p[6] != 0.0)
      icFormulaDomainAddPowRoot(xs, (double)p[2] / p[6], p[1], lo, hi);
    if (p[4] != 0.0)
      icFormulaDomainAddPowRoot(xs, (double)p[3] / p[4], p[1], lo, hi);
    break;
  case 0x0007:
    if (p[3] != 0.0)
      icFormulaDomainAddPowRoot(xs, -(double)p[2] / p[3], p[1], lo, hi);
    if (p[4] != 0.0)
      icFormulaDomainAddPowRoot(xs, -1.0 / p[4], p[1], lo, hi);
    break;
  }

  icUInt32Number flags = 0;
  bool bNegDenom = false, bPosDenom = false;
  for (size_t i = 0; i < xs.size(); i++) {
    int nDenomSign;
    flags |= icFormulaDomainAt(nType, p, xs[i], nDenomSign);

    // A denominator that changes sign under a non-zero numerator has a pole
    // between two floats, where it may never be exactly zero.  A root's
    // neighbours are both tested, so a pole under a non-zero numerator shows
    // both signs.
    if (nDenomSign < 0)
      bNegDenom = true;
    else if (nDenomSign > 0)
      bPosDenom = true;
  }
  if (bNegDenom && bPosDenom)
    flags |= icFormulaZeroDenominator;

  return flags;
}

/**
 ******************************************************************************
 * Name: CIccFormulaCurveSegment::Validate
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
icValidateStatus CIccFormulaCurveSegment::Validate(std::string sigPath, std::string &sReport, const CIccTagMultiProcessElement* /*pMPE =NULL*/, const CIccProfile * /*pProfile =NULL*/) const
{
  CIccInfo Info;
  std::string sSigPathName = Info.GetSigPathName(sigPath);

  icValidateStatus rv = icValidateOK;
  if (m_nReserved || m_nReserved2) {
    sReport += icMsgValidateWarning;
    sReport += sSigPathName;
    sReport += " formula curve has non zero reserved data.\n";
    rv = icMaxStatus(rv, icValidateWarning);
  }

  // Where the formula has no value, Apply() gives one of its own or an
  // infinity (#2547).  Only a function with its full, finite parameter list is
  // examined.
  static const icUInt8Number nRequired[8] = { 4, 5, 5, 5, 5, 6, 7, 6 };
  bool bExamine = m_params && m_nFunctionType < 8 && m_nParameters >= nRequired[m_nFunctionType];
  for (icUInt8Number i = 0; bExamine && i < m_nParameters; i++) {
    if (!std::isfinite(m_params[i]))
      bExamine = false;
  }

  if (bExamine) {
    icUInt32Number flags = icFormulaDomain(m_nFunctionType, m_params, m_startPoint, m_endPoint);

    static const struct {
      icUInt32Number flag;
      const char *szText;
    } problems[] = {
      { icFormulaNegativeBase, "raises a negative base to a fractional power for part of its range; the base is evaluated as zero" },
      { icFormulaLogNotPositive, "takes the logarithm of a value that is not positive for part of its range; the smallest positive float is used" },
      { icFormulaZeroNegativePow, "raises zero to a negative power for part of its range" },
      { icFormulaZeroDenominator, "has a denominator that reaches zero for part of its range" },
      { icFormulaClipPow, "raises a negative base to a fractional power, or zero to a negative power, for part of its range; the power is evaluated as zero" },
    };

    for (size_t i = 0; i < sizeof(problems) / sizeof(problems[0]); i++) {
      if (flags & problems[i].flag) {
        sReport += icMsgValidateWarning;
        sReport += sSigPathName;
        sReport += " formula curve segment ";
        sReport += problems[i].szText;
        sReport += ".\n";
        rv = icMaxStatus(rv, icValidateWarning);
      }
    }
  }

  switch (m_nFunctionType) {
  case 0x0000:
    if (!m_params || m_nParameters<4) {
      sReport += icMsgValidateCriticalError;
      sReport += sSigPathName;
      sReport += " formula curve has Invalid formulaCurveSegment parameters.\n";
      rv = icMaxStatus(rv, icValidateCriticalError);
    }
    else if (m_nParameters > 4) {
      sReport += icMsgValidateWarning;
      sReport += sSigPathName;
      sReport += " formula curve has too many formulaCurveSegment parameters.\n";
      rv = icMaxStatus(rv, icValidateWarning);
    }
    break;

  case 0x0001:
    if (!m_params || m_nParameters<5) {
      sReport += icMsgValidateCriticalError;
      sReport += sSigPathName;
      sReport += " formula curve has Invalid formulaCurveSegment parameters.\n";
      rv = icMaxStatus(rv, icValidateCriticalError);
    }
    else if (m_nParameters > 5) {
      sReport += icMsgValidateWarning;
      sReport += sSigPathName;
      sReport += " formula curve has too many formulaCurveSegment parameters.\n";
      rv = icMaxStatus(rv, icValidateWarning);
    }
    break;

  case 0x0002:
    if (!m_params || m_nParameters<5) {
      sReport += icMsgValidateCriticalError;
      sReport += sSigPathName;
      sReport += " formula curve has Invalid formulaCurveSegment parameters.\n";
      rv = icMaxStatus(rv, icValidateCriticalError);
    }
    else if (m_nParameters > 5) {
      sReport += icMsgValidateWarning;
      sReport += sSigPathName;
      sReport += " formula curve has too many formulaCurveSegment parameters.\n";
      rv = icMaxStatus(rv, icValidateWarning);
    }
    break;

  case 0x0003:
    if (!m_params || m_nParameters<5) {
      sReport += icMsgValidateCriticalError;
      sReport += sSigPathName;
      sReport += " formula curve has Invalid formulaCurveSegment parameters.\n";
      rv = icMaxStatus(rv, icValidateCriticalError);
    }
    else if (m_nParameters > 5) {
      sReport += icMsgValidateWarning;
      sReport += sSigPathName;
      sReport += " formula curve has too many formulaCurveSegment parameters.\n";
      rv = icMaxStatus(rv, icValidateWarning);
    }
    break;

  case 0x0004:
    if (!m_params || m_nParameters < 5) {
      sReport += icMsgValidateCriticalError;
      sReport += sSigPathName;
      sReport += " formula curve has Invalid formulaCurveSegment parameters.\n";
      rv = icMaxStatus(rv, icValidateCriticalError);
    }
    else if (m_nParameters > 5) {
      sReport += icMsgValidateWarning;
      sReport += sSigPathName;
      sReport += " formula curve has too many formulaCurveSegment parameters.\n";
      rv = icMaxStatus(rv, icValidateWarning);
    }
    break;

  case 0x0005:
    if (!m_params || m_nParameters < 6) {
      sReport += icMsgValidateCriticalError;
      sReport += sSigPathName;
      sReport += " formula curve has Invalid formulaCurveSegment parameters.\n";
      rv = icMaxStatus(rv, icValidateCriticalError);
    }
    else if (m_nParameters > 6) {
      sReport += icMsgValidateWarning;
      sReport += sSigPathName;
      sReport += " formula curve has too many formulaCurveSegment parameters.\n";
      rv = icMaxStatus(rv, icValidateWarning);
    }
    break;

  case 0x0006:
    if (!m_params || m_nParameters < 7) {
      sReport += icMsgValidateCriticalError;
      sReport += sSigPathName;
      sReport += " formula curve has Invalid formulaCurveSegment parameters.\n";
      rv = icMaxStatus(rv, icValidateCriticalError);
    }
    else if (m_nParameters > 7) {
      sReport += icMsgValidateWarning;
      sReport += sSigPathName;
      sReport += " formula curve has too many formulaCurveSegment parameters.\n";
      rv = icMaxStatus(rv, icValidateWarning);
    }
    break;

  case 0x0007:
    if (!m_params || m_nParameters < 6) {
      sReport += icMsgValidateCriticalError;
      sReport += sSigPathName;
      sReport += " formula curve has Invalid formulaCurveSegment parameters.\n";
      rv = icMaxStatus(rv, icValidateCriticalError);
    }
    else if (m_nParameters > 6) {
      sReport += icMsgValidateWarning;
      sReport += sSigPathName;
      sReport += " formula curve has too many formulaCurveSegment parameters.\n";
      rv = icMaxStatus(rv, icValidateWarning);
    }
    break;

  default:
    {
      const size_t bufSize = 128;
      icChar buf[bufSize];
      sReport += icMsgValidateCriticalError;
      sReport += sSigPathName;
      snprintf(buf, bufSize, " formula curve uses unknown formulaCurveSegment function type %d\n", m_nFunctionType);
      sReport += buf;
      rv = icMaxStatus(rv, icValidateCriticalError);
    }
  }

  // A binary profile can carry a NaN or infinite parameter.  It is not a value
  // the formula can use, it makes the output non-finite wherever the formula
  // reads it, and Begin() refuses it (#2547).
  if (m_params && icFormulaParamsNonFinite(m_params, m_nParameters)) {
    sReport += icMsgValidateCriticalError;
    sReport += sSigPathName;
    sReport += " formula curve has a non-finite formulaCurveSegment parameter.\n";
    rv = icMaxStatus(rv, icValidateCriticalError);
  }

  return rv;
}

/**
 ******************************************************************************
 * Name: CIccSampledCurveSegment::CIccSampledCurveSegment
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccSampledCurveSegment::CIccSampledCurveSegment(icFloatNumber start, icFloatNumber end)
{
  m_nReserved = 0;
  m_startPoint = start;
  m_endPoint = end;
  m_range = end - start;
  m_nCount = 0;
  m_pSamples = 0;
  m_last = 0;
}

/**
 ******************************************************************************
 * Name: CIccSampledCurveSegment::CIccSampledCurveSegment
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccSampledCurveSegment::CIccSampledCurveSegment(const CIccSampledCurveSegment &curve)
{
  m_nReserved = curve.m_nReserved;
  m_startPoint = curve.m_startPoint;
  m_endPoint = curve.m_endPoint;
  m_range = m_endPoint - m_startPoint;
  m_nCount = curve.m_nCount;
  m_last = curve.m_last;

  if (m_nCount) {
    m_pSamples = (icFloatNumber*)malloc(m_nCount * sizeof(icFloatNumber));
    if (m_pSamples)
      memcpy(m_pSamples, curve.m_pSamples, m_nCount * sizeof(icFloatNumber));
    else
      m_nCount = 0;
  }
  else{
    m_pSamples = NULL;
  }
}

/**
 ******************************************************************************
 * Name: &CIccSampledCurveSegment::operator=
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccSampledCurveSegment &CIccSampledCurveSegment::operator=(const CIccSampledCurveSegment &curve)
{
  free(m_pSamples);

  m_nReserved = curve.m_nReserved;
  m_startPoint = curve.m_startPoint;
  m_endPoint = curve.m_endPoint;
  m_nCount = curve.m_nCount;

  m_range = m_endPoint - m_startPoint;
  m_last = curve.m_last;

  if (m_nCount) {
    m_pSamples = (icFloatNumber*)malloc(m_nCount * sizeof(icFloatNumber));
    if (m_pSamples)
      memcpy(m_pSamples, curve.m_pSamples, m_nCount * sizeof(icFloatNumber));
    else
      m_nCount = 0;
  }
  else {
    m_pSamples = NULL;
  }
  return (*this);
}

/**
 ******************************************************************************
 * Name: CIccSampledCurveSegment::~CIccSampledCurveSegment
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccSampledCurveSegment::~CIccSampledCurveSegment()
{
  free(m_pSamples);
}

/**
 ******************************************************************************
 * Name: CIccSampledCurveSegment::SetSize
 * 
 * Purpose: 
 *  Sets size of sampled lookup table.  Previous data (if exists) is lost.
 * 
 * Args: 
 *  nCount = number of elements in lut (must be >= 2).  Note: the m_pSample[0] is
 *    initialized from the the previous segment.  It is not saved as part
 *    of Write(), or loaded as part of Read().  It will be initialized during
 *    the call to Begin(),  The actual count of elements written to the file
 *    will be nCount-1
 *  bZeroAlloc = flag to decide if memory should be set to zero.
 * 
 * Return: 
 *  true if allocation successful.
 ******************************************************************************/
bool CIccSampledCurveSegment::SetSize(icUInt32Number nCount, bool bZeroAlloc/*=true*/)
{
  free(m_pSamples);
  m_pSamples = NULL;

  if (!nCount) {
    m_nCount = nCount;
    return true;
  }

  if (bZeroAlloc)
    m_pSamples = (icFloatNumber*)calloc(nCount, sizeof(icFloatNumber));
  else
    m_pSamples = (icFloatNumber*)malloc(nCount * sizeof(icFloatNumber));

  if (m_pSamples)
    m_nCount = nCount;
  else
    m_nCount = 0;

  return (m_pSamples != NULL);
}

/**
 ******************************************************************************
 * Name: CIccSampledCurveSegment::Describe
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
void CIccSampledCurveSegment::Describe(std::string &sDescription, int /* nVerboseness */)
{
  const size_t bufSize = 128;
  icChar buf[bufSize];

  if (m_nCount<2) {
    sDescription += "Empty Segment [";
    if (m_startPoint==icMinFloat32Number)
      sDescription += "-Infinity, ";
    else {
    snprintf(buf, bufSize, "%.8f, ", m_startPoint);
    sDescription += buf;
    }
    if (m_endPoint==icMaxFloat32Number)
      sDescription += "+Infinity";
    else {
    snprintf(buf, bufSize, "%.8f", m_endPoint);
    sDescription += buf;
    }

    snprintf(buf, bufSize, "]\n");
    sDescription += buf;
  }
  else {
    sDescription += "Sampled Segment [";
    if (m_startPoint==icMinFloat32Number)
      sDescription += "-Infinity, ";
    else {
    snprintf(buf, bufSize, "%.8f, ", m_startPoint);
    sDescription += buf;
    }
    if (m_endPoint==icMaxFloat32Number)
      sDescription += "+Infinity";
    else {
    snprintf(buf, bufSize, "%.8f", m_endPoint);
    sDescription += buf;
    }
    snprintf(buf, bufSize, "]\n");
    sDescription += buf;
    sDescription += "IN  OUT\n";

    icUInt32Number i;
    const icUInt32Number kMaxDescribeSamples = 65536;
    icUInt32Number nDescribeCount = m_nCount;
    if (m_nCount > kMaxDescribeSamples)
      nDescribeCount = kMaxDescribeSamples;

    icFloatNumber range = m_endPoint - m_startPoint;
    icFloatNumber last = (icFloatNumber)(m_nCount-1);

    for (i=1; i<nDescribeCount; i++) {
      snprintf(buf, bufSize, "%.8f %.8f\n", m_startPoint + (icFloatNumber)i*range/last, m_pSamples[i]);
      sDescription += buf;
    }
    if (nDescribeCount < m_nCount)
      sDescription += "... <!truncated!>\n";
  }
  sDescription += "\n";
}

/**
 ******************************************************************************
 * Name: CIccSampledCurveSegment::Read
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
bool CIccSampledCurveSegment::Read(size_t size, CIccIO *pIO)
{
  icCurveSegSignature sig;

  size_t headerSize = sizeof(icTagTypeSignature) + 
    sizeof(icUInt32Number) + 
    sizeof(icUInt32Number);

  if (headerSize > size)
    return false;

  if (!pIO) {
    return false;
  }

  if (!pIO->Read32(&sig))
    return false;

  if (!pIO->Read32(&m_nReserved))
    return false;

  if (!pIO->Read32(&m_nCount))
    return false;

  if (m_nCount > size - headerSize || m_nCount * sizeof(icFloat32Number) > size - headerSize)
    return false;

  //Reserve room for first point who's value comes from previous segment
  m_nCount++;

  if (!SetSize(m_nCount, false))
    return false;

  if (m_nCount) {
    if (pIO->ReadFloat32Float(m_pSamples+1, m_nCount-1) != (m_nCount-1))
      return false;
  }

  //Initialize first point with zero.  Properly initialized during Begin()
  if (m_pSamples)   // should not be NULL, but add safety, and quiet the static analyzer
    m_pSamples[0] = 0;

  return true;
}

/**
 ******************************************************************************
 * Name: CIccSampledCurveSegment::Write
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
bool CIccSampledCurveSegment::Write(CIccIO *pIO)
{
  icCurveSegSignature sig = GetType();

  if (!pIO)
    return false;

  if (!pIO->Write32(&sig))
    return false;

  if (!pIO->Write32(&m_nReserved))
    return false;

  size_t nCount;

  if (m_nCount)
    nCount = m_nCount -1;
  else
    nCount = 0;

  if (!pIO->Write32(&nCount))
    return false;

  //First point in samples is ONLY for interpolation (not saved)
  if (nCount) {
    if (pIO->WriteFloat32Float(m_pSamples+1, nCount)!= nCount)
      return false;
  }

  return true;
}

/**
 ******************************************************************************
 * Name: CIccSampledCurveSegment::Begin
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
bool CIccSampledCurveSegment::Begin(CIccCurveSegment *pPrevSeg = NULL)
{
  if (m_nCount<2)
    return false;

  m_range = m_endPoint - m_startPoint;
  m_last = (icFloatNumber)(m_nCount - 1);

  if (m_endPoint-m_startPoint == 0.0)
    return false;

  if (!pPrevSeg)
    return false;

  //Set up interpolation from Application of last segment
  m_pSamples[0] = pPrevSeg->Apply(m_startPoint);

  return true;
}

/**
 ******************************************************************************
 * Name: CIccSampledCurveSegment::Apply
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
icFloatNumber CIccSampledCurveSegment::Apply(icFloatNumber v) const
{
  if (!std::isfinite(v))
    v=m_startPoint;

  if (v<m_startPoint)
    v=m_startPoint;
  else if (v>m_endPoint)
    v=m_endPoint;

  // The isfinite guard has to stay here, unlike the two sampled curves below,
  // because Begin() cannot establish the invariant for a segment. A sampled
  // segment is never the first one -- Begin() refuses a null pPrevSeg, and
  // CIccSegmentedCurve::Begin() passes null for the first -- but it can be the
  // last, and CIccSegmentedCurve::Read() gives the last segment the
  // icMaxFloat32Number sentinel as its end point. An infinite m_range is
  // therefore a legitimate configuration that Begin() must not reject, and even
  // between finite endpoints (v-m_startPoint) can overflow to infinity, leaving
  // inf/inf == NaN. NaN survives both clamps below and makes the cast to a
  // sample index undefined (#2347).
  icFloatNumber pos = (v-m_startPoint)/m_range * m_last;
  if (!std::isfinite(pos) || pos<0.0f)
    pos=0.0f;
  else if (pos>m_last)
    pos=m_last;

  icUInt32Number index = static_cast<icUInt32Number>(pos);
  icFloatNumber remainder = pos - (icFloatNumber)index;

  if (remainder==0.0)
    return m_pSamples[index];

  return (icFloatNumber)((1.0-remainder)*m_pSamples[index] + remainder*m_pSamples[index+1]);
}

/**
 ******************************************************************************
 * Name: CIccSampledCurveSegment::Validate
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
icValidateStatus CIccSampledCurveSegment::Validate(std::string sigPath, std::string &sReport, const CIccTagMultiProcessElement* /* pMPE =NULL*/, const CIccProfile * /* pProfile =NULL*/) const
{
  CIccInfo Info;
  std::string sSigPathName = Info.GetSigPathName(sigPath);

  icValidateStatus rv = icValidateOK;
  if (m_nReserved) {
    sReport += icMsgValidateWarning;
    sReport += sSigPathName;
    sReport += " sampled curve has non zero reserved data.\n";
    rv = icValidateWarning;
  }

  if (m_nCount<1) {
    sReport += icMsgValidateCriticalError;
    sReport += sSigPathName;
    sReport += " sampled curve has too few sample points.\n";
    rv = icMaxStatus(rv, icValidateCriticalError);
  }
  // Each endpoint is tested on its own rather than their difference, unlike the
  // two sampled curves below. The difference is legitimately infinite here: the
  // last segment of a segmented curve gets the icMaxFloat32Number sentinel as
  // its end point, so any sufficiently negative breakpoint overflows the span
  // while both endpoints remain sound wire values. What is actually malformed
  // is a non-finite endpoint, which every comparison in Apply() then answers
  // false and which the zero-range test below cannot see (#2347).
  else if (!std::isfinite(m_startPoint) || !std::isfinite(m_endPoint)) {
    sReport += icMsgValidateWarning;
    sReport += sSigPathName;
    sReport += " sampled curve has a non-finite end point.\n";
    rv = icMaxStatus(rv, icValidateWarning);
  }
  else if (m_endPoint-m_startPoint == 0.0) {
    sReport += icMsgValidateWarning;
    sReport += sSigPathName;
    sReport += " sampled curve has a range of zero.\n";
    rv = icMaxStatus(rv, icValidateWarning);
  }

  return rv;
}



/**
******************************************************************************
* Name: CIccSingleSampledCurve::CIccSingleSampledCurve
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
CIccSingleSampledCurve::CIccSingleSampledCurve(icFloatNumber first, icFloatNumber last)
{
  m_nReserved = 0;
  m_nCount = 0;
  m_pSamples = 0;
  m_last = 0;

  m_storageType = icValueTypeFloat32;
  m_extensionType = icClipSingleSampledCurve;

  if (first < last) {
    m_firstEntry = first;
    m_lastEntry = last;
  }
  else {
    m_firstEntry = last;
    m_lastEntry = first;
  }

  m_range = m_lastEntry - m_firstEntry;
  m_loIntercept = 0;
  m_loSlope = 0;
  m_hiIntercept = 1.0;
  m_hiSlope = 0;
}

/**
******************************************************************************
* Name: CIccSingleSampledCurve::CIccSingleSampledCurve
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
CIccSingleSampledCurve::CIccSingleSampledCurve(const CIccSingleSampledCurve &curve)
{
  m_nReserved = curve.m_nReserved;
  m_nCount = curve.m_nCount;

  m_storageType = curve.m_storageType;
  m_extensionType = curve.m_extensionType;

  if (m_nCount) {
    m_pSamples = (icFloatNumber*)malloc(m_nCount * sizeof(icFloatNumber));
    if (m_pSamples)
      memcpy(m_pSamples, curve.m_pSamples, m_nCount * sizeof(icFloatNumber));
    else
      m_nCount = 0;
  }
  else{
    m_pSamples = NULL;
  }

  m_firstEntry = curve.m_firstEntry;
  m_lastEntry = curve.m_lastEntry;
  m_range = m_lastEntry - m_firstEntry;

  m_loIntercept = curve.m_loIntercept;
  m_loSlope = curve.m_loSlope;
  m_hiIntercept = curve.m_hiIntercept;
  m_hiSlope = curve.m_hiSlope;
  m_last = curve.m_last;
}

/**
******************************************************************************
* Name: &CIccSingleSampledCurve::operator=
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
CIccSingleSampledCurve &CIccSingleSampledCurve::operator=(const CIccSingleSampledCurve &curve)
{
  free(m_pSamples);

  m_nReserved = curve.m_nReserved;
  m_nCount = curve.m_nCount;

  m_storageType = curve.m_storageType;
  m_extensionType = curve.m_extensionType;

  if (m_nCount) {
    m_pSamples = (icFloatNumber*)malloc(m_nCount * sizeof(icFloatNumber));
    if (m_pSamples)
      memcpy(m_pSamples, curve.m_pSamples, m_nCount * sizeof(icFloatNumber));
    else
      m_nCount = 0;
  }
  else {
    m_pSamples = NULL;
  }

  m_firstEntry = curve.m_firstEntry;
  m_lastEntry = curve.m_lastEntry;
  m_range = m_lastEntry - m_firstEntry;

  m_loIntercept = curve.m_loIntercept;
  m_loSlope = curve.m_loSlope;
  m_hiIntercept = curve.m_hiIntercept;
  m_hiSlope = curve.m_hiSlope;
  m_last = curve.m_last;
  return (*this);
}

/**
******************************************************************************
* Name: CIccSingleSampledCurve::~CIccSingleSampledCurve
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
CIccSingleSampledCurve::~CIccSingleSampledCurve()
{
  free(m_pSamples);
}

/**
******************************************************************************
* Name: CIccSingleSampledCurve::SetRange
* 
* Purpose: 
*  Sets range of sampled lookup table.
* 
* Args: 
*  first = first entry input position
*  last = last entry input position
******************************************************************************/
void CIccSingleSampledCurve::SetRange(icFloatNumber first/* =0.0f */, icFloatNumber last/* =1.0f */)
{
  if (first < last) {
    m_firstEntry = first;
    m_lastEntry = last;
  }
  else {
    m_firstEntry = last;
    m_lastEntry = first;
  }
}


/**
******************************************************************************
* Name: CIccSingleSampledCurve::SetExtensionType
*
* Purpose:
*  Sets extension type of the single sampled curve
*
* Args:
*  nExtensionType is type of extension to use
*
* Return:
*  true if valid extension type, false otherwise
******************************************************************************/
bool CIccSingleSampledCurve::SetExtensionType(icUInt16Number nExtensionType)
{
  m_extensionType = nExtensionType;

  switch (nExtensionType) {
    case icClipSingleSampledCurve:
    case icExtendSingleSampledCurve:
      return true;
  }
  return false;
}

/**
******************************************************************************
* Name: CIccSingleSampledCurve::SetStorageType
*
* Purpose:
*  Sets storate type of the data stored in the single sampled curve
*
* Args:
*  nStorageType is type of data to use
*
* Return:
*  true if valid storage type, false otherwise
******************************************************************************/
bool CIccSingleSampledCurve::SetStorageType(icUInt16Number nStorateType)
{
  m_storageType = nStorateType;

  switch (nStorateType) {
    case icValueTypeUInt8:
    case icValueTypeUInt16:
    case icValueTypeFloat16:
    case icValueTypeFloat32:
      return true;
  }
  return false;
}


/**
******************************************************************************
* Name: CIccSingleSampledCurve::SetSize
* 
* Purpose: 
*  Sets size of sampled lookup table.  Previous data (if exists) is lost.
* 
* Args: 
*  nCount = number of elements in lut (must be >= 2).  
*  bZeroAlloc = flag to decide if memory should be set to zero.
* 
* Return: 
*  true if allocation successful.
******************************************************************************/
bool CIccSingleSampledCurve::SetSize(icUInt32Number nCount, bool bZeroAlloc/*=true*/)
{
  free(m_pSamples);
  m_pSamples = NULL;
  
  if (nCount > 65535)
    return false;
    
  if (!nCount) {
    m_nCount = nCount;
    return true;
  }

  if (bZeroAlloc)
    m_pSamples = (icFloatNumber*)calloc(nCount, sizeof(icFloatNumber));
  else
    m_pSamples = (icFloatNumber*)malloc(nCount * sizeof(icFloatNumber));

  if (m_pSamples)
    m_nCount = nCount;
  else
    m_nCount = 0;

  return (m_pSamples != NULL);
}

/**
******************************************************************************
* Name: CIccSingleSampledCurve::Describe
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
void CIccSingleSampledCurve::Describe(std::string &sDescription, int /* nVerboseness */)
{
  const size_t bufSize = 128;
  icChar buf[bufSize];

  // Preserve small nonzero Cube domain endpoints that %.8f rounds to zero.
  auto appendValue = [&](icFloatNumber value) {
    if (value != 0.0f && std::fabs(value) < 1.0e-8f)
      snprintf(buf, bufSize, "%.*g", std::numeric_limits<icFloatNumber>::max_digits10, value);
    else
      snprintf(buf, bufSize, "%.8f", value);
    sDescription += buf;
  };
  if (m_nCount < 2)
    sDescription += "Empty ";
  sDescription += "Single Sampled Curve [";
  appendValue(m_firstEntry);
  sDescription += ", ";
  appendValue(m_lastEntry);
  sDescription += "]\n";

  if (m_nCount >= 2) {
    switch(m_storageType) {
      case icValueTypeUInt8:
        sDescription +="UInt8Number Array\n";
        break;
      case icValueTypeUInt16:
        sDescription +="UInt16Number Array\n";
        break;
      case icValueTypeFloat16:
        sDescription +="Float16Number Array\n";
        break;
      case icValueTypeFloat32:
        sDescription +="Float32Number Array\n";
        break;
      default:
        sDescription +="Unknown Data Type\n";
        break;
    }

    switch(m_extensionType) {
      case icClipSingleSampledCurve:
        sDescription += "Clip End Points\n";
        break;
      case icExtendSingleSampledCurve:
        sDescription += "Extend End Points\n";
        break;
      default:
        sDescription += "Unknown extension handling\n";
        break;
    }
    sDescription += "IN  OUT\n";

    icUInt32Number i;

    icFloatNumber range = m_lastEntry - m_firstEntry;
    icFloatNumber last = (icFloatNumber)(m_nCount-1);

    for (i=0; i<m_nCount; i++) {
      appendValue(i == m_nCount - 1 ? m_lastEntry : m_firstEntry + (icFloatNumber)i*range/last);
      sDescription += " ";
      appendValue(m_pSamples[i]);
      sDescription += "\n";
    }
  }
  sDescription += "\n";
}

/**
******************************************************************************
* Name: CIccSingleSampledCurve::Read
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
bool CIccSingleSampledCurve::Read(icUInt32Number size, CIccIO *pIO)
{
  icCurveElemSignature sig;

  icUInt32Number headerSize = sizeof(icTagTypeSignature) + 
    sizeof(icUInt32Number) + 
    sizeof(icUInt32Number) +
    sizeof(icFloat32Number) +
    sizeof(icFloat32Number) + 
    sizeof(icUInt16Number) + 
    sizeof(icUInt16Number);

  if (headerSize > size)
    return false;

  if (!pIO) {
    return false;
  }

  if (!pIO->Read32(&sig) || sig!=GetType())
    return false;

  if (!pIO->Read32(&m_nReserved))
    return false;

  if (!pIO->Read32(&m_nCount))
    return false;

  if (m_nCount > 65535)
    return false;

  if (!pIO->ReadFloat32Float(&m_firstEntry))
    return false;

  if (!pIO->ReadFloat32Float(&m_lastEntry))
    return false;

  if (!pIO->Read16(&m_extensionType))
    return false;

  if (!pIO->Read16(&m_storageType))
    return false;

  if (!SetSize(m_nCount, false))
    return false;

  if (m_nCount > size - headerSize)
    return false;

  if (m_nCount) {
    switch(m_storageType) {
      case icValueTypeUInt8:
        if (m_nCount * sizeof(icUInt8Number) > size - headerSize)
          return false;

        if (pIO->ReadUInt8Float(m_pSamples, m_nCount)!= m_nCount)
          return false;
        break;
      case icValueTypeUInt16:
        if (m_nCount * 2 > size - headerSize)
          return false;

        if (pIO->ReadUInt16Float(m_pSamples, m_nCount)!= m_nCount)
          return false;
        break;
      case icValueTypeFloat16:
        if (m_nCount * 2 > size - headerSize)
          return false;

        if (pIO->ReadFloat16Float(m_pSamples, m_nCount)!= m_nCount)
          return false;
        break;
      case icValueTypeFloat32:
        if (m_nCount * sizeof(icFloat32Number) > size - headerSize)
          return false;

        if (pIO->ReadFloat32Float(m_pSamples, m_nCount)!= m_nCount)
          return false;
        break;
      default:
        return false;
    }
  }

  return true;
}

/**
******************************************************************************
* Name: CIccSingleSampledCurve::Write
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
bool CIccSingleSampledCurve::Write(CIccIO *pIO)
{
  icCurveElemSignature sig = GetType();

  if (!pIO)
    return false;

  if (!pIO->Write32(&sig))
    return false;

  if (!pIO->Write32(&m_nReserved))
    return false;

  if (!pIO->Write32(&m_nCount))
    return false;

  if (!pIO->WriteFloat32Float(&m_firstEntry))
    return false;

  if (!pIO->WriteFloat32Float(&m_lastEntry))
    return false;

  if (!pIO->Write16(&m_extensionType))
    return false;

  if (!pIO->Write16(&m_storageType))
    return false;

  if (m_nCount) {

    switch(m_storageType) {
      case icValueTypeUInt8:
        if (pIO->WriteUInt8Float(m_pSamples, m_nCount)!= m_nCount)
          return false;
        break;
      case icValueTypeUInt16:
        if (pIO->WriteUInt16Float(m_pSamples, m_nCount)!= m_nCount)
          return false;
        break;
      case icValueTypeFloat16:
        if (pIO->WriteFloat16Float(m_pSamples, m_nCount)!= m_nCount)
          return false;
        break;
      case icValueTypeFloat32:
        if (pIO->WriteFloat32Float(m_pSamples, m_nCount)!= m_nCount)
          return false;
        break;
      default:
        return false;
    }
  }

  return true;
}

/**
******************************************************************************
* Name: CIccSingleSampledCurve::Begin
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
bool CIccSingleSampledCurve::Begin(icElemInterp /* nInterp */, CIccTagMultiProcessElement * /* pMPE */)
{
  if (m_nCount<2)
    return false;

  // m_firstEntry and m_lastEntry come straight off the wire (Read() reads them
  // with ReadFloat32Float, and the XML parser with atof), so either can be NaN
  // or an infinity. NaN == 0.0 is false, so a NaN span used to pass the test
  // below and reach Apply(), where it made the cast to a sample index undefined
  // (#2324). isfinite() on the span covers both endpoints at once: a difference
  // is finite only when both operands are finite and it does not overflow.
  m_range = m_lastEntry - m_firstEntry;
  if (!std::isfinite(m_range) || m_range == 0.0)
    return false;
  m_last = (icFloatNumber)(m_nCount - 1);
  if (m_last == 0)
    return false;
  icFloatNumber stepSize = m_range / m_last;
  if (stepSize == 0)
    return false;

  switch(m_extensionType) {
    case icClipSingleSampledCurve:
      m_loSlope=0.0;
      m_loIntercept = m_pSamples[0];

      m_hiSlope=0.0;
      m_hiIntercept = m_pSamples[m_nCount-1];
      break;

    case icExtendSingleSampledCurve:
      m_loSlope = (m_pSamples[1]-m_pSamples[0])/stepSize;
      m_loIntercept = m_pSamples[0] - m_loSlope*m_firstEntry;

      m_hiSlope = (m_pSamples[m_nCount-1] - m_pSamples[m_nCount-2])/stepSize;
      m_hiIntercept = m_pSamples[m_nCount-1] - m_hiSlope*m_lastEntry;
      break;

    default:
      return false;
  }

  return true;
}

/**
******************************************************************************
* Name: CIccSingleSampledCurve::Apply
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
icFloatNumber CIccSingleSampledCurve::Apply(icFloatNumber v) const
{
  if (std::isnan(v))
    return 0.0;
  if (std::isinf(v)) {
    if (v < 0.0)
      return 0.0;
    else
      return 1.0;
  }
  if (v<m_firstEntry) {
    return m_loSlope * v + m_loIntercept;
  }
  else if (v>m_lastEntry) {
    return m_hiSlope * v + m_hiIntercept;
  }

  // No isfinite guard: v is non-NaN and inside [m_firstEntry, m_lastEntry] on
  // this path, and Begin() refuses a zero or non-finite m_range and a zero
  // m_last, so (v-m_firstEntry) lies in [0, m_range] and pos in [0, m_last].
  icFloatNumber pos = (v-m_firstEntry)/m_range * m_last;
  if (pos<0.0f)
    pos=0.0f;
  else if (pos>m_last)
    pos=m_last;

  icUInt32Number index = static_cast<icUInt32Number>(pos);
  icFloatNumber remainder = pos - (icFloatNumber)index;

  if (remainder==0.0)
    return m_pSamples[index];

  return (icFloatNumber)((1.0-remainder)*m_pSamples[index] + remainder*m_pSamples[index+1]);
}

/**
******************************************************************************
* Name: CIccSingleSampledCurve::Validate
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
icValidateStatus CIccSingleSampledCurve::Validate(std::string sigPath, std::string &sReport, const CIccTagMultiProcessElement* /* pMPE =NULL*/, const CIccProfile * /* pProfile =NULL*/) const
{
  CIccInfo Info;
  std::string sSigPathName = Info.GetSigPathName(sigPath);

  icValidateStatus rv = icValidateOK;
  if (m_nReserved) {
    sReport += icMsgValidateWarning;
    sReport += sSigPathName;
    sReport += " single sampled curve has non zero reserved data.\n";
    rv = icValidateWarning;
  }

  if (m_extensionType > icMaxSingleSampledCurveType) {
    sReport += icMsgValidateCriticalError;
    sReport += sSigPathName;
    sReport += " single sampled curve has unknown extension type\n";
    rv = icMaxStatus(rv, icValidateCriticalError);
  }

  if (m_storageType > icMaxValueType) {
    sReport += icMsgValidateCriticalError;
    sReport += sSigPathName;
    sReport += " single sampled curve uses unknown value type\n";
    rv = icMaxStatus(rv, icValidateCriticalError);
  }

  if (m_nCount<2) {
    sReport += icMsgValidateCriticalError;
    sReport += sSigPathName;
    sReport += " single sampled curve has too few sample points.\n";
    rv = icMaxStatus(rv, icValidateCriticalError);
  }
  
  // The non-finite case is tested first and separately: NaN <= 0.0 is false, so
  // the range test below reported a NaN domain as valid even though Begin() now
  // refuses it (#2324). Leaving it out would have this validator call a profile
  // clean that the CMM will not apply.
  if (!std::isfinite(m_lastEntry-m_firstEntry)) {
    sReport += icMsgValidateWarning;
    sReport += sSigPathName;
    sReport += " single sampled curve has a non-finite sample range.\r\n";
    rv = icMaxStatus(rv, icValidateWarning);
  }
  else if (m_lastEntry-m_firstEntry <= 0.0) {
    sReport += icMsgValidateWarning;
    sReport += sSigPathName;
    sReport += " single sampled curve has an invalid sample range.\r\n";
    rv = icMaxStatus(rv, icValidateWarning);
  }

  return rv;
}


/**
******************************************************************************
* Name: CIccSampledCalculatorCurve::CIccSampledCalculatorCurve
*
* Purpose:
*
* Args:
*
* Return:
******************************************************************************/
CIccSampledCalculatorCurve::CIccSampledCalculatorCurve(icFloatNumber first, icFloatNumber last)
{
  m_nReserved = 0;
  m_nReserved2 = 0;

  m_pCalc = 0;

  m_nCount = 0;
  m_pSamples = 0;
  m_nDesiredSize = 0;

  m_storageType = icValueTypeFloat32;
  m_extensionType = icClipSingleSampledCurve;

  if (first < last) {
    m_firstEntry = first;
    m_lastEntry = last;
  }
  else {
    m_firstEntry = last;
    m_lastEntry = first;
  }

  m_range = m_lastEntry - m_firstEntry;
  m_last = 0;

  m_loIntercept = 0;
  m_loSlope = 0;
  m_hiIntercept = 1.0;
  m_hiSlope = 0;
}

/**
******************************************************************************
* Name: CIccSampledCalculatorCurve::CIccSampledCalculatorCurve
*
* Purpose:
*
* Args:
*
* Return:
******************************************************************************/
CIccSampledCalculatorCurve::CIccSampledCalculatorCurve(const CIccSampledCalculatorCurve &curve)
{
  m_nReserved = curve.m_nReserved;
  m_nReserved2 = curve.m_nReserved2;

  m_nCount = curve.m_nCount;

  m_storageType = curve.m_storageType;
  m_extensionType = curve.m_extensionType;

  m_nDesiredSize = curve.m_nDesiredSize;

  if (curve.m_pCalc) {
    m_pCalc = curve.m_pCalc->NewCopy();
    m_pCalc->SetParentObject(this);
  }
  else
    m_pCalc = NULL;

  if (m_nCount) {
    m_pSamples = (icFloatNumber*)malloc(m_nCount * sizeof(icFloatNumber));
    if (m_pSamples)
      memcpy(m_pSamples, curve.m_pSamples, m_nCount * sizeof(icFloatNumber));
    else
      m_nCount = 0;
  }
  else {
    m_pSamples = NULL;
  }

  m_firstEntry = curve.m_firstEntry;
  m_lastEntry = curve.m_lastEntry;
  m_range = m_lastEntry - m_firstEntry;
  m_last = curve.m_last;

  m_loIntercept = curve.m_loIntercept;
  m_loSlope = curve.m_loSlope;
  m_hiIntercept = curve.m_hiIntercept;
  m_hiSlope = curve.m_hiSlope;
}

/**
******************************************************************************
* Name: &CIccSampledCalculatorCurve::operator=
*
* Purpose:
*
* Args:
*
* Return:
******************************************************************************/
CIccSampledCalculatorCurve &CIccSampledCalculatorCurve::operator=(const CIccSampledCalculatorCurve &curve)
{
  if (this == &curve)   // safety
    return (*this);

  if (m_pCalc) {
    m_pCalc->SetParentObject(nullptr);
    delete m_pCalc;
  }

  free(m_pSamples);

  m_nReserved = curve.m_nReserved;
  m_nReserved2 = curve.m_nReserved2;

  m_nCount = curve.m_nCount;

  m_nDesiredSize = curve.m_nDesiredSize;

  m_storageType = curve.m_storageType;
  m_extensionType = curve.m_extensionType;

  if (curve.m_pCalc) {
    m_pCalc = curve.m_pCalc->NewCopy();
    m_pCalc->SetParentObject(this);
  }
  else
    m_pCalc = NULL;

  if (m_nCount) {
    m_pSamples = (icFloatNumber*)malloc(m_nCount * sizeof(icFloatNumber));
    if (m_pSamples)
      memcpy(m_pSamples, curve.m_pSamples, m_nCount * sizeof(icFloatNumber));
    else
      m_nCount = 0;
  }
  else {
    m_pSamples = NULL;
  }

  m_firstEntry = curve.m_firstEntry;
  m_lastEntry = curve.m_lastEntry;
  m_range = m_lastEntry - m_firstEntry;
  m_last = curve.m_last;

  m_loIntercept = curve.m_loIntercept;
  m_loSlope = curve.m_loSlope;
  m_hiIntercept = curve.m_hiIntercept;
  m_hiSlope = curve.m_hiSlope;
  return (*this);
}

/**
******************************************************************************
* Name: CIccSampledCalculatorCurve::~CIccSampledCalculatorCurve
*
* Purpose:
*
* Args:
*
* Return:
******************************************************************************/
CIccSampledCalculatorCurve::~CIccSampledCalculatorCurve()
{
  free(m_pSamples);

  if (m_pCalc) {
    m_pCalc->SetParentObject(nullptr);
    delete m_pCalc;
  }
}

/**
******************************************************************************
* Name: CIccSampledCalculatorCurve::SetRange
*
* Purpose:
*  Sets range of sampled lookup table.
*
* Args:
*  first = first entry input position
*  last = last entry input position
******************************************************************************/
void CIccSampledCalculatorCurve::SetRange(icFloatNumber first/* =0.0f */, icFloatNumber last/* =1.0f */)
{
  if (first < last) {
    m_firstEntry = first;
    m_lastEntry = last;
  }
  else {
    m_firstEntry = last;
    m_lastEntry = first;
  }
}


/**
******************************************************************************
* Name: CIccSampledCalculatorCurve::SetExtensionType
*
* Purpose:
*  Sets extension type of the single sampled curve
*
* Args:
*  nExtensionType is type of extension to use
*
* Return:
*  true if valid extension type, false otherwise
******************************************************************************/
bool CIccSampledCalculatorCurve::SetExtensionType(icUInt16Number nExtensionType)
{
  m_extensionType = nExtensionType;

  switch (nExtensionType) {
  case icClipSingleSampledCurve:
  case icExtendSingleSampledCurve:
    return true;
  }
  return false;
}


/**
******************************************************************************
* Name: CIccSampledCalculatorCurve::SetCalculator
* Purpose:
*  Sets calculator associated with the curve
*
* Args:
*  nSize = desired number of elements in lut (must be >= 2).
*
*
* Return:
*  true if calculator element is valid for curve, false otherwise
******************************************************************************/
bool CIccSampledCalculatorCurve::SetCalculator(CIccMpeCalculator *pCalc)
{
  // Reinstalling the calculator this curve already owns is a no-op.  Releasing
  // it first would free the object that SetParentObject() below then writes
  // through, and leave m_pCalc dangling for the destructor to free a second
  // time.  Unlike the setters fixed in #2630 and #2634 there is no public
  // getter, but m_pCalc is protected and both front ends derive from this
  // curve, so SetCalculator(m_pCalc) is reachable from a subclass.  The
  // parent link is the only thing this function establishes, and freeing the
  // object that holds it cannot re-establish it.
  if (m_pCalc == pCalc)
    return true;

  if (m_pCalc) {
    m_pCalc->SetParentObject(nullptr);
    delete m_pCalc;
  }

  m_pCalc = pCalc;
  if (pCalc)
    pCalc->SetParentObject(this);

  return true;
}


/**
******************************************************************************
* Name: CIccSampledCalculatorCurve::SetRecommendedSize
*
* Purpose:
*  Sets size of sampled lookup table.  Previous data (if exists) is lost.
*
* Args:
*  nSize = desired number of elements in lut (must be >= 2).
*
* Return:
*  true if amount is valid.
******************************************************************************/
bool CIccSampledCalculatorCurve::SetRecommendedSize(icUInt32Number nSize)
{
  if (nSize < 2) {
    return false;
  }

  m_nDesiredSize = nSize;

  return true;
}


/**
******************************************************************************
* Name: CIccSampledCalculatorCurve::SetSize
*
* Purpose:
*  Sets size of sampled lookup table.  Previous data (if exists) is lost.
*
* Args:
*  nCount = number of elements in lut (must be >= 2).
*  bZeroAlloc = flag to decide if memory should be set to zero.
*
* Return:
*  true if allocation successful.
******************************************************************************/
bool CIccSampledCalculatorCurve::SetSize(icUInt32Number nCount, bool bZeroAlloc/*=true*/)
{
  free(m_pSamples);
  m_pSamples = NULL;
    
  if (nCount<2) {
    m_nCount = nCount;
    return nCount == 0;
  }

  if (bZeroAlloc)
    m_pSamples = (icFloatNumber*)calloc(nCount, sizeof(icFloatNumber));
  else
    m_pSamples = (icFloatNumber*)malloc(nCount * sizeof(icFloatNumber));

  if (m_pSamples)
    m_nCount = nCount;
  else
    m_nCount = 0;

  return (m_pSamples != NULL);
}

/**
******************************************************************************
* Name: CIccSampledCalculatorCurve::Describe
*
* Purpose:
*
* Args:
*
* Return:
******************************************************************************/
void CIccSampledCalculatorCurve::Describe(std::string &sDescription, int nVerboseness/*=*100*/)
{
  const size_t bufSize = 128;
  icChar buf[bufSize];

  if (!m_pCalc) {
    sDescription += "Empty Sampled Calculator Curve [";
    snprintf(buf, bufSize, "%.8f, ", m_firstEntry);
    sDescription += buf;

    snprintf(buf, bufSize, "%.8f,", m_lastEntry);
    sDescription += buf;

    snprintf(buf, bufSize, "%u", (unsigned int)m_nDesiredSize);
    sDescription += buf;

    snprintf(buf, bufSize, "]\r\n");
    sDescription += buf;
  }
  else {
    sDescription += "Sampled Calculator Curve [";

    snprintf(buf, bufSize, "%.8f, ", m_firstEntry);
    sDescription += buf;

    snprintf(buf, bufSize, "%.8f,", m_lastEntry);
    sDescription += buf;

    snprintf(buf, bufSize, "%u", (unsigned int)m_nDesiredSize);
    sDescription += buf;

    snprintf(buf, bufSize, "]\r\n");
    sDescription += buf;

    switch (m_extensionType) {
    case icClipSingleSampledCurve:
      sDescription += "Clip End Points\n";
      break;
    case icExtendSingleSampledCurve:
      sDescription += "Extend End Points\n";
      break;
    default:
      sDescription += "Unknown extension handling\n";
      break;
    }
    m_pCalc->Describe(sDescription, nVerboseness);
  }
  sDescription += "\r\n";
}

/**
******************************************************************************
* Name: CIccSampledCalculatorCurve::Read
*
* Purpose:
*
* Args:
*
* Return:
******************************************************************************/
bool CIccSampledCalculatorCurve::Read(icUInt32Number size, CIccIO *pIO)
{
  icCurveElemSignature sig;

  icUInt32Number headerSize = sizeof(icTagTypeSignature) +
    sizeof(icUInt32Number) +
    sizeof(icUInt32Number) +
    sizeof(icFloat32Number) +
    sizeof(icFloat32Number) +
    sizeof(icUInt16Number) +
    sizeof(icUInt16Number);

  if (headerSize >= size)
    return false;

  if (!pIO) {
    return false;
  }

  if (!pIO->Read32(&sig) || sig != GetType())
    return false;

  if (!pIO->Read32(&m_nReserved))
    return false;

  if (!pIO->Read32(&m_nDesiredSize))
    return false;

  if (!pIO->ReadFloat32Float(&m_firstEntry))
    return false;

  if (!pIO->ReadFloat32Float(&m_lastEntry))
    return false;

  if (!pIO->Read16(&m_extensionType))
    return false;

  if (!pIO->Read16(&m_nReserved2))
    return false;

  if (!SetCalculator((CIccMpeCalculator*)CIccMultiProcessElement::Create(icSigCalculatorElemType)) || !m_pCalc)
    return false;

  if (!m_pCalc->Read(size - headerSize, pIO))
    return false;

  return true;
}

/**
******************************************************************************
* Name: CIccSampledCalculatorCurve::Write
*
* Purpose:
*
* Args:
*
* Return:
******************************************************************************/
bool CIccSampledCalculatorCurve::Write(CIccIO *pIO)
{
  icCurveElemSignature sig = GetType();

  if (!pIO)
    return false;

  if (!pIO->Write32(&sig))
    return false;

  if (!pIO->Write32(&m_nReserved))
    return false;

  if (!pIO->Write32(&m_nDesiredSize))
    return false;

  if (!pIO->WriteFloat32Float(&m_firstEntry))
    return false;

  if (!pIO->WriteFloat32Float(&m_lastEntry))
    return false;

  if (!pIO->Write16(&m_extensionType))
    return false;

  if (!pIO->Write16(&m_nReserved2))
    return false;

  if (m_pCalc && m_pCalc->Write(pIO)) {
    return true;
  }

  return false;
}

/**
******************************************************************************
* Name: CIccSampledCalculatorCurve::Begin
*
* Purpose:
*
* Args:
*
* Return:
******************************************************************************/
bool CIccSampledCalculatorCurve::Begin(icElemInterp nInterp, CIccTagMultiProcessElement *pMPE)
{
  if (m_nDesiredSize < 2 || !m_pCalc || !m_pCalc->Begin(nInterp, pMPE))
    return false;
  
  // if these fail, then we would overrun the src and dest stack variables below
  if (m_pCalc->NumOutputChannels() != 1 || m_pCalc->NumInputChannels() != 1)
    return false;
  
  icUInt32Number nSize = m_nDesiredSize;
  if (nSize < 2)
    nSize = 2;
  if (nSize > ICC_MAXCALCCURVESIZE)
    nSize = ICC_MAXCALCCURVESIZE;

  SetSize(nSize);

  // Same wire-supplied endpoints as CIccSingleSampledCurve::Begin, and the same
  // NaN-slips-past-== 0.0 hole (#2324). This bounds the src values the sample
  // loop below feeds to the calculator; it says nothing about what comes back,
  // since a calculator can return non-finite for finite input (an explicit
  // divide by zero, say), so the sample table itself carries no such guarantee.
  m_range = m_lastEntry - m_firstEntry;
  if (!std::isfinite(m_range) || m_range == 0.0)
    return false;
  m_last = (icFloatNumber)(m_nCount - 1);
  if (m_last == 0)
    return false;
  icFloatNumber stepSize = m_range / m_last;
  if (stepSize == 0)
    return false;

  // The tag's limit does not see the calculator of a curve, which is applied only here.
  if (m_pCalc->GetApplyTemps() > MAX_CALC_APPLY_TEMPS)
    return false;

  //Use calculator element to populate lookup table
  CIccApplyMpe *pApply = m_pCalc->GetNewApply(NULL);
  if (!pApply)
    return false;
  for (icUInt32Number i = 0; i < m_nCount; i++) {
    icFloatNumber src, dst;
    src = (icFloatNumber)i / m_last * m_range + m_firstEntry;

    m_pCalc->Apply(pApply, &dst, &src);     // m_pCalc must be 1 input, 1 output!
    m_pSamples[i] = dst;
  }

  delete pApply;

  switch (m_extensionType) {
  case icClipSingleSampledCurve:
    m_loSlope = 0.0;
    m_loIntercept = m_pSamples[0];

    m_hiSlope = 0.0;
    m_hiIntercept = m_pSamples[m_nCount - 1];
    break;

  case icExtendSingleSampledCurve:
    m_loSlope = (m_pSamples[1] - m_pSamples[0]) / stepSize;
    m_loIntercept = m_pSamples[0] - m_loSlope*m_firstEntry;

    m_hiSlope = (m_pSamples[m_nCount - 1] - m_pSamples[m_nCount - 2]) / stepSize;
    m_hiIntercept = m_pSamples[m_nCount - 1] - m_hiSlope*m_lastEntry;
    break;

  default:
    return false;
  }

  return true;
}

/**
******************************************************************************
* Name: CIccSampledCalculatorCurve::Apply
*
* Purpose:
*
* Args:
*
* Return:
******************************************************************************/
icFloatNumber CIccSampledCalculatorCurve::Apply(icFloatNumber v) const
{
  if (!std::isfinite(v))
    v=m_firstEntry;

  if (v < m_firstEntry) {
    return m_loSlope * v + m_loIntercept;;
  }
  else if (v > m_lastEntry) {
    return m_hiSlope * v + m_hiIntercept;
  }

  // No isfinite guard: same argument as CIccSingleSampledCurve::Apply -- v is
  // forced finite above, is inside the sampled range here, and Begin() refuses a
  // zero or non-finite range.
  icFloatNumber pos = (v - m_firstEntry) / m_range * m_last;
  if (pos<0.0f)
    pos=0.0f;
  else if (pos>m_last)
    pos=m_last;

  icUInt32Number index = static_cast<icUInt32Number>(pos);
  icFloatNumber remainder = pos - (icFloatNumber)index;

  if (remainder == 0.0)
    return m_pSamples[index];

  return (icFloatNumber)((1.0 - remainder)*m_pSamples[index] + remainder*m_pSamples[index + 1]);
}

/**
******************************************************************************
* Name: CIccSampledCalculatorCurve::Validate
*
* Purpose:
*
* Args:
*
* Return:
******************************************************************************/
icValidateStatus CIccSampledCalculatorCurve::Validate(std::string sigPath, std::string &sReport, const CIccTagMultiProcessElement* pMPE/*=NULL*/, const CIccProfile *pProfile/*=NULL*/) const
{
  CIccInfo Info;
  std::string sSigPathName = Info.GetSigPathName(sigPath);

  icValidateStatus rv = icValidateOK;
  if (m_nReserved || m_nReserved2) {
    sReport += icMsgValidateWarning;
    sReport += sSigPathName;
    sReport += " sampled calculator curve has non zero reserved data.\r\n";
    rv = icValidateWarning;
  }

  if (m_extensionType > icMaxSingleSampledCurveType) {
    sReport += icMsgValidateCriticalError;
    sReport += sSigPathName;
    sReport += " sampled calculator curve has unknown extension type\r\n";
    rv = icMaxStatus(rv, icValidateCriticalError);
  }

  if (m_nDesiredSize < 2) {
    sReport += icMsgValidateWarning;
    sReport += sSigPathName;
    sReport += " sampled calculator curve has too few desired sample points.\r\n";
    rv = icMaxStatus(rv, icValidateWarning);
  }

  // Same NaN blind spot as CIccSingleSampledCurve::Validate, same reason (#2324).
  if (!std::isfinite(m_lastEntry - m_firstEntry)) {
    sReport += icMsgValidateWarning;
    sReport += sSigPathName;
    sReport += " sampled calculator curve has a non-finite sample range.\n";
    rv = icMaxStatus(rv, icValidateWarning);
  }
  else if (m_lastEntry - m_firstEntry <= 0.0) {
    sReport += icMsgValidateWarning;
    sReport += sSigPathName;
    sReport += " sampled calculator curve has an invalid sample range.\n";
    rv = icMaxStatus(rv, icValidateWarning);
  }

  if (pProfile && pProfile->m_Header.version < icVersionNumberV5) {
    sReport += icMsgValidateWarning;
    sReport += sSigPathName;
    sReport += " sampled calculator curve is not supported by version of profile.\n";
    rv = icMaxStatus(rv, icValidateWarning);
  }

  if (!m_pCalc) {
    sReport += icMsgValidateCriticalError;
    sReport += sSigPathName;
    sReport += " sampled calculator curve has no calculator element\r\n";
    rv = icMaxStatus(rv, icValidateCriticalError);
  }
  else {
    icValidateStatus stat = m_pCalc->Validate(sSigPathName, sReport, pMPE, pProfile);

    rv = icMaxStatus(rv, stat);
  }
 
  return rv;
}


/**
 ******************************************************************************
 * Name: CIccCurveSegment::Create
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccCurveSegment* CIccCurveSegment::Create(icCurveSegSignature sig, icFloatNumber start, icFloatNumber end)
{
  switch(sig) {
  case icSigFormulaCurveSeg:
    return new (std::nothrow) CIccFormulaCurveSegment(start, end);
  case icSigSampledCurveSeg:
    return new (std::nothrow) CIccSampledCurveSegment(start, end);
  default:
    return NULL;
  }

}

/**
 ******************************************************************************
 * Name: CIccSegmentedCurve::CIccSegmentedCurve
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccSegmentedCurve::CIccSegmentedCurve()
{
  m_list = new CIccCurveSegmentList();
  m_nReserved1 = 0;
  m_nReserved2 = 0;

}


/**
 ******************************************************************************
 * Name: CIccSegmentedCurve::CIccSegmentedCurve
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccSegmentedCurve::CIccSegmentedCurve(const CIccSegmentedCurve &curve)
{
  CIccCurveSegmentList::iterator i;

  m_list = new CIccCurveSegmentList();

  for (i=curve.m_list->begin(); i!=curve.m_list->end(); i++) {
    m_list->push_back((*i)->NewCopy());
  }
  m_nReserved1 = curve.m_nReserved1;
  m_nReserved2 = curve.m_nReserved2;
}


/**
 ******************************************************************************
 * Name: &CIccSegmentedCurve::operator=
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccSegmentedCurve &CIccSegmentedCurve::operator=(const CIccSegmentedCurve &curve)
{
  Reset();

  CIccCurveSegmentList::iterator i;

  for (i=curve.m_list->begin(); i!=curve.m_list->end(); i++) {
    m_list->push_back((*i)->NewCopy());
  }
  m_nReserved1 = curve.m_nReserved1;
  m_nReserved2 = curve.m_nReserved2;

  return (*this);
}


/**
 ******************************************************************************
 * Name: CIccSegmentedCurve::~CIccSegmentedCurve
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccSegmentedCurve::~CIccSegmentedCurve()
{
  Reset();
  delete m_list;
}


/**
 ******************************************************************************
 * Name: CIccSegmentedCurve::Describe
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
void CIccSegmentedCurve::Describe(std::string &sDescription, int nVerboseness)
{
  CIccCurveSegmentList::iterator i;

  sDescription += "BEGIN_CURVE\n";
  for (i=m_list->begin(); i!=m_list->end(); i++) {
    (*i)->Describe(sDescription, nVerboseness);
  }
}



/**
 ******************************************************************************
 * Name: CIccSegmentedCurve::Read
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
bool CIccSegmentedCurve::Read(icUInt32Number size, CIccIO *pIO)
{
  icCurveElemSignature sig;

  size_t startPos = pIO->Tell();
  
  size_t headerSize = sizeof(icCurveElemSignature) + 
    sizeof(icUInt32Number) + 
    sizeof(icUInt16Number) + 
    sizeof(icUInt16Number);

  if (headerSize > size)
    return false;

  if (!pIO) {
    return false;
  }

  if (!pIO->Read32(&sig))
    return false;

  if (sig!=GetType())
    return false;

  if (!pIO->Read32(&m_nReserved1))
    return false;

  icUInt16Number nSegments;

  if (!pIO->Read16(&nSegments))
    return false;

  if (!pIO->Read16(&m_nReserved2))
    return false;

  Reset();

  size_t pos = (size_t)pIO->Tell();
  icCurveSegSignature segSig;
  CIccCurveSegment *pSeg;

  if (nSegments==1) {
    if (sizeof(segSig) > size - headerSize)
      return false;

    if (!pIO->Read32(&segSig))
      return false;
    pSeg = CIccCurveSegment::Create(segSig, icMinFloat32Number, icMaxFloat32Number);
    if (!pSeg)
      return false;

    pIO->Seek(pos, icSeekSet);

    if (pos < startPos || (icUInt32Number)(pos-startPos) > size || !pSeg->Read(size-(icUInt32Number)(pos-startPos), pIO)) {
      delete pSeg;
      return false;
    }

    m_list->push_back(pSeg);
  }
  else if (nSegments) {
    if (nSegments > size - headerSize)
      return false;

    icFloatNumber *breakpoints=(icFloatNumber*)calloc(nSegments-1, sizeof(icFloatNumber));

    if (!breakpoints)
      return false;

    size_t segmentsRead = nSegments-1;
    if (pIO->ReadFloat32Float(breakpoints, segmentsRead)!=segmentsRead) {
      free(breakpoints);
      return false;
    }

    int i;
    for (i=0; i<nSegments; i++) {
      pos = pIO->Tell();
      if (!pIO->Read32(&segSig)) {
        free(breakpoints);
        return false;
      }
      if ((size_t)pIO->Seek(pos, icSeekSet) != pos)
        return false;

      if (!i)
        pSeg = CIccCurveSegment::Create(segSig, icMinFloat32Number, breakpoints[i]);
      else if (i==nSegments-1) 
        pSeg = CIccCurveSegment::Create(segSig, breakpoints[i-1], icMaxFloat32Number);
      else
        pSeg = CIccCurveSegment::Create(segSig, breakpoints[i-1], breakpoints[i]);
      
      if (!pSeg) {
        free(breakpoints);
        return false;
      }

      if (pos < startPos || (icUInt32Number)(pos-startPos) > size || !pSeg->Read(size-(icUInt32Number)(pos-startPos), pIO)) {
        delete pSeg;
        free(breakpoints);
        return false;
      }

      m_list->push_back(pSeg);
    }

    free(breakpoints);
  }

  return true;
}


/**
 ******************************************************************************
 * Name: CIccSegmentedCurve::Write
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
bool CIccSegmentedCurve::Write(CIccIO *pIO)
{
  icCurveElemSignature sig = GetType();

  if (!pIO || m_list->size() > (std::numeric_limits<icUInt16Number>::max)())
    return false;

  if (!pIO->Write32(&sig))
    return false;

  if (!pIO->Write32(&m_nReserved1))
    return false;

  icUInt16Number nSegments = (icUInt16Number)m_list->size();

  if (!pIO->Write16(&nSegments))
    return false;

  if (!pIO->Write16(&m_nReserved2))
    return false;

  CIccCurveSegmentList::iterator i;
  if (nSegments>1) {
    icFloatNumber breakpoint;
    
    i=m_list->begin();
    for (i++; i!=m_list->end(); i++) {
      breakpoint = (*i)->StartPoint();
      if (!pIO->WriteFloat32Float(&breakpoint))
        return false;
    }
  }
  for (i=m_list->begin(); i!=m_list->end(); i++) {
    if (!(*i)->Write(pIO))
      return false;
  }
  
  return true;
}


/**
 ******************************************************************************
 * Name: CIccSegmentedCurve::Reset
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
void CIccSegmentedCurve::Reset()
{
  CIccCurveSegmentList::iterator i;

  for (i=m_list->begin(); i!=m_list->end(); i++) {
    delete (*i);
  }
  m_list->clear();
}


/**
 ******************************************************************************
 * Name: CIccSegmentedCurve::Insert
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
bool CIccSegmentedCurve::Insert(CIccCurveSegment *pCurveSegment)
{
  CIccCurveSegmentList::reverse_iterator last = m_list->rbegin();

  if (last!=m_list->rend()) {
    if (pCurveSegment->StartPoint() == (*last)->EndPoint()) {
      m_list->push_back(pCurveSegment);
      return true;
    }
  }
  else {
    m_list->push_back(pCurveSegment);
    return true;
  }

  return false;
}


/**
 ******************************************************************************
 * Name: CIccSegmentedCurve::Begin
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
bool CIccSegmentedCurve::Begin(icElemInterp /* nInterp */, CIccTagMultiProcessElement * /* pMPE */)
{
  if (m_list->size()==0)
    return false;

 CIccCurveSegmentList::iterator i;
 CIccCurveSegment *pLast = NULL;

  for (i=m_list->begin(); i!=m_list->end(); i++) {
    if (!(*i)->Begin(pLast))
      return false;
    pLast = *i;
  }

  return true;
}


/**
 ******************************************************************************
 * Name: CIccSegmentedCurve::Apply
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
icFloatNumber CIccSegmentedCurve::Apply(icFloatNumber v) const
{
 CIccCurveSegmentList::iterator i;

  for (i=m_list->begin(); i!=m_list->end(); i++) {
    if (v <= (*i)->EndPoint())
      return (*i)->Apply(v);
  }
  return v;
}

/**
 ******************************************************************************
 * Name: CIccSegmentedCurve::Validate
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
icValidateStatus CIccSegmentedCurve::Validate(std::string sigPath, std::string &sReport, const CIccTagMultiProcessElement* pMPE/*=NULL*/, const CIccProfile *pProfile/*=NULL*/) const
{
  CIccInfo Info;
  std::string sSigPathName = Info.GetSigPathName(sigPath);

  icValidateStatus rv = icValidateOK;
  if (m_nReserved1 || m_nReserved2) {
    sReport += icMsgValidateWarning;
    sReport += sSigPathName;
    sReport += " Segmented curve has non zero reserved data.\n";
    rv = icValidateWarning;
  }

  if (m_list->size()==0) {
    sReport += icMsgValidateCriticalError;
    sReport += sSigPathName;
    sReport += " Has Empty CurveSegment!\n";
    return icMaxStatus(rv, icValidateCriticalError);
  }

  CIccCurveSegmentList::iterator i;

  for (i=m_list->begin(); i!=m_list->end(); i++) {
    rv = icMaxStatus(rv, (*i)->Validate(sigPath+icGetSigPath(GetType()), sReport, pMPE, pProfile));
  }

  return rv;
}


/**
 ******************************************************************************
 * Name: CIccCurveSetCurve::Create
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccCurveSetCurve* CIccCurveSetCurve::Create(icCurveElemSignature sig)
{
  switch (sig) {
  case icSigSegmentedCurve:
    return new (std::nothrow) CIccSegmentedCurve();
  case icSigSingleSampledCurve:
    return new (std::nothrow) CIccSingleSampledCurve();
  case icSigSampledCalculatorCurve:
    return new (std::nothrow) CIccSampledCalculatorCurve();
  default:
    return NULL;
  }
}

/**
 ******************************************************************************
 * Name: CIccMpeCurveSet::CIccMpeCurveSet
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccMpeCurveSet::CIccMpeCurveSet(int nSize/*=0*/)
{
  m_nReserved = 0;
  if (nSize) {
    m_nInputChannels = m_nOutputChannels = nSize;
    m_curve = (icCurveSetCurvePtr*)calloc(nSize, sizeof(icCurveSetCurvePtr));
    m_position = (icPositionNumber*)calloc(nSize, sizeof(icPositionNumber));
    if (!m_curve || !m_position) {
      m_nInputChannels = m_nOutputChannels = 0;
    }
  }
  else {
    m_nInputChannels = m_nOutputChannels = 0;
    m_curve = NULL;
    m_position = NULL;
  }
}

typedef std::map<icCurveSetCurvePtr, icCurveSetCurvePtr> icCurveMap;

/**
 ******************************************************************************
 * Name: CIccMpeCurveSet::CIccMpeCurveSet
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccMpeCurveSet::CIccMpeCurveSet(const CIccMpeCurveSet &curveSet)
{
  m_nReserved = curveSet.m_nReserved;

  if (curveSet.m_nInputChannels) {
    int i;

    m_nInputChannels = m_nOutputChannels = curveSet.m_nInputChannels;
    m_curve = (icCurveSetCurvePtr*)calloc(m_nInputChannels, sizeof(icCurveSetCurvePtr));
    m_position = (icPositionNumber*)calloc(m_nInputChannels, sizeof(icPositionNumber));
    if (!m_curve || !m_position) {
      m_nInputChannels = m_nOutputChannels = 0;
      return;
    }

    icCurveMap map;
    for (i=0; i<m_nInputChannels; i++) {
      CIccCurveSetCurve *ptr = curveSet.m_curve[i];
      if (ptr) {
        if (!map[ptr]) {
          m_curve[i] = ptr->NewCopy();
          map[ptr] = m_curve[i];
        }
        else
          m_curve[i] = map[ptr];
      }
    }
  }
  else {
    m_nInputChannels = m_nOutputChannels = 0;
    m_curve = NULL;
    m_position = NULL;
  }
}

/**
 ******************************************************************************
 * Name: &CIccMpeCurveSet::operator=
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccMpeCurveSet &CIccMpeCurveSet::operator=(const CIccMpeCurveSet &curveSet)
{
  m_nReserved = curveSet.m_nReserved;

  free(m_curve);

  if (curveSet.m_nInputChannels) {
    int i;

    m_nInputChannels = m_nOutputChannels = curveSet.m_nInputChannels;
    m_curve = (icCurveSetCurvePtr*)calloc(m_nInputChannels, sizeof(icCurveSetCurvePtr));
    m_position = (icPositionNumber*)calloc(m_nInputChannels, sizeof(icPositionNumber));
    if (!m_curve || !m_position) {
      m_nInputChannels = m_nOutputChannels = 0;
      return *this;
    }

    icCurveMap map;
    for (i=0; i<m_nInputChannels; i++) {
      CIccCurveSetCurve *ptr = curveSet.m_curve[i];
      if (ptr) {
        if (!map[ptr]) {
          m_curve[i] = ptr->NewCopy();
          map[ptr] = m_curve[i];
        }
        else
          m_curve[i] = map[ptr];
      }
    }
  }
  else {
    m_nInputChannels = m_nOutputChannels = 0;
    m_curve = NULL;
    m_position = NULL;
  }

  return *this;
}

/**
 ******************************************************************************
 * Name: CIccMpeCurveSet::~CIccMpeCurveSet
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccMpeCurveSet::~CIccMpeCurveSet()
{
  SetSize(0);
}

/**
 ******************************************************************************
 * Name: CIccMpeCurveSet::SetSize
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
bool CIccMpeCurveSet::SetSize(int nNewSize)
{
  if (m_curve) {
    icCurveMap map;
    int i;

    for (i=0; i<m_nInputChannels; i++) {
      if (!map[m_curve[i]]) {
        map[m_curve[i]] = (CIccCurveSetCurve*)1;
        delete m_curve[i];
      }
    }
    free(m_curve);
    m_curve = NULL;
  }

  free(m_position);
  m_position = NULL;

  if (nNewSize) {
    m_curve = (icCurveSetCurvePtr*)calloc(nNewSize, sizeof(icCurveSetCurvePtr));

    if (!m_curve) {
      m_position = NULL;
      m_nInputChannels = m_nOutputChannels = 0;
      return false;
    }

    m_position = (icPositionNumber*)calloc(nNewSize, sizeof(icPositionNumber));

    if (!m_position) {
      free(m_curve);
      m_curve = NULL;

      m_nInputChannels = m_nOutputChannels = 0;
      return false;
    }
    m_nInputChannels = m_nOutputChannels = nNewSize;
  }
  else {
    m_curve = NULL;
    m_nInputChannels = m_nOutputChannels = 0;
  }

  return true;
}

/**
 ******************************************************************************
 * Name: CIccMpeCurveSet::SetCurve
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
bool CIccMpeCurveSet::SetCurve(int nIndex, icCurveSetCurvePtr newCurve)
{
  if (nIndex < 0 || nIndex >= m_nInputChannels || !m_curve)
    return false;

  // Reinstalling the pointer already owned by this slot is a no-op.  Deleting
  // it before assigning it back would leave the curve set holding a dangling
  // pointer and cause a second delete when the set is destroyed.
  if (m_curve[nIndex] == newCurve)
    return true;

  int i;

  for (i = 0; i < m_nInputChannels; i++)
    if (i != nIndex && m_curve[i] == m_curve[nIndex])
      break;

  if (i == m_nInputChannels)
    delete m_curve[nIndex];

  m_curve[nIndex] = newCurve;
  
  return true;
}


/**
 ******************************************************************************
 * Name: CIccMpeCurveSet::Describe
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
void CIccMpeCurveSet::Describe(std::string &sDescription, int nVerboseness)
{
  if (m_curve) {
    const size_t bufSize = 81;
    icChar buf[bufSize];
    int i;

    snprintf(buf, bufSize, "BEGIN_CURVE_SET %d\n", m_nInputChannels);
    sDescription += buf;

    // A curve can hold a calculator with curve sets of its own, so describing a shared
    // curve for every channel multiplies the text at each level.
    std::map<const CIccCurveSetCurve*, int> first;
    for (i=0; i<m_nInputChannels; i++) {
      snprintf(buf, bufSize, "Curve %d of %d\n", i+1, m_nInputChannels);
      sDescription += buf;
      if (m_curve[i]) {
        const int nFirst = first.emplace(m_curve[i], i+1).first->second;
        if (nFirst <= i) {
          snprintf(buf, bufSize, "Same as Curve %d\n", nFirst);
          sDescription += buf;
        }
        else
          m_curve[i]->Describe(sDescription, nVerboseness);
      }
    }
    sDescription += "END_CURVE_SET\n";
  }
}

typedef std::map<icUInt32Number, CIccCurveSetCurve*> icCurveOffsetMap;
typedef std::map<CIccCurveSetCurve*, icPositionNumber> icCurvePtrMap;

static bool icGetWritePosition(int64_t base, int64_t start, int64_t end, icPositionNumber &position)
{
  const int64_t maxU32 = 0xffffffffLL;

  if (base < 0 || start < base || end <= start)
    return false;
  if (start - base > maxU32 || end - start > maxU32)
    return false;

  position.offset = (icUInt32Number)(start - base);
  position.size = (icUInt32Number)(end - start);
  return true;
}

/**
 ******************************************************************************
 * Name: CIccMpeCurveSet::Read
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
bool CIccMpeCurveSet::Read(icUInt32Number size, CIccIO *pIO)
{
  icElemTypeSignature sig;

  size_t startPos = pIO->Tell();
  
  size_t headerSize = sizeof(icTagTypeSignature) + 
    sizeof(icUInt32Number) + 
    sizeof(icUInt16Number) + 
    sizeof(icUInt16Number);

  if (headerSize > size)
    return false;

  if (!pIO) {
    return false;
  }

  icUInt16Number nInputChannels, nOutputChannels;

  if (!pIO->Read32(&sig))
    return false;

  if (!pIO->Read32(&m_nReserved))
    return false;

  if (!pIO->Read16(&nInputChannels))
    return false;

  if (!pIO->Read16(&nOutputChannels))
    return false;

  if (nInputChannels != nOutputChannels)
    return false;

  if (nInputChannels > size - headerSize || nInputChannels * 2*sizeof(icUInt32Number) > size - headerSize)
    return false;

  if (!SetSize(nInputChannels))
    return false;

  if (m_curve) {
    int i;

    const size_t curveDataStart =
      headerSize + static_cast<size_t>(m_nInputChannels) *
                   2 * sizeof(icUInt32Number);
    if (curveDataStart > size)
      return false;

    for (i=0; i<m_nInputChannels; i++) {
      if (!pIO->Read32(&m_position[i].offset)) {
        return false;
      }
      if (!pIO->Read32(&m_position[i].size)) {
        return false;
      }
      // Curve positions are relative to this curve-set element. Validate the
      // serialized extent before a curve reader uses its size as an allocation
      // bound; this rejects missing, header-overlapping, and truncated curves
      // without imposing an independent profile-size limit.
      if (m_position[i].offset < curveDataStart || !m_position[i].size ||
          m_position[i].size > size ||
          m_position[i].offset > size - m_position[i].size) {
        return false;
      }
    }

    icCurveOffsetMap map;
    icCurveElemSignature curveSig;
    icUInt64Number nCurveBytes = 0;
    for (i=0; i<m_nInputChannels; i++) {
      if (!map[m_position[i].offset]) {
        int64_t pos;
        if (!m_position[i].offset || !m_position[i].size) {
          return false;
        }

        // Curves that overlap read the same bytes again. Count what goes beyond the
        // size of this element, also toward the limit of the profile.
        nCurveBytes += m_position[i].size;
        if (nCurveBytes > size &&
            (!CIccCalcReadBudget::Charge(m_position[i].size) ||
             !CIccTagReadBudget::Charge(m_position[i].size))) {
          return false;
        }

        pos = startPos + m_position[i].offset;
        if (pIO->Seek(pos, icSeekSet) != pos) {
          return false;
        }
        
        if (!pIO->Read32(&curveSig)) {
          return false;
        }
        m_curve[i] = CIccCurveSetCurve::Create(curveSig);

        if (!m_curve[i]) {
          return false;
        }

        if (pIO->Seek(pos, icSeekSet) != pos) {
          return false;
        }
      
        if (!m_curve[i]->Read(m_position[i].size, pIO)) {
          return false;
        }

        map[m_position[i].offset] = m_curve[i];
      }
      else {
        m_curve[i] = map[m_position[i].offset];
      }
    }
    // Each channel is written, also when it shares its curve
    CIccTagReadBudget::AddWork(CIccTagReadBudget::Work(0) * m_nInputChannels);
  }

  return true;
}

/**
 ******************************************************************************
 * Name: CIccMpeCurveSet::Write
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
bool CIccMpeCurveSet::Write(CIccIO *pIO)
{
  icElemTypeSignature sig = GetType();

  if (!pIO)
    return false;

  int64_t elemStart = pIO->Tell();
  if (elemStart < 0)
    return false;

  if (!pIO->Write32(&sig))
    return false;

  if (!pIO->Write32(&m_nReserved))
    return false;

  if (!pIO->Write16(&m_nInputChannels))
    return false;

  if (!pIO->Write16(&m_nInputChannels))
    return false;

  if (m_curve && m_nInputChannels) {
    int i;
    icCurvePtrMap map;
    int64_t start, end;
    icUInt32Number zeros[2] = { 0, 0};
    icPositionNumber position;

    int64_t startTable = pIO->Tell();
    if (startTable < elemStart)
      return false;

    //First write empty position table
    for (i=0; i<m_nInputChannels; i++) {
      if (pIO->Write32(&zeros[0], 2)!=2)
        return false;
    }

    //Now Write curves
    for (i=0; i<m_nInputChannels; i++) {
      if (m_curve[i]) {
        if (map.find(m_curve[i])==map.end()) {
          start = pIO->Tell();
          if (start < elemStart)
            return false;
          if (!m_curve[i]->Write(pIO))
            return false;
          end = pIO->Tell();
          if (!icGetWritePosition(elemStart, start, end, position))
            return false;
          if (!pIO->Align32())
            return false;
          map[m_curve[i]] = position;
        }
        m_position[i] = map[m_curve[i]];
      }
    }
    end = pIO->Tell();
    if (end < startTable)
      return false;
    
    //Back fill position table
    if (pIO->Seek(startTable, icSeekSet)<0)
      return false;
    for (i=0; i<m_nInputChannels; i++) {
      if (!pIO->Write32(&m_position[i].offset))
        return false;
      if (!pIO->Write32(&m_position[i].size))
        return false;
    }

    if (pIO->Seek(end, icSeekSet)<0)
      return false;
  }
  
  return true;
}

/**
 ******************************************************************************
 * Name: CIccMpeCurveSet::Begin
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
bool CIccMpeCurveSet::Begin(icElemInterp nInterp, CIccTagMultiProcessElement *pMPE)
{
  if (!m_curve)
    return false;

  icCurveMap map;

  int i;
  for (i=0; i<m_nInputChannels; i++) {
    if (!m_curve[i])
      return false;

    if (!map[m_curve[i]]) {
      if (!m_curve[i]->Begin(nInterp, pMPE)) {
        return false;
      }
      //ensure that Begin is called only once for each curve
      map[m_curve[i]] = (CIccCurveSetCurve*)1;
    }
  }

  return true;
}

/**
 ******************************************************************************
 * Name: CIccMpeCurveSet::Apply
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
void CIccMpeCurveSet::Apply(CIccApplyMpe * /* pApply */, icFloatNumber *pDestPixel, const icFloatNumber *pSrcPixel) const
{
  int i;
  for (i=0; i<m_nInputChannels; i++) {
    *pDestPixel++ = m_curve[i]->Apply(*pSrcPixel++);
  }
}

/**
 ******************************************************************************
 * Name: CIccMpeCurveSet::Validate
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
icValidateStatus CIccMpeCurveSet::Validate(std::string sigPath, std::string &sReport, const CIccTagMultiProcessElement* pMPE/*=NULL*/, const CIccProfile *pProfile/*=NULL*/) const
{
  std::string mpeSigPath = sigPath + icGetSigPath(GetType());
  icValidateStatus rv = CIccMultiProcessElement::Validate(sigPath, sReport, pMPE, pProfile);

  bool empty=false;
  if (m_curve) {
    int i;
    std::set<const CIccCurveSetCurve*> checked;  // a shared curve needs one check
    for (i=0; !empty && i<m_nInputChannels; i++) {
      if (!m_curve[i]) {
        empty = true;
      }
      else if (checked.insert(m_curve[i]).second) {
        rv = icMaxStatus(rv, m_curve[i]->Validate(mpeSigPath, sReport, pMPE, pProfile));
      }
    }
  }
  else
    empty = true;
  
  if (empty) {
    CIccInfo Info;
    std::string sSigPathName = Info.GetSigPathName(mpeSigPath);

    sReport += icMsgValidateCriticalError;
    sReport += sSigPathName;
    sReport += " -  Has Empty Curve Element(s)!\n";
    return icValidateCriticalError;
  }

  return rv;
}

/**
 ******************************************************************************
 * Name: CIccMpeTintArray::CIccMpeTintArray
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccMpeTintArray::CIccMpeTintArray(int nVectorSize/*=0*/)
{
  m_nReserved = 0;
  m_nInputChannels = 1;
  m_nOutputChannels = nVectorSize;
  m_Array = NULL;
}

typedef std::map<icCurveSetCurvePtr, icCurveSetCurvePtr> icCurveMap;

/**
 ******************************************************************************
 * Name: CIccMpeTintArray::CIccMpeTintArray
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccMpeTintArray::CIccMpeTintArray(const CIccMpeTintArray &tintArray)
{
  m_nReserved = tintArray.m_nReserved;

  m_nInputChannels = tintArray.m_nInputChannels;
  m_nOutputChannels = tintArray.m_nOutputChannels;

  if (tintArray.m_Array) {
    m_Array = (CIccTagNumArray*)tintArray.m_Array->NewCopy();
    m_Array->SetParentObject(this);
  }
  else
    m_Array = NULL;
}

/**
 ******************************************************************************
 * Name: &CIccMpeTintArray::operator=
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccMpeTintArray &CIccMpeTintArray::operator=(const CIccMpeTintArray &tintArray)
{
  if (this == &tintArray)   // safety
    return (*this);

  m_nReserved = tintArray.m_nReserved;

  if (m_Array) {
    m_Array->SetParentObject(nullptr);
    delete m_Array;
  }

  m_nInputChannels = tintArray.m_nInputChannels;
  m_nOutputChannels = tintArray.m_nOutputChannels;

  if (tintArray.m_Array) {
    m_Array = (CIccTagNumArray*)tintArray.m_Array->NewCopy();
    m_Array->SetParentObject(this);
  }
  else {
    // The delete above does not clear m_Array, so without this the member is
    // left dangling whenever the source has no array -- the destructor then
    // writes through it in SetParentObject().  Measured as a use-after-free.
    m_Array = NULL;
  }

  return *this;
}

/**
 ******************************************************************************
 * Name: CIccMpeTintArray::~CIccMpeTintArray
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccMpeTintArray::~CIccMpeTintArray()
{
  if (m_Array) {
    m_Array->SetParentObject(nullptr);
    delete m_Array;
  }
}

/**
 ******************************************************************************
 * Name: CIccMpeTintArray::SetVectorSize
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
void CIccMpeTintArray::SetVectorSize(int nVectorSize)
{
  m_nOutputChannels = nVectorSize;
}

/**
 ******************************************************************************
 * Name: CIccMpeTintArray::SetCurve
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
void CIccMpeTintArray::SetArray(CIccTagNumArray *pArray)
{
  // GetArray() hands this member out, so SetArray(GetArray()) is reachable from
  // any caller.  Releasing first would free the object being installed and then
  // write through it in SetParentObject() below -- measured as a heap
  // use-after-free WRITE under ASan.  Returning early is the whole fix: the
  // pointer is already stored, and the only other thing this function does is
  // set the parent link, which cannot be re-established by freeing the object
  // that holds it.
  if (m_Array == pArray)
    return;

  if (m_Array) {
    m_Array->SetParentObject(nullptr);
    delete m_Array;
  }

  m_Array = pArray;
  if (pArray)
    pArray->SetParentObject(this);
}


/**
 ******************************************************************************
 * Name: CIccMpeTintArray::Describe
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
void CIccMpeTintArray::Describe(std::string &sDescription, int nVerboseness)
{
  if (m_Array) {
    const size_t bufSize = 81;
    icChar buf[bufSize];

    snprintf(buf, bufSize, "BEGIN_TINT_ARRAY %d\n", m_nOutputChannels);
    sDescription += buf;

    m_Array->Describe(sDescription, nVerboseness);

    sDescription += "END_TINT_ARRAY\n";
  }
}

// ICC.2:2023 4.1 and 4.2.2, ICC.1:2022 4.3. A finite float32 input
// can overflow when rounded to binary16, which permits subnormals.
static const char *icTintSampleError(CIccTagNumArray *pArray)
{
  if (auto *samples = dynamic_cast<CIccTagFloat16*>(pArray)) {
    for (icUInt32Number i = 0; i < samples->GetSize(); ++i) {
      if ((icFtoF16((*samples)[i]) & 0x7c00u) == 0x7c00u)
        return "Tint array sample cannot be encoded as finite float16.\n";
    }
  }
  else if (auto *samples32 = dynamic_cast<CIccTagFloat32*>(pArray)) {
    for (icUInt32Number i = 0; i < samples32->GetSize(); ++i) {
      const icFloat32Number value = (*samples32)[i];
      if (value != 0 && !std::isnormal(value))
        return "Tint array float32 sample must be zero or a normal finite number.\n";
    }
  }
  return nullptr;
}

// Check the same requirements during import and before writing (ICC.2:2023
// 11.2.14). A failure first detected during Write leaves a partial profile.
const char *CIccMpeTintArray::GetArrayEncodingError(CIccTagNumArray *pArray) const
{
  if (m_nInputChannels != 1 || !m_nOutputChannels)
    return "TintArrayElement requires one input and at least one output.\n";
  const icUInt32Number count = pArray->GetNumValues();
  if (count / m_nOutputChannels < 2 || count % m_nOutputChannels)
    return "TintArrayElement requires at least two complete rows of output samples.\n";

  switch (pArray->GetType()) {
    case icSigFloat16ArrayType:
    case icSigFloat32ArrayType:
      return icTintSampleError(pArray);
    case icSigUInt16ArrayType:
    case icSigUInt8ArrayType:
      return nullptr;
    default:
      return "Unsupported numeric array type for TintArrayElement.\n";
  }
}

/**
 ******************************************************************************
 * Name: CIccMpeTintArray::Read
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
bool CIccMpeTintArray::Read(icUInt32Number size, CIccIO *pIO)
{
  SetArray(nullptr);

  // ICC.2:2023 Table 124 places the encoding at byte 12 and samples at 20.
  const icUInt32Number encodingOffset = 12, dataOffset = 20;
  if (!pIO || size < dataOffset)
    return false;

  icElemTypeSignature sig;
  icUInt32Number reserved, encoding;
  icUInt16Number nInputChannels, nOutputChannels;

  if (!pIO->Read32(&sig) || sig != GetType() || !pIO->Read32(&reserved) ||
      !pIO->Read16(&nInputChannels) || !pIO->Read16(&nOutputChannels))
    return false;

  if (nInputChannels != 1 || nOutputChannels == 0)
    return false;

  const int64_t arrayPos = pIO->Tell();
  if (arrayPos < 0 || !pIO->Read32(&encoding))
    return false;

  // Table 8 defines numeric codes. Older iccDEV profiles stored a numeric
  // array tag signature in this word. Keep reading those profiles too.
  icTagTypeSignature tagType;
  switch (encoding) {
    case icValueTypeFloat32:
    case icSigFloat32ArrayType:
      tagType = icSigFloat32ArrayType;
      break;
    case icValueTypeFloat16:
    case icSigFloat16ArrayType:
      tagType = icSigFloat16ArrayType;
      break;
    case icValueTypeUInt16:
    case icSigUInt16ArrayType:
      tagType = icSigUInt16ArrayType;
      break;
    case icValueTypeUInt8:
    case icSigUInt8ArrayType:
      tagType = icSigUInt8ArrayType;
      break;
    default:
      return false;
  }

  const icUInt32Number dataSize = size - dataOffset;
  if ((tagType == icSigFloat32ArrayType && dataSize % 4) ||
      ((tagType == icSigFloat16ArrayType || tagType == icSigUInt16ArrayType) && dataSize % 2))
    return false;

  // The numeric array reader consumes the first word, the reserved word
  // and the samples. Use the active factory for XML and JSON extensions.
  std::unique_ptr<CIccTag> tag(CIccTag::Create(tagType));
  CIccTagNumArray *array = dynamic_cast<CIccTagNumArray*>(tag.get());
  if (!array || pIO->Seek(arrayPos, icSeekSet) != arrayPos ||
      !array->Read(size - encodingOffset, pIO))
    return false;

  const icUInt32Number nVals = array->GetNumValues();
  if (nVals / nOutputChannels < 2 || nVals % nOutputChannels || icTintSampleError(array))
    return false;

  m_nReserved = reserved;
  m_nInputChannels = nInputChannels;
  m_nOutputChannels = nOutputChannels;
  SetArray(array);
  tag.release();
  return true;
}

/**
 ******************************************************************************
 * Name: CIccMpeTintArray::Write
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
bool CIccMpeTintArray::Write(CIccIO *pIO)
{
  if (!pIO || !m_Array || GetArrayEncodingError(m_Array))
    return false;

  const icUInt32Number count = m_Array->GetNumValues();

  // ICC.2:2023 Tables 8 and 124. Writing a complete numeric array tag
  // here would put its four-character signature in the encoding field.
  auto writeHeader = [&](icUInt32Number encoding) {
    icElemTypeSignature sig = GetType();
    return pIO->Write32(&sig) && pIO->Write32(&m_nReserved) &&
           pIO->Write16(&m_nInputChannels) && pIO->Write16(&m_nOutputChannels) &&
           pIO->Write32(&encoding) && pIO->Write32(&m_Array->m_nReserved);
  };

  if (auto *a = dynamic_cast<CIccTagFloat32*>(m_Array))
    return writeHeader(icValueTypeFloat32) && pIO->Write32(&(*a)[0], count) == count;
  if (auto *a = dynamic_cast<CIccTagFloat16*>(m_Array))
    return writeHeader(icValueTypeFloat16) && pIO->WriteFloat16Float(&(*a)[0], count) == count;
  if (auto *a = dynamic_cast<CIccTagUInt16*>(m_Array))
    return writeHeader(icValueTypeUInt16) && pIO->Write16(&(*a)[0], count) == count;
  if (auto *a = dynamic_cast<CIccTagUInt8*>(m_Array))
    return writeHeader(icValueTypeUInt8) && pIO->Write8(&(*a)[0], count) == count;
  return false;
}

// CIccTagNum::Interpolate() refuses 32- and 64-bit integer arrays, and a
// sparse matrix array takes its vector size in bytes rather than in channels,
// so a tint array of any of these produces no output at all (#3109). This
// covers only those; ICC.2 11.2.14 lists uInt8, uInt16, float16 and float32,
// and the other types iccDEV can interpolate are not refused here.
static bool icTintArrayCanInterpolate(const CIccTagNumArray *pArray)
{
  switch (pArray->GetType()) {
    case icSigUInt32ArrayType:
    case icSigUInt64ArrayType:
    case icSigSparseMatrixArrayType:
      return false;
    default:
      return true;
  }
}

/**
 ******************************************************************************
 * Name: CIccMpeTintArray::Begin
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
bool CIccMpeTintArray::Begin(icElemInterp /* nInterp */, CIccTagMultiProcessElement * /* pMPE */)
{
  if (!m_Array)
    return false;

  icUInt32Number nVals = m_Array->GetNumValues();
  
  if (m_nOutputChannels == 0)
    return false;
  if (nVals/m_nOutputChannels<2 || nVals % m_nOutputChannels != 0)
    return false;

  if (!icTintArrayCanInterpolate(m_Array))
    return false;

  return true;
}

/**
 ******************************************************************************
 * Name: CIccMpeTintArray::Apply
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
void CIccMpeTintArray::Apply(CIccApplyMpe * /* pApply */, icFloatNumber *pDestPixel, const icFloatNumber *pSrcPixel) const
{
  // Interpolate() writes nothing when it fails, which left the caller's pixel
  // uninitialized (#3110). Begin() refuses the arrays that always fail.
  if (!m_Array || !m_Array->Interpolate(pDestPixel, *pSrcPixel, m_nOutputChannels))
    memset(pDestPixel, 0, m_nOutputChannels*sizeof(icFloatNumber));
}

/**
 ******************************************************************************
 * Name: CIccMpeTintArray::Validate
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
icValidateStatus CIccMpeTintArray::Validate(std::string sigPath, std::string &sReport, const CIccTagMultiProcessElement* pMPE/*=NULL*/, const CIccProfile *pProfile/*=NULL*/) const
{
  std::string mpeSigPath = sigPath + icGetSigPath(GetType());
  icValidateStatus rv = CIccMultiProcessElement::Validate(sigPath, sReport, pMPE, pProfile);

  if (m_nInputChannels!=1) {
    CIccInfo Info;
    std::string sSigPathName = Info.GetSigPathName(mpeSigPath);

    sReport += icMsgValidateCriticalError;
    sReport += sSigPathName;
    sReport += " -  Bad number of input channels!\n";
    return icValidateCriticalError;
  }

  if (!m_nOutputChannels) {
    CIccInfo Info;
    std::string sSigPathName = Info.GetSigPathName(mpeSigPath);

    sReport += icMsgValidateCriticalError;
    sReport += sSigPathName;
    sReport += " -  Bad number of output channels!\n";
    return icValidateCriticalError;
  }

  if (!m_Array) {
    CIccInfo Info;
    std::string sSigPathName = Info.GetSigPathName(mpeSigPath);

    sReport += icMsgValidateCriticalError;
    sReport += sSigPathName;
    sReport += " -  Has no tint values(s)!\n";
    return icValidateCriticalError;
  }
  else {
    icUInt32Number nVals = m_Array->GetNumValues();
    bool bBad = false;
    
    // ICC.2 11.2.14 requires at least 2Q entries, and Read() and Begin()
    // refuse fewer; the check here had been written as "< 0" and disabled.
    if (nVals/m_nOutputChannels<2) {
      CIccInfo Info;
      std::string sSigPathName = Info.GetSigPathName(mpeSigPath);

      sReport += icMsgValidateCriticalError;
      sReport += sSigPathName;
      sReport += " -  Needs two or more tint steps!\n";
      bBad = true;
    }
    if ((nVals % m_nOutputChannels)!=0) {
      CIccInfo Info;
      std::string sSigPathName = Info.GetSigPathName(mpeSigPath);

      sReport += icMsgValidateCriticalError;
      sReport += sSigPathName;
      sReport += " -  Array size must be multiple of output channels!\n";
      bBad = true;
    }

    if (const char *error = icTintSampleError(m_Array)) {
      CIccInfo Info;
      sReport += icMsgValidateCriticalError;
      sReport += Info.GetSigPathName(mpeSigPath);
      sReport += " - ";
      sReport += error;
      bBad = true;
    }

    if (!icTintArrayCanInterpolate(m_Array)) {
      CIccInfo Info;
      std::string sSigPathName = Info.GetSigPathName(mpeSigPath);

      sReport += icMsgValidateCriticalError;
      sReport += sSigPathName;
      sReport += " -  Tint array of type ";
      sReport += Info.GetTagTypeSigName(m_Array->GetType());
      sReport += " cannot be interpolated!\n";
      bBad = true;
    }

    if (bBad) {
      return icValidateCriticalError;
    }
  }

  return rv;
}

CIccToneMapFunc::CIccToneMapFunc()
{
  m_nFunctionType = 0;
  m_nParameters = 0;
  m_params = NULL;
  m_nReserved = 0;
  m_nReserved2 = 0;
}


CIccToneMapFunc::CIccToneMapFunc(const CIccToneMapFunc& toneMapFunc)
{
  // The copy constructor used to be = default, which member-wise copied the
  // owning m_params pointer: the copy and the original then both free()d the
  // same buffer.  CIccToneMapFunc::NewCopy() never hit it because it default
  // constructs and assigns, but CIccJsonToneMapFunc::NewCopy() copy constructs,
  // so every copy of a JSON-loaded tone map function double freed (#2633).
  // Fixing it here rather than in that one override covers every subclass.
  m_nFunctionType = toneMapFunc.m_nFunctionType;
  m_nParameters = toneMapFunc.m_nParameters;
  m_nReserved = toneMapFunc.m_nReserved;
  m_nReserved2 = toneMapFunc.m_nReserved2;

  if (toneMapFunc.m_nParameters && toneMapFunc.m_params) {
    m_params = (icFloatNumber*)malloc(m_nParameters * sizeof(icFloatNumber));
    if (m_params)
      memcpy(m_params, toneMapFunc.m_params, m_nParameters * sizeof(icFloatNumber));
  }
  else
    m_params = NULL;
}

CIccToneMapFunc::~CIccToneMapFunc()
{
  free(m_params);
}

CIccToneMapFunc& CIccToneMapFunc::operator=(const CIccToneMapFunc& toneMapFunc)
{
  if (&toneMapFunc == this)
    return *this;

  m_nFunctionType = toneMapFunc.m_nFunctionType;
  m_nParameters = toneMapFunc.m_nParameters;
  
  free(m_params);
  if (toneMapFunc.m_nParameters && toneMapFunc.m_params) {
    m_params = (icFloatNumber*)malloc(m_nParameters * sizeof(icFloatNumber));
    if (m_params)
      memcpy(m_params, toneMapFunc.m_params, m_nParameters * sizeof(icFloatNumber));
  }
  else
    m_params = NULL;

  m_nReserved = toneMapFunc.m_nReserved;
  m_nReserved2 = toneMapFunc.m_nReserved2;

  return *this;
}

CIccToneMapFunc* CIccToneMapFunc::NewCopy() const
{
  CIccToneMapFunc* rv = new (std::nothrow) CIccToneMapFunc();

  if (rv)
    *rv = *this;

  return rv;
}

int CIccToneMapFunc::NumArgs() const
{
  if (m_nFunctionType == 0)
    return 3;
  return 0;
}

bool CIccToneMapFunc::SetFunction(icUInt16Number nFunc, icUInt8Number nParams, icFloatNumber* pParams)
{
  m_nFunctionType = nFunc;

  free(m_params);

  int nArgs = NumArgs();
  m_nParameters = (icUInt8Number)icIntMin(nParams, NumArgs());
  if (nArgs && pParams) {
    m_params = (icFloatNumber*)calloc(nArgs, sizeof(icFloatNumber));
    if (m_params)
      memcpy(m_params, pParams, icIntMin(nArgs, nParams) * sizeof(icFloatNumber));
  }
  else {
    // The free() above does not clear m_params, so without this a call that
    // supplies no parameters -- SetFunction(nFunc, n, NULL), or any function
    // type whose NumArgs() is zero -- leaves the member dangling and the
    // destructor frees it a second time.  Measured as a double free under
    // ASan; adjacent to #2633 rather than part of it.
    //
    // The count is cleared with it.  m_nParameters was set from nParams above
    // whether or not anything was allocated, so an object that took this branch
    // claimed parameters it had no buffer for, and every reader of the pair --
    // ToJson() at IccMpeJson.cpp:897 among them -- indexed a NULL.  Clearing
    // only the pointer would trade the double free for a NULL dereference.
    m_params = NULL;
    m_nParameters = 0;
  }

  return nParams == NumArgs();
}

void CIccToneMapFunc::Describe(std::string& sDescription, int /* nVerboseness */)
{
  const size_t bufSize = 128;
  icChar buf[bufSize];

  snprintf(buf, bufSize, "ToneFunctionType: %04Xh\n", m_nFunctionType);
  sDescription += buf;

  switch (m_nFunctionType) {
  case 0x0000:
    snprintf(buf, bufSize, "Y = %.8f * M * ( X + %.8f) + %.8f\n\n", m_params[0], m_params[1], m_params[2]);
    sDescription += buf;
    return;

  default:
    int i;
    snprintf(buf, bufSize, "Unknown Function with %d parameters:\n\n", m_nParameters);
    sDescription += buf;

    for (i = 0; i < m_nParameters; i++) {
      snprintf(buf, bufSize, "Param[%d] = %.8lf\n\n", i, m_params[i]);
      sDescription += buf;
    }

  }
}

bool CIccToneMapFunc::Read(icUInt32Number size, CIccIO* pIO)
{
  icToneFunctionSignature sig;

  size_t headerSize = sizeof(icTagTypeSignature) +
    sizeof(icUInt32Number) +
    sizeof(icUInt16Number) +
    sizeof(icUInt16Number);

  if (headerSize > size)
    return false;

  if (!pIO) {
    return false;
  }

  if (!pIO->Read32(&sig))
    return false;

  if (sig != icSigToneMapFunction)
    return false;

  if (!pIO->Read32(&m_nReserved))
    return false;

  if (!pIO->Read16(&m_nFunctionType))
    return false;

  if (!pIO->Read16(&m_nReserved2))
    return false;

  free(m_params);

  m_nParameters = (icUInt8Number)((size - headerSize)/sizeof(icFloatNumber));

  // CFL-004: Validate parameter count against function type requirements.
  // NumArgs() returns the required count for the function type (e.g., 3 for type 0x0000).
  // Describe() accesses m_params[0..NumArgs()-1] unconditionally for known types,
  // so m_nParameters < NumArgs() causes heap-buffer-overflow (CWE-122).
  int nRequired = NumArgs();
  if (nRequired > 0 && m_nParameters < (icUInt8Number)nRequired) {
    m_params = NULL;
    m_nParameters = 0;
    return false;
  }

  if (m_nParameters) {

    m_params = (icFloatNumber*)malloc(m_nParameters * sizeof(icFloatNumber));
    if (!m_params)
      return false;

    if (pIO->ReadFloat32Float(m_params, m_nParameters) != m_nParameters) {
      return false;
    }
  }
  else
    m_params = NULL;

  return true;

}

bool CIccToneMapFunc::Write(CIccIO* pIO)
{
  icToneFunctionSignature sig = GetType();

  if (!pIO)
    return false;

  if (!pIO->Write32(&sig))
    return false;

  if (!pIO->Write32(&m_nReserved))
    return false;

  if (!pIO->Write16(&m_nFunctionType))
    return false;

  if (!pIO->Write16(&m_nReserved2))
    return false;


  if (m_nParameters != NumArgs())
    return false;

  if (m_nParameters) {
    if (pIO->WriteFloat32Float(m_params, m_nParameters) != m_nParameters)
      return false;
  }

  return true;

}

bool CIccToneMapFunc::Begin()
{
  if (m_nFunctionType != 0x0000)
    return false;

  if (m_nParameters < NumArgs() || !m_params)
    return false;

  return true;
}

icFloatNumber CIccToneMapFunc::Apply(icFloatNumber lumValue, icFloatNumber pixelValue) const
{
  // No function-type or null-parameter test: Begin() returns false unless
  // m_nFunctionType is 0 and m_params is non-null with at least NumArgs()
  // entries, and a tone map whose Begin() failed is never applied. This ran once
  // per output channel per pixel to re-establish both.
  return m_params[0] * lumValue * (pixelValue + m_params[1]) + m_params[2];
}

icValidateStatus CIccToneMapFunc::Validate(std::string& sReport, int /* nVerboseness */) const
{
  CIccInfo Info;

  icValidateStatus rv = icValidateOK;

  if (m_nReserved || m_nReserved2) {
    sReport += icMsgValidateWarning;
    sReport += " formula curve has non zero reserved data.\n";
    rv = icMaxStatus(rv, icValidateWarning);
  }

  switch (m_nFunctionType) {
    case 0x0000:
      if (!m_params || m_nParameters < 3) {
        sReport += icMsgValidateCriticalError;
        sReport += " Tone mapping function has invalid parameters.\n";
        rv = icMaxStatus(rv, icValidateCriticalError);
      }
      else if (m_nParameters > 3) {
        sReport += icMsgValidateWarning;
        sReport += " tone mapping function has too many formulaCurveSegment parameters.\n";
        rv = icMaxStatus(rv, icValidateWarning);
      }
      break;

    default:
    {
      const size_t bufSize = 128;
      icChar buf[bufSize];
      sReport += icMsgValidateCriticalError;
      snprintf(buf, bufSize, " tone mapping function uses unknown function type %d\n", m_nFunctionType);
      sReport += buf;
      rv = icMaxStatus(rv, icValidateCriticalError);
    }
  }

  return rv;
}




/**
 ******************************************************************************
 * Name: CIccMpeToneMap::CIccMpeToneMap
 *
 * Purpose:
 *
 * Args:
 *
 * Return:
 ******************************************************************************/
CIccMpeToneMap::CIccMpeToneMap(icUInt16Number nOutputChannels/*=0*/)
{
  m_nReserved = 0;
  m_nInputChannels = nOutputChannels + 1;
  m_nOutputChannels = nOutputChannels;
  m_pLumCurve = NULL;
  m_pToneFuncs = NULL;

  SetNumOutputChannels(nOutputChannels);

}

/**
 ******************************************************************************
 * Name: CIccMpeToneMap::CIccMpeToneMap
 *
 * Purpose:
 *
 * Args:
 *
 * Return:
 ******************************************************************************/
CIccMpeToneMap::CIccMpeToneMap(const CIccMpeToneMap& toneMap)
{
  m_nReserved = toneMap.m_nReserved;

  m_nInputChannels = toneMap.m_nInputChannels;
  m_nOutputChannels = toneMap.m_nOutputChannels;

  m_pLumCurve = NULL;
  if (toneMap.m_pLumCurve)
    m_pLumCurve = toneMap.m_pLumCurve->NewCopy();

  m_nFunc = toneMap.m_nFunc;
  if (toneMap.m_pToneFuncs)
    m_pToneFuncs = toneMap.CopyToneFuncs();
  else
    m_pToneFuncs = NULL;
}

/**
 ******************************************************************************
 * Name: &CIccMpeToneMap::operator=
 *
 * Purpose:
 *
 * Args:
 *
 * Return:
 ******************************************************************************/
CIccMpeToneMap& CIccMpeToneMap::operator=(const CIccMpeToneMap& toneMap)
{
  if (&toneMap == this)
    return *this;

  // Before the channel count changes, which is the size of the old list.
  ClearToneFuncs();

  m_nReserved = toneMap.m_nReserved;

  m_nInputChannels = toneMap.m_nInputChannels;
  m_nOutputChannels = toneMap.m_nOutputChannels;

  delete m_pLumCurve;

  if (toneMap.m_pLumCurve)
    m_pLumCurve = toneMap.m_pLumCurve->NewCopy();
  else
    m_pLumCurve = NULL;

  m_nFunc = toneMap.m_nFunc;
  if (toneMap.m_pToneFuncs)
    m_pToneFuncs = toneMap.CopyToneFuncs();
  else
    m_pToneFuncs = NULL;

  return *this;
}

/**
 ******************************************************************************
 * Name: CIccMpeToneMap::~CIccMpeToneMap
 *
 * Purpose:
 *
 * Args:
 *
 * Return:
 ******************************************************************************/
CIccMpeToneMap::~CIccMpeToneMap()
{
  delete m_pLumCurve;

  ClearToneFuncs();
}

/**
 ******************************************************************************
 * Name: CIccMpeToneMap::GetFirstToneFuncs
 *
 * Purpose: Find the channels that share a tone function.
 *
 * Args:
 *  first - gets, for each output channel, the first one with the same function,
 *   which is the channel itself when no earlier one has it. Empty without
 *   functions.
 *
 * Return: false if memory runs out
 ******************************************************************************/
bool CIccMpeToneMap::GetFirstToneFuncs(std::vector<int> &first) const
{
  try {
    std::map<const CIccToneMapFunc*, int> firstAt;

    first.assign(m_pToneFuncs ? m_nOutputChannels : 0, 0);
    for (int i = 0; i < (int)first.size(); i++)
      first[i] = firstAt.emplace(m_pToneFuncs[i], i).first->second;
  }
  catch (const std::bad_alloc &) {
    return false;
  }
  return true;
}

/**
 ******************************************************************************
 * Name: CIccMpeToneMap::CopyToneFuncs
 *
 * Purpose:
 *
 * Args:
 *
 * Return:
 ******************************************************************************/
CIccToneMapFunc** CIccMpeToneMap::CopyToneFuncs() const
{
  if (!m_pToneFuncs || m_nOutputChannels==0)
    return NULL;

  std::vector<int> first;
  if (!GetFirstToneFuncs(first))
    return NULL;

  CIccToneMapFunc** rv = (CIccToneMapFunc**)calloc(m_nOutputChannels, sizeof(CIccToneMapFunc*));
  if (!rv)
    return NULL;

  for (int i = 0; i < m_nOutputChannels; i++) {
    if (first[i] < i)
      rv[i] = rv[first[i]];
    else
      rv[i] = m_pToneFuncs[i] ? m_pToneFuncs[i]->NewCopy() : NULL;
  }

  return rv;
}


/**
 ******************************************************************************
 * Name: CIccMpeToneMap::ClearToneFuncs
 *
 * Purpose:
 *
 * Args:
 *
 * Return:
 ******************************************************************************/
void CIccMpeToneMap::ClearToneFuncs()
{
  if (m_pToneFuncs) {

    // Channels can share a function. Sorted, its pointers are next to each other.
    std::sort(m_pToneFuncs, m_pToneFuncs + m_nOutputChannels, std::less<CIccToneMapFunc*>());
    for (int i = 0; i < m_nOutputChannels; i++) {
      if (!i || m_pToneFuncs[i] != m_pToneFuncs[i-1])
        delete m_pToneFuncs[i];
    }

    free(m_pToneFuncs);
    m_pToneFuncs = NULL;
  }
}

/**
 ******************************************************************************
 * Name: CIccMpeToneMap::SetLumCurve
 *
 * Purpose:
 *
 * Args:
 *
 * Return:
 ******************************************************************************/
void CIccMpeToneMap::SetLumCurve(CIccCurveSetCurve *pLumCurve)
{
  if (pLumCurve == m_pLumCurve)
    return;

  delete m_pLumCurve;

  m_pLumCurve = pLumCurve;
}


/**
 ******************************************************************************
 * Name: CIccMpeToneMap::SetNumOutputChannels
 *
 * Purpose:
 *
 * Args:
 *
 * Return:
 ******************************************************************************/
void CIccMpeToneMap::SetNumOutputChannels(icUInt16Number nVectorSize)
{
  ClearToneFuncs();
  m_nOutputChannels = nVectorSize;
  if (m_nOutputChannels) {
    m_pToneFuncs = (CIccToneMapFunc**)calloc(m_nOutputChannels, sizeof(CIccToneMapFunc*));
    if (!m_pToneFuncs)
      m_nOutputChannels = 0;
  }
  m_nFunc = 0;
}


/**
 ******************************************************************************
 * Name: CIccMpeToneMap::PushBackFunc
 *
 * Purpose:
 *
 * Args:
 *
 * Return:
 ******************************************************************************/
bool CIccMpeToneMap::Insert(CIccToneMapFunc* pToneMapFunc)
{
  if (!m_pToneFuncs || m_nFunc >= m_nOutputChannels)
    return false;

  m_pToneFuncs[m_nFunc++] = pToneMapFunc;

  return true;
}


/**
 ******************************************************************************
 * Name: CIccMpeToneMap::Describe
 *
 * Purpose:
 *
 * Args:
 *
 * Return:
 ******************************************************************************/
void CIccMpeToneMap::Describe(std::string& sDescription, int nVerboseness)
{
  const size_t bufSize = 256;
  char buf[bufSize];

  snprintf(buf, bufSize, "BEGIN_TONE_MAP %d\n", m_nOutputChannels);
  sDescription += buf;

  if (m_pLumCurve) {
    sDescription += "LUM_FUNCTION:\n";
    m_pLumCurve->Describe(sDescription, nVerboseness);
  }

  if (m_pToneFuncs) {
    std::map<const CIccToneMapFunc*, int> first;
    for (int i = 0; i < m_nOutputChannels; i++) {
      snprintf(buf, bufSize, "TONE_FUNCTION_%d:\n", i);
      sDescription += buf;
      if (m_pToneFuncs[i]) {
        const int nFirst = first.emplace(m_pToneFuncs[i], i).first->second;
        if (nFirst < i) {
          snprintf(buf, bufSize, "Same as TONE_FUNCTION_%d\n", nFirst);
          sDescription += buf;
        }
        else
          m_pToneFuncs[i]->Describe(sDescription, nVerboseness);
      }
    }
  }

  sDescription += "END_TINT_ARRAY\n";
}

/**
 ******************************************************************************
 * Name: CIccMpeToneMap::Read
 *
 * Purpose:
 *
 * Args:
 *
 * Return:
 ******************************************************************************/
bool CIccMpeToneMap::Read(icUInt32Number size, CIccIO* pIO)
{
  delete m_pLumCurve;
  m_pLumCurve = NULL;

  ClearToneFuncs();

  icElemTypeSignature sig;

  size_t startPos = pIO->Tell();

  size_t headerSize = sizeof(icElemTypeSignature) +
    sizeof(icUInt32Number) +
    sizeof(icUInt16Number) +
    sizeof(icUInt16Number) +
    sizeof(icUInt32Number)*2;

  if (headerSize + sizeof(icTagTypeSignature) > size)
    return false;

  if (!pIO) {
    return false;
  }

  icUInt16Number nInputChannels, nOutputChannels;

  if (!pIO->Read32(&sig))
    return false;

  if (!pIO->Read32(&m_nReserved))
    return false;

  if (!pIO->Read16(&nInputChannels))
    return false;

  if (!pIO->Read16(&nOutputChannels))
    return false;

  if (nInputChannels != nOutputChannels+1 || !nOutputChannels)
    return false;

  m_nInputChannels = nInputChannels;
  SetNumOutputChannels(nOutputChannels);
  if (!m_pToneFuncs || m_nOutputChannels == 0)
    return false;

  //setup to read luminance curve based on position
  icPositionNumber lumPos;
  if (!pIO->Read32(&lumPos.offset) ||
      !pIO->Read32(&lumPos.size))
    return false;

  size_t curPos = pIO->Tell();

  headerSize += nOutputChannels * sizeof(icUInt32Number)*2;

  if (headerSize + sizeof(icTagTypeSignature) > size)
    return false;

  if (!icValidTagPos(lumPos, headerSize, size))
    return false;

  //We need signature of curve type to construct and read it
  icCurveElemSignature curveSig;
  if (lumPos.size < sizeof(curveSig))
    return false;

  pIO->Seek(startPos + lumPos.offset, icSeekSet);
  if (!pIO->Read32(&curveSig))
    return false;
  pIO->Seek(startPos + lumPos.offset, icSeekSet);
  
  CIccCurveSetCurve* pCurve = CIccCurveSetCurve::Create(curveSig);

  if (!pCurve) {
    return false;
  }

  if (!pCurve->Read(lumPos.size, pIO)) {
    delete pCurve;
    return false;
  }

  SetLumCurve(pCurve);

  //setup positions to get the output channel mapping functions
  pIO->Seek(curPos, icSeekSet);

  icPositionNumber* funcPos = new (std::nothrow) icPositionNumber[m_nOutputChannels];
  if (!funcPos)
    return false;

  //read output tone mapping function positions
  for (int i = 0; i < m_nOutputChannels; i++) {
    if (!pIO->Read32(&funcPos[i].offset) ||
      !pIO->Read32(&funcPos[i].size) ||
      !icValidTagPos(funcPos[i], headerSize, size)) {
      delete[] funcPos;
      return false;
    }

    if (!icValidOverlap(lumPos, funcPos[i], false)) {
      delete[] funcPos;
      return false;
    }
  }

  // Comparing every pair took minutes with 65535 channels. In order of offset,
  // a range that overlaps any earlier one also overlaps the one that ends last.
  std::vector<icPositionNumber> sorted(funcPos, funcPos + m_nOutputChannels);
  std::sort(sorted.begin(), sorted.end(), [](const icPositionNumber &a, const icPositionNumber &b) {
    return a.offset < b.offset;
  });
  size_t last = 0;
  for (size_t i = 1; i < sorted.size(); i++) {
    if (!icValidOverlap(sorted[last], sorted[i], true)) {
      delete[] funcPos;
      return false;
    }
    if ((icUInt64Number)sorted[i].offset + sorted[i].size > (icUInt64Number)sorted[last].offset + sorted[last].size)
      last = i;
  }

  //Read tone mapping functions making copies as we go
  m_pToneFuncs[0] = NewToneMapFunc();
  if (!m_pToneFuncs[0]) {
    delete[] funcPos;
    return false;
  }
  pIO->Seek(startPos + funcPos[0].offset, icSeekSet);
  if (!m_pToneFuncs[0]->Read(funcPos[0].size, pIO)) {
    delete[] funcPos;
    return false;
  }

  // The first channel that uses each offset
  std::map<icUInt32Number, int> firstAt;
  firstAt[funcPos[0].offset] = 0;

  for (int i = 1; i < m_nOutputChannels; i++) {
    const auto first = firstAt.emplace(funcPos[i].offset, i);
    if (!first.second)
      m_pToneFuncs[i] = m_pToneFuncs[first.first->second];
    else {
      m_pToneFuncs[i] = NewToneMapFunc();
      if (!m_pToneFuncs[i]) {
        delete[] funcPos;
        return false;
      }
      pIO->Seek(startPos + funcPos[i].offset, icSeekSet);
      if (!m_pToneFuncs[i]->Read(funcPos[i].size, pIO)) {
        delete[] funcPos;
        return false;
      }
    }
  }

  //keep track of functions read in
  m_nFunc = m_nOutputChannels;

  // Each channel is written, also when it shares its function
  CIccTagReadBudget::AddWork(CIccTagReadBudget::Work(0) * m_nOutputChannels);

  delete[] funcPos;
  return true;
}

/**
 ******************************************************************************
 * Name: CIccMpeToneMap::Write
 *
 * Purpose:
 *
 * Args:
 *
 * Return:
 ******************************************************************************/
bool CIccMpeToneMap::Write(CIccIO* pIO)
{
  if (!m_pLumCurve || !m_pToneFuncs || !m_nOutputChannels)
    return false;

  const icUInt16Number outputChannels = m_nOutputChannels;

  icElemTypeSignature sig = GetType();

  if (!pIO)
    return false;

  size_t nTagStartPos = pIO->Tell();

  if (!pIO->Write32(&sig))
    return false;

  if (!pIO->Write32(&m_nReserved))
    return false;

  if (!pIO->Write16(&m_nInputChannels))
    return false;

  // CIccIO::Write16() accepts a non-const buffer for byte-order conversion,
  // even though the write path only reads it.  Serialize a local copy so the
  // member remains visibly invariant for the channel-count guards and array
  // bounds below (and for static analyzers that conservatively model void* as
  // an output parameter).
  icUInt16Number serializedOutputChannels = outputChannels;
  if (!pIO->Write16(&serializedOutputChannels))
    return false;

  size_t lumOffset = pIO->Tell();

  //Reserve position entry for Luminance Curve
  icUInt32Number zero = 0;
  if (!pIO->Write32(&zero) ||
      !pIO->Write32(&zero))
    return false;

  //Reserve Position entry for mapping functions
  for (int i = 0; i < outputChannels; i++) {
    if (!pIO->Write32(&zero) ||
      !pIO->Write32(&zero))
      return false;
  }

  //write out luminance curve
  icPositionNumber lumPos;
  lumPos.offset = (icUInt32Number)(pIO->Tell()- nTagStartPos);

  if (!m_pLumCurve || !m_pLumCurve->Write(pIO))
    return false;

  lumPos.size = (icUInt32Number)(pIO->Tell() - (lumPos.offset + nTagStartPos));

  //Keep track of tone function positions, one per output channel.  Allocated
  //rather than a fixed array: the channel count is a uInt16Number, and Read()
  //and the XML and JSON readers all accept any count.  nothrow because every
  //other failure in this function returns false, as Read() does.
  std::unique_ptr<icPositionNumber[]> funcPos(new (std::nothrow) icPositionNumber[outputChannels]);
  if (!funcPos)
    return false;

  //write out each tone function once
  std::vector<int> first;
  if (!GetFirstToneFuncs(first))
    return false;
  for (int i = 0; i < outputChannels; i++) {
    if (first[i] < i) {
      funcPos[i] = funcPos[first[i]];
    }
    else {
      funcPos[i].offset = (icUInt32Number)(pIO->Tell() - nTagStartPos);
      if (!m_pToneFuncs[i] || !m_pToneFuncs[i]->Write(pIO)) {
        return false;
      }
      funcPos[i].size = (icUInt32Number)(pIO->Tell() - (funcPos[i].offset + nTagStartPos));
    }
  }

  //Everything but positions is written so make sure we end on 32 bit boundary
  pIO->Align32();
  size_t endOffset = pIO->Tell();

  //write out luminance curve position
  pIO->Seek(lumOffset, icSeekSet);

  if (!pIO->Write32(&lumPos.offset) ||
      !pIO->Write32(&lumPos.size)) {
    return false;
  }

  //write out tone mapping function positions
  for (int i = 0; i < outputChannels; i++) {
    if (!pIO->Write32(&funcPos[i].offset) ||
      !pIO->Write32(&funcPos[i].size)) {
      return false;
    }
  }

  //Go back to end and we are done
  pIO->Seek(endOffset, icSeekSet);

  return true;
}

/**
 ******************************************************************************
 * Name: CIccMpeToneMap::Begin
 *
 * Purpose:
 *
 * Args:
 *
 * Return:
 ******************************************************************************/
bool CIccMpeToneMap::Begin(icElemInterp nInterp, CIccTagMultiProcessElement* pMPE)
{
  if (!m_pLumCurve || !m_pToneFuncs)
    return false;

  if (!m_pLumCurve->Begin(nInterp, pMPE))
    return false;

  std::vector<int> first;
  if (!GetFirstToneFuncs(first))
    return false;
  for (int i=0; i<m_nOutputChannels; i++) {
    if (first[i]==i && (!m_pToneFuncs[i] || !m_pToneFuncs[i]->Begin()))
      return false;
  }
  return true;
}


/**
 ******************************************************************************
 * Name: CIccMpeToneMap::Apply
 *
 * Purpose:
 *
 * Args:
 *
 * Return:
 ******************************************************************************/
void CIccMpeToneMap::Apply(CIccApplyMpe* /* pApply */, icFloatNumber* pDestPixel, const icFloatNumber* pSrcPixel) const
{
  icFloatNumber lum = m_pLumCurve->Apply(pSrcPixel[m_nOutputChannels]);
  for (int i = 0; i < m_nOutputChannels; i++) {
    pDestPixel[i] = m_pToneFuncs[i]->Apply(lum, pSrcPixel[i]);
  }
}

/**
 ******************************************************************************
 * Name: CIccMpeToneMap::Validate
 *
 * Purpose:
 *
 * Args:
 *
 * Return:
 ******************************************************************************/
icValidateStatus CIccMpeToneMap::Validate(std::string sigPath, std::string& sReport, const CIccTagMultiProcessElement* pMPE/*=NULL*/, const CIccProfile* pProfile/*=NULL*/) const
{
  std::string mpeSigPath = sigPath + icGetSigPath(GetType());
  icValidateStatus rv = CIccMultiProcessElement::Validate(sigPath, sReport, pMPE, pProfile);

  if (m_nInputChannels != m_nOutputChannels + 1) {
    CIccInfo Info;
    std::string sSigPathName = Info.GetSigPathName(mpeSigPath);

    sReport += icMsgValidateCriticalError;
    sReport += sSigPathName;
    sReport += " -  Bad number of input channels!\n";
    return icValidateCriticalError;
  }

  if (!m_nOutputChannels) {
    CIccInfo Info;
    std::string sSigPathName = Info.GetSigPathName(mpeSigPath);

    sReport += icMsgValidateCriticalError;
    sReport += sSigPathName;
    sReport += " -  Bad number of output channels!\n";
    return icValidateCriticalError;
  }

  if (!m_pLumCurve) {
    CIccInfo Info;
    std::string sSigPathName = Info.GetSigPathName(mpeSigPath);

    sReport += icMsgValidateCriticalError;
    sReport += sSigPathName;
    sReport += " -  Has no luminance mapping curve!\n";
    return icValidateCriticalError;
  }
  else {
    rv = icMaxStatus(rv, m_pLumCurve->Validate(mpeSigPath, sReport, pMPE, pProfile));
  }

  if (!m_pToneFuncs) {
    CIccInfo Info;
    std::string sSigPathName = Info.GetSigPathName(mpeSigPath);

    sReport += icMsgValidateCriticalError;
    sReport += sSigPathName;
    sReport += " -  Has no tone mapping functions!\n";
    return icValidateCriticalError;
  }
  else {
    std::set<const CIccToneMapFunc*> checked;  // a shared function needs one check
    for (int i = 0; i < m_nOutputChannels; i++) {
      std::string funcReport;
      const size_t bufSize = 20;
      char buf[bufSize];
      snprintf(buf, bufSize, "#%d", i);
      if (!m_pToneFuncs[i]) {
        CIccInfo Info;
        std::string sSigPathName = Info.GetSigPathName(mpeSigPath);

        sReport += icMsgValidateCriticalError;
        sReport += sSigPathName;
        sReport += std::string(" -  Missing Tone function #") + buf + "\n";

        return icValidateCriticalError;
      }

      if (!checked.insert(m_pToneFuncs[i]).second)
        continue;

      icValidateStatus crv = m_pToneFuncs[i]->Validate(funcReport);
      if (crv != icValidateOK) {
        CIccInfo Info;
        std::string sSigPathName = Info.GetSigPathName(mpeSigPath);

        sReport += icMsgValidateInformation;
        sReport += sSigPathName;
        sReport += std::string(" - Tone Function #") + buf + " status:\n" + funcReport;

        rv = icMaxStatus(rv, crv);
      }
    }
  }

  return rv;
}



/**
 ******************************************************************************
 * Name: CIccMpeMatrix::CIccMpeMatrix
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccMpeMatrix::CIccMpeMatrix()
{
  m_nReserved = 0;
  m_nInputChannels = m_nOutputChannels = 0;
  m_size = 0;
  m_pMatrix = NULL;
  m_pConstants = NULL;
  m_type = icOtherMatrix;
  m_bApplyConstants = false;
}


/**
 ******************************************************************************
 * Name: CIccMpeMatrix::CIccMpeMatrix
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccMpeMatrix::CIccMpeMatrix(const CIccMpeMatrix &matrix)
{
  m_nReserved = matrix.m_nReserved;

  m_nInputChannels = matrix.m_nInputChannels;
  m_nOutputChannels = matrix.m_nOutputChannels;

  m_size = matrix.m_size;
  if(matrix.m_pMatrix) {
    size_t num = static_cast<size_t>(m_size) * sizeof(icFloatNumber);
    m_pMatrix = (icFloatNumber*)malloc(num);
    if (m_pMatrix)
      memcpy(m_pMatrix, matrix.m_pMatrix, num);
  }
  else
    m_pMatrix = NULL;

  if (matrix.m_pConstants) {
    int num = m_nOutputChannels*sizeof(icFloatNumber);
    m_pConstants = (icFloatNumber*)malloc(num);
    if (m_pConstants)
      memcpy(m_pConstants, matrix.m_pConstants, num);
  }
  else
    m_pConstants = NULL;

  m_bApplyConstants = matrix.m_bApplyConstants;
  m_type = matrix.m_type;
}

/**
 ******************************************************************************
 * Name: &CIccMpeMatrix::operator=
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccMpeMatrix &CIccMpeMatrix::operator=(const CIccMpeMatrix &matrix)
{
  if (this == &matrix)
    return *this;

  m_nReserved = matrix.m_nReserved;

  m_nInputChannels = matrix.m_nInputChannels;
  m_nOutputChannels = matrix.m_nOutputChannels;

  free(m_pMatrix);

  m_size = matrix.m_size;
  if (matrix.m_pMatrix) {
    size_t num = static_cast<size_t>(m_size) * sizeof(icFloatNumber);
    m_pMatrix = (icFloatNumber*)malloc(num);
    if (m_pMatrix)
      memcpy(m_pMatrix, matrix.m_pMatrix, num);
  }
  else
    m_pMatrix = NULL;

  free(m_pConstants);

  if (matrix.m_pConstants) {
    int num = m_nOutputChannels*sizeof(icFloatNumber);
    m_pConstants = (icFloatNumber*)malloc(num);
    if (m_pConstants)
      memcpy(m_pConstants, matrix.m_pConstants, num);
  }
  else
    m_pConstants = NULL;

  m_bApplyConstants = matrix.m_bApplyConstants;

  return *this;
}

/**
 ******************************************************************************
 * Name: CIccMpeMatrix::~CIccMpeMatrix
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccMpeMatrix::~CIccMpeMatrix()
{
  free(m_pMatrix);
  free(m_pConstants);
}

/**
 ******************************************************************************
 * Name: CIccMpeMatrix::SetSize
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
bool CIccMpeMatrix::SetSize(icUInt16Number nInputChannels, icUInt16Number nOutputChannels, bool bUseConstants)
{
  free(m_pMatrix);
  m_pMatrix = NULL;

  free(m_pConstants);
  m_pConstants = NULL;

  m_size = (icUInt32Number)nInputChannels * nOutputChannels;

  if (m_size) {
    m_pMatrix = (icFloatNumber*)calloc(m_size, sizeof(icFloatNumber));
    if (!m_pMatrix)
      return false;
  }

  if (bUseConstants) {
    m_pConstants = (icFloatNumber*)calloc(nOutputChannels, sizeof(icFloatNumber));
    if (!m_pConstants)
      return false;
  }

  m_nInputChannels = nInputChannels;
  m_nOutputChannels = nOutputChannels;

  return true;
}

/**
 ******************************************************************************
 * Name: CIccMpeMatrix::Describe
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
void CIccMpeMatrix::Describe(std::string &sDescription, int /* nVerboseness */)
{
  const size_t bufSize = 81;
  icChar buf[bufSize];
  int i, j;
  icFloatNumber *data = m_pMatrix;

  snprintf(buf, bufSize, "BEGIN_ELEM_MATRIX %d %d\n", m_nInputChannels, m_nOutputChannels);
  sDescription += buf;

  for (j=0; j<m_nOutputChannels; j++) {
    if (data) {
      for (i=0; i<m_nInputChannels; i++) {
        if (i)
          sDescription += " ";
        snprintf(buf, bufSize, "%12.8lf", data[i]);
        sDescription += buf;
      }
      if (m_pConstants) {
        snprintf(buf, bufSize, "  +  %12.8lf\n", m_pConstants[j]);
        sDescription += buf;
      }
      data += i;
    }
    else {
      snprintf(buf, bufSize, "ZeroRow  +  %12.8lf\n", m_pConstants[j]);
      sDescription += buf;
    }
  }
  sDescription += "END_ELEM_MATRIX\n";
}

/**
 ******************************************************************************
 * Name: CIccMpeMatrix::Read
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
bool CIccMpeMatrix::Read(icUInt32Number size, CIccIO *pIO)
{
  icElemTypeSignature sig;
  
  icUInt32Number headerSize = sizeof(icElemTypeSignature) + 
    sizeof(icUInt32Number) + 
    sizeof(icUInt16Number) + 
    sizeof(icUInt16Number);

  if (headerSize > size)
    return false;

  icUInt32Number dataSize = size - headerSize;

  if (!pIO) {
    return false;
  }

  icUInt16Number nInputChannels, nOutputChannels;

  if (!pIO->Read32(&sig))
    return false;

  if (!pIO->Read32(&m_nReserved))
    return false;

  if (!pIO->Read16(&nInputChannels))
    return false;

  if (!pIO->Read16(&nOutputChannels))
    return false;

  // Widen bounds arithmetic to u64. A crafted tag with nInputChannels
  // and/or nOutputChannels near 2^16 can otherwise wrap these u32
  // products below, bypassing the size checks and letting SetSize
  // attempt an 17 GB allocation. Also reject pathological channel
  // counts early: iccMAX does not mandate a tight per-element cap,
  // but 255 is already far beyond any legitimate profile.
  static const icUInt16Number kMaxMatrixChannels = 255;
  if (nInputChannels > kMaxMatrixChannels ||
      nOutputChannels > kMaxMatrixChannels)
    return false;

  icUInt64Number matrixBytes =
      static_cast<icUInt64Number>(nInputChannels) *
      static_cast<icUInt64Number>(nOutputChannels) *
      sizeof(icFloatNumber);
  icUInt64Number constBytes =
      static_cast<icUInt64Number>(nOutputChannels) * sizeof(icFloatNumber);

  if (dataSize >= matrixBytes && dataSize < matrixBytes + constBytes) {
    //Matrix with no constants
    if (!SetSize(nInputChannels, nOutputChannels, false))
      return false;

    if (!m_pMatrix)
      return false;

    //Read Matrix data
    if (pIO->ReadFloat32Float(m_pMatrix, m_size) != m_size)
      return false;
  }
  else if (dataSize < matrixBytes && dataSize >= constBytes) {
    //Constants with no matrix
    if (!SetSize(0, nOutputChannels))
      return false;

    m_nInputChannels = nInputChannels;

    //Read Constant data
    if (pIO->ReadFloat32Float(m_pConstants, m_nOutputChannels)!=m_nOutputChannels)
      return false;
  }
  else {
    if (matrixBytes > dataSize ||
        matrixBytes + constBytes > dataSize)
      return false;

    //Matrix with constants
    if (!SetSize(nInputChannels, nOutputChannels))
      return false;

    if (!m_pMatrix) 
      return false;

    if ((m_size + nOutputChannels)*sizeof(icFloat32Number) > dataSize)
      return false;

    //Read Matrix data
    if (pIO->ReadFloat32Float(m_pMatrix, m_size)!= m_size)
      return false;

    //Read Constant data
    if (pIO->ReadFloat32Float(m_pConstants, m_nOutputChannels)!=m_nOutputChannels)
      return false;
  }
  
  return true;
}

/**
 ******************************************************************************
 * Name: CIccMpeMatrix::Write
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
bool CIccMpeMatrix::Write(CIccIO *pIO)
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

  if (m_pMatrix) {
    if (pIO->WriteFloat32Float(m_pMatrix, m_size)!= m_size)
      return false;
  }

  //Write Constant data
  if (m_pConstants) {
    if (pIO->WriteFloat32Float(m_pConstants, m_nOutputChannels)!=m_nOutputChannels)
      return false;
  }
  else {
    //Write zero constants because spec says it they have to be there
    icFloat32Number zero = 0;
    int i;
    for (i = 0; i < m_nOutputChannels; i++) {
      if (!pIO->WriteFloat32Float(&zero, 1))
        return false;
    }
  }

  return true;
}

/**
 ******************************************************************************
 * Name: CIccMpeMatrix::Begin
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
bool CIccMpeMatrix::Begin(icElemInterp /* nInterp */, CIccTagMultiProcessElement * /* pMPE */)
{
  m_bApplyConstants = false;
  if (m_pConstants) {
    int i;
    for (i = 0; i < m_nOutputChannels; i++) {
      if (icNotZero(m_pConstants[i])) {
        m_bApplyConstants = true;
        break;
      }
    }
  }

  if (m_nInputChannels==3 && m_nOutputChannels==3)
    m_type = ic3x3Matrix;
  else if (m_nInputChannels==3 && m_nOutputChannels==4)
    m_type = ic3x4Matrix;
  else if (m_nInputChannels==4 && m_nOutputChannels==3)
    m_type = ic4x3Matrix;
  else if (m_nInputChannels==4 && m_nOutputChannels==4)
    m_type = ic4x4Matrix;
  else
    m_type = icOtherMatrix;

  return true;
}

/**
 ******************************************************************************
 * Name: CIccMpeMatrix::Apply
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
void CIccMpeMatrix::Apply(CIccApplyMpe * /* pApply */, icFloatNumber *dstPixel, const icFloatNumber *srcPixel) const
{
  icFloatNumber *data = m_pMatrix;
  if (data) {
    if (m_bApplyConstants) {
      switch (m_type) {
        case ic3x3Matrix:
          dstPixel[0] = data[ 0]*srcPixel[0] + data[ 1]*srcPixel[1] + data[ 2]*srcPixel[2] + m_pConstants[0];
          dstPixel[1] = data[ 3]*srcPixel[0] + data[ 4]*srcPixel[1] + data[ 5]*srcPixel[2] + m_pConstants[1];
          dstPixel[2] = data[ 6]*srcPixel[0] + data[ 7]*srcPixel[1] + data[ 8]*srcPixel[2] + m_pConstants[2];
          break;

        case ic3x4Matrix:
          dstPixel[0] = data[ 0]*srcPixel[0] + data[ 1]*srcPixel[1] + data[ 2]*srcPixel[2] + m_pConstants[0];
          dstPixel[1] = data[ 3]*srcPixel[0] + data[ 4]*srcPixel[1] + data[ 5]*srcPixel[2] + m_pConstants[1];
          dstPixel[2] = data[ 6]*srcPixel[0] + data[ 7]*srcPixel[1] + data[ 8]*srcPixel[2] + m_pConstants[2];
          dstPixel[3] = data[ 9]*srcPixel[0] + data[10]*srcPixel[1] + data[11]*srcPixel[2] + m_pConstants[3];
          break;

        case ic4x3Matrix:
          dstPixel[0] = data[ 0]*srcPixel[0] + data[ 1]*srcPixel[1] + data[ 2]*srcPixel[2] + data[ 3]*srcPixel[3] + m_pConstants[0];
          dstPixel[1] = data[ 4]*srcPixel[0] + data[ 5]*srcPixel[1] + data[ 6]*srcPixel[2] + data[ 7]*srcPixel[3] + m_pConstants[1];
          dstPixel[2] = data[ 8]*srcPixel[0] + data[ 9]*srcPixel[1] + data[10]*srcPixel[2] + data[11]*srcPixel[3] + m_pConstants[2];
          break;

        case ic4x4Matrix:
          dstPixel[0] = data[ 0]*srcPixel[0] + data[ 1]*srcPixel[1] + data[ 2]*srcPixel[2] + data[ 3]*srcPixel[3] + m_pConstants[0];
          dstPixel[1] = data[ 4]*srcPixel[0] + data[ 5]*srcPixel[1] + data[ 6]*srcPixel[2] + data[ 7]*srcPixel[3] + m_pConstants[1];
          dstPixel[2] = data[ 8]*srcPixel[0] + data[ 9]*srcPixel[1] + data[10]*srcPixel[2] + data[11]*srcPixel[3] + m_pConstants[2];
          dstPixel[3] = data[12]*srcPixel[0] + data[13]*srcPixel[1] + data[14]*srcPixel[2] + data[15]*srcPixel[3] + m_pConstants[3];
          break;
      
        case icOtherMatrix:
        default:
          {
            for (int j=0; j < m_nOutputChannels; ++j) {
              icFloatNumber accum = m_pConstants[j];
              for (int i=0; i < m_nInputChannels; ++i) {
                accum += data[i] * srcPixel[i];
              }
              dstPixel[j] = accum;
              data += m_nInputChannels;
            }
          }
          break;
      }
    }
    else {
      switch (m_type) {
        case ic3x3Matrix:
          dstPixel[0] = data[0] * srcPixel[0] + data[1] * srcPixel[1] + data[2] * srcPixel[2];
          dstPixel[1] = data[3] * srcPixel[0] + data[4] * srcPixel[1] + data[5] * srcPixel[2];
          dstPixel[2] = data[6] * srcPixel[0] + data[7] * srcPixel[1] + data[8] * srcPixel[2];
          break;

        case ic3x4Matrix:
          dstPixel[0] = data[0] * srcPixel[0] + data[1] * srcPixel[1] + data[2] * srcPixel[2];
          dstPixel[1] = data[3] * srcPixel[0] + data[4] * srcPixel[1] + data[5] * srcPixel[2];
          dstPixel[2] = data[6] * srcPixel[0] + data[7] * srcPixel[1] + data[8] * srcPixel[2];
          dstPixel[3] = data[9] * srcPixel[0] + data[10] * srcPixel[1] + data[11] * srcPixel[2];
          break;

        case ic4x3Matrix:
          dstPixel[0] = data[0] * srcPixel[0] + data[1] * srcPixel[1] + data[2] * srcPixel[2] + data[3] * srcPixel[3];
          dstPixel[1] = data[4] * srcPixel[0] + data[5] * srcPixel[1] + data[6] * srcPixel[2] + data[7] * srcPixel[3];
          dstPixel[2] = data[8] * srcPixel[0] + data[9] * srcPixel[1] + data[10] * srcPixel[2] + data[11] * srcPixel[3];
          break;

        case ic4x4Matrix:
          dstPixel[0] = data[0] * srcPixel[0] + data[1] * srcPixel[1] + data[2] * srcPixel[2] + data[3] * srcPixel[3];
          dstPixel[1] = data[4] * srcPixel[0] + data[5] * srcPixel[1] + data[6] * srcPixel[2] + data[7] * srcPixel[3];
          dstPixel[2] = data[8] * srcPixel[0] + data[9] * srcPixel[1] + data[10] * srcPixel[2] + data[11] * srcPixel[3];
          dstPixel[3] = data[12] * srcPixel[0] + data[13] * srcPixel[1] + data[14] * srcPixel[2] + data[15] * srcPixel[3];
          break;

        case icOtherMatrix:
        default:
          {
            for (int j = 0; j < m_nOutputChannels; ++j) {
              icFloatNumber accum = 0.0f;
              for (int i = 0; i < m_nInputChannels; ++i) {
                accum += data[i] * srcPixel[i];
              }
              dstPixel[j] = accum;
              data += m_nInputChannels;
            }
          }
          break;
      }
    }
  }
  else if (m_bApplyConstants) {
    memcpy(dstPixel, m_pConstants, m_nOutputChannels*sizeof(icFloatNumber));
  }
  else {
    memset(dstPixel, 0, m_nOutputChannels * sizeof(icFloatNumber));
  }
}

/**
 ******************************************************************************
 * Name: CIccMpeMatrix::Validate
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
icValidateStatus CIccMpeMatrix::Validate(std::string sigPath, std::string &sReport, const CIccTagMultiProcessElement* pMPE/*=NULL*/, const CIccProfile *pProfile/*=NULL*/) const
{
  std::string mpeSigPath = sigPath + icGetSigPath(GetType());
  icValidateStatus rv = CIccMultiProcessElement::Validate(sigPath, sReport, pMPE, pProfile);
  
  if (!m_pConstants) {
    CIccInfo Info;
    std::string sSigPathName = Info.GetSigPathName(mpeSigPath);

    sReport += icMsgValidateCriticalError;
    sReport += sSigPathName;
    sReport += " - Has Empty Matrix Constant data!\n";
    return icValidateCriticalError;
  }

  return rv;
}


static icFloatNumber NoClip(icFloatNumber v)
{
  if (std::isnan(v))
    return icFloatNumber(0);
  if (std::isinf(v))
    return icFloatNumber(1000);  // value chosen arbitrarily, but doesn't overflow integer types
  return v;
}

// this isn't used yet, but want to have it ready
// static icFloatNumber RealUnitClip(icFloatNumber v)
// {
//   if (std::isnan(v))
//     return icFloatNumber(0);
//   if (std::isinf(v))
//     return icFloatNumber(1.0);
//   if (v < 0.0)
//     return 0.0;
//   if (v > 1.0)
//   return v;
// }

/**
 ******************************************************************************
 * Name: CIccMpeCLUT::CIccMpeCLUT
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccMpeCLUT::CIccMpeCLUT()
{
  m_pCLUT = NULL;
  m_nInputChannels = 0;
  m_nOutputChannels = 0;
  m_interpType  = ic1dInterp;
  m_nReserved = 0;
}

/**
 ******************************************************************************
 * Name: CIccMpeCLUT::CIccMpeCLUT
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccMpeCLUT::CIccMpeCLUT(const CIccMpeCLUT &clut)
{
  if (clut.m_pCLUT)
    m_pCLUT = new CIccCLUT(*clut.m_pCLUT);
  else
    m_pCLUT = NULL;

  m_nReserved = clut.m_nReserved;
  m_nInputChannels = clut.m_nInputChannels;
  m_nOutputChannels = clut.m_nOutputChannels;
  m_interpType = ic1dInterp;
}

/**
 ******************************************************************************
 * Name: &CIccMpeCLUT::operator=
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccMpeCLUT &CIccMpeCLUT::operator=(const CIccMpeCLUT &clut)
{
  if (&clut == this)
    return *this;

  delete m_pCLUT;

  if (clut.m_pCLUT)
    m_pCLUT = new CIccCLUT(*clut.m_pCLUT);
  else
    m_pCLUT = NULL;

  m_nReserved = clut.m_nReserved;
  m_nInputChannels = clut.m_nInputChannels;
  m_nOutputChannels = clut.m_nOutputChannels;

  return *this;
}

/**
 ******************************************************************************
 * Name: CIccMpeCLUT::~CIccMpeCLUT
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccMpeCLUT::~CIccMpeCLUT()
{
  delete m_pCLUT;
}

/**
 ******************************************************************************
 * Name: CIccMpeCLUT::SetCLUT
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
void CIccMpeCLUT::SetCLUT(CIccCLUT *pCLUT)
{
  // Reinstalling the table this element already owns is a no-op.  Deleting it
  // first would free the object the lines below then dereference, and leave
  // m_pCLUT dangling for the destructor; GetCLUT() hands the member out, so
  // SetCLUT(GetCLUT()) is reachable from any caller.  The channel counts
  // already describe this table -- every path that sets m_pCLUT derives them
  // from the same CIccCLUT -- so there is nothing left to refresh.
  if (m_pCLUT == pCLUT)
    return;

  delete m_pCLUT;

  m_pCLUT = pCLUT;
  if (pCLUT) {
    pCLUT->SetClipFunc(NoClip);
    m_nInputChannels = pCLUT->GetInputDim();
    m_nOutputChannels = pCLUT->GetOutputChannels();
  }
}

/**
 ******************************************************************************
 * Name: CIccMpeCLUT::Describe
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
void CIccMpeCLUT::Describe(std::string &sDescription, int nVerboseness)
{
  if (m_pCLUT) {
    m_pCLUT->DumpLut(sDescription, "ELEM_CLUT", icSigUnknownData, icSigUnknownData, nVerboseness);
  }
}

/**
 ******************************************************************************
 * Name: CIccMpeCLUT::Read
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
bool CIccMpeCLUT::Read(icUInt32Number size, CIccIO *pIO)
{
  icTagTypeSignature sig;
  
  icUInt32Number headerSize = sizeof(icTagTypeSignature) + 
    sizeof(icUInt32Number) + 
    sizeof(icUInt16Number) + 
    sizeof(icUInt16Number) + 
    16 * sizeof(icUInt8Number);

  if (headerSize > size)
    return false;

  icUInt32Number dataSize = size - headerSize;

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

  icUInt8Number gridPoints[16];

  if (pIO->Read8(gridPoints, 16)!=16) {
    return false;
  }

  size_t nPoints = (size_t)m_nInputChannels * m_nOutputChannels;

  if (m_nInputChannels > 16 || nPoints > dataSize || nPoints * sizeof (icFloat32Number) > dataSize)
    return false;

  m_pCLUT = new (std::nothrow) CIccCLUT((icUInt8Number)m_nInputChannels, (icUInt16Number)m_nOutputChannels, 4);

  if (!m_pCLUT)
    return false;

  m_pCLUT->SetClipFunc(NoClip);

  // The GetData(0) check below turns a refused Init() into a failed Read() only
  // because Init() leaves m_pData NULL and GetData(0) is &m_pData[0]. State the
  // rejection where it happens instead of relying on that; CIccMpeExtCLUT::Read
  // further down this file already does.
  // Bound the grid by the float32 data the element holds: without a bound,
  // Init() allocated whatever the grid points asked for, up to 16 GB, before
  // the read below found the data missing (#3176).
  if (!m_pCLUT->Init(gridPoints, dataSize, sizeof(icFloat32Number)))
    return false;

  icFloatNumber *pData = m_pCLUT->GetData(0);

  if (!pData)
    return false;

  nPoints = (size_t)m_pCLUT->NumPoints()*m_nOutputChannels;

  if (pIO->ReadFloat32Float(pData,nPoints)!= nPoints)
    return false;
  
  return true;
}

/**
 ******************************************************************************
 * Name: CIccMpeCLUT::Write
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
bool CIccMpeCLUT::Write(CIccIO *pIO)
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

  if (m_pCLUT) {
    icUInt8Number gridPoints[16];
    int i;

    for (i=0; i<16; i++)
      gridPoints[i] = m_pCLUT->GridPoint(i);

    if (pIO->Write8(gridPoints, 16)!=16)
      return false;

    icFloatNumber *pData = m_pCLUT->GetData(0);
    size_t nPoints = (size_t)m_pCLUT->NumPoints()*m_nOutputChannels;

    if (pIO->WriteFloat32Float(pData, nPoints) != nPoints) 
      return false;
  }

  return true;
}

/**
 ******************************************************************************
 * Name: CIccMpeCLUT::Begin
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
bool CIccMpeCLUT::Begin(icElemInterp nInterp, CIccTagMultiProcessElement * /* pMPE */)
{
  if (!m_pCLUT)
    return false;

  // m_interpType is chosen from m_nInputChannels below, but every interpolator
  // it selects walks the CLUT's own m_nInput. The two are only guaranteed equal
  // when the element came from Read(), which bounds the count before narrowing
  // it to the CLUT's icUInt8Number. An element built by a parser sets
  // m_nInputChannels from its own source and lets the same narrowing happen
  // separately when it constructs the CLUT, so a declared 257 could leave a
  // one-dimensional CLUT under an element claiming 257 channels. Compare them
  // here, where every apply path passes regardless of how the element was
  // built.
  if (m_pCLUT->GetInputDim() != m_nInputChannels)
    return false;

  if (!m_pCLUT->Begin())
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
  return true;
}

/**
 ******************************************************************************
 * Name: CIccMpeCLUT::Apply
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
void CIccMpeCLUT::Apply(CIccApplyMpe *pApply, icFloatNumber *dstPixel, const icFloatNumber *srcPixel) const
{
  const CIccCLUT *pCLUT = m_pCLUT;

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
    CIccApplyMpeCLUT* pApplyCLUT = (CIccApplyMpeCLUT*)pApply;
    pCLUT->InterpND(dstPixel, srcPixel, pApplyCLUT->m_pApply);
    break;
  }
}

/**
 ******************************************************************************
 * Name: CIccMpeCLUT::Validate
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
icValidateStatus CIccMpeCLUT::Validate(std::string sigPath, std::string &sReport, const CIccTagMultiProcessElement* pMPE/*=NULL*/, const CIccProfile *pProfile/*=NULL*/) const
{
  std::string mpeSigPath = sigPath + icGetSigPath(GetType());
  icValidateStatus rv = CIccMultiProcessElement::Validate(sigPath, sReport, pMPE, pProfile);

  if (!m_pCLUT) {
    CIccInfo Info;
    std::string sSigPathName = Info.GetSigPathName(mpeSigPath);

    sReport += icMsgValidateCriticalError;
    sReport += sSigPathName;
    sReport += " - Has No CLUT!\n";
    return icValidateCriticalError;
  }

  return rv;
}


/**
******************************************************************************
* Name: CIccMpeCLUT::Begin
*
* Purpose:
*
* Args:
*
* Return:
******************************************************************************/
CIccApplyMpe* CIccMpeCLUT::GetNewApply(CIccApplyTagMpe* /* pApplyTag */)
{
  if (!m_pCLUT) {
    return NULL;
  }
  
  CIccApplyCLUT* pApply = m_pCLUT->GetNewApply();
  if (!pApply)
    return NULL;

  CIccApplyMpeCLUT * rv = new (std::nothrow) CIccApplyMpeCLUT(this, pApply);
  if (!rv)
    delete pApply;

  return rv;
}

/**
**************************************************************************
* Name: CIccApplyMpeCLUT::CIccApplyMpeCLUT
*
* Purpose:
*  Constructor
**************************************************************************
*/
CIccApplyMpeCLUT::CIccApplyMpeCLUT(CIccMultiProcessElement* pElem, CIccApplyCLUT *pApply) : CIccApplyMpe(pElem)
{
  m_pApply = pApply;
}


/**
**************************************************************************
* Name: CIccApplyMpeCLUT::~CIccApplyMpeCLUT
*
* Purpose:
*  Destructor
**************************************************************************
*/
CIccApplyMpeCLUT::~CIccApplyMpeCLUT()
{
  delete m_pApply;
}


/**
******************************************************************************
* Name: CIccMpeExtCLUT::CIccMpeExtCLUT
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
CIccMpeExtCLUT::CIccMpeExtCLUT()
{
  m_pCLUT = NULL;
  m_nInputChannels = 0;
  m_nOutputChannels = 0;

  m_nReserved = 0;
  m_nReserved2 = 0;

  m_storageType = icValueTypeFloat32;
}

/**
******************************************************************************
* Name: CIccMpeExtCLUT::CIccMpeExtCLUT
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
CIccMpeExtCLUT::CIccMpeExtCLUT(const CIccMpeExtCLUT &clut) : CIccMpeCLUT(clut)
{
  m_nReserved2 = clut.m_nReserved2;
  m_storageType = clut.m_storageType;
}

/**
******************************************************************************
* Name: &CIccMpeExtCLUT::operator=
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
CIccMpeExtCLUT &CIccMpeExtCLUT::operator=(const CIccMpeExtCLUT &clut)
{
  CIccMpeCLUT::operator=(clut);

  m_nReserved2 = clut.m_nReserved2;
  m_storageType = clut.m_storageType;

  return *this;
}

/**
******************************************************************************
* Name: CIccMpeExtCLUT::Describe
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
void CIccMpeExtCLUT::Describe(std::string &sDescription, int nVerboseness)
{
  if (m_pCLUT) {
    const size_t descSize = 256;
    char desc[descSize];
    snprintf(desc, descSize, "EXT_ELEM_CLUT(%d)", m_storageType);

    m_pCLUT->DumpLut(sDescription, desc, icSigUnknownData, icSigUnknownData, nVerboseness);
  }
}

/**
******************************************************************************
* Name: CIccMpeExtCLUT::SetStorageType
*
* Purpose:
*  Sets storage type of the data stored in the CLUT
*
* Args:
*  nStorageType is type of data to use
*
* Return:
*  true if valid storage type, false otherwise
******************************************************************************/
bool CIccMpeExtCLUT::SetStorageType(icUInt16Number nStorateType)
{
  m_storageType = nStorateType;

  switch (nStorateType) {
  case icValueTypeUInt8:
  case icValueTypeUInt16:
  case icValueTypeFloat16:
  case icValueTypeFloat32:
    return true;
  }
  return false;
}


/**
******************************************************************************
* Name: CIccMpeExtCLUT::Read
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
bool CIccMpeExtCLUT::Read(icUInt32Number size, CIccIO *pIO)
{
  icTagTypeSignature sig;

  icUInt32Number headerSize = sizeof(icTagTypeSignature) + 
    sizeof(icUInt32Number) + 
    sizeof(icUInt16Number) + 
    sizeof(icUInt16Number) + 
    sizeof(icUInt16Number) +
    sizeof(icUInt16Number) +
    16 * sizeof(icUInt8Number);

  if (headerSize > size)
    return false;

  icUInt32Number dataSize = size - headerSize;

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

  if (!pIO->Read16(&m_storageType))
    return false;

  if (!pIO->Read16(&m_nReserved2))
    return false;

  icUInt8Number gridPoints[16];

  if (pIO->Read8(gridPoints, 16)!=16) {
    return false;
  }

  icUInt32Number nPoints = (icUInt32Number)m_nInputChannels * m_nOutputChannels;

  if (m_nInputChannels > 16 || nPoints > dataSize)
    return false;
  
  m_pCLUT = new (std::nothrow) CIccCLUT((icUInt8Number)m_nInputChannels,
                                        (icUInt16Number)m_nOutputChannels, 4);
  if (!m_pCLUT)
    return false;

  m_pCLUT->SetClipFunc(NoClip);

  if (!m_pCLUT->Init(gridPoints, dataSize, icGetStorageTypeBytes(m_storageType)))
    return false;

  icFloatNumber *pData = m_pCLUT->GetData(0);

  if (!pData)
    return false;

  nPoints = m_pCLUT->NumPoints()*m_nOutputChannels;

  if (nPoints > dataSize)
    return false;

  switch(m_storageType) {
    case icValueTypeUInt8:
    // ERROR - comparing integers of different signs!
      if (pIO->ReadUInt8Float(pData,nPoints)!= nPoints)
        return false;
      break;

    case icValueTypeUInt16:
      if (nPoints * 2 > dataSize)
        return false;

    // ERROR - comparing integers of different signs!
      if (pIO->ReadUInt16Float(pData,nPoints)!= nPoints)
        return false;
      break;

    case icValueTypeFloat16:
      if (nPoints * 2 > dataSize)
        return false;

    // ERROR - comparing integers of different signs!
      if (pIO->ReadFloat16Float(pData,nPoints)!= nPoints)
        return false;
      break;

    case icValueTypeFloat32:
    // ERROR - comparing integers of different signs!
      if (pIO->ReadFloat32Float(pData,nPoints)!= nPoints)
        return false;
      break;

    default:
      return false;
  }
  return true;
}

/**
******************************************************************************
* Name: CIccMpeExtCLUT::Write
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
bool CIccMpeExtCLUT::Write(CIccIO *pIO)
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

  if (!pIO->Write16(&m_storageType))
    return false;

  if (!pIO->Write16(&m_nReserved2))
    return false;

  if (m_pCLUT) {
    icUInt8Number gridPoints[16];
    int i;

    for (i=0; i<16; i++)
      gridPoints[i] = m_pCLUT->GridPoint(i);

    if (pIO->Write8(gridPoints, 16)!=16)
      return false;

    icFloatNumber *pData = m_pCLUT->GetData(0);
    size_t nPoints = (size_t)m_pCLUT->NumPoints()*m_nOutputChannels;

    switch(m_storageType) {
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

  return true;
}


/**
******************************************************************************
* Name: CIccMpeExtCLUT::Validate
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
icValidateStatus CIccMpeExtCLUT::Validate(std::string sigPath, std::string &sReport, const CIccTagMultiProcessElement* pMPE/*=NULL*/, const CIccProfile *pProfile/*=NULL*/) const
{
  std::string mpeSigPath = sigPath + icGetSigPath(GetType());
  icValidateStatus rv = CIccMpeCLUT::Validate(sigPath, sReport, pMPE, pProfile);

  if (m_storageType>icMaxValueType) {
    CIccInfo Info;
    std::string sSigPathName = Info.GetSigPathName(mpeSigPath);

    sReport += icMsgValidateCriticalError;
    sReport += sSigPathName;
    sReport += " - Invalid value type!\n";
    return icValidateCriticalError;
  }

  return rv;
}


CIccMpeCAM::CIccMpeCAM()
{
  m_pCAM = NULL;
  m_nInputChannels = 3;
  m_nOutputChannels = 3;
  m_nReserved = 0;
}

CIccMpeCAM::~CIccMpeCAM()
{
  delete m_pCAM;
}

bool CIccMpeCAM::Read(icUInt32Number size, CIccIO *pIO)
{
  icElemTypeSignature sig;

  icUInt32Number headerSize = sizeof(icTagTypeSignature) + 
    sizeof(icUInt32Number) + 
    sizeof(icUInt16Number)*2 + 
    8 * sizeof(icFloat32Number);

  if (headerSize > size)
    return false;

  if (!pIO) {
    return false;
  }

  if (!pIO->Read32(&sig))
    return false;

  if (sig!=GetType())
    return false;

  if (!pIO->Read32(&m_nReserved))
    return false;

  if (!pIO->Read16(&m_nInputChannels))
    return false;

  if (!pIO->Read16(&m_nOutputChannels))
    return false;

  icFloatNumber param[8];

  if (pIO->ReadFloat32Float(param, 8)!=8)
    return false;

  delete m_pCAM;

  m_pCAM = new (std::nothrow) CIccCamConverter;
  if (!m_pCAM)
    return false;

  m_pCAM->SetParameter_WhitePoint(&param[0]);
  m_pCAM->SetParameter_La(param[3]);
  m_pCAM->SetParameter_Yb(param[4]);
  m_pCAM->SetParameter_C(param[5]);
  m_pCAM->SetParameter_Nc(param[6]);
  m_pCAM->SetParameter_F(param[7]);

  return true;
}

bool CIccMpeCAM::Write(CIccIO *pIO)
{
  if (!m_pCAM)
    return false;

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


  icFloatNumber param[8];

  m_pCAM->GetParameter_WhitePoint(&param[0]); //sets param[0], param[1], and param[2]
  param[3] = m_pCAM->GetParameter_La();
  param[4] = m_pCAM->GetParameter_Yb();
  param[5] = m_pCAM->GetParameter_C();
  param[6] = m_pCAM->GetParameter_Nc();
  param[7] = m_pCAM->GetParameter_F();

  if (pIO->WriteFloat32Float(&param, 8)!=8)
    return false;

  return true;
}

bool CIccMpeCAM::Begin(icElemInterp /* nInterp */, CIccTagMultiProcessElement * /* pMPE */ )
{
  if (!m_pCAM)
    return false;

  // Moved here from CIccMpeJabToXYZ::Apply and CIccMpeXYZToJab::Apply, which each
  // re-tested it on every pixel. Both convert through a three-component CAM, so
  // any other channel count is an element this class cannot apply; refusing it
  // here is what lets Apply() run unguarded.
  if (m_nInputChannels != 3 || m_nOutputChannels != 3)
    return false;

  icFloatNumber surround = m_pCAM->GetParameter_C();
  return std::isfinite((double)surround) && surround >= 0.0f && surround <= 1.0f;
}

void CIccMpeCAM::SetCAM(CIccCamConverter *pCAM)
{
  // Reinstalling the converter this element already owns is a no-op; deleting
  // it first would leave m_pCAM dangling and delete it a second time in the
  // destructor.  GetCAM() makes SetCAM(GetCAM()) reachable from any caller.
  if (m_pCAM == pCAM)
    return;

  delete m_pCAM;
  m_pCAM = pCAM;
}

void CIccMpeCAM::Describe(std::string &sDescription, int /* nVerboseness */)
{
  sDescription += "Begin ";
  sDescription += GetXformName();
  sDescription += "\n";

  if (m_pCAM) {
    const size_t lineSize = 256;
    char line[lineSize];

    icFloatNumber xyz[3];
    m_pCAM->GetParameter_WhitePoint(xyz);
    snprintf(line, lineSize, "WhitePoint (X=%f, Y=%f, Z=%f)\n", xyz[0], xyz[1], xyz[2]);
    sDescription += line;

    snprintf(line, lineSize, "Luminance(La)=%f cd/m^2\n", m_pCAM->GetParameter_La());
    sDescription += line;

    snprintf(line, lineSize, "Background Luminance(Yb)=%f cd/m^2\n", m_pCAM->GetParameter_Yb());
    sDescription += line;

    snprintf(line, lineSize, "Impact Surround(C)=%f\n", m_pCAM->GetParameter_C());
    sDescription += line;

    snprintf(line, lineSize, "Chromatic Induction Factor(Nc)=%f\n", m_pCAM->GetParameter_Nc());
    sDescription += line;

    snprintf(line, lineSize, "Adaptation Factor(F)=%f\n", m_pCAM->GetParameter_F());
    sDescription += line;

  }
  sDescription += "End";
  sDescription += GetXformName();
  sDescription += "\n";
}


icValidateStatus CIccMpeCAM::Validate(std::string /* sigPath */, std::string &sReport, const CIccTagMultiProcessElement* /* pMPE =NULL*/, const CIccProfile * /* pProfile =NULL*/) const
{
  icValidateStatus rv = icValidateOK;

  if (m_nInputChannels!=3) {
    sReport += icMsgValidateCriticalError;
    sReport += "CAM Element Must have 3 input channels\n";
    rv = icMaxStatus(icValidateCriticalError, rv);
  }
  if (m_nOutputChannels!=3) {
    sReport += icMsgValidateCriticalError;
    sReport += "CAM Element Must have 3 output channels";
    return icMaxStatus(icValidateCriticalError, rv);
  }
  if (!m_pCAM) {
    sReport += icMsgValidateCriticalError;
    sReport += "Invalid CAM";
    return icMaxStatus(icValidateCriticalError, rv);
  }

  icFloatNumber surround = m_pCAM->GetParameter_C();
  if (!std::isfinite((double)surround) || surround < 0.0f || surround > 1.0f) {
    sReport += icMsgValidateCriticalError;
    sReport += "CAM Element Impact Surround must be in [0.0, 1.0]\n";
    rv = icMaxStatus(icValidateCriticalError, rv);
  }

  return rv;
}

CIccMpeJabToXYZ::CIccMpeJabToXYZ() : CIccMpeCAM()
{
}

CIccMpeJabToXYZ::CIccMpeJabToXYZ(const CIccMpeJabToXYZ &cam)
{
  if (cam.m_pCAM) {
    m_pCAM = new CIccCamConverter();
    icFloatNumber xyz[3];
    cam.m_pCAM->GetParameter_WhitePoint(xyz);
    m_pCAM->SetParameter_WhitePoint(xyz);
    m_pCAM->SetParameter_La(cam.m_pCAM->GetParameter_La());
    m_pCAM->SetParameter_Yb(cam.m_pCAM->GetParameter_Yb());
    m_pCAM->SetParameter_C(cam.m_pCAM->GetParameter_C());
    m_pCAM->SetParameter_Nc(cam.m_pCAM->GetParameter_Nc());
    m_pCAM->SetParameter_F(cam.m_pCAM->GetParameter_F());
  }
  else
    m_pCAM = NULL;
}

CIccMpeJabToXYZ &CIccMpeJabToXYZ::operator=(const CIccMpeJabToXYZ &cam)
{
  if (this == &cam)
    return *this;

  if (cam.m_pCAM) {
    delete m_pCAM;

    m_pCAM = new CIccCamConverter();
    icFloatNumber xyz[3];
    
    cam.m_pCAM->GetParameter_WhitePoint(xyz);
    m_pCAM->SetParameter_WhitePoint(xyz);
    m_pCAM->SetParameter_La(cam.m_pCAM->GetParameter_La());
    m_pCAM->SetParameter_Yb(cam.m_pCAM->GetParameter_Yb());
    m_pCAM->SetParameter_C(cam.m_pCAM->GetParameter_C());
    m_pCAM->SetParameter_Nc(cam.m_pCAM->GetParameter_Nc());
    m_pCAM->SetParameter_F(cam.m_pCAM->GetParameter_F());
  }
  else
    m_pCAM = NULL;

  return *this;
}

CIccMpeJabToXYZ::~CIccMpeJabToXYZ()
{
}

void CIccMpeJabToXYZ::Apply(CIccApplyMpe * /* pApply */, icFloatNumber *dstPixel, const icFloatNumber *srcPixel) const
{
  // No guards: CIccMpeCAM::Begin() refuses a null m_pCAM and a channel count
  // other than 3, and an element whose Begin() failed is never applied. The
  // buffers come from the caller's own storage, so they cannot be null. All of
  // this was re-established on every pixel.
  m_pCAM->JabToXYZ(srcPixel, dstPixel, 1);
}

CIccMpeXYZToJab::CIccMpeXYZToJab() : CIccMpeCAM()
{
}

CIccMpeXYZToJab::CIccMpeXYZToJab(const CIccMpeXYZToJab &cam)
{
  if (cam.m_pCAM) {
    m_pCAM = new CIccCamConverter();
    icFloatNumber xyz[3];

    cam.m_pCAM->GetParameter_WhitePoint(xyz);
    m_pCAM->SetParameter_WhitePoint(xyz);
    m_pCAM->SetParameter_La(cam.m_pCAM->GetParameter_La());
    m_pCAM->SetParameter_Yb(cam.m_pCAM->GetParameter_Yb());
    m_pCAM->SetParameter_C(cam.m_pCAM->GetParameter_C());
    m_pCAM->SetParameter_Nc(cam.m_pCAM->GetParameter_Nc());
    m_pCAM->SetParameter_F(cam.m_pCAM->GetParameter_F());
  }
  else
    m_pCAM = NULL;
}

CIccMpeXYZToJab &CIccMpeXYZToJab::operator=(const CIccMpeXYZToJab &cam)
{
  if (this == &cam)
    return *this;

  if (cam.m_pCAM) {
    delete m_pCAM;

    m_pCAM = new CIccCamConverter();
    icFloatNumber xyz[3];

    cam.m_pCAM->GetParameter_WhitePoint(xyz);
    m_pCAM->SetParameter_WhitePoint(xyz);
    m_pCAM->SetParameter_La(cam.m_pCAM->GetParameter_La());
    m_pCAM->SetParameter_Yb(cam.m_pCAM->GetParameter_Yb());
    m_pCAM->SetParameter_C(cam.m_pCAM->GetParameter_C());
    m_pCAM->SetParameter_Nc(cam.m_pCAM->GetParameter_Nc());
    m_pCAM->SetParameter_F(cam.m_pCAM->GetParameter_F());
  }
  else
    m_pCAM = NULL;

  return *this;
}

CIccMpeXYZToJab::~CIccMpeXYZToJab()
{
}

void CIccMpeXYZToJab::Apply(CIccApplyMpe * /* pApply */, icFloatNumber *dstPixel, const icFloatNumber *srcPixel) const
{
  // No guards: CIccMpeCAM::Begin() refuses a null m_pCAM and a channel count
  // other than 3, and an element whose Begin() failed is never applied. The
  // buffers come from the caller's own storage, so they cannot be null. All of
  // this was re-established on every pixel.
  m_pCAM->XYZToJab(srcPixel, dstPixel, 1);
}


#ifdef USEICCDEVNAMESPACE
} //namespace iccDEV
#endif
