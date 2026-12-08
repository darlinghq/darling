project(liblaunch)

cmake_minimum_required(VERSION 3.13)

include_directories(
	${CMAKE_CURRENT_BINARY_DIR}
	${CMAKE_CURRENT_SOURCE_DIR}/../src
)

add_definitions(-w -nostdinc)

set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -fblocks -include ${CMAKE_SOURCE_DIR}/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk/usr/include/sys/fileport.h -ggdb")
set(CMAKE_SHARED_LINKER_FLAGS "${CMAKE_SHARED_LINKER_FLAGS} -nostdlib")

mig(job.defs)
mig(helper.defs)

set(launch_sources
	libbootstrap.c
	liblaunch.c
	libvproc.c
	${CMAKE_CURRENT_BINARY_DIR}/jobUser.c
	${CMAKE_CURRENT_BINARY_DIR}/helperServer.c
)

if (DARLING_PPC)
	# The ppc slice has the bootstrap interface (the lookups and registrations of the bootstrap server) and the
	# launch and vproc interfaces of Mac OS X 10.4 and 10.5 (launch_msg, spawn_via_launchd), without the vproc
	# transactions of 10.6, which need libdispatch
	set(MIG_MULTIARCH ppc)
	mig(job.defs)
	mig(helper.defs)
	unset(MIG_MULTIARCH)
	set(launch_ppc_sources
		libbootstrap.c
		liblaunch.c
		libvproc.c
		${CMAKE_CURRENT_BINARY_DIR}/job-ppc-User.c
		${CMAKE_CURRENT_BINARY_DIR}/helper-ppc-Server.c
	)
	# libbootstrap.c and libvproc.c include job.h, helper.h and helperServer.h, which the plain mig() calls above write: a
	# build of the ppc slices alone has nothing else that makes them (see _darling_ppc_finalize)
	add_custom_target(launch_ppc_headers DEPENDS
		${CMAKE_CURRENT_BINARY_DIR}/job.h ${CMAKE_CURRENT_BINARY_DIR}/helper.h ${CMAKE_CURRENT_BINARY_DIR}/helperServer.h)
	set_property(GLOBAL APPEND PROPERTY DARLING_PPC_GENERATOR_TARGETS launch_ppc_headers)
endif ()

set(DYLIB_INSTALL_NAME "/usr/lib/system/liblaunch.dylib")
add_circular(launch FAT PPC
	PPC_SOURCES ${launch_ppc_sources}
	PPC_SIBLINGS system_c system_kernel platform system_malloc system_pthread system_dyld
	PPC_STRICT
	SOURCES
		${launch_sources}
	SIBLINGS
		system_c
		system_kernel
		system_dyld
	DEPENDENCIES
		system_pthread
		system_malloc
		platform
		libdispatch_shared
		compiler_rt
)

install(TARGETS launch DESTINATION libexec/darling/usr/lib/system)

