cmake_minimum_required(VERSION 3.16)
project(odecore VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 99)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

set(ODE_SOURCES
    src/expr.cpp
    src/latex_text.cpp
    src/latex_conv.cpp
    src/latex_doc.cpp
    src/parse.cpp
    src/algebra.cpp
    src/simplify_strong.cpp
    src/poly.cpp
    src/calculus.cpp
    src/astdiff.cpp
    src/quadrature.cpp
    src/ode.cpp
    src/numeric.cpp
    src/numeric.c
    src/graph.cpp
    src/implicit_mesh.cpp
    src/curve_surface_3d.cpp
    src/api.cpp
    src/step_hints.cpp
    src/calculus_api.cpp
    src/calculus_apps.cpp
    src/calculus_more.cpp
    src/limits.cpp
    src/topics.cpp
    src/geometry.cpp
    src/geometry_basic.cpp
    src/geometry_3d.cpp
    src/geometry_diff.cpp
    src/geometry_lin.cpp
    src/geometry_surf.cpp
    src/geometry_proj.cpp
    src/series_solutions.cpp
    src/linear_systems.cpp
    src/linalg.cpp
    src/dynamical_systems.cpp
    src/bvp.cpp
    src/special_functions.cpp
    src/special_series.cpp
    src/pde_series.cpp
    src/calculus_topics.cpp
)

# The classical math scanner ships inside the same shared library, so the app
# loads one .so and one set of symbols. Its sources are dependency-free C++17.
option(ODE_SCANNER
    "Compile the classical scanner (needs OpenCV) into libodecore" ON)
# videoio and imgcodecs power the desktop camera feed. Release Linux bundles
# turn them off so only OpenCV core and imgproc have to travel with the app.
option(ODE_SCANNER_VIDEO
    "Build the OpenCV videoio/imgcodecs camera feed into the scanner" ON)
set(INFINIT_SCANNER_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../scanner)
set(ODE_SCANNER_INCLUDE "")
set(INFINIT_SCANNER_OPENCV OFF)
set(INFINIT_SCANNER_VIDEO OFF)
# OpenCV is optional so every platform can still build the engine. Linux and
# Android install it (libopencv-dev / opencv-mobile) and get the scanner; a
# toolchain without it builds the same engine without the scanner, and the app
# reports "scanner unavailable" instead of failing to start.
if(NOT ODE_SCANNER)
  set(OpenCV_FOUND OFF)
  message(STATUS "Scanner: OFF (ODE_SCANNER=OFF)")
elseif(EXISTS ${INFINIT_SCANNER_DIR}/src/scanner_api.cpp)
  if(ANDROID)
    find_package(OpenCV QUIET COMPONENTS core imgproc)
  elseif(ODE_SCANNER_VIDEO)
    # videoio and imgcodecs power the in-app desktop camera feed. Asking for
    # them together keeps OpenCV_LIBS complete; the fallback keeps the scanner
    # buildable on a toolchain that has only core+imgproc.
    find_package(OpenCV QUIET COMPONENTS core imgproc videoio imgcodecs)
    if(OpenCV_FOUND)
      set(INFINIT_SCANNER_VIDEO ON)
    else()
      find_package(OpenCV QUIET COMPONENTS core imgproc)
    endif()
  else()
    find_package(OpenCV QUIET COMPONENTS core imgproc)
  endif()
