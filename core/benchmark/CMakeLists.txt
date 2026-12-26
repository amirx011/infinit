# Google Benchmark targets.  See core/CMakeLists.txt for ODE_BUILD_BENCHMARKS.
# SPDX-License-Identifier: Apache-2.0
add_executable(odebench bench_core.cpp)
set_target_properties(odebench PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
if(TARGET odecore)
  target_link_libraries(odebench PRIVATE odecore benchmark::benchmark)
else()
  target_link_libraries(odebench PRIVATE odecore_shared benchmark::benchmark)
endif()
target_include_directories(odebench PRIVATE
    ${PROJECT_SOURCE_DIR}/include
    ${PROJECT_SOURCE_DIR}/calc_kernel/include
    ${PROJECT_SOURCE_DIR}/src)
