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
#include <list>
#include <string>


#ifndef _ICCCMMCONFIG_H
#define _ICCCMMCONFIG_H

#include "IccJsonUtil.h"
#include "IccCmm.h"
#include "IccEnvVar.h"

#ifdef USEICCDEVNAMESPACE
namespace iccDEV {
#endif

typedef enum {
	icCfgColorData,
	icCfgLegacy,
	icCfgIt8
} icCfgDataType;

// The name of an encoding in a config file.
const char* icGetJsonColorEncoding(icFloatColorEncoding v);

class CIccCfgDataApply
{
public:
	CIccCfgDataApply();
	virtual ~CIccCfgDataApply() {}
	
	void reset();
	int fromArgs(const char **args, int nArg, bool bReset=false); //returns args used
	bool fromJson(const json& obj, bool bReset=false);
	bool fromJson(const char* szJson, bool bReset=false) { json j; return parseJsonText(j, szJson) && fromJson(j, bReset); }
	void toJson(json &obj) const;

	bool m_debugCalc;
	icCfgDataType m_srcType;
  icColorSpaceSignature m_srcSpace; //Defines space to use for it8
	icFloatColorEncoding m_srcEncoding; //Encoding of an it8 source, icEncodeUnknown if not given

	std::string m_srcFile; //if empty use colorData section

	icCfgDataType m_dstType;
	
	std::string m_dstFile; //if empty use stdout

	icFloatColorEncoding m_dstEncoding;
	icUInt8Number m_dstDigits;
	icUInt8Number m_dstPrecision;
};

typedef enum {
	icDst8Bit,
	icDst15Bit,
	icDstFloat,
	icDstFromSrc
} icDstEncoding;

typedef enum {
	icDstBoolFalse,
	icDstBoolTrue,
	icDstBoolFromSrc
} icDstBool;

class CIccCfgImageApply
{
public:
  CIccCfgImageApply();
	virtual ~CIccCfgImageApply() {}
	
	void reset();
	int fromArgs(const char **args, int nArg, bool bReset=false); //returns args used
	bool fromJson(const json& obj, bool bReset=false);
	bool fromJson(const char* szJson, bool bReset=false) { json j; return parseJsonText(j, szJson) && fromJson(j, bReset); }
	void toJson(json& obj) const;

	std::string m_srcImgFile;
	std::string m_dstImgFile;
  /// Zero-based main-chain TIFF IFD, 0..4095; defaults to 0. SubIFDs are separate.
  unsigned int m_srcIfd;
  /// True when JSON or CLI explicitly selected an IFD, including IFD 0.
  /// Preserves explicit zero through toJson() and supplies receipt provenance.
  bool m_srcIfdSpecified;
  bool m_srcBase;
	icFloatColorEncoding m_dstEncoding;
	icDstBool m_dstCompression;
	icDstBool m_dstPlanar;
	icDstBool m_dstEmbedIcc;
  unsigned int m_dstTileWidth;
  unsigned int m_dstTileHeight;
  bool m_dstBigTiff;
  icUInt8Number m_dstStripRows;  ///< 1..64 rows per strip, or 0 for the default layout.
};

class CIccCfgConnectOptions
{
public:
	CIccCfgConnectOptions();
	virtual ~CIccCfgConnectOptions() {}

	void reset();
	bool fromJson(const json& obj, bool bReset=false);
	bool fromJson(const char* szJson, bool bReset=false) { json j; return parseJsonText(j, szJson) && fromJson(j, bReset); }
	void toJson(json& obj) const;

	// 1 means use the normal scalar CMM. 0 means use hardware concurrency.
	int m_nThreads;

	// When true the consuming tool builds a CIccCmmSearch (spectral inverse
	// search) from the profile sequence rather than a forward CIccCmm.  Only
	// emitted by toJson() when set, so configs that never mention it round trip
	// byte-identically.
	bool m_bUseSearch;
};

typedef enum {
  icCfgCreateTextCube=0,
	icCfgCreateIccLinkV4,
	icCfgCreateIccLinkV5,
} icCfgLinkType;

class CIccCfgCreateLink
{
public:
	CIccCfgCreateLink();
  virtual ~CIccCfgCreateLink() {}

