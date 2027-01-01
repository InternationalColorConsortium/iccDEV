/** @file
File:       IccMpeCalc.h

Contains:   Header for implementation of Channel Calculator element
            and supporting classes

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
// -Jan 30, 2005 
//  Initial CIccMpeent prototype development
// -June 16, 2006
//  CIccCalculatorElement prototype development
//
//////////////////////////////////////////////////////////////////////

#ifndef _ICCMPECALC_H
#define _ICCMPECALC_H

#include "IccTagMPE.h"
#include "IccSolve.h"
#include <vector>

//CIccFloatTag support
#ifdef USEICCDEVNAMESPACE
namespace iccDEV {
#endif

//Declare forward references
class CIccMpeCurveSet;
class CIccMpeMatrix;
class CIccMpeCLUT;
class ICCPROFLIB_API CIccMpeCalculator;
class ICCPROFLIB_API CIccApplyMpeCalculator;
class IIccOpDef;

#define icMaxDataStackSize 65535

/** ICC.2:2023 Table 85b calculatorLimits block: its signature, and its size in bytes. */
#define icSigCalcLimits   0x636C6D74  /* 'clmt' */
#define icCalcLimitsSize  28

// Defensive upper bound on the number of elements parsed from a calc-based
// multiProcessElement. ICC.2 stores every one of these as a 32-bit count with
// NO maximum imposed by the specification: the calculator sub-element count
// (m_nSubElem) and operation count (m_nOps) inside a calcElement, plus the
// processing-element count (m_nProcElements) of a multiProcessElementType tag.
// This cap exists solely to bound memory and loop iteration against corrupt or
// hostile counts; it is an arbitrary round 2^16 ceiling (orders of magnitude
// larger than any real-world profile) and is deliberately NOT derived from any
// field width. It is applied uniformly as a ">= reject": a valid count is
// strictly less than MAX_CALC_ELEMENTS (i.e. at most 65535). Centralised here
// so every load, copy, serialise, describe and validate path shares one value
// and one boundary. NB: this is the element-COUNT cap and is distinct from the
// temporary-variable memory size (icMaxDataStackSize + 1 = 65536 slots) used by
// the calc variable-addressing checks, which happens to share the same number.
#define MAX_CALC_ELEMENTS 65536

// Most levels of if/else/select blocks a calculator function may nest when it is
// read or parsed. Reading, describing and checking a function recurse once per
// level. ApplySequence has its own, lower limit, so no function that can be
// applied in full is refused here.
#define MAX_CALC_BLOCK_NESTING 256

// Most calculator elements that may nest as sub-elements. The XML and JSON
// readers stop at the same depth.
#define MAX_CALC_ELEMENT_NESTING 32

// Times the size of a tag its calculators may read. Each level of nesting reads up to
// the whole size, and an element between two levels, such as a curve set, a 64th of
// it, so MAX_CALC_ELEMENT_NESTING levels without any shared data need 32.5.
#define MAX_CALC_READ_FACTOR (MAX_CALC_ELEMENT_NESTING + 1)

// Most work applying the elements of one tag to one colour may take: one unit for
// each calculator operation, each value it takes or gives, and each CLUT node,
// matrix entry or curve segment used. A calculator can call the next level many
// times, and a tag can list one shared element many times, so a small file could
// need hours.
#define MAX_CALC_APPLY_COST (1u << 26)
icUInt32Number icGetMpeApplyCost(CIccMultiProcessElement *pElem);

// Most work the Begin() calls of one tag may take to build the tables of its
// calculator curves, which apply a calculator once for each sample. This is done
// once, so it may take more than one colour, but no sample may.
#define MAX_CALC_BEGIN_COST (MAX_CALC_APPLY_COST * 16)
icUInt32Number icGetMpeBeginCost(CIccMultiProcessElement *pElem);

// Most temporary channels the calculators of one tag may hold while it is
// applied. Each has its own, up to 65536, that a single operation can ask for.
#define MAX_CALC_APPLY_TEMPS (1u << 24)
icUInt32Number icGetMpeApplyTemps(CIccMultiProcessElement *pElem);

