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

#ifdef __APPLE__
#include <dlfcn.h>
#define ICC_CL_CALL
#else
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#define ICC_CL_CALL WINAPI
#endif

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <new>
#include <stdexcept>
#include <vector>

namespace {

// OpenCL 1.2 entry points used by the experiment. Keep the vendor SDK
// optional: resolve entry points from the native system OpenCL runtime.
using Platform = struct _cl_platform_id *;
using Device = struct _cl_device_id *;
using Context = struct _cl_context *;
using Queue = struct _cl_command_queue *;
using Program = struct _cl_program *;
using Kernel = struct _cl_kernel *;
using Buffer = struct _cl_mem *;
using Event = struct _cl_event *;
using UInt = std::uint32_t;
using Int = std::int32_t;
using Bits = std::uint64_t;
using ContextNotify = void (ICC_CL_CALL *)(const char *, const void *, size_t, void *);
using BuildNotify = void (ICC_CL_CALL *)(Program, void *);

constexpr Bits kGpu = 1u << 2;
constexpr UInt kDeviceSingleFpConfig = 0x101B;
constexpr Bits kFpDenorm = 1u << 0;
constexpr Bits kFpRoundToNearest = 1u << 2;
constexpr Bits kFpCorrectlyRoundedDivideSqrt = 1u << 7;
constexpr Bits kWriteOnly = 1u << 1;
constexpr Bits kReadOnly = 1u << 2;
constexpr Bits kCopyHostPtr = 1u << 5;
constexpr Bits kQueueProfiling = 1u << 1;
constexpr UInt kProfilingCommandStart = 0x1282;
constexpr UInt kProfilingCommandEnd = 0x1283;

#define OPENCL_API(X) \
  X(Int, clGetPlatformIDs, UInt, Platform *, UInt *) \
  X(Int, clGetDeviceIDs, Platform, Bits, UInt, Device *, UInt *) \
  X(Int, clGetDeviceInfo, Device, UInt, size_t, void *, size_t *) \
  X(Context, clCreateContext, const intptr_t *, UInt, const Device *, ContextNotify, void *, Int *) \
  X(Queue, clCreateCommandQueue, Context, Device, Bits, Int *) \
  X(Program, clCreateProgramWithSource, Context, UInt, const char **, const size_t *, Int *) \
  X(Int, clBuildProgram, Program, UInt, const Device *, const char *, BuildNotify, void *) \
  X(Int, clGetProgramBuildInfo, Program, Device, UInt, size_t, void *, size_t *) \
  X(Kernel, clCreateKernel, Program, const char *, Int *) \
  X(Buffer, clCreateBuffer, Context, Bits, size_t, void *, Int *) \
  X(Int, clSetKernelArg, Kernel, UInt, size_t, const void *) \
  X(Int, clEnqueueWriteBuffer, Queue, Buffer, UInt, size_t, size_t, const void *, UInt, const Event *, Event *) \
  X(Int, clEnqueueReadBuffer, Queue, Buffer, UInt, size_t, size_t, void *, UInt, const Event *, Event *) \
  X(Int, clEnqueueNDRangeKernel, Queue, Kernel, UInt, const size_t *, const size_t *, const size_t *, UInt, const Event *, Event *) \
  X(Int, clGetEventProfilingInfo, Event, UInt, size_t, void *, size_t *) \
  X(Int, clReleaseEvent, Event) \
  X(Int, clReleaseMemObject, Buffer) \
  X(Int, clReleaseKernel, Kernel) \
  X(Int, clReleaseProgram, Program) \
  X(Int, clReleaseCommandQueue, Queue) \
  X(Int, clReleaseContext, Context)

struct Api {
#ifdef __APPLE__
  using Module = void *;
  static auto Symbol(Module module, const char *name) { return dlsym(module, name); }
  static void Close(Module module) { dlclose(module); }
#else
  using Module = HMODULE;
  static auto Symbol(Module module, const char *name) { return GetProcAddress(module, name); }
  static void Close(Module module) { FreeLibrary(module); }
#endif
  Module m_module = nullptr;
#define DECLARE(ret, name, ...) ret (ICC_CL_CALL *name)(__VA_ARGS__) = nullptr;
  OPENCL_API(DECLARE)
#undef DECLARE

