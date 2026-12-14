/*
    File:       IccUtil.cpp

    Contains:   Implementation of utility classes/functions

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

#include "IccIO.h"
#include "IccUtil.h"
#include "IccTagFactory.h"
#include "IccStructFactory.h"
#include "IccArrayFactory.h"
#include "IccMpeFactory.h"
#include "IccDefs.h"
#include "IccConvertUTF.h"
#include <cstdlib>
#include <memory.h>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstring>
#include <time.h>
#include <cwchar>

#define PI 3.1415926535897932384626433832795

#ifdef USEICCDEVNAMESPACE
namespace iccDEV {
#endif

ICCPROFLIB_DATA_API const char *icMsgValidateWarning = "Warning! - ";
ICCPROFLIB_DATA_API const char *icMsgValidateNonCompliant = "NonCompliant! - ";
ICCPROFLIB_DATA_API const char *icMsgValidateCriticalError = "Error! - ";
ICCPROFLIB_DATA_API const char* icMsgValidateInformation = "Information - ";


/**
 ******************************************************************************
* Name: icRealloc
* 
* Purpose: realloc memory allocated by malloc or calloc freeing old memory on
*  failure.
* 
* Args:
*  ptr - memory block to realloc
*  size - new size of memory block
* 
* Return: 
*  pointer to reallocated memory block or NULL on failure.  Old memory is
*  released on error.
******************************************************************************
*/void* icRealloc(void *ptr, size_t size)
{
  void *nptr;
  
  if (size == 0) {
    free(ptr);
    return NULL;
  }
  
  if (ptr)
    nptr = realloc(ptr, size);
  else
    nptr = malloc(size);

  if (!nptr)
    free(ptr);

  return nptr;
}


/**
******************************************************************************
* Name: icIsNear
*
* Purpose: Checks if two numbers are close to each other in value
*
* Args:
*  v1 - first value
*  v2 - second value
*  range - 
*
* Return:
*  true if v1 is near v2 within range
******************************************************************************
*/
bool icIsNear(icFloatNumber v1, icFloatNumber v2, icFloatNumber nearRange /* = 1.0e-8 */)
{
  return fabs(v1 - v2) <= nearRange;
}


/**
******************************************************************************
* Name: icValidTagPos
*
* Purpose: Checks if pos is valid for data within a tag
*
* Args:
*  pos - first value
*  nTagHeaderSize - size of tag header
*  nTagSize - total size of tag data
*
* Return:
*  true pos is valid
******************************************************************************
*/
bool icValidTagPos(const icPositionNumber& pos, size_t nTagHeaderSize, size_t nTagSize, bool bAllowEmpty)
{
  if ((bAllowEmpty && !pos.size) || !pos.offset)
    return true;

  if (pos.offset < nTagHeaderSize)
    return false;
  
  if ( ((size_t)pos.offset + pos.size) > nTagSize)
    return false;

  if (!pos.size && !bAllowEmpty)
    return false;

  return true;
}


/**
******************************************************************************
* Name: icValidOverlap
*
* Purpose: Checks if pos overlap is acceptable
*
* Args:
*  pos1 - first positionNumber
*  pos2 - second positionNumber
*  bAllowSame - allow the two positions to start at the same offset, i.e.
*               to reference the same data
*
* Return:
*  true if the ranges are disjoint, or start at the same offset and
*  bAllowSame is set
******************************************************************************
*/
bool icValidOverlap(const icPositionNumber& pos1, const icPositionNumber &pos2, bool bAllowSame)
{
  // Disjoint ranges never conflict.
  if ((icUInt64Number)pos1.offset + pos1.size <= (icUInt64Number)pos2.offset ||
      (icUInt64Number)pos1.offset >= (icUInt64Number)pos2.offset + pos2.size)
    return true;

  // Overlapping ranges are acceptable only when bAllowSame is set and they
  // start at the same offset, i.e. reference the same data.
  //
  // #2731: this also accepted any two overlapping ranges of equal size,
  // whatever their offsets and even with bAllowSame false (the "TODO - double
  // check this logic!" that stood here).
  if (bAllowSame && pos1.offset == pos2.offset)
    return true;

  return false;
}



/**
 ******************************************************************************
* Name: icRoundOffset
* 
* Purpose: Adds offset to floating point value for purposes of rounding
*  by casting to and integer based value
* 
* Args:
*  v - value to offset
* 
* Return: 
*  v with offset added - suitable for casting to some form of integer
******************************************************************************
*/
double icRoundOffset(double v)
{
  if (v < 0.0) 
    return v - 0.5;
  else
    return v + 0.5;
}


/**
 ******************************************************************************
 * Name: icMaxStatus
 * 
 * Purpose: return worst status 
 * 
 * Args:
 *  s1, s2
 * 
 * Return: 
 ******************************************************************************
 */
icValidateStatus icMaxStatus(icValidateStatus s1, icValidateStatus s2)
{
  if (s1>s2)
    return s1;
  return s2;
}

static icInt32Number icHexDigit(icChar digit)
{
  if (digit>='0' && digit<='9')
    return digit-'0';
  if (digit>='A' && digit<='F')
    return digit-'A'+10;
/*  if (digit>='a' && digit<='f')
    return digit-'a'+10;*/
  return -1;
}

bool icIsSpaceCLR(icColorSpaceSignature sig) 
{
  icChar szSig[5] = {0};
  szSig[0] = (icChar)(sig>>24);
  szSig[1] = (icChar)(sig>>16);
  szSig[2] = (icChar)(sig>>8);
  szSig[3] = (icChar)(sig);
  szSig[4] = '\0';

  if (szSig[0]=='n' && szSig[1]=='c')
    return true;
  else if (!strcmp(szSig+1, "CLR")) {
    icInt32Number d0 = icHexDigit(szSig[0]);
    if (d0>=1)
      return true;
  }
  else if (!strcmp(szSig+2, "CL")) {
    icInt32Number d0 = icHexDigit(szSig[0]);
    icInt32Number d1 = icHexDigit(szSig[1]);
    
    if (d0>=0 && d1>=0) {
      icInt32Number n = (d0<<4) + d1;

      if (n>0xf)
        return true;
    }
  }

  return false;
}

void icColorIndexName(icChar *szName, size_t nameSize, icColorSpaceSignature csSig,
                      int nIndex, int nColors, const icChar *szUnknown)
{
  icChar szSig[5] = {0};
  int i;

  if (csSig!=icSigUnknownData) {
    szSig[0] = (icChar)(csSig>>24);
    szSig[1] = (icChar)(csSig>>16);
    szSig[2] = (icChar)(csSig>>8);
    szSig[3] = (icChar)(csSig);
    szSig[4] = '\0';

    for (i=3; i>0; i--) {
      if (szSig[i]==' ')
        szSig[i]='\0';
    }
    if (nColors==1) {
      strncpy(szName, szSig, std::min( size_t(5), nameSize ) );
    }
    else if ((size_t)nColors == strlen(szSig)) {
      snprintf(szName, nameSize, "%s_%c", szSig, szSig[nIndex]);
    }
    else {
      snprintf(szName, nameSize, "%s_%d", szSig, nIndex+1);
    }
  }
  else if (nColors==1) {
    strncpy(szName, szUnknown, std::min( size_t(5), nameSize ));
  }
  else {
    snprintf(szName, nameSize, "%s_%d", szUnknown, nIndex+1);
  }
}

void icColorValue(icChar *szValue, size_t nameSize, icFloatNumber nValue,
                  icColorSpaceSignature csSig, int nIndex,
                  bool bUseLegacy)
{
  if (csSig==icSigLabData) {
    if (!bUseLegacy) {
      if (!nIndex || nIndex>2)
        snprintf(szValue, nameSize, "%7.3lf", nValue * 100.0);
      else
        snprintf(szValue, nameSize, "%8.3lf", nValue * 255.0 - 128.0);
    }
    else {
      if (!nIndex || nIndex>2)
        snprintf(szValue, nameSize, "%7.3lf", nValue * 100.0 * 65535.0 / 65280.0);
      else
        snprintf(szValue, nameSize, "%8.3lf", nValue * 255.0 * 65535.0 / 65280.0 - 128.0);
    }
  }
  else if (csSig==icSigUnknownData) {
    snprintf(szValue, nameSize, "%8.5lf", nValue);
  }
  else {
    snprintf(szValue, nameSize, "%7.3lf", nValue * 100.0);
  }
}

static bool icMatchesD50Component(icS15Fixed16Number value, int tenThousandths)
{
  // ICC.1:2022 4.6 (Table 4) and 7.2.16. Each s15Fixed16Number is
  // value / 65536. Rounding to four decimals puts this scaled difference
  // within half of 65536. Neither half-step is representable for D50.
  // Widen before multiplying so the full signed 15.16 range fits.
  const long long delta = 10000LL * value - 65536LL * tenThousandths;
  return delta >= -32768 && delta < 32768;
}

bool icIsIllumD50(icXYZNumber xyz)
{
  // ICC.1:2022 9.2.36 requires the 7.2.16 PCS white for a display's wtpt.
  return icMatchesD50Component(xyz.X, 9642) &&
         icMatchesD50Component(xyz.Y, 10000) &&
         icMatchesD50Component(xyz.Z, 8249);
}

bool icIsIllumD50Approx(icXYZNumber xyz)
{
  // ICC.2:2023 7.2.18 allows close approximations, including Z = 0.8251.
  // The header/PCC tolerance below is iccDEV policy, separate from v4 wtpt.
  return fabsf(icFtoD(xyz.X) - 0.9642f) < 0.0004f &&
         fabsf(icFtoD(xyz.Y) - 1.0000f) < 0.0004f &&
         fabsf(icFtoD(xyz.Z) - 0.8249f) < 0.0004f;
}

/**
**************************************************************************
* Name: icMatrixInvert3x3
* 
* Purpose: 
*  Inversion of a 3x3 matrix using the Adjoint Cofactor and the determinant of
*  the 3x3 matrix.
*
*  Note: Matrix index positions:
*     0 1 2
*     3 4 5
*     6 7 8
* 
* Args: 
*  M = matrix to invert.
* 
* Return: 
*  true = matrix is invertible and stored back into M, false = matrix is not
*  invertible.
**************************************************************************
*/
bool icMatrixInvert3x3(icFloatNumber *M)
{
  const icFloatNumber epsilon = 1e-8f;

  icFloatNumber m48 = M[4]*M[8];
  icFloatNumber m75 = M[7]*M[5];
  icFloatNumber m38 = M[3]*M[8];
  icFloatNumber m65 = M[6]*M[5];
  icFloatNumber m37 = M[3]*M[7];
  icFloatNumber m64 = M[6]*M[4];

  icFloatNumber det = M[0]*(m48 - m75) - 
    M[1]*(m38 - m65) + 
    M[2]*(m37 - m64);

  if (det>-epsilon && det<epsilon)
    return false;

  icFloatNumber Co[9] = {0};

  Co[0] = +(m48 - m75);
  Co[1] = -(m38 - m65);
  Co[2] = +(m37 - m64);

  Co[3] = -(M[1]*M[8] - M[7]*M[2]);
  Co[4] = +(M[0]*M[8] - M[6]*M[2]);
  Co[5] = -(M[0]*M[7] - M[6]*M[1]);

  Co[6] = +(M[1]*M[5] - M[4]*M[2]);
  Co[7] = -(M[0]*M[5] - M[3]*M[2]);
  Co[8] = +(M[0]*M[4] - M[3]*M[1]);

  M[0] = Co[0] / det;
  M[1] = Co[3] / det;
  M[2] = Co[6] / det;

  M[3] = Co[1] / det;
  M[4] = Co[4] / det;
  M[5] = Co[7] / det;

  M[6] = Co[2] / det;
  M[7] = Co[5] / det;
  M[8] = Co[8] / det;

  return true;
}

/**
**************************************************************************
* Name: icMatrixMultiply3x3
* 
* Purpose: 
*  Multiply two 3x3 matricies resulting in a 3x3 matrix.
*
*  Note: Matrix index positions:
*     0 1 2
*     3 4 5
*     6 7 8
* 
* Args: 
*  result = matrix to recieve result.
*  l = left matrix to multiply (matrix multiplication is order dependent)
*  r = right matrix to multiply (matrix multiplicaiton is order dependent)
*
**************************************************************************
*/
void icMatrixMultiply3x3(icFloatNumber* result,
                         const icFloatNumber* l,
                         const icFloatNumber* r)
{
  const unsigned int e11 = 0;
  const unsigned int e12 = 1;
  const unsigned int e13 = 2;
  const unsigned int e21 = 3;
  const unsigned int e22 = 4;
  const unsigned int e23 = 5;
  const unsigned int e31 = 6;
  const unsigned int e32 = 7;
  const unsigned int e33 = 8;
  result[e11] = l[e11] * r[e11] + l[e12] * r[e21] + l[e13] * r[e31];
  result[e12] = l[e11] * r[e12] + l[e12] * r[e22] + l[e13] * r[e32];
  result[e13] = l[e11] * r[e13] + l[e12] * r[e23] + l[e13] * r[e33];
  result[e21] = l[e21] * r[e11] + l[e22] * r[e21] + l[e23] * r[e31];
  result[e22] = l[e21] * r[e12] + l[e22] * r[e22] + l[e23] * r[e32];
  result[e23] = l[e21] * r[e13] + l[e22] * r[e23] + l[e23] * r[e33];
  result[e31] = l[e31] * r[e11] + l[e32] * r[e21] + l[e33] * r[e31];
  result[e32] = l[e31] * r[e12] + l[e32] * r[e22] + l[e33] * r[e32];
  result[e33] = l[e31] * r[e13] + l[e32] * r[e23] + l[e33] * r[e33];
}

/**
**************************************************************************
* Name: icVectorApplyMatrix3x3
* 
* Purpose: 
*  Applies a 3x3 matrix to a 3 element column vector. 
*
*  Note: Matrix index positions:
*     0 1 2
*     3 4 5
*     6 7 8
* 
*  Note: result = m x v
*
* Args: 
*  result = vector to receive result.
*  m = matrix to multiply
*  v = vector to apply matrix to
*
**************************************************************************
*/
void icVectorApplyMatrix3x3(icFloatNumber* result,
                            const icFloatNumber* m,
                            const icFloatNumber* v)
{
  const unsigned int e11 = 0;
  const unsigned int e12 = 1;
  const unsigned int e13 = 2;
  const unsigned int e21 = 3;
  const unsigned int e22 = 4;
  const unsigned int e23 = 5;
  const unsigned int e31 = 6;
  const unsigned int e32 = 7;
  const unsigned int e33 = 8;
  result[0] = m[e11] * v[0] + m[e12] * v[1] + m[e13] * v[2];
  result[1] = m[e21] * v[0] + m[e22] * v[1] + m[e23] * v[2];
  result[2] = m[e31] * v[0] + m[e32] * v[1] + m[e33] * v[2];
}


