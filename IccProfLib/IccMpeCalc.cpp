/** @file
    File:       IccMpeCalc.cpp

    Contains:   Implementation of Calculator Element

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
#include <cstring>
#include <cstdlib>
#include <cctype>
#include <new>
#include "IccMpeBasic.h"
#include "IccMpeCalc.h"
#include "IccIO.h"
#include <map>
#include <limits>
#include <string>
#include <set>
#include <vector>
#include "IccUtil.h"
#include "IccProfile.h"

//#define ICC_VERBOSE_CALC_APPLY 1

static icInt32Number icCalcSaturatingIntCast(double v)
{
  if (std::isnan(v))
    return 0;

  if (v >= (double)std::numeric_limits<icInt32Number>::max())
    return std::numeric_limits<icInt32Number>::max();

  if (v <= (double)std::numeric_limits<icInt32Number>::lowest())
    return std::numeric_limits<icInt32Number>::lowest();

  return (icInt32Number) std::lround(std::trunc(v));
}

static icInt32Number icCalcSaturatingRound(icFloatNumber v)
{
  if (std::isnan(v))
    return 0;

  if (std::isinf(v))
    return (v < 0.0f) ? std::numeric_limits<icInt32Number>::lowest() : std::numeric_limits<icInt32Number>::max();

  double rounded = (v >= 0.0f) ? (double)v + 0.5 : (double)v - 0.5;
  return icCalcSaturatingIntCast(rounded);
}

static bool icCalcAddUInt32(icUInt32Number a, icUInt32Number b, icUInt32Number &sum)
{
  if (a > std::numeric_limits<icUInt32Number>::max() - b)
    return false;

  sum = a + b;
  return true;
}

static bool icCalcTempSpan(icUInt32Number pos, icUInt32Number countMinusOne,
                           icUInt32Number nMaxTemp, icUInt32Number &count)
{
  if (!icCalcAddUInt32(countMinusOne, 1, count))
    return false;

  if (pos >= nMaxTemp || count > nMaxTemp - pos)
    return false;

  return true;
}

static bool icCalcSubSequenceFits(icUInt32Number start, icUInt32Number count,
                                  icUInt32Number nOps)
{
  return start <= nOps && count <= nOps - start;
}


class CIccConsoleDebugger : public IIccCalcDebugger
{
public:

  virtual ~CIccConsoleDebugger() {}

  virtual void BeginApply()
  {
    printf("\nBegin Calc Apply\n");
  }

  virtual void EndApply()
  {
    printf("End Calculator Apply\n\n");
    fflush(stdout);
  }

  virtual bool BeforeOp(SIccCalcOp *op, SIccOpState &os, SIccCalcOp * /* ops */)
  {
    if (op->sig == icSigIfOp || op->sig == icSigSelectOp) {
      printf("Start:");
        std::string opDesc;
      op->Describe(opDesc, 100); // TODO - propogate nVerboseness
      printf("%9s\t", opDesc.c_str());
      for (int j = 0; j < (int)os.pStack->size(); j++)
        printf(" %.4f", (*os.pStack)[j]);
      printf("\n");
    }
    return false;
  }

  virtual bool AfterOp(SIccCalcOp *op, SIccOpState &os, SIccCalcOp * /* ops */)
  {
    if (op->sig == icSigDataOp) {
      printf("%9s\t", "data");
    }
    else {
      if (op->sig == icSigIfOp || op->sig == icSigSelectOp) {
        printf("End:");
      }
      std::string opDesc;
      op->Describe(opDesc, 100); // TODO - propogate nVerboseness
      printf("%9s\t", opDesc.c_str());
    }

    for (int j = 0; j < (int)os.pStack->size(); j++)
      printf(" %.4f", (*os.pStack)[j]);
    printf("\n");

    if (op->sig==icSigIfOp || op->sig==icSigSelectOp)
      printf("\n");
    fflush(stdout);

    return false;
  }
  virtual void Error(const char *szMsg)
  {
    printf("%s\n", szMsg);
  }
};

static CIccConsoleDebugger g_ConsoleDebugger;

#ifdef ICC_VERBOSE_CALC_APPLY
static IIccCalcDebugger *g_pDebugger = &g_ConsoleDebugger;
#else
static IIccCalcDebugger *g_pDebugger = icCalcDebuggerNone;
#endif

void IIccCalcDebugger::SetDebugger(IIccCalcDebugger *pDebugger)
{
  if (pDebugger == icCalcDebuggerConsole)
    g_pDebugger = &g_ConsoleDebugger;
  else 
    g_pDebugger = pDebugger;
}

inline bool
OsPopArg( SIccOpState &os, icFloatNumber &X )
{
  if (!os.pStack->size())
    return false;
  X = *(os.pStack->rbegin());
  os.pStack->pop_back();
  return true;
}

inline bool
OsPopArgs( SIccOpState &os, icFloatNumber *X, const icUInt32Number N )
{
  size_t ss = os.pStack->size();
  if (N > ss)
    return false;
  icFloatNumber *sv = &(*os.pStack)[ss-N];
  memcpy( X, sv, N*sizeof(icFloatNumber));
  os.pStack->resize(ss-N);
  return true;
}

inline void
OsPushArg( SIccOpState &os, const icFloatNumber &X )
{
  os.pStack->push_back(X);
}

inline void
OsPushArgs( SIccOpState &os, const icFloatNumber *X, const icUInt32Number N )
{
  size_t ss = os.pStack->size();
  os.pStack->resize( ss + N );
  icFloatNumber *sv = &(*os.pStack)[ss];
  memcpy(sv, X, N*sizeof(icFloatNumber));
}

inline bool
OsShrinkArgs( SIccOpState &os, const int N )
{
  if (N < 0)
    return false;
  icUInt32Number nv = N;
  size_t ss = os.pStack->size();
  if (nv > ss)
    return false;
  os.pStack->resize(ss-nv);
  return true;
}

inline void
OsExtendArgs( SIccOpState &os, const size_t N )
{
  size_t ss = os.pStack->size();
  os.pStack->resize(ss + N);
}


class CIccOpDefInvalid : public IIccOpDef
{
public:
  virtual bool IsValid(CIccMpeCalculator * /* pCalc */, SIccCalcOp & /* op */) { return false; }
  virtual bool Exec(SIccCalcOp *op, SIccOpState & /* os */)
  {
    if (g_pDebugger)
    {
      std::string opDesc;
      op->Describe(opDesc, 100); // TODO - propogate nVerboseness
      std::string line = "Unknown operator: ";
      line += opDesc;
      g_pDebugger->Error(line.c_str());
    }
    return false;
  }
};

class CIccOpDefData : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    icUInt32Number n, j;
    // Count the run of data operations each time instead of caching it in
    // op->extra.  The op array belongs to the calculator and is shared by every
    // apply object, so the cached write raced between threads applying the
    // same transform (#3069).  The run ends at the end of the sequence being
    // executed, so a count made once in Begin() would need its own walk of the
    // if/else/case structure; a count over the whole array would merge a
    // block's last run with the data after the block.
    for (n=1; n+os.idx<os.nOps; n++)
      if (op[n].sig!=icSigDataOp)
        break;
    size_t ss = os.pStack->size();
    os.pStack->resize(ss+n);
    icFloatNumber *s = &(*os.pStack)[ss];
    for (j=0; j<n; j++) {
      s[j] = op[j].data.num;
    }
    os.idx += n-1;
    return true;
  }
};

class CIccOpDefPop : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    size_t ss = os.pStack->size();
    if (((size_t)op->data.select.v1+1)>ss)
      return false;
    os.pStack->resize(ss-(op->data.select.v1+1));
    return true;
  }
};

class CIccOpDefOutputChan : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    return OsPopArgs(os, &os.output[op->data.select.v1], op->data.select.v2+1);
  }
};

class CIccOpDefInputChan : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    OsPushArgs(os, &os.pixel[op->data.select.v1], op->data.select.v2+1);
    return true;
  }
};

class CIccOpDefTempGetChan : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    OsPushArgs(os, &os.temp[op->data.select.v1], op->data.select.v2+1);
    return true;
  }
};

class CIccOpDefTempPutChan : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    return OsPopArgs(os, &os.temp[op->data.select.v1], op->data.select.v2+1);
  }
};

class CIccOpDefTempSaveChan : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    size_t ss = os.pStack->size();
    size_t n=op->data.select.v2+1;

    if (n>ss)
      return false;

    icFloatNumber *s = &(*os.pStack)[ss - n];
    memcpy(&os.temp[op->data.select.v1], s, n*sizeof(icFloatNumber));
    return true;
  }
};

class CIccOpDefEnvVar : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    icSigCmmEnvVar sig = (icSigCmmEnvVar) op->data.size;
    icFloatNumber val=0.0;

    if (sig==icSigTrueVar) {
      OsPushArg(os,(icFloatNumber)1.0);
      OsPushArg(os,(icFloatNumber)1.0);
    }
    else if (sig==icSigNotDefVar) {
      OsPushArg(os,(icFloatNumber)0.0);
      OsPushArg(os,(icFloatNumber)0.0);
    }
    else if (os.pApply->GetEnvVar(sig, val)) {
      OsPushArg(os,(icFloatNumber)val);
      OsPushArg(os,(icFloatNumber)1.0);
    }
    else {
      OsPushArg(os,(icFloatNumber)0.0);
      OsPushArg(os,(icFloatNumber)0.0);
    }
    return true;
  }
};

class CIccOpDefSubElement : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    CIccSubCalcApply *pElemApply = os.pApply->GetApply(op->data.select.v1);
    if (!pElemApply)
      return false;

    icUInt16Number nSrc = pElemApply->NumInputChannels();
    icUInt16Number nDst = pElemApply->NumOutputChannels();
    if (!nSrc || !nDst)
      return false;

    size_t ss = os.pStack->size();
    if (nSrc>ss)
      return false;
    icFloatNumber *s = &(*os.pStack)[ss - nSrc];

    if (os.pScratch->size()<(size_t)nDst)
      os.pScratch->resize(nDst);

    icFloatNumber *d = &(*os.pScratch)[0];

    pElemApply->Apply(d, s);

    size_t ns = (size_t)( ss + (int)nDst - (int)nSrc );
    if (ns < nDst || ns > icMaxDataStackSize)
      return false;

    if (ns != ss)
      os.pStack->resize(ns);

    s = &(*os.pStack)[ns - nDst];
    memcpy(s, d, nDst*sizeof(icFloatNumber));
    return true;
  }
};

class CIccOpDefCopy : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    size_t stackSize = os.pStack->size();
    int n=op->data.select.v1+1;
    int t=op->data.select.v2+1;
    if (n>(int)stackSize)
      return false;

    if (n && t) {
      size_t ntSize = (size_t)n * (size_t)t;
      if (ntSize > size_t(icMaxDataStackSize))
        return false;
      OsExtendArgs(os,ntSize);

      icFloatNumber *to = &(*os.pStack)[stackSize];
      icFloatNumber *from = to-n;

      // Seed one copy, then duplicate the initialized block geometrically.
      // Large repeat counts such as copy(1,64257) are valid, but issuing one
      // memcpy per repeat lets sampled calculator curves multiply that call
      // overhead billions of times.  Every source range below is initialized
      // and disjoint from its destination, and ntSize retains the calculator
      // stack's existing bound.
      size_t copied = (size_t)n;
      memcpy(to, from, copied*sizeof(icFloatNumber));
      while (copied < ntSize) {
        size_t chunk = std::min(copied, ntSize-copied);
        memcpy(to+copied, to, chunk*sizeof(icFloatNumber));
        copied += chunk;
      }
    }
    return true;
  }
};

class CIccOpDefPositionDup : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    size_t stackSize = os.pStack->size();
    int j, n=op->data.select.v1+1;
    int t=op->data.select.v2+1;
    if (n>(int)stackSize)
      return false;

    if (n && t) {
      OsExtendArgs(os,(size_t)t);

      icFloatNumber *to = &(*os.pStack)[stackSize];
      icFloatNumber *from = to-n;

      for (j=0; j<t; j++) {
        to[j] = *from;
      }
    }
    return true;
  }
};

class CIccOpDefFlip : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    int n = op->data.select.v1+2;
    size_t ss = os.pStack->size();
    if (n>(int)ss)
      return false;
    icFloatNumber *s = &(*os.pStack)[ss-n];
    icFloatNumber t;
    int j, k;
    for (j=0, k=n-1; j<k; j++, k--) {
      t = s[j];
      s[j] = s[k];
      s[k] = t;
    }
    return true;
  }
};

class CIccOpDefRotateLeft : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    int nCopy = op->data.select.v1+1;
    int nPos = op->data.select.v2+1;

    if (nCopy) {
      int next = nPos;
      if (os.pScratch->size()<(size_t)nCopy)
        os.pScratch->resize(nCopy);

      icFloatNumber *copyList = &(*os.pScratch)[0];

      if (!OsPopArgs(os, copyList, nCopy))
        return false;

      int j;
      for (j=0; j<nCopy; j++) {
        OsPushArg(os,copyList[(j+next)%nCopy]);
      }
    }
    return true;
  }
};

class CIccOpDefRotateRight : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    int nCopy = op->data.select.v1+1;
    int nPos = (op->data.select.v2+1)%nCopy;

    if (nCopy) {
      int next = nCopy - nPos;
      if (os.pScratch->size()<(size_t)nCopy)
        os.pScratch->resize(nCopy);

      icFloatNumber *copyList = &(*os.pScratch)[0];

      if (!OsPopArgs(os, copyList, nCopy))
        return false;

      int j;
      for (j=0; j<nCopy; j++) {
        OsPushArg(os,copyList[(j+next)%nCopy]);
      }
    }
    return true;
  }
};

class CIccOpDefTranspose : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    size_t ss = os.pStack->size();
    int r=op->data.select.v1+1;
    int c=op->data.select.v2+1;
    // v1/v2 are icUInt16Number, so r and c can each reach 65536 and r*c can reach
    // ~2^32 -- well past INT_MAX.  Computing the product in int overflowed (UBSan:
    // "65536 * 32768 cannot be represented in type 'int'", #1448) and wrapped to a
    // negative value that slipped past the "nSize>ss" guard, leading to a bad
    // resize / out-of-bounds stack index.  Compute the product in size_t (as the
    // sibling op at OsExtendArgs already does) so the guard rejects oversized
    // requests; once it passes, nSize<=ss<=icMaxDataStackSize so it fits an int.
    size_t nSize = (size_t)r*(size_t)c;

    if (nSize>ss)
      return false;

    if (r>1 && c>1) {
      int j, k;

      if (os.pScratch->size()<nSize)
        os.pScratch->resize(nSize);

      icFloatNumber *ptrStack = &(*os.pStack)[ss-nSize];
      icFloatNumber *ptrScratch = &(*os.pScratch)[0];
      icFloatNumber *start = ptrStack;
      icFloatNumber *to = ptrScratch;

      for (k=0; k<c; k++) {
        icFloatNumber *from = start;
        for (j=0; j<r; j++) {
          *to++ = *from;
          from += c;
        }
        start++;
      }
      memcpy(ptrStack, ptrScratch, nSize*sizeof(icFloatNumber));
    }
    return true;
  }
};

class CIccOpDefSolve : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    size_t ss = os.pStack->size();
    int r=op->data.select.v1+1;
    int c=op->data.select.v2+1;
    // r and c (icUInt16Number+1) can each reach 65536, so r*c can reach ~2^32 --
    // past INT_MAX.  The int product overflowed (UBSan: "65536 * 32768 cannot be
    // represented in type 'int'", #1447) and wrapped negative, slipping past the
    // "nSize>ss" guard into a bad stack index.  Compute the matrix size in size_t;
    // after the guard nSize<=ss<=icMaxDataStackSize so the narrow uses below fit.
    size_t nMSize = (size_t)r*(size_t)c;
    size_t nSize = nMSize + (size_t)r;

    if (nSize>ss)
      return false;

    if (os.pScratch->size()<(size_t)c)
      os.pScratch->resize(c);

    icFloatNumber *ptrStack = &(*os.pStack)[ss-nSize];
    icFloatNumber *x = &(*os.pScratch)[0];
    icFloatNumber *mtx = ptrStack;
    icFloatNumber *y = &ptrStack[nMSize];

    bool bResult = false;

    if (g_pIccMatrixSolver) {
      bResult = g_pIccMatrixSolver->Solve(x, mtx, y, r, c);
    }
    if (bResult) {
      memcpy(ptrStack, x, c*sizeof(icFloatNumber));
      ptrStack[c] = 1.0;
    }
    else {
      memset(ptrStack, 0, c*sizeof(icFloatNumber));
      ptrStack[c] = 0.0;
    }
    os.pStack->resize(ss-nSize+c+1);
    return true;
  }
};

// ICC.2:2023 Table 102 row 1: no stack arguments, no stack results (#2086).
class CIccOpDefNoOperation : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp * /* op */, SIccOpState & /* os */)
  {
    return true;
  }
};

// ICC.2:2023 Table 102 row 2: "Stack size count". The arguments column is
// X1 ... XN and the results column X1 ... XN N, so the operand vector is left
// in place and the count is pushed on top -- it reads the stack depth rather
// than consuming it (#2086).
class CIccOpDefStackCount : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp * /* op */, SIccOpState &os)
  {
    OsPushArg(os,(icFloatNumber)os.pStack->size());
    return true;
  }
};

class CIccOpDefPi : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp * /* op */, SIccOpState &os)
  {
    OsPushArg(os,(icFloatNumber)icPiNum);
    return true;
  }
};

class CIccOpDefPosInfinity : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp * /* op */, SIccOpState &os)
  {
    OsPushArg(os,(icFloatNumber)icPosInfinity);
    return true;
  }
};

class CIccOpDefNegInfinity : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp * /* op */, SIccOpState &os)
  {
    OsPushArg(os,(icFloatNumber)icNegInfinity);
    return true;
  }
};

class CIccOpDefNotANumber : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp * /* op */, SIccOpState &os)
  {
    OsPushArg(os,(icFloatNumber)icNotANumber);
    return true;
  }
};

class CIccOpDefSum : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    int j, n = op->data.select.v1+2;
    size_t ss = os.pStack->size();
    if (n>(int)ss)
      return false;
    icFloatNumber *s = &(*os.pStack)[ss-n];
    if (n==2) {
      s[0] += s[1];
      if (!OsShrinkArgs(os,1))
        return false;
    }
    else {
      for (j=1; j<n; j++) {
        s[0] += s[j];
      }
      if (!OsShrinkArgs(os,n-1))
        return false;
    }
    return true;
  }
};

class CIccOpDefProduct : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    int j, n = op->data.select.v1+2;
    size_t ss = os.pStack->size();
    if (n>(int)ss)
      return false;
    icFloatNumber *s = &(*os.pStack)[ss-n];
    if (n==2) {
      s[0] *= s[1];
      if (!OsShrinkArgs(os,1))
        return false;
    }
    else {
      for (j=1; j<n; j++) {
        s[0] *= s[j];
      }
      if (!OsShrinkArgs(os,n-1))
        return false;
    }
    return true;
  }
};

class CIccOpDefMinimum : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    int j, n = op->data.select.v1+2;
    size_t ss = os.pStack->size();
    if (n>(int)ss)
      return false;
    icFloatNumber *s = &(*os.pStack)[ss-n];
    if (n==2) {
      s[0] = icMin(s[0], s[1]);
      if (!OsShrinkArgs(os,1))
        return false;
    }
    else {
      icFloatNumber mv = s[0];
      for (j=1; j<n; j++) {
        if (s[j]<mv)
          mv = s[j];
      }
      s[0] = mv;
      if (!OsShrinkArgs(os,n-1))
        return false;
    }
    return true;
  }
};

class CIccOpDefMaximum : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    int j, n = op->data.select.v1+2;
    size_t ss = os.pStack->size();
    if (n>(int)ss)
      return false;
    icFloatNumber *s = &(*os.pStack)[ss-n];
    if (n==2) {
      s[0] = icMax(s[0], s[1]);
      if (!OsShrinkArgs(os,1))
        return false;
    }
    else {
      icFloatNumber mv = s[0];
      for (j=1; j<n; j++) {
        if (s[j]>mv)
          mv = s[j];
      }
      s[0] = mv;
      if (!OsShrinkArgs(os,n-1))
        return false;
    }
    return true;
  }
};

class CIccOpDefAnd : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    int j, n = op->data.select.v1+2;
    size_t ss = os.pStack->size();
    if (n>(int)ss)
      return false;
    icFloatNumber *s = &(*os.pStack)[ss-n];

    for (j=0; j<n; j++) {
      if (s[j]<0.5f)
        break;
    }
    s[0] = j<n ? 0.0f : 1.0f;

    return OsShrinkArgs(os,n-1);
  }
};

class CIccOpDefOr : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    int j,n = op->data.select.v1+2;
    size_t ss = os.pStack->size();
    if (n>(int)ss)
      return false;
    icFloatNumber *s = &(*os.pStack)[ss-n];

    for (j=0; j<n; j++) {
      if (s[j]>=0.5f)
        break;
    }
    s[0] = j<n ? 1.0f : 0.0f;

    return OsShrinkArgs(os,n-1);
  }
};

class CIccOpDefVectorMinimum : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    int j, n = op->data.select.v1+1;
    int tn = n*2;
    size_t ss = os.pStack->size();
    if (tn>(int)ss)
      return false;
    icFloatNumber *s = &(*os.pStack)[ss-tn];
    for (j=0; j<n; j++) {
      s[j] = icMin(s[j], s[j+n]);
    }
    return OsShrinkArgs(os,n);
  }
};

class CIccOpDefVectorMaximum : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    int j, n = op->data.select.v1+1;
    int tn = n*2;
    size_t ss = os.pStack->size();
    if (tn>(int)ss)
      return false;
    icFloatNumber *s = &(*os.pStack)[ss-tn];
    for (j=0; j<n; j++) {
      s[j] = icMax(s[j], s[j+n]);
    }
    return OsShrinkArgs(os,n);
  }
};

class CIccOpDefVectorAnd : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    int j, n = op->data.select.v1+1;
    int tn = n*2;
    size_t ss = os.pStack->size();
    if (tn>(int)ss)
      return false;
    icFloatNumber *s = &(*os.pStack)[ss-tn];
    for (j=0; j<n; j++) {
      s[j] = (s[j]>=0.5f && s[j+n]>=0.5) ? 1.0f : 0.0f;
    }
    return OsShrinkArgs(os,n);
  }
};

// ICC.2:2023 Table 102 prints 'vxor' between 'vand' and 'vor ', and gives it the
// same two-vector shape: Zi = 1,0 when exactly one of Xi, Yi is >= 0,5 (#2086).
class CIccOpDefVectorXor : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    int j, n = op->data.select.v1+1;
    int tn = n*2;
    size_t ss = os.pStack->size();
    if (tn>(int)ss)
      return false;
    icFloatNumber *s = &(*os.pStack)[ss-tn];
    for (j=0; j<n; j++) {
      s[j] = ((s[j]>=0.5f) != (s[j+n]>=0.5f)) ? 1.0f : 0.0f;
    }
    return OsShrinkArgs(os,n);
  }
};

class CIccOpDefVectorOr : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    int j, n = op->data.select.v1+1;
    int tn = n*2;
    size_t ss = os.pStack->size();
    if (tn>(int)ss)
      return false;
    icFloatNumber *s = &(*os.pStack)[ss-tn];
    for (j=0; j<n; j++) {
      s[j] = (s[j]>=0.5f || s[j+n]>=0.5) ? 1.0f : 0.0f;
    }
    return OsShrinkArgs(os,n);
  }
};

class CIccOpDefAdd : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    int j, n = op->data.select.v1+1;
    int tn = n*2;
    size_t ss = os.pStack->size();
    if (tn>(int)ss)
      return false;
    icFloatNumber *s = &(*os.pStack)[ss-tn];
    for (j=0; j<n; j++) {
      s[j] += s[j+n];
    }
    return OsShrinkArgs(os,n);
  }
};

class CIccOpDefSubtract : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    int j, n = op->data.select.v1+1;
    int tn = n*2;
    size_t ss = os.pStack->size();
    if (tn>(int)ss)
      return false;
    icFloatNumber *s = &(*os.pStack)[ss-tn];
    for (j=0; j<n; j++) {
      s[j] -= s[j+n];
    }
    return OsShrinkArgs(os,n);
  }
};

class CIccOpDefMultiply : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    int j, n = op->data.select.v1+1;
    int tn = n*2;
    size_t ss = os.pStack->size();
    if (tn>(int)ss)
      return false;
    icFloatNumber *s = &(*os.pStack)[ss-tn];
    for (j=0; j<n; j++) {
      s[j] *= s[j+n];
    }
    return OsShrinkArgs(os,n);
  }
};