  void Unload() {
    if (m_module) {
      Close(m_module);
      m_module = nullptr;
    }
  }
  ~Api() { Unload(); }

  bool Load(std::string &error) {
    if (m_module)
      return true;
#ifdef __APPLE__
    Module module = dlopen("/System/Library/Frameworks/OpenCL.framework/OpenCL", RTLD_NOW | RTLD_LOCAL);
    if (!module) {
      const char *reason = dlerror();
      error = reason ? reason : "System OpenCL framework unavailable";
      return false;
    }
#else
    Module module = LoadLibraryExW(L"OpenCL.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!module) {
      error = "System OpenCL.dll unavailable (Windows error " + std::to_string(GetLastError()) + ")";
      return false;
    }
#endif
#define RESOLVE(ret, name, ...) \
    { \
      auto address = Symbol(module, #name); \
      if (!address) { \
        error = "System OpenCL runtime lacks " #name; \
        Close(module); \
        return false; \
      } \
      static_assert(sizeof(address) == sizeof(name), "OpenCL function pointer size mismatch"); \
      std::memcpy(&name, &address, sizeof(name)); \
    }
    OPENCL_API(RESOLVE)
#undef RESOLVE
    m_module = module;
    return true;
  }
};
#undef OPENCL_API
#undef ICC_CL_CALL

bool Check(Int status, const char *operation, std::string &error) {
  if (status == 0)
    return true;
  error = std::string(operation) + " returned OpenCL error " + std::to_string(status);
  return false;
}

enum class Profiling { Off, Host, Device };

Profiling ReadProfilingMode() {
  const char *value = std::getenv("ICCDEV_GPU_PHASES");
  if (value && !std::strcmp(value, "1")) return Profiling::Device;
  if (value && !std::strcmp(value, "host")) return Profiling::Host;
  return Profiling::Off;
}

struct PhaseTimes {
  Profiling mode = ReadProfilingMode();
  bool enabled() const { return mode != Profiling::Off; }
  bool device() const { return mode == Profiling::Device; }
  double driverLoad = 0, enumeration = 0, contextQueue = 0, build = 0;
  double buffersTable = 0, cleanup = 0, write = 0, enqueue = 0, read = 0, query = 0;
  double h2d = 0, kernel = 0, d2h = 0;
  unsigned long long calls = 0, pixels = 0, h2dBytes = 0, d2hBytes = 0;
};

class HostPhase {
  using Clock = std::chrono::steady_clock;
public:
  HostPhase(bool enabled, double &total) : m_enabled(enabled), m_total(total) {
    if (m_enabled) m_start = Clock::now();
  }
  ~HostPhase() {
    if (m_enabled)
      m_total += std::chrono::duration<double, std::milli>(Clock::now() - m_start).count();
  }
private:
  bool m_enabled;
  double &m_total;
  Clock::time_point m_start;
};

// Read timestamps only after the blocking read has completed on this in-order queue.
// The intervals are execution times on the device clock, nested inside host wall time.
bool DeviceMilliseconds(Api &api, Event event, double &ms, std::string &error) {
  Bits start = 0, end = 0;
  if (!Check(api.clGetEventProfilingInfo(event, kProfilingCommandStart, sizeof(start), &start, nullptr),
             "clGetEventProfilingInfo(start)", error) ||
      !Check(api.clGetEventProfilingInfo(event, kProfilingCommandEnd, sizeof(end), &end, nullptr),
             "clGetEventProfilingInfo(end)", error))
    return false;
  if (end < start) {
    error = "OpenCL profiling returned a reversed command interval";
    return false;
  }
  ms += static_cast<double>(end - start) / 1.0e6;
  return true;
}

struct ProfileEvents {
  Api &api;
  PhaseTimes &times;
  Event write = nullptr, kernel = nullptr, read = nullptr;
  ~ProfileEvents() {
    if (write || kernel || read) {
      HostPhase release(true, times.query);
      if (read) api.clReleaseEvent(read);
      if (kernel) api.clReleaseEvent(kernel);
      if (write) api.clReleaseEvent(write);
    }
  }
};

// Matches CIccCLUT::Interp3d and the RGB8 decoder and encoder in iccApplyProfiles.
// Passing the grid size as an argument also allows a new grid to reuse the program.
constexpr char kSource[] = R"CLC(
#pragma OPENCL FP_CONTRACT OFF
#ifdef PACKED
typedef uchar sample_t;
#else
typedef float sample_t;
#endif
inline float gridCoord(float value, int grid) {
  float x = value * (grid-1);
  return x > 0.0f ? fmin(x, (float)(grid-1)) : 0.0f;
}
__kernel void interp(__global const float *table, __global const sample_t *src,
                     __global sample_t *dst, int grid
#ifdef GRID_INPUT
                     , uint outputGrid, ulong first
#endif
                     )
{
  size_t pixel = get_global_id(0);
  dst += pixel * OUTS;
#ifdef GRID_INPUT
  ulong ordinal = first + pixel;
  float rx = src[ordinal / (outputGrid*outputGrid)];
  float ry = src[(ordinal / outputGrid) % outputGrid];
  float rz = src[ordinal % outputGrid];
#else
  src += pixel * 3;
#ifdef PACKED
  float rx = (float)src[0] / 255.0f, ry = (float)src[1] / 255.0f, rz = (float)src[2] / 255.0f;
#else
  float rx = src[0], ry = src[1], rz = src[2];
#endif
#endif
  float x = gridCoord(rx,grid), y = gridCoord(ry,grid), z = gridCoord(rz,grid);
  int ix = min((int)x, grid-2), iy = min((int)y, grid-2), iz = min((int)z, grid-2);
  float u = x-ix, t = y-iy, s = z-iz;
  float nu = 1.0f-u, nt = 1.0f-t, ns = 1.0f-s;
  float w0 = ns*nt*nu, w1 = ns*nt*u, w2 = ns*t*nu, w3 = ns*t*u;
  float w4 = s*nt*nu, w5 = s*nt*u, w6 = s*t*nu, w7 = s*t*u;
  const size_t dz = OUTS, dy = dz*grid, dx = dy*grid;
  table += ix*dx + iy*dy + iz*dz;
  for (int c=0; c<OUTS; c++) {
#ifdef APPLE_ARM_PACKED_FMA
    // Apple Clang's arm64 CIccCLUT::Interp3d rounds the second product
    // first, then folds the first and remaining six products into it.
    // Match that order and the CLI encoder at byte-rounding boundaries.
    float v = fma(table[c], w0, table[dx+c]*w1);
    v = fma(table[dy+c], w2, v);
    v = fma(table[dx+dy+c], w3, v);
    v = fma(table[dz+c], w4, v);
    v = fma(table[dx+dz+c], w5, v);
    v = fma(table[dy+dz+c], w6, v);
    v = fma(table[dx+dy+dz+c], w7, v);
#else
    float v = table[c]*w0 + table[dx+c]*w1 + table[dy+c]*w2
            + table[dx+dy+c]*w3 + table[dz+c]*w4 + table[dx+dz+c]*w5
            + table[dy+dz+c]*w6 + table[dx+dy+dz+c]*w7;
#endif
#ifdef PACKED
    float unit = v > 0.0f ? fmin(v, 1.0f) : 0.0f;
#ifdef APPLE_ARM_PACKED_FMA
    dst[c] = convert_uchar_rtz(fma(unit, 255.0f, 0.5f));
#else
    dst[c] = convert_uchar_rtz(unit * 255.0f + 0.5f);
#endif
#else
    dst[c] = v;
#endif
  }
}
)CLC";

} // namespace

