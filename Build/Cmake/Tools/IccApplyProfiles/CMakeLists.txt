#
# IccApplyProfiles CMakeLists.txt | DemoIccMAX Project
# Copyright (c) 2024-2025 The International Color Consortium. All rights reserved.
#
#
# Last Updated: 10-AUGUST-2025 at 1500Z by David Hoyt
#
# Changes: 	Fixups for ApplyNamedCmm & NamedProfiles CMakeLists.txt
#               Updated to link against IccConnect2 library

if(NOT TARGET iccApplyProfiles)
  # Top of repo is two dirs above Build/Cmake
  set(SRC_ROOT "${CMAKE_SOURCE_DIR}/../..")

  # Find deps
  find_package(nlohmann_json CONFIG REQUIRED) # provides nlohmann_json::nlohmann_json
  # If TIFF wasn't already found/created elsewhere, this makes sure we have either the target or the plain var
  if(NOT TARGET TIFF::TIFF AND NOT TIFF_LIBRARY)
    find_package(TIFF REQUIRED)
  endif()

  set(SOURCES
    "${SRC_ROOT}/Tools/CmdLine/IccApplyProfiles/iccApplyProfiles.cpp"
    "${SRC_ROOT}/Tools/CmdLine/IccApplyProfiles/TiffImg.cpp"
  )

  foreach(f IN LISTS SOURCES)
    if(NOT EXISTS "${f}")
      message(FATAL_ERROR "iccApplyProfiles: missing source: ${f}")
    endif()
  endforeach()

  set(TARGET_NAME iccApplyProfiles)
  add_executable(${TARGET_NAME} ${SOURCES})
  if(ICCDEV_LOCAL_PACKED_CPU)
    target_compile_definitions(${TARGET_NAME} PRIVATE ICCDEV_LOCAL_PACKED_CPU=1)
  endif()
  if(ICCDEV_LOCAL_PACKED_GPU OR (ICCDEV_LOCAL_PACKED_CPU AND (WIN32 OR CMAKE_SYSTEM_NAME STREQUAL "Linux")))
    set(_gpu_dir "${SRC_ROOT}/Tools/CmdLine/IccApplyProfiles")
    target_sources(${TARGET_NAME} PRIVATE "${_gpu_dir}/PackedGpuProfile.cpp")
    target_compile_definitions(${TARGET_NAME} PRIVATE ICCDEV_GPU_IMAGE_CONFIG=1)
  endif()
  if(ICCDEV_LOCAL_PACKED_GPU)
    target_compile_definitions(${TARGET_NAME} PRIVATE ICCDEV_LOCAL_PACKED_GPU=1)
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
      # The RTX 3060 experiment uses the installed driver API and Clang's NVPTX
      # backend. Building the CPU CLI does not require a CUDA toolkit.
      find_program(ICCDEV_PTX_CLANG NAMES clang-22 clang++-22 REQUIRED)
      set(_kernel "${_gpu_dir}/PackedGpuKernel.cu")
      set(_ptx "${CMAKE_CURRENT_BINARY_DIR}/PackedGpuKernel.ptx")
      set(_header "${CMAKE_CURRENT_BINARY_DIR}/PackedGpuCudaPtx.h")
      set(_embed "${CMAKE_CURRENT_LIST_DIR}/EmbedPtx.cmake")
      add_custom_command(
        OUTPUT "${_header}"
        BYPRODUCTS "${_ptx}"
        COMMAND "${ICCDEV_PTX_CLANG}" -x cuda --cuda-device-only --cuda-gpu-arch=sm_86
                -Xclang -target-feature -Xclang +ptx71 -O2 -ffp-contract=off
                -S -nocudainc -nocudalib "${_kernel}" -o "${_ptx}"
        COMMAND "${CMAKE_COMMAND}" "-DPTX=${_ptx}" "-DHEADER=${_header}" -P "${_embed}"
        DEPENDS "${_kernel}" "${_embed}"
        COMMENT "Compiling and embedding the experimental sm_86 packed TIFF kernel"
        VERBATIM)
      target_sources(${TARGET_NAME} PRIVATE "${_gpu_dir}/PackedGpuCuda.cpp" "${_header}")
      target_include_directories(${TARGET_NAME} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
      target_compile_definitions(${TARGET_NAME} PRIVATE ICCDEV_PACKED_GPU_CUDA=1)
      target_link_libraries(${TARGET_NAME} PRIVATE ${CMAKE_DL_LIBS})
    else()
      target_sources(${TARGET_NAME} PRIVATE "${_gpu_dir}/PackedGpu.cpp")
    endif()
  endif()
  if(ICCDEV_ENABLE_TELEMETRY)
    target_compile_definitions(${TARGET_NAME} PRIVATE ICCDEV_TELEMETRY=1)
  endif()
  if(ICCDEV_ENABLE_APPLY_BATCH_TIMING)
    target_compile_definitions(${TARGET_NAME} PRIVATE ICC_APPLY_BATCH_TIMING=1)
  endif()

  # Normalize TIFF link name
  if(TARGET TIFF::TIFF)
    set(_TIFF_LIB TIFF::TIFF)
  else()
    set(_TIFF_LIB ${TIFF_LIBRARY})
  endif()

  target_link_libraries(${TARGET_NAME}
    PRIVATE
      ${TARGET_LIB_ICCPROFLIB}
      ${TARGET_LIB_ICCCONNECT}
      ${_TIFF_LIB}
      nlohmann_json::nlohmann_json
  )

  if(ENABLE_INSTALL_RIM)
    install(TARGETS ${TARGET_NAME} DESTINATION ${CMAKE_INSTALL_BINDIR})
  endif()
else()
  message(WARNING "Target iccApplyProfiles already exists. Skipping duplicate addition.")
endif()
