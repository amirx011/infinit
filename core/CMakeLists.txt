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
    src/foundation/expression/expr.cpp
    src/foundation/presentation/latex_text.cpp
    src/foundation/presentation/latex_conv.cpp
    src/foundation/presentation/latex_doc.cpp
    src/foundation/expression/parse.cpp
    src/foundation/expression/algebra.cpp
    src/foundation/expression/simplify_strong.cpp
    src/foundation/expression/poly.cpp
    src/foundation/numeric/numeric.cpp
    src/foundation/numeric/numeric.c
    src/foundation/presentation/step_hints.cpp
)
set(ODECORE_ODE_SOURCES
    src/differential_equations/ode/series_solutions.cpp
    src/differential_equations/ode/advanced_symbolic.cpp
    src/analysis/special_functions/special_functions.cpp
    src/differential_equations/boundary_value/special_series.cpp
    src/differential_equations/pde/pde_series.cpp
    src/differential_equations/pde/pde_numeric.cpp
    src/differential_equations/pde/pde_numeric_explicit.cpp
    src/differential_equations/pde/pde_numeric_topics.cpp
    src/differential_equations/pde/pde_advanced.cpp
    src/differential_equations/pde/pde_heat_kernel.cpp
    src/differential_equations/pde/pde_characteristics.cpp
    src/differential_equations/pde/pde_polar_spherical.cpp
    src/differential_equations/pde/pde_poisson_helmholtz.cpp
    src/differential_equations/boundary_value/bvp.cpp
    src/differential_equations/boundary_value/bvp_advanced.cpp
    src/differential_equations/boundary_value/bvp_shooting.cpp
    src/differential_equations/boundary_value/bvp_collocation.cpp
    src/differential_equations/boundary_value/bvp_beam.cpp
    src/differential_equations/boundary_value/bvp_symbolic.cpp
    src/differential_equations/ode/linear_systems.cpp
    src/differential_equations/dynamical_systems/dynamical_systems.cpp
    src/differential_equations/dynamical_systems/advanced_dynamics.cpp
    src/differential_equations/ode/api.cpp
    src/differential_equations/ode/first_order.cpp
    src/differential_equations/ode/helpers.cpp
    src/differential_equations/ode/higher_order.cpp
    src/differential_equations/ode/undetermined_coefficients.cpp
    src/differential_equations/ode/variation_of_parameters.cpp
    src/differential_equations/ode/order_reduction.cpp
    src/differential_equations/ode/cauchy_euler.cpp
    src/differential_equations/ode/properties.cpp
    src/differential_equations/ode/trajectories.cpp
    src/differential_equations/ode/variable_coefficients.cpp
    src/differential_equations/numerical/ode_numeric.cpp
    src/differential_equations/numerical/dde_numeric.cpp
)
set(ODECORE_CALCULUS_SOURCES
    src/analysis/calculus/calculus_api.cpp
    src/analysis/calculus/calculus_apps.cpp
    src/analysis/calculus/calculus_more.cpp
    src/analysis/calculus/limits.cpp
    src/analysis/calculus/calculus_topics.cpp
    src/analysis/calculus/complex_analysis.cpp
    src/analysis/calculus/astdiff.cpp
    src/analysis/calculus/quadrature.cpp
    src/analysis/calculus/differentiation.cpp
    src/analysis/calculus/integration.cpp
)
set(ODECORE_GEOMETRY_SOURCES
    src/geometry/geometry.cpp
    src/geometry/plane/geometry_basic.cpp
    src/geometry/plane/geometry_lines.cpp
    src/geometry/plane/geometry_triangles.cpp
    src/geometry/plane/geometry_circles.cpp
    src/geometry/plane/geometry_polygons.cpp
    src/geometry/plane/geometry_similarity.cpp
    src/geometry/plane/complex_geometry.cpp
    src/geometry/differential/geometry_diff.cpp
    src/geometry/analytic/geometry_lin.cpp
    src/geometry/projective/geometry_proj.cpp
    src/geometry/differential/geometry_surf.cpp
    src/visualization/plotting/curve_surface_3d.cpp
    src/visualization/plotting/implicit_mesh.cpp
    src/geometry/solid/coordinates.cpp
    src/geometry/solid/helpers_and_4x4.cpp
    src/geometry/solid/lines_and_planes.cpp
    src/geometry/solid/solid_helpers.cpp
    src/geometry/solid/solids.cpp
    src/geometry/solid/spheres.cpp
    src/geometry/solid/vectors.cpp
    src/geometry/analytic/conic.cpp
    src/geometry/analytic/conic_properties.cpp
    src/geometry/analytic/exact_helpers.cpp
    src/geometry/analytic/exact_rational.cpp
    src/geometry/analytic/least_squares.cpp
    src/geometry/analytic/numeric_svd.cpp
    src/geometry/analytic/quadratic_form.cpp
    src/geometry/analytic/quadric.cpp
    src/geometry/analytic/transform_2d.cpp
    src/geometry/analytic/transform_3d.cpp
    src/geometry/projective/algebra.cpp
    src/geometry/projective/barycentric.cpp
    src/geometry/projective/bezier.cpp
    src/geometry/projective/clipping.cpp
    src/geometry/projective/convex_hull.cpp
    src/geometry/projective/mesh_simplification.cpp
    src/geometry/projective/parsing.cpp
    src/geometry/projective/projective.cpp
    src/geometry/projective/resultant.cpp
    src/geometry/projective/voronoi.cpp
    src/geometry/differential/global_surface.cpp
    src/geometry/differential/helpers.cpp
    src/geometry/differential/riemann_metric.cpp
    src/geometry/differential/workbenches.cpp
)
set(ODECORE_GRAPH_SOURCES
    src/visualization/plotting/domain_and_sampling.cpp
    src/visualization/plotting/field_and_trajectory.cpp
    src/visualization/plotting/field_helpers.cpp
    src/visualization/plotting/helpers.cpp
    src/visualization/plotting/scenes.cpp
    src/visualization/plotting/surface.cpp
)
set(ODECORE_LINEAR_SOURCES
    src/algebra/linear_algebra/linalg.cpp
    src/algebra/linear_algebra/core_helpers.cpp
    src/algebra/linear_algebra/core_topics.cpp
    src/algebra/linear_algebra/decompositions.cpp
    src/algebra/linear_algebra/extensions.cpp
    src/algebra/linear_algebra/games_and_spectral.cpp
    src/algebra/linear_algebra/numeric_methods.cpp
    src/algebra/linear_algebra/numeric_decompositions.cpp
    src/algebra/linear_algebra/numeric_spectral.cpp
    src/algebra/linear_algebra/vector_applications.cpp
    src/algebra/linear_algebra/advanced.cpp
    src/algebra/linear_algebra/advanced_exact_topics.cpp
    src/algebra/linear_algebra/advanced_dense_decompositions.cpp
    src/algebra/linear_algebra/advanced_eigenvalues.cpp
    src/algebra/linear_algebra/advanced_sparse_matrix.cpp
    src/algebra/linear_algebra/advanced_sparse_preconditioners.cpp
    src/algebra/linear_algebra/advanced_sparse_iterative.cpp
    src/algebra/linear_algebra/advanced_sparse_complex.cpp
    src/algebra/linear_algebra/advanced_common.cpp
    src/algebra/linear_algebra/advanced_complex.cpp
    src/algebra/linear_algebra/advanced_schur.cpp
    src/algebra/linear_algebra/advanced_forms.cpp
    src/algebra/linear_algebra/advanced_jordan.cpp
    src/algebra/linear_algebra/advanced_sparse.cpp
    src/algebra/linear_algebra/advanced_functions.cpp
    src/algebra/linear_algebra/advanced_topics.cpp
    src/algebra/linear_algebra/tensor_calculus.cpp
    src/algebra/linear_algebra/structured_analysis.cpp
    src/algebra/linear_algebra/optimization.cpp
)
set(ODECORE_DISCRETE_SOURCES
    src/discrete_mathematics/engine/combinatorics.cpp
    src/discrete_mathematics/engine/graphs.cpp
    src/discrete_mathematics/engine/groups.cpp
    src/discrete_mathematics/engine/logic.cpp
    src/discrete_mathematics/engine/modular_math.cpp
    src/discrete_mathematics/engine/number_theory.cpp
    src/discrete_mathematics/engine/rational_linear.cpp
    src/discrete_mathematics/engine/recurrence_helpers.cpp
    src/discrete_mathematics/engine/recurrences.cpp
    src/discrete_mathematics/engine/relations.cpp
)
set(ODECORE_PROBABILITY_SOURCES
    src/probability/engine/probability.cpp
    src/probability/engine/probability_numeric.cpp
    src/probability/engine/probability_statistics.cpp
    src/probability/engine/probability_markov.cpp
    src/probability/engine/expectation.cpp
    src/probability/engine/joint.cpp
)
set(ODECORE_TOPICS_SOURCES
    src/workbenches/topics.cpp
    src/differential_equations/workbenches/boundary_value.cpp
    src/workbenches/helpers.cpp
    src/algebra/linear_algebra/matrix_dynamics_topics.cpp
    src/algebra/linear_algebra/matrix_dynamics_algebra.cpp
    src/algebra/linear_algebra/matrix_dynamics_eigen.cpp
    src/algebra/linear_algebra/matrix_dynamics_phase_portrait.cpp
    src/algebra/linear_algebra/matrix_dynamics_critical_points.cpp
    src/differential_equations/workbenches/ode_applications.cpp
    src/differential_equations/workbenches/geometric_ode.cpp
    src/differential_equations/workbenches/applied_modeling.cpp
    src/differential_equations/workbenches/numeric_topics.cpp
    src/differential_equations/workbenches/separation.cpp
    src/differential_equations/workbenches/series_and_pde.cpp
    src/differential_equations/pde/pde_input.cpp
    src/analysis/transforms/transforms.cpp
    src/analysis/transforms/transforms_inverse_laplace.cpp
    src/analysis/transforms/transforms_laplace_properties.cpp
    src/analysis/transforms/transforms_fourier.cpp
    src/analysis/transforms/advanced_transforms.cpp
)
set(ODECORE_TOPICS_DISCRETE_SOURCES
    src/workbenches/discrete_probability/topics_discrete.cpp
    src/probability/workbenches/conditioning.cpp
    src/probability/workbenches/continuous_distributions.cpp
    src/probability/workbenches/discrete_distributions.cpp
    src/discrete_mathematics/workbenches/divide_conquer.cpp
    src/discrete_mathematics/workbenches/enumerative.cpp
    src/discrete_mathematics/workbenches/finite_fields.cpp
    src/statistics/workbenches/estimation.cpp
    src/probability/workbenches/expectation.cpp
    src/discrete_mathematics/workbenches/generating_functions.cpp
    src/discrete_mathematics/workbenches/graphs.cpp
    src/discrete_mathematics/workbenches/groups.cpp
    src/probability/workbenches/joint.cpp
    src/discrete_mathematics/workbenches/logic.cpp
    src/probability/workbenches/markov_moments.cpp
    src/probability/workbenches/more_distributions.cpp
    src/probability/workbenches/more_distributions_univariate.cpp
    src/probability/workbenches/more_distributions_multivariate.cpp
    src/discrete_mathematics/workbenches/number_theory.cpp
    src/workbenches/discrete_probability/parsing.cpp
    src/statistics/workbenches/proportion_tests.cpp
    src/statistics/workbenches/regression_multiple.cpp
    src/discrete_mathematics/workbenches/relations.cpp
    src/statistics/workbenches/statistics.cpp
)
set(ODECORE_API_SOURCES
    src/api/api.cpp
    src/api/assistant_bridge.cpp
    src/api/assistant_c_api.cpp
    src/api/assistant_read_support.cpp
    src/api/assistant_validation.cpp
    src/api/assistant_ode_validation.cpp
    src/api/assistant_ode_checks.cpp
    src/api/assistant_ode_constants.cpp
    src/api/ast_json.cpp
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
option(ODE_BUILD_BENCHMARKS "Build Google Benchmark targets (offline local source)" OFF)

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

# Optional native performance benchmarks.  Off by default so ordinary PR,
# mobile, desktop and release builds stay strictly offline and unchanged.
if(ODE_BUILD_BENCHMARKS)
  if(WIN32)
    set(_infinit_benchmark_default "$ENV{USERPROFILE}/benchmark")
  else()
    set(_infinit_benchmark_default "$ENV{HOME}/benchmark")
  endif()
  set(INFINIT_BENCHMARK_DIR "${_infinit_benchmark_default}" CACHE PATH
      "Local Google Benchmark source checkout (pinned commit)")
  if(NOT EXISTS "${INFINIT_BENCHMARK_DIR}/CMakeLists.txt")
    message(FATAL_ERROR
      "ODE_BUILD_BENCHMARKS=ON requires Google Benchmark sources at "
      "INFINIT_BENCHMARK_DIR=${INFINIT_BENCHMARK_DIR}. Provide a local "
      "checkout (commit 44fe2bc08fd94dc07c531b8aa8c839e49f1314fc) or pass "
      "-DINFINIT_BENCHMARK_DIR=...; no network fetch is attempted.")
  endif()
  set(BENCHMARK_ENABLE_TESTING OFF CACHE BOOL "" FORCE)
  set(BENCHMARK_ENABLE_GTEST_TESTS OFF CACHE BOOL "" FORCE)
  set(BENCHMARK_ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
  set(BENCHMARK_DOWNLOAD_DEPENDENCIES OFF CACHE BOOL "" FORCE)
  add_subdirectory("${INFINIT_BENCHMARK_DIR}" "${CMAKE_BINARY_DIR}/third_party/benchmark"
                   EXCLUDE_FROM_ALL)
  add_subdirectory(benchmark)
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

  add_executable(odetest_audit_regressions test/test_audit_regressions.cpp)
  target_link_libraries(odetest_audit_regressions PRIVATE odecore)

  add_executable(odetest_ode_numeric test/test_ode_numeric.cpp)
  target_link_libraries(odetest_ode_numeric PRIVATE odecore)
  add_executable(odetest_advanced_ode test/test_advanced_ode.cpp)
  target_link_libraries(odetest_advanced_ode PRIVATE odecore)

  add_executable(odetest_phase6 test/test_applied_phase6.cpp)
  target_link_libraries(odetest_phase6 PRIVATE odecore)

  add_executable(odetest_geometry test/test_geometry.cpp)
  target_link_libraries(odetest_geometry PRIVATE odecore)

  # One executable, one row per case: `odetest_sweep <n>` runs case n only.
  add_executable(odetest_sweep test/test_sweep.cpp)
  target_link_libraries(odetest_sweep PRIVATE odecore)

  add_executable(odetest_policy test/test_ode_policy.cpp)
  target_link_libraries(odetest_policy PRIVATE odecore)

  add_executable(odetest_assistant_bridge test/test_assistant_bridge.cpp)
  target_link_libraries(odetest_assistant_bridge PRIVATE odecore)
  target_include_directories(odetest_assistant_bridge PRIVATE
      ${CMAKE_CURRENT_SOURCE_DIR}/calc_kernel/include
      ${CMAKE_CURRENT_SOURCE_DIR}/calc_kernel/src)

  add_executable(odetest_assistant_contract test/test_assistant_contract.cpp)
  target_link_libraries(odetest_assistant_contract PRIVATE odecore)
  target_include_directories(odetest_assistant_contract PRIVATE
      ${CMAKE_CURRENT_SOURCE_DIR}/calc_kernel/include
      ${CMAKE_CURRENT_SOURCE_DIR}/calc_kernel/src)

  add_executable(odetest_ffi_leaks test/test_ffi_leaks.cpp)
  target_link_libraries(odetest_ffi_leaks PRIVATE odecore)
  target_include_directories(odetest_ffi_leaks PRIVATE
      ${CMAKE_CURRENT_SOURCE_DIR}/calc_kernel/include
      ${CMAKE_CURRENT_SOURCE_DIR}/calc_kernel/src)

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
  add_test(NAME audit_regressions COMMAND odetest_audit_regressions)
  add_test(NAME ode_numeric COMMAND odetest_ode_numeric)
  add_test(NAME advanced_ode COMMAND odetest_advanced_ode)
  add_test(NAME phase6 COMMAND odetest_phase6)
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
  add_test(NAME assistant_bridge COMMAND odetest_assistant_bridge)
  add_test(NAME assistant_contract COMMAND odetest_assistant_contract)
  add_test(NAME assistant_ffi_leaks COMMAND odetest_ffi_leaks)

  # 250 independent sweep cases, registered one by one so a regression names
  # the exact input that broke.
  foreach(sweep_case RANGE 1 250)
    add_test(NAME sweep_${sweep_case} COMMAND odetest_sweep ${sweep_case})
  endforeach()
endif()