struct PackedGpu::State {
  PhaseTimes m_times;
  Api m_api;
  Device m_device = nullptr;
  Context m_context = nullptr;
  Queue m_queue = nullptr;
  Kernel m_kernel = nullptr;
  Buffer m_lut = nullptr, m_src = nullptr, m_dst = nullptr;
  std::vector<float> m_table;
  size_t m_capacity = 0;
  size_t m_srcBytes = 0, m_dstBytes = 0;
  unsigned m_outputs = 0;
  unsigned m_outputGrid = 0;
  Mode m_mode = Mode::Packed;
  bool m_prepared = false;
  unsigned m_contextCount = 0, m_programCount = 0, m_tableUploadCount = 0;

  ~State() {
    {
      HostPhase cleanup(m_times.enabled(), m_times.cleanup);
      // Each successful Run ends in a blocking read, so the queue is drained.
      if (m_dst) m_api.clReleaseMemObject(m_dst);
      if (m_src) m_api.clReleaseMemObject(m_src);
      if (m_lut) m_api.clReleaseMemObject(m_lut);
      if (m_kernel) m_api.clReleaseKernel(m_kernel);
      if (m_queue) m_api.clReleaseCommandQueue(m_queue);
      if (m_context) m_api.clReleaseContext(m_context);
      m_api.Unload();
    }
    if (m_times.enabled() && m_contextCount) {
      const PhaseTimes &t = m_times;
      const char *mode = m_mode == Mode::Packed ? "packed" : m_mode == Mode::Grid ? "grid" : "float";
      std::fprintf(stderr,
          "{\"event\":\"opencl_phases\",\"mode\":\"%s\",\"device_profiling\":%s,"
          "\"calls\":%llu,\"pixels\":%llu,\"contexts\":%u,\"programs\":%u,\"table_uploads\":%u,"
          "\"h2d_bytes\":%llu,\"d2h_bytes\":%llu,"
          "\"driver_load_ms\":%.6f,\"enumeration_ms\":%.6f,\"context_queue_ms\":%.6f,"
          "\"program_build_ms\":%.6f,\"buffers_table_ms\":%.6f,\"cleanup_ms\":%.6f,"
          "\"write_host_ms\":%.6f,\"enqueue_host_ms\":%.6f,\"read_host_ms\":%.6f,"
          "\"event_query_ms\":%.6f,\"h2d_device_ms\":%.6f,\"kernel_device_ms\":%.6f,"
          "\"d2h_device_ms\":%.6f}\n",
          mode, t.device() ? "true" : "false", t.calls, t.pixels, m_contextCount,
          m_programCount, m_tableUploadCount, t.h2dBytes, t.d2hBytes,
          t.driverLoad, t.enumeration, t.contextQueue, t.build, t.buffersTable, t.cleanup,
          t.write, t.enqueue, t.read, t.query, t.h2d, t.kernel, t.d2h);
    }
  }