// Bounds the sub-element data calculators read while one of these exists on the
// thread. Positions may share data, so two that name the same calculator at each
// level double the work. Without sharing, each level of nesting reads at most the
// size of the outermost data. One made inside another has no effect.
class CIccCalcReadBudget
{
public:
  explicit CIccCalcReadBudget(icUInt32Number nSize);
  ~CIccCalcReadBudget();

  // false when the data read so far is over the limit; without a budget there is none
  static bool Charge(icUInt64Number nBytes);

  // What is left of the budget, or 0 without one
  static icUInt64Number GetLeft();

private:
  CIccCalcReadBudget(const CIccCalcReadBudget &);
  CIccCalcReadBudget &operator=(const CIccCalcReadBudget &);

  bool m_bOutermost;
};



/************************************************************************
 * Channel Function signature
 ************************************************************************/
typedef enum : uint32_t {
  icSigChannelNullDataOp            = 0x00000000,  /* not valid, used for data range */
  
  icSigChannelFunction              = 0x66756e63,  /* 'func' */
  
  // useful value that is not defined by the spec.
  icSigChannelRangeOp               = 0xffffffff,  /* not valid, used for data range */
} icChannelFuncSignature;


/************************************************************************ 
 * Calculator operator signatures
 ************************************************************************/