endif()
if(OpenCV_FOUND)
  set(INFINIT_SCANNER_OPENCV ON)
  list(APPEND ODE_SOURCES
      ${INFINIT_SCANNER_DIR}/src/image.cpp
      ${INFINIT_SCANNER_DIR}/src/stb_impl.cpp
      ${INFINIT_SCANNER_DIR}/src/ink.cpp
      ${INFINIT_SCANNER_DIR}/src/inkproto.cpp
      ${INFINIT_SCANNER_DIR}/src/trace.cpp
      ${INFINIT_SCANNER_DIR}/src/preprocess.cpp
      ${INFINIT_SCANNER_DIR}/src/segment.cpp
      ${INFINIT_SCANNER_DIR}/src/glyphs.cpp
      ${INFINIT_SCANNER_DIR}/src/classify.cpp
      ${INFINIT_SCANNER_DIR}/src/cloud.cpp
      ${INFINIT_SCANNER_DIR}/src/structure.cpp
      ${INFINIT_SCANNER_DIR}/src/reader.cpp
      ${INFINIT_SCANNER_DIR}/src/repair.cpp
      ${INFINIT_SCANNER_DIR}/src/camera.cpp
      ${INFINIT_SCANNER_DIR}/src/scanner_api.cpp
      ${INFINIT_SCANNER_DIR}/src/ndk_compat.cpp
  )
  set(ODE_SCANNER_INCLUDE ${INFINIT_SCANNER_DIR}/src)
  find_package(Threads QUIET)
  message(STATUS "Scanner: ON (OpenCV ${OpenCV_VERSION})")
  if(INFINIT_SCANNER_VIDEO)
    message(STATUS "Scanner camera: ON (videoio)")
  endif()

  # The ONNX formula recognizer is optional: it needs ONNX Runtime headers and
  # a shared library, which the release scripts stage per platform.  Without
  # them the classical scanner still builds, so a toolchain cannot lose the
  # app's reader merely because the model runtime is absent.  The build scripts
  # pass ODE_SCANNER_ONNX=OFF when the recognizer is off, because a cached
  # ONNXRUNTIME_* path from an earlier build would otherwise keep it linked.
  option(ODE_SCANNER_ONNX
      "Build the ONNX formula recognizer when ONNX Runtime is available" ON)
  if(ODE_SCANNER_ONNX)
    set(ONNXRUNTIME_ROOT "" CACHE PATH "ONNX Runtime headers and library")
    find_path(ONNXRUNTIME_INCLUDE_DIR onnxruntime_cxx_api.h
        HINTS "${ONNXRUNTIME_ROOT}/include" "$ENV{ONNXRUNTIME_ROOT}/include"
              "$ENV{ONNXRUNTIME_DIR}/include"
              "${INFINIT_SCANNER_DIR}/third_party/onnxruntime/include")
    find_library(ONNXRUNTIME_LIBRARY NAMES onnxruntime
        HINTS "${ONNXRUNTIME_ROOT}/lib" "$ENV{ONNXRUNTIME_ROOT}/lib"
              "$ENV{ONNXRUNTIME_DIR}/lib"
              "${INFINIT_SCANNER_DIR}/third_party/onnxruntime/lib"
              "${INFINIT_SCANNER_DIR}/third_party/onnxruntime/android/${ANDROID_ABI}")
  endif()
  if(ODE_SCANNER_ONNX AND ONNXRUNTIME_INCLUDE_DIR AND ONNXRUNTIME_LIBRARY)
    set(INFINIT_SCANNER_ONNX ON)
    list(APPEND ODE_SOURCES
        ${INFINIT_SCANNER_DIR}/src/tokenizer.cpp
        ${INFINIT_SCANNER_DIR}/src/onnx_engine.cpp)
    message(STATUS "Scanner recognizer: ON (ONNX Runtime)")
  else()
    set(INFINIT_SCANNER_ONNX OFF)
    if(ODE_SCANNER_ONNX)
      message(STATUS "Scanner recognizer: OFF (ONNX Runtime not found)")
    else()
      message(STATUS "Scanner recognizer: OFF (ODE_SCANNER_ONNX=OFF)")
    endif()
  endif()
elseif(EXISTS ${INFINIT_SCANNER_DIR}/src/scanner_api.cpp)
  message(WARNING
      "Scanner: OFF (OpenCV core+imgproc not found). Install libopencv-dev, or "
      "set OpenCV_DIR, to build the math scanner into the engine.")
endif()

option(ODE_BUILD_TESTS "Build native test executables" ON)
option(ODE_BUILD_STATIC "Build the static library" ON)

if(MSVC)
  # The sources are UTF-8 (π, −, ·, … in literals), so the compiler must read
  # them as UTF-8 regardless of the machine's ANSI code page.
  add_compile_options(/utf-8)
endif()

# Third-party code keeps its warning suppression in its own translation unit,
# so the scanner glue (image.cpp, the EXIF parser) is still checked by
# -Wall -Wextra.
if(NOT MSVC)
  if(EXISTS ${INFINIT_SCANNER_DIR}/src/stb_impl.cpp)
    set_source_files_properties(${INFINIT_SCANNER_DIR}/src/stb_impl.cpp
        PROPERTIES COMPILE_OPTIONS "-w")
  endif()
  if(EXISTS ${INFINIT_SCANNER_DIR}/src/image.cpp)
    set_source_files_properties(${INFINIT_SCANNER_DIR}/src/image.cpp
        PROPERTIES COMPILE_OPTIONS "-Wall;-Wextra")
  endif()
endif()

