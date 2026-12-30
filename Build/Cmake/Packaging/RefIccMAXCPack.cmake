# CPack reads this module again after selecting its generator and -C configuration.
# Only binary packages have an install project. Keep the source archive name.
if(CPACK_PROJECT_CONFIG_FILE STREQUAL CMAKE_CURRENT_LIST_FILE)
  if(CPACK_INSTALL_CMAKE_PROJECTS)
    list(FIND CPACK_ICCDEV_CONFIGURATIONS "${CPACK_BUILD_CONFIG}" _config_index)
    if(_config_index EQUAL -1)
      message(FATAL_ERROR "Use cpack -C with one of: ${CPACK_ICCDEV_CONFIGURATIONS}")
    endif()
    string(REPLACE "$<CONFIG>" "${CPACK_BUILD_CONFIG}" CPACK_PACKAGE_FILE_NAME
      "${CPACK_PACKAGE_FILE_NAME}")
  endif()
  return()
endif()

set(ICCDEV_PACKAGING_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/Packaging")
set(ICCDEV_PACKAGING_BINARY_DIR "${CMAKE_CURRENT_BINARY_DIR}/Packaging")
file(MAKE_DIRECTORY "${ICCDEV_PACKAGING_BINARY_DIR}")

string(TIMESTAMP ICCDEV_BUILD_DATE_UTC "%Y-%m-%dT%H:%M:%SZ" UTC)
if(NOT GIT_COMMIT_HASH)
  set(GIT_COMMIT_HASH "unknown")
endif()

if(_is_multi_config)
  set(ICCDEV_PACKAGE_BUILD_TYPE "$<CONFIG>")
  set(CPACK_ICCDEV_CONFIGURATIONS "${CMAKE_CONFIGURATION_TYPES}")
  set(CPACK_PROJECT_CONFIG_FILE "${CMAKE_CURRENT_LIST_FILE}")
else()
  set(ICCDEV_PACKAGE_BUILD_TYPE "${CMAKE_BUILD_TYPE}")
endif()
if(CMAKE_SYSTEM_PROCESSOR)
  set(ICCDEV_PACKAGE_ARCH "${CMAKE_SYSTEM_PROCESSOR}")
else()
  set(ICCDEV_PACKAGE_ARCH "unknown-arch")
endif()

configure_file(
  "${ICCDEV_PACKAGING_SOURCE_DIR}/README.md.in"
  "${ICCDEV_PACKAGING_BINARY_DIR}/README.md"
  @ONLY
)
set(_version_file "${ICCDEV_PACKAGING_BINARY_DIR}/VERSION")
if(_is_multi_config)
  set(_version_file "${ICCDEV_PACKAGING_BINARY_DIR}/$<CONFIG>/VERSION")
  configure_file("${ICCDEV_PACKAGING_SOURCE_DIR}/VERSION.in"
    "${ICCDEV_PACKAGING_BINARY_DIR}/VERSION.in" @ONLY)
  file(GENERATE OUTPUT "${_version_file}" INPUT "${ICCDEV_PACKAGING_BINARY_DIR}/VERSION.in")
else()
  configure_file("${ICCDEV_PACKAGING_SOURCE_DIR}/VERSION.in" "${_version_file}" @ONLY)
endif()
configure_file(
  "${ICCDEV_PACKAGING_SOURCE_DIR}/GenerateToolCatalog.cmake.in"
  "${ICCDEV_PACKAGING_BINARY_DIR}/GenerateToolCatalog.cmake"
  @ONLY
)

set(ICCDEV_LICENSE_FILE "${PROJECT_ROOT_DIR}/LICENSE.md" CACHE FILEPATH "License file to include in runtime packages")
if(NOT EXISTS "${ICCDEV_LICENSE_FILE}")
  message(FATAL_ERROR "ICCDEV_LICENSE_FILE does not exist: ${ICCDEV_LICENSE_FILE}")
endif()

install(FILES
    "${ICCDEV_LICENSE_FILE}"
    "${ICCDEV_PACKAGING_BINARY_DIR}/README.md"
    "${_version_file}"
    "${ICCDEV_PACKAGING_SOURCE_DIR}/THIRD-PARTY-NOTICES.md"
  DESTINATION "${CMAKE_INSTALL_DOCDIR}"
  COMPONENT "${ICCDEV_RUNTIME_COMPONENT}"
)
install(SCRIPT "${ICCDEV_PACKAGING_BINARY_DIR}/GenerateToolCatalog.cmake"
  COMPONENT "${ICCDEV_RUNTIME_COMPONENT}"
)

set(CPACK_PACKAGE_NAME "${PACKAGE_NAME}")
set(CPACK_PACKAGE_VENDOR "International Color Consortium")
set(CPACK_PACKAGE_CONTACT "International Color Consortium <https://color.org>")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "${PACKAGE_DESCRIPTION}")
set(CPACK_PACKAGE_DESCRIPTION_FILE "${ICCDEV_PACKAGING_BINARY_DIR}/README.md")
set(CPACK_RESOURCE_FILE_LICENSE "${ICCDEV_LICENSE_FILE}")
set(CPACK_PACKAGE_VERSION "${${PROJECT_UP_NAME}_VERSION}")
set(CPACK_PACKAGE_VERSION_MAJOR "${${PROJECT_UP_NAME}_MAJOR_VERSION}")
set(CPACK_PACKAGE_VERSION_MINOR "${${PROJECT_UP_NAME}_MINOR_VERSION}")
set(CPACK_PACKAGE_VERSION_PATCH "${${PROJECT_UP_NAME}_MICRO_VERSION}.${${PROJECT_UP_NAME}_PATCH_VERSION}")

