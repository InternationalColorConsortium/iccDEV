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

#ifndef ICC_APPLY_PROFILES_PACKED_GPU_H
#define ICC_APPLY_PROFILES_PACKED_GPU_H

#include <charconv>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>

// Local experiment for packed RGB8 -> 8CLR8 interpolation. A caller owns
// one instance for its batch. Prepare copies the grid and Apply is synchronous.
class PackedGpu {
public:
  PackedGpu();
  ~PackedGpu();
  PackedGpu(const PackedGpu &) = delete;
  PackedGpu &operator=(const PackedGpu &) = delete;

  bool Prepare(const float *table, unsigned grid, std::size_t pixels, std::string &error);
  bool Apply(const unsigned char *src, unsigned char *dst, std::size_t pixels,
             std::string &error);
  bool PrepareGrid(const float *table, unsigned grid, std::size_t pixels,
                   const float *axis, unsigned outputGrid, std::string &error) {
    if (!axis || outputGrid < 2 || outputGrid > 255) {
      error = "Grid sampling requires 2 to 255 samples per axis";
      return false;
    }
    return PrepareMode(Mode::Grid, table, grid, 8, pixels, error, axis, outputGrid);
  }
  bool ApplyGrid(float *dst, std::size_t first, std::size_t count, std::string &error);
  bool PrepareFloat(const float *table, unsigned grid, unsigned outputs, std::size_t pixels,
                    std::string &error);
  bool ApplyFloat(const float *src, float *dst, std::size_t pixels, std::string &error);
  unsigned ContextCount() const;
  unsigned ProgramCount() const;
  unsigned TableUploadCount() const;

private:
  // An unspecified ordinal lets the backend choose its first compatible GPU.
  static bool ReadDeviceIndex(int &index, std::string &error) {
    index = -1;
    const char *value = std::getenv("ICCDEV_GPU_DEVICE");
    if (!value)
      return true;
    const char *end = value + std::strlen(value);
    const auto parsed = std::from_chars(value, end, index);
    if (parsed.ec != std::errc{} || parsed.ptr != end || *value == '-') {
      error = "ICCDEV_GPU_DEVICE must be a non-negative decimal GPU index";
      return false;
    }
    return true;
  }

  enum class Mode { Packed, Grid, Float };
  bool PrepareMode(Mode mode, const float *table, unsigned grid, unsigned outputs,
                   std::size_t pixels, std::string &error, const float *axis = nullptr,
                   unsigned outputGrid = 0);
  bool Run(Mode mode, const void *src, void *dst, std::size_t pixels, std::string &error);
  struct State;
  std::unique_ptr<State> m_state;
};

#endif