static inline icFloatNumber icSq(icFloatNumber x)
{
  return x*x;
}


icFloatNumber icDeltaE(const icFloatNumber *lab1, const icFloatNumber *lab2)
{
  return (icFloatNumber)sqrt(icSq(lab1[0]-lab2[0]) + icSq(lab1[1]-lab2[1]) + icSq(lab1[2]-lab2[2]));
}

icFloatNumber icRmsDif(const icFloatNumber *v1, const icFloatNumber *v2, icUInt32Number nSample)
{
  icFloatNumber sum=0;
  icUInt32Number i;
  for (i=0; i<nSample; i++) {
    sum += icSq(v1[i] - v2[i]);
  }
  if (nSample)
    sum /= nSample;

  return (icFloatNumber)sqrt(sum);
}

icS15Fixed16Number icDtoF(icFloatNumber num)
{
  icS15Fixed16Number rv;

  if (std::isnan(num))
    num = 0;
  else if (num<-32768.0)
    num = -32768.0;
  else if (num>32767.0)
    num = 32767.0;

  rv = (icS15Fixed16Number)icRoundOffset((double)num*65536.0);

  return rv;
}

icFloatNumber icFtoD(icS15Fixed16Number num)
{
  icFloatNumber rv = (icFloatNumber)((double)num / 65536.0);

  return rv;
}

icS15Fixed16Number icDtoF64(icFloat64Number num)
{
  const icS15Fixed16Number minRaw = std::numeric_limits<icS15Fixed16Number>::min();
  const icS15Fixed16Number maxRaw = std::numeric_limits<icS15Fixed16Number>::max();
  const icFloat64Number maxValue = (icFloat64Number)maxRaw / 65536.0;

  if (std::isnan(num))
    return 0;
  if (num <= -32768.0)
    return minRaw;
  if (num >= maxValue)
    return maxRaw;

  return (icS15Fixed16Number)icRoundOffset(num * 65536.0);
}

icFloat64Number icFtoD64(icS15Fixed16Number num)
{
  return (icFloat64Number)num / 65536.0;
}

icU16Fixed16Number icDtoUF(icFloatNumber num)
{
  return icDtoUF64((icFloat64Number)num);
}

icFloatNumber icUFtoD(icU16Fixed16Number num)
{
  icFloatNumber rv = (icFloatNumber)((double)num / 65536.0);

  return rv;
}

icU16Fixed16Number icDtoUF64(icFloat64Number num)
{
  const icU16Fixed16Number maxRaw = std::numeric_limits<icU16Fixed16Number>::max();
  const icFloat64Number maxValue = (icFloat64Number)maxRaw / 65536.0;

  if (std::isnan(num) || num <= 0.0)
    return 0;
  if (num >= maxValue)
    return maxRaw;

  return (icU16Fixed16Number)icRoundOffset(num * 65536.0);
}

icFloat64Number icUFtoD64(icU16Fixed16Number num)
{
  return (icFloat64Number)num / 65536.0;
}

icU1Fixed15Number icDtoUSF(icFloatNumber num)
{
  icU1Fixed15Number rv;

  if (std::isnan(num))
    num = 0;
  else if (num<0)
    num = 0;
  else if (num>65535.0/32768.0)
    num = 65535.0/32768.0;

  rv = (icU1Fixed15Number)icRoundOffset(num*32768.0);

  return rv;
}

icFloatNumber icUSFtoD(icU1Fixed15Number num)
{
  icFloatNumber rv = (icFloatNumber)((icFloatNumber)num / 32768.0);

  return rv;
}

icU8Fixed8Number icDtoUCF(icFloatNumber num)
{
  icU8Fixed8Number rv;

  if (std::isinf(num))
    num = 255.0;
  else if (std::isnan(num))
    num = 0;
  else if (num<0)
    num = 0;
  else if (num>255.0)
    num = 255.0;

  rv = (icU8Fixed8Number)icRoundOffset(num*256.0);

  return rv;
}

icFloatNumber icUCFtoD(icU8Fixed8Number num)
{
  icFloatNumber rv = (icFloatNumber)((icFloatNumber)num / 256.0);

  return rv;
}

icFloatNumber ICCPROFLIB_API icF16toF(icFloat16Number num)
{
  icUInt16Number numsgn, numexp, nummnt;
  icUInt32Number rv = 0;    // because static analysis isn't perfect
  icUInt32Number rvsgn, rvexp, rvmnt;
  icInt32Number tmpexp;
  icFloatNumber rvf = 0.0f;
  int exp;

  if (!(num & 0x7FFF)) {
    rv = ((icUInt32Number) num) << 16;
  } else {
    numsgn = num & 0x8000;
    numexp = num & 0x7C00;
    nummnt = num & 0x03FF;
    if (!numexp) {
      exp = -1;
      do {
        exp++;
        nummnt <<= 1;
      } while (!(nummnt & 0x0400)); // Shift until leading bit overflows into exponent bit
      rvsgn = ((icUInt32Number) numsgn) << 16;
      tmpexp = ((icInt32Number)(numexp >> 10)) - 15 + 127 - exp;
      rvexp = (icUInt32Number) (tmpexp << 23);
      rvmnt = ((icUInt32Number) (nummnt & 0x03FFu)) << 13;
      rv = (rvsgn | rvexp | rvmnt);
    } else if (numexp == 0x7C00) {
      if (!nummnt) {
        rv = (((icUInt32Number) numsgn) << 16) | ((icUInt32Number) 0x7F800000);
      } else {
        rv = (icUInt32Number) 0xFFC00000;
      }
    } else {
      rvsgn = ((icUInt32Number) numsgn) << 16;
      tmpexp = ((icInt32Number)(numexp >> 10)) - 15 + 127;
      rvexp = (icUInt32Number) (tmpexp << 23);
      rvmnt = ((icUInt32Number) nummnt) << 13;
      rv = (rvsgn | rvexp | rvmnt);
    }
  }
  static_assert(sizeof(rvf) == sizeof(rv), "icFloatNumber must match icUInt32Number width for icF16toF");
  memcpy(&rvf, &rv, sizeof(rvf));
  return rvf;
}

icFloat16Number ICCPROFLIB_API icFtoF16(icFloat32Number num)
{
  icUInt16Number rv;
  icUInt16Number rvsgn;
  icUInt32Number flt, fltsgn, fltexp, fltmnt;
  int exp;

  // The bit pattern is copied out instead of being read through an
  // icUInt32Number lvalue aimed at the float argument. num is a float object,
  // and a wide-integer load of it is undefined -- the same defect #1948 fixed
  // in CIccIO::Write16/32/64, reported here by cppcheck as invalidPointerCast
  // (#2504). icF16toF above already returns its result through memcpy; only
  // this direction was left punning, so it inherits the twin's idiom rather
  // than a new one.
  static_assert(sizeof(flt) == sizeof(num), "icFloat32Number must match icUInt32Number width for icFtoF16");
  memcpy(&flt, &num, sizeof(flt));
  if (!(flt & 0x7FFFFFFF)) {
    rv = (icUInt16Number) (flt >> 16);
  } else { 
    fltsgn = flt & 0x80000000;
    fltexp = flt & 0x7F800000;
    fltmnt = flt & 0x007FFFFF;
    if (!fltexp) {
      rv = (icUInt16Number) (fltsgn >> 16);
    } else if (fltexp == 0x7F800000) {
      if (!fltmnt) {
        rv = (icUInt16Number) ((fltsgn >> 16) | 0x7C00); // Signed Inf
      } else {
        rv = (icUInt16Number) 0xFE00; // NaN
      }
    } else { // Normalized number
      rvsgn = (icUInt16Number) (fltsgn >> 16);
      exp = ((int)(fltexp >> 23)) - 127 + 15;
      if (exp >= 0x1F) {  // Overflow
        rv = (icUInt16Number) ((fltsgn >> 16) | 0x7C00); // Signed Inf
      } else if (exp < -10) {  // Below half the smallest binary16 subnormal
        rv = rvsgn;
      } else {
        int shift = 13;
        if (exp <= 0) {
          fltmnt |= 0x00800000;  // Restore the implicit binary32 leading bit.
          shift = 14 - exp;
          exp = 0;
        }

        // IEEE 754 round to nearest, ties to even. Increment the combined
        // magnitude so a carry can promote a subnormal or raise the exponent.
        icUInt32Number magnitude = (icUInt32Number(exp) << 10) | (fltmnt >> shift);
        const icUInt32Number half = 1u << (shift - 1);
        const icUInt32Number remainder = fltmnt & ((half << 1) - 1);
        if (remainder > half || (remainder == half && (magnitude & 1)))
          ++magnitude;
        rv = (icUInt16Number)(rvsgn | magnitude);
      }
    }
  }
  return rv;
}

icUInt8Number icFtoU8(icFloatNumber num)
{
  icUInt8Number rv;

  if (std::isnan(num))
    num = 0;
  else if (num<0)
    num = 0;
  else if (num>1.0)
    num = 1.0;

  rv = (icUInt8Number)icRoundOffset(num*255.0);

  return rv;
}

icFloatNumber icU8toF(icUInt8Number num)
{
  icFloatNumber rv = (icFloatNumber)((icFloatNumber)num / 255.0);

  return rv;
}

icUInt16Number icFtoU16(icFloatNumber num)
{
  icUInt16Number rv;
  
  if (std::isinf(num))
    num = 1.0;
  else if (std::isnan(num))
    num = 0;
  else if (num<0)
    num = 0;
  else if (num>1.0)
    num = 1.0;

  rv = (icUInt16Number)icRoundOffset(num*65535.0);

  return rv;
}

icFloatNumber icU16toF(icUInt16Number num)
{
  icFloatNumber rv = (icFloatNumber)((icFloatNumber)num / 65535.0);

  return rv;
}

icUInt8Number icABtoU8(icFloatNumber num)
{
  icFloatNumber v = num + 128.0f;
  
  if (std::isnan(num))
    return 128;
  else if (v<0)
    return 0;
  else if (v>255)
    return 255;

  return (icUInt8Number)(v + 0.5);
}

icFloatNumber icU8toAB(icUInt8Number num)
{
  return (icFloatNumber)num - 128.0f;
}

ICCPROFLIB_DATA_API icFloatNumber icD50XYZ[3] = { 0.9642f, 1.0000f, 0.8249f };
ICCPROFLIB_DATA_API icFloatNumber icD50XYZxx[3] = { 96.42f, 100.00f, 82.49f };

static icFloatNumber icSafeXYZRatio(icFloatNumber value, icFloatNumber white)
{
  return icNotZero(white) ? value / white : 0.0f;
}

void icNormXyz(icFloatNumber *XYZ, icFloatNumber *WhiteXYZ)
{
  if (!WhiteXYZ)
    WhiteXYZ = icD50XYZ;

  XYZ[0] = icSafeXYZRatio(XYZ[0], WhiteXYZ[0]);
  XYZ[1] = icSafeXYZRatio(XYZ[1], WhiteXYZ[1]);
  XYZ[2] = icSafeXYZRatio(XYZ[2], WhiteXYZ[2]);
}

void icDeNormXyz(icFloatNumber *XYZ, icFloatNumber *WhiteXYZ)
{
  if (!WhiteXYZ)
    WhiteXYZ = icD50XYZ;

  XYZ[0] = XYZ[0] * WhiteXYZ[0];
  XYZ[1] = XYZ[1] * WhiteXYZ[1];
  XYZ[2] = XYZ[2] * WhiteXYZ[2];
}

icFloatNumber icCubeth(icFloatNumber v)
{
  if (v> 0.008856) {
    return (icFloatNumber)ICC_CBRTF(v);
  }
  else {
    return (icFloatNumber)(7.787037037037037037037037037037*v + 16.0/116.0);
  }
}

icFloatNumber icICubeth(icFloatNumber v)
{
  if (v > 0.20689303448275862068965517241379)
    return v*v*v;
  else
#ifndef REFICCMAX_NOCLIPLABTOXYZ
  if (v>16.0/116.0)
#endif
    return (icFloatNumber)((v - 16.0 / 116.0) / 7.787037037037037037037037037037);
#ifndef REFICCMAX_NOCLIPLABTOXYZ
  else
    return 0.0;
#endif
}

void icLabtoXYZ(icFloatNumber *XYZ, const icFloatNumber *Lab /*=NULL*/, const icFloatNumber *WhiteXYZ /*=NULL*/)
{
  if (!Lab)
    Lab = XYZ;

  if (!WhiteXYZ)
    WhiteXYZ = icD50XYZ;

  icFloatNumber fy = (icFloatNumber)((Lab[0] + 16.0) / 116.0);

  XYZ[0] = icICubeth((icFloatNumber)(Lab[1]/500.0 + fy)) * WhiteXYZ[0];
  XYZ[1] = icICubeth(fy) * WhiteXYZ[1];
  XYZ[2] = icICubeth((icFloatNumber)(fy - Lab[2]/200.0)) * WhiteXYZ[2];

}

void icXYZtoLab(icFloatNumber *Lab, const icFloatNumber *XYZ /*=NULL*/, const icFloatNumber *WhiteXYZ /*=NULL*/)
{
  icFloatNumber Xn, Yn, Zn;
  
  if (!XYZ)
    XYZ = Lab;

  if (!WhiteXYZ)
    WhiteXYZ = icD50XYZ;

  Xn = icCubeth(icSafeXYZRatio(XYZ[0], WhiteXYZ[0]));
  Yn = icCubeth(icSafeXYZRatio(XYZ[1], WhiteXYZ[1]));
  Zn = icCubeth(icSafeXYZRatio(XYZ[2], WhiteXYZ[2]));

  Lab[0] = (icFloatNumber)(116.0 * Yn - 16.0);
  Lab[1] = (icFloatNumber)(500.0 * (Xn - Yn));
  Lab[2] = (icFloatNumber)(200.0 * (Yn - Zn));

}

void icLch2Lab(icFloatNumber *Lab, icFloatNumber *Lch /*=NULL*/)
{
  if (!Lch) {
    Lch = Lab;
  }
  else
    Lab[0] = Lch[0];

  icFloatNumber a = (icFloatNumber)(Lch[1] * cos(Lch[2] * PI / 180.0));
  icFloatNumber b = (icFloatNumber)(Lch[1] * sin(Lch[2] * PI / 180.0));

  Lab[1] = a;
  Lab[2] = b;
}

void icLab2Lch(icFloatNumber *Lch, icFloatNumber *Lab /*=NULL*/)
{
  if (!Lab) {
    Lab = Lch;
  }
  else
    Lch[0] = Lab[0];

  icFloatNumber c = (icFloatNumber)sqrt((double)Lab[1]*Lab[1] + (double)Lab[2]*Lab[2]);
  icFloatNumber h = (icFloatNumber)(atan2(Lab[2], Lab[1]) * 180.0 / PI);
  while (h<0.0)
    h+=360.0;

  Lch[1] = c;
  Lch[2] = h;
}

