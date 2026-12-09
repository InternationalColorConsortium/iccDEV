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

// Float outputs for CPU-side ICC serialization and round-trip statistics.
// Build without FP contraction so products and sums match x86 CIccCLUT::Interp3d.
namespace {

struct Axis {
  unsigned cell;
  float fraction;
};

__attribute__((device)) inline Axis coordinate(float sample, unsigned grid) {
  const float limit = static_cast<float>(grid - 1);
  const float value = sample * limit;
  const float clipped = value > 0.0f ? (value < limit ? value : limit) : 0.0f;
  const unsigned index = static_cast<unsigned>(clipped);
  const unsigned cell = index < grid - 1 ? index : grid - 2;
  return {cell, clipped - static_cast<float>(cell)};
}

template<unsigned Outputs>
__attribute__((device)) inline void interpolate(const float *table, float *dst, unsigned grid,
                                                 float rx, float ry, float rz) {
  const Axis x = coordinate(rx, grid), y = coordinate(ry, grid), z = coordinate(rz, grid);
  const float u = x.fraction, t = y.fraction, s = z.fraction;
  const float nu = 1.0f - u, nt = 1.0f - t, ns = 1.0f - s;
  const float w0 = ns * nt * nu, w1 = ns * nt * u;
  const float w2 = ns * t * nu, w3 = ns * t * u;
  const float w4 = s * nt * nu, w5 = s * nt * u;
  const float w6 = s * t * nu, w7 = s * t * u;
  const unsigned dz = Outputs, dy = dz * grid, dx = dy * grid;
  table += x.cell * dx + y.cell * dy + z.cell * dz;
  for (unsigned c = 0; c < Outputs; ++c) {
    dst[c] = table[c] * w0 + table[dx + c] * w1
           + table[dy + c] * w2 + table[dx + dy + c] * w3
           + table[dz + c] * w4 + table[dx + dz + c] * w5
           + table[dy + dz + c] * w6 + table[dx + dy + dz + c] * w7;
  }
}

__attribute__((device)) inline unsigned long long threadIndex() {
  const unsigned long long block = __nvvm_read_ptx_sreg_ctaid_x();
  return block * __nvvm_read_ptx_sreg_ntid_x() + __nvvm_read_ptx_sreg_tid_x();
}

} // namespace

extern "C" __attribute__((global)) void iccGridClut(const float *table, float *dst,
                                                    unsigned grid, unsigned outputGrid,
                                                    unsigned long long first, unsigned long long count,
                                                    float rangeMin, float rangeSize) {
  const unsigned long long pixel = threadIndex();
  if (pixel >= count)
    return;
  // Grid size is at most 255 per axis; all ordinals fit in uint32.
  const unsigned ordinal = static_cast<unsigned>(first + pixel);
  const unsigned last = outputGrid - 1;
  const float rx = rangeSize * static_cast<float>(ordinal / (outputGrid * outputGrid)) / last + rangeMin;
  const float ry = rangeSize * static_cast<float>((ordinal / outputGrid) % outputGrid) / last + rangeMin;
  const float rz = rangeSize * static_cast<float>(ordinal % outputGrid) / last + rangeMin;
  interpolate<8>(table, dst + pixel * 8, grid, rx, ry, rz);
}

extern "C" __attribute__((global)) void iccFloatClut(const float *table, const float *src, float *dst,
                                                     unsigned grid, unsigned long long count) {
  const unsigned long long pixel = threadIndex();
  if (pixel >= count)
    return;
  src += pixel * 3;
  interpolate<3>(table, dst + pixel * 3, grid, src[0], src[1], src[2]);
}
