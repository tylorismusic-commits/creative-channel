cmake_minimum_required(VERSION 3.16)
# Read the version from src/version.hpp so the CLAP descriptor, LV2 metadata
# and generated bundles always agree.
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/src/version.hpp" _ccs_version_line
     REGEX "kVersion[ \t]*=[ \t]*\"")
string(REGEX MATCH "([0-9]+)\\.([0-9]+)\\.([0-9]+)" _ccs_version
       "${_ccs_version_line}")
if(NOT _ccs_version)
  message(FATAL_ERROR "could not read the version from src/version.hpp")
endif()
project(creative_channel VERSION ${CMAKE_MATCH_1}.${CMAKE_MATCH_2}.${CMAKE_MATCH_3}
        LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()
include(GNUInstallDirs)

set(HEARTH_DSP_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/hearth-dsp"
    CACHE PATH "Path to the hearth-dsp checkout")
if(NOT EXISTS "${HEARTH_DSP_DIR}/include/hdsp/hdsp.hpp")
  message(FATAL_ERROR "hearth-dsp not found at ${HEARTH_DSP_DIR}")
endif()

set(CLAP_DIR "${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_LIBDIR}/clap"
    CACHE PATH "Directory where the CLAP bundle is installed")
set(LV2_DIR "${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_LIBDIR}/lv2"
    CACHE PATH "Directory where the LV2 bundle is installed")
set(CLAP_INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/clap/include"
    CACHE PATH "Directory containing the CLAP headers")

enable_testing()
find_package(Threads REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(LV2 REQUIRED IMPORTED_TARGET lv2)
pkg_check_modules(CAIRO REQUIRED IMPORTED_TARGET cairo)
pkg_check_modules(FREETYPE REQUIRED IMPORTED_TARGET freetype2)
pkg_check_modules(X11 REQUIRED IMPORTED_TARGET x11)

# Header-only DSP, parameter table and model pool.
add_library(ccs_sources INTERFACE)
target_include_directories(ccs_sources INTERFACE
  "${CMAKE_CURRENT_SOURCE_DIR}/src"
  "${HEARTH_DSP_DIR}/include"
  "${CMAKE_CURRENT_SOURCE_DIR}/third_party/dusk-4k"
  "${CMAKE_CURRENT_SOURCE_DIR}/third_party/suite-pool/eq")
# Dusk 4K EQ core (vendored from Suite Channel; GPL-3.0, see PROVENANCE.txt).
set(CCS_DSP_SOURCES third_party/dusk-4k/FourKEQDSP.cpp)

# Cairo editor panel shared by the CLAP editor, the LV2 UI and previews.
add_library(ccs_panel STATIC src/ui/panel.cpp)
set_target_properties(ccs_panel PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_link_libraries(ccs_panel PUBLIC ccs_sources PkgConfig::CAIRO
  PkgConfig::FREETYPE)
target_include_directories(ccs_panel PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")

# Fonts shipped next to the CLAP (CreativeChannelSuite.resources/).
file(COPY "${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/"
     DESTINATION "${CMAKE_CURRENT_BINARY_DIR}/CreativeChannelSuite.resources")

# ----------------------------------------------------------------- CLAP ----
add_library(creative_channel MODULE src/clap/creative_channel_clap.cpp
  ${CCS_DSP_SOURCES})
target_link_libraries(creative_channel PRIVATE
  ccs_panel PkgConfig::X11 Threads::Threads ${CMAKE_DL_LIBS})
target_include_directories(creative_channel PRIVATE
  "${CMAKE_CURRENT_SOURCE_DIR}/src" "${CLAP_INCLUDE_DIR}")
set_target_properties(creative_channel PROPERTIES
  PREFIX ""
  OUTPUT_NAME "CreativeChannelSuite"
  SUFFIX ".clap"
  CXX_VISIBILITY_PRESET hidden
  VISIBILITY_INLINES_HIDDEN YES)

# ------------------------------------------------------------------ LV2 ----
add_library(creative_channel_lv2 MODULE src/creative_channel_lv2.cpp
  ${CCS_DSP_SOURCES})
target_link_libraries(creative_channel_lv2 PRIVATE ccs_sources PkgConfig::LV2)
set_target_properties(creative_channel_lv2 PROPERTIES
  PREFIX "" OUTPUT_NAME "creative_channel" SUFFIX ".so"
  CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN YES)

add_library(creative_channel_ui MODULE src/ui/lv2_ui.cpp)
target_link_libraries(creative_channel_ui PRIVATE
  ccs_panel PkgConfig::LV2 PkgConfig::X11 ${CMAKE_DL_LIBS})
set_target_properties(creative_channel_ui PROPERTIES
  PREFIX "" OUTPUT_NAME "creative_channel_ui" SUFFIX ".so"
  CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN YES)

# ------------------------------------------------------------ TTL output ---
add_executable(ccs_ttl_gen tools/gen_ttl.cpp)
target_link_libraries(ccs_ttl_gen PRIVATE ccs_sources)
add_test(NAME ccs_ttl
  COMMAND ccs_ttl_gen --check --root "${CMAKE_CURRENT_SOURCE_DIR}")

# ---------------------------------------------------------- tests/tools ----
add_executable(ccs_ui_preview test/ui_preview.cpp)
target_link_libraries(ccs_ui_preview PRIVATE ccs_panel)
target_compile_options(ccs_ui_preview PRIVATE -O2 -Wall -Wextra)

add_executable(ccs_peer_test test/peer_test.cpp)
target_include_directories(ccs_peer_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
add_test(NAME ccs_peer COMMAND ccs_peer_test)

add_executable(ccs_dsp_test test/test_dsp.cpp ${CCS_DSP_SOURCES})
target_link_libraries(ccs_dsp_test PRIVATE ccs_sources)
target_compile_options(ccs_dsp_test PRIVATE -O2 -Wall -Wextra)
add_test(NAME ccs_dsp COMMAND ccs_dsp_test)

add_executable(ccs_lv2_host_test test/lv2_host_test.cpp)
target_include_directories(ccs_lv2_host_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(ccs_lv2_host_test PRIVATE PkgConfig::LV2 PkgConfig::X11 ${CMAKE_DL_LIBS})
target_compile_features(ccs_lv2_host_test PRIVATE cxx_std_17)
add_dependencies(ccs_lv2_host_test creative_channel_lv2 creative_channel_ui)
add_test(NAME ccs_lv2_host
  COMMAND ccs_lv2_host_test $<TARGET_FILE_DIR:creative_channel_lv2>)

add_executable(ccs_panel_test test/test_panel.cpp)
target_link_libraries(ccs_panel_test PRIVATE ccs_panel)
target_compile_options(ccs_panel_test PRIVATE -O2 -Wall -Wextra)
add_test(NAME ccs_panel
  COMMAND ccs_panel_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts")

add_executable(ccs_clap_host_test test/clap_host_test.cpp)
target_include_directories(ccs_clap_host_test PRIVATE
  "${CMAKE_CURRENT_SOURCE_DIR}/src" "${CLAP_INCLUDE_DIR}")
target_link_libraries(ccs_clap_host_test PRIVATE ${CMAKE_DL_LIBS}
  Threads::Threads PkgConfig::X11)
target_compile_features(ccs_clap_host_test PRIVATE cxx_std_17)
add_dependencies(ccs_clap_host_test creative_channel)
add_test(NAME ccs_clap_host
  COMMAND ccs_clap_host_test $<TARGET_FILE:creative_channel>)
find_program(XVFB_RUN xvfb-run)
if(XVFB_RUN)
  set_tests_properties(ccs_clap_host PROPERTIES
    ENVIRONMENT "CCS_TEST_WITH_GUI=1")
endif()

# --------------------------------------------------------------- install ---
install(TARGETS creative_channel DESTINATION "${CLAP_DIR}")
install(FILES
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/Jost-ExtraBold.ttf"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/OFL.txt"
  DESTINATION "${CLAP_DIR}/CreativeChannelSuite.resources")
install(TARGETS creative_channel_lv2 creative_channel_ui
  DESTINATION "${LV2_DIR}/creative-channel.lv2")
install(FILES
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/Jost-ExtraBold.ttf"
  DESTINATION "${LV2_DIR}/creative-channel.lv2")
install(FILES
  "${CMAKE_CURRENT_SOURCE_DIR}/lv2/manifest.ttl"
  "${CMAKE_CURRENT_SOURCE_DIR}/lv2/creative_channel.ttl"
  DESTINATION "${LV2_DIR}/creative-channel.lv2")