class CIccOpDefDivide : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    int j, n = op->data.select.v1+1;
    int tn = n*2;
    size_t ss = os.pStack->size();
    if (tn>(int)ss)
      return false;
    icFloatNumber *s = &(*os.pStack)[ss-tn];
    for (j=0; j<n; j++) {
      if (s[j+n] != 0.0f)
        s[j] /= s[j+n];
      else
        s[j] = 0.0f;
    }
    return OsShrinkArgs(os,n);
  }
};

class CIccOpDefModulus : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    const icFloatNumber epsilon = 1e-12f;       // value chosen somewhat arbitrarily to allow division to work and not overflow
    int j, n = op->data.select.v1+1;
    int tn = n*2;
    size_t ss = os.pStack->size();
    if (tn>(int)ss)
      return false;
    icFloatNumber *s = &(*os.pStack)[ss-tn];
    for (j=0; j<n; j++) {
      icFloatNumber temp = s[j];
      icFloatNumber tempN = s[j+n];
      if (std::isnan(temp) || std::isinf(temp)
        || std::isnan(tempN) || std::isinf(tempN) || fabs(tempN) < epsilon)
        s[j] = 0.0;
      else
        s[j] = (icFloatNumber)fmod(temp, tempN);
    }
    return OsShrinkArgs(os,n);
  }
};

class CIccOpDefGamma : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    int j, n = op->data.select.v1+1;
    int tn = n+1;
    size_t ss = os.pStack->size();
    if (tn>(int)ss)
      return false;
    icFloatNumber *s = &(*os.pStack)[ss-tn];
    icFloatNumber p = s[n];
    for (j=0; j<n; j++) {
      s[j] = (icFloatNumber)pow(s[j], p);
    }
    return OsShrinkArgs(os,1);
  }
};

class CIccOpDefScalarAdd : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    int j, n = op->data.select.v1+1;
    int tn = n+1;
    size_t ss = os.pStack->size();
    if (tn>(int)ss)
      return false;
    icFloatNumber *s = &(*os.pStack)[ss-tn];
    icFloatNumber p = s[n];
    for (j=0; j<n; j++) {
      s[j] = s[j] + p;
    }
    return OsShrinkArgs(os,1);
  }
};

class CIccOpDefScalarSubtract : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    int j, n = op->data.select.v1+1;
    int tn = n+1;
    size_t ss = os.pStack->size();
    if (tn>(int)ss)
      return false;
    icFloatNumber *s = &(*os.pStack)[ss-tn];
    icFloatNumber p = s[n];
    for (j=0; j<n; j++) {
      s[j] = s[j] - p;
    }
    return OsShrinkArgs(os,1);
  }
};

class CIccOpDefScalarMultiply : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    int j, n = op->data.select.v1+1;
    int tn = n+1;
    size_t ss = os.pStack->size();
    if (tn>(int)ss)
      return false;
    icFloatNumber *s = &(*os.pStack)[ss-tn];
    icFloatNumber p = s[n];
    for (j=0; j<n; j++) {
      s[j] = s[j] * p;
    }
    return OsShrinkArgs(os,1);
  }
};

class CIccOpDefScalarDivide : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    int j, n = op->data.select.v1+1;
    int tn = n+1;
    size_t ss = os.pStack->size();
    if (tn>(int)ss)
      return false;
    icFloatNumber *s = &(*os.pStack)[ss-tn];
    icFloatNumber p = s[n];
    if (p != 0.0f) {
      for (j=0; j<n; j++) {
        s[j] = s[j] / p;
      }
    }
    else {
      for (j=0; j<n; j++) {
        s[j] = 0.0f;
      }
    }
    return OsShrinkArgs(os,1);
  }
};

class CIccOpDefPow : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    int j, n = op->data.select.v1+1;
    int tn = n*2;
    size_t ss = os.pStack->size();
    if (tn>(int)ss)
      return false;
    icFloatNumber *s = &(*os.pStack)[ss-tn];
    for (j=0; j<n; j++) {
      s[j] = (icFloatNumber)pow(s[j], s[j+n]);
    }
    return OsShrinkArgs(os,n);
  }
};

class CIccOpDefSquare : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    int j, n = op->data.select.v1+1;
    icFloatNumber a1;
    size_t ss = os.pStack->size();
    if (n>(int)ss)
      return false;
    icFloatNumber *s = &(*os.pStack)[ss-n];
    for (j=0; j<n; j++) {
      a1 = s[j];
      s[j] = a1*a1;
    }
    return true;
  }
};

class CIccOpDefSquareRoot : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    int j, n = op->data.select.v1+1;
    icFloatNumber a1;
    size_t ss = os.pStack->size();
    if (n>(int)ss)
      return false;
    icFloatNumber *s = &(*os.pStack)[ss-n];
    for (j=0; j<n; j++) {
      a1 = s[j];
      s[j] = (icFloatNumber)sqrt(a1);
    }
    return true;
  }
};

class CIccOpDefCube : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    int j, n = op->data.select.v1+1;
    icFloatNumber a1;
    size_t ss = os.pStack->size();
    if (n>(int)ss)
      return false;
    icFloatNumber *s = &(*os.pStack)[ss-n];
    for (j=0; j<n; j++) {
      a1 = s[j];
      s[j] = a1*a1*a1;
    }
    return true;
  }
};

class CIccOpDefCubeRoot : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    int j, n = op->data.select.v1+1;
    icFloatNumber a1;
    size_t ss = os.pStack->size();
    if (n>(int)ss)
      return false;
    icFloatNumber *s = &(*os.pStack)[ss-n];
    for (j=0; j<n; j++) {
      a1 = s[j];
      s[j] = (icFloatNumber)ICC_CBRTF(a1);
    }
    return true;
  }
};

class CIccOpDefSign : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    int j, n = op->data.select.v1 + 1;
    icFloatNumber a1;
    size_t ss = os.pStack->size();
    if (n > (int)ss)
      return false;
    icFloatNumber *s = &(*os.pStack)[ss - n];
    for (j = 0; j < n; j++) {
      a1 = s[j];
      s[j] = (icFloatNumber)(a1 < 0 ? -1 : (a1 > 0 ? 1 : 0));
    }
    return true;
  }
};

class CIccOpDefAbsoluteVal : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    int j, n = op->data.select.v1+1;
    icFloatNumber a1;
    size_t ss = os.pStack->size();
    if (n>(int)ss)
      return false;
    icFloatNumber *s = &(*os.pStack)[ss-n];
    for (j=0; j<n; j++) {
      a1 = s[j];
      s[j] = (a1 < 0 ? -a1 : a1);
    }
    return true;
  }
};

class CIccOpDefTruncate : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    int j, n = op->data.select.v1+1;
    size_t ss = os.pStack->size();
    if (n>(int)ss)
      return false;
    icFloatNumber *s = &(*os.pStack)[ss-n];
    for (j=0; j<n; j++) {
      //Casting to an int results in truncation
      icFloatNumber temp = s[j];
      if (std::isnan(temp))
        s[j] = 0.0;
      else if (std::isinf(temp)) {
        if (temp > 0.0)
            s[j] = (icFloatNumber)std::numeric_limits<int>::max();
        else
            s[j] = (icFloatNumber)std::numeric_limits<int>::lowest();
      }
      else
        s[j] = (icFloatNumber)icCalcSaturatingIntCast(temp);
    }
    return true;
  }
};

class CIccOpDefFloor : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    int j, n = op->data.select.v1+1;
    size_t ss = os.pStack->size();
    if (n>(int)ss)
      return false;
    icFloatNumber *s = &(*os.pStack)[ss-n];
    for (j=0; j<n; j++) {
      s[j] = (icFloatNumber)floor(s[j]);
    }
    return true;
  }
};

class CIccOpDefCeiling : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    int j, n = op->data.select.v1+1;
    size_t ss = os.pStack->size();
    if (n>(int)ss)
      return false;
    icFloatNumber *s = &(*os.pStack)[ss-n];
    for (j=0; j<n; j++) {
      s[j] = (icFloatNumber)ceil(s[j]);
    }
    return true;
  }
};

class CIccOpDefRound : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    int j, n = op->data.select.v1+1;
    size_t ss = os.pStack->size();
    if (n>(int)ss)
      return false;
    icFloatNumber *s = &(*os.pStack)[ss-n];
    for (j=0; j<n; j++) {
      icFloatNumber temp = s[j];
      if (std::isnan(temp))
        temp = 0.0;
      else if (std::isinf(temp))
        temp = 10000.0;          // value chosen arbitrarily to not overflow int
      s[j] = (icFloatNumber)icCalcSaturatingRound(temp);
    }
    return true;
  }
};

class CIccOpDefExp : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    int j, n = op->data.select.v1+1;
    icFloatNumber a1;
    size_t ss = os.pStack->size();
    if (n>(int)ss)
      return false;
    icFloatNumber *s = &(*os.pStack)[ss-n];
    for (j=0; j<n; j++) {
      a1 = s[j];
      s[j] = (icFloatNumber)exp(a1);
    }
    return true;
  }
};

class CIccOpDefLogrithm : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    int j, n = op->data.select.v1+1;
    icFloatNumber a1;
    size_t ss = os.pStack->size();
    if (n>(int)ss)
      return false;
    icFloatNumber *s = &(*os.pStack)[ss-n];
    for (j=0; j<n; j++) {
      a1 = s[j];
      s[j] = (icFloatNumber)log10(a1);
    }
    return true;
  }
};

class CIccOpDefNaturalLog : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    int j, n = op->data.select.v1+1;
    icFloatNumber a1;
    size_t ss = os.pStack->size();
    if (n>(int)ss)
      return false;
    icFloatNumber *s = &(*os.pStack)[ss-n];
    for (j=0; j<n; j++) {
      a1 = s[j];
      s[j] = (icFloatNumber)log(a1);
    }
    return true;
  }
};

class CIccOpDefSine : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    int j, n = op->data.select.v1+1;
    icFloatNumber a1;
    size_t ss = os.pStack->size();
    if (n>(int)ss)
      return false;
    icFloatNumber *s = &(*os.pStack)[ss-n];
    for (j=0; j<n; j++) {
      a1 = s[j];
      s[j] = (icFloatNumber)sin(a1);
    }
    return true;
  }
};

class CIccOpDefCosine : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    int j, n = op->data.select.v1+1;
    icFloatNumber a1;
    size_t ss = os.pStack->size();
    if (n>(int)ss)
      return false;
    icFloatNumber *s = &(*os.pStack)[ss-n];
    for (j=0; j<n; j++) {
      a1 = s[j];
      s[j] = (icFloatNumber)cos(a1);
    }
    return true;
  }
};

class CIccOpDefTangent : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    int j, n = op->data.select.v1+1;
    icFloatNumber a1;
    size_t ss = os.pStack->size();
    if (n>(int)ss)
      return false;
    icFloatNumber *s = &(*os.pStack)[ss-n];
    for (j=0; j<n; j++) {
      a1 = s[j];
      s[j] = (icFloatNumber)tan(a1);
    }
    return true;
  }
};

class CIccOpDefArcSine : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    int j, n = op->data.select.v1+1;
    icFloatNumber a1;
    size_t ss = os.pStack->size();
    if (n>(int)ss)
      return false;
    icFloatNumber *s = &(*os.pStack)[ss-n];
    for (j=0; j<n; j++) {
      a1 = s[j];
      s[j] = (icFloatNumber)asin(a1);
    }
    return true;
  }
};

class CIccOpDefArcCosine : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    int j, n = op->data.select.v1+1;
    icFloatNumber a1;
    size_t ss = os.pStack->size();
    if (n>(int)ss)
      return false;
    icFloatNumber *s = &(*os.pStack)[ss-n];
    for (j=0; j<n; j++) {
      a1 = s[j];
      s[j] = (icFloatNumber)acos(a1);
    }
    return true;
  }
};

class CIccOpDefArcTangent : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    int j, n = op->data.select.v1+1;
    icFloatNumber a1;
    size_t ss = os.pStack->size();
    if (n>(int)ss)
      return false;
    icFloatNumber *s = &(*os.pStack)[ss-n];
    for (j=0; j<n; j++) {
      a1 = s[j];
      s[j] = (icFloatNumber)atan(a1);
    }
    return true;
  }
};

class CIccOpDefArcTan2 : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    int j, n = op->data.select.v1+1;
    icFloatNumber a1, a2;
    int tn = n*2;
    size_t ss = os.pStack->size();
    if (tn>(int)ss)
      return false;
    icFloatNumber *s = &(*os.pStack)[ss-tn];
    for (j=0; j<n; j++) {
      a1 = s[j];
      a2 = s[j+n];
      s[j] = (icFloatNumber)atan2(a2, a1);
    }
    return OsShrinkArgs(os,n);
  }
};

class CIccOpDefCartesianToPolar : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
        int j, n = op->data.select.v1+1;
        icFloatNumber a1, a2;
        int tn = n*2;
        size_t ss = os.pStack->size();
        if (tn>(int)ss)
          return false;
        icFloatNumber *s = &(*os.pStack)[ss-tn];
        for (j=0; j<n; j++) {
          a1 = s[j];
          a2 = s[j+n];
          s[j] = (icFloatNumber)sqrt(a2*a2 + a1*a1);
          icFloatNumber h = (icFloatNumber)atan2(a2, a1) * 180.0f / (icFloatNumber)icPiNum;
          if (h<0.0f)
            h += 360.0f;
          s[j+n] = h;
        }
        return true;
  }
};

class CIccOpDefPolarToCartesian : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    int j, n = op->data.select.v1+1;
    icFloatNumber a1, a2;
    int tn = n*2;
    size_t ss = os.pStack->size();
    if (tn>(int)ss)
      return false;
    icFloatNumber *s = &(*os.pStack)[ss-tn];
    for (j=0; j<n; j++) {
      a1 = s[j];
      a2 = s[j+n] * (icFloatNumber)icPiNum / 180.0f;

      s[j] = a1 * (icFloatNumber)cos(a2);
      s[j+n] = a1 * (icFloatNumber)sin(a2);
    }
    return true;
  }
};

class CIccOpDefLessThan : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    int j, n =op->data.select.v1+1;
    icFloatNumber a1, a2;
    int tn = n*2;
    size_t ss = os.pStack->size();
    if (tn>(int)ss)
      return false;
    icFloatNumber *s = &(*os.pStack)[ss-tn];
    for (j=0; j<n; j++) {
      a1 = s[j];
      a2 = s[j+n];
      s[j] = (a1 < a2 ? (icFloatNumber)1.0 : (icFloatNumber)0.0);
    }
    return OsShrinkArgs(os,n);
  }
};

class CIccOpDefRealNumber : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    int j, n = op->data.select.v1+1;
    icFloatNumber a1;
    size_t ss = os.pStack->size();
    if (n>(int)ss)
      return false;
    icFloatNumber *s = &(*os.pStack)[ss-n];
    icFloatNumber nan = icNotANumber;
    for (j=0; j<n; j++) {
      a1 = s[j];
      if (a1==icPosInfinity || a1==icNegInfinity || !memcmp(&a1,&nan, sizeof(nan)))
        s[j] = 0.0;
      else
        s[j] = 1.0;
    }
    return true;
  }
};

class CIccOpDefLessThanEqual : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    int j, n = op->data.select.v1+1;
    icFloatNumber a1, a2;
    int tn = n*2;
    size_t ss = os.pStack->size();
    if (tn>(int)ss)
      return false;
    icFloatNumber *s = &(*os.pStack)[ss-tn];
    for (j=0; j<n; j++) {
      a1 = s[j];
      a2 = s[j+n];
      s[j] = (a1 <= a2 ? (icFloatNumber)1.0 : (icFloatNumber)0.0);
    }
    return OsShrinkArgs(os,n);
  }
};

class CIccOpDefEqual : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    int j, n = op->data.select.v1+1;
    icFloatNumber a1, a2;
    int tn = n*2;
    size_t ss = os.pStack->size();
    if (tn>(int)ss)
      return false;
    icFloatNumber nan = icNotANumber;
    icFloatNumber *s = &(*os.pStack)[ss-tn];
    for (j=0; j<n; j++) {
      a1 = s[j];
      a2 = s[j+n];
      s[j] = (a1 == a2 ? 
               (icFloatNumber)1.0 : 
               ((!memcmp(&a1, &nan, sizeof(icFloatNumber)) && !memcmp(&a1, &a2, sizeof(a1))) ? 
                 (icFloatNumber)1.0 : 
                 (icFloatNumber)0.0));
    }
    return OsShrinkArgs(os,n);
  }
};

class CIccOpDefNotEqual : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    int j, n = op->data.select.v1 + 1;
    icFloatNumber a1, a2;
    int tn = n * 2;
    size_t ss = os.pStack->size();
    if (tn > (int)ss)
      return false;
    icFloatNumber nan = icNotANumber;
    icFloatNumber *s = &(*os.pStack)[ss - tn];
    for (j = 0; j < n; j++) {
      a1 = s[j];
      a2 = s[j + n];
      s[j] = (a1 == a2 ?
        (icFloatNumber)0.0 :
        ((!memcmp(&a1, &nan, sizeof(icFloatNumber)) && !memcmp(&a1, &a2, sizeof(a1))) ?
        (icFloatNumber)0.0 :
          (icFloatNumber)1.0));
    }
    return OsShrinkArgs(os,n);
  }
};

class CIccOpDefNear : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    int j, n = op->data.select.v1+1;
    icFloatNumber a1, a2;
    int tn = n*2;
    size_t ss = os.pStack->size();
    if (tn>(int)ss)
      return false;
    icFloatNumber *s = &(*os.pStack)[ss-tn];
    for (j=0; j<n; j++) {
      a1 = s[j];
      a2 = s[j+n];
      s[j] = (fabs(a1-a2)<1.0e-5 ? (icFloatNumber)1.0 : (icFloatNumber)0.0);
    }
    return OsShrinkArgs(os,n);
  }
};

class CIccOpDefGreaterThanEqual : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    int j, n = op->data.select.v1+1;
    icFloatNumber a1, a2;
    int tn = n*2;
    size_t ss = os.pStack->size();
    if (tn>(int)ss)
      return false;
    icFloatNumber *s = &(*os.pStack)[ss-tn];
    for (j=0; j<n; j++) {
      a1 = s[j];
      a2 = s[j+n];
      s[j] = (a1 >= a2 ? (icFloatNumber)1.0 : (icFloatNumber)0.0);
    }
    return OsShrinkArgs(os,n);
  }
};

class CIccOpDefGreaterThan : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    int j, n = op->data.select.v1+1;
    icFloatNumber a1, a2;
    int tn = n*2;
    size_t ss = os.pStack->size();
    if (tn>(int)ss)
      return false;
    icFloatNumber *s = &(*os.pStack)[ss-tn];
    for (j=0; j<n; j++) {
      a1 = s[j];
      a2 = s[j+n];
      s[j] = (a1 > a2 ? (icFloatNumber)1.0 : (icFloatNumber)0.0);
    }
    return OsShrinkArgs(os,n);
  }
};

class CIccOpDefNot : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    int j, n = op->data.select.v1+1;
    icFloatNumber a1;
    size_t ss = os.pStack->size();
    if (n>(int)ss)
      return false;
    icFloatNumber *s = &(*os.pStack)[ss-n];
    for (j=0; j<n; j++) {
      a1 = s[j];
      s[j] = (a1 >= (icFloatNumber)0.5 ? (icFloatNumber)0.0 : (icFloatNumber)1.0);
    }
    return true;
  }
};

class CIccOpDefNeg : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    int j, n = op->data.select.v1+1;
    icFloatNumber a1;
    size_t ss = os.pStack->size();
    if (n>(int)ss)
      return false;
    icFloatNumber *s = &(*os.pStack)[ss-n];
    for (j=0; j<n; j++) {
      a1 = s[j];
      s[j] = -a1;
    }
    return true;
  }
};

class CIccOpDefToLab : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    int j, n = op->data.select.v1+1;
    int n2 = n+n;
    int tn = n*3;
    icFloatNumber a1, a2, a3;
    size_t ss = os.pStack->size();
    if (tn>(int)ss)
      return false;
    icFloatNumber *s = &(*os.pStack)[ss-tn];
    for (j=0; j<n; j++) {
      a1 = icCubeth(s[j]);
      a2 = icCubeth(s[j+n]);
      a3 = icCubeth(s[j+n2]);

      s[j] = (icFloatNumber)(116.0 * a2 - 16.0);
      s[j+n] = (icFloatNumber)(500.0 * (a1 - a2));
      s[j+n2] = (icFloatNumber)(200.0 * (a2 - a3));
    }
    return true;
  }
};

class CIccOpDefFromLab : public IIccOpDef
{
public:
  virtual bool Exec(SIccCalcOp *op, SIccOpState &os)
  {
    int j, n = op->data.select.v1+1;
    int n2 = n+n;
    int tn = n*3;
    icFloatNumber a1, a2, a3;
    size_t ss = os.pStack->size();
    if (tn>(int)ss)
      return false;
    icFloatNumber fy, *s = &(*os.pStack)[ss-tn];
    for (j=0; j<n; j++) {
      a1 = s[j];
      a2 = s[j+n];
      a3 = s[j+n2];

      fy = (icFloatNumber)((a1 + 16.0f) / 116.0f);

      s[j] = icICubeth((icFloatNumber)(a2/500.0 + fy));
      s[j+n] = icICubeth(fy);
      s[j+n2] = icICubeth((icFloatNumber)(fy - a3/200.0));
    }
    return true;
  }
};



// When a function is read from text, a comment character ends a name, and
// spaces and brackets can split it.
static bool NeedsHexEnvName(const std::string &name)
{
  const size_t nLast = name.find_last_not_of(' ');
  return nLast != std::string::npos && name.find_first_of("%;/(){}[] ") <= nLast;
}

