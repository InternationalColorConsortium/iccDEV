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

// Packed RGB8 to 8CLR8 counterpart of CIccCLUT::Interp3d and the TIFF byte encoder.
// Compiled by Clang in CUDA device-only mode without vendor headers or libdevice.
namespace {

struct Axis {
  unsigned cell;
  float fraction;
};

__attribute__((device)) inline Axis coordinate(unsigned char sample, unsigned grid)
{
  const float unit = static_cast<float>(sample) / 255.0f;
  const float scaled = unit * static_cast<float>(grid - 1);
  const unsigned index = static_cast<unsigned>(scaled);
  const unsigned cell = index < grid - 1 ? index : grid - 2;
  return {cell, scaled - static_cast<float>(cell)};
}

} // namespace

extern "C" __attribute__((global)) void iccPackedClut(const float *table,
                                                      const unsigned char *src,
                                                      unsigned char *dst,
                                                      unsigned grid,
                                                      unsigned long long pixels)
{
  const unsigned long long block = __nvvm_read_ptx_sreg_ctaid_x();
  const unsigned long long pixel = block * __nvvm_read_ptx_sreg_ntid_x() + __nvvm_read_ptx_sreg_tid_x();
  if (pixel >= pixels)
    return;

  src += pixel * 3;
  dst += pixel * 8;
  const Axis x = coordinate(src[0], grid);
  const Axis y = coordinate(src[1], grid);
  const Axis z = coordinate(src[2], grid);
  const float u = x.fraction, t = y.fraction, s = z.fraction;
  const float nu = 1.0f - u, nt = 1.0f - t, ns = 1.0f - s;
  const float w0 = ns * nt * nu, w1 = ns * nt * u;
  const float w2 = ns * t * nu, w3 = ns * t * u;
  const float w4 = s * nt * nu, w5 = s * nt * u;
  const float w6 = s * t * nu, w7 = s * t * u;

  const unsigned dz = 8, dy = dz * grid, dx = dy * grid;
  table += x.cell * dx + y.cell * dy + z.cell * dz;
  for (unsigned channel = 0; channel < 8; channel++) {
    const float v = table[channel] * w0 + table[dx + channel] * w1
                  + table[dy + channel] * w2 + table[dx + dy + channel] * w3
                  + table[dz + channel] * w4 + table[dx + dz + channel] * w5
                  + table[dy + dz + channel] * w6 + table[dx + dy + dz + channel] * w7;
    const float unit = v > 0.0f ? (v < 1.0f ? v : 1.0f) : 0.0f;
    dst[channel] = static_cast<unsigned char>(unit * 255.0f + 0.5f);
  }
}
