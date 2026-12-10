project(libdarlingdbus)

# The shared loader of Darling's dbus wrapper library (see src/native). It is a
# static library linked into each component that talks to the host's libdbus-1,
# so that there is one function table and one way of finding the library.
find_package(PkgConfig REQUIRED)
pkg_check_modules(PC_DBUS REQUIRED dbus-1)
include_directories(${PC_DBUS_INCLUDE_DIRS})
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/include)

add_darling_static_library(darling_dbus_loader FAT SOURCES darling_dbus.c)
# Its functions are for the component that links it, not part of that component's interface.
target_compile_options(darling_dbus_loader PRIVATE -fvisibility=hidden)
# the header needs the host's dbus headers as well
target_include_directories(darling_dbus_loader PUBLIC
	${CMAKE_CURRENT_SOURCE_DIR}/include
	${PC_DBUS_INCLUDE_DIRS}
)

# The ppc archive (opt-in, see cmake/darling_ppc.cmake). The wrapper it loads (src/native) has a ppc slice, which the
# bridge of mldr converts the calls of. libdbus's architecture header is taken from the host's 32-bit one where there
# is one: the 64-bit one makes dbus_int64_t a long, which has 32 bits on ppc.
if (DARLING_PPC)
	set(_dbus_ppc_arch_includes "")
	foreach (_dir IN ITEMS /usr/lib32/dbus-1.0/include /usr/lib/i386-linux-gnu/dbus-1.0/include)
		if (EXISTS "${_dir}/dbus/dbus-arch-deps.h")
			list(APPEND _dbus_ppc_arch_includes "${_dir}")
		endif ()
	endforeach ()
	if (NOT _dbus_ppc_arch_includes)
		message(WARNING "ppc slice: no 32-bit dbus-arch-deps.h on the host; the ppc dbus loader uses the 64-bit one")
	endif ()
	# for the ppc code that includes darling_dbus.h: not /usr/include itself, which pkg-config names too and whose host
	# headers must not come before the SDK's
	set(_dbus_ppc_includes ${PC_DBUS_INCLUDE_DIRS})
	list(REMOVE_ITEM _dbus_ppc_includes /usr/include)
	set(DARLING_PPC_DBUS_INCLUDE_DIRS ${_dbus_ppc_arch_includes} "${CMAKE_CURRENT_SOURCE_DIR}/include" ${_dbus_ppc_includes}
		CACHE INTERNAL "")
	darling_ppc_static_library(darling_dbus_loader
		SOURCES darling_dbus.c
		INCLUDE_DIRECTORIES ${DARLING_PPC_DBUS_INCLUDE_DIRS}
		COMPILE_OPTIONS -fvisibility=hidden)
endif ()
