cmake_minimum_required(VERSION 3.16)
project(lvgl-shell C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# LVGL: use this project's lv_conf.h, prefer pkg-config over find_package
# (find_package can pick host amd64 libs during a cross build), and never
# fetch missing deps from the network.
set(LV_BUILD_CONF_PATH "${CMAKE_CURRENT_SOURCE_DIR}/lv_conf.h" CACHE PATH "" FORCE)
set(LV_USE_FIND_PACKAGE OFF CACHE BOOL "" FORCE)
set(LV_USE_PKG_CONFIG ON CACHE BOOL "" FORCE)
set(LV_FETCH_DEPENDENCIES OFF CACHE BOOL "" FORCE)
# Parse lv_conf.h so CONFIG_LV_USE_WAYLAND / CONFIG_LV_USE_X11 etc. are set;
# otherwise protocol sources and pkg-config deps are not wired in.
set(LV_BUILD_SET_CONFIG_OPTS ON CACHE BOOL "" FORCE)
set(CONFIG_LV_BUILD_DEMOS OFF CACHE BOOL "" FORCE)
set(CONFIG_LV_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(CONFIG_LV_USE_THORVG OFF CACHE BOOL "" FORCE)
set(CONFIG_LV_USE_THORVG_INTERNAL OFF CACHE BOOL "" FORCE)
# Do not patch the LVGL submodule. See cmake/lvgl-freetype-workaround.cmake.
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/lvgl-freetype-workaround.cmake")
add_subdirectory(third_party/lvgl EXCLUDE_FROM_ALL)

add_executable(lvgl-shell
  src/main.c
  src/display_env.c
  src/display_backend.c
  src/fonts.c
  src/status.c
  src/launch.c
  src/ui.c
)

target_include_directories(lvgl-shell PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/src
  ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(lvgl-shell PRIVATE lvgl)

# libm is typically pulled in by LVGL; be explicit for the shell itself.
find_library(MATH_LIBRARY m)
if(MATH_LIBRARY)
  target_link_libraries(lvgl-shell PRIVATE ${MATH_LIBRARY})
endif()

target_compile_options(lvgl-shell PRIVATE -Wall -Wextra -Wpedantic -Wno-unused-parameter)

# Copy the finished binary to bin/ next to the sources (not a folder named
# build/out/dist, which the box may discard).
add_custom_command(TARGET lvgl-shell POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_SOURCE_DIR}/bin"
  COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:lvgl-shell>
          "${CMAKE_SOURCE_DIR}/bin/$<TARGET_FILE_NAME:lvgl-shell>$<$<NOT:$<STREQUAL:${CMAKE_SYSTEM_PROCESSOR},aarch64>>:-${CMAKE_SYSTEM_PROCESSOR}>"
  COMMENT "Installing binary into ${CMAKE_SOURCE_DIR}/bin"
)