/**
******************************************************************************
* Name: SIccCalcOp::Describe
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
void SIccCalcOp::Describe(std::string &desc, int /* nVerboseness */)
{
  const size_t bufSize = 300;
  char buf[bufSize];
  if (sig==icSigDataOp) {
    snprintf(buf, bufSize, "%.8g", data.num);
    desc = buf;
    return;
  }

  char name[10];
  int i;

  icGetSig(name, 10, sig, false);
  name[5]=0;
  for (i=4; i>0; i--)
    if (name[i]==' ')
      name[i] = 0;
  if (!name[1])
    name[1] = '?';
  desc = &name[1];

  switch (sig) {
    case icSigInputChanOp:        
    case icSigOutputChanOp:        
    case icSigTempGetChanOp:  
    case icSigTempPutChanOp:
    case icSigTempSaveChanOp:
      if (!data.select.v2)
        snprintf(buf, bufSize, "[%d]", data.select.v1);
      else
        snprintf(buf, bufSize, "[%d,%d]", data.select.v1, data.select.v2+1);
      desc += buf;
      break;

    case icSigEnvVarOp:
      {
        char varName[10];
        icGetSigStr(varName, 10, (icSignature)data.size);
        int l=(int)strlen(varName);
        if (!data.size || NeedsHexEnvName(varName)) {
          // 'NULL', and a name the parser cannot read back from its text
          snprintf(varName, 10, "%08X", (unsigned int)data.size);
        }
        else if (l==9) { //Remove h at end
          varName[8]=0;
        }
        else {
          for (l--; l>0; l--) {
            if (varName[l]!=' ')
              break;
            varName[l]=0;
          }
        }
        snprintf(buf, bufSize, "(%s)", varName);
        desc += buf;
      }
      break;
    
    case icSigApplyCurvesOp:
    case icSigApplyMatrixOp:
    case icSigApplyCLutOp:
    case icSigApplyTintOp:
    case icSigApplyToJabOp:
    case icSigApplyFromJabOp:
    case icSigApplyCalcOp:
    case icSigApplyElemOp:
      snprintf(buf, bufSize, "(%d)", data.select.v1);
      desc += buf;
      break;

    case icSigPopOp:
      snprintf(buf, bufSize, "(%d)", data.select.v1+1);
      desc += buf;
      break;

    case icSigSolveOp:
    case icSigTransposeOp:
      snprintf(buf, bufSize, "(%d,%d)", data.select.v1+1, data.select.v2+1);
      desc += buf;
      break;

    case icSigRotateLeftOp:       
    case icSigRotateRightOp:
      // The formatted operand was never appended, so rotl/rotr described
      // themselves bare no matter what they held.  Re-reading that text gives
      // GetIndex() nothing to parse, so it applies the (1,1) defaults it then
      // subtracts back off and both selectors land on 0 -- silently rewriting
      // rotl(3,2) as rotl(1,1).  Exec() uses v1 as the rotate count and v2 as
      // the offset, so that changes the transform; where the original count
      // exceeded the stack it also erased the underflow that made the profile
      // invalid.  Emit both selectors biased by the same one GetIndex() removes,
      // and omit what the defaults already supply so unindexed ops are unchanged.
      if (!data.select.v2) {
        if (data.select.v1) {
          snprintf(buf, bufSize, "(%d)", data.select.v1+1);
          desc += buf;
        }
      }
      else {
        snprintf(buf, bufSize, "(%d,%d)", data.select.v1+1, data.select.v2+1);
        desc += buf;
      }
      break;

    case icSigCopyOp:             
    case icSigPositionDupOp:
      if (!data.select.v2) {
        if (data.select.v1) {
          snprintf(buf, bufSize, "(%d)", data.select.v1+1);
          desc += buf;
        }
      }
      else {
        snprintf(buf, bufSize, "(%d,%d)", data.select.v1+1, data.select.v2+1);
        desc += buf;
      }
      break;

    case icSigFlipOp:
    case icSigSumOp:
    case icSigProductOp:
    case icSigMinimumOp:
    case icSigMaximumOp:
    case icSigAndOp:
    case icSigOrOp:
      if (data.select.v1) {
        snprintf(buf, bufSize, "(%d)", data.select.v1+2);
        desc += buf;
      }
      break;

    case icSigGammaOp:
    case icSigScalarAddOp:
    case icSigScalarSubtractOp:
    case icSigScalarMultiplyOp:
    case icSigScalarDivideOp:
    case icSigAddOp:
    case icSigSubtractOp:
    case icSigMultiplyOp:
    case icSigDivideOp:
    case icSigModulusOp:
    case icSigPowOp:
    case icSigArcTan2Op:          
    case icSigLessThanOp:         
    case icSigLessThanEqualOp:    
    case icSigEqualOp:
    case icSigNotEqualOp:
    case icSigNearOp:
    case icSigGreaterThanEqualOp: 
    case icSigGreaterThanOp:
    case icSigSquareOp:       
    case icSigSquareRootOp:       
    case icSigCubeOp:       
    case icSigCubeRootOp:
    case icSigSignOp:
    case icSigAbsoluteValOp:
    case icSigTruncateOp:
    case icSigFloorOp:
    case icSigCeilingOp:
    case icSigRoundOp:
    case icSigRealNumberOp:
    case icSigNegOp:      
    case icSigExpOp:              
    case icSigLogrithmOp:         
    case icSigNaturalLogOp:       
    case icSigSineOp:             
    case icSigCosineOp:             
    case icSigTangentOp:
    case icSigArcSineOp:          
    case icSigArcCosineOp:        
    case icSigArcTangentOp:      
    case icSigCartesianToPolarOp:
    case icSigPolarToCartesianOp:
    case icSigNotOp:
    case icSigToLabOp:
    case icSigToXYZOp:
    case icSigVectorMinimumOp:
    case icSigVectorMaximumOp:
    case icSigVectorAndOp:
    case icSigVectorXorOp:
    case icSigVectorOrOp:
      if (data.select.v1) {
        snprintf(buf, bufSize, "[%d]", data.select.v1+1);
        desc += buf;
      }
      break;
    
    default:
      break;
  }
}

typedef std::map<icSigCalcOp, IIccOpDef*> icCalcOpMap;

class CIccCalcOpMgr
{
  CIccCalcOpMgr();
  static CIccCalcOpMgr* m_inst;
public:
  static CIccCalcOpMgr* GetInstance();
  static IIccOpDef *getOpDef(icSigCalcOp opSig);

protected:
  icCalcOpMap m_map;
  CIccOpDefInvalid m_invalid;
};
CIccCalcOpMgr *CIccCalcOpMgr::m_inst = NULL;

CIccCalcOpMgr::CIccCalcOpMgr()
{
  m_map[icSigDataOp] = new CIccOpDefData();            
  m_map[icSigInputChanOp] = new CIccOpDefInputChan();        
  m_map[icSigOutputChanOp] = new CIccOpDefOutputChan(); 
  m_map[icSigTempGetChanOp] = new CIccOpDefTempGetChan();
  m_map[icSigTempPutChanOp] = new CIccOpDefTempPutChan();
  m_map[icSigTempSaveChanOp] = new CIccOpDefTempSaveChan();
  m_map[icSigEnvVarOp] = new CIccOpDefEnvVar();
  m_map[icSigApplyCurvesOp] = new CIccOpDefSubElement();
  m_map[icSigApplyMatrixOp] = new CIccOpDefSubElement();
  m_map[icSigApplyCLutOp] = new CIccOpDefSubElement();
  m_map[icSigApplyTintOp] = new CIccOpDefSubElement();
  m_map[icSigApplyToJabOp] = new CIccOpDefSubElement();
  m_map[icSigApplyFromJabOp] = new CIccOpDefSubElement();
  m_map[icSigApplyCalcOp] = new CIccOpDefSubElement();
  m_map[icSigApplyElemOp] = new CIccOpDefSubElement();
  m_map[icSigCopyOp] = new CIccOpDefCopy();             
  m_map[icSigRotateLeftOp] = new CIccOpDefRotateLeft();       
  m_map[icSigRotateRightOp] = new CIccOpDefRotateRight();
  m_map[icSigPositionDupOp] = new CIccOpDefPositionDup();
  m_map[icSigFlipOp] = new CIccOpDefFlip();
  m_map[icSigPopOp] = new CIccOpDefPop();
  m_map[icSigSolveOp] = new CIccOpDefSolve();
  m_map[icSigTransposeOp] = new CIccOpDefTranspose();
  m_map[icSigNoOperationOp] = new CIccOpDefNoOperation();
  m_map[icSigStackCountOp] = new CIccOpDefStackCount();
  m_map[icSigPiOp] = new CIccOpDefPi();
  m_map[icSigPosInfinityOp] = new CIccOpDefPosInfinity();
  m_map[icSigNegInfinityOp] = new CIccOpDefNegInfinity();
  m_map[icSigNotaNumberOp] = new CIccOpDefNotANumber(); 
  m_map[icSigSumOp] = new CIccOpDefSum();
  m_map[icSigProductOp] = new CIccOpDefProduct();
  m_map[icSigAddOp] = new CIccOpDefAdd();
  m_map[icSigSubtractOp] = new CIccOpDefSubtract();         
  m_map[icSigMultiplyOp] = new CIccOpDefMultiply();         
  m_map[icSigDivideOp] = new CIccOpDefDivide();           
  m_map[icSigModulusOp] = new CIccOpDefModulus();           
  m_map[icSigPowOp] = new CIccOpDefPow();
  m_map[icSigGammaOp] = new CIccOpDefGamma();
  m_map[icSigScalarAddOp] = new CIccOpDefScalarAdd();
  m_map[icSigScalarSubtractOp] = new CIccOpDefScalarSubtract();
  m_map[icSigScalarMultiplyOp] = new CIccOpDefScalarMultiply();
  m_map[icSigScalarDivideOp] = new CIccOpDefScalarDivide();
  m_map[icSigSquareOp] = new CIccOpDefSquare();       
  m_map[icSigSquareRootOp] = new CIccOpDefSquareRoot();       
  m_map[icSigCubeOp] = new CIccOpDefCube();       
  m_map[icSigCubeRootOp] = new CIccOpDefCubeRoot();       
  m_map[icSigSignOp] = new CIccOpDefSign();
  m_map[icSigAbsoluteValOp] = new CIccOpDefAbsoluteVal();
  m_map[icSigTruncateOp] = new CIccOpDefTruncate();      
  m_map[icSigFloorOp] = new CIccOpDefFloor();      
  m_map[icSigCeilingOp] = new CIccOpDefCeiling();      
  m_map[icSigRoundOp] = new CIccOpDefRound();      
  m_map[icSigNegOp] = new CIccOpDefNeg();
  m_map[icSigExpOp] = new CIccOpDefExp();              
  m_map[icSigLogrithmOp] = new CIccOpDefLogrithm();         
  m_map[icSigNaturalLogOp] = new CIccOpDefNaturalLog();       
  m_map[icSigSineOp] = new CIccOpDefSine();             
  m_map[icSigCosineOp] = new CIccOpDefCosine();             
  m_map[icSigTangentOp] = new CIccOpDefTangent();          
  m_map[icSigArcSineOp] = new CIccOpDefArcSine();          
  m_map[icSigArcCosineOp] = new CIccOpDefArcCosine();        
  m_map[icSigArcTangentOp] = new CIccOpDefArcTangent();      
  m_map[icSigArcTan2Op] = new CIccOpDefArcTan2();
  m_map[icSigCartesianToPolarOp] = new CIccOpDefCartesianToPolar();
  m_map[icSigPolarToCartesianOp] = new CIccOpDefPolarToCartesian();
  m_map[icSigVectorMinimumOp] = new CIccOpDefVectorMinimum();
  m_map[icSigVectorMaximumOp] = new CIccOpDefVectorMaximum();
  m_map[icSigVectorAndOp] = new CIccOpDefVectorAnd();
  m_map[icSigVectorXorOp] = new CIccOpDefVectorXor();
  m_map[icSigVectorOrOp] = new CIccOpDefVectorOr();
  m_map[icSigMinimumOp] = new CIccOpDefMinimum();          
  m_map[icSigMaximumOp] = new CIccOpDefMaximum();          
  m_map[icSigRealNumberOp] = new CIccOpDefRealNumber();
  m_map[icSigLessThanOp] = new CIccOpDefLessThan();         
  m_map[icSigLessThanEqualOp] = new CIccOpDefLessThanEqual();    
  m_map[icSigEqualOp] = new CIccOpDefEqual();
  m_map[icSigNotEqualOp] = new CIccOpDefNotEqual();
  m_map[icSigNearOp] = new CIccOpDefNear();
  m_map[icSigGreaterThanEqualOp] = new CIccOpDefGreaterThanEqual(); 
  m_map[icSigGreaterThanOp] = new CIccOpDefGreaterThan();
  m_map[icSigAndOp] = new CIccOpDefAnd();
  m_map[icSigOrOp] = new CIccOpDefOr();
  m_map[icSigNotOp] = new CIccOpDefNot();
  m_map[icSigToLabOp] = new CIccOpDefToLab();
  m_map[icSigToXYZOp] = new CIccOpDefFromLab();
}

CIccCalcOpMgr *CIccCalcOpMgr::GetInstance()
{
  if (!m_inst)
    m_inst = new CIccCalcOpMgr();
  return m_inst;
}


/**
******************************************************************************
* Name: SIccCalcOp::IsValidOp
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
bool SIccCalcOp::IsValidOp(icSigCalcOp sig)
{
  switch (sig) {
    case icSigDataOp:          
    case icSigInputChanOp:        
    case icSigOutputChanOp: 
    case icSigTempGetChanOp:
    case icSigTempPutChanOp:
    case icSigTempSaveChanOp:
    case icSigEnvVarOp:
    case icSigApplyCurvesOp:
    case icSigApplyMatrixOp:
    case icSigApplyCLutOp:
    case icSigApplyTintOp:
    case icSigApplyToJabOp:
    case icSigApplyFromJabOp:
    case icSigApplyCalcOp:
    case icSigApplyElemOp:
    case icSigCopyOp:             
    case icSigRotateLeftOp:       
    case icSigRotateRightOp:
    case icSigPositionDupOp:
    case icSigFlipOp:
    case icSigPopOp:
    case icSigSolveOp:
    case icSigTransposeOp:
    case icSigNoOperationOp:
    case icSigStackCountOp:
    case icSigPiOp:
    case icSigPosInfinityOp:
    case icSigNegInfinityOp:
    case icSigNotaNumberOp:
    case icSigSumOp:
    case icSigProductOp:
    case icSigAddOp:
    case icSigSubtractOp:         
    case icSigMultiplyOp:         
    case icSigDivideOp:
    case icSigModulusOp:
    case icSigPowOp:
    case icSigGammaOp:
    case icSigScalarAddOp:
    case icSigScalarSubtractOp:
    case icSigScalarMultiplyOp:
    case icSigScalarDivideOp:
    case icSigSquareOp:       
    case icSigSquareRootOp:       
    case icSigCubeOp:       
    case icSigCubeRootOp:
    case icSigSignOp:
    case icSigAbsoluteValOp:
    case icSigTruncateOp:
    case icSigFloorOp:
    case icSigCeilingOp:
    case icSigRoundOp:
    case icSigNegOp:
    case icSigExpOp:              
    case icSigLogrithmOp:         
    case icSigNaturalLogOp:       
    case icSigSineOp:             
    case icSigCosineOp:             
    case icSigTangentOp:          
    case icSigArcSineOp:          
    case icSigArcCosineOp:        
    case icSigArcTangentOp:      
    case icSigArcTan2Op:
    case icSigCartesianToPolarOp:
    case icSigPolarToCartesianOp:
    case icSigVectorMinimumOp:
    case icSigVectorMaximumOp:
    case icSigVectorAndOp:
    case icSigVectorXorOp:
    case icSigVectorOrOp:
    case icSigMinimumOp:
    case icSigMaximumOp:          
    case icSigRealNumberOp:
    case icSigLessThanOp:         
    case icSigLessThanEqualOp:    
    case icSigEqualOp:
    case icSigNotEqualOp:
    case icSigNearOp:
    case icSigGreaterThanEqualOp: 
    case icSigGreaterThanOp:
    case icSigAndOp:
    case icSigOrOp:
    case icSigNotOp:
    case icSigToLabOp:
    case icSigToXYZOp:
    case icSigIfOp:
    case icSigElseOp:
    case icSigSelectOp:
    case icSigCaseOp:
    case icSigDefaultOp:
      return true;

    default:
      return false;
  }
}

IIccOpDef *CIccCalcOpMgr::getOpDef(icSigCalcOp opSig)
{
  icCalcOpMap::iterator pos;
  CIccCalcOpMgr *inst = GetInstance();
  pos = inst->m_map.find(opSig);
  if (pos==inst->m_map.end())
    return &inst->m_invalid;
  return pos->second;
}



/******************************************************************************
* Name: SIccCalcOp::IsValidOp
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
bool SIccCalcOp::IsValidOp(CIccMpeCalculator *pCalc)
{
  switch(sig) {
    case icSigApplyCurvesOp:
    case icSigApplyMatrixOp:
    case icSigApplyCLutOp:
    case icSigApplyTintOp:
    case icSigApplyToJabOp:
    case icSigApplyFromJabOp:
    case icSigApplyCalcOp:
    case icSigApplyElemOp:
      {
        CIccMultiProcessElement *pMpe = pCalc->GetElem(sig, data.select.v1);
        return pMpe != NULL;
      }

    default:
      return IsValidOp(sig);
  }
}

/**
******************************************************************************
* Name: SIccCalcOp::ArgsUsed
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
icUInt16Number SIccCalcOp::ArgsUsed(CIccMpeCalculator *pCalc)
{
  // make sure our max value fits in our result type
  static_assert( icMaxDataStackSize <= std::numeric_limits<icUInt16Number>::max() );
  
  switch (sig) {
    case icSigDataOp:
    // 'noop' and 'scnt' consume nothing: Table 102 gives noop no stack
    // arguments at all, and scnt's results column repeats its X1 ... XN
    // arguments unchanged before the pushed count (#2086).
    case icSigNoOperationOp:
    case icSigStackCountOp:
    case icSigPiOp:
    case icSigPosInfinityOp:
    case icSigNegInfinityOp:
    case icSigNotaNumberOp:
    case icSigInputChanOp:
    case icSigTempGetChanOp:
    case icSigEnvVarOp:
      return 0;

    case icSigApplyCurvesOp:
    case icSigApplyMatrixOp:
    case icSigApplyCLutOp:
    case icSigApplyTintOp:
    case icSigApplyToJabOp:
    case icSigApplyFromJabOp:
    case icSigApplyCalcOp:
    case icSigApplyElemOp:
      {
        CIccMultiProcessElement *pMpe = pCalc->GetElem(sig, data.select.v1);
        return (pMpe ? pMpe->NumInputChannels() : 0);
      }

    case icSigOutputChanOp:
    case icSigTempPutChanOp:
    case icSigTempSaveChanOp:
      {
      uint32_t fullSum = ((uint32_t)data.select.v2+1);
      if (fullSum > icMaxDataStackSize)
        fullSum = icMaxDataStackSize;
      return (icUInt16Number)fullSum;
      }

    case icSigCopyOp:
    case icSigRotateLeftOp:       
    case icSigRotateRightOp:
    case icSigPositionDupOp:
    case icSigPopOp:
      {
      uint32_t fullSum = ((uint32_t)data.select.v1+1);
      if (fullSum > icMaxDataStackSize)
        fullSum = icMaxDataStackSize;
      return (icUInt16Number)fullSum;
      }

    case icSigSolveOp:
      {
      uint64_t fullResult = ((uint64_t)data.select.v1+1)
                            *((uint64_t)data.select.v2+1)
                            + ((uint64_t)data.select.v1+1);
      if (fullResult > icMaxDataStackSize)
        fullResult = icMaxDataStackSize;
      return (icUInt16Number)fullResult;
      }

    case icSigTransposeOp:
      {
      uint64_t fullResult = ((uint64_t)data.select.v1+1)
                            *((uint64_t)data.select.v2+1);
      if (fullResult > icMaxDataStackSize)
        fullResult = icMaxDataStackSize;
      return (icUInt16Number)fullResult;
      }

    case icSigFlipOp:
    case icSigSumOp:              
    case icSigProductOp:         
    case icSigMinimumOp:          
    case icSigMaximumOp:          
    case icSigAndOp:
    case icSigOrOp:
    case icSigGammaOp:
    case icSigScalarAddOp:
    case icSigScalarSubtractOp:
    case icSigScalarMultiplyOp:
    case icSigScalarDivideOp:
      {
      uint32_t fullSum = ((uint32_t)data.select.v1+2);
      if (fullSum > icMaxDataStackSize)
        fullSum = icMaxDataStackSize;
      return (icUInt16Number)fullSum;
      }

    case icSigAddOp:
    case icSigSubtractOp:
    case icSigMultiplyOp:
    case icSigDivideOp:
    case icSigModulusOp:
    case icSigPowOp:
    case icSigArcTan2Op:          
    case icSigLessThanOp:         
    case icSigLessThanEqualOp:    
    case icSigEqualOp:
    case icSigNotEqualOp:
    case icSigNearOp:
    case icSigGreaterThanEqualOp: 
    case icSigGreaterThanOp:
    case icSigCartesianToPolarOp:
    case icSigPolarToCartesianOp:
    case icSigVectorMinimumOp:
    case icSigVectorMaximumOp:
    case icSigVectorAndOp:
    case icSigVectorXorOp:
    case icSigVectorOrOp:
      {
      uint32_t fullSum = 2*((uint32_t)data.select.v1+1);
      if (fullSum > icMaxDataStackSize)
        fullSum = icMaxDataStackSize;
      return (icUInt16Number)fullSum;
      }

    case icSigSquareOp:       
    case icSigSquareRootOp:       
    case icSigCubeOp:       
    case icSigCubeRootOp:
    case icSigSignOp:
    case icSigAbsoluteValOp:
    case icSigTruncateOp:
    case icSigFloorOp:
    case icSigCeilingOp:
    case icSigRoundOp:
    case icSigRealNumberOp:
    case icSigNegOp:      
    case icSigExpOp:              
    case icSigLogrithmOp:         
    case icSigNaturalLogOp:       
    case icSigSineOp:             
    case icSigCosineOp:             
    case icSigTangentOp:          
    case icSigArcSineOp:          
    case icSigArcCosineOp:        
    case icSigArcTangentOp:      
    case icSigNotOp:
      {
      uint32_t fullSum = ((uint32_t)data.select.v1+1);
      if (fullSum > icMaxDataStackSize)
        fullSum = icMaxDataStackSize;
      return (icUInt16Number)fullSum;
      }
    
    case icSigToLabOp:
    case icSigToXYZOp:
      {
      uint32_t fullSum = 3*((uint32_t)data.select.v1+1);
      if (fullSum > icMaxDataStackSize)
        fullSum = icMaxDataStackSize;
      return (icUInt16Number)fullSum;
      }

    case icSigIfOp:
    case icSigSelectOp:
      return 1;

    default:
      return 0;
  }
}


/**
******************************************************************************
* Name: SIccCalcOp::ArgsPushed
* 
* Purpose: Checking for stack over/underflow
*
* Args: calculator object pointer
*
* Return: number of stack spaces pushed OR icMaxDataStackSize if too large
******************************************************************************/
icUInt16Number SIccCalcOp::ArgsPushed(CIccMpeCalculator *pCalc)
{
  // make sure our max value fits in our result type
  static_assert( icMaxDataStackSize <= std::numeric_limits<icUInt16Number>::max() );

  switch (sig) {
    case icSigOutputChanOp:
    case icSigTempPutChanOp:

    // 'noop' is the one operator in Table 102 whose results column is None.
    case icSigNoOperationOp:

    case icSigPopOp:
    case icSigIfOp:
    case icSigSelectOp:
      /*case icSigElseOp:*/     //This is only valid after an icSigIfOp is parsed
      /*case icSigCaseOp:*/     //This is only valid after an icSigSelectOp is parsed
      /*case icSigDefaultOp:*/  //This is only valid after an icSigSelectOp is parsed
      return 0;

    case icSigDataOp:
    // 'scnt' leaves its arguments in place and pushes the count on top, so it
    // grows the stack by exactly one (#2086).
    case icSigStackCountOp:
    case icSigPiOp:
    case icSigPosInfinityOp:
    case icSigNegInfinityOp:
    case icSigNotaNumberOp:
      return 1;

    case icSigEnvVarOp:
      return 2;

    case icSigInputChanOp:        
    case icSigTempGetChanOp:
    case icSigTempSaveChanOp:
      {
      uint32_t fullSum = ((uint32_t)data.select.v2+1);
      if (fullSum > icMaxDataStackSize)
        fullSum = icMaxDataStackSize;
      return (icUInt16Number)fullSum;
      }

    case icSigApplyCurvesOp:
    case icSigApplyMatrixOp:
    case icSigApplyCLutOp:
    case icSigApplyTintOp:
    case icSigApplyToJabOp:
    case icSigApplyFromJabOp:
    case icSigApplyCalcOp:
    case icSigApplyElemOp:
      {
        CIccMultiProcessElement *pMpe = pCalc->GetElem(sig, data.select.v1);
        return (pMpe ? pMpe->NumOutputChannels() : 0);
      }

    case icSigCopyOp:
      {
      uint64_t fullResult = ((uint64_t)data.select.v1+1)
                            *((uint64_t)data.select.v2+2);
      if (fullResult > icMaxDataStackSize)
        fullResult = icMaxDataStackSize;
      return (icUInt16Number)fullResult;
      }
    
    case icSigRotateLeftOp:
    case icSigRotateRightOp:
      {
      uint32_t fullSum = ((uint32_t)data.select.v1+1);
      if (fullSum > icMaxDataStackSize)
        fullSum = icMaxDataStackSize;
      return (icUInt16Number)fullSum;
      }

    case icSigFlipOp:
      {
      uint32_t fullSum = ((uint32_t)data.select.v1+2);
      if (fullSum > icMaxDataStackSize)
        fullSum = icMaxDataStackSize;
      return (icUInt16Number)fullSum;
      }

    case icSigPositionDupOp:
      {
      uint32_t fullSum = (uint32_t)data.select.v1+2+(uint32_t)data.select.v2;
      if (fullSum > icMaxDataStackSize)
        fullSum = icMaxDataStackSize;
      return (icUInt16Number)fullSum;
      }

    case icSigSolveOp:
      {
      uint32_t fullSum = ((uint32_t)data.select.v2+2);
      if (fullSum > icMaxDataStackSize)
        fullSum = icMaxDataStackSize;
      return (icUInt16Number)fullSum;
      }

    case icSigTransposeOp:
      {
      uint64_t fullResult = ((uint64_t)data.select.v1+1)
                            *((uint64_t)data.select.v2+1);
      if (fullResult > icMaxDataStackSize)
        fullResult = icMaxDataStackSize;
      return (icUInt16Number)fullResult;
      }

    case icSigSumOp:
    case icSigProductOp:         
    case icSigMinimumOp:          
    case icSigMaximumOp:          
    case icSigAndOp:
    case icSigOrOp:
      return 1;

    case icSigAddOp:              
    case icSigSubtractOp:         
    case icSigMultiplyOp:         
    case icSigDivideOp:
    case icSigModulusOp:
    case icSigPowOp:              
    case icSigGammaOp:
    case icSigScalarAddOp:
    case icSigScalarSubtractOp:
    case icSigScalarMultiplyOp:
    case icSigScalarDivideOp:
    case icSigSquareOp:       
    case icSigSquareRootOp:       
    case icSigCubeOp:       
    case icSigCubeRootOp:
    case icSigSignOp:
    case icSigAbsoluteValOp:
    case icSigTruncateOp:
    case icSigFloorOp:
    case icSigCeilingOp:
    case icSigRoundOp:
    case icSigRealNumberOp:
    case icSigNegOp:
    case icSigExpOp:              
    case icSigLogrithmOp:         
    case icSigNaturalLogOp:       
    case icSigSineOp:             
    case icSigCosineOp:             
    case icSigTangentOp:          
    case icSigArcSineOp:          
    case icSigArcCosineOp:        
    case icSigArcTangentOp:      
    case icSigArcTan2Op:
    case icSigLessThanOp:         
    case icSigLessThanEqualOp:    
    case icSigEqualOp:
    case icSigNotEqualOp:
    case icSigNearOp:
    case icSigGreaterThanEqualOp: 
    case icSigGreaterThanOp:
    case icSigNotOp:
    case icSigVectorMinimumOp:
    case icSigVectorMaximumOp:
    case icSigVectorAndOp:
    case icSigVectorXorOp:
    case icSigVectorOrOp:
      {
      uint32_t fullSum = ((uint32_t)data.select.v1+1);
      if (fullSum > icMaxDataStackSize)
        fullSum = icMaxDataStackSize;
      return (icUInt16Number)fullSum;
      }

    case icSigCartesianToPolarOp:
    case icSigPolarToCartesianOp:
      {
      uint32_t fullSum = 2*((uint32_t)data.select.v1+1);
      if (fullSum > icMaxDataStackSize)
        fullSum = icMaxDataStackSize;
      return (icUInt16Number)fullSum;
      }

    case icSigToLabOp:
    case icSigToXYZOp:
      {
      uint32_t fullSum = 3*((uint32_t)data.select.v1+1);
      if (fullSum > icMaxDataStackSize)
        fullSum = icMaxDataStackSize;
      return (icUInt16Number)fullSum;
      }

    default:
      return 0;
  }
}

