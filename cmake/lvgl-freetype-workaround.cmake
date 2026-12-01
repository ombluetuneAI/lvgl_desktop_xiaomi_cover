# Workaround for LVGL v9.6.0 (do not edit files inside the lvgl submodule).
#
# env_support/cmake/dependencies/freetype.cmake calls lvgl_link_pkg_config()
# with a CMAKE_PACKAGE argument that that function does not accept. CMake then
# treats "CMAKE_PACKAGE" and "Freetype" as link targets and aborts configure.
#
# Avoid that branch entirely: resolve FreeType with find_package, using
# pkg-config only as a hint so a multiarch cross build still picks the
# aarch64 libfreetype.so rather than the host amd64 copy.

set(LV_USE_PKG_CONFIG_FREETYPE OFF CACHE BOOL
    "OFF: work around LVGL v9.6.0 freetype.cmake pkg-config bug" FORCE)
set(LV_USE_FIND_PACKAGE_FREETYPE ON CACHE BOOL
    "ON: resolve FreeType via find_package instead of the broken pkg-config path" FORCE)

find_package(PkgConfig REQUIRED)
pkg_check_modules(PC_FREETYPE REQUIRED freetype2)

if(PC_FREETYPE_INCLUDE_DIRS)
  # ft2build.h and freetype/config/ftheader.h live under the freetype2 include dir.
  list(GET PC_FREETYPE_INCLUDE_DIRS 0 _ft_inc)
  set(FREETYPE_INCLUDE_DIR_ft2build "${_ft_inc}" CACHE PATH "" FORCE)
  set(FREETYPE_INCLUDE_DIR_freetype2 "${_ft_inc}" CACHE PATH "" FORCE)
endif()

if(PC_FREETYPE_LIBRARY_DIRS)
  find_library(FREETYPE_LIBRARY
    NAMES freetype
    HINTS ${PC_FREETYPE_LIBRARY_DIRS}
    NO_DEFAULT_PATH)
endif()
if(NOT FREETYPE_LIBRARY)
  find_library(FREETYPE_LIBRARY NAMES freetype)
endif()

if(NOT FREETYPE_LIBRARY)
  message(FATAL_ERROR
    "FreeType library not found (needed to work around LVGL v9.6.0 CMake). "
    "Install libfreetype-dev for the target architecture.")
endif()

find_package(Freetype REQUIRED)
message(STATUS "lvgl-shell: FreeType via find_package (workaround): ${FREETYPE_LIBRARY}")