icFloatNumber icMin(icFloatNumber v1, icFloatNumber v2)
{
  return( v1 < v2 ? v1 : v2 );
}

icFloatNumber icMax(icFloatNumber v1, icFloatNumber v2)
{
  return( v1 > v2 ? v1 : v2 );
}

icUInt32Number icIntMin(icUInt32Number v1, icUInt32Number v2)
{
  return( v1 < v2 ? v1 : v2 );
}

icUInt32Number icIntMax(icUInt32Number v1, icUInt32Number v2)
{
  return( v1 > v2 ? v1 : v2 );
}


void icLabFromPcs(icFloatNumber *Lab)
{
  Lab[0] *= 100.0f;
  Lab[1] = Lab[1]*255.0f - 128.0f;
  Lab[2] = Lab[2]*255.0f - 128.0f;
}


void icLabToPcs(icFloatNumber *Lab)
{
  Lab[0] /= 100.0f;
  Lab[1] = (Lab[1] + 128.0f) / 255.0f;
  Lab[2] = (Lab[2] + 128.0f) / 255.0f;
}

void icXyzFromPcs(icFloatNumber *XYZ)
{
  XYZ[0] = (icFloatNumber)(XYZ[0] * 65535.0 / 32768.0);
  XYZ[1] = (icFloatNumber)(XYZ[1] * 65535.0 / 32768.0);
  XYZ[2] = (icFloatNumber)(XYZ[2] * 65535.0 / 32768.0);
}

void icXyzToPcs(icFloatNumber *XYZ)
{
  XYZ[0] = (icFloatNumber)(XYZ[0] * 32768.0 / 65535.0);
  XYZ[1] = (icFloatNumber)(XYZ[1] * 32768.0 / 65535.0);
  XYZ[2] = (icFloatNumber)(XYZ[2] * 32768.0 / 65535.0);
}


#define DUMPBYTESPERLINE 16

// This assumes that nNum is only 8 hex digits, 4 bytes, 32 bit value
void icMemDump(std::string &sDump, void *pBuf, size_t nNum)
{
  icUInt8Number *pData = (icUInt8Number *)pBuf;
  const size_t bufSize = 80;
  const size_t numSize = 10;
  icChar buf[bufSize] = {0};
  icChar num[numSize] = {0};

  icInt32Number j;
  icUInt8Number c;

  size_t lines = (nNum + DUMPBYTESPERLINE - 1)/DUMPBYTESPERLINE;
  sDump.reserve(sDump.size() + lines*79);

  for (size_t i=0; i<nNum; i++, pData++) {
    j=i%DUMPBYTESPERLINE;
    if (!j) {
      if (i) {
        sDump += (const icChar*)buf;
      }
      memset(buf, ' ', 76);
      buf[76] = ' ';
      buf[77] = '\n';
      buf[78] = '\0';
      snprintf(num, numSize, "%08X:", uint32_t(i));    // NOTE - this formatting will have to change if we want to move beyond 4 Gig.
      memcpy(buf, num, 9); // 8 hex digits, plus ':', and no terminating NULL
    }

    snprintf(num, numSize, "%02X", *pData);
    memcpy(buf+10+j*3, num, 2);    // 2 hex digits, no terminating NULL

    c=*pData;
    if (!isprint(c) || c > 126)
      c='.';
    buf[10+16*3 + 1 + j] = c;
  }
  sDump += buf;
}

void icMatrixDump(std::string &sDump, icS15Fixed16Number *pMatrix)
{
  const size_t bufSize = 128;
  icChar buf[bufSize];

  snprintf(buf, bufSize, "%8.4lf %8.4lf %8.4lf\n", icFtoD(pMatrix[0]), icFtoD(pMatrix[1]), icFtoD(pMatrix[2]));
  sDump += buf;
  snprintf(buf, bufSize, "%8.4lf %8.4lf %8.4lf\n", icFtoD(pMatrix[3]), icFtoD(pMatrix[4]), icFtoD(pMatrix[5]));
  sDump += buf;
  snprintf(buf, bufSize, "%8.4lf %8.4lf %8.4lf\n", icFtoD(pMatrix[6]), icFtoD(pMatrix[7]), icFtoD(pMatrix[8]));
  sDump += buf;
}

static const icChar *icWriteSigFallback(icChar *pBuf, size_t bufSize, const icChar *text)
{
  if (!pBuf || !bufSize)
    return NULL;

  snprintf(pBuf, bufSize, "%s", text);
  return pBuf;
}

const icChar* icGet16bitSig(icChar* pBuf, size_t bufSize, icUInt16Number nSig, bool bGetHexVal)
{
    icUInt16Number sig = nSig;
    icUInt8Number c;

    if (!pBuf || !bufSize)
      return NULL;

    if (!nSig) {
      return icWriteSigFallback(pBuf, bufSize, "NULL");
    }

    if (bufSize < 5 || bufSize > 256) {
      // this is caused by bad parameters, usually with bufSize replaced by the sig
      return icWriteSigFallback(pBuf, bufSize, "BADP");
    }

    pBuf[0] = '\'';
    c = (icUInt8Number)(sig >> 8);
    if (!isprint(c) || c > 126)
      c = '?';
    pBuf[1] = c;
    c = (icUInt8Number)(sig & 0x00FF);
    if (!isprint(c) || c > 126)
      c = '?';
    pBuf[2] = c;

    if (bGetHexVal)
      snprintf(pBuf + 3, bufSize-3, "' = %04X", nSig);
    else
      snprintf(pBuf + 3, bufSize-3, "'");

    return pBuf;
}

const icChar *icGetSig(icChar *pBuf, size_t bufSize, icUInt32Number nSig, bool bGetHexVal)
{
  int i;
  icUInt32Number sig=nSig;
  icUInt8Number c;

  if (!pBuf || !bufSize)
    return NULL;

  if (!nSig) {
    return icWriteSigFallback(pBuf, bufSize, "NULL");
  }
  
  if (bufSize < 7 || bufSize > 65535) {
    // this is caused by bad parameters, usually with bufSize replaced by the sig
    return icWriteSigFallback(pBuf, bufSize, "BADP");
  }

  pBuf[0] = '\'';
  
  // 126 is ~, and 127 is DEL, over 127 is undefined and depends on local code page
  // isprint() lies about values > 127 on MacOS and Linux, haven't tested Windows
  for (i=1; i<5; i++) {
    c=(icUInt8Number)(sig>>(32-i*8));
    if (!isprint(c) || c > 126) {
      c='?';
      bGetHexVal = true;
    }
    pBuf[i]=(icChar)c;
  }

  if (bGetHexVal)
    snprintf(pBuf+5, bufSize-5, "' = %08X", (unsigned int) nSig);  // 17 characcter plus NULL
  else
    snprintf(pBuf+5, bufSize-5, "'");   // 6 characters plus NULL

  return pBuf;
}

const icChar *icGetSigStr(icChar *pBuf, size_t bufSize, icUInt32Number nSig)
{
  int i;
  icUInt32Number sig=nSig;
  bool bGetHexVal = false;

  if (!pBuf || !bufSize)
    return NULL;

  // A signature that is entirely zero keeps the "NULL" display convention.  It is
  // not round-trip safe either -- icGetSigVal("NULL") packs the ASCII bytes into
  // 0x4E554C4C -- but that case is handled at the call sites, which write an empty
  // value for zero and rely on the readers mapping empty text back to zero
  // (#1356, #1361, #1843).  Only the partially-zero signatures below are the
  // formatter's own problem.
  if (!nSig) {
    return icWriteSigFallback(pBuf, bufSize, "NULL");
  }

  if (bufSize < 5 || bufSize > 65535) {
    // this is caused by bad parameters, usually with bufSize replaced by the sig
    return icWriteSigFallback(pBuf, bufSize, "BADP");
  }

  for (i=0; i<4; i++) {
    icUInt8Number c = (icUInt8Number)(sig >> (24-(i*8)));
    // A zero byte has no four-character text form: it terminates the C string this
    // loop is filling.  The previous condition only demanded the "%08Xh" escape for
    // a zero *followed* by a non-zero byte, so a signature whose zeros were all
    // trailing was truncated instead -- 'DUP\0' (0x44555000) was written as "DUP",
    // and icGetSigVal() right-pads a three-character signature with a space, giving
    // back 'DUP ' (0x44555020).  Since IccProfileXml.cpp and IccProfileJson.cpp
    // serialize tag-table identifiers through this helper, that silently rewrote
    // six of the registered tag signatures on every XML or JSON round trip.  Any
    // zero byte now takes the hex form, which icGetSigVal() parses back exactly
    // (issue #2097).
    if (!c) {
      bGetHexVal = true;
    }
    else if (!isprint(c) || c==':' || c > 126) {
      c='?';
      bGetHexVal = true;
    }
    pBuf[i]=(icChar)c;
  }

  if (bGetHexVal)
    snprintf(pBuf, bufSize, "%08Xh", (unsigned int) nSig);
  else
    pBuf[4] = '\0';

  return pBuf;
}


// icGetSigStr() writes a code as four characters, or as eight hex digits and an
// "h". Trailing spaces can be missing. icGetSigVal() cuts a longer one short.
bool icParseSigText(const icChar *szSig, icUInt32Number &nSig)
{
  std::string sig(szSig);
  // Spaces within the four characters are part of the code.
  while (sig.size() > 4 && isspace((unsigned char)sig.back()))
    sig.pop_back();

  if (sig.size() > 4) {
    if (sig.size() != 8 && !(sig.size() == 9 && (sig[8] == 'h' || sig[8] == 'H')))
      return false;
    if (sig.find_first_not_of("0123456789abcdefABCDEF") < 8)
      return false;
  }
  nSig = icGetSigVal(sig.c_str());
  return true;
}


const icChar *icGetColorSig(icChar *pBuf, size_t bufSize, icUInt32Number nSig, bool bGetHexVal)
{
  icUInt32Number sig=nSig;

  if (!pBuf || !bufSize)
    return NULL;

  if (!nSig) {
    return icWriteSigFallback(pBuf, bufSize, "NULL");
  }
  
  if (bufSize < 7 || bufSize > 65535) {
    // this is caused by bad parameters, usually with bufSize replaced by the sig
    return icWriteSigFallback(pBuf, bufSize, "BADP");
  }

  switch (icGetColorSpaceType(nSig)) {
    case icSigNChannelData:
    case icSigReflectanceSpectralData:
    case icSigTransmisionSpectralData:
    case icSigRadiantSpectralData:
    case icSigBiSpectralReflectanceData:
    case icSigSparseMatrixReflectanceData:
    // The material connection space encodes its channel count in the low half of
    // the signature exactly as the families above do ("mc" + count), and
    // icNumColorSpaceChannels() already decodes it. Omitting it here sent every MCS
    // signature to the default branch below, which cannot render the count bytes as
    // text -- 0x6D630004 printed as 'mc??' = 6D630004 rather than "mc0004".
    case icSigSrcMCSChannelData:

      pBuf[0]='\"';
      pBuf[1] = (icUInt8Number)(sig>>24);
      pBuf[2] = (icUInt8Number)(sig>>16);
      snprintf(pBuf+3, bufSize-3, "%04X\"", (unsigned int) icNumColorSpaceChannels(nSig));
      return pBuf;
    
    default:
    {

      int i;
      icUInt8Number c;
      bool bNeedHexVal = false;

      pBuf[0] = '\'';
      for (i=1; i<5; i++) {
        c=(icUInt8Number)(sig>>(32-i*8));
        if (!isprint(c) || c > 126) {
          c = '?';
          bNeedHexVal = true;
        }
        pBuf[i]=(icChar)c;
      }

      if (bGetHexVal)
        snprintf(pBuf+5, bufSize-5, "' = %08X", (unsigned int) nSig);
      else if (bNeedHexVal) {
        snprintf(pBuf, bufSize, "%08Xh", (unsigned int) nSig);
      }
      else
        snprintf(pBuf+5, bufSize-5, "'");
    }
  }

  return pBuf;
}


const icChar *icGetColorSigStr(icChar *pBuf, size_t bufSize, icUInt32Number nSig)
{
  icUInt32Number sig=nSig;

  if (!pBuf || !bufSize)
    return NULL;

  if (!nSig) {
    return icWriteSigFallback(pBuf, bufSize, "NULL");
  }
  
  if (bufSize < 7 || bufSize > 65535) {
    // this is caused by bad parameters, usually with bufSize replaced by the sig
    return icWriteSigFallback(pBuf, bufSize, "BADP");
  }

  switch (icGetColorSpaceType(nSig)) {
    case icSigNChannelData:
    case icSigReflectanceSpectralData:
    case icSigTransmisionSpectralData:
    case icSigRadiantSpectralData:
    case icSigBiSpectralReflectanceData:
    case icSigSparseMatrixReflectanceData:
    // Same omission as icGetColorSig() above, but this function is also the XML and
    // JSON header writer for <MCS> (IccProfileXml.cpp, IccProfileJson.cpp), so the
    // fallback leaked into serialized profiles as "6D630004h" where every sibling
    // space writes its readable "mc0004" form. The value survived either way --
    // icGetSigVal() parses the 9-character hex escape back to the same signature --
    // so this is a legibility fix, not a round-trip repair.
    case icSigSrcMCSChannelData:

      pBuf[0] = (icUInt8Number)(sig>>24);
      pBuf[1] = (icUInt8Number)(sig>>16);
      snprintf(pBuf+2, bufSize-2, "%04X", (unsigned int) icNumColorSpaceChannels(nSig));
      return pBuf;

    default:
      {

        int i;
        icUInt8Number c;
        bool bGetHexVal = false;

        for (i=0; i<4; i++) {
          c=(icUInt8Number)(sig>>(24-i*8));
          // Same trailing-zero truncation icGetSigStr() carried, and this function is
          // likewise a serialization writer -- it renders <DataColourSpace>, <PCS> and
          // <MCS> for both text formats -- so a colour space whose low bytes are zero
          // has to reach the reversible hex form here too (issue #2097).
          if (!c) {
            bGetHexVal = true;
          }
          else if (!isprint(c) || c==':' || c > 126) {
            c='?';
            bGetHexVal = true;
          }
          pBuf[i]=(icChar)c;
        }

        if (bGetHexVal)
          snprintf(pBuf, bufSize, "%08Xh", (unsigned int) nSig);
        else
          pBuf[4] = '\0';
      }
  }

  return pBuf;
}


std::string icGetSigPath(icUInt32Number nSig)
{
  char buf[20];
  std::string rv = ":";

  rv += icGetSigStr(buf, 20, nSig);

  return rv;
}

