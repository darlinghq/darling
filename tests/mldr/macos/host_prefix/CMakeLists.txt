# SPDX-License-Identifier: GPL-3.0-only
# The find_package and pkg_check_modules calls of cocotron's Onyx2D, CoreText, CoreGraphics and AppKit CMakeLists.txt (cocotron
# f4930dde46), in one project. Writes what they found to found.txt, one "VARIABLE=value" per line, for host_prefix_test.sh.
cmake_minimum_required(VERSION 3.20)
# C and OBJC, the languages Darling enables: the compiler checks run, and could change where CMake searches
project(host_prefix_probe C OBJC)

find_package(Freetype REQUIRED)
find_package(PNG REQUIRED)
find_package(TIFF REQUIRED)
find_package(JPEG REQUIRED)
find_package(GIF REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(PC_FONTCONFIG fontconfig)
pkg_check_modules(PC_DBUS REQUIRED dbus-1)
pkg_check_modules(PC_CAIRO cairo)

set(found "")
foreach(v FREETYPE_INCLUDE_DIRS FREETYPE_LIBRARY PNG_INCLUDE_DIRS PNG_LIBRARIES TIFF_INCLUDE_DIRS TIFF_LIBRARIES
		JPEG_INCLUDE_DIRS JPEG_LIBRARIES GIF_INCLUDE_DIR GIF_LIBRARY ZLIB_INCLUDE_DIRS ZLIB_LIBRARIES
		PC_FONTCONFIG_FOUND PC_FONTCONFIG_INCLUDE_DIRS PC_FONTCONFIG_LIBRARIES PC_FONTCONFIG_LINK_LIBRARIES
		PC_DBUS_FOUND PC_DBUS_INCLUDE_DIRS PC_DBUS_LIBRARIES PC_DBUS_LINK_LIBRARIES PC_CAIRO_FOUND
		PKG_CONFIG_EXECUTABLE)
	string(APPEND found "${v}=${${v}}\n")
endforeach()
file(WRITE "${CMAKE_BINARY_DIR}/found.txt" "${found}")