typedef enum {
  // useful value that is not defined by the spec.
  icSigNullDataOp                   = 0x00000000, /* not valid, used for data range */

  //ICC.2:2023 Table 102 rows 1 and 2. Neither carries an (S) selector, but they
  //differ in what they touch: 'noop' takes no stack argument and leaves no
  //result, while 'scnt' takes X1...XN and leaves X1...XN N -- it reads the stack
  //depth and pushes it WITHOUT consuming the operands. Both are specified with
  //"S shall be zero"; iccDEV does not enforce that, matching how it already
  //treats the pi/+INF/-INF/NaN rows of the same table (#2086).
  icSigNoOperationOp                = 0x6e6f6f70,  /* 'noop' */
  icSigStackCountOp                 = 0x73636e74,  /* 'scnt' */

  //Floating point constant operation
  icSigDataOp                       = 0x64617461,  /* 'data' */
  icSigPiOp                         = 0x70692020,  /* 'pi  ' */
  icSigPosInfinityOp                = 0x2b494e46,  /* '+INF' */
  icSigNegInfinityOp                = 0x2d494e46,  /* '-INF' */
  icSigNotaNumberOp                 = 0x4e614e20,  /* 'NaN ' */

  //Variable operations
  icSigInputChanOp                  = 0x696e2020,  /* 'in  ' */
  icSigOutputChanOp                 = 0x6f757420,  /* 'out ' */
  icSigTempGetChanOp                = 0x74676574,  /* 'tget' */
  icSigTempPutChanOp                = 0x74707574,  /* 'tput' */
  icSigTempSaveChanOp               = 0x74736176,  /* 'tsav' */

  //Environment variable operation
  icSigEnvVarOp                     = 0x656e7620,  /* 'env ' */

  //Sub-element operations
  icSigApplyCurvesOp                = 0x63757276,  /* 'curv' */
  icSigApplyMatrixOp                = 0x6d747820,  /* 'mtx ' */
  icSigApplyCLutOp                  = 0x636c7574,  /* 'clut' */
  icSigApplyTintOp                  = 0x74696e74,  /* 'tint' */
  icSigApplyToJabOp                 = 0x744a6162,  /* 'tJab' */
  icSigApplyFromJabOp               = 0x664a6162,  /* 'fJab' */
  icSigApplyCalcOp                  = 0x63616c63,  /* 'calc' */
  icSigApplyElemOp                  = 0x656c656d,  /* 'elem' */

  //Stack operations
  icSigCopyOp                       = 0x636f7079,  /* 'copy' */
  icSigRotateLeftOp                 = 0x726f746c,  /* 'rotl' */
  icSigRotateRightOp                = 0x726f7472,  /* 'rotr' */
  icSigPositionDupOp                = 0x706f7364,  /* 'posd' */
  icSigFlipOp                       = 0x666c6970,  /* 'flip' */
  icSigPopOp                        = 0x706f7020,  /* 'pop ' */

  //Variable length operations
  icSigSumOp                        = 0x73756d20,  /* 'sum ' */
  icSigProductOp                    = 0x70726f64,  /* 'prod' */
  icSigMinimumOp                    = 0x6d696e20,  /* 'min ' */
  icSigMaximumOp                    = 0x6d617820,  /* 'max ' */
  icSigAndOp                        = 0x616e6420,  /* 'and ' */
  icSigOrOp                         = 0x6f722020,  /* 'or  ' */

  //Vector Function operations
  icSigNegOp                        = 0x6e656720,  /* 'neg ' */
  icSigAddOp                        = 0x61646420,  /* 'add ' */
  icSigSubtractOp                   = 0x73756220,  /* 'sub ' */
  icSigMultiplyOp                   = 0x6d756c20,  /* 'mul ' */
  icSigDivideOp                     = 0x64697620,  /* 'div ' */
  icSigModulusOp                    = 0x6d6f6420,  /* 'mod ' */
  icSigPowOp                        = 0x706f7720,  /* 'pow ' */
  icSigGammaOp                      = 0x67616d61,  /* 'gama' */
  icSigScalarAddOp                  = 0x73616464,  /* 'sadd' */
  icSigScalarSubtractOp             = 0x73737562,  /* 'ssub' */
  icSigScalarMultiplyOp             = 0x736d756c,  /* 'smul' */
  icSigScalarDivideOp               = 0x73646976,  /* 'sdiv' */
  icSigSquareOp                     = 0x73712020,  /* 'sq  ' */
  icSigSquareRootOp                 = 0x73717274,  /* 'sqrt' */
  icSigCubeOp                       = 0x63622020,  /* 'cb  ' */
  icSigCubeRootOp                   = 0x63627274,  /* 'cbrt' */
  icSigSignOp                       = 0x7369676e,  /* 'sign' */
  icSigAbsoluteValOp                = 0x61627320,  /* 'abs ' */
  icSigFloorOp                      = 0x666c6f72,  /* 'flor' */
  icSigCeilingOp                    = 0x6365696c,  /* 'ceil' */
  icSigTruncateOp                   = 0x74726e63,  /* 'trnc' */
  icSigRoundOp                      = 0x726f6e64,  /* 'rond' */
  icSigExpOp                        = 0x65787020,  /* 'exp ' */
  icSigLogrithmOp                   = 0x6c6f6720,  /* 'log ' */
  icSigNaturalLogOp                 = 0x6c6e2020,  /* 'ln  ' */
  icSigSineOp                       = 0x73696e20,  /* 'sin ' */
  icSigCosineOp                     = 0x636f7320,  /* 'cos ' */
  icSigTangentOp                    = 0x74616e20,  /* 'tan ' */
  icSigArcSineOp                    = 0x6173696e,  /* 'asin' */
  icSigArcCosineOp                  = 0x61636f73,  /* 'acos' */
  icSigArcTangentOp                 = 0x6174616e,  /* 'atan' */
  icSigArcTan2Op                    = 0x61746e32,  /* 'atn2' */
  icSigCartesianToPolarOp           = 0x63746f70,  /* 'ctop' */
  icSigPolarToCartesianOp           = 0x70746f63,  /* 'ptoc' */
  icSigRealNumberOp                 = 0x726e756d,  /* 'rnum' */
  icSigLessThanOp                   = 0x6c742020,  /* 'lt  ' */
  icSigLessThanEqualOp              = 0x6c652020,  /* 'le  ' */
  icSigEqualOp                      = 0x65712020,  /* 'eq  ' */
  icSigNotEqualOp                   = 0x6e657120,  /* 'neq ' */
  icSigNearOp                       = 0x6e656172,  /* 'near' */
  icSigGreaterThanEqualOp           = 0x67652020,  /* 'ge  ' */
  icSigGreaterThanOp                = 0x67742020,  /* 'gt  ' */
  icSigNotOp                        = 0x6e6f7420,  /* 'not ' */
  icSigToLabOp                      = 0x744c6162,  /* 'tLab' */
  icSigToXYZOp                      = 0x7458595a,  /* 'tXYZ' */
  icSigVectorMinimumOp              = 0x766d696e,  /* 'vmin' */
  icSigVectorMaximumOp              = 0x766d6178,  /* 'vmax' */
  icSigVectorAndOp                  = 0x76616e64,  /* 'vand' */
  icSigVectorXorOp                  = 0x76786f72,  /* 'vxor' */
  icSigVectorOrOp                   = 0x766f7220,  /* 'vor ' */

  //Matrix Operations
  icSigSolveOp                      = 0x736f6c76,  /* 'solv' */
  icSigTransposeOp                  = 0x7472616e,  /* 'tran' */

  //Conditional operation
  icSigIfOp                         = 0x69662020,  /* 'if  ' */
  icSigElseOp                       = 0x656c7365,  /* 'else' */

  //Selection operation
  icSigSelectOp                     = 0x73656c20,  /* 'sel ' */
  icSigCaseOp                       = 0x63617365,  /* 'case' */
  icSigDefaultOp                    = 0x64666c74,  /* 'dflt' */

  //Boolean operation
  
  // useful value that is not defined by the spec.
  icSigLastValueRangeOp             = 0xffffffff,    /* not valid, used for data range */
}icSigCalcOp;



