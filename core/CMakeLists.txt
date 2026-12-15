cmake_minimum_required(VERSION 3.16)
project(odecore VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 99)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# Domain source lists. Every translation unit is compiled once into an
# OBJECT library below and the objects are linked into both the static and
# shared engine.
set(ODECORE_CORE_SOURCES
    src/expr.cpp
    src/latex_text.cpp
    src/latex_conv.cpp
    src/latex_doc.cpp
    src/parse.cpp
    src/algebra.cpp
    src/simplify_strong.cpp
    src/poly.cpp
    src/numeric.cpp
    src/numeric.c
    src/step_hints.cpp
)
set(ODECORE_ODE_SOURCES
    src/series_solutions.cpp
    src/special_functions.cpp
    src/special_series.cpp
    src/pde_series.cpp
    src/bvp.cpp
    src/linear_systems.cpp
    src/dynamical_systems.cpp
    src/ode/api.cpp
    src/ode/first_order.cpp
    src/ode/helpers.cpp
    src/ode/higher_order.cpp
    src/ode/properties.cpp
    src/ode/trajectories.cpp
    src/ode/variable_coefficients.cpp
)
set(ODECORE_CALCULUS_SOURCES
    src/calculus_api.cpp
    src/calculus_apps.cpp
    src/calculus_more.cpp
    src/limits.cpp
    src/calculus_topics.cpp
    src/astdiff.cpp
    src/quadrature.cpp
    src/calculus/differentiation.cpp
    src/calculus/integration.cpp
)
set(ODECORE_GEOMETRY_SOURCES
    src/geometry.cpp
    src/geometry_basic.cpp
    src/geometry_diff.cpp
    src/geometry_lin.cpp
    src/geometry_proj.cpp
    src/geometry_surf.cpp
    src/curve_surface_3d.cpp
    src/implicit_mesh.cpp
    src/geometry_3d/coordinates.cpp
    src/geometry_3d/helpers_and_4x4.cpp
    src/geometry_3d/lines_and_planes.cpp
    src/geometry_3d/solid_helpers.cpp
    src/geometry_3d/solids.cpp
    src/geometry_3d/spheres.cpp
    src/geometry_3d/vectors.cpp
    src/geometry_lin/conic.cpp
    src/geometry_lin/conic_properties.cpp
    src/geometry_lin/exact_helpers.cpp
    src/geometry_lin/exact_rational.cpp
    src/geometry_lin/least_squares.cpp
    src/geometry_lin/numeric_svd.cpp
    src/geometry_lin/quadratic_form.cpp
    src/geometry_lin/quadric.cpp
    src/geometry_lin/transform_2d.cpp
    src/geometry_lin/transform_3d.cpp
    src/geometry_proj/algebra.cpp
    src/geometry_proj/barycentric.cpp
    src/geometry_proj/bezier.cpp
    src/geometry_proj/clipping.cpp
    src/geometry_proj/convex_hull.cpp
    src/geometry_proj/mesh_simplification.cpp
    src/geometry_proj/parsing.cpp
    src/geometry_proj/projective.cpp
    src/geometry_proj/resultant.cpp
    src/geometry_proj/voronoi.cpp
    src/geometry_surf/global_surface.cpp
    src/geometry_surf/helpers.cpp
    src/geometry_surf/riemann_metric.cpp
    src/geometry_surf/workbenches.cpp
)
set(ODECORE_GRAPH_SOURCES
    src/graph/domain_and_sampling.cpp
    src/graph/field_and_trajectory.cpp
    src/graph/field_helpers.cpp
    src/graph/helpers.cpp
    src/graph/scenes.cpp
    src/graph/surface.cpp
)
set(ODECORE_LINEAR_SOURCES
    src/linalg.cpp
    src/linalg/core_helpers.cpp
    src/linalg/core_topics.cpp
    src/linalg/decompositions.cpp
    src/linalg/extensions.cpp
    src/linalg/games_and_spectral.cpp
    src/linalg/numeric_methods.cpp
    src/linalg/vector_applications.cpp
)
set(ODECORE_DISCRETE_SOURCES
    src/discrete/combinatorics.cpp
    src/discrete/graphs.cpp
    src/discrete/groups.cpp
    src/discrete/logic.cpp
    src/discrete/modular_math.cpp
    src/discrete/number_theory.cpp
    src/discrete/rational_linear.cpp
    src/discrete/recurrence_helpers.cpp
    src/discrete/recurrences.cpp
    src/discrete/relations.cpp
)
set(ODECORE_PROBABILITY_SOURCES
    src/probability.cpp
    src/probability/expectation.cpp
    src/probability/joint.cpp
)
set(ODECORE_TOPICS_SOURCES
    src/topics.cpp
    src/topics/boundary_value.cpp
    src/topics/helpers.cpp
    src/topics/linear_algebra.cpp
    src/topics/ode_applications.cpp
    src/topics/separation.cpp
    src/topics/series_and_pde.cpp
    src/topics/transforms.cpp
)
set(ODECORE_TOPICS_DISCRETE_SOURCES
    src/topics_discrete.cpp
    src/topics_discrete/conditioning.cpp
    src/topics_discrete/continuous_distributions.cpp
    src/topics_discrete/discrete_distributions.cpp
    src/topics_discrete/divide_conquer.cpp
    src/topics_discrete/enumerative.cpp
    src/topics_discrete/estimation.cpp
    src/topics_discrete/expectation.cpp
    src/topics_discrete/generating_functions.cpp
    src/topics_discrete/graphs.cpp
    src/topics_discrete/groups.cpp
    src/topics_discrete/joint.cpp
    src/topics_discrete/logic.cpp
    src/topics_discrete/markov_moments.cpp
    src/topics_discrete/more_distributions.cpp
    src/topics_discrete/number_theory.cpp
    src/topics_discrete/parsing.cpp
    src/topics_discrete/proportion_tests.cpp
    src/topics_discrete/regression_multiple.cpp
    src/topics_discrete/relations.cpp
    src/topics_discrete/statistics.cpp
)
set(ODECORE_API_SOURCES
    src/api.cpp
    src/api/graph_json.cpp
    src/api/json_helpers.cpp
    src/api/request_handling.cpp
    src/api/response_polish.cpp
    src/api/result_json.cpp
    src/api/tiny_json.cpp
)
set(ODECORE_SCANNER_SOURCES)

