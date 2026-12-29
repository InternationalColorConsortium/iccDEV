project(iccIisIsapi)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(SRC_ROOT "${CMAKE_SOURCE_DIR}/../..")
set(WINNT_ROOT "${SRC_ROOT}/Tools/Winnt/IccIisIsapi")
set(IIS_SAMPLE_SITE_FILES
  "${WINNT_ROOT}/index.html"
  "${WINNT_ROOT}/index.js"
  "${WINNT_ROOT}/endpoints.html"
  "${WINNT_ROOT}/error.html"
  "${WINNT_ROOT}/site.css"
  "${WINNT_ROOT}/site.js"
  "${WINNT_ROOT}/sanitize.js"
  "${WINNT_ROOT}/web.config"
)
set(IIS_SAMPLE_ASSET_DIR "${WINNT_ROOT}/assets")
if(NOT WIN32)
  return()
endif()

if(VCPKG_INSTALLED_DIR AND VCPKG_TARGET_TRIPLET)
  configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/install-iis-runtime-deps.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/install-iis-runtime-deps.cmake"
    @ONLY
  )
endif()

add_library(iccIisIsapi SHARED
  "${WINNT_ROOT}/iccIisIsapi.cpp"
  "${WINNT_ROOT}/iccIisIsapi.def"
  "${WINNT_ROOT}/IccIsapiSanitize.cpp"
  "${WINNT_ROOT}/IccIsapiHttp.cpp"
)
target_compile_features(iccIisIsapi PRIVATE cxx_std_17)
target_include_directories(iccIisIsapi PRIVATE "${WINNT_ROOT}")
target_link_libraries(iccIisIsapi PRIVATE IccProfLib2 IccXML2 Bcrypt
  nlohmann_json::nlohmann_json)
if(ENABLE_ICCJSON)
  if(NOT TARGET IccJSON2)
    message(FATAL_ERROR
      "ENABLE_ICCJSON is ON but the IccJSON2 target is not defined; "
      "iccIisIsapi requires IccJSON2 for the JSON endpoints (issue #823)")
  endif()
  target_link_libraries(iccIisIsapi PRIVATE IccJSON2)
  target_include_directories(iccIisIsapi PRIVATE
    "${SRC_ROOT}/IccJSON/IccLibJSON")
  target_compile_definitions(iccIisIsapi PRIVATE USE_ICCJSON=1)
  if(MSVC)
    # issue #823 / #1009: anchor an exported IccJSON2 symbol so MSVC ABI
    # import-library consumers, including clang-cl/lld-link, cannot silently
    # elide the IccJSON2.dll import from iccIisIsapi.dll.
    target_link_options(iccIisIsapi PRIVATE
      "/INCLUDE:??1CIccProfileJson@@UEAA@XZ")
  endif()
endif()
set_target_properties(iccIisIsapi PROPERTIES
  OUTPUT_NAME "iccIisIsapi"
  DEBUG_POSTFIX ""
)

if(WIN32)
  add_custom_command(TARGET iccIisIsapi POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory
      "$<TARGET_FILE_DIR:iccIisIsapi>/assets"
    COMMAND ${CMAKE_COMMAND} -E make_directory
      "$<TARGET_FILE_DIR:iccIisIsapi>/_tool-work"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      ${IIS_SAMPLE_SITE_FILES}
      $<TARGET_FILE_DIR:iccIisIsapi>
    COMMAND ${CMAKE_COMMAND} -E copy_directory
      "${IIS_SAMPLE_ASSET_DIR}"
      "$<TARGET_FILE_DIR:iccIisIsapi>/assets"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      $<TARGET_RUNTIME_DLLS:iccIisIsapi>
      $<TARGET_FILE_DIR:iccIisIsapi>
    COMMAND_EXPAND_LISTS)
endif()

