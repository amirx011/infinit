enable_testing()

# infinit — General Calculator kernel (Architecture 2).
# SPDX-License-Identifier: Apache-2.0
set(CALC_KERNEL_SOURCES
    src/kernel/json.cpp
    src/kernel/ir.cpp
    src/kernel/internal.cpp
    src/kernel/kernel.cpp
    src/kernel/c_api.cpp
    src/kernel/human_parser.cpp
    src/discrete_mathematics/number_theory.cpp
    src/algebra/poly_algebra.cpp
    src/trigonometry/trig_fu.cpp
    src/algebra/equations/solveset.cpp
    src/calculus/calculus.cpp
    src/calculus/gruntz.cpp
    src/workbenches/workbench_bridge.cpp
    src/workbenches/matrix_exact.cpp
    src/workbenches/system_solver.cpp
    src/workbenches/advanced_linalg_bridge.cpp
    src/probability_statistics/discrete_probability/discrete_prob_plugin.cpp
    src/calculus/integration.cpp
    src/calculus/limit_helpers.cpp
    src/calculus/plugin.cpp
    src/calculus/series.cpp
    src/probability_statistics/discrete_probability/parsing.cpp
    src/probability_statistics/discrete_probability/plugin.cpp
    src/algebra/equations/algebra.cpp
    src/algebra/equations/helpers.cpp
    src/algebra/equations/inequality.cpp
    src/algebra/equations/solver.cpp
    src/algebra/equations/transcendental.cpp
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

  add_executable(de_bridge_test test/de_bridge_test.cpp)
  target_include_directories(de_bridge_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
  target_link_libraries(de_bridge_test PRIVATE calc_kernel)
  add_test(NAME de_bridge_test COMMAND de_bridge_test)

  # Development tool used by test/limits_corpus.py to measure Gruntz accuracy.
  add_executable(calc_kernel_query test/query_tool.cpp)
  target_include_directories(calc_kernel_query PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
  target_link_libraries(calc_kernel_query PRIVATE calc_kernel)
endif()