/**
****************************************************************************
* Structure: SIccCalcOp
* 
* Purpose: A structure to keep track of channel operations
*****************************************************************************
*/
struct ICCPROFLIB_API SIccCalcOp
{
public:
  icSigCalcOp sig;
  union {
    icFloat32Number num;
    icUInt32Number size;
    struct {
#ifndef ICC_BYTE_ORDER_LITTLE_ENDIAN
      icUInt16Number v1;
      icUInt16Number v2;
#else
      icUInt16Number v2;
      icUInt16Number v1;
#endif
    } select;
  }data;
  icUInt32Number extra;
  IIccOpDef *def;

  void Describe(std::string &desc, int nVerboseness=100);
  
  static bool IsValidOp(icSigCalcOp sig);

  bool IsValidOp(CIccMpeCalculator *pCalc);
  icUInt16Number ArgsUsed(CIccMpeCalculator *pCalc);
  icUInt16Number ArgsPushed(CIccMpeCalculator *pCalc);
};

typedef std::list<SIccCalcOp> CIccCalcOpList;
typedef CIccCalcOpList* CIccCalcOpListPtr;
typedef std::list<CIccCalcOpListPtr> CIccCalcOpListPtrList;

typedef std::vector<icFloatNumber> CIccFloatVector;

/**
****************************************************************************
* Structure: SIccOpState
* 
* Purpose: Keep everything in one place for IIccOpDef Exec
*****************************************************************************
*/
struct SIccOpState
{
  CIccApplyMpeCalculator *pApply;
  CIccFloatVector *pStack;
  CIccFloatVector *pScratch;
  icFloatNumber *temp;
  const icFloatNumber *pixel;
  icFloatNumber *output;
  icUInt32Number idx;
  icUInt32Number nOps;
};

/**
****************************************************************************
* Interface: IIccOpDef
* 
* Purpose: A structure to keep track of channel operations
*****************************************************************************
*/
class ICCPROFLIB_API IIccOpDef
{
public:
  IIccOpDef() {}
  virtual ~IIccOpDef() {}

  virtual int ArgsPushed(CIccMpeCalculator *pCalc, SIccCalcOp &op) { return op.ArgsPushed(pCalc);}
  virtual int ArgsUsed(CIccMpeCalculator *pCalc, SIccCalcOp &op) { return op.ArgsUsed(pCalc);}

  virtual void Describe(SIccCalcOp &op, std::string &desc, int nVerboseness) {op.Describe(desc, nVerboseness);}

  virtual bool IsValid(CIccMpeCalculator *pCalc, SIccCalcOp &op) { return op.IsValidOp(pCalc); }

  virtual bool Exec(SIccCalcOp * /*op*/, SIccOpState & /*s*/) {return false;}
};


typedef enum {
  icFuncParseNoError=0,
  icFuncParseSyntaxError,
  icFuncParseInvalidOperation,
  icFuncParseStackUnderflow,
  icFuncParseStackOverflow,
  icFuncParseInvalidChannel,
  icFuncParseEmptyFunction,
} icFuncParseStatus;