  bool InitDevice(Mode mode, std::string &error) {
    int requested;
    if (!ReadDeviceIndex(requested, error))
      return false;
    // DeviceLink grids serialize FP32 samples directly, including subnormals.
    const Bits requiredFp = mode == Mode::Grid ? (kFpDenorm | kFpRoundToNearest) :
                            mode == Mode::Packed ? kFpCorrectlyRoundedDivideSqrt : 0;
    const char *fpRequirement = mode == Mode::Grid ? "FP32 denormals and round-to-nearest" :
                                                    "correctly rounded FP32 division";
    bool skippedFp = false;
    {
      HostPhase load(m_times.enabled(), m_times.driverLoad);
      if (!m_api.Load(error))
        return false;
    }
    HostPhase enumeration(m_times.enabled(), m_times.enumeration);
    UInt count = 0;
    if (!Check(m_api.clGetPlatformIDs(0, nullptr, &count), "clGetPlatformIDs", error))
      return false;
    if (count) {
      std::vector<Platform> platforms(count);
      if (!Check(m_api.clGetPlatformIDs(count, platforms.data(), nullptr), "clGetPlatformIDs", error))
        return false;
      for (Platform platform : platforms) {
        UInt devices = 0;
        Int rc = m_api.clGetDeviceIDs(platform, kGpu, 0, nullptr, &devices);
        if (rc == -1) // CL_DEVICE_NOT_FOUND
          continue;
        if (!Check(rc, "clGetDeviceIDs", error))
          return false;
        if (!devices)
          continue;
        std::vector<Device> ids(devices);
        if (!Check(m_api.clGetDeviceIDs(platform, kGpu, devices, ids.data(), nullptr),
                   "clGetDeviceIDs", error))
          return false;
        for (Device device : ids) {
          // Explicit ordinals count every GPU, even those we would skip.
          if (requested > 0) {
            --requested;
            continue;
          }
          if (requiredFp) {
            Bits config = 0;
            if (!Check(m_api.clGetDeviceInfo(device, kDeviceSingleFpConfig, sizeof(config), &config, nullptr),
                       "clGetDeviceInfo(CL_DEVICE_SINGLE_FP_CONFIG)", error))
              return false;
            if ((config & requiredFp) != requiredFp) {
              if (requested == 0) {
                error = std::string("Selected OpenCL GPU lacks ") + fpRequirement;
                return false;
              }
              skippedFp = true;
              continue;
            }
          }
          m_device = device;
          break;
        }
        if (!m_device)
          continue;
        if (m_times.enabled()) {
          constexpr UInt kDeviceName = 0x102B;
          char name[256] = {};
          if (!Check(m_api.clGetDeviceInfo(m_device, kDeviceName, sizeof(name), name, nullptr),
                     "clGetDeviceInfo(name)", error))
            return false;
          std::fprintf(stderr, "iccdev-opencl-gpu %.*s\n", int(sizeof(name) - 1), name);
        }
        return true;
      }
    }
    if (skippedFp)
      error = std::string("No OpenCL GPU with ") + fpRequirement;
    else
      error = requested < 0 ? "No OpenCL GPU found" : "ICCDEV_GPU_DEVICE is outside the OpenCL GPU list";
    return false;
  }