  void reset();
  int fromArgs(const char** args, int nArg, bool bReset = false); //returns args used
  bool fromJson(const json& obj, bool bReset = false);
  bool fromJson(const char* szJson, bool bReset=false) { json j; return parseJsonText(j, szJson) && fromJson(j, bReset); }
  void toJson(json& obj) const;

  std::string m_linkFile;
	icCfgLinkType m_linkType;
	icUInt8Number m_linkGridSize;
	icUInt8Number m_linkPrecision;
	std::string m_linkTitle;
	icFloatNumber m_linkMinRange;
	icFloatNumber m_linkMaxRange;
	bool m_useSourceTransform;
};

class CIccCfgProfile
{
public:
	CIccCfgProfile();
	virtual ~CIccCfgProfile() {}
	
	void reset();
	bool fromJson(const json& obj, bool bReset=false);
	bool fromJson(const char* szJson, bool bReset=false) { json j; return parseJsonText(j, szJson) && fromJson(j, bReset); }
	void toJson(json& obj) const;

	bool m_useEmbedded;
	std::string m_iccFile;
	int m_intent;
	icXformLutType m_transform;
	// Selected by the "namedOnBlack" / "namedOnGray" transform names in
	// JSON or by the +1000000 / +2000000 high-bit on the legacy CLI intent
	// code.  Only consulted for icXformLutNamedColor xforms.
	icNamedColorOverprintType m_nOverprint;
	icCmmEnvSigMap m_iccEnvVars;
	std::string m_pccFile;
	icCmmEnvSigMap m_pccEnvVars;
	bool m_useD2BxB2Dx;
	bool m_adjustPcsLuminance;
	bool m_useBPC;
	bool m_useHToS;
	bool m_useV5SubProfile;
	icXformInterp m_interpolation;
};

typedef std::shared_ptr<CIccCfgProfile> CIccCfgProfilePtr;
typedef std::vector<CIccCfgProfilePtr> CIccCfgProfileArray;

class CIccCfgProfileSequence
{
public:
	CIccCfgProfileSequence();
	virtual ~CIccCfgProfileSequence() {}
	
	void reset();
	int fromArgs(const char **args, int nArg, bool bReset=false); //return args used
	bool fromJson(const json& obj, bool bReset=false);
	bool fromJson(const char* szJson, bool bReset=false) { json j; return parseJsonText(j, szJson) && fromJson(j, bReset); }
	void toJson(json &obj) const;

	CIccCfgProfileArray m_profiles;
};

class CIccCfgPccWeight
{
public:
	CIccCfgPccWeight();
	virtual ~CIccCfgPccWeight();

	void reset();
  int fromArgs(const char** args, int nArg, bool bReset = false); //return args used
  bool fromJson(const json& obj, bool bReset = false);
  bool fromJson(const char* szJson, bool bReset=false) { json j; return parseJsonText(j, szJson) && fromJson(j, bReset); }
  void toJson(json& obj) const;

	std::string m_pccPath;
	icFloatNumber m_dWeight;
};

typedef std::shared_ptr<CIccCfgPccWeight> CIccCfgPccWeightPtr;
typedef std::vector<CIccCfgPccWeightPtr> CIccCfgPccWeightArray;

class CIccCfgSearchApply
{
public:
	CIccCfgSearchApply();
  virtual ~CIccCfgSearchApply() {}

  void reset();
  int fromArgs(const char** args, int nArg, bool bReset = false); //return args used
  bool fromJson(const json& obj, bool bReset = false);
  bool fromJson(const char* szJson, bool bReset=false) { json j; return parseJsonText(j, szJson) && fromJson(j, bReset); }
  void toJson(json& obj) const;