#define icSigBeginBlockOp ((icSigCalcOp)0x7b202020)
#define icSigEndBlockOp  ((icSigCalcOp)0x7d202020)
#define icSigBadOp ((icSigCalcOp)0)

class ICCPROFLIB_API CIccFuncTokenizer
{
public:
  CIccFuncTokenizer(const char *szText, bool bAllowReferences = false);
  virtual ~CIccFuncTokenizer();
  
  bool GetNext(bool bForceNoRefs = false);
  const char *GetPos() { return m_text; }
  void SetPos(const char *szText) { m_text = szText; }
  
  icSigCalcOp GetSig();
  bool GetIndex(icUInt16Number &v1, icUInt16Number &v2, icUInt16Number initV1=0, icUInt16Number initV2=0);
  icFloat32Number GetValue();
  bool GetEnvSig(icSigCmmEnvVar &envSig);

  //The following are used by XML variable and macro parsing
  std::string GetName() const;
  std::string GetReference() const;

  std::string &GetLast() { return *m_token; }

protected:
  bool IsWhiteSpace();
  bool IsComment();
  void SkipComment();

  const char *m_text;
  std::string *m_token;

  bool m_bUseRefs;
};

class ICCPROFLIB_API CIccApplyMpeCalculator;

/**
****************************************************************************
* Class: CIccCalculatorFunc
* 
* Purpose: The Calculator function sequence
*****************************************************************************
*/
class ICCPROFLIB_API CIccCalculatorFunc
{
public:
  CIccCalculatorFunc(CIccMpeCalculator *pCalc);
  CIccCalculatorFunc(const CIccCalculatorFunc &ICF);
  CIccCalculatorFunc &operator=(const CIccCalculatorFunc &ICF);
  virtual CIccCalculatorFunc *NewCopy() const { return new CIccCalculatorFunc(*this);}
  virtual ~CIccCalculatorFunc();

  void SetCalculator(CIccMpeCalculator *pCalc) { m_pCalc = pCalc; }

  virtual icChannelFuncSignature GetType() const { return icSigChannelFunction; }
  virtual const icChar *GetClassName() const { return "CIccChannelFunction"; }

  virtual void Describe(std::string &sDescription, int nVerboseness=0, int nBlanks=0);

  virtual bool Read(icUInt32Number size, CIccIO *pIO);
  virtual bool Write(CIccIO *pIO);

  virtual bool Begin(const CIccMpeCalculator *pChannelMux, CIccTagMultiProcessElement *pMPE);
  virtual bool Apply(CIccApplyMpeCalculator *pApply) const;
  virtual icValidateStatus Validate(std::string sigPath, std::string &sReport,
                                    const CIccMpeCalculator* pChannelCalc=NULL, const CIccProfile* pProfile = NULL) const;

  icFuncParseStatus SetFunction(const char *szFuncDef, std::string &sReport);
  icFuncParseStatus SetFunction(CIccCalcOpList &opList, std::string &sReport);

  icUInt32Number GetMaxTemp() const;
  icUInt32Number GetNumTempChannels() const;
  icUInt32Number GetNumOps() const { return m_nOps; }
  int CheckUnderflowOverflow(SIccCalcOp *op, icUInt32Number nOps, int nArgs, bool bCheckUnderflow, std::string &sReport,
                             icUInt32Number nMaxStack = icMaxDataStackSize) const;
  icFuncParseStatus DoesStackUnderflowOverflow(std::string &sReport, icUInt32Number nMaxStack = icMaxDataStackSize) const;
  bool HasValidOperations(std::string &sReport) const;
  bool HasUnsupportedOperations(std::string &sReport, const CIccProfile *pProfile) const;
  bool DoesOverflowInput(icUInt16Number nInputChannels) const;
  bool DoesOverflowOutput(icUInt16Number nOutputChannels) const;
  bool NeedTempReset(icUInt8Number *tempUsage, icUInt32Number nMaxTemp);
  bool SetOpDefs();
  icUInt32Number GetApplyCost(CIccMpeCalculator *pCalc, const std::vector<icUInt32Number> &cost) const;

protected:

  bool InitSelectOps();
  bool InitSelectOp(SIccCalcOp *ops, icUInt32Number nOps);

  bool SequenceNeedTempReset(SIccCalcOp *op, icUInt32Number nOps, std::vector<icUInt64Number> &written,
                             icUInt32Number nMaxTemp);

  void InsertBlanks(std::string &sDescription, int nBlanks);
  void DescribeSequence(std::string &sDescription,
                        icUInt32Number nOps, SIccCalcOp *op, int nBlanks, icUInt32Number nDepth = 0);
  bool ApplySequence(CIccApplyMpeCalculator *pApply, icUInt32Number nOps, SIccCalcOp *op, int nDepth = 0) const;

  const char *ParseFuncDef(const char *szFuncDef, CIccCalcOpList &m_list, std::string &sReport,
                           icUInt32Number nDepth = 0);
  bool BlockNestingWithinLimit() const;

  CIccMpeCalculator *m_pCalc;

  icUInt32Number m_nReserved;

  icUInt32Number m_nOps;
  SIccCalcOp *m_Op;

};

typedef CIccCalculatorFunc* icCalculatorFuncPtr;

class ICCPROFLIB_API CIccSubCalcApply
{
public:
  CIccSubCalcApply(CIccApplyMpe *pApplyMpe) { m_pApply = pApplyMpe; }
  ~CIccSubCalcApply() { delete m_pApply; }

  icUInt16Number NumInputChannels() { return m_pApply->GetElem()->NumInputChannels(); }
  icUInt16Number NumOutputChannels() { return m_pApply->GetElem()->NumOutputChannels(); }

  void Apply(icFloatNumber *pDestPixel, const icFloatNumber *pSrcPixel) { if (m_pApply) m_pApply->Apply(pDestPixel, pSrcPixel); }

protected:
  CIccApplyMpe *m_pApply;
};


/**
****************************************************************************
* Class: CIccMpeCalculator
* 
* Purpose: The Calculator process element
*****************************************************************************
*/
class ICCPROFLIB_API CIccMpeCalculator : public CIccMultiProcessElement
{
public:
  CIccMpeCalculator(icUInt16Number nInputChannels=0, icUInt16Number nOutputChannels=0);
  CIccMpeCalculator(const CIccMpeCalculator &curveSet);
  CIccMpeCalculator &operator=(const CIccMpeCalculator &curveSet);
  virtual CIccMpeCalculator *NewCopy() const { return new CIccMpeCalculator(*this);}
  virtual ~CIccMpeCalculator();

  void Reset() { SetSize(0,0); }
  void SetSize(icUInt16Number nInputChannels, icUInt16Number nOutputChannels);

  icFuncParseStatus SetCalcFunc(icCalculatorFuncPtr newFunc);
  icFuncParseStatus SetCalcFunc(const char *szFuncDef, std::string &sReport);

  icUInt32Number GetApplyCost();
  icUInt32Number GetBeginCost();
  icUInt32Number GetApplyTemps();

  // For each sub-element position, the first one that holds the same element
  std::vector<icUInt32Number> GetFirstPositions() const;

  bool SetSubElem(icUInt32Number idx, CIccMultiProcessElement *pElem) { return SetElem(idx, pElem, m_nSubElem, &m_SubElem); }

  virtual icElemTypeSignature GetType() const { return icSigCalculatorElemType; }
  virtual const icChar *GetClassName() const { return "CIccMpeCalculator"; }

  virtual void Describe(std::string &sDescription, int nVerboseness);

  virtual bool Read(icUInt32Number size, CIccIO *pIO);
  virtual bool Write(CIccIO *pIO);

  virtual bool Begin(icElemInterp nInterp, CIccTagMultiProcessElement *pMPE);
  virtual CIccApplyMpe *GetNewApply(CIccApplyTagMpe *pApplyTag);
  virtual void Apply(CIccApplyMpe *pApply, icFloatNumber *pDestPixel, const icFloatNumber *pSrcPixel) const;
  virtual icValidateStatus Validate(std::string sigPath, std::string &sReport, const CIccTagMultiProcessElement* pMPE=NULL, const CIccProfile* pProfile = NULL) const;