  bool InitKernel(Mode mode, unsigned outputs, std::string &error) {
    if (m_kernel && mode == m_mode && outputs == m_outputs)
      return true;
    if (!m_device && !InitDevice(mode, error))
      return false;
    Int rc = 0;
    {
      HostPhase setup(m_times.enabled(), m_times.contextQueue);
      if (!m_context) {
        m_context = m_api.clCreateContext(nullptr, 1, &m_device, nullptr, nullptr, &rc);
        if (!Check(rc, "clCreateContext", error))
          return false;
        ++m_contextCount;
      }
      if (!m_queue) {
        m_queue = m_api.clCreateCommandQueue(m_context, m_device, m_times.device() ? kQueueProfiling : 0, &rc);
        if (!Check(rc, "clCreateCommandQueue", error))
          return false;
      }
    }

    HostPhase build(m_times.enabled(), m_times.build);
    const char *source = kSource;
    Program program = m_api.clCreateProgramWithSource(m_context, 1, &source, nullptr, &rc);
    if (!Check(rc, "clCreateProgramWithSource", error))
      return false;
    std::unique_ptr<_cl_program, decltype(m_api.clReleaseProgram)> owner(program, m_api.clReleaseProgram);
    std::string options = "-cl-std=CL1.2 -DOUTS=" + std::to_string(outputs);
    if (mode == Mode::Packed) {
      options += " -DPACKED -cl-fp32-correctly-rounded-divide-sqrt";
#if defined(__APPLE__) && defined(__aarch64__)
      options += " -DAPPLE_ARM_PACKED_FMA";
#endif
    }
    if (mode == Mode::Grid) options += " -DGRID_INPUT";
    rc = m_api.clBuildProgram(program, 1, &m_device, options.c_str(), nullptr, nullptr);
    if (!Check(rc, "clBuildProgram", error)) {
      constexpr UInt kBuildLog = 0x1183;
      size_t size = 0;
      if (!m_api.clGetProgramBuildInfo(program, m_device, kBuildLog, 0, nullptr, &size) &&
          size && size <= 1024 * 1024) {
        std::vector<char> log(size + 1);
        if (!m_api.clGetProgramBuildInfo(program, m_device, kBuildLog, size, log.data(), nullptr))
          error += std::string("\n") + log.data();
      }
      return false;
    }
    ++m_programCount;
    Kernel next = m_api.clCreateKernel(program, "interp", &rc);
    if (!Check(rc, "clCreateKernel", error))
      return false;
    if (m_kernel) m_api.clReleaseKernel(m_kernel);
    m_kernel = next;
    m_mode = mode;
    m_outputs = outputs;
    return true;
  }

  bool EnsureBuffers(size_t pixels, std::string &error) {
    size_t size = m_mode == Mode::Packed ? 1 : sizeof(float);
    // A grid reuses one axis (at most 255 floats) across all blocks.
    size_t inBytes = (m_mode == Mode::Grid ? 255 : pixels * 3) * size;
    size_t outBytes = pixels * m_outputs * size;
    if (inBytes <= m_srcBytes && outBytes <= m_dstBytes)
      return true;
    Int rc = 0;
    Buffer src = m_api.clCreateBuffer(m_context, kReadOnly, inBytes, nullptr, &rc);
    if (!Check(rc, "clCreateBuffer(input)", error))
      return false;
    Buffer dst = m_api.clCreateBuffer(m_context, kWriteOnly, outBytes, nullptr, &rc);
    if (!Check(rc, "clCreateBuffer(output)", error)) {
      m_api.clReleaseMemObject(src);
      return false;
    }
    if (m_src) m_api.clReleaseMemObject(m_src);
    if (m_dst) m_api.clReleaseMemObject(m_dst);
    m_src = src;
    m_dst = dst;
    m_srcBytes = inBytes;
    m_dstBytes = outBytes;
    return true;
  }

