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

#include "PackedGpu.h"
#ifdef ICCDEV_CUDA_GRID_TOOLS
#include "GridGpuCudaPtx.h"
#else
#include "PackedGpuCudaPtx.h"
#endif

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dlfcn.h>
#include <limits>
#include <new>
#include <stdexcept>
#include <vector>

namespace {

// The CUDA driver exports this C ABI on 64-bit Linux, including WSL.
using Device = int;
using Context = struct CUctx_st *;
using Module = struct CUmod_st *;
using Function = struct CUfunc_st *;
using Stream = struct CUstream_st *;
using DevicePtr = unsigned long long;
constexpr unsigned kBlockWidth = 256;

struct Driver {
  void *m_library = nullptr;
  int (*cuInit)(unsigned) = nullptr;
  int (*cuDeviceGetCount)(int *) = nullptr;
  int (*cuDeviceGet)(Device *, int) = nullptr;
  int (*cuDeviceGetName)(char *, int, Device) = nullptr;
  int (*cuDeviceGetAttribute)(int *, int, Device) = nullptr;
  int (*cuDevicePrimaryCtxRetain)(Context *, Device) = nullptr;
  int (*cuDevicePrimaryCtxRelease_v2)(Device) = nullptr;
  int (*cuCtxPushCurrent_v2)(Context) = nullptr;
  int (*cuCtxPopCurrent_v2)(Context *) = nullptr;
  int (*cuModuleLoadData)(Module *, const void *) = nullptr;
  int (*cuModuleGetFunction)(Function *, Module, const char *) = nullptr;
  int (*cuModuleUnload)(Module) = nullptr;
  int (*cuMemAlloc_v2)(DevicePtr *, std::size_t) = nullptr;
  int (*cuMemFree_v2)(DevicePtr) = nullptr;
  int (*cuMemcpyHtoD_v2)(DevicePtr, const void *, std::size_t) = nullptr;
  int (*cuMemcpyDtoH_v2)(void *, DevicePtr, std::size_t) = nullptr;
  int (*cuLaunchKernel)(Function, unsigned, unsigned, unsigned, unsigned, unsigned,
                        unsigned, unsigned, Stream, void **, void **) = nullptr;
  int (*cuGetErrorString)(int, const char **) = nullptr;

  ~Driver() {
    if (m_library)
      dlclose(m_library);
  }

