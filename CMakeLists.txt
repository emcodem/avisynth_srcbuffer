cmake_minimum_required(VERSION 3.16)
project(srcbuffer VERSION 0.1.0 LANGUAGES CXX)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

# folder that contains avisynth.h (AviSynth+ 3.7.3 or newer; Windows: avs_core/include of the AviSynth+ source or the SDK)
find_path(AVISYNTH_INCLUDE_DIR avisynth.h PATH_SUFFIXES avisynth
  HINTS "$ENV{AVISYNTH_SDK_PATH}/include" "C:/Program Files (x86)/AviSynth+/FilterSDK/include")
if(NOT AVISYNTH_INCLUDE_DIR)
  message(FATAL_ERROR "avisynth.h not found: set -DAVISYNTH_INCLUDE_DIR=<folder>")
endif()
find_package(Threads REQUIRED)

add_library(srcbuffer MODULE src/srcbuffer.cpp)
target_include_directories(srcbuffer SYSTEM PRIVATE "${AVISYNTH_INCLUDE_DIR}")
target_link_libraries(srcbuffer PRIVATE Threads::Threads)
set_target_properties(srcbuffer PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF CXX_VISIBILITY_PRESET hidden)
if(MSVC)
  target_compile_options(srcbuffer PRIVATE /W4 /utf-8)
  set_property(TARGET srcbuffer PROPERTY MSVC_RUNTIME_LIBRARY MultiThreaded)   # no VC++ redistributable needed
else()
  target_compile_options(srcbuffer PRIVATE -Wall -Wextra)
endif()

include(GNUInstallDirs)
if(WIN32)
  install(TARGETS srcbuffer LIBRARY DESTINATION .)
else()
  install(TARGETS srcbuffer LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}/avisynth)
endif()