  bool EnsureTable(const float *table, unsigned grid, std::string &error) {
    size_t count = size_t(grid) * grid * grid * m_outputs;
    size_t bytes = count * sizeof(float);
    // A later config may use a different table at a recycled host address.
    if (count == m_table.size() && std::memcmp(table, m_table.data(), bytes) == 0)
      return true;
    std::vector<float> copy(table, table + count);
    Int rc = 0;
    Buffer lut = m_api.clCreateBuffer(m_context, kReadOnly | kCopyHostPtr, bytes, copy.data(), &rc);
    if (!Check(rc, "clCreateBuffer(table)", error))
      return false;
    if (m_lut) m_api.clReleaseMemObject(m_lut);
    m_lut = lut;
    m_table.swap(copy);
    ++m_tableUploadCount;
    return true;
  }
};

PackedGpu::PackedGpu() = default;
PackedGpu::~PackedGpu() = default;

bool PackedGpu::Prepare(const float *table, unsigned grid, size_t pixels, std::string &error) {
  return PrepareMode(Mode::Packed, table, grid, 8, pixels, error);
}

bool PackedGpu::PrepareFloat(const float *table, unsigned grid, unsigned outputs, size_t pixels,
                             std::string &error) {
  return PrepareMode(Mode::Float, table, grid, outputs, pixels, error);
}

bool PackedGpu::PrepareMode(Mode mode, const float *table, unsigned grid, unsigned outputs,
                            size_t pixels, std::string &error, const float *axis, unsigned outputGrid) {
  error.clear();
  if (m_state)
    m_state->m_prepared = false;
  size_t maxBytes = std::numeric_limits<size_t>::max();
  size_t sampleSize = mode == Mode::Packed ? 1 : sizeof(float);
  if (!table || grid < 2 || grid > 255 || !pixels || !outputs || outputs > 65535 ||
      pixels > maxBytes / sampleSize / 3 || pixels > maxBytes / sampleSize / outputs ||
      size_t(grid) * grid * grid > maxBytes / sizeof(float) / outputs) {
    error = "Invalid GPU table, grid size, channel count or pixel count";
    return false;
  }
  try {
    // Device selection depends on the mode's floating-point requirements.
    if (!m_state || m_state->m_mode != mode) {
      m_state = std::make_unique<State>();
      m_state->m_mode = mode;
    }
    State &s = *m_state;
    if (!s.InitKernel(mode, outputs, error))
      return false;
    HostPhase prep(s.m_times.enabled(), s.m_times.buffersTable);
    if (!s.EnsureBuffers(pixels, error) ||
        !s.EnsureTable(table, grid, error))
      return false;
    if (mode == Mode::Grid) {
      const size_t bytes = outputGrid * sizeof(float);
      if (!Check(s.m_api.clEnqueueWriteBuffer(s.m_queue, s.m_src, 1, 0, bytes,
                 axis, 0, nullptr, nullptr), "clEnqueueWriteBuffer(axis)", error))
        return false;
      s.m_times.h2dBytes += bytes;
      s.m_outputGrid = outputGrid;
    }

    const Int gridArg = static_cast<Int>(grid);
    if (!Check(s.m_api.clSetKernelArg(s.m_kernel, 0, sizeof(Buffer), &s.m_lut), "clSetKernelArg(table)", error) ||
        !Check(s.m_api.clSetKernelArg(s.m_kernel, 1, sizeof(Buffer), &s.m_src), "clSetKernelArg(input)", error) ||
        !Check(s.m_api.clSetKernelArg(s.m_kernel, 2, sizeof(Buffer), &s.m_dst), "clSetKernelArg(output)", error) ||
        !Check(s.m_api.clSetKernelArg(s.m_kernel, 3, sizeof(gridArg), &gridArg), "clSetKernelArg(grid)", error))
      return false;
    s.m_prepared = true;
    s.m_capacity = pixels;
    return true;
  }
  catch (const std::bad_alloc &) {
    error = "Unable to allocate host memory for the GPU workload";
    return false;
  }
  catch (const std::length_error &) {
    error = "GPU workload exceeds host allocation limits";
    return false;
  }
}