icSignature icGetFirstSigPathSig(std::string sigPath)
{
  icSignature rv = 0;
  const char *ptr = sigPath.c_str();
  while(*ptr==':') {
    std::string sigStr;
    ptr++;
    while(*ptr && *ptr!=':') {
      sigStr += *ptr;
      ptr++;
    }
    rv = icGetSigVal(sigStr.c_str());
    //Skip embedded tag path entry
    if (rv != icSigEmbeddedV5ProfileTag)
      break;
  }
  return rv;
}

icSignature icGetLastSigPathSig(std::string sigPath)
{
  size_t n = sigPath.length();
  if (!n)
    return icGetSigVal(sigPath.c_str());

  const char *sig = sigPath.c_str();

  for (n = n - 1; n > 0; n--) {
    if (sig[n] == ':') {
      break;
    }
  }
  if (/* n >= 0 && */ sig[n] == ':')
    n++;
  return icGetSigVal(sig+n);
}

icSignature icGetSecondSigPathSig(std::string sigPath)
{
  icSignature rv = 0;
  const char *ptr = sigPath.c_str();
  if(*ptr==':') {
    std::string sigStr;
    ptr++;
    ptr = strchr(ptr+1, ':');
    if (ptr) {
      ptr++;
      while(*ptr && *ptr!=':') {
        sigStr += *ptr;
        ptr++;
      }
      rv = icGetSigVal(sigStr.c_str());
    }
  }
  return rv;
}

icUInt32Number icGetSigVal(const icChar *pBuf)
{
  icUInt32Number v = 0;
  
  if (!pBuf)    // can't return an error, so do something sane to avoid a segfault
    return 0;

  switch(strlen(pBuf)) {
    case 0:
      return 0;

    case 1:
      return (icUInt32Number)((((unsigned long)(unsigned char)pBuf[0])<<24) +
                              0x202020);

    case 2:
      return (icUInt32Number)((((unsigned long)(unsigned char)pBuf[0])<<24) +
                              (((unsigned long)(unsigned char)pBuf[1])<<16) +
                              0x2020);

    case 3:
      return (icUInt32Number)((((unsigned long)(unsigned char)pBuf[0])<<24) +
                              (((unsigned long)(unsigned char)pBuf[1])<<16) +
                              (((unsigned long)(unsigned char)pBuf[2])<<8) +
                              0x20);

    case 4:
    default:
      return (icUInt32Number)((((unsigned long)(unsigned char)pBuf[0])<<24) +
                              (((unsigned long)(unsigned char)pBuf[1])<<16) +
                              (((unsigned long)(unsigned char)pBuf[2])<<8) +
                              (((unsigned long)(unsigned char)pBuf[3])));

    case 6:  //Channel based color signatures
      // can't get this format to agree between platforms
      sscanf(pBuf+2, "%x", &v);

      return (icUInt32Number)((((unsigned long)(unsigned char)pBuf[0])<<24) +
                              (((unsigned long)(unsigned char)pBuf[1])<<16) +
                              v);

    case 8:
    case 9:
      // can't get this format to agree between platforms
      sscanf(pBuf, "%x", &v);
      return v;
  }
}


icUInt32Number icGetSpaceSamples(icColorSpaceSignature sig)
{
  switch(sig) {
  case icSigGrayData:
  case icSigGamutData:
    return 1;

  case icSig2colorData:
    return 2;

  case icSigXYZData:
  case icSigLabData:
  case icSigLuvData:
  case icSigYCbCrData:
  case icSigYxyData:
  case icSigLmsData:
  case icSigRgbData:
  case icSigHsvData:
  case icSigHlsData:
  case icSigCmyData:
  case icSig3colorData:
  case icSigDevLabData:
  case icSigDevXYZData:
    return 3;

  case icSigCmykData:
  case icSig4colorData:
    return 4;

  default:
    switch (icGetColorSpaceType(sig)) {
      case icSigNChannelData:
      case icSigReflectanceSpectralData:
      case icSigTransmisionSpectralData:
      case icSigRadiantSpectralData:
      case icSigBiSpectralReflectanceData:
      case icSigSparseMatrixReflectanceData:
      case icSigSrcMCSChannelData:
        return icNumColorSpaceChannels(sig);

      default:
      {
        icChar szSig[5] = {0};
        szSig[0] = (icChar)(sig>>24);
        szSig[1] = (icChar)(sig>>16);
        szSig[2] = (icChar)(sig>>8);
        szSig[3] = (icChar)(sig);
        szSig[4] = '\0';

        if (!strcmp(szSig+1, "CLR")) {
          int d0 = icHexDigit(szSig[0]);
          if (d0>=0)
            return d0;
        }
        else if (!strncmp(szSig, "MCH", 3)) {  //Litte CMS multi-channel notation (not part of ICC specification)
          int d0 = icHexDigit(szSig[3]);
          if (d0>=0)
            return d0;
        }
      }
      return 0;
    }
  }
}

icUInt32Number icGetSpectralSpaceSamples(const icHeader *pHdr)
{
  if (pHdr->spectralPCS)
    return icGetSpaceSamples((icColorSpaceSignature)pHdr->spectralPCS);
  else
    return icGetSpaceSamples(pHdr->pcs);
}

/**
 ******************************************************************************
 * Name: icGetDataSpaceSamples
 *
 * Purpose: Number of samples on the A side of a profile's AToBx/DToBx
 *  transforms, as the tag validators expect it.
 *
 *  Normally that is the data colour space.  ICC.2-2023 7.2.8 lets an abstract
 *  profile's data colour space be zero: "If set to zero the spectral PCS
 *  signature and spectral range fields shall be used to define the A side of
 *  the transform."  The validators used icGetSpaceSamples(colorSpace) there
 *  and expected 0 inputs, so once CIccProfile::CheckHeader() accepted the zero
 *  field (#2725) a conforming profile was refused at its AToB0/DToB0 tag
 *  instead.
 *
 * Args:
 *  pHdr - profile header
 *
 * Return:
 *  The A-side sample count.
 ******************************************************************************
 */
icUInt32Number icGetDataSpaceSamples(const icHeader *pHdr)
{
  if (pHdr->version >= icVersionNumberV5 &&
      pHdr->deviceClass == icSigAbstractClass &&
      pHdr->colorSpace == icSigNoColorData &&
      pHdr->spectralPCS)
    return icGetSpaceSamples((icColorSpaceSignature)pHdr->spectralPCS);

  return icGetSpaceSamples(pHdr->colorSpace);
}

icUInt8Number icGetStorageTypeBytes(icUInt16Number nStorageType)
{
  switch (nStorageType) {
  case icValueTypeUInt8:
    return 1;
  case icValueTypeUInt16:
  case icValueTypeFloat16:
    return 2;
  case icValueTypeFloat32:
    return 4;
  default:
    return 0;
  }
}


icUInt32Number icGetMultiplexColorSpaceSamples(icMultiplexColorSignature sig)
{
  if (icGetColorSpaceType((icColorSpaceSignature)sig)!=icSigSrcMCSChannelData)
    return 0;

  return icNumColorSpaceChannels(sig);
}

bool icSameSpectralRange(const icSpectralRange &rng1, const icSpectralRange &rng2)
{
  return (rng1.start == rng2.start &&
          rng1.end == rng2.end &&
          rng1.steps == rng2.steps);
}

CIccInfo::CIccInfo() : m_szStr{}, m_szSigStr{}
{
  m_str = new std::string;
}

CIccInfo::~CIccInfo()
{
  delete m_str;
}

const icChar *CIccInfo::GetUnknownName(icUInt32Number val)
{
  icChar buf[24];
  // icGetSig() will print 'NULL' if val is 0x00000000 which is easier to post-process
  // if (!val)
  //  return "Unknown";

  snprintf(m_szStr, m_bufSize, "Unknown %s", icGetSig(buf, 24, val));

  return m_szStr;
}

static bool icIsValidBcdByte(icUInt32Number val)
{
  return ((val >> 4) & 0xf) <= 9 && (val & 0xf) <= 9;
}

const icChar *CIccInfo::GetVersionName(icUInt32Number val)
{
  if (!icIsValidBcdByte((val >> 24) & 0xff) ||
      !icIsValidBcdByte((val >> 16) & 0xff)) {
    snprintf(m_szStr, m_bufSize, "Invalid BCD version 0x%08X", (unsigned int) val);
    return m_szStr;
  }

  icFloatNumber ver = (icFloatNumber)(((val>>28)&0xf)*10.0 + ((val>>24)&0xf) +
                                      ((val>>20)&0xf)/10.0 + ((val>>16)&0xf)/100.0);

  snprintf(m_szStr, m_bufSize, "%.2lf", ver);

  return m_szStr;
}

const icChar *CIccInfo::GetSubClassVersionName(icUInt32Number val)
{
  if (!icIsValidBcdByte((val >> 8) & 0xff) ||
      !icIsValidBcdByte(val & 0xff)) {
    snprintf(m_szStr, m_bufSize, "Invalid BCD subclass version 0x%04X", (unsigned int) (val & 0xffff) );
    return m_szStr;
  }

  icFloatNumber ver = (icFloatNumber)(((val >> 12) & 0xf)*10.0 + ((val >> 8) & 0xf) +
    ((val >> 4) & 0xf) / 10.0 + (val & 0xf) / 100.0);

  snprintf(m_szStr, m_bufSize, "%.2lf", ver);

  return m_szStr;
}

const icChar *CIccInfo::GetDeviceAttrName(icUInt64Number val)
{
  if (val & icTransparency)
    strcpy(m_szStr, "Transparency");
  else
    strcpy(m_szStr, "Reflective");

  int l=(int)strlen(m_szStr);

  if (val & icMatte)
    strcpy(m_szStr+l, " | Matte");
  else
    strcpy(m_szStr+l, " | Glossy");

  return m_szStr;
}

const icChar *CIccInfo::GetProfileFlagsName(icUInt32Number val, bool bCheckMCS/*=false*/)
{
  if (val & icEmbeddedProfileTrue) 
    strcpy(m_szStr, "EmbeddedProfileTrue");
  else
    strcpy(m_szStr, "EmbeddedProfileFalse");

  int l=(int)strlen(m_szStr);

  if (val & icUseWithEmbeddedDataOnly)
    strcpy(m_szStr+l, " | UseWithEmbeddedDataOnly");
  else
    strcpy(m_szStr+l, " | UseAnywhere");

  if (bCheckMCS) {
    l=(int)strlen(m_szStr);

    if (val & icMCSNeedsSubsetTrue)
      strcpy(m_szStr+l, " | MCSNeedsSubset");
    else
      strcpy(m_szStr+l, " | MCSConnectAny");
  }

  if (val & icExtendedRangePCS) {
    size_t length = strlen(m_szStr);
    snprintf(m_szStr + length, m_bufSize - length, " | ExtendedRangePCS");
  }


  return m_szStr;
}

const icChar *CIccInfo::GetTagSigName(icTagSignature sig)
{
  const icChar *rv = CIccTagCreator::GetTagSigName(sig);
  if (rv) {
    return rv;
  }

  // Display labels only (#3217). A known signature does not imply a
  // decoder or a serialization name. Preserve private payloads verbatim.
  switch ((icUInt32Number)sig) {
  case icSigHeadroomAdaptiveGainCurveTag: return "headroomAdaptiveGainCurveTag";
  // Registered private signatures, https://registry.color.org/tag-signatures/
  case 0x41533030: return "Adobe private (AS00)";
  case 0x676d7073: return "GretagMacbeth private (gmps)";
  case 0x6d6d6f64: return "Apple make and model (mmod)";
  case 0x6e637069: return "Apple private (ncpi)";
  case 0x6e64696e: return "Apple native display (ndin)";
  case 0x76636774: return "Apple video card gamma (vcgt)";
  // Observed in Apple profiles. Do not infer registration or semantics.
  case 0x61617079: return "Private data (aapy)";
  case 0x6864676d: return "Private gain map (hdgm)";
  case 0x76636770: return "Private tag (vcgp)";
  }
  return GetUnknownName(sig);
}

const icChar *CIccInfo::GetStructSigName(icStructSignature sig)
{
  if (CIccStructCreator::GetStructSigName(*m_str, sig)) {
    return m_str->c_str();
  }
  return GetUnknownName(sig);
}

const icChar *CIccInfo::GetArraySigName(icArraySignature sig)
{
  if (CIccArrayCreator::GetArraySigName(*m_str, sig)) {
    return m_str->c_str();
  }
  return GetUnknownName(sig);
}

const icChar *CIccInfo::GetTechnologySigName(icTechnologySignature sig)
{
  switch(sig) {
  case icSigDigitalCamera:
    return "DigitalCamera";

  case icSigFilmScanner:
    return "FilmScanner";

  case icSigReflectiveScanner:
    return "ReflectiveScanner";

  case icSigInkJetPrinter:
    return "InkJetPrinter";

  case icSigThermalWaxPrinter:
    return "ThermalWaxPrinter";

  case icSigElectrophotographicPrinter:
    return "ElectrophotographicPrinter";

  case icSigElectrostaticPrinter:
    return "ElectrostaticPrinter";

  case icSigDyeSublimationPrinter:
    return "DyeSublimationPrinter";

  case icSigPhotographicPaperPrinter:
    return "PhotographicPaperPrinter";

  case icSigFilmWriter:
    return "FilmWriter";

  case icSigVideoMonitor:
    return "VideoMonitor";

  case icSigVideoCamera:
    return "VideoCamera";

  case icSigProjectionTelevision:
    return "ProjectionTelevision";

  case icSigCRTDisplay:
    return "CRTDisplay";

  case icSigPMDisplay:
    return "PMDisplay";

  case icSigAMDisplay:
    return "AMDisplay";

  // ICC.1:2022 Table 29 rows that never reached the enum, so every list below keyed
  // off it silently omitted them and GetSigName() reported "Unknown 'LCD '" (#2101).
  case icSigLCDDisplay:
    return "LCDDisplay";

  case icSigOLEDDisplay:
    return "OLEDDisplay";

  case icSigPhotoCD:
    return "PhotoCD";

  case icSigPhotoImageSetter:
    return "PhotoImageSetter";

  case icSigGravure:
    return "Gravure";

  case icSigOffsetLithography:
    return "OffsetLithography";

  case icSigSilkscreen:
    return "Silkscreen";

  case icSigFlexography:
    return "Flexography";

  // The motion picture and digital cinema rows arrived with ICC.1 v4.3 and were never
  // added here, so CIccTagSignature::Validate accepted them as compliant while every
  // caller of GetSigName() -- iccDumpProfile among them -- reported them as
  // "Unknown 'mpfs'" and so on.  Naming them is what makes the two agree (#2101).
  case icSigMotionPictureFilmScanner:
    return "MotionPictureFilmScanner";

  case icSigMotionPictureFilmRecorder:
    return "MotionPictureFilmRecorder";

  case icSigDigitalMotionPictureCamera:
    return "DigitalMotionPictureCamera";

  // Named by the enum's value, not by the mnemonic ICC.1 prints beside it; see the
  // SPEC-ISSUE #2101 note at icProfileHeader.h's icSigDigitalCinemaProjector.
  case icSigDigitalCinemaProjector:
    return "DigitalCinemaProjector";

  default:
    return GetUnknownName(sig);
  }
}