string(TOLOWER "${CMAKE_SYSTEM_NAME}" ICCDEV_PACKAGE_SYSTEM_NAME)
if(ICCDEV_PACKAGE_FLAVOR)
  set(ICCDEV_PACKAGE_FLAVOR_SUFFIX "-${ICCDEV_PACKAGE_FLAVOR}")
else()
  set(ICCDEV_PACKAGE_FLAVOR_SUFFIX "")
endif()
string(TOLOWER "${CPACK_PACKAGE_NAME}" ICCDEV_PACKAGE_BASENAME)
set(ICCDEV_PACKAGE_FILE_NAME
  "${ICCDEV_PACKAGE_BASENAME}-${CPACK_PACKAGE_VERSION}-${ICCDEV_PACKAGE_SYSTEM_NAME}-${ICCDEV_PACKAGE_ARCH}-${ICCDEV_PACKAGE_BUILD_TYPE}${ICCDEV_PACKAGE_FLAVOR_SUFFIX}"
)
set(CPACK_PACKAGE_FILE_NAME "${ICCDEV_PACKAGE_FILE_NAME}")

set(CPACK_INSTALL_CMAKE_PROJECTS
  "${CMAKE_CURRENT_BINARY_DIR};${PROJECT_NAME};${ICCDEV_RUNTIME_COMPONENT};/"
)
set(CPACK_COMPONENTS_ALL "${ICCDEV_RUNTIME_COMPONENT}")
set(CPACK_PACKAGE_CHECKSUM SHA256)

set(CPACK_GENERATOR "ZIP")
if(UNIX AND NOT APPLE)
  find_program(ICCDEV_DPKG_DEB_EXECUTABLE dpkg-deb)
  if(ICCDEV_DPKG_DEB_EXECUTABLE)
    list(APPEND CPACK_GENERATOR "DEB")
  else()
    message(STATUS "dpkg-deb not found; skipping DEB package generation")
  endif()

  find_program(ICCDEV_RPMBUILD_EXECUTABLE rpmbuild)
  if(ICCDEV_RPMBUILD_EXECUTABLE)
    list(APPEND CPACK_GENERATOR "RPM")
  else()
    message(STATUS "rpmbuild not found; skipping RPM package generation")
  endif()
endif()

set(CPACK_DEBIAN_PACKAGE_NAME "${PACKAGE_NAME}")
set(CPACK_DEBIAN_PACKAGE_SECTION "devel")
set(CPACK_DEBIAN_PACKAGE_PRIORITY "optional")
set(CPACK_DEBIAN_PACKAGE_MAINTAINER "International Color Consortium")
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
set(CPACK_DEBIAN_PACKAGE_GENERATE_SHLIBS ON)

set(CPACK_RPM_PACKAGE_NAME "${PACKAGE_NAME}")
set(CPACK_RPM_PACKAGE_GROUP "Development/Tools")
set(CPACK_RPM_PACKAGE_LICENSE "BSD-3-Clause")
set(CPACK_RPM_PACKAGE_AUTOREQ ON)

include(CPack)

# Build every configured iccDEV runtime target before CPack installs the
# runtime component. Install rules, not these dependencies, select the archive
# contents; static libraries and development files use the dev component.
add_custom_target(dist-bin
  COMMAND "${CMAKE_CPACK_COMMAND}"
    --config "${CMAKE_CURRENT_BINARY_DIR}/CPackConfig.cmake"
    -G TGZ
    -C "$<CONFIG>"
  COMMENT "Create the runtime binary tar.gz archive"
  VERBATIM
)
set(_iccdev_binary_package_targets
  ${_iccdev_tool_targets}
  iccBenchApply
  iccProfilePlot
  iccProfileVisualizePlot
  RefIccMAX
)
if(ENABLE_SHARED_LIBS)
  list(APPEND _iccdev_binary_package_targets
    IccProfLib2
    IccXML2
    IccJSON2
    IccConnect2
  )
endif()
add_custom_target(package-sha256
  COMMAND ${CMAKE_CPACK_COMMAND}
    --config "${CMAKE_CURRENT_BINARY_DIR}/CPackConfig.cmake"
    -C "$<CONFIG>"
  COMMAND ${CMAKE_COMMAND}
    -DICCDEV_SHA256_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/SHA256SUMS
    -DICCDEV_SHA256_GLOB_DIR=${CMAKE_CURRENT_BINARY_DIR}
    -DICCDEV_SHA256_PREFIX=${ICCDEV_PACKAGE_FILE_NAME}
    -P "${ICCDEV_PACKAGING_SOURCE_DIR}/WriteSha256Sums.cmake"
  COMMENT "Write SHA256SUMS for generated CPack artifacts"
  VERBATIM
)

foreach(_iccdev_binary_package_target IN LISTS _iccdev_binary_package_targets)
  if(TARGET "${_iccdev_binary_package_target}")
    add_dependencies(dist-bin "${_iccdev_binary_package_target}")
    add_dependencies(package-sha256 "${_iccdev_binary_package_target}")
  endif()
endforeach()
