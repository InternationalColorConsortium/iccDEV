#
# IccProfileVisualize CMakeLists.txt | iccDEV Project
# Copyright (c) 2026 The International Color Consortium. All rights reserved.
#

set(TARGET_NAME iccProfileVisualize)
set(SRC_PATH ../../../.. )
set(SRC_ROOT ${SRC_PATH}/Tools/CmdLine/IccProfileVisualize )
set(SOURCES
	"${SRC_ROOT}/iccProfileVisualize.cpp"
	"${SRC_ROOT}/MiniTIFF.cpp"
	"${SRC_ROOT}/MiniPDF.cpp"
	"${SRC_ROOT}/dataToPDF.cpp"
	"${SRC_ROOT}/dataToJSON.cpp"
)

add_executable(${TARGET_NAME} ${SOURCES})

# The CLI outputs PDF and JSON. Compile the standalone SVG writer for lint only.
option(ICCDEV_LINT_EXTRA_SOURCES "Compile standalone sources for static analysis" OFF)
if(ICCDEV_LINT_EXTRA_SOURCES)
  add_library(iccProfileVisualizeSVG OBJECT "${SRC_ROOT}/MiniSVG.cpp")
  target_link_libraries(iccProfileVisualizeSVG PRIVATE ${TARGET_LIB_ICCPROFLIB})
endif()

set_target_properties(${TARGET_NAME} PROPERTIES
  OUTPUT_NAME "iccProfileVisualize"
)

target_link_libraries(${TARGET_NAME}
  PRIVATE
    ${TARGET_LIB_ICCPROFLIB}
)

target_include_directories(${TARGET_NAME}
  PRIVATE
    ${PROJECT_ROOT_DIR}/IccProfLib
)

install(TARGETS ${TARGET_NAME} DESTINATION ${CMAKE_INSTALL_BINDIR})

# Emscripten WASM support
if(EMSCRIPTEN)
  set_target_properties(${TARGET_NAME} PROPERTIES
    SUFFIX ".js"
    LINK_FLAGS "-sMODULARIZE=1 -sINVOKE_RUN=0 -sEXPORTED_RUNTIME_METHODS=callMain,FS -sALLOW_MEMORY_GROWTH=1"
  )
endif()
