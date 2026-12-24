cmake_minimum_required(VERSION 3.20)
project(infinit_llm LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# INFINIT_ASSISTANT=1 (or -DINFINIT_ASSISTANT=ON) builds the optional native
# runtime.  The app opens it dynamically through FFI, so the rest of Infinit
# builds and runs unchanged when this library is absent.
option(INFINIT_ASSISTANT "Build the optional offline math reasoning runtime" ON)
if(DEFINED ENV{INFINIT_ASSISTANT} AND NOT "$ENV{INFINIT_ASSISTANT}" STREQUAL "")
  if("$ENV{INFINIT_ASSISTANT}" STREQUAL "0" OR
     "$ENV{INFINIT_ASSISTANT}" STREQUAL "OFF" OR
     "$ENV{INFINIT_ASSISTANT}" STREQUAL "false")
    set(INFINIT_ASSISTANT OFF)
  endif()
endif()

if(NOT INFINIT_ASSISTANT)
  message(STATUS "infinit_llm: OFF (INFINIT_ASSISTANT=0)")
  return()
endif()

option(INFINIT_LLM_VULKAN "Enable the Vulkan GPU backend" OFF)
option(INFINIT_LLM_BUILD_TESTS "Build assistant C++ unit tests" ON)

# Source cache: a populated checkout/archive at third_party/llama.cpp is used
# offline; otherwise the pinned release tarball is fetched and hash-checked.
set(INFINIT_LLAMA_CPP_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../third_party/llama.cpp"
    CACHE PATH "Local llama.cpp source cache")
set(INFINIT_LLAMA_CPP_VERSION "v1.2.0" CACHE STRING "Pinned llama.cpp release")
set(INFINIT_LLAMA_CPP_COMMIT "7b923e60af99239b876f33c192b736623ab573cf"
    CACHE STRING "Pinned llama.cpp commit (docs/compliance/third_party_manifest.json)")
set(INFINIT_LLAMA_CPP_URL
    "https://github.com/ggml-org/llama.cpp/archive/refs/tags/${INFINIT_LLAMA_CPP_VERSION}.tar.gz")
set(INFINIT_LLAMA_CPP_SHA256
    "37b7738ab4410424bc0534720c39b9cfd0157f2ee99f971b2428f512c386f895")

# Minimize llama.cpp footprint.
set(LLAMA_BUILD_TESTS     OFF CACHE BOOL "" FORCE)
set(LLAMA_BUILD_EXAMPLES  OFF CACHE BOOL "" FORCE)
set(LLAMA_BUILD_SERVER    OFF CACHE BOOL "" FORCE)
set(LLAMA_BUILD_TOOLS     OFF CACHE BOOL "" FORCE)
set(LLAMA_BUILD_APP       OFF CACHE BOOL "" FORCE)
set(LLAMA_BUILD_COMMON    OFF CACHE BOOL "" FORCE)
set(LLAMA_BUILD_MTMD      OFF CACHE BOOL "" FORCE)
set(LLAMA_OPENSSL         OFF CACHE BOOL "" FORCE)
set(LLAMA_SUBPROCESS      OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS     OFF CACHE BOOL "" FORCE)
set(GGML_VULKAN           ${INFINIT_LLM_VULKAN} CACHE BOOL "" FORCE)
set(GGML_NATIVE           OFF CACHE BOOL "" FORCE)
set(GGML_ALL_WARNINGS     OFF CACHE BOOL "" FORCE)
set(GGML_OPENMP           OFF CACHE BOOL "" FORCE)

set(_llama_stamp "${INFINIT_LLAMA_CPP_DIR}/.infinit-llama-cpp.stamp")
set(_llama_expected_stamp
    "version=${INFINIT_LLAMA_CPP_VERSION} commit=${INFINIT_LLAMA_CPP_COMMIT} sha256=${INFINIT_LLAMA_CPP_SHA256}")

if(EXISTS "${INFINIT_LLAMA_CPP_DIR}/CMakeLists.txt")
  if(EXISTS "${INFINIT_LLAMA_CPP_DIR}/.git")
    find_package(Git QUIET)
    if(NOT GIT_FOUND)
      message(FATAL_ERROR
        "third_party/llama.cpp is a git checkout but Git was not found to verify "
        "pinned commit ${INFINIT_LLAMA_CPP_COMMIT} (${INFINIT_LLAMA_CPP_VERSION})")
    endif()
    execute_process(
      COMMAND "${GIT_EXECUTABLE}" -C "${INFINIT_LLAMA_CPP_DIR}" rev-parse HEAD
      OUTPUT_VARIABLE _llama_cache_head
      OUTPUT_STRIP_TRAILING_WHITESPACE
      RESULT_VARIABLE _llama_git_rc)
    if(NOT _llama_git_rc EQUAL 0)
      message(FATAL_ERROR
        "Failed to read HEAD commit of third_party/llama.cpp; expected "
        "${INFINIT_LLAMA_CPP_COMMIT} (${INFINIT_LLAMA_CPP_VERSION})")
    endif()
    if(NOT _llama_cache_head STREQUAL INFINIT_LLAMA_CPP_COMMIT)
      message(FATAL_ERROR
        "third_party/llama.cpp is at ${_llama_cache_head}, expected "
        "${INFINIT_LLAMA_CPP_COMMIT} (${INFINIT_LLAMA_CPP_VERSION}); "
        "remove or refresh the local cache")
    endif()
  elseif(EXISTS "${_llama_stamp}")
    file(READ "${_llama_stamp}" _llama_actual_stamp)
    string(STRIP "${_llama_actual_stamp}" _llama_actual_stamp)
    if(NOT _llama_actual_stamp STREQUAL _llama_expected_stamp)
      message(FATAL_ERROR
        "third_party/llama.cpp stamp mismatch:\n"
        "  found:    ${_llama_actual_stamp}\n"
        "  expected: ${_llama_expected_stamp}\n"
        "Remove third_party/llama.cpp to re-fetch the pinned tarball.")
    endif()
  else()
    # Unstamped non-git cache (for example a manually unpacked offline tarball):
    # read the full CMakeLists.txt (no 4 KB truncation) and accept either
    # LLAMA_VERSION_{MAJOR,MINOR,PATCH} or project(... VERSION X.Y.Z).
    set(_llama_version_ok FALSE)
    string(REGEX MATCH "^v([0-9]+)\\.([0-9]+)\\.([0-9]+)$" _llama_ver
           "${INFINIT_LLAMA_CPP_VERSION}")
    if(_llama_ver)
      set(_llama_want_major "${CMAKE_MATCH_1}")
      set(_llama_want_minor "${CMAKE_MATCH_2}")
      set(_llama_want_patch "${CMAKE_MATCH_3}")
      set(_llama_want_xyz "${_llama_want_major}.${_llama_want_minor}.${_llama_want_patch}")
      file(READ "${INFINIT_LLAMA_CPP_DIR}/CMakeLists.txt" _llama_cache_cmake)

      set(_llama_macros_ok TRUE)
      foreach(_part MAJOR MINOR PATCH)
        if(_part STREQUAL "MAJOR")
          set(_want "${_llama_want_major}")
        elseif(_part STREQUAL "MINOR")
          set(_want "${_llama_want_minor}")
        else()
          set(_want "${_llama_want_patch}")
        endif()
        string(REGEX MATCH "LLAMA_VERSION_${_part}[ \t]+([0-9]+)" _match
               "${_llama_cache_cmake}")
        if(NOT _match OR NOT "${CMAKE_MATCH_1}" STREQUAL "${_want}")
          set(_llama_macros_ok FALSE)
        endif()
      endforeach()

      string(REGEX MATCH "project[ \t]*\\([^\\)]*VERSION[ \t]+([0-9]+\\.[0-9]+\\.[0-9]+)"
             _llama_proj_match "${_llama_cache_cmake}")
      if(_llama_macros_ok OR (_llama_proj_match AND "${CMAKE_MATCH_1}" STREQUAL "${_llama_want_xyz}"))
        set(_llama_version_ok TRUE)
      endif()
    endif()
    if(NOT _llama_version_ok)
      message(FATAL_ERROR
        "third_party/llama.cpp has no .git checkout, no verified "
        ".infinit-llama-cpp.stamp, and does not declare pinned version "
        "${INFINIT_LLAMA_CPP_VERSION} in CMakeLists.txt. Remove "
        "third_party/llama.cpp so CMake can fetch and SHA-256 verify the pinned "
        "tarball, or verify the archive against ${INFINIT_LLAMA_CPP_SHA256} and "
        "write '${_llama_expected_stamp}' to ${_llama_stamp}.")
    endif()
    message(WARNING
      "infinit_llm: third_party/llama.cpp matched ${INFINIT_LLAMA_CPP_VERSION} "
      "by CMake version declaration without a SHA-256 stamp; remove the cache to "
      "re-fetch and stamp it, or write ${_llama_stamp} after verifying SHA-256.")
  endif()
  message(STATUS "infinit_llm: using cached llama.cpp at ${INFINIT_LLAMA_CPP_DIR}")
  add_subdirectory("${INFINIT_LLAMA_CPP_DIR}"
                   "${CMAKE_CURRENT_BINARY_DIR}/llama.cpp"
                   EXCLUDE_FROM_ALL)
else()
  include(FetchContent)
  FetchContent_Declare(
    llama_cpp
    URL "${INFINIT_LLAMA_CPP_URL}"
    URL_HASH SHA256=${INFINIT_LLAMA_CPP_SHA256}
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    SOURCE_DIR "${INFINIT_LLAMA_CPP_DIR}"
  )
  FetchContent_MakeAvailable(llama_cpp)
  file(WRITE "${_llama_stamp}" "${_llama_expected_stamp}\n")
endif()

add_library(infinit_llm SHARED
    src/infinit_llm.cpp
    src/device_caps.cpp
    src/gguf_inspect.cpp
)

target_include_directories(infinit_llm
    PUBLIC  ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src
            ${INFINIT_LLAMA_CPP_DIR}/include
            ${INFINIT_LLAMA_CPP_DIR}/ggml/include
)

target_compile_definitions(infinit_llm PRIVATE INFINIT_LLM_EXPORTS)
if(INFINIT_LLM_VULKAN)
  target_compile_definitions(infinit_llm PRIVATE INFINIT_LLM_VULKAN=1)
endif()
target_link_libraries(infinit_llm PRIVATE llama)

find_package(Threads REQUIRED)
target_link_libraries(infinit_llm PRIVATE Threads::Threads)

# The Linux bundle installs libinfinit_llm beside its runtime dependencies.
# Use DT_RPATH rather than RUNPATH so transitive dependencies also resolve
# from the bundle directory, matching libodecore's packaging contract.
if(UNIX AND NOT ANDROID AND NOT APPLE)
  set_target_properties(infinit_llm PROPERTIES
      INSTALL_RPATH "$ORIGIN"
      BUILD_WITH_INSTALL_RPATH TRUE)
  target_link_options(infinit_llm PRIVATE "LINKER:--disable-new-dtags")
endif()

if(MSVC)
  target_compile_options(infinit_llm PRIVATE /W3)
else()
  target_compile_options(infinit_llm PRIVATE -Wall -Wextra)
  target_compile_options(infinit_llm PRIVATE
      $<$<CONFIG:Release>:-O3 -ffunction-sections -fdata-sections -fvisibility=hidden>
  )
  target_link_options(infinit_llm PRIVATE
      $<$<CONFIG:Release>:-Wl,--gc-sections -Wl,--strip-all>
  )
endif()

if(NOT MSVC)
  # Keep the shipped runtime small: optimize the third-party objects for size
  # with per-function sections so the linker can discard unused quantizers and
  # backend helpers.
  foreach(_llama_target IN ITEMS llama ggml ggml-base ggml-cpu)
    if(TARGET ${_llama_target})
      target_compile_options(${_llama_target} PRIVATE
          $<$<CONFIG:Release>:-Os -ffunction-sections -fdata-sections -fvisibility=hidden>)
    endif()
  endforeach()
  target_link_options(infinit_llm PRIVATE
      $<$<CONFIG:Release>:-Wl,--exclude-libs,ALL>)
endif()

if(INFINIT_LLM_BUILD_TESTS)
  enable_testing()
  # Compile the runtime sources into the test executable with the private
  # INFINIT_LLM_TESTING seam.  The shipped shared library never defines it.
  add_executable(test_infinit_llm
      tests/test_infinit_llm.cpp
      src/infinit_llm.cpp
      src/device_caps.cpp
      src/gguf_inspect.cpp
  )
  target_include_directories(test_infinit_llm PRIVATE
      ${CMAKE_CURRENT_SOURCE_DIR}/include
      ${CMAKE_CURRENT_SOURCE_DIR}/src
      ${INFINIT_LLAMA_CPP_DIR}/include
      ${INFINIT_LLAMA_CPP_DIR}/ggml/include
  )
  target_compile_definitions(test_infinit_llm PRIVATE
      INFINIT_LLM_TESTING
      INFINIT_LLM_EXPORTS
  )
  target_link_libraries(test_infinit_llm PRIVATE llama Threads::Threads)
  add_test(NAME test_infinit_llm COMMAND test_infinit_llm)
endif()
