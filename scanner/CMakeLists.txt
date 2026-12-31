cmake_minimum_required(VERSION 3.16)
project(infinit_scanner VERSION 0.3.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

set(SCANNER_SOURCES
    src/image.cpp
    src/stb_impl.cpp
    src/ink.cpp
    src/scanner_api.cpp
)

# The scanner has no camera dependency. Android draws its Camera2 preview in
# the app (CameraPreview.kt); desktop scans come from a photo, the handwriting
# board or the keyboard.

find_package(Threads REQUIRED)

# The ONNX recognizer is the reader. It is optional at compile time only so a
# toolchain without the runtime can still build the library; the release
# scripts stage the runtime under third_party/onnxruntime.
set(ONNXRUNTIME_ROOT "" CACHE PATH "ONNX Runtime headers and library")
find_path(ONNXRUNTIME_INCLUDE_DIR onnxruntime_cxx_api.h
    HINTS "${ONNXRUNTIME_ROOT}/include" "$ENV{ONNXRUNTIME_ROOT}/include"
          "$ENV{ONNXRUNTIME_DIR}/include"
          "${CMAKE_CURRENT_SOURCE_DIR}/third_party/onnxruntime/include")
find_library(ONNXRUNTIME_LIBRARY NAMES onnxruntime
    HINTS "${ONNXRUNTIME_ROOT}/lib" "$ENV{ONNXRUNTIME_ROOT}/lib"
          "$ENV{ONNXRUNTIME_DIR}/lib"
          "${CMAKE_CURRENT_SOURCE_DIR}/third_party/onnxruntime/lib"
          "${CMAKE_CURRENT_SOURCE_DIR}/third_party/onnxruntime/android/${ANDROID_ABI}")
if(ONNXRUNTIME_INCLUDE_DIR AND ONNXRUNTIME_LIBRARY)
  list(APPEND SCANNER_SOURCES src/tokenizer.cpp src/onnx_engine.cpp)
  message(STATUS "Formula recognizer: ON (ONNX Runtime)")
else()
  message(STATUS "Formula recognizer: OFF (ONNX Runtime not found)")
endif()

add_library(infinit_scanner STATIC ${SCANNER_SOURCES})
target_include_directories(infinit_scanner PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(infinit_scanner PUBLIC Threads::Threads)
if(ONNXRUNTIME_INCLUDE_DIR AND ONNXRUNTIME_LIBRARY)
  target_include_directories(infinit_scanner PRIVATE ${ONNXRUNTIME_INCLUDE_DIR})
  target_link_libraries(infinit_scanner PUBLIC ${ONNXRUNTIME_LIBRARY})
  target_compile_definitions(infinit_scanner PUBLIC INFINIT_WITH_ONNX=1)
endif()

# stb_image is third-party and noisy under -Wall; keep the warning budget for
# our own code. Only the isolated STB translation unit is silenced, so the EXIF
# parser in image.cpp still reports its own warnings.
if(NOT MSVC)
  set_source_files_properties(src/stb_impl.cpp PROPERTIES COMPILE_OPTIONS "-w")
  set_source_files_properties(src/image.cpp PROPERTIES COMPILE_OPTIONS "-Wall;-Wextra")
endif()

if(ONNXRUNTIME_INCLUDE_DIR AND ONNXRUNTIME_LIBRARY)
  add_executable(mfr_engine tools/mfr_engine.cpp)
  target_link_libraries(mfr_engine PRIVATE infinit_scanner)
  target_include_directories(mfr_engine PRIVATE
      ${CMAKE_CURRENT_SOURCE_DIR}/third_party)
endif()

option(SCANNER_BUILD_TESTS "Build scanner test executables" ON)

if(SCANNER_BUILD_TESTS)
  enable_testing()

  add_executable(scanner_ink_test tests/test_ink.cpp)
  target_link_libraries(scanner_ink_test PRIVATE infinit_scanner)
  add_test(NAME scanner_ink COMMAND scanner_ink_test)

  add_executable(scanner_image_test tests/test_image.cpp)
  target_link_libraries(scanner_image_test PRIVATE infinit_scanner)
  add_test(NAME scanner_image COMMAND scanner_image_test)

  add_executable(scanner_api_test tests/test_scanner_api.cpp)
  target_link_libraries(scanner_api_test PRIVATE infinit_scanner)
  add_test(NAME scanner_api COMMAND scanner_api_test)

  if(ONNXRUNTIME_INCLUDE_DIR AND ONNXRUNTIME_LIBRARY)
    add_executable(scanner_tokenizer_test tests/test_tokenizer.cpp)
    target_link_libraries(scanner_tokenizer_test PRIVATE infinit_scanner)
    target_compile_definitions(scanner_tokenizer_test PRIVATE
        SCANNER_MODEL_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data/model_v2")
    add_test(NAME scanner_tokenizer COMMAND scanner_tokenizer_test)
  endif()
endif()