if(ENABLE_INSTALL_RIM)
  install(TARGETS iccIisIsapi
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR} COMPONENT ${ICCDEV_RUNTIME_COMPONENT}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR} COMPONENT ${ICCDEV_RUNTIME_COMPONENT}
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR} COMPONENT ${ICCDEV_DEVELOPMENT_COMPONENT})
  install(FILES ${IIS_SAMPLE_SITE_FILES}
    DESTINATION ${CMAKE_INSTALL_BINDIR}
    COMPONENT ${ICCDEV_RUNTIME_COMPONENT})
  install(DIRECTORY "${IIS_SAMPLE_ASSET_DIR}/"
    DESTINATION "${CMAKE_INSTALL_BINDIR}/assets"
    COMPONENT ${ICCDEV_RUNTIME_COMPONENT})
  install(FILES "${WINNT_ROOT}/Install-IccIisIsapiSite.ps1"
    DESTINATION ${CMAKE_INSTALL_DATADIR}/iccdev
    COMPONENT ${ICCDEV_RUNTIME_COMPONENT})
  install(FILES "${WINNT_ROOT}/Uninstall-IccIisIsapiSite.ps1"
    DESTINATION ${CMAKE_INSTALL_DATADIR}/iccdev
    COMPONENT ${ICCDEV_RUNTIME_COMPONENT})
  install(FILES
      "${WINNT_ROOT}/Export-IccIisIsapiSite.ps1"
      "${WINNT_ROOT}/Import-IccIisIsapiSite.ps1"
      "${WINNT_ROOT}/Stress-IccIisIsapi.ps1"
      "${WINNT_ROOT}/Test-IccIisIsapiEndpoints.ps1"
    DESTINATION ${CMAKE_INSTALL_DATADIR}/iccdev
    COMPONENT ${ICCDEV_RUNTIME_COMPONENT})
  install(FILES
      "${WINNT_ROOT}/Readme.md"
      "${WINNT_ROOT}/api.md"
      "${WINNT_ROOT}/isapi-instructions.md"
      "${WINNT_ROOT}/iis-isapi.openapi.yaml"
    DESTINATION ${CMAKE_INSTALL_DOCDIR}/iccdev
    COMPONENT ${ICCDEV_RUNTIME_COMPONENT})
  if(VCPKG_INSTALLED_DIR AND VCPKG_TARGET_TRIPLET)
    install(SCRIPT "${CMAKE_CURRENT_BINARY_DIR}/install-iis-runtime-deps.cmake" COMPONENT ${ICCDEV_RUNTIME_COMPONENT})
    # The runtime installer copies the triplet's DLLs. Keep their notices
    # with the installed tools, including in standalone CPack archives.
    set(_triplet_root "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}")
    file(GLOB _port_notices LIST_DIRECTORIES false CONFIGURE_DEPENDS
      "${_triplet_root}/share/*/copyright")
    foreach(_notice IN LISTS _port_notices)
      get_filename_component(_port_dir "${_notice}" DIRECTORY)
      get_filename_component(_port "${_port_dir}" NAME)
      set(_notice_dest "${CMAKE_INSTALL_DOCDIR}/third-party-licenses/vcpkg/${_port}")
      install(FILES "${_notice}" DESTINATION "${_notice_dest}"
        COMPONENT ${ICCDEV_RUNTIME_COMPONENT})
      install(FILES "${_port_dir}/vcpkg.spdx.json" DESTINATION "${_notice_dest}"
        COMPONENT ${ICCDEV_RUNTIME_COMPONENT} OPTIONAL)
    endforeach()
  endif()
endif()

add_executable(iccIisIsapiSmoke
  "${WINNT_ROOT}/iccIisIsapiSmoke.cpp"
)
target_compile_features(iccIisIsapiSmoke PRIVATE cxx_std_17)
add_dependencies(iccIisIsapiSmoke iccIisIsapi)
if(TARGET iccPawgReport)
  add_dependencies(iccIisIsapiSmoke iccPawgReport)
endif()
set_target_properties(iccIisIsapiSmoke PROPERTIES
  OUTPUT_NAME "iccIisIsapiSmoke"
  DEBUG_POSTFIX ""
)

if(WIN32)
  add_custom_command(TARGET iccIisIsapiSmoke POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      $<TARGET_FILE:iccIisIsapi>
      $<TARGET_RUNTIME_DLLS:iccIisIsapi>
      $<TARGET_FILE_DIR:iccIisIsapiSmoke>
    COMMAND_EXPAND_LISTS)
endif()

if(ENABLE_INSTALL_RIM)
  install(TARGETS iccIisIsapiSmoke DESTINATION ${CMAKE_INSTALL_BINDIR} COMPONENT ${ICCDEV_RUNTIME_COMPONENT})
endif()