CIccFuncTokenizer::CIccFuncTokenizer(const char *szText, bool bAllowNamedReferences)
{
  m_token = new std::string();
  m_text = szText;
  m_bUseRefs = bAllowNamedReferences;
}

CIccFuncTokenizer::~CIccFuncTokenizer()
{
  delete m_token;
}


bool CIccFuncTokenizer::GetNext(bool bForceNoRefs)
{
  m_token->clear();

try_again:

  while (*m_text && IsWhiteSpace())
    m_text++;

  if (!*m_text) {
    return false;
  }
  
  if (!m_bUseRefs || bForceNoRefs) {
    if (*m_text == '{') {
      m_text++;
      *m_token = "{";
      return true;
    }

    if (*m_text == '}') {
      m_text++;
      *m_token = "}";
      return true;
    }

    if (*m_text == '[') {
      m_text++;
      *m_token = "[";
      while (*m_text && *m_text != ']') {
        *m_token += *m_text;
        m_text++;
      }
    }

    if (*m_text == '(') {
      m_text++;
      *m_token = "(";
      while (*m_text && *m_text != ')') {
        *m_token += *m_text;
        m_text++;
      }
      if (!*m_text) {
        return false;
      }
    }
  }

  if (!*m_text) {
    return false;
  }

  if (IsComment()) {
    SkipComment();
    goto try_again;
  }

  if (m_bUseRefs && !bForceNoRefs) {
    while (!IsWhiteSpace() && *m_text && !IsComment()) {
      *m_token += *m_text;
      m_text++;
    }
  }
  else {
    while (!IsWhiteSpace() && *m_text && *m_text != '{' && *m_text != '[' &&
           *m_text != '(' &&  *m_text != '}' && !IsComment()) {
      *m_token += *m_text;
      m_text++;
    }
  }
  return true;
}


icSigCalcOp CIccFuncTokenizer::GetSig()
{
  const unsigned char *szToken = (unsigned char*) m_token->c_str();
  int i;

  if ((szToken[0]>='0' && szToken[0]<='9') || szToken[0]=='.' || (szToken[0]=='-' && szToken[1]!='I')) {
    return icSigDataOp;
  }

  if (szToken[0]=='{')
    return icSigBeginBlockOp;

  if (szToken[0]=='}')
    return icSigEndBlockOp;

  if (szToken[0]=='[')
    return icSigBadOp; 

  icUInt32Number sig = 0;
  for (i=0; i<4 && szToken[i]; i++) {
    sig <<= 8;
    sig |= szToken[i];
  }

  for (;i<4; i++) {
    sig <<= 8;
    sig |= 0x20;
  }

  return (icSigCalcOp)sig;
}

std::string CIccFuncTokenizer::GetName() const
{
  std::string rv;
  const char *pos = m_token->c_str();

  while (*pos && *pos != '{' && *pos != '[' && *pos != '(') {
    rv += *pos;
    pos++;
  }

  return rv;
}

std::string CIccFuncTokenizer::GetReference() const
{
  const char *pos = strchr(m_token->c_str(), '{');
  if (!m_bUseRefs || !pos)
    return "";

  std::string rv;
  pos++;
  while (*pos && *pos != '}') {
    rv += *pos;
    pos++;
  }

  return rv;
}

bool CIccFuncTokenizer::GetIndex(icUInt16Number &v1, icUInt16Number &v2, icUInt16Number initV1, icUInt16Number initV2)
{
  unsigned int iv1, iv2;
  const char *pos = GetPos();
  int nParsed = 0;

  if (!GetNext(true))
    return false;
  iv1=initV1;
  iv2=initV2;
  const char *szToken = m_token->c_str();
  if (*szToken=='[' || *szToken=='(') {
    if (strchr(szToken, ',')) {
      if (*szToken=='(') 
        nParsed = sscanf(m_token->c_str(), "(%u,%u)", &iv1, &iv2);
      else 
        nParsed = sscanf(m_token->c_str(), "[%u,%u]", &iv1, &iv2);
      if (nParsed != 2)
        return false;
    }
    else {
      if (*szToken=='(')
        nParsed = sscanf(m_token->c_str(), "(%u)", &iv1);
      else 
        nParsed = sscanf(m_token->c_str(), "[%u]", &iv1);
      if (nParsed != 1)
        return false;
    }
  }
  else {
    SetPos(pos); //Undo get token
  }
  if (iv1 > 0xffff || iv2 > 0xffff || iv1 < initV1 || iv2 < initV2)
    return false;

  v1 = (icUInt16Number)(iv1 - initV1);
  v2 = (icUInt16Number)(iv2 - initV2);

  return true;
}


icFloat32Number CIccFuncTokenizer::GetValue()
{
  const char * ascii = m_token->c_str();
  char * p = NULL;
  double d = strtod( ascii, &p );
  return (icFloat32Number)d;
}


bool CIccFuncTokenizer::GetEnvSig(icSigCmmEnvVar &envSig)
{
  const char *pos = GetPos();

  if (!GetNext())
    return false;
  const char *szToken = m_token->c_str();
  int l=(int)strlen(szToken);
  if ((*szToken=='[' && szToken[l-1]==']') ||
      (*szToken=='(' && szToken[l-1]==')')) {

    int i;

    // Between the brackets: eight hexadecimal digits, or a text signature of
    // one to four characters, the two forms the env operation is written in.
    icUInt32Number sig = 0;
    if (l==10) {
      // sscanf("%x") here ignored its result and stopped at the first
      // character that was not a hex digit, so "env(ZZZZZZZZ)" loaded as
      // signature 0 and "env(12ZZZZZZ)" as 0x12.  It also took a sign or a
      // "0x" prefix (#3201).  All eight characters must be hex digits.
      char szHex[9];
      for (i=0; i<8; i++) {
        if (!isxdigit((unsigned char)szToken[i+1]))
          return false;
        szHex[i] = szToken[i+1];
      }
      szHex[8] = 0;
      envSig = (icSigCmmEnvVar)strtoul(szHex, NULL, 16);
      return true;
    }

    // Anything else between the brackets is a text signature.  Only the first
    // four characters were read, so a longer name such as "env(abcdefg)" loaded
    // as 'abcd', and "env()" as four spaces (#3201).
    if (l<3 || l>6)
      return false;

    for (i=1; i<=4 && i<l-1; i++) {
      sig <<= 8;
      // Read the token byte through icUInt8Number: szToken is a char*, and char is
      // signed on the usual targets, so a byte >= 0x80 sign-extends to 0xFFFFFFxx and
      // the OR sets every bit already accumulated. "env(am<CF><8A>)" and
      // "env(am<CE><8A>)" both collapsed to 0xFFFFFF8A, losing the leading characters
      // and aliasing two distinct environment variables onto one signature (#2196).
      // GetSig() above reads its token through an unsigned char* for the same reason.
      sig |= (icUInt8Number)szToken[i];
    }

    for (;i<=4; i++) {
      sig <<= 8;
      sig |= 0x20;
    }

    envSig = (icSigCmmEnvVar)sig;
  }
  else {
    SetPos(pos); //Undo get token
    envSig = (icSigCmmEnvVar)0;
    return false;
  }

  return true;
}


bool CIccFuncTokenizer::IsWhiteSpace()
{
  if (*m_text==' ' || *m_text=='\n' || *m_text=='\r' || *m_text=='\t')
    return true;
  return false;
}

bool CIccFuncTokenizer::IsComment()
{
  if (*m_text=='%' || *m_text==';' || *m_text=='/')
    return true;
  return false;
}

void CIccFuncTokenizer::SkipComment()
{
  while(*m_text && !(*m_text=='\n' || *m_text=='\r')) {
    m_text++;
  }
}

/**
 ******************************************************************************
 * Name: CIccCalculatorFunc::CIccCalculatorFunc
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccCalculatorFunc::CIccCalculatorFunc(CIccMpeCalculator *pCalc)
{
  m_pCalc = pCalc;
  m_nReserved = 0;

  m_nOps = 0;
  m_Op = NULL;
}

/**
 ******************************************************************************
 * Name: CIccCalculatorFunc::CIccCalculatorFunc
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccCalculatorFunc::CIccCalculatorFunc(const CIccCalculatorFunc &func)
{
  m_pCalc = func.m_pCalc;

  m_nReserved= func.m_nReserved;

  m_nOps = func.m_nOps;

  if (m_nOps) {
    m_Op = (SIccCalcOp*)malloc(m_nOps * sizeof(SIccCalcOp));
    if (m_Op)
      memcpy(m_Op, func.m_Op, m_nOps*sizeof(SIccCalcOp));
    else
      m_nOps = 0;
  }
  else
    m_Op = NULL;
}

/**
 ******************************************************************************
 * Name: &CIccCalculatorFunc::operator=
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccCalculatorFunc &CIccCalculatorFunc::operator=(const CIccCalculatorFunc &func)
{
  // On self-assignment func.m_Op is m_Op, so after the free below the copy
  // would fill the new buffer from itself and leave the operations
  // uninitialised.
  if (this == &func)
    return *this;

  m_pCalc = func.m_pCalc;

  m_nReserved= func.m_nReserved;

  free(m_Op);

  m_nOps = func.m_nOps;

  if (m_nOps) {
    m_Op = (SIccCalcOp*)malloc(m_nOps * sizeof(SIccCalcOp));
    if (m_Op)
      memcpy(m_Op, func.m_Op, m_nOps*sizeof(SIccCalcOp));
    else
      m_nOps = 0;
  }
  else
    m_Op = NULL;

  return (*this);
}

/**
 ******************************************************************************
 * Name: CIccCalculatorFunc::~CIccChannelFunc
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccCalculatorFunc::~CIccCalculatorFunc()
{
  free(m_Op);
}

void CIccCalculatorFunc::InsertBlanks(std::string &sDescription, int nBlanks)
{
  char blanks[21]="                    ";
  int i;

  while (nBlanks>0) {
    i =  nBlanks < 20 ? nBlanks : 20;
    blanks[i] = 0;
    sDescription += blanks;
    nBlanks -= i;
  }
}

void CIccCalculatorFunc::DescribeSequence(std::string &sDescription,
                                       icUInt32Number nOps, SIccCalcOp *op, int nBlanks, icUInt32Number nDepth)
{
  // BlockNestingWithinLimit refuses such a function when it is read. This bound is
  // for one whose block sizes do not fit, which the two may divide differently.
  if (nDepth > MAX_CALC_BLOCK_NESTING) {
    InsertBlanks(sDescription, nBlanks);
    sDescription += "{ ... }\n";
    return;
  }

  std::string opName;
  std::string funcDesc;

  InsertBlanks(funcDesc, nBlanks);
  funcDesc += "{ ";

  int pos = nBlanks + 2;

  for (icUInt32Number i=0; i<nOps;) {
    if (pos > (nBlanks + 65)) {
      funcDesc += "\n";
      InsertBlanks(funcDesc, nBlanks + 2);
      pos = nBlanks + 2;
    }

    op->Describe(opName, 100); // TODO - propogate nVerboseness
    funcDesc += opName;
    funcDesc += " ";
    pos += (int)opName.size() + 1;

    if (op->sig == icSigIfOp) {
      SIccCalcOp *ifop = op;

      if  ((i+1)<nOps && op[1].sig == icSigElseOp) {
        SIccCalcOp *elseop = &op[1];
        icUInt32Number remaining = nOps - i - 2;
        icUInt32Number nSubOps = (icUInt32Number)icIntMin(remaining, ifop->data.size);
        op++;
        i++;
        funcDesc += "\n";
        DescribeSequence(funcDesc, nSubOps, &op[1], nBlanks+2, nDepth+1);
        op += nSubOps;
        i += nSubOps;

        InsertBlanks(funcDesc, nBlanks+2);
        funcDesc += "else\n";
        //pos = 0;  // value overwritten below
        
        remaining = nOps - i - 1;
        nSubOps = (icUInt32Number)icIntMin(remaining, elseop->data.size);
        DescribeSequence(funcDesc, nSubOps, &op[1], nBlanks+2, nDepth+1);
        op += nSubOps;
        i += nSubOps;
      }
      else {
        icUInt32Number remaining = nOps - i - 1;
        icUInt32Number nSubOps = (icUInt32Number)icIntMin(remaining, ifop->data.size);
        funcDesc += "\n";
        DescribeSequence(funcDesc, nSubOps, &op[1], nBlanks+2, nDepth+1);
        op += nSubOps;
        i += nSubOps;
      }

      InsertBlanks(funcDesc, nBlanks + 2);
      pos = nBlanks + 2;
    }
    else if (op->sig == icSigSelectOp) {
      op++;
      i++;
      funcDesc += "\n";

      int j, n;

      for (n=0; i+n<nOps; ) {
        if (op[n].sig==icSigCaseOp)
          n++;
        else if (n>0 && op[n].sig==icSigDefaultOp) {
          n++;
          break;
        }
        else
          break;
      }

      int p = n;
      for (j=0; j<n; j++) {
        icUInt32Number nSubOps = (icUInt32Number)icIntMin(nOps-(i+p), op[j].data.size);
        InsertBlanks(funcDesc, nBlanks+2);
        if (op[j].sig==icSigCaseOp)
          funcDesc += "case\n";
        else
          funcDesc += "dflt\n";

        DescribeSequence(funcDesc, nSubOps, &op[p], nBlanks+2, nDepth+1);
        p += nSubOps;
      }

      if (p) {
        op += p - 1;
        i += static_cast<icUInt32Number>(p - 1);
      }
      else {
        op--;
        i--;
      }

      InsertBlanks(funcDesc, nBlanks + 2);
      pos = nBlanks + 2;
    }
    op++;
    i++;
  }
  
  funcDesc += "}\n";

  sDescription += funcDesc;
}

/**
 ******************************************************************************
 * Name: CIccCalculatorFunc::Describe
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
void CIccCalculatorFunc::Describe(std::string &sDescription, int /* nVerboseness */, int nBlanks)
{
  if (m_nOps) {
    DescribeSequence(sDescription, m_nOps, m_Op, nBlanks);
  }
  else {
    sDescription += "Undefined Function!\n";
  }
}

static void AppendOpList(CIccCalcOpList &toList, const CIccCalcOpList &fromList)
{
  CIccCalcOpList::const_iterator o;

  for (o=fromList.begin(); o!=fromList.end(); o++) {
    toList.push_back(*o);
  }
}

/**
******************************************************************************
* Name: CIccCalculatorFunc::ParseFuncDef
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
const char *CIccCalculatorFunc::ParseFuncDef(const char *szFuncDef, CIccCalcOpList &scanList, std::string &sReport,
                                             icUInt32Number nDepth)
{
  if (nDepth > MAX_CALC_BLOCK_NESTING) {
    sReport += "Calculator function blocks nest more than " + std::to_string(MAX_CALC_BLOCK_NESTING) + " levels\n";
    return NULL;
  }

  SIccCalcOp op;
  op.extra = 0;
  op.def=NULL;

  scanList.clear();

  if (!szFuncDef)
    return szFuncDef;

  CIccFuncTokenizer scan(szFuncDef);
  if (!scan.GetNext())
    return NULL;

  if (scan.GetSig() != icSigBeginBlockOp)
    return NULL;

  while(scan.GetNext()) {
    // SetFunction refuses this many. Stop here, before each enclosing block copies them.
    if (scanList.size() >= MAX_CALC_ELEMENTS) {
      sReport += "Calculator function has " + std::to_string(MAX_CALC_ELEMENTS) + " or more operations\n";
      return NULL;
    }

    op.sig = scan.GetSig();

    if (op.sig == icSigEndBlockOp)
      return scan.GetPos();

    switch(op.sig) {
      case icSigDataOp:
        op.data.num = scan.GetValue();
        scanList.push_back(op);
        break;

      case icSigIfOp:
        {
          CIccCalcOpList trueList, falseList;
          bool bHasElse;

          szFuncDef = ParseFuncDef(scan.GetPos(), trueList, sReport, nDepth + 1);
          if (!szFuncDef)
            return NULL;

          scan.SetPos(szFuncDef);
          bHasElse = false;
          if (scan.GetNext() && scan.GetSig()==icSigElseOp) {
            bHasElse = true;
            szFuncDef = ParseFuncDef(scan.GetPos(), falseList, sReport, nDepth + 1);

            if (!szFuncDef)
              return NULL;
          }

          scan.SetPos(szFuncDef);
          op.data.size = (icUInt32Number)trueList.size();
          scanList.push_back(op);

          if (bHasElse) {
            op.sig = icSigElseOp;
            op.data.size = (icUInt32Number)falseList.size();
            scanList.push_back(op);

            AppendOpList(scanList, trueList);
            AppendOpList(scanList, falseList);
          }
          else {
            AppendOpList(scanList, trueList);
          }
        }
        break;

      case icSigSelectOp:
        {
          op.sig = icSigSelectOp;
          op.data.size = 0;
          scanList.push_back(op);

          int c;
          std::list<CIccCalcOpList> selList;
          for (c=0; ; c++) {
            szFuncDef = scan.GetPos();
            scan.GetNext();
            if (scan.GetSig()==icSigCaseOp) {
              selList.push_back(CIccCalcOpList());
              CIccCalcOpList &caseList = selList.back();

              szFuncDef = ParseFuncDef(scan.GetPos(), caseList, sReport, nDepth + 1);

              if (!szFuncDef)
                return NULL;

              scan.SetPos(szFuncDef);
              op.sig = icSigCaseOp;
              op.data.size = (icUInt32Number)caseList.size();
              scanList.push_back(op);
            }
            else if (c && scan.GetSig()==icSigDefaultOp) {
              selList.push_back(CIccCalcOpList());
              CIccCalcOpList &defaultList = selList.back();

              szFuncDef = ParseFuncDef(scan.GetPos(), defaultList, sReport, nDepth + 1);

              if (!szFuncDef)
                return NULL;

              scan.SetPos(szFuncDef);
              op.sig = icSigDefaultOp;
              op.data.size = (icUInt32Number)defaultList.size();
              scanList.push_back(op);

              break;
            }
            else {
              scan.SetPos(szFuncDef);
              break;
            }
          }
          std::list<CIccCalcOpList>::iterator l;
          for (l=selList.begin(); l!=selList.end(); l++) {
            AppendOpList(scanList, *l);
          }
        }
        break;

      case icSigInputChanOp:
      case icSigOutputChanOp:
      case icSigTempGetChanOp:
      case icSigTempPutChanOp:
      case icSigTempSaveChanOp:
        if (!scan.GetIndex(op.data.select.v1, op.data.select.v2, 0, 1))
          return NULL;
        scanList.push_back(op);
        break;

      case icSigEnvVarOp:
        {
          icSigCmmEnvVar envSig;
          if (!scan.GetEnvSig(envSig)) {
            sReport += "env() needs a signature of one to four characters, or eight hexadecimal digits\n";
            return NULL;
          }
          op.data.size = (icUInt32Number)envSig;
          scanList.push_back(op);
        }
        break;

      case icSigCopyOp:
      case icSigRotateLeftOp:
      case icSigRotateRightOp:
      case icSigPositionDupOp:
      case icSigSolveOp:
      case icSigTransposeOp:
        if (!scan.GetIndex(op.data.select.v1, op.data.select.v2, 1, 1))
          return NULL;
        scanList.push_back(op);
        break;

      case icSigPopOp:
        if (!scan.GetIndex(op.data.select.v1, op.data.select.v2, 1))
          return NULL;
        op.data.select.v2 = 0;
        scanList.push_back(op);
        break;

      case icSigFlipOp:
      case icSigSumOp:
      case icSigProductOp:
      case icSigMinimumOp:
      case icSigMaximumOp:
      case icSigAndOp:
      case icSigOrOp:
        if (!scan.GetIndex(op.data.select.v1, op.data.select.v2, 2))
          return NULL;
        op.data.select.v2 = 0;
        scanList.push_back(op);
        break;

      case icSigApplyCurvesOp:
      case icSigApplyMatrixOp:
      case icSigApplyCLutOp:
      case icSigApplyTintOp:
      case icSigApplyToJabOp:
      case icSigApplyFromJabOp:
      case icSigApplyCalcOp:
      case icSigApplyElemOp:
        if (!scan.GetIndex(op.data.select.v1, op.data.select.v2))
          return NULL;
        op.data.select.v2 = 0;
        scanList.push_back(op);
        break;

      case icSigGammaOp:
      case icSigScalarAddOp:
      case icSigScalarSubtractOp:
      case icSigScalarMultiplyOp:
      case icSigScalarDivideOp:
      case icSigAddOp:
      case icSigSubtractOp:
      case icSigMultiplyOp:
      case icSigDivideOp:
      case icSigModulusOp:
      case icSigPowOp:
      case icSigArcTan2Op:          
      case icSigLessThanOp:         
      case icSigLessThanEqualOp:    
      case icSigEqualOp:
      case icSigNotEqualOp:
      case icSigNearOp:
      case icSigGreaterThanEqualOp: 
      case icSigGreaterThanOp:
      case icSigSquareOp:       
      case icSigSquareRootOp:       
      case icSigCubeOp:       
      case icSigCubeRootOp:
      case icSigSignOp:
      case icSigAbsoluteValOp:
      case icSigTruncateOp:
      case icSigFloorOp:
      case icSigCeilingOp:
      case icSigRoundOp:
      case icSigRealNumberOp:
      case icSigNegOp:      
      case icSigExpOp:              
      case icSigLogrithmOp:         
      case icSigNaturalLogOp:       
      case icSigSineOp:             
      case icSigCosineOp:             
      case icSigTangentOp:          
      case icSigArcSineOp:          
      case icSigArcCosineOp:        
      case icSigArcTangentOp:
      case icSigCartesianToPolarOp:
      case icSigPolarToCartesianOp:
      case icSigNotOp:
      case icSigToLabOp:
      case icSigToXYZOp:
      case icSigVectorMinimumOp:
      case icSigVectorMaximumOp:
      case icSigVectorAndOp:
      case icSigVectorXorOp:
      case icSigVectorOrOp:
        if (!scan.GetIndex(op.data.select.v1, op.data.select.v2, 1))
          return NULL;
        op.data.select.v2 = 0;
        scanList.push_back(op);
        break;

      default:
        if (!SIccCalcOp::IsValidOp(op.sig)) {
          std::string opDesc;

          op.Describe(opDesc, 100); // TODO - propogate nVerboseness
          sReport += "Invalid Operator \"";
          sReport += opDesc;
          sReport += "\"\n";

          if (scanList.rbegin()!=scanList.rend()) {
            sReport += "Last Few operators in reverse:\n";

            CIccCalcOpList::reverse_iterator opi;
            int i;
            for (i=0, opi=scanList.rbegin(); i<10 && opi!=scanList.rend(); i++, opi++) {
              opi->Describe(opDesc, 100); // TODO - propogate nVerboseness
              sReport += " ";
              sReport += opDesc;
            }
            sReport += "\n";
          }
          return NULL;
        }
        op.data.select.v1 = 0;
        op.data.select.v2 = 0;
        scanList.push_back(op);
        break;
    }
  }
  return NULL;
}


/**
 ******************************************************************************
 * Name: CIccCalculatorFunc::SetFunction
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
icFuncParseStatus CIccCalculatorFunc::SetFunction(const char *szFuncDef, std::string &sReport)
{
  CIccCalcOpList opList;

  if (ParseFuncDef(szFuncDef, opList, sReport)) {
    return SetFunction(opList, sReport);
  }
  return icFuncParseSyntaxError;
}

/**
******************************************************************************
* Name: CIccCalculatorFunc::SetFunction
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
icFuncParseStatus CIccCalculatorFunc::SetFunction(CIccCalcOpList &opList, std::string &sReport)
{
  free(m_Op);
  m_Op = NULL;
  m_nOps = 0;

  // Read refuses this many, and Begin sets up no operation past the limit, so
  // applying such a function dereferenced NULL.
  if (opList.size() >= MAX_CALC_ELEMENTS) {
    sReport += "Calculator function has " + std::to_string(MAX_CALC_ELEMENTS) + " or more operations\n";
    return icFuncParseInvalidOperation;
  }

  m_nOps = (icUInt32Number)opList.size();

  if (m_nOps) {
    CIccCalcOpList::iterator i;
    int j;

    m_Op = (SIccCalcOp*)calloc(m_nOps , sizeof(SIccCalcOp));
    if (m_Op) {
      for (i=opList.begin(), j=0; i!= opList.end(); i++, j++) {
        m_Op[j] = *i;
      }
    }
    else
      m_nOps = 0;
  }
  else {
    return icFuncParseEmptyFunction;
  }

  if (!HasValidOperations(sReport))
    return icFuncParseInvalidOperation;

  return DoesStackUnderflowOverflow(sReport);
}

/**
 ******************************************************************************
 * Name: CIccCalculatorFunc::Read
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
bool CIccCalculatorFunc::Read(icUInt32Number size, CIccIO *pIO)
{
  icUInt32Number headerSize = sizeof(icUInt32Number);

  headerSize += sizeof(icChannelFuncSignature) + sizeof(icUInt32Number);

  if (headerSize > size)
    return false;

  if (!pIO) {
    return false;
  }

  icChannelFuncSignature sig;

  if (!pIO->Read32(&sig))
    return false;

  if (sig!= GetType())
    return false;

  if (!pIO->Read32(&m_nReserved))
    return false;

  if (!pIO->Read32(&m_nOps))
    return false;

  // CWE-400/CWE-834: m_nOps is a 32-bit count with no ICC.2-imposed maximum.
  // Reject counts at or above the shared MAX_CALC_ELEMENTS cap (IccMpeCalc.h)
  // before allocating m_Op[] or driving the op loop below, so a corrupt or
  // hostile count cannot force an unbounded allocation. ">= reject": a valid
  // count is strictly less than the cap.
  if (m_nOps >= MAX_CALC_ELEMENTS)
    return false;

  if ((icUInt64Number)m_nOps * sizeof(icUInt32Number) * 2 > (icUInt64Number)size - headerSize)
    return false;

  free(m_Op);

  if (m_nOps) {
    m_Op = (SIccCalcOp*)calloc(m_nOps, sizeof(SIccCalcOp));

    if (!m_Op) {
      m_nOps = 0;
      return false;
    }

    icUInt32Number i;
    // CWE-400/834: m_nOps is rejected above when >= MAX_CALC_ELEMENTS; mirror that
    // bound in the loop condition so the walk is provably finite to static analysis.
    for (i=0; i<m_nOps && i<MAX_CALC_ELEMENTS; i++) {
      if (!pIO->Read32(&m_Op[i].sig))
        return false;
      if (!pIO->Read32(&m_Op[i].data.num))
        return false;
    }
  }

  return BlockNestingWithinLimit();
}

/**
******************************************************************************
* Name: CIccCalculatorFunc::BlockNestingWithinLimit
*
* Purpose: Check how deep the if/else/select blocks nest, without recursing.
*  Describe, Validate and Begin recurse once per level, so a small profile with
*  tens of thousands of levels overflowed the stack.
*
* Return: false if they nest more than MAX_CALC_BLOCK_NESTING levels
******************************************************************************/
bool CIccCalculatorFunc::BlockNestingWithinLimit() const
{
  std::vector<icUInt64Number> ends;   // where each block that is open here ends
  icUInt64Number i = 0;

  while (i < m_nOps) {
    while (!ends.empty() && ends.back() <= i)
      ends.pop_back();

    const icSigCalcOp sig = m_Op[i].sig;
    icUInt64Number nBlockOps = 0;
    icUInt64Number next = i + 1;

    // The blocks of one operator follow its else, case and default entries. Side
    // by side they add one level, whichever of them an operation is in.
    if (sig == icSigIfOp) {
      nBlockOps = m_Op[i].data.size;
      if (next < m_nOps && m_Op[next].sig == icSigElseOp)
        nBlockOps += m_Op[next++].data.size;
    }
    else if (sig == icSigSelectOp) {
      while (next < m_nOps && m_Op[next].sig == icSigCaseOp)
        nBlockOps += m_Op[next++].data.size;
      if (next < m_nOps && m_Op[next].sig == icSigDefaultOp)
        nBlockOps += m_Op[next++].data.size;
    }

    // An empty block is a level too, for Describe and for ParseFuncDef.
    if ((sig == icSigIfOp || sig == icSigSelectOp) && ends.size() >= MAX_CALC_BLOCK_NESTING)
      return false;
    if (nBlockOps) {
      icUInt64Number end = next + nBlockOps;
      if (!ends.empty() && end > ends.back())
        end = ends.back();
      ends.push_back(end);
    }
    i = next;
  }

  return true;
}

