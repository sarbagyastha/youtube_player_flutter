cmake_minimum_required(VERSION 3.13)
project(youtube_player_linux VERSION 0.0.1 LANGUAGES C CXX)

set(PLUGIN_NAME youtube_player_linux_plugin)
set(HELPER_NAME youtube_player_linux_helper)

find_package(PkgConfig REQUIRED)
pkg_check_modules(GTK REQUIRED IMPORTED_TARGET gtk+-3.0)
pkg_check_modules(WEBKIT REQUIRED IMPORTED_TARGET webkit2gtk-4.1>=2.40)
pkg_check_modules(WAYLAND_CLIENT REQUIRED IMPORTED_TARGET wayland-client)

add_library(${PLUGIN_NAME} SHARED youtube_player_linux_plugin.cc)
apply_standard_settings(${PLUGIN_NAME})
set_target_properties(${PLUGIN_NAME} PROPERTIES CXX_VISIBILITY_PRESET hidden)
target_compile_definitions(${PLUGIN_NAME} PRIVATE FLUTTER_PLUGIN_IMPL)
target_include_directories(${PLUGIN_NAME} INTERFACE
  "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(${PLUGIN_NAME} PRIVATE flutter PkgConfig::GTK)

add_executable(${HELPER_NAME} helper/youtube_player_linux_helper.cc)
target_compile_features(${HELPER_NAME} PRIVATE cxx_std_17)
target_compile_options(${HELPER_NAME} PRIVATE
  -Wall -Wextra -Werror -Wno-unused-parameter)
target_link_libraries(${HELPER_NAME} PRIVATE
  PkgConfig::GTK PkgConfig::WEBKIT PkgConfig::WAYLAND_CLIENT)

set_target_properties(${HELPER_NAME} PROPERTIES
  BUILD_WITH_INSTALL_RPATH TRUE
  INSTALL_RPATH "$ORIGIN")

install(TARGETS ${HELPER_NAME} RUNTIME DESTINATION "lib" COMPONENT Runtime)

set(youtube_player_linux_bundled_libraries "" PARENT_SCOPE)