if(ODE_BUILD_STATIC)
  add_library(odecore STATIC ${ODE_SOURCES})
  target_include_directories(odecore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include ${CMAKE_CURRENT_SOURCE_DIR}/src ${ODE_SCANNER_INCLUDE})
  if(INFINIT_SCANNER_OPENCV)
    target_include_directories(odecore PUBLIC ${OpenCV_INCLUDE_DIRS})
    target_link_libraries(odecore PUBLIC ${OpenCV_LIBS})
    target_compile_definitions(odecore PRIVATE INFINIT_SCANNER_HAS_ODECORE=1)
  endif()
  if(INFINIT_SCANNER_ONNX)
    target_include_directories(odecore PRIVATE ${ONNXRUNTIME_INCLUDE_DIR})
    target_link_libraries(odecore PUBLIC ${ONNXRUNTIME_LIBRARY})
    target_compile_definitions(odecore PRIVATE INFINIT_WITH_ONNX=1)
  endif()
  if(INFINIT_SCANNER_VIDEO)
    target_compile_definitions(odecore PUBLIC INFINIT_SCANNER_VIDEO=1)
    target_link_libraries(odecore PUBLIC Threads::Threads)
  endif()
endif()

add_library(odecore_shared SHARED ${ODE_SOURCES})
set_target_properties(odecore_shared PROPERTIES OUTPUT_NAME odecore)
target_include_directories(odecore_shared PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include ${CMAKE_CURRENT_SOURCE_DIR}/src ${ODE_SCANNER_INCLUDE})
if(INFINIT_SCANNER_OPENCV)
  target_include_directories(odecore_shared PUBLIC ${OpenCV_INCLUDE_DIRS})
  target_link_libraries(odecore_shared PUBLIC ${OpenCV_LIBS})
  target_compile_definitions(odecore_shared PRIVATE INFINIT_SCANNER_HAS_ODECORE=1)
endif()
if(INFINIT_SCANNER_ONNX)
  target_include_directories(odecore_shared PRIVATE ${ONNXRUNTIME_INCLUDE_DIR})
  target_link_libraries(odecore_shared PUBLIC ${ONNXRUNTIME_LIBRARY})
  target_compile_definitions(odecore_shared PRIVATE INFINIT_WITH_ONNX=1)
endif()
if(INFINIT_SCANNER_VIDEO)
  target_compile_definitions(odecore_shared PRIVATE INFINIT_SCANNER_VIDEO=1)
  target_link_libraries(odecore_shared PUBLIC Threads::Threads)
endif()
set_target_properties(odecore_shared PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib
    # MSVC names the import library odecore.lib, the same file the static
    # target produces, so keep it beside the DLL instead.
    ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib
    VERSION ${PROJECT_VERSION}
    SOVERSION 0
)

# A release bundle carries OpenCV next to libodecore.so.0. DT_RPATH (rather
# than RUNPATH) is inherited by OpenCV's own dependencies such as libtbb, so
# one entry here covers the whole subtree.
if(UNIX AND NOT ANDROID AND NOT APPLE)
  set_target_properties(odecore_shared PROPERTIES
      INSTALL_RPATH "$ORIGIN"
      BUILD_WITH_INSTALL_RPATH TRUE)
  target_link_options(odecore_shared PRIVATE "LINKER:--disable-new-dtags")
endif()

if (UNIX)
    if(ODE_BUILD_STATIC)
        target_link_libraries(odecore PUBLIC m)
    endif()
    target_link_libraries(odecore_shared PUBLIC m)
endif()

if(ANDROID)
    # Android 15+ devices may use 16 KiB memory pages.
    target_link_options(odecore_shared PRIVATE "-Wl,-z,max-page-size=16384")
endif()