/**
 ******************************************************************************
 * Name: CIccCalculatorFunc::Write
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
bool CIccCalculatorFunc::Write(CIccIO *pIO)
{
  if (!pIO)
    return false;

  icChannelFuncSignature sig;
  sig = GetType();
  if (!pIO->Write32(&sig))
    return false;

  if (!pIO->Write32(&m_nReserved))
    return false;

  if (!pIO->Write32(&m_nOps))
    return false;

  icUInt32Number i;
  // CWE-400/834: m_nOps is bounded by MAX_CALC_ELEMENTS at Read() and m_Op[] is
  // sized to it; mirror that bound here so the walk is provably finite.
  for (i=0; i<m_nOps && i<MAX_CALC_ELEMENTS; i++)  {
    if (!pIO->Write32(&m_Op[i].sig))
      return false;
    if (!pIO->Write32(&m_Op[i].data.num))
      return false;
  }

  return true;
}


/**
 ******************************************************************************
 * Name: CIccCalculatorFunc::SetOpDefs
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
bool CIccCalculatorFunc::SetOpDefs()
{
  if (!m_Op)
    return false;

  icUInt32Number i;
  // CWE-400/834: m_nOps is bounded by MAX_CALC_ELEMENTS at Read() and m_Op[] is
  // sized to it; mirror that bound here so the walk is provably finite.
  for (i=0; i<m_nOps && i<MAX_CALC_ELEMENTS; i++) {
    m_Op[i].def = CIccCalcOpMgr::getOpDef(m_Op[i].sig);
    if (!m_Op[i].def)
      return false;
  }
  return true;
}


/**
 ******************************************************************************
 * Name: CIccCalculatorFunc::Begin
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
bool CIccCalculatorFunc::Begin(const CIccMpeCalculator *pChannelCalc, CIccTagMultiProcessElement * /* pMPE */)
{
  if (!pChannelCalc)
    return false;
  std::string sReport;

  if (!InitSelectOps())
    return false;

  if (!HasValidOperations(sReport))
    return false;

  if (!SetOpDefs())
    return false;

  if (DoesOverflowInput(pChannelCalc->NumInputChannels()))
    return false;

  if (DoesOverflowOutput(pChannelCalc->NumOutputChannels()))
    return false;

  if (DoesStackUnderflowOverflow(sReport)!=icFuncParseNoError)
    return false;

  return true;
}

/**
 ******************************************************************************
 * Name: CIccCalculatorFunc::InitSelectOps
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
bool CIccCalculatorFunc::InitSelectOps()
{
  icUInt32Number i;

  // CWE-400/834: m_nOps is bounded by MAX_CALC_ELEMENTS at Read() and m_Op[] is
  // sized to it; mirror that bound here so the walk is provably finite.
  for (i=0; i<m_nOps && i<MAX_CALC_ELEMENTS; i++) {
    if (m_Op[i].sig==icSigSelectOp) {
      if (!InitSelectOp(&m_Op[i], m_nOps-i))
        return false;
    }
  }

  return true;
}

/**
 ******************************************************************************
 * Name: CIccCalculatorFunc::InitSelectOp
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
bool CIccCalculatorFunc::InitSelectOp(SIccCalcOp *ops, icUInt32Number nOps)
{

  if (ops->sig != icSigSelectOp)
    return false;

  if (ops->extra)
    return true;

  icUInt32Number i, n, pos;
  for (n=0; n<(nOps-1) && ops[n+1].sig==icSigCaseOp; n++);
  if (n >= (nOps-1))    // there are no operations after the cases, and we don't want a segfault
    return false;

  ops->extra = n;
  if (ops[n+1].sig==icSigDefaultOp) {
    n++;
  }
  pos = n;
  for (i=1; i<=n && pos<nOps; i++) {
    icUInt32Number start = 0;
    ops[i].extra = pos;
    if (!icCalcAddUInt32(pos, 1, start) ||
        !icCalcSubSequenceFits(start, ops[i].data.size, nOps) ||
        !icCalcAddUInt32(pos, ops[i].data.size, pos))
      return false;
  }

  if (i<=n)
    return false;

  return true;
}

/**
******************************************************************************
* Name: CIccCalculatorFunc::ApplySequence
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
bool CIccCalculatorFunc::ApplySequence(CIccApplyMpeCalculator *pApply, icUInt32Number nOps, SIccCalcOp *ops, int nDepth) const
{
  // Cap recursion depth. A crafted Calc tag with nested if/else/select
  // opcodes can otherwise exhaust the C++ stack (~30K frames on wasm's
  // 1 MB default stack). 64 levels is well beyond any legitimate profile.
  static const int kMaxCalcRecursionDepth = 64;
  if (nDepth > kMaxCalcRecursionDepth)
    return false;
  SIccCalcOp *op;
  SIccOpState os;

  os.pApply = pApply;
  os.pStack = pApply->GetStack();
  os.pScratch = pApply->GetScratch();
  os.temp = pApply->GetTemp();
  os.pixel = pApply->GetInput();
  os.output = pApply->GetOutput();
  os.nOps = nOps;

  // Read the debugger hook once. It is a file-static pointer, so the compiler
  // must otherwise reload it after every Exec() that might have stored to it --
  // twice per opcode per pixel, in the tightest loop in the library. It cannot
  // legitimately change mid-apply: IIccCalcDebugger::SetDebugger is a setup call.
  IIccCalcDebugger * const pDebugger = g_pDebugger;

  // The former "if (nOps > 0x80000000UL) return false;" guard is gone. Read()
  // rejects m_nOps at or above MAX_CALC_ELEMENTS (65536, IccMpeCalc.h:107) and
  // sizes m_Op[] to the accepted count, and every recursive call below passes a
  // sub-range of that, so the bound was unreachable by four orders of magnitude.
  // It also fired once per recursion, not once per apply, so nested conditionals
  // multiplied it.

  icUInt32Number pc = 0;
  while (pc < os.nOps) {
    os.idx = pc;
    op = &ops[os.idx];

    if (pDebugger)
      pDebugger->BeforeOp(op, os, ops);

    if (op->sig==icSigIfOp) {
      icFloatNumber a1;
      if (!OsPopArg(os,a1))
        return false;

      if (os.idx+1<nOps && ops[os.idx+1].sig==icSigElseOp) {
        os.idx++;
        if (a1>=0.5) {
          icUInt32Number dataSize = op->data.size;
          icUInt32Number ifEnd = 0;
          if (!icCalcAddUInt32(os.idx, 1, ifEnd) ||
              !icCalcSubSequenceFits(ifEnd, dataSize, nOps))
            return false;

          if (!ApplySequence(pApply, dataSize, &ops[os.idx+1], nDepth + 1))
            return false;
        }
        else {
          icUInt32Number nNewOps = ops[os.idx].data.size;
          icUInt32Number dataSize = op->data.size;
          icUInt32Number newOpIndex = 0;
          if (!icCalcAddUInt32(os.idx, 1, newOpIndex) ||
              !icCalcAddUInt32(newOpIndex, dataSize, newOpIndex))
            return false;
          if (!icCalcSubSequenceFits(newOpIndex, nNewOps, nOps))
            return false;

          if (!ApplySequence(pApply, nNewOps, &ops[newOpIndex], nDepth + 1))
            return false;
        }
        icUInt32Number advance = 0;
        if (!icCalcAddUInt32(op->data.size, ops[os.idx].data.size, advance) ||
            !icCalcAddUInt32(os.idx, advance, os.idx))
          return false;
      }
      else {
        if (a1>=0.5) {
          icUInt32Number dataSize = op->data.size;
          icUInt32Number ifEnd = 0;
          if (!icCalcAddUInt32(os.idx, 1, ifEnd) ||
              !icCalcSubSequenceFits(ifEnd, dataSize, nOps))
            return false;

          if (!ApplySequence(pApply, op->data.size, &ops[os.idx+1], nDepth + 1))
            return false;
        }
        if (!icCalcAddUInt32(os.idx, op->data.size, os.idx))
          return false;
      }
    }
    else if (op->sig==icSigSelectOp) {
      icFloatNumber a1;
      if (!OsPopArg(os,a1))
        return false;
      icInt32Number nSel = icCalcSaturatingRound(a1);

      if (!op->extra) {
        return false;
      }
      
      icUInt32Number nDefOff = 0;
      if (!icCalcAddUInt32(os.idx, 1, nDefOff) ||
          !icCalcAddUInt32(nDefOff, op->extra, nDefOff))
        return false;
      if (nDefOff >= nOps)
        return false;

      if (nSel<0 || (icUInt32Number)nSel>=op->extra) {

        if (ops[nDefOff].sig==icSigDefaultOp) {
          icUInt32Number offset = 0;
          if (!icCalcAddUInt32(os.idx, 1, offset) ||
              !icCalcAddUInt32(offset, ops[nDefOff].extra, offset))
            return false;

          icUInt32Number dataSize = ops[nDefOff].data.size;
          if (!icCalcSubSequenceFits(offset, dataSize, nOps))
            return false;
          
          if (!ApplySequence(pApply, dataSize, &ops[offset], nDepth + 1))
            break;
        }
      }
      else {
        icUInt32Number nOff = 0;
        if (!icCalcAddUInt32(os.idx, 1, nOff) ||
            !icCalcAddUInt32(nOff, (icUInt32Number)nSel, nOff))
          return false;

        if (nOff >= nOps) 
          return false;

        icUInt32Number dataSize = ops[nOff].data.size;
        icUInt32Number offset = 0;
        if (!icCalcAddUInt32(os.idx, 1, offset) ||
            !icCalcAddUInt32(offset, ops[nOff].extra, offset))
          return false;
        if (!icCalcSubSequenceFits(offset, dataSize, nOps))
          return false;
        
        if (!ApplySequence(pApply, dataSize, &ops[offset], nDepth + 1))
          break;
      }

      if (ops[nDefOff].sig==icSigDefaultOp) {
        icUInt32Number dataSize = ops[nDefOff].data.size;
        icUInt32Number nextIndex = 0;
        if (!icCalcAddUInt32(os.idx, ops[nDefOff].extra, nextIndex) ||
            !icCalcAddUInt32(nextIndex, dataSize, nextIndex) ||
            nextIndex >= nOps)
          return false;

        os.idx = nextIndex;
      }
      else if (op->extra) {
        icUInt32Number nOff = 0;
        if (!icCalcAddUInt32(os.idx, op->extra, nOff))
          return false;
        if (nOff >= nOps)
          return false;

        icUInt32Number dataSize = ops[nOff].data.size;
        icUInt32Number nextIndex = 0;
        if (!icCalcAddUInt32(os.idx, ops[nOff].extra, nextIndex) ||
            !icCalcAddUInt32(nextIndex, dataSize, nextIndex) ||
            nextIndex >= nOps)
          return false;

        os.idx = nextIndex;
      }
      else 
        return false;
    }
    else {
      if (!op->def->Exec(op, os))
        return false;
    }

    if (pDebugger) {
      pDebugger->AfterOp(op, os, ops);
    }

    // Plain increment: os.idx is bounded by nOps, which Read() caps at
    // MAX_CALC_ELEMENTS, so the checked add could not overflow. It ran once per
    // opcode per pixel to prove that.
    pc = os.idx + 1;
  }
  return true;
}

/**
 ******************************************************************************
 * Name: CIccCalculatorFunc::Apply
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
bool CIccCalculatorFunc::Apply(CIccApplyMpeCalculator *pApply) const
{
  CIccFloatVector *pStack = pApply->GetStack();
  icFloatNumber *pOut = pApply->GetOutput();
  icUInt32Number i;

  pStack->clear();

  // #2702/#2705: output channels start at zero on every invocation. Only an
  // out() operation writes them, and nothing requires the main function to
  // reach one for every channel: a program can end before its out() or branch
  // around it, and a program with no out() at all is accepted. The channels it
  // skipped kept whatever the caller's buffer held -- a CMM pixel buffer from
  // malloc, or CIccApplyBPC's XYZbp on the stack -- and MemorySanitizer
  // reported the reads further down the chain. A sequence that fails still
  // sets every output to -1, below.
  //
  // ICC.2-2023 11.2.1.2: "Output channels shall be assumed to be zero until
  // set by the main calculator function."  (#2702/#2705's comments said the
  // clause covered only temporaries; it covers outputs here.)  Skipped when the
  // output buffer is the input buffer, which the MPE tag never passes but a
  // direct caller of the public Apply() can: zeroing would erase the inputs
  // before in() reads them.  Such a call is already outside the model, which
  // says "Input channels are read only and therefore the use of the out channel
  // operator shall not affect input channel values" (11.2.1.3).
  if (pOut != pApply->GetInput())
    memset(pOut, 0, m_pCalc->NumOutputChannels()*sizeof(icFloatNumber));

  if (!ApplySequence(pApply, m_nOps, m_Op)) {
    for (i=0; i<m_pCalc->NumOutputChannels(); i++)
      pOut[i] = -1;
    return false;
  }

  return true;
}

/**
 ******************************************************************************
 * Name: CIccCalculatorFunc::Validate
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
icValidateStatus CIccCalculatorFunc::Validate(std::string sigPath, std::string &sReport,
                                           const CIccMpeCalculator* pChannelCalc/*=NULL*/,
                                           const CIccProfile *pProfile/*=NULL*/) const
{
  CIccInfo Info;
  std::string sSigPathName = Info.GetSigPathName(sigPath);

  icValidateStatus rv = icValidateOK;
  if (m_nReserved) {
    sReport += icMsgValidateWarning;
    sReport += sSigPathName;
    sReport += " function has non zero reserved data.\n";
    rv = icValidateWarning;
  }

  if (GetMaxTemp()>icMaxDataStackSize) {
    sReport += icMsgValidateCriticalError;
    sReport += sSigPathName;
    sReport += " accesses illegal temporary channels.\n";
    return icValidateCriticalError;
  }

  if (!HasValidOperations(sReport)) {
    sReport += icMsgValidateCriticalError;
    sReport += sSigPathName;
    sReport += " function has invalid operations.\n";
    return icValidateCriticalError;
  }

  if (HasUnsupportedOperations(sReport, pProfile)) {
    sReport += icMsgValidateWarning;
    sReport += sSigPathName;
    sReport += " function has unsupported operations.\r\n";
    rv = icValidateWarning;
  }

  if (DoesOverflowInput(pChannelCalc->NumInputChannels())) {
    sReport += icMsgValidateCriticalError;
    sReport += sSigPathName;
    sReport += " accesses illegal input channels.\n";
    return icValidateCriticalError;
  }

  if (DoesOverflowOutput(pChannelCalc->NumOutputChannels())) {
    sReport += icMsgValidateCriticalError;
    sReport += sSigPathName;
    sReport += " accesses illegal output channels.\n";
    return icValidateCriticalError;
  }

  icFuncParseStatus parseStat = DoesStackUnderflowOverflow(sReport);
  if (parseStat!=icFuncParseNoError) {
    sReport += icMsgValidateCriticalError;
    sReport += sSigPathName;
    if (parseStat==icFuncParseStackUnderflow)
      sReport += " causes an evaluation stack underflow.\n";
    else
      sReport += " causes an evaluation stack overflow.\n";
    return icValidateCriticalError;
  }

  return rv;
}

/**
******************************************************************************
* Name: CIccCalculatorFunc::GetMaxTemp
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
icUInt32Number CIccCalculatorFunc::GetMaxTemp() const
{
  icUInt32Number i, nMaxTemp = 0;

  // CWE-400/834: m_nOps is bounded by MAX_CALC_ELEMENTS at Read() and m_Op[] is
  // sized to it; mirror that bound here so the walk is provably finite.
  for (i=0; i<m_nOps && i<MAX_CALC_ELEMENTS; i++) {
    if (m_Op[i].sig == icSigTempGetChanOp || m_Op[i].sig == icSigTempPutChanOp || m_Op[i].sig == icSigTempSaveChanOp ) {
      icUInt32Number last = (icUInt32Number)(m_Op[i].data.select.v1) + (icUInt32Number)(m_Op[i].data.select.v2);
      if (last>nMaxTemp)
        nMaxTemp = last;
    }
  }
  return nMaxTemp;
}

/**
******************************************************************************
* Name: CIccCalculatorFunc::GetNumTempChannels
*
* Purpose: The number of temporary channels the main function addresses, 0 when
*  it uses none.  GetMaxTemp() returns 0 in both of those cases.
******************************************************************************
*/
icUInt32Number CIccCalculatorFunc::GetNumTempChannels() const
{
  icUInt32Number i, nChannels = 0;

  for (i=0; i<m_nOps && i<MAX_CALC_ELEMENTS; i++) {
    if (m_Op[i].sig == icSigTempGetChanOp || m_Op[i].sig == icSigTempPutChanOp || m_Op[i].sig == icSigTempSaveChanOp ) {
      icUInt32Number n = (icUInt32Number)(m_Op[i].data.select.v1) + (icUInt32Number)(m_Op[i].data.select.v2) + 1;
      if (n>nChannels)
        nChannels = n;
    }
  }
  return nChannels;
}

