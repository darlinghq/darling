# CMake's own FindPkgConfig, with the host's /usr/include taken out of what pkg_check_modules gives.
#
# FindPkgConfig asks pkg-config for the system include directory too
# (PKG_CONFIG_ALLOW_SYSTEM_CFLAGS=1), and pkgconf 2 gives it (Ubuntu 26.04: pkgconf 2.5, CMake 4.2),
# so a module's *_INCLUDE_DIRS and *_CFLAGS end in /usr/include. src/CMakeLists.txt unsets the
# implicit include directories, so CMake no longer drops it, and a Darwin target built with
# -nostdinc then reads the host's <endian.h>, whose glibc headers want the multiarch
# <bits/wordsize.h> (keychain's corecrypto includes through dbus-1's flags). A module never adds the
# host's own include directory itself: it is taken out here, once, for every find_package(PkgConfig)
# and include(FindPkgConfig) in the tree (CMAKE_MODULE_PATH puts this file first).
include("${CMAKE_ROOT}/Modules/FindPkgConfig.cmake")

macro(pkg_check_modules _darling_pkg_prefix)
	_pkg_check_modules(${_darling_pkg_prefix} ${ARGN})
	foreach(_darling_pkg_var IN ITEMS INCLUDE_DIRS STATIC_INCLUDE_DIRS)
		if(DEFINED ${_darling_pkg_prefix}_${_darling_pkg_var})
			list(REMOVE_ITEM ${_darling_pkg_prefix}_${_darling_pkg_var} /usr/include)
		endif()
	endforeach()
	foreach(_darling_pkg_var IN ITEMS CFLAGS STATIC_CFLAGS CFLAGS_OTHER)
		if(DEFINED ${_darling_pkg_prefix}_${_darling_pkg_var})
			list(REMOVE_ITEM ${_darling_pkg_prefix}_${_darling_pkg_var} -I/usr/include)
		endif()
	endforeach()
endmacro()
