cmake_minimum_required(VERSION 3.13)
project(runner LANGUAGES CXX)

# Define the application target. To change its name, change BINARY_NAME in the
# top-level CMakeLists.txt, not the value here, or `flutter run` will no longer
# work.
#
# Any new source files that you add to the application should be added here.
add_executable(${BINARY_NAME}
  "main.cc"
  "my_application.cc"
  "${FLUTTER_MANAGED_DIR}/generated_plugin_registrant.cc"
)

# Apply the standard set of build settings. This can be removed for applications
# that need different build settings.
apply_standard_settings(${BINARY_NAME})

# Add preprocessor definitions for the application ID.
add_definitions(-DAPPLICATION_ID="${APPLICATION_ID}")

# Add dependency libraries. Add any application-specific dependencies here.
target_link_libraries(${BINARY_NAME} PRIVATE flutter)
target_link_libraries(${BINARY_NAME} PRIVATE PkgConfig::GTK)

# libflutter_linux_gtk.so exports an unversioned copy of the engine's libc++
# unwinder (`_Unwind_*`). If it is loaded before libgcc_s, C++ exceptions
# thrown by libstdc++/libodecore bind to that foreign unwinder and abort the
# process. Load the system libgcc_s first so the native core unwinds through
# the ABI its C++ runtime was built for.
target_link_options(${BINARY_NAME} PRIVATE
  "-Wl,--no-as-needed"
  "-lgcc_s"
  "-Wl,--as-needed"
)

target_include_directories(${BINARY_NAME} PRIVATE "${CMAKE_SOURCE_DIR}")