/**
******************************************************************************
* Name: CIccCalculatorFunc::NeedTempReset
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
bool CIccCalculatorFunc::NeedTempReset(icUInt8Number *tempUsage, icUInt32Number nMaxTemp)
{
  try {
    std::vector<icUInt64Number> written((size_t)nMaxTemp/64 + 1);

    // Begin() passes an empty map. Many calculators can use few of many channels,
    // so neither loop visits each channel of an empty one.
    if (nMaxTemp && (tempUsage[0] || memcmp(tempUsage, tempUsage+1, nMaxTemp-1))) {
      for (icUInt32Number i=0; i<nMaxTemp; i++) {
        if (tempUsage[i])
          written[i/64] |= (icUInt64Number)1 << (i%64);
      }
    }
    if (SequenceNeedTempReset(m_Op, m_nOps, written, nMaxTemp))
      return true;

    for (size_t n=0; n<written.size(); n++) {
      for (icUInt32Number bit=0; bit<64 && written[n] >> bit; bit++) {
        if ((written[n] >> bit) & 1)
          tempUsage[n*64 + bit] = 1;
      }
    }
    return false;
  }
  catch (const std::bad_alloc &) {
    // A reset is always correct.
    return true;
  }
}

// Mark the n temporary channels from p as written, 64 at a time. With bCheck, only
// return whether all of them are marked.
static bool icMarkTemps(std::vector<icUInt64Number> &written, icUInt32Number p, icUInt32Number n, bool bCheck)
{
  icUInt64Number *pWord = written.data() + p/64;

  for (icUInt32Number bit=p%64; n; pWord++, bit=0) {
    const icUInt32Number nBits = n < 64-bit ? n : 64-bit;
    const icUInt64Number mask = (~(icUInt64Number)0 >> (64-nBits)) << bit;
    if (!bCheck)
      *pWord |= mask;
    else if ((*pWord & mask) != mask)
      return false;
    n -= nBits;
  }
  return true;
}

/**
******************************************************************************
* Name: CIccCalculatorFunc::SequenceNeedTempReset
* 
* Purpose: Find whether a sequence may read a temporary channel before it has
*  been written.
* 
* Args: 
*  written - a bit for each channel written so far; the sequence adds its own.
*   Every branch copies it, so it does not use a byte for each channel.
* 
* Return: 
******************************************************************************/
bool CIccCalculatorFunc::SequenceNeedTempReset(SIccCalcOp *op, icUInt32Number nOps, std::vector<icUInt64Number> &written,
                                               icUInt32Number nMaxTemp)
{
  icUInt32Number pc = 0;

  while (pc < nOps) {
    icUInt32Number i = pc;
    icSigCalcOp sig = op[i].sig;
    if (sig==icSigTempGetChanOp) {
      icUInt32Number p = op[i].data.select.v1;
      icUInt32Number n = 0;
      if (!icCalcTempSpan(p, op[i].data.select.v2, nMaxTemp, n))
        return true;
      if (!icMarkTemps(written, p, n, true))
        return true;
    }
    else if (sig==icSigTempPutChanOp) {
      icUInt32Number p = op[i].data.select.v1;
      icUInt32Number n = 0;
      if (!icCalcTempSpan(p, op[i].data.select.v2, nMaxTemp, n))
        return true;
      icMarkTemps(written, p, n, false);
    }
    else if (sig==icSigTempSaveChanOp) {
      icUInt32Number p = op[i].data.select.v1;
      icUInt32Number n = 0;
      if (!icCalcTempSpan(p, op[i].data.select.v2, nMaxTemp, n))
        return true;
      icMarkTemps(written, p, n, false);
    }
    else if (sig==icSigSelectOp) {
      // A select runs one of its case or default bodies, or none.  Walked in a
      // line, as this loop would, a write in one case masks a read in another
      // case or after the select, and the reset is skipped for a temporary that
      // was never written (#2707).  CheckUnderflowOverflow models the branches;
      // here a reset is always correct -- ICC.2 wants temporaries zero at each
      // invocation -- and costs one memset, so answer conservatively.
      return true;
    }
    else if (sig==icSigIfOp) {
      icUInt32Number p;
      icUInt32Number elseIndex = 0;
      bool hasElse = icCalcAddUInt32(i, 1, elseIndex) &&
                     elseIndex < nOps &&
                     op[elseIndex].sig==icSigElseOp;

      // The true branch follows the else op when there is one, and the if op
      // itself when there is not -- the layout ParseFuncDef builds and
      // ApplySequence runs.  Starting it at i+2 without an else skipped the
      // branch's first op, so a tget there was never seen and the temporaries
      // were not reset between invocations (#2707).
      if (!icCalcAddUInt32(i, hasElse ? 2 : 1, p) || p > nOps ||
          !icCalcSubSequenceFits(p, op[i].data.size, nOps))
        return true;

      // Each branch starts from the channels written before the if.
      std::vector<icUInt64Number> ifTemps(written);
      if (SequenceNeedTempReset(&op[p], op[i].data.size, ifTemps, nMaxTemp))
        return true;

      if (hasElse) {
        if (!icCalcAddUInt32(p, op[i].data.size, p) || p > nOps ||
            !icCalcSubSequenceFits(p, op[elseIndex].data.size, nOps))
          return true;
        if (SequenceNeedTempReset(&op[p], op[elseIndex].data.size, written, nMaxTemp))
          return true;

        // Only what both branches write is sure to be written after them.
        const icUInt64Number *pIf = ifTemps.data();
        icUInt64Number *pElse = written.data();
        for (size_t n = written.size(); n; n--)
          *pElse++ &= *pIf++;

        icUInt32Number advance = 0;
        if (!icCalcAddUInt32(1, op[i].data.size, advance) ||
            !icCalcAddUInt32(advance, op[elseIndex].data.size, advance) ||
            !icCalcAddUInt32(i, advance, pc))
          return true;
      }
      else if (!icCalcAddUInt32(i, op[i].data.size, pc))
        return true;
    }

    if (!icCalcAddUInt32(pc, 1, pc))
      return true;
  }
  return false;
}


/**
******************************************************************************
* Name: CIccCalculatorFunc::CheckUnderflow
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
int CIccCalculatorFunc::CheckUnderflowOverflow(SIccCalcOp *op, icUInt32Number nOps, int nArgs, bool bCheckUnderflow, std::string &sReport,
                                               icUInt32Number nMaxStack) const
{
  icUInt32Number pc = 0, p;
  int nIfArgs, nElseArgs, nSelArgs, nCaseArgs;


  while (pc<nOps) {
    icUInt32Number i = pc;
    int nArgsUsed = op[i].ArgsUsed(m_pCalc);

#if 0
    std::string opstr;
    op[i].Describe(opstr);
    printf("%s : %d %d\n", opstr.c_str(), nArgsUsed, nArgs);
#endif

    if (nArgsUsed > nArgs) {
      std::string opDesc;
      icUInt32Number j, l;
      icInt32Number f;

      op[i].Describe(opDesc, 100); // TODO - propogate nVerboseness
      sReport += "Stack underflow at operation \"" + opDesc + "\" in \"";
      f = (i < 2) ? 0 : (icInt32Number)(i - 2);
      l = (nOps - i > 2) ? i + 2 : nOps - 1;
      for (j=(icUInt32Number)f; j<=l; j++) {
        op[j].Describe(opDesc, 100); // TODO - propogate nVerboseness
        if (j!=(icUInt32Number)f)
          sReport += " ";
        sReport += opDesc;
      }
      sReport += "\"\n";
      return -1;
    }

    nArgs -= nArgsUsed;
    nArgs += op[i].ArgsPushed(m_pCalc);

    if (nArgs > 0 && (icUInt32Number)nArgs > nMaxStack)
      return -2;

    if (op[i].sig == icSigIfOp) {
      icUInt32Number incI = 0;
      if (i+1<nOps && op[i+1].sig==icSigElseOp) {
        if (!icCalcAddUInt32(i, 2, p))
          return -1;
        if (p > nOps)
          return -1;
        if (!icCalcSubSequenceFits(p, op[i].data.size, nOps))
          return -1;
        nIfArgs = CheckUnderflowOverflow(&op[p], op[i].data.size, nArgs, bCheckUnderflow, sReport, nMaxStack);
        if (nIfArgs<0)
          return -1;
        incI = op[i].data.size;
        if (incI > nOps)
          return -1;
        if (!icCalcAddUInt32(i, 2, p) ||
            !icCalcAddUInt32(p, incI, p))
          return -1;
        if (p > nOps)
          return -1;
        if (!icCalcSubSequenceFits(p, op[i+1].data.size, nOps))
          return -1;
        nElseArgs = CheckUnderflowOverflow(&op[p], op[i+1].data.size, nArgs, bCheckUnderflow, sReport, nMaxStack);
        if (nElseArgs<0)
          return -1;
        if (!icCalcAddUInt32(incI, op[i+1].data.size, incI))
          return -1;

        nArgs = bCheckUnderflow ? icIntMin(nIfArgs, nElseArgs) : icIntMax(nIfArgs, nElseArgs) ;
        if (!icCalcAddUInt32(i, 1, pc) ||
            !icCalcAddUInt32(pc, incI, pc))
          return -1;
      }
      else {
        if (!icCalcAddUInt32(i, 1, p))
          return -1;
        if (p > nOps)
          return -1;
        if (!icCalcSubSequenceFits(p, op[i].data.size, nOps))
          return -1;
        nIfArgs = CheckUnderflowOverflow(&op[p], op[i].data.size, nArgs, bCheckUnderflow, sReport, nMaxStack);
        if (nIfArgs<0)
          return -1;
        nArgs = bCheckUnderflow ? icIntMin(nArgs, nIfArgs) : icIntMax(nArgs, nIfArgs);

        if (!icCalcAddUInt32(i, op[i].data.size, pc))
          return -1;
      }
    }
    else if (op[i].sig == icSigSelectOp) {
      icUInt32Number n;
      nSelArgs = nArgs;

      for (n=1; i+n<nOps; ) {
        if (op[i+n].sig==icSigCaseOp)
          n++;
        else if (n>1 && op[i+n].sig==icSigDefaultOp) {
          n++;
          break;
        }
        else
          break;
      }
      n--;

      if (!n)
        return -1;

      icUInt32Number pos = 0;
      if (!icCalcAddUInt32(i, 1, pos) ||
          !icCalcAddUInt32(pos, n, pos))
        return -1;
      for (p=0; p<n; p++) {
        SIccCalcOp *sop = &op[i+1+p];
        icUInt32Number len = sop->data.size;
        if (pos>=nOps)
          return -1;

        if (pos > nOps)
          return -1;
        if (!icCalcSubSequenceFits(pos, len, nOps))
          return -1;
        nCaseArgs = CheckUnderflowOverflow(&op[pos], len, nArgs, bCheckUnderflow, sReport, nMaxStack);
        if (nCaseArgs<0)
          return -1;

        if (!p)
          nSelArgs = nCaseArgs;
        else
          nSelArgs = bCheckUnderflow ? icIntMin(nSelArgs, nCaseArgs) : icIntMax(nSelArgs, nCaseArgs);

        if (!icCalcAddUInt32(pos, sop->data.size, pos))
          return -1;
      }
      nArgs = nSelArgs;

      pc = pos;
      continue;
    }

    if (!icCalcAddUInt32(pc, 1, pc))
      return -1;
  }

  return nArgs;
}

/**
******************************************************************************
* Name: CIccCalculatorFunc::DoesStackUnderflowOverflow
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
icFuncParseStatus CIccCalculatorFunc::DoesStackUnderflowOverflow(std::string &sReport, icUInt32Number nMaxStack) const
{
  int rv = CheckUnderflowOverflow(m_Op, m_nOps, 0, true, sReport, nMaxStack);

  if (rv==-1)
    return icFuncParseStackUnderflow;
  else if (rv<0)
    return icFuncParseStackOverflow;

  rv = CheckUnderflowOverflow(m_Op, m_nOps, 0, false, sReport, nMaxStack);

  if (rv==-1)
    return icFuncParseStackUnderflow;
  else if (rv<0)
    return icFuncParseStackOverflow;

  return icFuncParseNoError;
}

/**
******************************************************************************
* Name: CIccCalculatorFunc::HasValidOperations
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
bool CIccCalculatorFunc::HasValidOperations(std::string &sReport) const
{
  icUInt32Number i;
  // CWE-400/834: m_nOps is bounded by MAX_CALC_ELEMENTS at Read() and m_Op[] is
  // sized to it; mirror that bound here so the walk is provably finite.
  for (i=0; i<m_nOps && i<MAX_CALC_ELEMENTS; i++) {
    if (!m_Op[i].IsValidOp(m_pCalc)) {
      std::string opDesc;
      m_Op[i].Describe(opDesc, 100); // TODO - propogate nVerboseness 
      sReport += "Invalid Operation (" + opDesc + ")\n";
      return false;
    }
    if (m_Op[i].sig==icSigSelectOp && i+1<m_nOps && m_Op[i+1].sig!=icSigCaseOp) {
      sReport += "A case operator does not follow a sel operator\n";
      return false;
    }
    if (i) {
      if (m_Op[i].sig==icSigElseOp) {
        if (m_Op[i-1].sig!=icSigIfOp) {
          sReport += "An else operator has no proceeding if operator\n";
          return false;
        }
      }
      else if (m_Op[i].sig==icSigCaseOp) {
        if (m_Op[i-1].sig!=icSigSelectOp && m_Op[i-1].sig!=icSigCaseOp) {
          sReport += "A case operator has no proceeding sel or case operator\n";
          return false;
        }
      }
      else if (m_Op[i].sig==icSigDefaultOp) {
        if (m_Op[i-1].sig!=icSigCaseOp) {
          sReport += "An dflt operator has no proceeding case operator\n";
          return false;
        }
      }
    }
  }
  return true;
}

/**
******************************************************************************
* Name: CIccCalculatorFunc::HasUnsupportedOperations
*
* Purpose:
*
* Args:
*
* Return:
******************************************************************************/
bool CIccCalculatorFunc::HasUnsupportedOperations(std::string &sReport, const CIccProfile *pProfile) const
{
  icUInt32Number i;
  if (pProfile) {
    icUInt32Number version = pProfile->m_Header.version;

    icCalcOpMap map;
    // CWE-400/834: m_nOps is bounded by MAX_CALC_ELEMENTS at Read() and m_Op[] is
    // sized to it; mirror that bound here so the walk is provably finite.
    for (i = 0; i < m_nOps && i < MAX_CALC_ELEMENTS; i++) {
      if (version < icVersionNumberV5 &&
          (m_Op[i].sig == icSigNotOp ||
           m_Op[i].sig == icSigNotEqualOp)) {
        map[m_Op[i].sig] = NULL;
      }
    }
    if (map.size()) {
      icCalcOpMap::iterator sig;
      sReport += "Calculator operator(s) not supported by profile version:";
      for (sig = map.begin(); sig != map.end(); sig++) {
        // Value-initialised: Describe() reads the operand fields too, and only
        // the operator's name belongs in this report.
        SIccCalcOp op{};
        op.sig = sig->first;
        std::string opname;
        op.Describe(opname, 100);
        sReport += std::string(" (") + opname + ")";
      }
      sReport += "\n";

      return true;
    }
  }
  return false;
}


/**
******************************************************************************
* Name: CIccChannelFunc::DoesOverflowInput
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
bool CIccCalculatorFunc::DoesOverflowInput(icUInt16Number nInputChannels) const
{
  icUInt32Number i;
  // CWE-400/834: m_nOps is bounded by MAX_CALC_ELEMENTS at Read() and m_Op[] is
  // sized to it; mirror that bound here so the walk is provably finite.
  for (i=0; i<m_nOps && i<MAX_CALC_ELEMENTS; i++) {
    if (m_Op[i].sig == icSigInputChanOp) {
      if (m_Op[i].data.select.v1+m_Op[i].data.select.v2 >= nInputChannels)
        return true;
    }
  }
  return false;
}


/**
******************************************************************************
* Name: CIccChannelFunc::DoesOverflowOutput
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
bool CIccCalculatorFunc::DoesOverflowOutput(icUInt16Number nOutputChannels) const
{
  icUInt32Number i;
  // CWE-400/834: m_nOps is bounded by MAX_CALC_ELEMENTS at Read() and m_Op[] is
  // sized to it; mirror that bound here so the walk is provably finite.
  for (i=0; i<m_nOps && i<MAX_CALC_ELEMENTS; i++) {
    if (m_Op[i].sig == icSigOutputChanOp) {
      if (m_Op[i].data.select.v1 + m_Op[i].data.select.v2 >= nOutputChannels)
        return true;
    }
  }
  return false;
}


/**
 ******************************************************************************
 * Name: CIccMpeCalculator::CIccMpeCalculator
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccMpeCalculator::CIccMpeCalculator(icUInt16Number nInputChannels /*=0*/,
                                     icUInt16Number nOutputChannels /*=0*/)
{
  m_nReserved = 0;
  m_nInputChannels = nInputChannels;
  m_nOutputChannels = nOutputChannels;
  m_nTempChannels = 0;
  m_bNeedTempReset = true;
  m_nSubElem = 0;
  m_SubElem = NULL;
  m_calcFunc = NULL;
  m_pCmmEnvVarLookup = NULL;

  m_bHasLimits = false;
  m_nMaxStackSize = 0;
  m_nMaxTempChannels = 0;
  m_nMaxOperations = 0;
  memset(m_nLimitsReserved, 0, sizeof(m_nLimitsReserved));
}