const icChar *CIccInfo::GetTagTypeSigName(icTagTypeSignature sig)
{
  const icChar *rv = CIccTagCreator::GetTagTypeSigName(sig);
  if (rv) {
    return rv;
  }

  // These types remain opaque to the tag factory.
  switch ((icUInt32Number)sig) {
  case icSigHeadroomAdaptiveGainCurveType: return "headroomAdaptiveGainCurveType";
  case 0x676d6170: return "Private gain map type (gmap)";
  case 0x6d6d6f64: return "Apple make and model type (mmod)";
  case 0x6e637069: return "Apple private type (ncpi)";
  case 0x6e64696e: return "Apple native display type (ndin)";
  case 0x76636770: return "Private type (vcgp)";
  case 0x76636774: return "Apple video card gamma type (vcgt)";
  }
  return GetUnknownName(sig);
}

const icChar *CIccInfo::GetElementTypeSigName(icElemTypeSignature sig)
{

  if (CIccMpeCreator::GetElementSigName(*m_str, sig)) {
    return m_str->c_str();
  }

  return GetUnknownName(sig);
}

std::string CIccInfo::GetSigPathName(std::string sigPath)
{
  std::string rv;
  const char *ptr = sigPath.c_str();
  int n =0;
  while(*ptr==':') {
    std::string sigStr;
    ptr++;
    while(*ptr && *ptr!=':') {
      sigStr += *ptr;
      ptr++;
    }
    icSignature sig = icGetSigVal(sigStr.c_str());
    if (n!=0) {
      rv += ">";
    }
    rv += GetPathEntrySigName(sig);
    n++;
  }
  if (n > 0)
    rv += ":";

  return rv;
}


const icChar *CIccInfo::GetColorSpaceSigName(icColorSpaceSignature sig)
{
  switch (sig) {
  case icSigNoColorData:
    return "NoData";

  case icSigXYZData:
  case icSigDevXYZData:
    return "XYZData";

  case icSigLabData:
  case icSigDevLabData:
    return "LabData";

  case icSigLuvData:
    return "LuvData";

  case icSigYCbCrData:
    return "YCbCrData";

  case icSigYxyData:
    return "YxyData";

  case icSigLmsData:
    return "LmsData";

  case icSigRgbData:
    return "RgbData";

  case icSigGrayData:
    return "GrayData";

  case icSigHsvData:
    return "HsvData";

  case icSigHlsData:
    return "HlsData";

  case icSigCmykData:
    return "CmykData";

  case icSigCmyData:
    return "CmyData";

  case icSigMCH1Data:
    return "MCH1Data/1ColorData";

  case icSigMCH2Data:
    return "MCH2Data/2ColorData";

  case icSigMCH3Data:
    return "MCH3Data/3ColorData";

  case icSigMCH4Data:
    return "MCH4Data/4ColorData";

  case icSigMCH5Data:
    return "MCH5Data/5ColorData";

  case icSigMCH6Data:
    return "MCH6Data/6ColorData";

  case icSigMCH7Data:
    return "MCH7Data/7ColorData";

  case icSigMCH8Data:
    return "MCH8Data/8ColorData";

  case icSigMCH9Data:
    return "MCH9Data/9ColorData";

  case icSigMCHAData:
    return "MCHAData/10ColorData";

  case icSigMCHBData:
    return "MCHBData/11ColorData";

  case icSigMCHCData:
    return "MCHCData/12ColorData";

  case icSigMCHDData:
    return "MCHDData/13ColorData";

  case icSigMCHEData:
    return "MCHEData/14ColorData";

  case icSigMCHFData:
    return "MCHFData/15ColorData";

  case icSigGamutData:
    return "GamutData";
    
  case icSigNamedData:
    return "NamedData";

  default:
    switch(icGetColorSpaceType(sig)) {
    case icSigNChannelData:
      snprintf(m_szStr, m_bufSize, "0x%04XChannelData", (unsigned int) icNumColorSpaceChannels(sig));
      return m_szStr;

    case icSigReflectanceSpectralData:
      snprintf(m_szStr, m_bufSize, "0x%04XChannelReflectanceData", (unsigned int) icNumColorSpaceChannels(sig));
      return m_szStr;

    case icSigTransmisionSpectralData:
      snprintf(m_szStr, m_bufSize, "0x%04XChannelTransmissionData", (unsigned int) icNumColorSpaceChannels(sig));
      return m_szStr;

    case icSigRadiantSpectralData:
      snprintf(m_szStr, m_bufSize, "0x%04XChannelRadiantData", (unsigned int) icNumColorSpaceChannels(sig));
      return m_szStr;

    case icSigBiSpectralReflectanceData:
      snprintf(m_szStr, m_bufSize, "0x%04XChannelBiDirReflectanceData", (unsigned int) icNumColorSpaceChannels(sig));
      return m_szStr;

    case icSigSparseMatrixReflectanceData:
      snprintf(m_szStr, m_bufSize, "0x%04XChannelSparseMatrixReflectanceData", (unsigned int) icNumColorSpaceChannels(sig));
      return m_szStr;

    // Without this case an MCS signature reached the default below, which reports
    // icGetSpaceSamples() through a "0x%X" conversion -- so a 4-channel MCS space
    // printed as "0x4ColorData", both naming it as though it were a plain colour
    // space and dropping the zero padding every case above emits. Named here in the
    // sibling form so iccDumpProfile's "MCS Color Space:" line identifies the space
    // it is labelling.
    case icSigSrcMCSChannelData:
      snprintf(m_szStr, m_bufSize, "0x%04XChannelMCSData", (unsigned int) icNumColorSpaceChannels(sig));
      return m_szStr;

    default:
      icUInt32Number nChan = icGetSpaceSamples(sig);
      if (nChan>0) {
        snprintf(m_szStr, m_bufSize, "0x%XColorData", (unsigned int) nChan);
        return m_szStr;
      }
      return GetUnknownName(sig);
    }
  }
}

const icChar *CIccInfo::GetSpectralColorSigName(icColorSpaceSignature sig)
{
  switch(icGetColorSpaceType(sig)) {
  case icSigNoSpectralData:
    return "NoSpectralData";

   case icSigNChannelData:
     snprintf(m_szStr, m_bufSize, "0x%04XChannelData", (unsigned int) icNumColorSpaceChannels(sig));
     return m_szStr;

   case icSigReflectanceSpectralData:
     snprintf(m_szStr, m_bufSize, "0x%04XChannelReflectanceData", (unsigned int) icNumColorSpaceChannels(sig));
     return m_szStr;

   case icSigTransmisionSpectralData:
     snprintf(m_szStr, m_bufSize, "0x%04XChannelTransmissionData", (unsigned int) icNumColorSpaceChannels(sig));
     return m_szStr;

   case icSigRadiantSpectralData:
     snprintf(m_szStr, m_bufSize, "0x%04XChannelRadiantData", (unsigned int) icNumColorSpaceChannels(sig));
     return m_szStr;

   case icSigBiSpectralReflectanceData:
     snprintf(m_szStr, m_bufSize, "0x%04XChannelBiSpectralReflectanceData", (unsigned int) icNumColorSpaceChannels(sig));
     return m_szStr;

   case icSigSparseMatrixReflectanceData:
     snprintf(m_szStr, m_bufSize, "0x%04XChannelSparseMatrixReflectanceData", (unsigned int) icNumColorSpaceChannels(sig));
     return m_szStr;

  default:
    return GetUnknownName(sig);
  }
}

const icChar *CIccInfo::GetProfileClassSigName(icProfileClassSignature sig)
{
  // These strings are display-only labels for the deviceClass signature; every
  // caller emits them as human-readable text (iccDumpProfile "Profile Class: %s",
  // the validation report in IccProfile.cpp, the wxWidgets GUI label) and nothing
  // parses, compares, or serializes them -- XML/JSON write the raw 4CC via
  // icGetSigStr(), independent of this helper. The glued "Class" suffix is dropped:
  // it is not an ICC.1/ICC.2 spec identifier (in the spec "class" is a separate word
  // tied to "profile"/"device"/"media"), it is redundant since each caller's
  // surrounding text already supplies the context, and the CamelCaps form hampers
  // future localization.
  switch (sig) {
  case icSigInputClass:
    return "Input";

  case icSigDisplayClass:
    return "Display";

  case icSigOutputClass:
    return "Output";

  case icSigLinkClass:
    return "Link";

  case icSigAbstractClass:
    return "Abstract";

  case icSigColorSpaceClass:
    return "ColorSpace";

  case icSigNamedColorClass:
    return "NamedColor";

  case icSigColorEncodingClass:
    return "ColorEncoding";

  case icSigMultiplexIdentificationClass:
    return "MultiplexIdentification";

  case icSigMultiplexVisualizationClass:
    return "MultiplexVisualization";

  case icSigMultiplexLinkClass:
    return "MultiplexLink";

  default:
    return GetUnknownName(sig);
  }
}

const icChar *CIccInfo::GetPlatformSigName(icPlatformSignature sig)
{
  switch (sig) {
  case icSigMacintosh:
    return "Macintosh";

  case icSigMicrosoft:
    return "Microsoft";

  case icSigSolaris:
    return "Solaris";

  case icSigSGI:
    return "SGI";

  case icSigTaligent:
    return "Taligent";

  case icSigUnknownPlatform:
    return "Unspecified (0)";

  default:
    return GetUnknownName(sig);
  }
}


//The following signatures come from the signature registry
//Return the Description (minus CMM).
const icChar *CIccInfo::GetCmmSigName(icCmmSignature sig)
{
  switch (sig) {
  case icSigUnknownCmm:
    return "Unspecified (0)";

  case icSigAdobe:
    return "Adobe";

  case icSigAgfa:
    return "Agfa";

  case icSigApple_Mistake:
  case icSigApple:
    return "Apple";

  case icSigColorGear:
    return "ColorGear";

  case icSigColorGearLite:
    return "ColorGear Lite";

  case icSigColorGearC:
    return "ColorGear C";

  case icSigECO3:
    return "ECO3 Advanced CMM";

  case icSigEFI:
    return "EFI";

  case icSigExactScan:
    return "ExactScan";

  case icSigFujiFilm:
    return "Fuji Film";

  case icSigHarlequinRIP:
    return "Harlequin RIP";

  case icSigArgyllCMS:
    return "Argyll CMS";

  case icSigLogoSync:
    return "LogoSync";

  case icSigHeidelberg:
    return "Heidelberg";
  
  case icSigLinoColor:
    return "LinoColor";
  
  case icSigMonaco:
    return "Monaco";

  case icSigLittleCMS:
    return "Little CMS";

  case icSigKodak:
    return "Kodak";

  case icSigKonicaMinolta:
    return "Konica Minolta";

  case icSigMutoh:
    return "Mutoh";

  case icSigRefIccMAX:
    return "RefIccMAX";

  case icSigDemoIccMAX:
    return "DemoIccMAX";

  case icSigIccDEV:
	  return "iccDEV";

  case icSigRolfGierling:
    return "Rolf Gierling Multitools";

  case icSigSampleICC:
    return "SampleIcc";

  case icSigToshiba:
    return "Toshiba";

  case icSigTheImagingFactory:
    return "the imaging factory";

  case icSigVivo:
    return "Vivo";

  case icSigWareToGo:
    return "Ware To Go";

  case icSigMicrosoftCMM:
    return "Windows Color System";

  case icSigZoran:
    return "Zoran";

  // These CMM signatures are defined in the icCmmSignature enum but previously
  // had no name here, so GetCmmSigName() returned "Unknown..." for them and any
  // consumer that gates on the name (e.g. iccPawgReport's S3 check) treated a
  // legitimately registered CMM as unregistered.
  case icSigWindowsCMS:
    return "Windows Color System (WCS)";

  case icSigOnyxGraphics:
    return "Onyx Graphics";

  // Added from registry.color.org/cmm-signatures (entries missing from the
  // earlier "as of Mar 6, 2018" enum snapshot).
  case icSigReprointelligence:
    return "Reprointelligence";

  case icSigICC:
    return "International Color Consortium";

  default:
    return GetUnknownName(sig);
  }
}


const icChar *CIccInfo::GetReferenceMediumGamutSigNameName(icReferenceMediumGamutSignature sig)
{
  switch (sig) {
  case icSigPerceptualReferenceMediumGamut:
    return "perceptualReferenceMediumGamut";

  default:
    return GetUnknownName(sig);
  }
}


const icChar *CIccInfo::GetColorimetricIntentImageStateName(icColorimetricIntentImageStateSignature sig)
{
  switch (sig) {
  case icSigSceneColorimetryEstimates:
    return "Scene Colorimetry Estimates";

  case icSigSceneAppearanceEstimates:
    return "Scene Appearance Estimates";

  case icSigFocalPlaneColorimetryEstimates:
    return "Focal Plane Colorimetry Estimates";

  case icSigReflectionHardcopyOriginalColorimetry:
    return "Reflection Hardcopy Original Colorimetry";

  case icSigReflectionPrintOutputColorimetry:
    return "Reflection Print Output Colorimetry";

  default:
    return GetUnknownName(sig);
  }
}


const icChar *CIccInfo::GetSigName(icUInt32Number sig)
{
  const icChar *rv;

  rv = GetTagSigName((icTagSignature)sig);
  if (rv != m_szStr)
    return rv;

  rv = GetTechnologySigName((icTechnologySignature)sig);
  if (rv != m_szStr)
    return rv;

  rv = GetTagTypeSigName((icTagTypeSignature)sig);
  if (rv != m_szStr)
    return rv;

  rv = GetColorSpaceSigName((icColorSpaceSignature)sig);
  if (rv != m_szStr)
    return rv;

  rv = GetProfileClassSigName((icProfileClassSignature)sig);
  if (rv != m_szStr)
    return rv;

  rv = GetPlatformSigName((icPlatformSignature)sig);
  if (rv != m_szStr)
    return rv;

  rv = GetReferenceMediumGamutSigNameName((icReferenceMediumGamutSignature)sig);
  if (rv != m_szStr)
    return rv;

  return GetColorimetricIntentImageStateName((icColorimetricIntentImageStateSignature)sig);
}

const icChar *CIccInfo::GetPathEntrySigName(icUInt32Number sig)
{
  const icChar *rv;

  rv = GetTagSigName((icTagSignature)sig);
  if (rv != m_szStr)
    return rv;

  rv = GetTagTypeSigName((icTagTypeSignature)sig);
  if (rv != m_szStr)
    return rv;

  rv = GetElementTypeSigName((icElemTypeSignature)sig);
  if (rv != m_szStr)
    return rv;

  return GetUnknownName(sig);
}


