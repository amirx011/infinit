cmake_minimum_required(VERSION 3.16)
project(mathrecog VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

# --------------------------------------------------------------- ONNX Runtime
set(ONNXRUNTIME_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/third_party/onnxruntime"
    CACHE PATH "ONNX Runtime headers and library")
find_path(ONNXRUNTIME_INCLUDE_DIR onnxruntime_cxx_api.h
          HINTS "${ONNXRUNTIME_ROOT}/include" "$ENV{ONNXRUNTIME_DIR}/include")
find_library(ONNXRUNTIME_LIBRARY NAMES onnxruntime
             HINTS "${ONNXRUNTIME_ROOT}/lib" "$ENV{ONNXRUNTIME_DIR}/lib")
if(NOT ONNXRUNTIME_INCLUDE_DIR OR NOT ONNXRUNTIME_LIBRARY)
  message(FATAL_ERROR
    "ONNX Runtime not found. Run scripts/fetch_onnxruntime.sh, or set "
    "ONNXRUNTIME_ROOT / ONNXRUNTIME_DIR.")
endif()

# ------------------------------------------------------------------ libodecore
# The recognizer calls ode_solve(mode="latex") for the LaTeX -> expression
# conversion, so there is exactly one converter implementation in the project.
set(ODECORE_LIBRARY "" CACHE FILEPATH "libodecore to link against")
if(NOT ODECORE_LIBRARY)
  find_library(MATHRECOG_ODECORE NAMES odecore
               HINTS "${CMAKE_CURRENT_SOURCE_DIR}/../core/build/lib"
                     "$ENV{ODECORE_DIR}")
  set(ODECORE_LIBRARY "${MATHRECOG_ODECORE}")
endif()
if(NOT ODECORE_LIBRARY)
  message(FATAL_ERROR
    "libodecore not found. Build the core first (scripts/build_core.sh) or set "
    "ODECORE_LIBRARY.")
endif()

set(MATHRECOG_SOURCES
    src/api.cpp
    src/image_io.cpp
    src/model.cpp
    src/preprocess.cpp
    src/render.cpp
    src/tokenizer.cpp)

add_library(mathrecog_objects OBJECT ${MATHRECOG_SOURCES})
set_target_properties(mathrecog_objects PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_include_directories(mathrecog_objects PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/stb"
    "${ONNXRUNTIME_INCLUDE_DIR}")
target_compile_definitions(mathrecog_objects PRIVATE
    RECOG_VERSION="${PROJECT_VERSION}")
target_link_libraries(mathrecog_objects PUBLIC
    "${ONNXRUNTIME_LIBRARY}" "${ODECORE_LIBRARY}")

add_library(mathrecog SHARED $<TARGET_OBJECTS:mathrecog_objects>)
# Installed layout puts libonnxruntime.so next to libmathrecog.so, so $ORIGIN
# is enough there.  A build-tree load (Flutter tests, the CLI) has to find ONNX
# Runtime and libodecore where they were built instead.
set_target_properties(mathrecog PROPERTIES
    VERSION ${PROJECT_VERSION}
    SOVERSION 0
    OUTPUT_NAME mathrecog
    INSTALL_RPATH "$ORIGIN")
if(NOT ANDROID AND NOT WIN32)
  # Android resolves both libraries from the APK and Windows from the app
  # folder, so only the desktop build needs rpath entries.
  # $ORIGIN comes first so the packaged copy finds the two libraries that sit
  # next to it; the build paths keep the in-tree CLI and the Flutter tests
  # working, and are harmless once those directories do not exist.
  set_target_properties(mathrecog PROPERTIES
      BUILD_RPATH "$ORIGIN;$ORIGIN/../lib;${ONNXRUNTIME_ROOT}/lib;${CMAKE_CURRENT_SOURCE_DIR}/../core/build/lib")
endif()
target_link_libraries(mathrecog PRIVATE "${ONNXRUNTIME_LIBRARY}" "${ODECORE_LIBRARY}")

install(TARGETS mathrecog LIBRARY DESTINATION lib)
install(FILES include/mathrecog.h DESTINATION include)

# ---------------------------------------------------------------------- tests
option(MATHRECOG_TESTS "Build the recognizer tests" ON)
if(MATHRECOG_TESTS)
  enable_testing()
  add_executable(recogtest tests/test_recognizer.cpp
                 $<TARGET_OBJECTS:mathrecog_objects>)
  target_include_directories(recogtest PRIVATE
      "${CMAKE_CURRENT_SOURCE_DIR}/include"
      "${CMAKE_CURRENT_SOURCE_DIR}/src"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests"
      "${CMAKE_CURRENT_SOURCE_DIR}/third_party/stb")
  target_compile_definitions(recogtest PRIVATE
      RECOG_VERSION="${PROJECT_VERSION}"
      GOLDEN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/golden")
  if(NOT ANDROID AND NOT WIN32)
    set_target_properties(recogtest PROPERTIES
        BUILD_RPATH "${ONNXRUNTIME_ROOT}/lib;${CMAKE_CURRENT_SOURCE_DIR}/../core/build/lib")
  endif()
  target_link_libraries(recogtest PRIVATE
      "${ONNXRUNTIME_LIBRARY}" "${ODECORE_LIBRARY}" ${CMAKE_DL_LIBS})
  add_test(NAME recognizer COMMAND recogtest)
endif()