	bool isInitialized() const { return m_bInitialized; }

  icRenderingIntent m_intentInitial;
  icXformLutType m_transformInitial;
  bool m_useD2BxB2DxInitial;
  bool m_adjustPcsLuminanceInitial;
  bool m_useV5SubProfileInitial;
	icXformInterp m_interpolationInitial;

	CIccCfgProfileArray m_profiles;
	CIccCfgPccWeightArray m_pccWeights;

protected:
	bool m_bInitialized = false;

	void toJsonInit(json& obj) const;
	bool fromJsonInit(const json& obj);

	void toJsonPccWeights(json& obj) const;
	bool fromJsonPccWeights(const json& obj);
	
	bool fromJsonProfiles(const json& j);
	void toJsonProfiles(json& obj) const;
};


class CIccCfgDataEntry
{
public:
	CIccCfgDataEntry();
	virtual ~CIccCfgDataEntry() {}

	void reset();
	bool fromJson(const json& obj, bool bReset=false);
	bool fromJson(const char* szJson, bool bReset=false) { json j; return parseJsonText(j, szJson) && fromJson(j, bReset); }
	void toJson(json& obj);

	std::string m_name;
	std::vector<icFloatNumber> m_values;
  std::string m_srcName;
	std::vector<icFloatNumber> m_srcValues;
	int m_index;
	std::string m_label;
	std::list<std::string> m_debugInfo;
};

typedef std::shared_ptr<CIccCfgDataEntry> CIccCfgDataEntryPtr;
typedef std::list<CIccCfgDataEntryPtr> CIccCfgDataEntryList;

class CIccCfgColorData
{
public:
  CIccCfgColorData();
	virtual ~CIccCfgColorData() {}

	void reset();
	bool fromLegacy(const char *filename, bool bReset=false);
  // IT8 files do not say how device values are scaled. With m_encoding set to
  // icEncodeUnknown before the call, the largest value selects it. pError gets
  // the reason for a failure that is not a malformed file.
	bool fromIt8(const char* filename, bool bReset=false, std::string* pError=nullptr);
	bool fromJson(const json& obj, bool bReset=false);
	bool fromJson(const char* szJson, bool bReset=false) { json j; return parseJsonText(j, szJson) && fromJson(j, bReset); }
  // JSON and IT8 can include an earlier source alongside the current values.
  icColorSpaceSignature inputSpace() const { return m_space == icSigUnknownData ? m_srcSpace : m_space; }
  bool hasInputSamples(icColorSpaceSignature space) const;
  bool toTable(const CIccCfgProfileArray &profiles, icUInt8Number nDigits, icUInt8Number nPrecision,
               bool bShowDebug=false, const CIccProfile* input=nullptr, const CIccProfile* output=nullptr,
               const CIccCfgSearchApply* search=nullptr) const;
  bool toLegacy(const char* filename, const CIccCfgProfileArray& profiles, icUInt8Number nDigits,
                icUInt8Number nPrecision, bool bShowDebug=false);
  bool toLegacy(const char* filename, const CIccCfgProfileArray& profiles, icUInt8Number nDigits,
                icUInt8Number nPrecision, bool bShowDebug, const CIccCfgSearchApply* search);
    bool toIt8(const char *filename, icUInt8Number nDigits, icUInt8Number nPrecision);

	void toJson(json& obj) const;

	icColorSpaceSignature m_space;
	icFloatColorEncoding m_encoding;

	icColorSpaceSignature m_srcSpace;
	icFloatColorEncoding m_srcEncoding;

	CIccCfgDataEntryList m_data;

protected:
	std::string spaceName(icColorSpaceSignature sig);
	void addFields(std::string& dataFormat, int& nFields, int& nSamples, icColorSpaceSignature sig, const std::string& prefix);
};

#ifdef USEICCDEVNAMESPACE
} //namespace iccDEV
#endif

#endif //_ICCCMMCONFIG_H