const icChar *CIccInfo::GetMeasurementFlareName(icMeasurementFlare val)
{
  std::snprintf(m_szStr, sizeof(m_szStr), "Flare %.15g%% (0x%08X)",
                icUFtoD64(val) * 100.0, (unsigned int)val);
  return m_szStr;
}

bool icEncodeMeasurementFlare(icFloat64Number value, icMeasurementFlare &flare)
{
  // Refuse values that the general fixed-point encoder would silently clamp.
  if (!std::isfinite(value) || value < 0.0 || value > icUFtoD64(icMaxFlare))
    return false;
  flare = static_cast<icMeasurementFlare>(icDtoUF64(value));
  return true;
}

// Older XML and JSON writers used display names, including a signed decimal
// rendering of the raw word for all other values (#3218).
bool icParseMeasurementFlareName(const std::string &name, icMeasurementFlare &flare)
{
  if (name == "Flare 0")
    flare = icFlare0;
  else if (name == "Flare 100")
    flare = icFlare100;
  else if (name == "Max Flare")
    flare = icMaxFlare;
  else {
    const char prefix[] = "Unknown Flare '";
    if (name.size() <= sizeof(prefix) || name.compare(0, sizeof(prefix) - 1, prefix) || name.back() != '\'')
      return false;
    icInt32Number raw = 0;
    const char *end = name.data() + name.size() - 1;
    const auto result = std::from_chars(name.data() + sizeof(prefix) - 1, end, raw);
    if (result.ec != std::errc() || result.ptr != end)
      return false;
    flare = static_cast<icMeasurementFlare>(static_cast<icUInt32Number>(raw));
  }
  return true;
}


const icChar *CIccInfo::GetMeasurementGeometryName(icMeasurementGeometry val)
{
  switch (val) {  // Directly use enum type, casting is not needed
  case icGeometryUnknown:
    return "Geometry Unknown";
  case icGeometry045or450:
    return "Geometry 0-45 or 45-0";
  case icGeometry0dord0:
    return "Geometry 0-d or d-0";
  default:
          std::snprintf(m_szStr, sizeof(m_szStr), "Unknown Geometry '%d'", (int)val);
    return m_szStr;
  }
}

const icChar *CIccInfo::GetRenderingIntentName(icRenderingIntent val, bool bIsV5)
{
  switch (val) {
  case icPerceptual:
    return "Perceptual";

  case icRelativeColorimetric:
    if (bIsV5)
      return "Relative";
    else
      return "Relative Colorimetric";

  case icSaturation:
    return "Saturation";

  case icAbsoluteColorimetric:
    if (bIsV5)
      return "Absolute";
    else
      return "Absolute Colorimetric";

  default:
    // ICC.1:2022 7.2.15 and ICC.2:2023 7.2.17 encode bytes 64-67 as a
    // uInt32Number. Preserve the original unsigned value in diagnostics.
    snprintf(m_szStr, m_bufSize, "Unknown Intent '%u'", static_cast<unsigned int>(val));
    return m_szStr;
  }
}

const icChar *CIccInfo::GetSpotShapeName(icSpotShape val)
{
  switch (val) {
  case icSpotShapeUnknown:
    return "Spot Shape Unknown";

  case icSpotShapePrinterDefault:
    return "Spot Shape Printer Default";

  case icSpotShapeRound:
    return "Spot Shape Round";

  case icSpotShapeDiamond:
    return "Spot Shape Diamond";

  case icSpotShapeEllipse:
    return "Spot Shape Ellipse";

  case icSpotShapeLine:
    return "Spot Shape Line";

  case icSpotShapeSquare:
    return "Spot Shape Square";

  case icSpotShapeCross:
    return "Spot Shape Cross";

  default:
    snprintf(m_szStr, m_bufSize, "Unknown Spot Shape '%d'", val);
    return m_szStr;
  }
}

const icChar *CIccInfo::GetStandardObserverName(icStandardObserver val)
{
  switch (val) {
  case icStdObsUnknown:
    return "Unknown observer";

  case icStdObs1931TwoDegrees:
    return "CIE 1931 (two degree) standard observer";

  case icStdObs1964TenDegrees:
    return "CIE 1964 (ten degree) standard observer";

  default:
    snprintf(m_szStr, m_bufSize, "Unknown Observer '%d'", val);
    return m_szStr;
  }
}

const icChar *CIccInfo::GetIlluminantName(icIlluminant val)
{
  switch (val) {
  case icIlluminantUnknown:
    return "Illuminant Unknown";

  case icIlluminantD50:
    return "Illuminant D50";

  case icIlluminantD65:
    return "Illuminant D65";

  case icIlluminantD93:
    return "Illuminant D93";

  case icIlluminantF2:
    return "Illuminant F2";

  case icIlluminantD55:
    return "Illuminant D55";

  case icIlluminantA:
    return "Illuminant A";

  case icIlluminantEquiPowerE:
    return "Illuminant EquiPowerE";

  case icIlluminantF8:
    return "Illuminant F8";

  case icIlluminantBlackBody:
    return "Illuminant Black Body";

  case icIlluminantDaylight:
    return "Illuminant Daylight";

  case icIlluminantB:
    return "Illuminant B";

  case icIlluminantC:
    return "Illuminant C";

  case icIlluminantF1:
    return "Illuminant F1";

  case icIlluminantF3:
    return "Illuminant F3";

  case icIlluminantF4:
    return "Illuminant F4";

  case icIlluminantF5:
    return "Illuminant F5";

  case icIlluminantF6:
    return "Illuminant F6";

  case icIlluminantF7:
    return "Illuminant F7";

  case icIlluminantF9:
    return "Illuminant F9";

  case icIlluminantF10:
    return "Illuminant F10";

  case icIlluminantF11:
    return "Illuminant F11";

  case icIlluminantF12:
    return "Illuminant F12";

  default:
    snprintf(m_szStr, m_bufSize, "Unknown Illuminant '%d'", val);
    return m_szStr;
  }
}

const icChar *CIccInfo::GetMeasurementUnit(icSignature sig)
{
  switch (sig) {
    case icSigStatusA:
      return "Status A";

    case icSigStatusE:
      return "Status E";

    case icSigStatusI:
      return "Status I";

    case icSigStatusT:
      return "Status T";

    case icSigStatusM:
      return "Status M";

    case icSigDN:
      return "DIN with no polarizing filter";

    case icSigDNP:
      return "DIN with polarizing filter";

    case icSigDNN:
      return "Narrow band DIN with no polarizing filter";

    case icSigDNNP:
      return "Narrow band DIN with polarizing filter";

    default:
    {
      char buf[10] = {0};
      buf[0] = (char)(sig>>24);
      buf[1] = (char)(sig>>16);
      buf[2] = (char)(sig>>8);
      buf[3] = (char)(sig);
      buf[4] = '\0';

      snprintf(m_szStr, m_bufSize, "Unknown Measurement Type '%s'", buf);
      return m_szStr;
    }
  }
}


const icChar *CIccInfo::GetProfileID(icProfileID *profileID)
{
  char *ptr = m_szStr;
  int i;

  for (i=0; i<16; i++, ptr+=2) {
    snprintf(ptr, m_bufSize-i*2, "%02x", profileID->ID8[i]);
  }

  return m_szStr;
}

bool CIccInfo::IsProfileIDCalculated(icProfileID *profileID)
{
  int i;

  for (i=0; i<16; i++) {
    if (profileID->ID8[i])
      break;
  }

  return i<16;
}

const icChar *CIccInfo::GetColorantEncoding(icColorantEncoding colorant)
{
  switch(colorant) {
    case icColorantITU:
      return "ITU-R BT.709";

    case icColorantSMPTE:
      return "SMPTE RP145-1994";

    case icColorantEBU:
      return "EBU Tech.3213-E";

    case icColorantP22:
      return "P22";

    case icColorantP3:
      return "P3";

    case icColorantBT2020:
      return "ITU-R BT.2020";

    default:
      return "Customized Encoding";
  }
}

/**
******************************************************************************
* Name: CIccInfo::CheckData
*
* Purpose: Validates the components of an XYZNumber.
*
*  Sign policy (#1808): a negative X or Y is reported as NonCompliant, but a
*  negative Z is only a Warning. The asymmetry is deliberate and follows from
*  how tristimulus values are produced.
*
*  A direct CIE integral cannot go negative. X/Y/Z are integrals of S(l)*R(l)
*  against the colour-matching functions, and the CIE 1931 2-deg / 1964 10-deg
*  observers have xbar, ybar, zbar >= 0 at every wavelength (by design -- unlike
*  the CIE RGB functions r/g/b, which carry large negative lobes near 440-550nm).
*  With a physical illuminant and a physical reflectance each integrand is a
*  product of non-negatives, so a negative component can only appear when one of
*  those assumptions is broken. Three mechanisms do so:
*
*   1. A non-CIE basis. Custom observers, cone-fundamental-derived CMFs or the
*      raw CIE RGB functions have negative lobes, so a stimulus carrying energy
*      in such a lobe integrates negative.
*   2. A signed linear transform applied after the integral. Chromatic
*      adaptation (Bradford / CAT02 / von Kries) and PCS/PCC matrices all have
*      negative off-diagonal terms, so the result is a signed combination rather
*      than an integral against a non-negative basis. Adapting a saturated,
*      gamut-boundary primary between two different white points can push a
*      component just below zero. This is the #1808 case: iccV5DspObsToV4Dsp
*      integrates against a custom observer and then applies a custom->standard
*      (D65->D50) PCC, and the red colorant emerges with Z < 0.
*   3. Non-physical spectral input. Measurement noise near the floor, or
*      least-squares spectral reconstruction overshoot, can yield a reflectance
*      that dips below zero in some band.
*
*  Those mechanisms are not channel-specific in principle, but their practical
*  incidence is very uneven, which is why only Z is relaxed:
*
*   Z - common. zbar has the narrowest support (~400-500nm, ~0 above 560nm), so
*       most colorants have a near-zero Z that a small signed correction flips,
*       and D65<->D50 adaptation applies its strongest signed scaling to the
*       short-wave channel. Both mechanisms load onto Z.
*   X - rarer. xbar's secondary red lobe, combined with certain adaptation
*       matrices, can make an X row net-negative for a saturated cyan/green at
*       the gamut boundary. Possible, but in practice a negative X much more
*       often signals a bad matrix or bad input than legitimate colorimetry.
*   Y - effectively never. ybar is the luminance channel: broad support, and
*       adaptation transforms are constructed to preserve luminance. A negative
*       Y is negative luminance, i.e. corruption.
*
*  So Z warns and X/Y stay NonCompliant. Should a real profile ever exhibit a
*  legitimately negative X arising from a documented adaptation or custom-observer
*  path, extending the same treatment to X would be justified -- but that should
*  be driven by such evidence rather than relaxed pre-emptively.
*
* Args:
*  sReport - string to add validation report to
*  XYZ - the XYZNumber to validate
*  sDesc - description of the item being validated (prefixed to any message)
*
* Return:
*  icValidateOK, icValidateWarning (negative Z) or icValidateNonCompliant
*  (negative X or Y)
******************************************************************************
*/
icValidateStatus CIccInfo::CheckData(std::string &sReport, const icXYZNumber &XYZ, std::string sDesc/*=""*/)
{
  icValidateStatus rv = icValidateOK;

  if (XYZ.X < 0) {
    sReport += icMsgValidateNonCompliant;
    sReport += sDesc;
    sReport += " - XYZNumber: Negative X value!\n";
    rv = icValidateNonCompliant;
  }

  if (XYZ.Y < 0) {
    sReport += icMsgValidateNonCompliant;
    sReport += sDesc;
    sReport += " - XYZNumber: Negative Y value!\n";
    rv = icMaxStatus(rv, icValidateNonCompliant);
  }

  // "Negative z-values can arise in some computations (e.g. chromatic adaptation)
  // and are legal" -- Phil Green, ICC (#1808). Warn rather than reject, so such a
  // profile is no longer marked NonCompliant; see the sign-policy note above for
  // why this applies to Z but not to the X and Y checks preceding it.
  if (XYZ.Z < 0) {
    sReport += icMsgValidateWarning;
    sReport += sDesc;
    sReport += " - XYZNumber: Negative Z value!\n";
    rv = icMaxStatus(rv, icValidateWarning);
  }

  return rv;
}

icValidateStatus CIccInfo::CheckData(std::string &sReport, const icFloatXYZNumber &XYZ, std::string sDesc/*=""*/)
{
  icValidateStatus rv = icValidateOK;

  if (XYZ.X < 0) {
    sReport += icMsgValidateNonCompliant;
    sReport += sDesc;
    sReport += " - FloatXYZNumber: Negative X value!\n";
    rv = icValidateNonCompliant;
  }

  if (XYZ.Y < 0) {
    sReport += icMsgValidateNonCompliant;
    sReport += sDesc;
    sReport += " - FloatXYZNumber: Negative Y value!\n";
    rv = icMaxStatus(rv, icValidateNonCompliant);
  }

  // Same sign policy as the fixed-point XYZNumber overload above (#1808): negative
  // Z warns, negative X/Y stay NonCompliant. Legality is a property of the physical
  // quantity rather than its encoding, so both paths must agree or the same colour
  // would validate differently depending only on how the tag stores it.
  if (XYZ.Z < 0) {
    sReport += icMsgValidateWarning;
    sReport += sDesc;
    sReport += " - FloatXYZNumber: Negative Z value!\n";
    rv = icMaxStatus(rv, icValidateWarning);
  }

  return rv;
}

icValidateStatus CIccInfo::CheckData(std::string &sReport, const icSpectralRange &range, std::string sDesc/*=""*/)
{
  icValidateStatus rv = icValidateOK;

  if (icF16toF(range.end)<=icF16toF(range.start)) {
    sReport += icMsgValidateNonCompliant;
    sReport += sDesc;
    sReport += " - spectralRange: end wavelength must be greater than start wavelength!\n";
    rv = icValidateNonCompliant;
  }

  if (range.steps<2) {
    sReport += icMsgValidateNonCompliant;
    sReport += sDesc;
    sReport += " - spectralRange: wavelength range must have at least two steps!\n";
    rv = icMaxStatus(rv, icValidateNonCompliant);
  }

  return rv;
}

