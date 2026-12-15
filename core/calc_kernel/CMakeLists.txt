enable_testing()

# Infinit Lab — General Calculator kernel (Architecture 2).
# SPDX-License-Identifier: Apache-2.0
set(CALC_KERNEL_SOURCES
    src/json.cpp
    src/ir.cpp
    src/internal.cpp
    src/kernel.cpp
    src/c_api.cpp
    src/human_parser.cpp
    src/number_theory.cpp
    src/poly_algebra.cpp
    src/trig_fu.cpp
    src/solveset.cpp
    src/calculus.cpp
    src/gruntz.cpp
    src/workbench_bridge.cpp
    src/discrete_prob_plugin.cpp
    src/calculus/integration.cpp
    src/calculus/limit_helpers.cpp
    src/calculus/plugin.cpp
    src/calculus/series.cpp
    src/discrete_prob_plugin/parsing.cpp
    src/discrete_prob_plugin/plugin.cpp
    src/solveset/algebra.cpp
    src/solveset/helpers.cpp
    src/solveset/inequality.cpp
    src/solveset/solver.cpp
    src/solveset/transcendental.cpp
)

add_library(calc_kernel_objs OBJECT ${CALC_KERNEL_SOURCES})
target_include_directories(calc_kernel_objs
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src
            ${CMAKE_CURRENT_SOURCE_DIR}/../include
            ${CMAKE_CURRENT_SOURCE_DIR}/../src)

add_library(calc_kernel STATIC $<TARGET_OBJECTS:calc_kernel_objs>)
target_include_directories(calc_kernel
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(calc_kernel PUBLIC odecore)

# The shipped bundle keeps one native dependency: the same translation units
# are compiled into libodecore.  The kernel still owns its C ABI, policy and
# registry; this is a packaging choice, not an architecture shortcut.
#
# The object library is the single compilation of those units, so the static
# test target and the shared bundle never define a symbol twice.
foreach(_target odecore odecore_shared)
  if(TARGET ${_target})
    target_sources(${_target} PRIVATE $<TARGET_OBJECTS:calc_kernel_objs>)
    target_include_directories(${_target} PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${CMAKE_CURRENT_SOURCE_DIR}/src)
  endif()
endforeach()

if(ODE_BUILD_TESTS)
  add_executable(calc_kernel_test test/test_main.cpp)
  target_include_directories(calc_kernel_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
  target_link_libraries(calc_kernel_test PRIVATE calc_kernel)
  add_test(NAME calc_kernel_test COMMAND calc_kernel_test)

  add_executable(human_parser_test test/human_parser_test.cpp)
  target_link_libraries(human_parser_test PRIVATE calc_kernel)
  add_test(NAME human_parser_test COMMAND human_parser_test)

  # Development tool used by test/limits_corpus.py to measure Gruntz accuracy.
  add_executable(calc_kernel_query test/query_tool.cpp)
  target_include_directories(calc_kernel_query PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
  target_link_libraries(calc_kernel_query PRIVATE calc_kernel)
endif()
