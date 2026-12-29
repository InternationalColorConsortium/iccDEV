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

#ifndef ICC_APPLY_PACKED_GPU_PROFILE_H
#define ICC_APPLY_PACKED_GPU_PROFILE_H

#include "IccTagLut.h"

class CIccCmm;
#ifdef ICCDEV_GPU_IMAGE_CONFIG
class CIccCfgConnectOptions;
class CIccCfgProfileSequence;
#endif

// The profile owns values. Keep its CMM alive until the GPU has copied the table.
struct PackedGpuTable {
  unsigned grid = 0;
  const float *values = nullptr;
};

bool GetPackedGpuTable(CIccCmm &cmm, PackedGpuTable &table);
#ifdef ICCDEV_GPU_IMAGE_CONFIG
bool GetPackedGpuTable(CIccCmm &cmm, const CIccCfgConnectOptions &connect,
                       const CIccCfgProfileSequence &profiles, PackedGpuTable &table);
#endif

#ifdef ICCDEV_LOCAL_PACKED_GPU
// Both grid kernels round each product before adding it. Probe the actual
// output width: three-channel lut8 transforms bypass the eight-channel SIMD path.
template<icUInt16Number Outputs>
inline bool NativeGridArithmeticMatches()
{
  static_assert(Outputs == 3 || Outputs == 8);
  CIccCLUT clut(3, Outputs);
  if (!clut.Init(2) || !clut.Begin())
    return false;
  float *table = clut.GetData(0);
  for (unsigned i = 0; i < 8u * Outputs; ++i)
    table[i] = i < Outputs ? 1.0f / 255.0f : 4.0f / 255.0f;

  // On each axis the only nonzero weights are 29/32 and 3/32. With
  // normalized lut8 values 1 and 4, fusing either product gives one ULP less.
  for (unsigned axis = 0; axis < 3; ++axis) {
    float src[3] = {}, dst[Outputs];
    src[axis] = 3.0f / 32.0f;
    clut.Interp3d(dst, src);
    for (float value : dst) {
      if (value != 0x1.49494cp-8f)
        return false;
    }
  }
  return true;
}
#endif

#endif