if(ODE_BUILD_TESTS)
  add_executable(odetest test/test_main.cpp)
  target_link_libraries(odetest PRIVATE odecore)

  add_executable(odetest_ode test/test_ode.cpp)
  target_link_libraries(odetest_ode PRIVATE odecore)

  add_executable(odetest_regression test/test_regression.cpp)
  target_link_libraries(odetest_regression PRIVATE odecore)

  add_executable(odetest_simplify test/test_simplify.cpp)
  target_link_libraries(odetest_simplify PRIVATE odecore)

  add_executable(odetest_calculus test/test_calculus.cpp)
  target_link_libraries(odetest_calculus PRIVATE odecore)

  add_executable(odetest_limits test/test_limits.cpp)
  target_link_libraries(odetest_limits PRIVATE odecore)

  add_executable(odetest_calculus_apps test/test_calculus_apps.cpp)
  target_link_libraries(odetest_calculus_apps PRIVATE odecore)

  add_executable(odetest_calculus_more test/test_calculus_more.cpp)
  target_link_libraries(odetest_calculus_more PRIVATE odecore)

  add_executable(odetest_pde test/test_pde.cpp)
  target_link_libraries(odetest_pde PRIVATE odecore)

  add_executable(odetest_series test/test_series.cpp)
  target_link_libraries(odetest_series PRIVATE odecore)

  add_executable(odetest_linear test/test_linear.cpp)
  target_link_libraries(odetest_linear PRIVATE odecore)

  add_executable(odetest_dynamical test/test_dynamical.cpp)
  target_link_libraries(odetest_dynamical PRIVATE odecore)

  add_executable(odetest_bvp test/test_bvp.cpp)
  target_link_libraries(odetest_bvp PRIVATE odecore)

  add_executable(odetest_special test/test_special.cpp)
  target_link_libraries(odetest_special PRIVATE odecore)

  add_executable(odetest_pde_series test/test_pde_series.cpp)
  target_link_libraries(odetest_pde_series PRIVATE odecore)

  add_executable(odetest_latex_conv test/test_latex_conv.cpp)
  target_link_libraries(odetest_latex_conv PRIVATE odecore)

  add_executable(odetest_latex_doc test/test_latex_doc.cpp)
  target_link_libraries(odetest_latex_doc PRIVATE odecore)

  if(INFINIT_SCANNER_ONNX)
    add_executable(odetest_tokenizer ${INFINIT_SCANNER_DIR}/tests/test_tokenizer.cpp)
    target_link_libraries(odetest_tokenizer PRIVATE odecore)
    target_compile_definitions(odetest_tokenizer PRIVATE
        SCANNER_MODEL_DIR="${INFINIT_SCANNER_DIR}/data/model_v2")
  endif()

  add_executable(odetest_calculus_topics test/test_calculus_topics.cpp)
  target_link_libraries(odetest_calculus_topics PRIVATE odecore)

  add_executable(odetest_topic_regressions test/test_topic_regressions.cpp)
  target_link_libraries(odetest_topic_regressions PRIVATE odecore)

  add_executable(odetest_geometry test/test_geometry.cpp)
  target_link_libraries(odetest_geometry PRIVATE odecore)

  # One executable, one row per case: `odetest_sweep <n>` runs case n only.
  add_executable(odetest_sweep test/test_sweep.cpp)
  target_link_libraries(odetest_sweep PRIVATE odecore)

  add_executable(odetest_policy test/test_ode_policy.cpp)
  target_link_libraries(odetest_policy PRIVATE odecore)

  enable_testing()
  add_test(NAME algebra COMMAND odetest)
  add_test(NAME ode COMMAND odetest_ode)
  add_test(NAME regression COMMAND odetest_regression)
  add_test(NAME simplify COMMAND odetest_simplify)
  add_test(NAME calculus COMMAND odetest_calculus)
  add_test(NAME limits COMMAND odetest_limits)
  add_test(NAME calculus_apps COMMAND odetest_calculus_apps)
  add_test(NAME calculus_more COMMAND odetest_calculus_more)
  add_test(NAME pde COMMAND odetest_pde)
  add_test(NAME series COMMAND odetest_series)
  add_test(NAME linear COMMAND odetest_linear)
  add_test(NAME dynamical COMMAND odetest_dynamical)
  add_test(NAME bvp COMMAND odetest_bvp)
  add_test(NAME special COMMAND odetest_special)
  add_test(NAME pde_series COMMAND odetest_pde_series)
  add_test(NAME calculus_topics COMMAND odetest_calculus_topics)
  add_test(NAME topic_regressions COMMAND odetest_topic_regressions)
  add_test(NAME geometry COMMAND odetest_geometry)
  add_test(NAME latex_conv COMMAND odetest_latex_conv)
  add_test(NAME latex_doc COMMAND odetest_latex_doc)
  if(INFINIT_SCANNER_ONNX)
    add_test(NAME tokenizer COMMAND odetest_tokenizer)
  endif()
  add_test(NAME ode_policy COMMAND odetest_policy)

  # 250 independent sweep cases, registered one by one so a regression names
  # the exact input that broke.
  foreach(sweep_case RANGE 1 250)
    add_test(NAME sweep_${sweep_case} COMMAND odetest_sweep ${sweep_case})
  endforeach()
endif()