bool PackedGpu::Apply(const unsigned char *src, unsigned char *dst, size_t pixels, std::string &error) {
  return Run(Mode::Packed, src, dst, pixels, error);
}

bool PackedGpu::ApplyFloat(const float *src, float *dst, size_t pixels, std::string &error) {
  return Run(Mode::Float, src, dst, pixels, error);
}

bool PackedGpu::ApplyGrid(float *dst, size_t first, size_t count, std::string &error) {
  if (!m_state || !m_state->m_prepared || m_state->m_mode != Mode::Grid) {
    error = "Grid sampling requires a prepared GPU grid";
    return false;
  }
  const UInt outputGrid = m_state->m_outputGrid;
  size_t total = size_t(outputGrid) * outputGrid * outputGrid;
  if (first > total || count > total - first) {
    error = "Requested GPU sample block extends beyond the output grid";
    return false;
  }
  State &s = *m_state;
  const std::uint64_t start = first;
  {
    HostPhase args(s.m_times.enabled(), s.m_times.enqueue);
    if (!Check(s.m_api.clSetKernelArg(s.m_kernel, 4, sizeof(outputGrid), &outputGrid), "clSetKernelArg(outputGrid)", error) ||
        !Check(s.m_api.clSetKernelArg(s.m_kernel, 5, sizeof(start), &start), "clSetKernelArg(first)", error))
      return false;
  }
  return Run(Mode::Grid, nullptr, dst, count, error);
}

bool PackedGpu::Run(Mode mode, const void *src, void *dst, size_t pixels, std::string &error) {
  error.clear();
  if (!m_state || !m_state->m_prepared || m_state->m_mode != mode || (!src && mode != Mode::Grid) ||
      !dst || !pixels || pixels > m_state->m_capacity) {
    error = "GPU apply requires a prepared matching table and valid buffers within capacity";
    return false;
  }
  State &s = *m_state;
  const size_t size = mode == Mode::Packed ? 1 : sizeof(float);
  const size_t srcBytes = src ? pixels * 3 * size : 0;
  const size_t dstBytes = pixels * s.m_outputs * size;
  PhaseTimes &t = s.m_times;
  ProfileEvents events{s.m_api, t};
  if (src) {
    HostPhase write(t.enabled(), t.write);
    if (!Check(s.m_api.clEnqueueWriteBuffer(s.m_queue, s.m_src, 1, 0, srcBytes,
               src, 0, nullptr, t.device() ? &events.write : nullptr), "clEnqueueWriteBuffer", error))
      return false;
  }
  {
    HostPhase submit(t.enabled(), t.enqueue);
    if (!Check(s.m_api.clEnqueueNDRangeKernel(s.m_queue, s.m_kernel, 1, nullptr, &pixels, nullptr,
               0, nullptr, t.device() ? &events.kernel : nullptr), "clEnqueueNDRangeKernel", error))
      return false;
  }
  {
    // Blocking on this read includes waiting for the preceding kernel.
    HostPhase read(t.enabled(), t.read);
    if (!Check(s.m_api.clEnqueueReadBuffer(s.m_queue, s.m_dst, 1, 0, dstBytes,
               dst, 0, nullptr, t.device() ? &events.read : nullptr), "clEnqueueReadBuffer", error))
      return false;
  }
  if (t.device()) {
    HostPhase query(true, t.query);
    if ((src && !DeviceMilliseconds(s.m_api, events.write, t.h2d, error)) ||
        !DeviceMilliseconds(s.m_api, events.kernel, t.kernel, error) ||
        !DeviceMilliseconds(s.m_api, events.read, t.d2h, error))
      return false;
  }
  if (t.enabled()) {
    ++t.calls;
    t.pixels += pixels;
    t.h2dBytes += srcBytes;
    t.d2hBytes += dstBytes;
  }
  return true;
}

unsigned PackedGpu::ContextCount() const { return m_state ? m_state->m_contextCount : 0; }
unsigned PackedGpu::ProgramCount() const { return m_state ? m_state->m_programCount : 0; }
unsigned PackedGpu::TableUploadCount() const { return m_state ? m_state->m_tableUploadCount : 0; }