icValidateStatus CIccInfo::CheckData(std::string &sReport, const icDateTimeNumber &dateTime, std::string sDesc/*=""*/)
{
  icValidateStatus rv = icValidateOK;

  struct tm timeBuf;
  struct tm *newtime = &timeBuf;
  time_t long_time;

  time( &long_time );                /* Get time as long integer. */
  newtime = localtime_r( &long_time, newtime );

  const size_t bufSize = 128;
  icChar buf[bufSize];
  if (dateTime.year<1992) {
    sReport += icMsgValidateWarning;
    sReport += sDesc;
    snprintf(buf, bufSize, " - %u: Invalid year!\n",dateTime.year);
    sReport += buf;
    rv = icValidateWarning;
  }

  int year = newtime->tm_year+1900;
  if (newtime->tm_mon==11 && newtime->tm_mday==31) {
    if (dateTime.year>(year+1)) {
      sReport += icMsgValidateWarning;
      sReport += sDesc;
      snprintf(buf, bufSize, " - %u: Invalid year!\n",dateTime.year);
      sReport += buf;
      rv = icMaxStatus(rv, icValidateWarning);
    }
  }
  else {
    if (dateTime.year>year) {
      sReport += icMsgValidateWarning;
      sReport += sDesc;
      snprintf(buf, bufSize, " - %u: Invalid year!\n",dateTime.year);
      sReport += buf;
      rv = icMaxStatus(rv, icValidateWarning);
    }
  }

  if (dateTime.month<1 || dateTime.month>12) {
    sReport += icMsgValidateWarning;
    sReport += sDesc;
    snprintf(buf, bufSize, " - %u: Invalid month!\n",dateTime.month);
    sReport += buf;
    rv = icMaxStatus(rv, icValidateWarning);
  }

  if (dateTime.day<1 || dateTime.day>31) {
    sReport += icMsgValidateWarning;
    sReport += sDesc;
    snprintf(buf, bufSize, " - %u: Invalid day!\n",dateTime.day);
    sReport += buf;
    rv = icMaxStatus(rv, icValidateWarning);
  }

  if (dateTime.month==2) {
    if (dateTime.day>29) {
      sReport += icMsgValidateWarning;
      sReport += sDesc;
      snprintf(buf, bufSize, " - %u: Invalid day for February!\n",dateTime.day);
      sReport += buf;
      rv = icMaxStatus(rv, icValidateWarning);
    }

    if (dateTime.day==29) {
      if ((dateTime.year%4)!=0) {
        sReport += icMsgValidateWarning;
        sReport += sDesc;
        snprintf(buf, bufSize, " - %u: Invalid day for February, year is not a leap year(%u)!\n",dateTime.day, dateTime.year);
        sReport += buf;
        rv = icMaxStatus(rv, icValidateWarning);
      }
    }
  }

  if (dateTime.hours>23) {
    sReport += icMsgValidateWarning;
    sReport += sDesc;
    snprintf(buf, bufSize, " - %u: Invalid hour!\n",dateTime.hours);
    sReport += buf;
    rv = icMaxStatus(rv, icValidateWarning);
  }

  if (dateTime.minutes>59) {
    sReport += icMsgValidateWarning;
    sReport += sDesc;
    snprintf(buf, bufSize, " - %u: Invalid minutes!\n",dateTime.minutes);
    sReport += buf;
    rv = icMaxStatus(rv, icValidateWarning);
  }

  if (dateTime.seconds>59) {
    sReport += icMsgValidateWarning;
    sReport += sDesc;
    snprintf(buf, bufSize, " - %u: Invalid seconds!\n",dateTime.hours);
    sReport += buf;
    rv = icMaxStatus(rv, icValidateWarning);
  }

  return rv;
}

// The only caller is CIccTagSpectralViewingConditions::Validate, which applies this
// to illuminantXYZ and to surroundXYZ.  Both fields carry absolute luminance in
// cd/m^2, so a Y of 1 is the signature of a producer that wrote chromaticity-
// normalized values instead -- normalizing divides every component by Y, which is
// what leaves Y at exactly 1.
//
// The test cannot be made exact, and that is a property of the data rather than of
// this implementation: a normalized XYZ and a genuine 1 cd/m^2 XYZ are the same
// three numbers.  Testing/Display carries the proof as a fixture pair --
// sRGB_D65_MAT-300cdm2.xml is 300 x (0.9504, 1.0, 1.0889) and sRGB_D65_MAT.xml is that
// same triple at Y = 1, which is simultaneously the normalized form and a legal
// 1 cd/m^2 dark surround.  Surrounds do live down there; the BT.2100 fixtures in
// this corpus use 5 cd/m^2.  So the finding is reported as a possibility rather
// than an assertion, and stays at Warning: no value of Y on its own proves the tag
// wrong.  Proving it wrong needs context this function is not given -- see #1811 for
// the corpus population where illuminantXYZ and surroundXYZ disagree on units.
icValidateStatus CIccInfo::CheckLuminance(std::string &sReport, const icFloatXYZNumber &XYZ, std::string sDesc/*=""*/)
{
  icValidateStatus rv = icValidateOK;

  // An absolute +/-0.01 window, not a relative one.  The comment added here with the
  // diagnostic said it "brackets exactly [0.99, 1.01]"; #2043 showed that to be wrong
  // in both directions, so it is restated rather than repeated.  The comparison is
  // strict, so in exact arithmetic the window is the OPEN interval (0.99, 1.01) and a
  // Y of exactly 0.99 falls outside it.  XYZ.Y is an icFloatNumber, though, and the
  // comparison promotes it to double: float(0.99) is 0.99000000953674316, which is
  // greater than 0.99 and therefore lands inside.  The effective edge is up to one
  // float ULP beyond the nominal one on each side.
  // Kept as it was -- widening it would start reaching into the physical range, where
  // the 5 cd/m^2 surrounds this corpus already uses would begin to trip it.
  if (fabs(XYZ.Y - 1.0) < 0.01) {
    sReport += icMsgValidateWarning;
    sReport += sDesc;
    sReport += " - XYZNumber Y is possibly normalized; Y should carry absolute luminance in cd/m^2.\n";
    rv = icValidateWarning;
  }

  return rv;
}


bool CIccInfo::IsValidSpace(icColorSpaceSignature sig)
{
  bool rv = true;

  switch(sig) {
  case icSigXYZData:
  case icSigLabData:
  case icSigLuvData:
  case icSigYCbCrData:
  case icSigYxyData:
  case icSigLmsData:
  case icSigRgbData:
  case icSigGrayData:
  case icSigHsvData:
  case icSigHlsData:
  case icSigCmykData:
  case icSigCmyData:
  case icSigMCH1Data:
  case icSigNamedData:
  case icSigGamutData:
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
    break;

  default:
    switch(icGetColorSpaceType(sig)) {
    case icSigNChannelData:
      break;
    default:
      rv = false;
    }
  }

  return rv;
}


bool CIccInfo::IsValidSpectralSpace(icColorSpaceSignature sig)
{
  bool rv = true;
  switch (icGetColorSpaceType(sig)) {
    case icSigReflectanceSpectralData:
    case icSigTransmisionSpectralData:
    case icSigRadiantSpectralData:
    case icSigBiSpectralReflectanceData:
    case icSigSparseMatrixReflectanceData:
      break;

    default:
      rv = false;
  }
  return rv;
}

CIccPixelBuf::CIccPixelBuf(int nChan/* =icDefaultPixelBufSize */) : m_buf{}
{
  if (nChan>icDefaultPixelBufSize) {
    m_pixel = new icFloatNumber[nChan];
  }
  else {
    m_pixel = m_buf;
  }
}

CIccPixelBuf::~CIccPixelBuf()
{
  if (m_pixel!=m_buf)
    delete [] m_pixel;
}

// ===========================================================================
// CIccUTF16String  (moved from IccUtilXml for shared use by IccJSON)
// ===========================================================================

CIccUTF16String::CIccUTF16String()
{
  m_alloc = 64;
  m_len = 0;
  m_str = (icUInt16Number*)calloc(m_alloc, sizeof(icUInt16Number));
  if (!m_str) {
    m_alloc = 0;
  }
}

CIccUTF16String::CIccUTF16String(const icUInt16Number *uzStr)
{
  m_len = WStrlen(uzStr);
  m_alloc = AllocSize(m_len);
  m_str = (icUInt16Number*)malloc(m_alloc * sizeof(icUInt16Number));
  if (!m_str) {
    m_alloc = 0;
    m_len = 0;
    return;
  }
  memcpy(m_str, uzStr, (m_len + 1) * sizeof(icUInt16Number));
}

CIccUTF16String::CIccUTF16String(const char *szStr)
{
  m_alloc = 64;
  m_len = 0;
  m_str = (icUInt16Number*)calloc(m_alloc, sizeof(icUInt16Number));
  if (!m_str) {
    m_alloc = 0;
    return;
  }
  FromUtf8(szStr, 0);
}

CIccUTF16String::CIccUTF16String(const CIccUTF16String &str)
{
  m_alloc = str.m_alloc;
  m_len = str.m_len;
  m_str = (icUInt16Number*)malloc(m_alloc * sizeof(icUInt16Number));
  if (!m_str) {
    m_alloc = 0;
    m_len = 0;
    return;
  }
  memcpy(m_str, str.m_str, m_alloc * sizeof(icUInt16Number));
}

CIccUTF16String::~CIccUTF16String()
{
  free(m_str);
}

void CIccUTF16String::Clear()
{
  m_len = 0;
  m_str[0] = 0;
}

bool CIccUTF16String::Resize(size_t len)
{
  if (len > m_alloc) {
    size_t nAlloc = AllocSize(len);
    m_str = (icUInt16Number*)icRealloc(m_str, nAlloc * sizeof(icUInt16Number));
    if (!m_str) { m_len = 0; return false; }
    m_alloc = nAlloc;
  }
  if (len > m_len)
    memset(&m_str[m_len], 0x0020, (len - m_len) * sizeof(icUInt16Number));
  m_len = len;
  m_str[m_len] = 0;
  return true;
}

size_t CIccUTF16String::WStrlen(const icUInt16Number *uzStr)
{
  size_t n = 0;
  while (uzStr[n]) n++;
  return n;
}

CIccUTF16String& CIccUTF16String::operator=(const CIccUTF16String &wstr)
{
  if (m_alloc <= wstr.m_alloc) {
    m_str = (icUInt16Number*)icRealloc(m_str, wstr.m_alloc * sizeof(icUInt16Number));
    m_alloc = m_str ? wstr.m_alloc : 0;
  }
  if (m_str) {
    m_len = wstr.m_len;
    memcpy(m_str, wstr.m_str, (m_len + 1) * sizeof(icUInt16Number));
  } else {
    m_len = 0;
  }
  return *this;
}

CIccUTF16String& CIccUTF16String::operator=(const char *szStr)
{
  FromUtf8(szStr, 0);
  return *this;
}

CIccUTF16String& CIccUTF16String::operator=(const icUInt16Number *uzStr)
{
  size_t n = WStrlen(uzStr);
  size_t nAlloc = AllocSize(n);
  if (m_alloc <= nAlloc) {
    m_str = (icUInt16Number*)icRealloc(m_str, nAlloc * sizeof(icUInt16Number));
    m_alloc = m_str ? nAlloc : 0;
  }
  if (m_str) {
    m_len = n;
    memcpy(m_str, uzStr, (m_len + 1) * sizeof(icUInt16Number));
  } else {
    m_len = 0;
  }
  return *this;
}

bool CIccUTF16String::FromUtf8(const char *szStr, size_t sizeSrc)
{
  if (!szStr) {
    szStr = "";
    sizeSrc = 0;
  }
  else if (!sizeSrc) {
    sizeSrc = strlen(szStr);
  }

  if (!m_str) {
    m_alloc = 64;
    m_str = (icUInt16Number*)calloc(m_alloc, sizeof(icUInt16Number));
    if (!m_str) {
      m_alloc = 0;
      m_len = 0;
      return false;
    }
  }

  if (sizeSrc) {
    const size_t maxUnits = ((size_t)-1) / sizeof(icUInt16Number);
    if (sizeSrc > (maxUnits - 64) / 2) {
      m_len = 0;
      m_str[0] = 0;
      return false;
    }

    size_t nAlloc = AllocSize(sizeSrc * 2);
    if (m_alloc <= nAlloc) {
      m_str = (icUInt16Number*)icRealloc(m_str, nAlloc * sizeof(icUInt16Number));
      if (!m_str) {
        m_alloc = 0;
        m_len = 0;
        return false;
      }
      m_alloc = nAlloc;
    }

    memset(m_str, 0, m_alloc * sizeof(icUInt16Number));
    UTF16 *szDest = m_str;
    const UTF8 *srcStart = (const UTF8*)szStr;
    icUtfConversionResult conv = icConvertUTF8toUTF16(&srcStart, (const UTF8*)&szStr[sizeSrc],
                                                      &szDest, &szDest[m_alloc - 1],
                                                      strictConversion);
    if (conv != conversionOK || srcStart != (const UTF8*)&szStr[sizeSrc]) {
      m_len = 0;
      m_str[0] = 0;
      return false;
    }
    m_len = (size_t)(szDest - m_str);
    if (m_len && m_str[0] == 0xfeff) {
      memmove(m_str, m_str + 1, (m_len - 1) * sizeof(icUInt16Number));
      m_len--;
    }
    m_str[m_len] = 0;
  } else {
    m_len = 0;
    m_str[0] = 0;
  }
  return true;
}

const char *CIccUTF16String::ToUtf8(std::string &buf)
{
  return icUtf16ToUtf8(buf, m_str, (int)m_len);
}

const wchar_t *CIccUTF16String::ToWString(std::wstring &buf)
{
  buf.clear();
  for (size_t i = 0; i < m_len; i++)
    buf += (wchar_t)m_str[i];
  return buf.c_str();
}

const char *icUtf16ToUtf8(std::string &buf, const icUInt16Number *szSrc, int sizeSrc)
{
  if (!szSrc) {
    buf.clear();
    return buf.c_str();
  }
  if (!sizeSrc)
    sizeSrc = (int)CIccUTF16String::WStrlen(szSrc);
  if (sizeSrc < 0) {
    buf.clear();
    return buf.c_str();
  }
  size_t n = (size_t)sizeSrc * 4u;
  if (n) {
    char *szBuf = (char*)malloc(n + 1);
    if (!szBuf) {
      buf.clear();
      return buf.c_str();
    }
    // icConvertUTF16toUTF8 stores its advanced cursor through a UTF8** out
    // parameter. The old (UTF8**)&szDest aimed that at a char* object, so the
    // callee wrote a UTF8* through a char* lvalue and this function read it
    // back as char* -- undefined for the same reason as :707 above. Declaring
    // the cursor UTF8* removes the pun rather than hiding it; UTF8 is unsigned
    // char, so the bytes written and the length computed are unchanged.
    UTF8 *szDest = (UTF8*)szBuf;
    icConvertUTF16toUTF8(&szSrc, &szSrc[sizeSrc], &szDest, (UTF8*)&szBuf[n], lenientConversion);
    *szDest = '\0';
    buf.assign(szBuf, (size_t)(szDest - (UTF8*)szBuf));
    free(szBuf);
  } else {
    buf.clear();
  }
  return buf.c_str();
}

const unsigned short *icUtf8ToUtf16(CIccUTF16String &buf, const char *szSrc, int sizeSrc)
{
  if (!buf.FromUtf8(szSrc, sizeSrc))
    return NULL;
  return buf.c_str();
}

