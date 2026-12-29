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

#ifndef ICC_APPLY_PACKED_CPU_CLUT_H
#define ICC_APPLY_PACKED_CPU_CLUT_H

#include <cstring>
#include <emmintrin.h>

// The caller has verified a single normalized RGB -> 8CLR trilinear CLUT.
// Its profile owns the table for the lifetime of all worker spans in this image.
class PackedCpuClut {
public:
  void Init(const float *table, unsigned grid) {
    m_table = table;
    m_greenStep = 8 * grid;
    m_redStep = m_greenStep * grid;
    for (unsigned byte = 0; byte < 256; ++byte) {
      const float position = (static_cast<float>(byte) / 255.0f) * static_cast<float>(grid - 1);
      const unsigned index = byte == 255 ? grid - 2 : static_cast<unsigned>(position);
      const float fraction = position - static_cast<float>(index);
      m_axis[byte] = {index * m_redStep, index * m_greenStep, index * 8, fraction, 1.0f - fraction};
    }
  }

  void Apply(const unsigned char *src, unsigned char *dst, unsigned count) const {
    for (unsigned pixel = 0; pixel < count; ++pixel, src += 3, dst += 8) {
      const Axis &red = m_axis[src[0]], &green = m_axis[src[1]], &blue = m_axis[src[2]];
      const float *base = m_table + red.redOffset + green.greenOffset + blue.blueOffset;
      // Keep Interp3d's weight multiplication order and its eight separate
      // products, accumulated from 000 through 111 in the same order.
      const float bg00 = blue.complement * green.complement;
      const float bg01 = blue.complement * green.fraction;
      const float bg10 = blue.fraction * green.complement;
      const float bg11 = blue.fraction * green.fraction;
      const __m128 w0 = _mm_set1_ps(bg00 * red.complement);
      __m128 low = _mm_mul_ps(_mm_loadu_ps(base), w0);
      __m128 high = _mm_mul_ps(_mm_loadu_ps(base + 4), w0);
      const auto add = [&](const float *node, float weight) {
        const __m128 w = _mm_set1_ps(weight);
        low = _mm_add_ps(low, _mm_mul_ps(_mm_loadu_ps(node), w));
        high = _mm_add_ps(high, _mm_mul_ps(_mm_loadu_ps(node + 4), w));
      };
      add(base + m_redStep, bg00 * red.fraction);
      add(base + m_greenStep, bg01 * red.complement);
      add(base + m_greenStep + m_redStep, bg01 * red.fraction);
      add(base + 8, bg10 * red.complement);
      add(base + 8 + m_redStep, bg10 * red.fraction);
      add(base + 8 + m_greenStep, bg11 * red.complement);
      add(base + 8 + m_greenStep + m_redStep, bg11 * red.fraction);
      const __m128i words = _mm_packs_epi32(EncodeFour(low), EncodeFour(high));
      const __m128i bytes = _mm_packus_epi16(words, words);
      std::memcpy(dst, &bytes, 8);
    }
  }

private:
  struct Axis {
    unsigned redOffset, greenOffset, blueOffset;
    float fraction, complement;
  };

  static __m128i EncodeFour(__m128 value) {
    const __m128 unit = _mm_min_ps(_mm_max_ps(value, _mm_setzero_ps()), _mm_set1_ps(1.0f));
    return _mm_cvttps_epi32(_mm_add_ps(_mm_mul_ps(unit, _mm_set1_ps(255.0f)), _mm_set1_ps(0.5f)));
  }

  const float *m_table;
  unsigned m_redStep, m_greenStep;
  Axis m_axis[256];
};

#endif
