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

#include "PackedGpuProfile.h"
#include "IccCmmThread.h"
#ifdef ICCDEV_GPU_IMAGE_CONFIG
#include "IccCmmConfig.h"
#endif
#include "IccMpeBasic.h"
#include "IccProfile.h"
#include "IccTagLut.h"

namespace {

class SingleXform : public IXformIterator {
public:
  void iterate(const CIccXform *xform) override { m_xform = xform; }
  const CIccXform *m_xform = nullptr;
};

CIccTagMultiProcessElement *GetOnlyForwardTag(const CIccProfile &profile) {
  // CIccXformMpe does not expose its selected tag. For this forward color
  // transform, exclude every competing A2Bx/D2Bx signature the CMM can
  // select. Use the tag already loaded by the resolved transform.
  CIccTagMultiProcessElement *mpe = nullptr;
  bool found = false;
  for (const auto &entry : profile.m_Tags) {
    auto sig = entry.TagInfo.sig;
    if (sig == icSigAToB0Tag) {
      if (found)
        return nullptr;
      found = true;
      mpe = dynamic_cast<CIccTagMultiProcessElement *>(entry.pTag);
    }
    else if ((sig >= icSigAToB1Tag && sig <= icSigAToB3Tag) ||
             (sig >= icSigDToB0Tag && sig <= icSigDToB3Tag)) {
      return nullptr;
    }
  }
  return mpe;
}

} // namespace

bool GetPackedGpuTable(CIccCmm &cmm, PackedGpuTable &table) {
  table = {};
  // The threaded decorator delegates Apply to its base, while its own xform
  // list is empty. Inspect the same base graph used by its workers.
  auto *threaded = dynamic_cast<CIccThreadedCmm *>(&cmm);
  CIccCmm *base = threaded ? threaded->GetBaseCmm() : &cmm;
  if (!base || !base->Valid() || base->GetNumXforms() != 1 ||
      base->GetSourceSpace() != icSigRgbData || base->GetDestSpace() != icSig8colorData)
    return false;

  SingleXform entry;
  base->IterateXforms(&entry);
  const auto *xform = dynamic_cast<const CIccXformMpe *>(entry.m_xform);
  if (!xform || !xform->IsInput() || xform->GetInterp() != icInterpLinear ||
      xform->GetSrcSpace() != icSigRgbData || xform->GetDstSpace() != icSig8colorData ||
      xform->NeedsSrcPcsAdjust() || xform->NeedsDstPcsAdjust())
    return false;
  const CIccProfile *profile = xform->GetProfile();
  if (!profile || profile->m_Header.deviceClass != icSigLinkClass ||
      profile->m_Header.colorSpace != icSigRgbData || profile->m_Header.pcs != icSig8colorData ||
      profile->m_Header.spectralPCS || profile->m_Header.mcs)
    return false;

  auto *mpe = GetOnlyForwardTag(*profile);
  if (!mpe || mpe->NumElements() != 1 || mpe->NumInputChannels() != 3 ||
      mpe->NumOutputChannels() != 8)
    return false;
  auto *element = dynamic_cast<CIccMpeCLUT *>(mpe->GetElement(0));
  if (!element || element->GetType() != icSigCLutElemType ||
      element->NumInputChannels() != 3 || element->NumOutputChannels() != 8)
    return false;
  CIccCLUT *clut = element->GetCLUT();
  if (!clut || clut->GetInputDim() != 3 || clut->GetOutputChannels() != 8)
    return false;

  const unsigned grid = clut->GridPoint(0);
  if (grid < 2 || clut->GridPoint(1) != grid || clut->GridPoint(2) != grid ||
      clut->NumPoints() != grid * grid * grid)
    return false;
  const float *values = clut->GetData(0);
  if (!values)
    return false;
  const size_t samples = static_cast<size_t>(clut->NumPoints()) * 8;
  for (size_t i = 0; i < samples; i++) {
    if (!(values[i] >= 0.0f && values[i] <= 1.0f))
      return false;
  }
  table.grid = grid;
  table.values = values;
  return true;
}

#ifdef ICCDEV_GPU_IMAGE_CONFIG
bool GetPackedGpuTable(CIccCmm &cmm, const CIccCfgConnectOptions &connect,
                       const CIccCfgProfileSequence &profiles, PackedGpuTable &table) {
  table = {};
  if (connect.m_bUseSearch || profiles.m_profiles.size() != 1 || !profiles.m_profiles.front())
    return false;
  const CIccCfgProfile &cfg = *profiles.m_profiles.front();
  if (cfg.m_useEmbedded || cfg.m_iccFile.empty() ||
      (cfg.m_intent != icPerceptual && cfg.m_intent != icRelativeColorimetric) ||
      cfg.m_transform != icXformLutColor || cfg.m_interpolation != icInterpLinear ||
      cfg.m_useBPC || cfg.m_adjustPcsLuminance || cfg.m_useV5SubProfile ||
      !cfg.m_pccFile.empty() || !cfg.m_iccEnvVars.empty() || !cfg.m_pccEnvVars.empty() ||
      cfg.m_nOverprint != icNamedColorOverWhite)
    return false;

  return GetPackedGpuTable(cmm, table);
}
#endif