# The math scanner ships inside the same shared library, so the app loads one
# .so and one set of symbols. Its sources are dependency-free C++17 plus the
# optional ONNX Runtime used by the recognizer.
option(ODE_SCANNER
    "Compile the formula scanner into libodecore" ON)
# videoio and imgcodecs power the desktop camera feed. Release Linux bundles
# turn them off so OpenCV does not have to travel with the app.
option(ODE_SCANNER_VIDEO
    "Build the OpenCV videoio/imgcodecs camera feed into the scanner" ON)
set(INFINIT_SCANNER_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../scanner)
set(ODE_SCANNER_INCLUDE "")
set(INFINIT_SCANNER_VIDEO OFF)
set(INFINIT_SCANNER_ON OFF)
if(NOT ODE_SCANNER)
  message(STATUS "Scanner: OFF (ODE_SCANNER=OFF)")
elseif(EXISTS ${INFINIT_SCANNER_DIR}/src/scanner_api.cpp)
  set(INFINIT_SCANNER_ON ON)
  list(APPEND ODECORE_SCANNER_SOURCES
      ${INFINIT_SCANNER_DIR}/src/image.cpp
      ${INFINIT_SCANNER_DIR}/src/stb_impl.cpp
      ${INFINIT_SCANNER_DIR}/src/ink.cpp
      ${INFINIT_SCANNER_DIR}/src/camera.cpp
      ${INFINIT_SCANNER_DIR}/src/scanner_api.cpp
  )
  set(ODE_SCANNER_INCLUDE ${INFINIT_SCANNER_DIR}/src)
  find_package(Threads QUIET)
  message(STATUS "Scanner: ON")
  # OpenCV only drives the desktop camera preview and is never required.
  if(NOT ANDROID AND ODE_SCANNER_VIDEO)
    find_package(OpenCV QUIET COMPONENTS core imgproc videoio imgcodecs)
    if(OpenCV_FOUND)
      set(INFINIT_SCANNER_VIDEO ON)
      message(STATUS "Scanner camera: ON (OpenCV ${OpenCV_VERSION})")
    endif()
  endif()

  # ONNX Runtime is optional at compile time: without it the scanner builds and
  # reports a recognizer error instead of taking the app down.  The release
  # scripts stage it and pass ODE_SCANNER_ONNX=OFF for a build that must not
  # pick up a cached runtime path.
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
    list(APPEND ODECORE_SCANNER_SOURCES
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
else()
  unset(INFINIT_SCANNER_ON)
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

set(ODECORE_OBJECT_LIBS)
function(add_odecore_object_library name)
  add_library(${name} OBJECT ${ARGN})
  target_include_directories(${name} PRIVATE
      ${CMAKE_CURRENT_SOURCE_DIR}/include
      ${CMAKE_CURRENT_SOURCE_DIR}/src)
  set(_odecore_all_libs ${ODECORE_OBJECT_LIBS} ${name})
  set(ODECORE_OBJECT_LIBS "${_odecore_all_libs}" PARENT_SCOPE)
endfunction()

add_odecore_object_library(odecore_core_objs ${ODECORE_CORE_SOURCES})
add_odecore_object_library(odecore_ode_objs ${ODECORE_ODE_SOURCES})
add_odecore_object_library(odecore_calculus_objs ${ODECORE_CALCULUS_SOURCES})
add_odecore_object_library(odecore_geometry_objs ${ODECORE_GEOMETRY_SOURCES})
add_odecore_object_library(odecore_graph_objs ${ODECORE_GRAPH_SOURCES})
add_odecore_object_library(odecore_linear_objs ${ODECORE_LINEAR_SOURCES})
add_odecore_object_library(odecore_discrete_objs ${ODECORE_DISCRETE_SOURCES})
add_odecore_object_library(odecore_probability_objs ${ODECORE_PROBABILITY_SOURCES})
add_odecore_object_library(odecore_topics_objs ${ODECORE_TOPICS_SOURCES})
add_odecore_object_library(odecore_topics_discrete_objs ${ODECORE_TOPICS_DISCRETE_SOURCES})
add_odecore_object_library(odecore_api_objs ${ODECORE_API_SOURCES})

# The JSON API is the only domain that calls the calculator kernel C ABI; the
# kernel targets add the same include directories to the final libraries in
# calc_kernel/CMakeLists.txt.
target_include_directories(odecore_api_objs PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/calc_kernel/include
    ${CMAKE_CURRENT_SOURCE_DIR}/calc_kernel/src)

if(ODECORE_SCANNER_SOURCES)
  add_odecore_object_library(odecore_scanner_objs ${ODECORE_SCANNER_SOURCES})
  if(INFINIT_SCANNER_ON)
    target_include_directories(odecore_scanner_objs PRIVATE ${ODE_SCANNER_INCLUDE})
    target_compile_definitions(odecore_scanner_objs PRIVATE INFINIT_SCANNER_HAS_ODECORE=1)
    if(TARGET Threads::Threads)
      target_link_libraries(odecore_scanner_objs PRIVATE Threads::Threads)
    endif()
  endif()
  if(INFINIT_SCANNER_VIDEO)
    target_include_directories(odecore_scanner_objs PRIVATE ${OpenCV_INCLUDE_DIRS})
    target_compile_definitions(odecore_scanner_objs PRIVATE INFINIT_SCANNER_VIDEO=1)
    target_link_libraries(odecore_scanner_objs PRIVATE ${OpenCV_LIBS})
  endif()
  if(INFINIT_SCANNER_ONNX)
    target_include_directories(odecore_scanner_objs PRIVATE ${ONNXRUNTIME_INCLUDE_DIR})
    target_compile_definitions(odecore_scanner_objs PRIVATE INFINIT_WITH_ONNX=1)
    target_link_libraries(odecore_scanner_objs PRIVATE ${ONNXRUNTIME_LIBRARY})
  endif()
endif()

set(ODECORE_OBJECTS)
foreach(_odecore_lib IN LISTS ODECORE_OBJECT_LIBS)
  list(APPEND ODECORE_OBJECTS $<TARGET_OBJECTS:${_odecore_lib}>)
endforeach()

if(ODE_BUILD_STATIC)
  add_library(odecore STATIC ${ODECORE_OBJECTS})
  target_include_directories(odecore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include ${CMAKE_CURRENT_SOURCE_DIR}/src ${ODE_SCANNER_INCLUDE})
  if(INFINIT_SCANNER_ON)
    target_compile_definitions(odecore PRIVATE INFINIT_SCANNER_HAS_ODECORE=1)
    target_link_libraries(odecore PUBLIC Threads::Threads)
  endif()
  if(INFINIT_SCANNER_VIDEO)
    target_include_directories(odecore PUBLIC ${OpenCV_INCLUDE_DIRS})
    target_link_libraries(odecore PUBLIC ${OpenCV_LIBS})
    target_compile_definitions(odecore PUBLIC INFINIT_SCANNER_VIDEO=1)
  endif()
  if(INFINIT_SCANNER_ONNX)
    target_include_directories(odecore PRIVATE ${ONNXRUNTIME_INCLUDE_DIR})
    target_link_libraries(odecore PUBLIC ${ONNXRUNTIME_LIBRARY})
    target_compile_definitions(odecore PRIVATE INFINIT_WITH_ONNX=1)
  endif()
endif()

add_library(odecore_shared SHARED ${ODECORE_OBJECTS})
set_target_properties(odecore_shared PROPERTIES OUTPUT_NAME odecore)
target_include_directories(odecore_shared PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include ${CMAKE_CURRENT_SOURCE_DIR}/src ${ODE_SCANNER_INCLUDE})
if(INFINIT_SCANNER_ON)
  target_compile_definitions(odecore_shared PRIVATE INFINIT_SCANNER_HAS_ODECORE=1)
  target_link_libraries(odecore_shared PUBLIC Threads::Threads)
endif()
if(INFINIT_SCANNER_VIDEO)
  target_include_directories(odecore_shared PUBLIC ${OpenCV_INCLUDE_DIRS})
  target_link_libraries(odecore_shared PUBLIC ${OpenCV_LIBS})
  target_compile_definitions(odecore_shared PRIVATE INFINIT_SCANNER_VIDEO=1)
endif()
if(INFINIT_SCANNER_ONNX)
  target_include_directories(odecore_shared PRIVATE ${ONNXRUNTIME_INCLUDE_DIR})
  target_link_libraries(odecore_shared PUBLIC ${ONNXRUNTIME_LIBRARY})
  target_compile_definitions(odecore_shared PRIVATE INFINIT_WITH_ONNX=1)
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

# Architecture 2: the General Calculator micro-kernel.  It is a separate
# library with its own C ABI; the same objects are also linked into
# libodecore so the shipped bundle keeps one native dependency.
add_subdirectory(calc_kernel)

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

  add_executable(odetest_discrete test/discrete_test.cpp)
  target_link_libraries(odetest_discrete PRIVATE odecore)

  add_executable(odetest_probability test/probability_test.cpp)
  target_link_libraries(odetest_probability PRIVATE odecore)

  add_executable(odetest_discrete_topics test/discrete_topics_test.cpp)
  target_link_libraries(odetest_discrete_topics PRIVATE odecore)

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
  add_test(NAME discrete_test COMMAND odetest_discrete)
  add_test(NAME probability_test COMMAND odetest_probability)
  add_test(NAME discrete_topics_test COMMAND odetest_discrete_topics)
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
