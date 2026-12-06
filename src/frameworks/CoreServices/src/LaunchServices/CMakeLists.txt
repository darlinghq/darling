set(SUBFRAMEWORK_VERSION "A")

# LSHostOpenBus.c talks to the host's libdbus-1 (through the wrapper in
# src/native) and needs its headers.
find_package(PkgConfig REQUIRED)
pkg_check_modules(PC_DBUS REQUIRED dbus-1)
include_directories(${PC_DBUS_INCLUDE_DIRS})

generate_sdk_subframework(LaunchServices
	BASE_PATH ${coreservices_sdk_path}
	VERSION ${SUBFRAMEWORK_VERSION}
	HEADER "../../include/LaunchServices"
)

add_framework(LaunchServices
	FAT
	CURRENT_VERSION
	VERSION ${SUBFRAMEWORK_VERSION}
	PARENT "CoreServices"

	SOURCES
		IconsCore.c
		LaunchServices.c
		LaunchServices.cpp
		LSApplicationProxy.m
		LSBundleProxy.m
		LSApplicationWorkspace.m
		LSRunning.m
		constants.c
		LSHostOpen.c
		LSHostOpenURL.c
		LSHostOpenBus.c
		LSInfo.m
		LSOpen.m
		UTType.m

	DEPENDENCIES
		CoreFoundation
		Foundation
		cxx
		icucore
		system
		bsm.0
		CarbonCore
		AE
		FMDB
		darling_dbus_loader
)

# LaunchServices re-exports NSUserActivity from Foundation, so images linked against CoreServices find it here.
# The class has different symbols in the two Objective-C ABIs and ld64 fails on a listed symbol a slice lacks, so each
# slice gets its own list (the compiler driver links the slices one by one).
set(_ls_reexport_flags "")
foreach (_ls_arch_list IN ITEMS "i386:reexport-i386.exp" "x86_64:reexport-objc2.exp" "arm64:reexport-objc2.exp")
	string(REPLACE ":" ";" _ls_arch_list "${_ls_arch_list}")
	list(GET _ls_arch_list 0 _ls_arch)
	list(GET _ls_arch_list 1 _ls_list)
	string(APPEND _ls_reexport_flags " -Xarch_${_ls_arch} -Wl,-reexported_symbols_list,${CMAKE_CURRENT_SOURCE_DIR}/${_ls_list}")
endforeach ()
set_property(TARGET LaunchServices APPEND_STRING PROPERTY LINK_FLAGS "${_ls_reexport_flags}")
set_property(TARGET LaunchServices APPEND PROPERTY LINK_DEPENDS
	${CMAKE_CURRENT_SOURCE_DIR}/reexport-i386.exp ${CMAKE_CURRENT_SOURCE_DIR}/reexport-objc2.exp)

add_subdirectory(launchservicesd)
add_subdirectory(lsregister)