/**
 ******************************************************************************
 * Name: CIccMpeCalculator::CIccMpeCalculator
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccMpeCalculator::CIccMpeCalculator(const CIccMpeCalculator &channelGen)
{
  m_nReserved = channelGen.m_nReserved;

  m_bHasLimits = channelGen.m_bHasLimits;
  m_nMaxStackSize = channelGen.m_nMaxStackSize;
  m_nMaxTempChannels = channelGen.m_nMaxTempChannels;
  m_nMaxOperations = channelGen.m_nMaxOperations;
  memcpy(m_nLimitsReserved, channelGen.m_nLimitsReserved, sizeof(m_nLimitsReserved));

  m_nInputChannels = channelGen.m_nInputChannels;
  m_nOutputChannels = channelGen.m_nOutputChannels;
  m_nTempChannels = channelGen.m_nTempChannels;

  m_pCmmEnvVarLookup = channelGen.m_pCmmEnvVarLookup;

  m_nSubElem = channelGen.m_nSubElem;
  m_bNeedTempReset = channelGen.m_bNeedTempReset;

  m_pCmmEnvVarLookup = channelGen.m_pCmmEnvVarLookup;

  icCalculatorFuncPtr ptr = channelGen.m_calcFunc;

  // NewCopy() keeps the source's calculator pointer, which the function uses
  // to look up its sub-elements.  Point it at this copy, which owns its own
  // copies of them; channelGen may be destroyed first (#2751).
  if (ptr) {
    m_calcFunc = ptr->NewCopy();
    m_calcFunc->SetCalculator(this);
  }
  else
    m_calcFunc = NULL;

  if (channelGen.m_nSubElem) {
    icUInt32Number i;

    // CWE-400/CWE-834: m_nSubElem is a 32-bit count bounded by the shared
    // MAX_CALC_ELEMENTS cap (IccMpeCalc.h) on load, with m_SubElem[] sized to
    // match. A constructor/assignment cannot reject, so clamp the copy loop to
    // that same cap (using the >= boundary shared with the reject paths) so a
    // corrupted count can't drive an unbounded walk.
    icUInt32Number nSub = (m_nSubElem >= MAX_CALC_ELEMENTS) ? MAX_CALC_ELEMENTS : m_nSubElem;

    m_SubElem = (CIccMultiProcessElement**)calloc(m_nSubElem, sizeof(CIccMultiProcessElement*));
    if (m_SubElem) {
      const std::vector<icUInt32Number> first = channelGen.GetFirstPositions();
      for (i=0; i<nSub; i++) {
        if (first[i] != i)
          m_SubElem[i] = m_SubElem[first[i]];
        else if (channelGen.m_SubElem[i]) {
          m_SubElem[i] = channelGen.m_SubElem[i]->NewCopy();
          m_SubElem[i]->SetParentObject(this);
        }
      }
    }
    else {
      m_nSubElem = 0;
      m_SubElem = NULL;
    }
  }
  else {
    m_nSubElem = 0;
    m_SubElem = NULL;
  }
}

/**
 ******************************************************************************
 * Name: &CIccMpeCalculator::operator=
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccMpeCalculator &CIccMpeCalculator::operator=(const CIccMpeCalculator &channelGen)
{
  // SetSize(0,0) below releases the function and sub-elements, which on
  // self-assignment are the ones to copy.
  if (this == &channelGen)
    return *this;

  m_nReserved = channelGen.m_nReserved;

  m_bHasLimits = channelGen.m_bHasLimits;
  m_nMaxStackSize = channelGen.m_nMaxStackSize;
  m_nMaxTempChannels = channelGen.m_nMaxTempChannels;
  m_nMaxOperations = channelGen.m_nMaxOperations;
  memcpy(m_nLimitsReserved, channelGen.m_nLimitsReserved, sizeof(m_nLimitsReserved));

  SetSize(0,0);

  m_nInputChannels= channelGen.m_nInputChannels;
  m_nOutputChannels = channelGen.m_nOutputChannels;

  m_pCmmEnvVarLookup = channelGen.m_pCmmEnvVarLookup;

  m_nTempChannels = channelGen.m_nTempChannels;
  m_bNeedTempReset = channelGen.m_bNeedTempReset;

  icCalculatorFuncPtr ptr = channelGen.m_calcFunc;

  // As in the copy constructor, the copied function must look up its
  // sub-elements in this calculator, not in channelGen.
  if (ptr) {
    m_calcFunc = ptr->NewCopy();
    m_calcFunc->SetCalculator(this);
  }
  else
    m_calcFunc = NULL;

  // m_nSubElem still holds this calculator's old count, zero after the
  // SetSize(0,0) above.  The copy below is sized by it, so take channelGen's.
  m_nSubElem = channelGen.m_nSubElem;

  if (channelGen.m_nSubElem) {
    icUInt32Number i;

    // CWE-400/CWE-834: m_nSubElem is a 32-bit count bounded by the shared
    // MAX_CALC_ELEMENTS cap (IccMpeCalc.h) on load, with m_SubElem[] sized to
    // match. A constructor/assignment cannot reject, so clamp the copy loop to
    // that same cap (using the >= boundary shared with the reject paths) so a
    // corrupted count can't drive an unbounded walk.
    icUInt32Number nSub = (m_nSubElem >= MAX_CALC_ELEMENTS) ? MAX_CALC_ELEMENTS : m_nSubElem;

    m_SubElem = (CIccMultiProcessElement**)calloc(m_nSubElem, sizeof(CIccMultiProcessElement*));
    if (m_SubElem) {
      const std::vector<icUInt32Number> first = channelGen.GetFirstPositions();
      for (i=0; i<nSub; i++) {
        if (first[i] != i)
          m_SubElem[i] = m_SubElem[first[i]];
        else if (channelGen.m_SubElem[i]) {
          m_SubElem[i] = channelGen.m_SubElem[i]->NewCopy();
          m_SubElem[i]->SetParentObject(this);
        }
      }
    }
    else {
      m_nSubElem = 0;
      m_SubElem = NULL;
    }
  }
  else {
    m_nSubElem = 0;
    m_SubElem = NULL;
  }

  return *this;
}

/**
 ******************************************************************************
 * Name: CIccMpeCalculator::~CIccMpeCalculator
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
CIccMpeCalculator::~CIccMpeCalculator()
{
  SetSize(0,0);
}

/**
 ******************************************************************************
 * Name: CIccMpeCalculator::SetSize
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
void CIccMpeCalculator::SetSize(icUInt16Number nInputChannels, icUInt16Number nOutputChannels)
{
  delete m_calcFunc;
  m_calcFunc = NULL;

  icUInt32Number i;

  if (m_SubElem) {
    // CWE-400/CWE-834: m_nSubElem is a 32-bit count bounded by the shared
    // MAX_CALC_ELEMENTS cap (IccMpeCalc.h) on load, with m_SubElem[] sized to
    // match. SetSize() cannot reject, so clamp the delete loop to that same cap
    // (>= boundary) so a corrupted count can't drive an unbounded walk.
    icUInt32Number nSub = (m_nSubElem >= MAX_CALC_ELEMENTS) ? MAX_CALC_ELEMENTS : m_nSubElem;
    // Sorting puts the positions that share an element next to each other.
    std::sort(m_SubElem, m_SubElem + nSub, std::less<CIccMultiProcessElement*>());
    for (i=0; i<nSub; i++) {
      if (m_SubElem[i] && (!i || m_SubElem[i] != m_SubElem[i-1])) {
        m_SubElem[i]->SetParentObject(nullptr);
        delete m_SubElem[i];
      }
    }
    free(m_SubElem);
    m_SubElem = NULL;
    m_nSubElem = 0;
  }

  m_nInputChannels = nInputChannels;
  m_nOutputChannels = nOutputChannels;
}

/**
 ******************************************************************************
 * Name: CIccMpeCalculator::SetCalcFunc
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
icFuncParseStatus CIccMpeCalculator::SetCalcFunc(icCalculatorFuncPtr newChannelFunc) 
{
  // Reinstalling the function this element already owns is a no-op.  Releasing
  // it first would leave m_calcFunc dangling for the destructor and for every
  // Begin(), Apply(), Describe() and Validate() that follows.  As with
  // CIccSampledCalculatorCurve::SetCalculator there is no public getter, but
  // m_calcFunc is protected and CIccMpeXmlCalculator and CIccMpeJsonCalculator
  // both derive from this element, so SetCalcFunc(m_calcFunc) is reachable
  // from a subclass.
  if (m_calcFunc == newChannelFunc)
    return icFuncParseNoError;

  delete m_calcFunc;

  m_calcFunc = newChannelFunc;

  // The function looks up its sub-elements through its calculator pointer, so
  // it must be this element's, whichever calculator it was built for (#2751).
  if (m_calcFunc)
    m_calcFunc->SetCalculator(this);

  return icFuncParseNoError;
}

/**
******************************************************************************
* Name: CIccMpeCalculator::SetCalcFunc
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
icFuncParseStatus CIccMpeCalculator::SetCalcFunc(const char *szFuncDef, std::string &sReport)
{
  delete m_calcFunc;
  m_calcFunc = NULL;

  CIccCalculatorFunc *pFunc = new CIccCalculatorFunc(this);
  icFuncParseStatus rv = pFunc->SetFunction(szFuncDef, sReport);
  
  if (rv!=icFuncParseNoError) {
    delete pFunc;
    m_calcFunc = NULL;

    return rv;
  }

  m_calcFunc = pFunc;

  return rv;
}


/**
 ******************************************************************************
 * Name: CIccMpeCalculator::Describe
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
void CIccMpeCalculator::Describe(std::string &sDescription, int nVerboseness)
{
  if (m_calcFunc) {
    const size_t bufSize = 81;
    icChar buf[bufSize];

    snprintf(buf, bufSize, "BEGIN_CALC_ELEMENT %u %u\n", m_nInputChannels, m_nOutputChannels);
    sDescription += buf;

    if (m_bHasLimits) {
      snprintf(buf, bufSize, "CALC_LIMITS stack=%u temp=%u ops=%u\n",
               (unsigned int)m_nMaxStackSize, (unsigned int)m_nMaxTempChannels, (unsigned int)m_nMaxOperations);
      sDescription += buf;
    }

    if (m_nSubElem && m_SubElem) {
      icUInt32Number i;
      // CWE-400/CWE-834: m_nSubElem is a 32-bit count bounded by the shared
      // MAX_CALC_ELEMENTS cap (IccMpeCalc.h) on load, with m_SubElem[] sized to
      // match. Describe() cannot reject, so clamp the describe walk to that same
      // cap (>= boundary) so a corrupted count can't drive an unbounded walk.
      icUInt32Number nSub = (m_nSubElem >= MAX_CALC_ELEMENTS) ? MAX_CALC_ELEMENTS : m_nSubElem;
      const std::vector<icUInt32Number> first = GetFirstPositions();
      for (i=0; i<nSub; i++) {
        snprintf(buf, bufSize, "BEGIN_SUBCALCELEM %u\n", (unsigned int) i);
        sDescription += buf;
        if (first[i] != i) {
          snprintf(buf, bufSize, "Same as SUBCALCELEM %u\n", (unsigned int)first[i]);
          sDescription += buf;
        }
        else if (m_SubElem[i])
          m_SubElem[i]->Describe(sDescription, nVerboseness);
        snprintf(buf, bufSize, "END_SUBCALCELEM %u\n\n", (unsigned int) i);
        sDescription += buf;
      }
    }

    if (m_calcFunc) {
      sDescription += "BEGIN_CALC_FUNCTION\n";
      m_calcFunc->Describe(sDescription, nVerboseness);
      sDescription += "END_CALC_FUNCTION\n";
    }

    snprintf(buf, bufSize, "END_CALC_ELEMENT\n");
    sDescription += buf;

  }
}

typedef std::map<icUInt32Number, CIccCalculatorFunc*> icChannelFuncOffsetMap;
typedef std::map<CIccCalculatorFunc*, icPositionNumber> icChannelFuncPtrMap;

static bool icGetWritePosition(int64_t base, int64_t start, int64_t end, icPositionNumber &position)
{
  const int64_t maxU32 = 0xffffffffLL;

  if (base < 0 || start < base || end < start)
    return false;
  if (start - base > maxU32 || end - start > maxU32)
    return false;

  position.offset = (icUInt32Number)(start - base);
  position.size = (icUInt32Number)(end - start);
  return true;
}

static thread_local bool s_bCalcReadBudget = false;
static thread_local icUInt64Number s_nCalcReadLeft = 0;

CIccCalcReadBudget::CIccCalcReadBudget(icUInt32Number nSize) : m_bOutermost(!s_bCalcReadBudget)
{
  if (m_bOutermost) {
    s_bCalcReadBudget = true;
    s_nCalcReadLeft = (icUInt64Number)nSize * MAX_CALC_READ_FACTOR + 4 * 1024 * 1024;
  }
}

CIccCalcReadBudget::~CIccCalcReadBudget()
{
  if (m_bOutermost)
    s_bCalcReadBudget = false;
}

bool CIccCalcReadBudget::Charge(icUInt64Number nBytes)
{
  if (!s_bCalcReadBudget)
    return true;
  if (nBytes > s_nCalcReadLeft)
    return false;
  s_nCalcReadLeft -= nBytes;
  return true;
}

icUInt64Number CIccCalcReadBudget::GetLeft()
{
  return s_bCalcReadBudget ? s_nCalcReadLeft : 0;
}

/**
 ******************************************************************************
 * Name: CIccMpeCalculator::Read
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
bool CIccMpeCalculator::Read(icUInt32Number size, CIccIO *pIO)
{
  // A sub-element can be a calculator, directly or inside another element, and
  // each level recurses through here.
  static thread_local int s_nReadDepth = 0;
  struct DepthGuard {
    DepthGuard() { ++s_nReadDepth; }
    ~DepthGuard() { --s_nReadDepth; }
  } depthGuard;
  if (s_nReadDepth > MAX_CALC_ELEMENT_NESTING)
    return false;

  // The tag reader makes one for the whole tag. This is for a calculator read alone.
  // Each calculator charges its own size, however the reader came to it.
  CIccCalcReadBudget budget(size);
  if (!CIccCalcReadBudget::Charge(size))
    return false;

  icElemTypeSignature sig;

  size_t startPos = pIO->Tell();
  
  size_t headerSize = sizeof(icTagTypeSignature) + // typeSig
    sizeof(icUInt32Number) +    // reserved
    sizeof(icUInt16Number) +    // inputChannels
    sizeof(icUInt16Number) +    // outputChannels
    sizeof(icUInt32Number) +    // SubElement count
    sizeof(icPositionNumber);   // at least one icPositionNumber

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

  SetSize(nInputChannels, nOutputChannels);

  icUInt32Number nSubElem;

  if (!pIO->Read32(&nSubElem))
    return false;

  // CWE-400/CWE-834: nSubElem is a 32-bit count read straight from the profile
  // with no ICC.2-imposed maximum. Reject counts at or above the shared
  // MAX_CALC_ELEMENTS cap (IccMpeCalc.h) before sizing m_SubElem[], so a corrupt
  // or hostile count cannot force an unbounded allocation. This is the
  // authoritative load-time gate the copy/describe/validate clamps rely on.
  // ">= reject": a valid count is strictly less than the cap.
  if (nSubElem >= MAX_CALC_ELEMENTS)
    return false;

  icUInt32Number nPos = nSubElem + 1;

  if (headerSize + (icUInt64Number)nPos*sizeof(icPositionNumber) > size) {
    return false;
  }

  icPositionNumber *pos, *posvals = (icPositionNumber*)malloc(nPos*sizeof(icPositionNumber));
  if (!posvals) {
    return false;
  }

  icUInt32Number n = nPos * (sizeof(icPositionNumber)/sizeof(icUInt32Number));
  if (pIO->Read32(posvals, n)!=n) {
    free(posvals);
    return false;
  }

  // ICC.2:2023 Table 85b: an optional calculatorLimits block follows the positions
  // directly, and is told apart from element data by its 'clmt' signature.  The
  // positions locate everything else, so without this the block was skipped and
  // lost on Write().
  m_bHasLimits = false;
  m_nMaxStackSize = m_nMaxTempChannels = m_nMaxOperations = 0;
  memset(m_nLimitsReserved, 0, sizeof(m_nLimitsReserved));

  icUInt64Number nLimitsPos = (icUInt64Number)(headerSize - sizeof(icPositionNumber)) +
                              (icUInt64Number)nPos*sizeof(icPositionNumber);
  if (nLimitsPos + sizeof(icUInt32Number) <= size) {
    icUInt32Number limitsSig = 0;
    if (!pIO->Read32(&limitsSig)) {
      free(posvals);
      return false;
    }
    if (limitsSig == icSigCalcLimits) {
      if (nLimitsPos + icCalcLimitsSize > size ||
          !pIO->Read32(&m_nLimitsReserved[0]) ||
          !pIO->Read32(&m_nMaxStackSize) ||
          !pIO->Read32(&m_nMaxTempChannels) ||
          !pIO->Read32(&m_nMaxOperations) ||
          pIO->Read32(&m_nLimitsReserved[1], 2) != 2) {
        free(posvals);
        return false;
      }
      m_bHasLimits = true;
    }
  }

  pos = &posvals[1];
  if (nSubElem) {
    icElemTypeSignature elemSig;

    SetSubElem(nSubElem-1, NULL); //Initialize array

    // Positions with the same data share one element. Each still charges what the
    // first one did, since a conversion to text walks every position.
    struct Shared { CIccMultiProcessElement *pElem; icUInt64Number nCharge, nWork; };
    std::map<std::pair<icUInt32Number, icUInt32Number>, Shared> shared;
    icUInt64Number nElemBytes = posvals[0].size; // the main function

    for (n=0; n<nSubElem; n++) {
      // No, you may not make circular references in the tag,
      // reference back into the tag header,
      // or try to load more data than we have available.
      if ( (pos->offset < headerSize) || (pos->size > size) || (pos->offset > size - pos->size) ) {
        free(posvals);
        return false;
      }

      const auto key = std::make_pair((icUInt32Number)pos->offset, (icUInt32Number)pos->size);
      const auto same = shared.find(key);
      if (same != shared.end()) {
        if (!CIccCalcReadBudget::Charge(same->second.nCharge)) {
          free(posvals);
          return false;
        }
        CIccTagReadBudget::AddWork(same->second.nWork);
        SetSubElem(n, same->second.pElem);
        pos++;
        continue;
      }
      const icUInt64Number nLeft = CIccCalcReadBudget::GetLeft();
      const icUInt64Number nWork = CIccTagReadBudget::GetWork();

      pIO->Seek(startPos + pos->offset, icSeekSet);

      if (!pIO->Read32(&elemSig)) {
        free(posvals);
        return false;
      }

      // Only a calculator multiplies the work of the next level, and it charges for
      // itself. Let the rest share data freely, up to 64 times as much. Elements that
      // overlap without being the same are read and kept apart, so count all of what
      // goes beyond the size of this calculator, also toward the limit of the profile.
      nElemBytes += pos->size;
      if ((nElemBytes > size && !CIccTagReadBudget::Charge(pos->size)) ||
          (elemSig != icSigCalculatorElemType &&
           !CIccCalcReadBudget::Charge(nElemBytes > size ? pos->size : pos->size / 64))) {
        free(posvals);
        return false;
      }

      CIccMultiProcessElement *pElem = CIccMultiProcessElement::Create(elemSig);
      if (!pElem) {
        free(posvals);
        return false;
      }

      pIO->Seek(startPos + pos->offset, icSeekSet);
      if (!pElem->Read(pos->size, pIO)) {
        delete pElem;
        free(posvals);
        return false;
      }
      SetSubElem((icUInt16Number)n, pElem);
      shared[key] = { pElem, nLeft - CIccCalcReadBudget::GetLeft(),
                      CIccTagReadBudget::GetWork() - nWork + CIccTagReadBudget::Work(pos->size) };
      pos++;
    }
  }  

  m_calcFunc = new (std::nothrow) CIccCalculatorFunc(this);
  pos = posvals;
  
  // overreading, references into the header, or not having a calc func would be bad
  if ( !m_calcFunc || (pos->offset < headerSize) || (pos->size > size) || (pos->offset > size - pos->size) ) {
    free(posvals);
    return false;
  }

  pIO->Seek(startPos + pos->offset, icSeekSet);

  if (!m_calcFunc->Read(pos->size, pIO)) {
    free(posvals);
    return false;
  }
  
  free(posvals);

  pIO->Seek(startPos + size, icSeekSet);

  return true;
}

/**
 ******************************************************************************
 * Name: CIccMpeCalculator::Write
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
bool CIccMpeCalculator::Write(CIccIO *pIO)
{
  // What Read() will charge to its budget for the calculators written so far, and
  // how deep this one is in others.
  static thread_local icUInt64Number s_nCharge = 0;
  static thread_local icUInt32Number s_nWriteDepth = 0;
  struct DepthGuard {
    DepthGuard() { ++s_nWriteDepth; }
    ~DepthGuard() { --s_nWriteDepth; }
  } depthGuard;
  const icUInt64Number nStartCharge = s_nCharge;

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

  if (!pIO->Write16(&m_nOutputChannels))
    return false;

  // CWE-400/CWE-834: m_nSubElem is bounded by the shared MAX_CALC_ELEMENTS cap
  // (IccMpeCalc.h) on load; reject anything at or above it before serialising the
  // count so a corrupted value can't be written or drive the unbounded
  // sub-element write loop below. ">= reject" matches the load-time gate (a valid
  // count is strictly less than the cap).
  if (m_nSubElem >= MAX_CALC_ELEMENTS)
    return false;

  if (!pIO->Write32(&m_nSubElem))
    return false;

  icUInt32Number nPos = m_nSubElem + 1;

  icPositionNumber *pos, *posvals = (icPositionNumber*)calloc(nPos, sizeof(icPositionNumber));
  if (!posvals) {
    return false;
  }
  int64_t nPositionStart = pIO->Tell();
  if (nPositionStart < elemStart) {
    free(posvals);
    return false;
  }

  size_t n, np = nPos * (sizeof(icPositionNumber)/sizeof(icUInt32Number));
  if (pIO->Write32(posvals, np)!=np) {
    free(posvals);
    return false;
  }

  if (m_bHasLimits) {
    icUInt32Number limitsSig = icSigCalcLimits;
    if (!pIO->Write32(&limitsSig) ||
        !pIO->Write32(&m_nLimitsReserved[0]) ||
        !pIO->Write32(&m_nMaxStackSize) ||
        !pIO->Write32(&m_nMaxTempChannels) ||
        !pIO->Write32(&m_nMaxOperations) ||
        pIO->Write32(&m_nLimitsReserved[1], 2) != 2) {
      free(posvals);
      return false;
    }
  }

  if (m_calcFunc) {
    int64_t start = pIO->Tell();
    if (start < elemStart) {
      free(posvals);
      return false;
    }
    if (!m_calcFunc->Write(pIO)) {
      free(posvals);
      return false;
    }
    int64_t end = pIO->Tell();
    if (!icGetWritePosition(elemStart, start, end, posvals[0])) {
      free(posvals);
      return false;
    }
    if (!pIO->Align32()) {
      free(posvals);
      return false;
    }
  }

  pos = &posvals[1];

  if (m_nSubElem) {
    // CWE-400/834: m_nSubElem is bounded by MAX_CALC_ELEMENTS at Read() and
    // m_SubElem[] is sized to it; mirror that bound here so the walk is finite.
    const std::vector<icUInt32Number> first = GetFirstPositions();

    // Positions with one element share its data. Read() allows MAX_CALC_READ_FACTOR
    // times the size of the tag, so when the data written so far does not cover another
    // repeat, write a new copy. Each level of nesting leaves 65/64 of its size for the
    // level above: its own charge, and that of an element between them, such as a curve set.
    const icUInt32Number nUsed = s_nWriteDepth * 64 + (s_nWriteDepth - 1);
    const icUInt64Number nFactor = nUsed < MAX_CALC_READ_FACTOR * 64 ? MAX_CALC_READ_FACTOR * 64 - nUsed : 0;
    struct Written { icPositionNumber position; icUInt64Number nCharge; };
    std::map<icUInt32Number, Written> written;

    for(n=0; n<m_nSubElem && n<MAX_CALC_ELEMENTS; n++) {
      const auto last = written.find(first[n]);
      if (last != written.end()) {
        int64_t end = pIO->Tell();
        if (end < elemStart) {
          free(posvals);
          return false;
        }
        if (s_nCharge - nStartCharge + last->second.nCharge <= (icUInt64Number)(end - elemStart) * nFactor / 64) {
          s_nCharge += last->second.nCharge;
          *pos++ = last->second.position;
          continue;
        }
      }
      if (m_SubElem[n]) {
        const icUInt64Number nElemCharge = s_nCharge;
        int64_t start = pIO->Tell();
        if (start < elemStart) {
          free(posvals);
          return false;
        }
        if (!m_SubElem[n]->Write(pIO)) {
          free(posvals);
          return false;
        }
        int64_t end = pIO->Tell();
        if (!icGetWritePosition(elemStart, start, end, *pos)) {
          free(posvals);
          return false;
        }
        if (m_SubElem[n]->GetType() != icSigCalculatorElemType)
          s_nCharge += pos->size / 64;
        written[first[n]] = { *pos, s_nCharge - nElemCharge };
        if (!pIO->Align32()) {
          free(posvals);
          return false;
        }
      }
      pos++;
    }
  }
  int64_t endPos = pIO->Tell();
  if (endPos < nPositionStart) {
    free(posvals);
    return false;
  }

  if (pIO->Seek(nPositionStart, icSeekSet)<0) {
    free(posvals);
    return false;
  }

  if (pIO->Write32(posvals, np)!=np) {
    free(posvals);
    return false;
  }
  free(posvals);

  if (pIO->Seek(endPos, icSeekSet)<0)
    return false;

  s_nCharge += (icUInt64Number)(endPos - elemStart);
  return true;
}

/**
 ******************************************************************************
 * Name: CIccMpeCalculator::Begin
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
bool CIccMpeCalculator::Begin(icElemInterp nInterp, CIccTagMultiProcessElement *pMPE)
{
  if (!m_calcFunc)
    return false;

  m_nTempChannels = m_calcFunc->GetMaxTemp()+1;

  m_pCmmEnvVarLookup = pMPE->GetCmmEnvLookup();

  if (m_nTempChannels>65536)
    return false;

  if (m_nTempChannels) {
    icUInt8Number *tempUsage = (icUInt8Number *)calloc(m_nTempChannels, sizeof(icUInt8Number));
    if (tempUsage) {
      m_bNeedTempReset = m_calcFunc->NeedTempReset(tempUsage, m_nTempChannels);
      free(tempUsage);
    }
    else
      m_bNeedTempReset = true;
  }
  else {
    m_bNeedTempReset = false;
  }

  if (!m_calcFunc->Begin(this, pMPE))
    return false;

  // CWE-400/CWE-834: the walk below calls Begin() on each of the m_nSubElem
  // sub-elements held in m_SubElem[]. CIccMpeCalculator::Read() rejects any
  // m_nSubElem >= MAX_CALC_ELEMENTS and sizes m_SubElem[] to the accepted count,
  // so on a valid element the walk never exceeds the allocation; reject that same
  // bound here so a corrupted count can't drive an unbounded begin walk.
  if (m_nSubElem >= MAX_CALC_ELEMENTS)
    return false;

  icUInt32Number n;
  // The >= MAX_CALC_ELEMENTS reject above already bounds m_nSubElem, but mirror
  // the cap in the loop condition too so the walk is provably finite to analysis.
  const std::vector<icUInt32Number> first = GetFirstPositions();
  for (n=0; n<m_nSubElem && n<MAX_CALC_ELEMENTS; n++) {
    if (first[n] == n && m_SubElem[n] && !m_SubElem[n]->Begin(nInterp, pMPE))
      return false;
  }

  return true;
}

// Apply() looks through the segments of a curve in order.
static icUInt64Number icGetCurveApplyCost(const CIccCurveSetCurve *pCurve)
{
  const CIccSegmentedCurve *pSegmented = dynamic_cast<const CIccSegmentedCurve*>(pCurve);
  return pSegmented ? pSegmented->GetNumSegments() : 0;
}

static icUInt64Number icGetCurveBeginCost(const CIccCurveSetCurve *pCurve)
{
  const CIccSampledCalculatorCurve *pSampled = dynamic_cast<const CIccSampledCalculatorCurve*>(pCurve);
  CIccMpeCalculator *pCalc = pSampled ? pSampled->GetCalculator() : NULL;
  if (!pCalc)
    return 0;

  const icUInt64Number nCost = pCalc->GetApplyCost();
  if (nCost > MAX_CALC_APPLY_COST)
    return (icUInt64Number)MAX_CALC_BEGIN_COST + 1;

  const icUInt32Number nSize = const_cast<CIccSampledCalculatorCurve*>(pSampled)->GetRecommendedSize();
  return nCost * (nSize < ICC_MAXCALCCURVESIZE ? nSize : ICC_MAXCALCCURVESIZE) + pCalc->GetBeginCost();
}

/**
 ******************************************************************************
 * Name: icGetMpeBeginCost
 *
 * Purpose: Estimate the work Begin() takes to build the tables of the calculator
 *  curves in one element.
 *
 * Return: the cost, or MAX_CALC_BEGIN_COST + 1 if it is higher.
 ******************************************************************************/
icUInt32Number icGetMpeBeginCost(CIccMultiProcessElement *pElem)
{
  icUInt64Number nCost = 0;

  if (!pElem)
    return 0;

  if (pElem->GetType() == icSigCalculatorElemType) {
    CIccMpeCalculator *pCalc = dynamic_cast<CIccMpeCalculator*>(pElem);
    nCost = pCalc ? pCalc->GetBeginCost() : 0;
  }
  else if (pElem->GetType() == icSigCurveSetElemType) {
    CIccMpeCurveSet *pSet = dynamic_cast<CIccMpeCurveSet*>(pElem);
    // Begin() builds a curve that several channels share only once.
    std::set<CIccCurveSetCurve*> curves;
    for (int i=0; pSet && i<pSet->NumInputChannels() && nCost <= MAX_CALC_BEGIN_COST; i++) {
      if (curves.insert(pSet->GetCurve(i)).second)
        nCost += icGetCurveBeginCost(pSet->GetCurve(i));
    }
  }
  else if (pElem->GetType() == icSigToneMapElemType) {
    CIccMpeToneMap *pMap = dynamic_cast<CIccMpeToneMap*>(pElem);
    nCost = pMap ? icGetCurveBeginCost(pMap->GetLumCurve()) : 0;
  }
  return nCost > MAX_CALC_BEGIN_COST ? MAX_CALC_BEGIN_COST + 1 : (icUInt32Number)nCost;
}

/**
 ******************************************************************************
 * Name: icGetMpeApplyCost
 *
 * Purpose: Estimate the work of applying one element to one colour.
 *
 * Return: the cost, or MAX_CALC_APPLY_COST + 1 if it is higher.
 ******************************************************************************/
icUInt32Number icGetMpeApplyCost(CIccMultiProcessElement *pElem)
{
  if (!pElem)
    return 0;

  const icUInt64Number nIn = pElem->NumInputChannels();
  const icUInt64Number nOut = pElem->NumOutputChannels();
  icUInt64Number nCost = nIn + nOut;

  switch (pElem->GetType()) {
    case icSigCalculatorElemType:
      {
        CIccMpeCalculator *pCalc = dynamic_cast<CIccMpeCalculator*>(pElem);
        if (pCalc)
          nCost = pCalc->GetApplyCost();
      }
      break;

    // Interpolation visits two nodes for each input.
    case icSigCLutElemType:
    case icSigExtCLutElemType:
    case icSigEmissionCLUTElemType:
    case icSigReflectanceCLUTElemType:
      nCost += nOut << (nIn < 26 ? nIn : 26);
      break;

    case icSigMatrixElemType:
    case icSigEmissionMatrixElemType:
    case icSigInvEmissionMatrixElemType:
    case icSigEmissionObserverElemType:
    case icSigReflectanceObserverElemType:
      nCost += nIn * nOut;
      break;

    case icSigCurveSetElemType:
      {
        CIccMpeCurveSet *pSet = dynamic_cast<CIccMpeCurveSet*>(pElem);
        for (int i=0; pSet && i<pSet->NumInputChannels() && nCost <= MAX_CALC_APPLY_COST; i++)
          nCost += icGetCurveApplyCost(pSet->GetCurve(i));
      }
      break;

    case icSigToneMapElemType:
      {
        CIccMpeToneMap *pMap = dynamic_cast<CIccMpeToneMap*>(pElem);
        if (pMap)
          nCost += icGetCurveApplyCost(pMap->GetLumCurve());
      }
      break;

    default:
      break;
  }
  return nCost > MAX_CALC_APPLY_COST ? MAX_CALC_APPLY_COST + 1 : (icUInt32Number)nCost;
}