  CIccMultiProcessElement *GetElem(icSigCalcOp op, icUInt16Number index);

  virtual bool IsLateBinding() const;
  virtual bool IsLateBindingReflectance() const;

  /** ICC.2:2023 Table 85b calculatorLimits ('clmt'), stored between the sub-element
   *  positions and the data when m_bHasLimits is set.  A limit of 0 means no maximum.
   *  m_nLimitsReserved holds the block's three reserved words (bytes 4-7 and 20-27 of
   *  the block, which starts at 16 + 8 * (E + 1)); they shall be 0. */
  bool m_bHasLimits;
  icUInt32Number m_nMaxStackSize;
  icUInt32Number m_nMaxTempChannels;
  icUInt32Number m_nMaxOperations;
  icUInt32Number m_nLimitsReserved[3];

  /** Operations in the main function plus those of every sub-calculator. */
  icUInt64Number GetTotalOps() const;

protected:

  icValidateStatus ValidateLimits(const CIccMpeCalculator *pLimits, const std::string &sigPath, std::string &sReport) const;

  bool SetElem(icUInt32Number idx, CIccMultiProcessElement *pElem, icUInt32Number &count, CIccMultiProcessElement ***pArray);

  icUInt32Number m_nTempChannels;
  bool m_bNeedTempReset;

  icUInt32Number m_nSubElem;
  CIccMultiProcessElement **m_SubElem;

  icCalculatorFuncPtr m_calcFunc;

  IIccCmmEnvVarLookup *m_pCmmEnvVarLookup;
};


/**
****************************************************************************
* Class: CIccApplyMpeCalculator
* 
* Purpose: The Calculator process element apply data
*****************************************************************************
*/
class ICCPROFLIB_API CIccApplyMpeCalculator : public CIccApplyMpe
{
  friend class CIccMpeCalculator;
public:
  virtual ~CIccApplyMpeCalculator();

  virtual icElemTypeSignature GetType() const { return icSigCalculatorElemType; }
  virtual const icChar *GetClassName() const { return "CIccApplyMpeCalculator"; }

  const icFloatNumber *GetInput() { return m_input; }
  icFloatNumber *GetOutput() { return m_output; }
  icFloatNumber *GetTemp() { return m_temp; }

  CIccFloatVector *GetStack() { return m_stack; }

  void ReleaseLargeBuffers();

  CIccFloatVector *GetScratch() { return m_scratch; }

  CIccSubCalcApply* GetApply(icUInt16Number index);

  bool GetEnvVar(icSigCmmEnvVar sigEnv, icFloatNumber &val);

protected:
  CIccApplyMpeCalculator(CIccMultiProcessElement *pElem);

  CIccFloatVector *m_stack;
  CIccFloatVector *m_scratch;

  //Use member storage for calls between Apply and ApplySequence
  const icFloatNumber *m_input;
  icFloatNumber *m_output;
  icFloatNumber *m_temp;

  //Apply storage for sub-elements
  icUInt32Number m_nSubElem;
  CIccSubCalcApply **m_SubElem;

  IIccCmmEnvVarLookup *m_pCmmEnvVarLookup;
};

class IIccCalcDebugger
{
public:
  static void SetDebugger(IIccCalcDebugger *pDebugger);

  virtual ~IIccCalcDebugger() {}

  virtual void BeginApply() = 0;
  virtual void EndApply() = 0;

  virtual bool BeforeOp(SIccCalcOp *op, SIccOpState &os, SIccCalcOp *ops)=0;
  virtual bool AfterOp(SIccCalcOp *op, SIccOpState &os, SIccCalcOp *ops)=0;

  virtual void Error(const char *msg) = 0;
};

#define icCalcDebuggerNone    ((IIccCalcDebugger*)0) 
#define icCalcDebuggerConsole ((IIccCalcDebugger*)-1) 

//CIccMPElements support  
#ifdef USEICCDEVNAMESPACE
} //namespace iccDEV
#endif

#endif //_ICCMPECALC_H