const char *icWCharToUtf8(std::string &buf, const wchar_t *szSrc, size_t sizeSrc)
{
  if (!szSrc) {
    buf.clear();
    return buf.c_str();
  }

  if (!sizeSrc)
    sizeSrc = wcslen(szSrc);
  if (sizeSrc == 0) {
    buf.clear();
    return buf.c_str();
  }

  size_t n = sizeSrc * 4u;
  if (n) {
    char *szBuf = (char*)malloc(n + 1);
    if (!szBuf) {
      buf.clear();
      return buf.c_str();
    }
    // Same UTF8** out-parameter pun as icUtf16ToUtf8 above, on both arms of
    // the WCHAR_MAX branch.
    UTF8 *szDest = (UTF8*)szBuf;
#if WCHAR_MAX > 65535
    // #2526: a 32-bit wchar_t string is not always UTF-32 here.  The dictType
    // names and values this function converts for IccTagXml.cpp and
    // IccTagJson.cpp hold UTF-16 code units, one per wchar_t --
    // CIccTagDict::Read and CIccUTF16String::ToWString store them that way,
    // and CIccTagDict::Write narrows each wchar_t back to 16 bits.  Read as
    // UTF-32, a character above U+FFFF arrived as two surrogates and came out
    // as six bytes of CESU-8, which libxml2 refuses.
    //
    // So this arm now ends in icConvertUTF16toUTF8 too, as the Windows arm
    // does.  A wchar_t above U+FFFF, which only real UTF-32 holds, is split
    // into its surrogate pair first, and the UTF-16 converter joins a pair in
    // whichever form it arrived.  Valid UTF-32 gives the same bytes as
    // before.  Only surrogate values change, and UTF-32 cannot contain them:
    // a pair is joined, and a lone one becomes U+FFFD -- or, if it is a high
    // surrogate that ends the string, is dropped -- as on Windows (#2511).
    // Every wchar_t yields at most 4 bytes, so n is still enough.
    icUtf16Vector units;
    units.reserve(sizeSrc);
    for (size_t i = 0; i < sizeSrc; i++) {
      UTF32 ch = (UTF32)szSrc[i];
      if (ch <= 0xFFFF) {
        units.push_back((UTF16)ch);
      } else if (ch <= 0x10FFFF) {
        ch -= 0x10000;
        units.push_back((UTF16)(0xD800 + (ch >> 10)));
        units.push_back((UTF16)(0xDC00 + (ch & 0x3FF)));
      } else {
        units.push_back(0xFFFD);  // past U+10FFFF, as icConvertUTF32toUTF8 did
      }
    }
    const UTF16 *szPtr = units.data();
    icConvertUTF16toUTF8(&szPtr, szPtr + units.size(), &szDest, (UTF8*)&szBuf[n], lenientConversion);
#else
    const UTF16 *szPtr = (const UTF16 *)szSrc;
    icConvertUTF16toUTF8(&szPtr, &szPtr[sizeSrc], &szDest, (UTF8*)&szBuf[n], lenientConversion);
#endif
    *szDest = '\0';
    buf.assign(szBuf, (size_t)(szDest - (UTF8*)szBuf));
    free(szBuf);
  } else {
    buf.clear();
  }

  return buf.c_str();
}

// ---------------------------------------------------------------------------
// Date/time and rendering intent string parsing
// ---------------------------------------------------------------------------

// Consume up to nMaxDigits ASCII decimal digits into nOut. Returns false if there
// is no digit at all, or if the value could not be stored in the icUInt16Number
// fields of icDateTimeNumber without changing it (#1831). Only '0'-'9' advance the
// cursor: no sign and no whitespace is accepted, which is the point -- the "%u" this
// replaces took a leading '-' and negated it into a huge unsigned value.
static bool icParseDateTimeField(const icChar *&p, int nMaxDigits, unsigned int &nOut)
{
  unsigned int v = 0;
  int nDigits = 0;

  // nMaxDigits is at most 5 here, so v stays <= 99999 and the accumulation itself
  // cannot overflow before the range test below rejects the value.
  while (nDigits < nMaxDigits && *p >= '0' && *p <= '9') {
    v = v * 10 + (unsigned int)(*p - '0');
    ++p;
    ++nDigits;
  }

  if (!nDigits || v > 65535u)
    return false;

  nOut = v;
  return true;
}

static bool icParseDateTimeSep(const icChar *&p, icChar sep)
{
  if (*p != sep)
    return false;
  ++p;
  return true;
}

/**
******************************************************************************
* Name: icGetDateTimeValue
*
* Purpose: Parses an ISO-8601-style "YYYY-MM-DDTHH:MM:SS" string (or "now") into
*  an icDateTimeNumber.
*
*  This used to be a bare sscanf("%u-%02u-%02uT%02u:%02u:%02u") whose return value
*  was discarded (#1831). That was unsafe in three ways, all reachable from
*  iccFromXml/iccFromJson on attacker-supplied input:
*
*   1. The conversion count was ignored, so a string that matched only part of the
*      format left the remaining fields holding whatever the previous iteration or
*      initialisation had put there.
*   2. "%u" accepts a leading '-' and negates the result into a large unsigned
*      value, so "-1" parsed as 4294967295.
*   3. Every field was assigned into the icUInt16Number members of
*      icDateTimeNumber before anything checked its range, so an out-of-range value
*      was silently truncated -- UBSan reported year 590359881 arriving as 11593.
*
*  Parsing is now explicit: each field must be a run of decimal digits that fits in
*  icUInt16Number, each separator must be present, and the whole string must be
*  consumed apart from surrounding whitespace. Anything else yields an all-zero
*  icDateTimeNumber, which is the conventional ICC "date unknown" value and is what
*  CIccInfo::CheckData already reports on (as an "Invalid month/day" warning), so a
*  malformed date still surfaces to the user rather than becoming a plausible-looking
*  wrong one.
*
*  The accepted grammar is "YYYY-MM-DD" optionally followed by "THH:MM:SS". Both
*  denote a complete instant -- a date alone means midnight on that day, which is
*  what the old sscanf produced for it -- so both are kept. Reduced-precision forms
*  such as "YYYY-MM" are not accepted, because a zero day is not a calendar date;
*  the old code turned those into 2026-07-00, a date that never existed. Once a 'T'
*  appears it promises a time, so an incomplete one after it is rejected rather than
*  silently zero-filled.
*
*  Note the range test is deliberately only the icUInt16Number bound, not the
*  calendar bounds: a structurally valid but nonsensical date such as month 59 is
*  still passed through so that CheckData can report precisely which field is wrong.
*  Tightening it here would replace that specific diagnostic with a bare zeroed date.
*
* Args:
*  str - the string to parse, or "now" for the current local time
*
* Return:
*  the parsed icDateTimeNumber, or an all-zero value if str is null or malformed
******************************************************************************
*/
icDateTimeNumber icGetDateTimeValue(const icChar *str)
{
  unsigned int day=0, month=0, year=0, hours=0, minutes=0, seconds=0;
  icDateTimeNumber dateTime = {};

  if (!str)
    return dateTime;

  if (!stricmp(str, "now")) {
    time_t rawtime;
    struct tm timeBuf;
    struct tm *timeinfo = &timeBuf;
    time(&rawtime);
    timeinfo = localtime_r(&rawtime,timeinfo);
    year    = timeinfo->tm_year + 1900;
    month   = timeinfo->tm_mon  + 1;
    day     = timeinfo->tm_mday;
    hours   = timeinfo->tm_hour;
    minutes = timeinfo->tm_min;
    seconds = timeinfo->tm_sec;
  } else {
    const icChar *p = str;

    // XML/JSON text nodes can carry surrounding whitespace, which the old sscanf
    // skipped implicitly; keep accepting it so existing documents still parse.
    while (*p==' ' || *p=='\t' || *p=='\r' || *p=='\n')
      ++p;

    // The year is written with a variable width ("%d"/"%04u" across the writers,
    // and the fuzz corpus contains 5-digit years), so allow up to 5 digits there
    // and exactly the 2 the writers emit for the remaining fields.
    bool bOk = icParseDateTimeField(p, 5, year) &&
               icParseDateTimeSep(p, '-') &&
               icParseDateTimeField(p, 2, month) &&
               icParseDateTimeSep(p, '-') &&
               icParseDateTimeField(p, 2, day);

    // The time part is optional: a bare "YYYY-MM-DD" is a valid ISO-8601 date and
    // already meant midnight on that day under the old sscanf (it matched three
    // fields and left the rest at their zero initialisation), so it keeps that
    // meaning here -- iccFromXml/iccFromJson are authoring tools and a hand-written
    // date without a time is entirely reasonable input. The 'T' designator is what
    // promises a time, so once it appears the whole HH:MM:SS must follow.
    if (bOk && *p == 'T') {
      ++p;
      bOk = icParseDateTimeField(p, 2, hours) &&
            icParseDateTimeSep(p, ':') &&
            icParseDateTimeField(p, 2, minutes) &&
            icParseDateTimeSep(p, ':') &&
            icParseDateTimeField(p, 2, seconds);
    }

    if (bOk) {
      while (*p==' ' || *p=='\t' || *p=='\r' || *p=='\n')
        ++p;
      bOk = (*p == '\0');
    }

    if (!bOk)
      return dateTime;
  }

  dateTime.year    = (icUInt16Number)year;
  dateTime.month   = (icUInt16Number)month;
  dateTime.day     = (icUInt16Number)day;
  dateTime.hours   = (icUInt16Number)hours;
  dateTime.minutes = (icUInt16Number)minutes;
  dateTime.seconds = (icUInt16Number)seconds;
  return dateTime;
}

icRenderingIntent icGetRenderingIntentValue(const icChar *szRenderingIntent)
{
  if (!strcmp(szRenderingIntent, "Perceptual"))
    return icPerceptual;
  if (!strcmp(szRenderingIntent, "Media-relative colorimetric") ||
      !strcmp(szRenderingIntent, "Relative") ||
      !strcmp(szRenderingIntent, "Relative Colorimetric"))
    return icRelativeColorimetric;
  if (!strcmp(szRenderingIntent, "Saturation"))
    return icSaturation;
  if (!strcmp(szRenderingIntent, "ICC-absolute colorimetric") ||
      !strcmp(szRenderingIntent, "Absolute") ||
      !strcmp(szRenderingIntent, "Absolute Colorimetric"))
    return icAbsoluteColorimetric;
  return icPerceptual;
}

icStandardObserver icGetNamedStandardObserverValue(const icChar *str)
{
  if (!strcmp(str, "Unknown observer") ||
      !strcmp(str, "Unknown Observer"))
    return icStdObsUnknown;
  if (!strcmp(str, "CIE 1931 (two degree) standard observer") ||
      !strcmp(str, "CIE 1931 standard colorimetric observer"))
    return icStdObs1931TwoDegrees;
  if (!strcmp(str, "CIE 1964 (ten degree) standard observer") ||
      !strcmp(str, "CIE 1964 standard colorimetric observer"))
    return icStdObs1964TenDegrees;
  return icStdObsCustom;
}

icIlluminant icGetIlluminantValue(const icChar *str)
{
  if (!strcmp(str, "Illuminant Unknown"))                                         return icIlluminantUnknown;
  if (!strcmp(str, "Illuminant D50")  || !strcmp(str, "D50"))                    return icIlluminantD50;
  if (!strcmp(str, "Illuminant D65")  || !strcmp(str, "D65"))                    return icIlluminantD65;
  if (!strcmp(str, "Illuminant D93")  || !strcmp(str, "D93"))                    return icIlluminantD93;
  if (!strcmp(str, "Illuminant F2")   || !strcmp(str, "F2"))                     return icIlluminantF2;
  if (!strcmp(str, "Illuminant D55")  || !strcmp(str, "D55"))                    return icIlluminantD55;
  if (!strcmp(str, "Illuminant A")    || !strcmp(str, "A"))                      return icIlluminantA;
  if (!strcmp(str, "Illuminant EquiPowerE") || !strcmp(str, "Illuminant E") || !strcmp(str, "E")) return icIlluminantEquiPowerE;
  if (!strcmp(str, "Illuminant F8")   || !strcmp(str, "F8"))                     return icIlluminantF8;
  if (!strcmp(str, "Illuminant Black Body") || !strcmp(str, "Black Body"))       return icIlluminantBlackBody;
  if (!strcmp(str, "Illuminant Daylight")   || !strcmp(str, "Daylight"))         return icIlluminantDaylight;
  if (!strcmp(str, "Illuminant B")    || !strcmp(str, "B"))                      return icIlluminantB;
  if (!strcmp(str, "Illuminant C")    || !strcmp(str, "C"))                      return icIlluminantC;
  if (!strcmp(str, "Illuminant F1")   || !strcmp(str, "F1"))                     return icIlluminantF1;
  if (!strcmp(str, "Illuminant F3")   || !strcmp(str, "F3"))                     return icIlluminantF3;
  if (!strcmp(str, "Illuminant F4")   || !strcmp(str, "F4"))                     return icIlluminantF4;
  if (!strcmp(str, "Illuminant F5")   || !strcmp(str, "F5"))                     return icIlluminantF5;
  if (!strcmp(str, "Illuminant F6")   || !strcmp(str, "F6"))                     return icIlluminantF6;
  if (!strcmp(str, "Illuminant F7")   || !strcmp(str, "F7"))                     return icIlluminantF7;
  if (!strcmp(str, "Illuminant F9")   || !strcmp(str, "F9"))                     return icIlluminantF9;
  if (!strcmp(str, "Illuminant F10")  || !strcmp(str, "F10"))                    return icIlluminantF10;
  if (!strcmp(str, "Illuminant F11")  || !strcmp(str, "F11"))                    return icIlluminantF11;
  if (!strcmp(str, "Illuminant F12")  || !strcmp(str, "F12"))                    return icIlluminantF12;
  return icIlluminantCustom;
}

icMeasurementUnitSig icGetMeasurementValue(const icChar *str)
{
  if (!strcmp(str, "Status A"))                                       return icSigStatusA;
  if (!strcmp(str, "Status E"))                                       return icSigStatusE;
  if (!strcmp(str, "Status I"))                                       return icSigStatusI;
  if (!strcmp(str, "Status T"))                                       return icSigStatusT;
  if (!strcmp(str, "Status M"))                                       return icSigStatusM;
  if (!strcmp(str, "DIN with no polarizing filter"))                  return icSigDN;
  if (!strcmp(str, "DIN with polarizing filter"))                     return icSigDNP;
  if (!strcmp(str, "Narrow band DIN with no polarizing filter"))      return icSigDNN;
  if (!strcmp(str, "Narrow band DIN with polarizing filter"))         return icSigDNNP;
  return icSigStatusA;
}

#ifdef USEICCDEVNAMESPACE
} //namespace iccDEV
#endif