/**
 ******************************************************************************
 * Name: CIccCalculatorFunc::GetApplyCost
 *
 * Purpose: Add up the work of every operation in this function.
 *
 * Args:
 *  pCalc = the calculator this function belongs to
 *  cost = the cost of one call of each of its sub-elements
 *
 * Return: the sum, or MAX_CALC_APPLY_COST + 1 if it is higher. Both sides of an
 *  if count.
 ******************************************************************************/
icUInt32Number CIccCalculatorFunc::GetApplyCost(CIccMpeCalculator *pCalc, const std::vector<icUInt32Number> &cost) const
{
  icUInt64Number nCost = 0;

  for (icUInt32Number i=0; i<m_nOps && i<MAX_CALC_ELEMENTS && nCost<=MAX_CALC_APPLY_COST; i++) {
    SIccCalcOp op = m_Op[i];
    nCost += (icUInt64Number)1 + op.ArgsUsed(pCalc) + op.ArgsPushed(pCalc);

    switch (op.sig) {
      case icSigApplyCurvesOp:
      case icSigApplyMatrixOp:
      case icSigApplyCLutOp:
      case icSigApplyTintOp:
      case icSigApplyToJabOp:
      case icSigApplyFromJabOp:
      case icSigApplyCalcOp:
      case icSigApplyElemOp:
        if (op.data.select.v1 < cost.size())
          nCost += cost[op.data.select.v1];
        break;
      default:
        break;
    }
  }
  return nCost > MAX_CALC_APPLY_COST ? MAX_CALC_APPLY_COST + 1 : (icUInt32Number)nCost;
}

/**
 ******************************************************************************
 * Name: CIccMpeCalculator::GetBeginCost
 *
 * Purpose: Add up icGetMpeBeginCost() over the sub-elements, which Begin() starts
 *  once each.
 ******************************************************************************/
icUInt32Number CIccMpeCalculator::GetBeginCost()
{
  icUInt64Number nCost = 0;

  const std::vector<icUInt32Number> first = GetFirstPositions();
  for (icUInt32Number i=0; i<first.size() && nCost <= MAX_CALC_BEGIN_COST; i++) {
    if (first[i] == i)
      nCost += icGetMpeBeginCost(m_SubElem[i]);
  }
  return nCost > MAX_CALC_BEGIN_COST ? MAX_CALC_BEGIN_COST + 1 : (icUInt32Number)nCost;
}

/**
 ******************************************************************************
 * Name: icGetMpeApplyTemps
 *
 * Purpose: Count the temporary channels GetNewApply() reserves for one element.
 *
 * Return: the count, or MAX_CALC_APPLY_TEMPS + 1 if it is higher.
 ******************************************************************************/
icUInt32Number icGetMpeApplyTemps(CIccMultiProcessElement *pElem)
{
  CIccMpeCalculator *pCalc = dynamic_cast<CIccMpeCalculator*>(pElem);
  return pCalc ? pCalc->GetApplyTemps() : 0;
}

/**
 ******************************************************************************
 * Name: CIccMpeCalculator::GetFirstPositions
 *
 * Purpose: Find the sub-elements that several positions share.
 *
 * Return: for each position, the first one that holds the same element, which is
 *  the position itself if no earlier one does.
 ******************************************************************************/
std::vector<icUInt32Number> CIccMpeCalculator::GetFirstPositions() const
{
  std::vector<icUInt32Number> first;
  std::map<const CIccMultiProcessElement*, icUInt32Number> seen;

  for (icUInt32Number i=0; m_SubElem && i<m_nSubElem && i<MAX_CALC_ELEMENTS; i++)
    first.push_back(m_SubElem[i] ? seen.emplace(m_SubElem[i], i).first->second : i);
  return first;
}

/**
 ******************************************************************************
 * Name: CIccMpeCalculator::GetApplyTemps
 *
 * Purpose: Count the temporary channels of this calculator and its sub-elements.
 *
 * Return: the count, or MAX_CALC_APPLY_TEMPS + 1 if it is higher.
 ******************************************************************************/
icUInt32Number CIccMpeCalculator::GetApplyTemps()
{
  icUInt64Number nTemps = m_calcFunc ? (icUInt64Number)m_calcFunc->GetMaxTemp() + 1 : 0;

  const std::vector<icUInt32Number> first = GetFirstPositions();
  for (icUInt32Number i=0; i<first.size() && nTemps <= MAX_CALC_APPLY_TEMPS; i++) {
    if (first[i] == i)
      nTemps += icGetMpeApplyTemps(m_SubElem[i]);
  }
  return nTemps > MAX_CALC_APPLY_TEMPS ? MAX_CALC_APPLY_TEMPS + 1 : (icUInt32Number)nTemps;
}

/**
 ******************************************************************************
 * Name: CIccMpeCalculator::GetApplyCost
 *
 * Purpose: Estimate the work that applying one colour can take, at this level
 *  and every level below it.
 *
 * Return: the cost, or MAX_CALC_APPLY_COST + 1 if it is higher.
 ******************************************************************************/
icUInt32Number CIccMpeCalculator::GetApplyCost()
{
  if (!m_calcFunc)
    return 0;

  std::vector<icUInt32Number> cost;
  const std::vector<icUInt32Number> first = GetFirstPositions();
  for (icUInt32Number i=0; i<first.size(); i++)
    cost.push_back(first[i] == i ? icGetMpeApplyCost(m_SubElem[i]) : cost[first[i]]);

  // Each call can clear the temporary channels, which is fast for its size.
  const icUInt64Number nCost = (icUInt64Number)m_calcFunc->GetApplyCost(this, cost) + m_calcFunc->GetMaxTemp()/16;
  return nCost > MAX_CALC_APPLY_COST ? MAX_CALC_APPLY_COST + 1 : (icUInt32Number)nCost;
}

/**
******************************************************************************
* Name: CIccMpeCalculator::Begin
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
CIccApplyMpe *CIccMpeCalculator::GetNewApply(CIccApplyTagMpe *pApplyTag)
{
  //CIccApplyTagMpe *pApplyTagEx = (CIccApplyTagMpe*)pApplyTag;

  // CWE-400/CWE-834: this builds the parallel apply object whose loop below clones
  // each of the m_nSubElem sub-elements into pApply->m_SubElem[]. Read() bounds
  // m_nSubElem by MAX_CALC_ELEMENTS and sizes m_SubElem[] to match; reject the
  // same bound up front (before any allocation, so no leak) so a corrupted count
  // can't drive an unbounded clone walk.
  if (m_nSubElem >= MAX_CALC_ELEMENTS)
    return NULL;

  CIccApplyMpeCalculator *pApply = new (std::nothrow) CIccApplyMpeCalculator(this);

  if (!pApply)
    return NULL;

  if (m_nTempChannels) {
    pApply->m_temp = (icFloatNumber*)malloc(m_nTempChannels*sizeof(icFloatNumber));
    if (!pApply->m_temp) {
      delete pApply;
      return NULL;
    }
  }
  pApply->m_stack = new CIccFloatVector;
  pApply->m_scratch = new CIccFloatVector;
  pApply->m_scratch->resize(50);
  pApply->m_pCmmEnvVarLookup = m_pCmmEnvVarLookup;

  icUInt32Number i;

  pApply->m_nSubElem = m_nSubElem;
  if(m_nSubElem) {
    pApply->m_SubElem = (CIccSubCalcApply **)calloc(m_nSubElem, sizeof(CIccSubCalcApply*));
    if (!pApply->m_SubElem) {
      delete pApply;
      return NULL;
    }

    if (m_SubElem) {
      // CWE-400/834: m_nSubElem is bounded by MAX_CALC_ELEMENTS at Read() and
      // m_SubElem[] is sized to it; mirror that bound here so the walk is finite.
      // Operations run one after the other, so the positions that share an element
      // share its apply object too.
      const std::vector<icUInt32Number> first = GetFirstPositions();
      for (i=0; i<m_nSubElem && i<MAX_CALC_ELEMENTS; i++) {
        if (first[i] != i)
          pApply->m_SubElem[i] = pApply->m_SubElem[first[i]];
        else if (m_SubElem[i]) {
          CIccApplyMpe *pSubApply = m_SubElem[i]->GetNewApply(pApplyTag);
          if (!pSubApply) {
            delete pApply;
            return NULL;
          }
          pApply->m_SubElem[i] = new CIccSubCalcApply(pSubApply);
        }
      }
    }
  }
  else {
    m_SubElem=NULL;
  }
  return pApply;
}


/**
 ******************************************************************************
 * Name: CIccMpeCalculator::Apply
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
void CIccMpeCalculator::Apply(CIccApplyMpe *pApply, icFloatNumber *pDestPixel, const icFloatNumber *pSrcPixel) const
{
  CIccApplyMpeCalculator *pApplyCalc = (CIccApplyMpeCalculator*)pApply;
  icFloatNumber *pSrcTemp = pApplyCalc->m_temp;
  bool rv;

  pApplyCalc->m_temp = pSrcTemp;
  pApplyCalc->m_input = pSrcPixel;
  pApplyCalc->m_output = pDestPixel;

  if (m_bNeedTempReset) {
    memset(pSrcTemp, 0, m_nTempChannels*sizeof(icFloatNumber));
  }

  if (g_pDebugger) {
    g_pDebugger->BeginApply();
    rv = m_calcFunc->Apply(pApplyCalc);
    if (!rv)
      g_pDebugger->Error("Calc Function Apply Terminated with an error!");

    g_pDebugger->EndApply();
  }
  else {
    (void) m_calcFunc->Apply(pApplyCalc);
  }

  // Many calculators can each need a large stack, but not at the same time.
  pApplyCalc->ReleaseLargeBuffers();
}

/**
 ******************************************************************************
 * Name: CIccMpeCalculator::Validate
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
icValidateStatus CIccMpeCalculator::Validate(std::string sigPath, std::string &sReport, const CIccTagMultiProcessElement* pMPE/*=NULL*/, const CIccProfile *pProfile/*=NULL*/) const
{
  std::string mpeSigPath = sigPath + icGetSigPath(GetType());
  icValidateStatus rv = CIccMultiProcessElement::Validate(sigPath, sReport, pMPE, pProfile);

  icUInt32Number i;

  // CWE-400/CWE-834: the walk below validates each of the m_nSubElem sub-elements
  // in m_SubElem[]. Read() bounds m_nSubElem by MAX_CALC_ELEMENTS and sizes
  // m_SubElem[] to the accepted count; clamp the loop to that same bound (as Read()
  // itself does) so a corrupted count can't drive an unbounded validation walk.
  icUInt32Number nSub = (m_nSubElem > MAX_CALC_ELEMENTS) ? MAX_CALC_ELEMENTS : m_nSubElem;

  const std::vector<icUInt32Number> first = GetFirstPositions();
  if (m_SubElem) {
    for (i=0; i<nSub; i++) {
      if (m_SubElem[i] && first[i] == i)
        rv = icMaxStatus(rv, m_SubElem[i]->Validate(mpeSigPath, sReport, pMPE, pProfile));
    }
  }

  bool empty=false;
  if (m_calcFunc) {
    rv = icMaxStatus(rv, m_calcFunc->Validate(mpeSigPath, sReport, this, pProfile));
  }
  else
    empty = true;

  if (empty) {
    CIccInfo Info;
    std::string sSigPathName = Info.GetSigPathName(sigPath);

    sReport += icMsgValidateCriticalError;
    sReport += sSigPathName;
    sReport += " - Has an Empty Calculator Functions!\n";
    rv = icMaxStatus(rv, icValidateCriticalError);
  }

  if (m_bHasLimits)
    rv = icMaxStatus(rv, ValidateLimits(this, sigPath, sReport));

  return rv;
}

/**
 ******************************************************************************
 * Name: CIccMpeCalculator::GetTotalOps
 *
 * Purpose: Operations in the main function plus those of every sub-calculator,
 *  the count ICC.2 Table 85b's maximum number of operations applies to.
 ******************************************************************************/
icUInt64Number CIccMpeCalculator::GetTotalOps() const
{
  icUInt64Number nOps = m_calcFunc ? m_calcFunc->GetNumOps() : 0;
  icUInt32Number nSub = (m_nSubElem > MAX_CALC_ELEMENTS) ? MAX_CALC_ELEMENTS : m_nSubElem;

  for (icUInt32Number i=0; m_SubElem && i<nSub; i++) {
    const CIccMpeCalculator *pSub = dynamic_cast<const CIccMpeCalculator*>(m_SubElem ? m_SubElem[i] : NULL);
    if (pSub)
      nOps += pSub->GetTotalOps();
  }
  return nOps;
}

/**
 ******************************************************************************
 * Name: CIccMpeCalculator::ValidateLimits
 *
 * Purpose: Check this calculator's main function, and those of its
 *  sub-calculators, against pLimits's calculatorLimits.  ICC.2:2023 11.2.1.1:
 *  the limits "shall be used by main function validity checking" for the data
 *  stack and temporary channels, and "shall also apply to any sub-calculator
 *  elements".  The operation count is the total including sub-elements, so it is
 *  checked once, at the calculator that carries the limits.  A limit of 0 means
 *  no maximum.
 ******************************************************************************/
icValidateStatus CIccMpeCalculator::ValidateLimits(const CIccMpeCalculator *pLimits, const std::string &sigPath,
                                                   std::string &sReport) const
{
  icValidateStatus rv = icValidateOK;
  CIccInfo Info;
  std::string sSigPathName = Info.GetSigPathName(sigPath + icGetSigPath(GetType()));
  const size_t bufSize = 160;
  char buf[bufSize];

  if (pLimits == this) {
    if (m_nLimitsReserved[0] || m_nLimitsReserved[1] || m_nLimitsReserved[2]) {
      sReport += icMsgValidateNonCompliant;
      sReport += sSigPathName;
      sReport += " - calculatorLimits reserved fields must be zero.\n";
      rv = icMaxStatus(rv, icValidateNonCompliant);
    }

    icUInt64Number nOps = GetTotalOps();
    if (m_nMaxOperations && nOps > m_nMaxOperations) {
      snprintf(buf, bufSize, " - Has %llu operations; calculatorLimits allows %u.\n",
               (unsigned long long)nOps, (unsigned int)m_nMaxOperations);
      sReport += icMsgValidateNonCompliant;
      sReport += sSigPathName;
      sReport += buf;
      rv = icMaxStatus(rv, icValidateNonCompliant);
    }
  }

  // A function with invalid operations is already reported by its own Validate(),
  // and the stack analysis, like every other caller of it, expects valid ones.
  std::string sOpsScratch;
  if (m_calcFunc && m_calcFunc->HasValidOperations(sOpsScratch)) {
    if (pLimits->m_nMaxStackSize && pLimits->m_nMaxStackSize < icMaxDataStackSize) {
      // The bound is the only difference between the two checks, so a function that
      // passes without it and fails with it exceeds the limit.  The status itself is
      // not compared: an overflow inside an if, else or select block is returned as
      // an underflow.
      std::string sScratch;
      if (m_calcFunc->DoesStackUnderflowOverflow(sScratch) == icFuncParseNoError &&
          m_calcFunc->DoesStackUnderflowOverflow(sScratch, pLimits->m_nMaxStackSize) != icFuncParseNoError) {
        snprintf(buf, bufSize, " - Main function needs a data stack larger than the calculatorLimits maximum of %u.\n",
                 (unsigned int)pLimits->m_nMaxStackSize);
        sReport += icMsgValidateNonCompliant;
        sReport += sSigPathName;
        sReport += buf;
        rv = icMaxStatus(rv, icValidateNonCompliant);
      }
    }

    icUInt32Number nTemp = m_calcFunc->GetNumTempChannels();
    if (pLimits->m_nMaxTempChannels && nTemp > pLimits->m_nMaxTempChannels) {
      snprintf(buf, bufSize, " - Main function uses %u temporary channels; calculatorLimits allows %u.\n",
               (unsigned int)nTemp, (unsigned int)pLimits->m_nMaxTempChannels);
      sReport += icMsgValidateNonCompliant;
      sReport += sSigPathName;
      sReport += buf;
      rv = icMaxStatus(rv, icValidateNonCompliant);
    }
  }

  icUInt32Number nSub = (m_nSubElem > MAX_CALC_ELEMENTS) ? MAX_CALC_ELEMENTS : m_nSubElem;
  const std::vector<icUInt32Number> first = GetFirstPositions();
  for (icUInt32Number i=0; m_SubElem && i<nSub; i++) {
    const CIccMpeCalculator *pSub = first[i] == i ? dynamic_cast<const CIccMpeCalculator*>(m_SubElem[i]) : NULL;
    if (pSub)
      rv = icMaxStatus(rv, pSub->ValidateLimits(pLimits, sigPath + icGetSigPath(GetType()), sReport));
  }

  return rv;
}


/**
 ******************************************************************************
 * Name: CIccMpeCalculator::IsLateBinding
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
bool CIccMpeCalculator::IsLateBinding() const
{
  icUInt32Number i;

  // CWE-400/CWE-834: the walk below queries each of the m_nSubElem sub-elements in
  // m_SubElem[]. Read() bounds m_nSubElem by MAX_CALC_ELEMENTS and sizes m_SubElem[]
  // to match; reject that same bound so a corrupted count can't drive an unbounded
  // walk (a missing late-binding answer is the safe default).
  if (m_nSubElem >= MAX_CALC_ELEMENTS)
    return false;

  if (m_SubElem) {
    for (i=0; i<m_nSubElem; i++) {
      if (m_SubElem[i] && m_SubElem[i]->IsLateBinding())
        return true;
    }
  }

  return false;
}

/**
 ******************************************************************************
 * Name: CIccMpeCalculator::IsLateBindingReflectance
 * 
 * Purpose: 
 * 
 * Args: 
 * 
 * Return: 
 ******************************************************************************/
bool CIccMpeCalculator::IsLateBindingReflectance() const
{
  // CWE-400/CWE-834: the walk below queries each of the m_nSubElem sub-elements in
  // m_SubElem[]. Read() bounds m_nSubElem by MAX_CALC_ELEMENTS and sizes m_SubElem[]
  // to match; reject that same bound so a corrupted count can't drive an unbounded
  // walk (a missing late-binding answer is the safe default).
  if (m_nSubElem >= MAX_CALC_ELEMENTS)
    return false;

  icUInt32Number i;

  if (m_SubElem) {
    // CWE-400/834: m_nSubElem is bounded by MAX_CALC_ELEMENTS at Read() and
    // m_SubElem[] is sized to it; mirror that bound here so the walk is finite.
    for (i=0; i<m_nSubElem && i<MAX_CALC_ELEMENTS; i++) {
      if (m_SubElem[i] && m_SubElem[i]->IsLateBindingReflectance())
        return true;
    }
  }

  return false;
}


/**
******************************************************************************
* Name: CIccMpeCalculator::GetSubApply
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
CIccMultiProcessElement *CIccMpeCalculator::GetElem(icSigCalcOp opsig, icUInt16Number index)
{
  if (m_SubElem && index<m_nSubElem) {
    CIccMultiProcessElement *pMpe = m_SubElem[index];
    if (!pMpe || opsig==icSigApplyElemOp)
      return pMpe;

    if ((opsig==icSigApplyCurvesOp && pMpe->GetType() != icSigCurveSetElemType) ||
        (opsig==icSigApplyMatrixOp && pMpe->GetType() != icSigMatrixElemType) ||
        (opsig==icSigApplyCLutOp && !(pMpe->GetType() == icSigCLutElemType || pMpe->GetType() == icSigExtCLutElemType)) ||
        (opsig==icSigApplyTintOp && pMpe->GetType() != icSigTintArrayElemType) ||
        (opsig==icSigApplyToJabOp && pMpe->GetType() != icSigXYZToJabElemType) ||
        (opsig==icSigApplyFromJabOp && pMpe->GetType() != icSigJabToXYZElemType) ||
        (opsig==icSigApplyCalcOp && pMpe->GetType() != icSigCalculatorElemType))
      return NULL;

    return pMpe;
  }

  return NULL;
}


/**
******************************************************************************
* Name: CIccMpeCalculator::GetSubApply
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
bool CIccMpeCalculator::SetElem(icUInt32Number idx, CIccMultiProcessElement *pElem, icUInt32Number &count, CIccMultiProcessElement ***pArray)
{
  bool rv = true;

  // CWE-400/CWE-834: idx indexes (and, via idx+1, sizes) the sub-element array.
  // Reject any index at or above the shared MAX_CALC_ELEMENTS cap (IccMpeCalc.h)
  // before the realloc/calloc below, so a hostile index can't force an unbounded
  // allocation.
  if (idx >= MAX_CALC_ELEMENTS)
    return false;

  if (idx + 1 > count) {
    if (*pArray) {
      *pArray = (CIccMultiProcessElement**)icRealloc(*pArray, (idx + 1) * sizeof(CIccMultiProcessElement*));

      if (!(*pArray))
        return false;

      icUInt32Number i;
      for (i = count; i <= idx; i++) {
        (*pArray)[i] = NULL;
      }
    }
    else {
      *pArray = (CIccMultiProcessElement**)calloc(idx + 1, sizeof(CIccMultiProcessElement*));

      if (!(*pArray))
        return false;
    }
    count = idx + 1;
  }
  else if (!(*pArray))
    return false;

  CIccMultiProcessElement *pOld = (*pArray)[idx];
  if (pOld == pElem)
    return rv;

  if (pOld) {
    // Another position can share the old element.
    (*pArray)[idx] = NULL;
    if (std::find(*pArray, *pArray + count, pOld) == *pArray + count) {
      pOld->SetParentObject(nullptr);
      delete pOld;
    }
    rv = false;
  }

  (*pArray)[idx] = pElem;
  if (pElem)
    pElem->SetParentObject(this);

  return rv;
}

/**
******************************************************************************
* Name: CIccMpeCalculator::CIccApplyMpeCalculator
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
CIccApplyMpeCalculator::CIccApplyMpeCalculator(CIccMultiProcessElement *pElem) : CIccApplyMpe(pElem)
{
  m_temp = NULL;

  m_input = NULL;
  m_output = NULL;
  
  m_stack = NULL;
  m_scratch = NULL;

  m_nSubElem = 0;
  m_SubElem = NULL;

}


/**
******************************************************************************
* Name: CIccMpeCalculator::~CIccApplyMpeCalculator
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
CIccApplyMpeCalculator::~CIccApplyMpeCalculator()
{
  delete m_stack;
  delete m_scratch;
  free(m_temp);

  icUInt32Number i;

  if (m_SubElem) {
    // CWE-400/CWE-834: m_nSubElem is bounded by the shared MAX_CALC_ELEMENTS cap
    // (IccMpeCalc.h) in CIccMpeCalculator::Read and m_SubElem[] is allocated to
    // match (see GetNewApply). A destructor cannot reject, so clamp the free loop
    // defensively to that same cap (>= boundary) so a corrupted count can never
    // drive an unbounded walk over the array.
    icUInt32Number nSubElem = m_nSubElem;
    if (nSubElem >= MAX_CALC_ELEMENTS)
      nSubElem = MAX_CALC_ELEMENTS;
    // Sorting puts the positions that share an apply object next to each other.
    std::sort(m_SubElem, m_SubElem + nSubElem, std::less<CIccSubCalcApply*>());
    for (i=0; i<nSubElem; i++) {
      if (!i || m_SubElem[i] != m_SubElem[i-1])
        delete m_SubElem[i];
    }
    free(m_SubElem);
  }
}

/**
******************************************************************************
* Name: CIccApplyMpeCalculator::GetSubApply
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
CIccSubCalcApply *CIccApplyMpeCalculator::GetApply(icUInt16Number index)
{
  if (m_SubElem && index<m_nSubElem)
    return m_SubElem[index];

  return NULL;
}

/**
******************************************************************************
* Name: CIccApplyMpeCalculator::ReleaseLargeBuffers
*
* Purpose: Free the stack and the scratch buffer if they have become large.
******************************************************************************/
void CIccApplyMpeCalculator::ReleaseLargeBuffers()
{
  const size_t nKeep = 4096;

  if (m_stack && m_stack->capacity() > nKeep)
    CIccFloatVector().swap(*m_stack);
  if (m_scratch && m_scratch->capacity() > nKeep)
    CIccFloatVector(50).swap(*m_scratch);
}


/**
******************************************************************************
* Name: CIccApplyMpeCalculator::GetSubApply
* 
* Purpose: 
* 
* Args: 
* 
* Return: 
******************************************************************************/
bool CIccApplyMpeCalculator::GetEnvVar(icSigCmmEnvVar sigEnv, icFloatNumber &val)
{
  if (!m_pCmmEnvVarLookup) {
    val = 0;
    return false;
  }
  return m_pCmmEnvVarLookup->GetEnvVar(sigEnv, val);
}