  bool Load(std::string &error) {
    m_library = dlopen("libcuda.so.1", RTLD_NOW | RTLD_LOCAL);
    if (!m_library) {
      error = std::string("Cannot load libcuda.so.1: ") + dlerror();
      return false;
    }
#define ICC_CUDA_LOAD(name) \
    name = reinterpret_cast<decltype(name)>(dlsym(m_library, #name)); \
    if (!name) { error = "CUDA driver is missing " #name; return false; }
    ICC_CUDA_LOAD(cuInit)
    ICC_CUDA_LOAD(cuDeviceGetCount)
    ICC_CUDA_LOAD(cuDeviceGet)
    ICC_CUDA_LOAD(cuDeviceGetName)
    ICC_CUDA_LOAD(cuDeviceGetAttribute)
    ICC_CUDA_LOAD(cuDevicePrimaryCtxRetain)
    ICC_CUDA_LOAD(cuDevicePrimaryCtxRelease_v2)
    ICC_CUDA_LOAD(cuCtxPushCurrent_v2)
    ICC_CUDA_LOAD(cuCtxPopCurrent_v2)
    ICC_CUDA_LOAD(cuModuleLoadData)
    ICC_CUDA_LOAD(cuModuleGetFunction)
    ICC_CUDA_LOAD(cuModuleUnload)
    ICC_CUDA_LOAD(cuMemAlloc_v2)
    ICC_CUDA_LOAD(cuMemFree_v2)
    ICC_CUDA_LOAD(cuMemcpyHtoD_v2)
    ICC_CUDA_LOAD(cuMemcpyDtoH_v2)
    ICC_CUDA_LOAD(cuLaunchKernel)
    ICC_CUDA_LOAD(cuGetErrorString)
#undef ICC_CUDA_LOAD
    return true;
  }

  bool Check(int status, const char *operation, std::string &error) const {
    if (!status)
      return true;
    const char *message = nullptr;
    cuGetErrorString(status, &message);
    error = std::string(operation) + ": " + (message ? message : "CUDA driver error") +
            " (" + std::to_string(status) + ")";
    return false;
  }
};

// A primary context can be reused on successive calls from different host threads.
// Push/pop preserves any ambient CUDA context on the calling thread.
class CurrentContext {
public:
  CurrentContext(Driver &driver, Context context)
    : m_driver(driver), m_status(driver.cuCtxPushCurrent_v2(context)) {}

  ~CurrentContext() {
    if (!m_status) {
      Context previous;
      m_driver.cuCtxPopCurrent_v2(&previous);
    }
  }

  int Status() const { return m_status; }

private:
  Driver &m_driver;
  int m_status;
};

} // namespace

struct PackedGpu::State {
  Driver m_driver;
  Device m_device = 0;
  Context m_context = nullptr;
  Module m_module = nullptr;
  Function m_kernel = nullptr;
  DevicePtr m_lut = 0, m_src = 0, m_dst = 0;
  std::vector<float> m_table;
  unsigned m_grid = 0, m_tableUploads = 0;
  std::size_t m_allocated = 0, m_capacity = 0;
  int m_maxBlocks = 0;
  bool m_diagnostics = false;
  unsigned long long m_calls = 0, m_pixels = 0, m_tableBytes = 0;
#ifdef ICCDEV_CUDA_GRID_TOOLS
  Function m_floatKernel = nullptr;
  Mode m_mode = Mode::Grid;
  unsigned m_outputGrid = 0;
  unsigned long long m_h2dBytes = 0, m_d2hBytes = 0;
#endif

  ~State() {
    if (!m_context)
      return;
    {
      CurrentContext current(m_driver, m_context);
      if (!current.Status()) {
        if (m_src) m_driver.cuMemFree_v2(m_src);
        if (m_dst) m_driver.cuMemFree_v2(m_dst);
        if (m_lut) m_driver.cuMemFree_v2(m_lut);
        if (m_module) m_driver.cuModuleUnload(m_module);
      }
    }
    m_driver.cuDevicePrimaryCtxRelease_v2(m_device);
    if (m_diagnostics)
#ifdef ICCDEV_CUDA_GRID_TOOLS
      std::fprintf(stderr, "iccdev-cuda-counts {\"mode\":\"%s\",\"contexts\":1,\"programs\":1,"
                   "\"table_uploads\":%u,\"calls\":%llu,\"pixels\":%llu,\"h2d_bytes\":%llu,"
                   "\"d2h_bytes\":%llu,\"table_upload_bytes\":%llu}\n",
                   m_mode == Mode::Grid ? "grid" : "float", m_tableUploads, m_calls, m_pixels,
                   m_h2dBytes, m_d2hBytes, m_tableBytes);
#else
      std::fprintf(stderr, "iccdev-cuda-counts {\"calls\":%llu,\"pixels\":%llu,"
                   "\"h2d_bytes\":%llu,\"d2h_bytes\":%llu,\"table_upload_bytes\":%llu}\n",
                   m_calls, m_pixels, m_pixels * 3, m_pixels * 8, m_tableBytes);
#endif
  }

  bool Init(std::string &error) {
    int requested;
    if (!ReadDeviceIndex(requested, error))
      return false;
    if (!m_driver.Load(error) || !m_driver.Check(m_driver.cuInit(0), "cuInit", error))
      return false;
    int devices = 0;
    if (!m_driver.Check(m_driver.cuDeviceGetCount(&devices), "cuDeviceGetCount", error))
      return false;
    if (requested >= devices) {
      error = "ICCDEV_GPU_DEVICE is outside the CUDA device list";
      return false;
    }
    constexpr int kMinCapability = ICCDEV_PTX_CAPABILITY;
    constexpr int kMaxGridDimX = 5, kComputeMajor = 75, kComputeMinor = 76;
    bool found = false;
    for (int i = 0; i < devices; ++i) {
      if (requested >= 0 && i != requested)
        continue;
      int major = 0, minor = 0;
      if (!m_driver.Check(m_driver.cuDeviceGet(&m_device, i), "cuDeviceGet", error) ||
          !m_driver.Check(m_driver.cuDeviceGetAttribute(&major, kComputeMajor, m_device),
                          "cuDeviceGetAttribute(compute major)", error) ||
          !m_driver.Check(m_driver.cuDeviceGetAttribute(&minor, kComputeMinor, m_device),
                          "cuDeviceGetAttribute(compute minor)", error))
        return false;
      if (major * 10 + minor >= kMinCapability) {
        found = true;
        break;
      }
    }
    if (!found) {
      error = std::string(requested < 0 ? "No CUDA GPU with compute capability " :
                          "Selected CUDA GPU requires compute capability ") +
              std::to_string(kMinCapability / 10) + "." + std::to_string(kMinCapability % 10) + " or later";
      return false;
    }
    if (!m_driver.Check(m_driver.cuDeviceGetAttribute(&m_maxBlocks, kMaxGridDimX, m_device),
                        "cuDeviceGetAttribute(max grid X)", error) ||
        !m_driver.Check(m_driver.cuDevicePrimaryCtxRetain(&m_context, m_device),
                        "cuDevicePrimaryCtxRetain", error))
      return false;
    CurrentContext current(m_driver, m_context);
    if (!m_driver.Check(current.Status(), "cuCtxPushCurrent", error) ||
        !m_driver.Check(m_driver.cuModuleLoadData(&m_module, kPackedGpuPtx), "cuModuleLoadData", error) ||
#ifdef ICCDEV_CUDA_GRID_TOOLS
        !m_driver.Check(m_driver.cuModuleGetFunction(&m_kernel, m_module, "iccGridClut"),
                        "cuModuleGetFunction(iccGridClut)", error) ||
        !m_driver.Check(m_driver.cuModuleGetFunction(&m_floatKernel, m_module, "iccFloatClut"),
                        "cuModuleGetFunction(iccFloatClut)", error))
#else
        !m_driver.Check(m_driver.cuModuleGetFunction(&m_kernel, m_module, "iccPackedClut"),
                        "cuModuleGetFunction(iccPackedClut)", error))
#endif
      return false;
    const char *mode = std::getenv("ICCDEV_GPU_PHASES");
    m_diagnostics = mode && (!std::strcmp(mode, "1") || !std::strcmp(mode, "host"));
    if (m_diagnostics) {
      char name[256] = {};
      if (!m_driver.Check(m_driver.cuDeviceGetName(name, sizeof(name), m_device),
                          "cuDeviceGetName", error))
        return false;
      std::fprintf(stderr, "iccdev-cuda-gpu %s\n", name);
    }
    return true;
  }

  bool EnsureBuffers(std::size_t pixels, std::string &error) {
    if (pixels <= m_allocated)
      return true;
    DevicePtr src = 0, dst = 0;
#ifdef ICCDEV_CUDA_GRID_TOOLS
    // A grid reuses one axis (at most 255 floats) across all blocks.
    const std::size_t inputBytes = (m_mode == Mode::Grid ? 255 : pixels * 3) * sizeof(float);
    const std::size_t outputBytes = pixels * (m_mode == Mode::Grid ? 8 : 3) * sizeof(float);
    if (!m_driver.Check(m_driver.cuMemAlloc_v2(&src, inputBytes), "cuMemAlloc(input)", error))
#else
    const std::size_t outputBytes = pixels * 8;
    if (!m_driver.Check(m_driver.cuMemAlloc_v2(&src, pixels * 3), "cuMemAlloc(input)", error))
#endif
      return false;
    if (!m_driver.Check(m_driver.cuMemAlloc_v2(&dst, outputBytes), "cuMemAlloc(output)", error)) {
#ifdef ICCDEV_CUDA_GRID_TOOLS
      if (src)
#endif
        m_driver.cuMemFree_v2(src);
      return false;
    }
    if (m_src) m_driver.cuMemFree_v2(m_src);
    if (m_dst) m_driver.cuMemFree_v2(m_dst);
    m_src = src;
    m_dst = dst;
    m_allocated = pixels;
    return true;
  }

  bool EnsureTable(const float *table, unsigned grid, std::string &error) {
#ifdef ICCDEV_CUDA_GRID_TOOLS
    const unsigned channels = m_mode == Mode::Grid ? 8 : 3;
#else
    constexpr unsigned channels = 8;
#endif
    const std::size_t values = std::size_t(grid) * grid * grid * channels;
    const std::size_t bytes = values * sizeof(float);
    if (grid == m_grid &&
#ifdef ICCDEV_CUDA_GRID_TOOLS
        values == m_table.size() &&
#endif
        !std::memcmp(table, m_table.data(), bytes))
      return true;
    std::vector<float> copy(table, table + values);
    DevicePtr lut = 0;
    if (!m_driver.Check(m_driver.cuMemAlloc_v2(&lut, bytes), "cuMemAlloc(table)", error))
      return false;
    if (!m_driver.Check(m_driver.cuMemcpyHtoD_v2(lut, copy.data(), bytes), "cuMemcpyHtoD(table)", error)) {
      m_driver.cuMemFree_v2(lut);
      return false;
    }
    if (m_lut) m_driver.cuMemFree_v2(m_lut);
    m_lut = lut;
    m_table.swap(copy);
    m_grid = grid;
    ++m_tableUploads;
    m_tableBytes += bytes;
    return true;
  }

#ifdef ICCDEV_CUDA_GRID_TOOLS
  bool ApplyNodes(Function kernel, void **args, const float *src, float *dst, std::size_t pixels,
                  unsigned outputs, std::string &error) {
    const std::size_t inputBytes = src ? pixels * 3 * sizeof(float) : 0;
    const std::size_t outputBytes = pixels * outputs * sizeof(float);
    const unsigned blocks = static_cast<unsigned>(1 + (pixels - 1) / kBlockWidth);
    CurrentContext current(m_driver, m_context);
    if (!m_driver.Check(current.Status(), "cuCtxPushCurrent", error) ||
        (src && !m_driver.Check(m_driver.cuMemcpyHtoD_v2(m_src, src, inputBytes), "cuMemcpyHtoD(input)", error)) ||
        !m_driver.Check(m_driver.cuLaunchKernel(kernel, blocks, 1, 1, kBlockWidth, 1, 1,
                                                0, nullptr, args, nullptr), "cuLaunchKernel", error) ||
        !m_driver.Check(m_driver.cuMemcpyDtoH_v2(dst, m_dst, outputBytes), "cuMemcpyDtoH(output)", error))
      return false;
    if (m_diagnostics) {
      ++m_calls;
      m_pixels += pixels;
      m_h2dBytes += inputBytes;
      m_d2hBytes += outputBytes;
    }
    return true;
  }
#endif
};

PackedGpu::PackedGpu() = default;
PackedGpu::~PackedGpu() = default;

#ifdef ICCDEV_CUDA_GRID_TOOLS
bool PackedGpu::PrepareFloat(const float *table, unsigned grid, unsigned outputs,
                             std::size_t pixels, std::string &error) {
  return PrepareMode(Mode::Float, table, grid, outputs, pixels, error);
}

bool PackedGpu::PrepareMode(Mode mode, const float *table, unsigned grid, unsigned outputs,
                            std::size_t pixels, std::string &error, const float *axis, unsigned outputGrid) {
#else
bool PackedGpu::Prepare(const float *table, unsigned grid, std::size_t pixels, std::string &error) {
#endif
  error.clear();
  if (m_state)
    m_state->m_capacity = 0;
#ifdef ICCDEV_CUDA_GRID_TOOLS
  if (outputs != (mode == Mode::Grid ? 8u : 3u)) {
    error = "CUDA grid evaluation supports 8 output channels and CUDA float transforms support 3";
    return false;
  }
  if (!table || grid < 2 || grid > 255 || !pixels ||
      pixels > std::numeric_limits<std::size_t>::max() / sizeof(float) / outputs) {
#else
  if (!table || grid < 2 || grid > 255 || !pixels || pixels > std::numeric_limits<std::size_t>::max() / 8) {
#endif
    error = "Invalid CUDA table, grid size or pixel count";
    return false;
  }
  try {
    if (!m_state) {
      auto state = std::make_unique<State>();
      if (!state->Init(error))
        return false;
      m_state = std::move(state);
    }
    State &s = *m_state;
#ifdef ICCDEV_CUDA_GRID_TOOLS
    if (mode != s.m_mode) {
      s.m_allocated = 0;
      s.m_mode = mode;
    }
#endif
    if (1 + (pixels - 1) / kBlockWidth > static_cast<std::size_t>(s.m_maxBlocks)) {
      error = "CUDA packed workload exceeds the maximum launch grid";
      return false;
    }
    CurrentContext current(s.m_driver, s.m_context);
    if (!s.m_driver.Check(current.Status(), "cuCtxPushCurrent", error) ||
        !s.EnsureBuffers(pixels, error) || !s.EnsureTable(table, grid, error))
      return false;
#ifdef ICCDEV_CUDA_GRID_TOOLS
    if (mode == Mode::Grid) {
      const std::size_t bytes = outputGrid * sizeof(float);
      if (!s.m_driver.Check(s.m_driver.cuMemcpyHtoD_v2(s.m_src, axis, bytes), "cuMemcpyHtoD(axis)", error))
        return false;
      s.m_h2dBytes += bytes;
      s.m_outputGrid = outputGrid;
    }
#endif
    s.m_capacity = pixels;
    return true;
  }
  catch (const std::bad_alloc &) {
    error = "Unable to allocate host memory for the CUDA workload";
    return false;
  }
  catch (const std::length_error &) {
    error = "CUDA workload exceeds host allocation limits";
    return false;
  }
}

#ifdef ICCDEV_CUDA_GRID_TOOLS
bool PackedGpu::ApplyGrid(float *dst, std::size_t first, std::size_t count, std::string &error) {
  error.clear();
  if (!m_state || m_state->m_mode != Mode::Grid || !dst || !count || count > m_state->m_capacity) {
    error = "CUDA grid sampling requires a prepared table and valid output within capacity";
    return false;
  }
  unsigned outputGrid = m_state->m_outputGrid;
  const std::size_t total = std::size_t(outputGrid) * outputGrid * outputGrid;
  if (first > total || count > total - first) {
    error = "Requested CUDA sample block extends beyond the output grid";
    return false;
  }
  State &s = *m_state;
  unsigned long long offset = first, pixels = count;
  void *args[] = {&s.m_lut, &s.m_dst, &s.m_grid, &outputGrid, &offset, &pixels, &s.m_src};
  return s.ApplyNodes(s.m_kernel, args, nullptr, dst, count, 8, error);
}

bool PackedGpu::ApplyFloat(const float *src, float *dst, std::size_t pixels, std::string &error) {
  error.clear();
  if (!m_state || m_state->m_mode != Mode::Float || !src || !dst || !pixels || pixels > m_state->m_capacity) {
    error = "CUDA float transform requires a prepared three-output table and valid buffers within capacity";
    return false;
  }
  State &s = *m_state;
  unsigned long long count = pixels;
  void *args[] = {&s.m_lut, &s.m_src, &s.m_dst, &s.m_grid, &count};
  return s.ApplyNodes(s.m_floatKernel, args, src, dst, pixels, 3, error);
}
#else
bool PackedGpu::Apply(const unsigned char *src, unsigned char *dst, std::size_t pixels, std::string &error) {
  error.clear();
  if (!m_state || !src || !dst || !pixels || pixels > m_state->m_capacity) {
    error = "CUDA apply requires a prepared matching table and valid buffers within capacity";
    return false;
  }
  State &s = *m_state;
  CurrentContext current(s.m_driver, s.m_context);
  unsigned long long count = pixels;
  const unsigned blocks = static_cast<unsigned>(1 + (pixels - 1) / kBlockWidth);
  void *args[] = {&s.m_lut, &s.m_src, &s.m_dst, &s.m_grid, &count};
  // The synchronous read on the same default stream waits for the kernel and reports execution errors.
  if (!s.m_driver.Check(current.Status(), "cuCtxPushCurrent", error) ||
      !s.m_driver.Check(s.m_driver.cuMemcpyHtoD_v2(s.m_src, src, pixels * 3), "cuMemcpyHtoD(input)", error) ||
      !s.m_driver.Check(s.m_driver.cuLaunchKernel(s.m_kernel, blocks, 1, 1, kBlockWidth, 1, 1,
                                                  0, nullptr, args, nullptr), "cuLaunchKernel", error) ||
      !s.m_driver.Check(s.m_driver.cuMemcpyDtoH_v2(dst, s.m_dst, pixels * 8), "cuMemcpyDtoH(output)", error))
    return false;
  if (s.m_diagnostics) {
    ++s.m_calls;
    s.m_pixels += pixels;
  }
  return true;
}
#endif

unsigned PackedGpu::ContextCount() const { return m_state ? 1 : 0; }
unsigned PackedGpu::ProgramCount() const { return m_state ? 1 : 0; }
unsigned PackedGpu::TableUploadCount() const { return m_state ? m_state->m_tableUploads : 0; }
