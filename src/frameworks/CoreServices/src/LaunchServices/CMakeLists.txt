set(SUBFRAMEWORK_VERSION "A")

# LSHostOpenBus.c talks to the host's libdbus-1 (through the wrapper in
# src/native) and needs its headers.
find_package(PkgConfig REQUIRED)
pkg_check_modules(PC_DBUS REQUIRED dbus-1)
include_directories(${PC_DBUS_INCLUDE_DIRS})
# Darling's private commpage capability bits (darling/commpage_caps.h)
include_directories(${CMAKE_SOURCE_DIR}/src/external/xnu/darling/include)

# iigs_file_type.c: the types of Apple IIgs files, by the same rules as in the Apple IIgs support
set(IIGS_DIR ${CMAKE_SOURCE_DIR}/src/frameworks/Carbon/IIgs)
set_source_files_properties(${IIGS_DIR}/iigs_file_type.c PROPERTIES COMPILE_OPTIONS "-fvisibility=hidden")
set_source_files_properties(LSIIgs.c LSIIgsIcon.c PROPERTIES COMPILE_OPTIONS "-I${IIGS_DIR}")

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
		LSClassic.c
		LSClassicIcon.c
		LSIIgsIcon.c
		LSIIgsIconFile.c
		LSIIgs.c
		${IIGS_DIR}/iigs_file_type.c
		LSAccessibility.c
		LSDMach.c
		LaunchServices.cpp
		LSApplicationProxy.m
		LSApplicationRecord.m
		LSBundleProxy.m
		LSRecord.m
		LSPropertyList.m
		# the reader of code signatures, for a record's entitlements
		../../../../tools/codesign/signature.c
		../../../../buildtools/adhoc-sign.c
		LSApplicationWorkspace.m
		LSRunning.m
		LSPrivateGaps.c
		constants.c
		LSHostOpen.c
		LSHostOpenURL.c
		LSHostOpenBus.c
		LSInfo.m
		LSOpen.m
		LSOpenConfiguration.m
		LSOpenWithMenuConstructor.m
		NSURL+LaunchServices.m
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

set_source_files_properties(../../../../tools/codesign/signature.c ../../../../buildtools/adhoc-sign.c PROPERTIES
	COMPILE_OPTIONS "-DADHOC_SIGN_LIBRARY;-fvisibility=hidden")

# LaunchServices re-exports NSUserActivity from Foundation, so images linked against CoreServices find it here.
# The class has different symbols in the two Objective-C ABIs and ld64 fails on a listed symbol a slice lacks, so each
# slice gets its own list (the compiler driver links the slices one by one).
set(_ls_reexport_flags "")
foreach (_ls_arch_list IN ITEMS "i386:reexport-i386.exp" "x86_64:reexport-objc2.exp" "arm64:reexport-objc2.exp")
	string(REPLACE ":" ";" _ls_arch_list "${_ls_arch_list}")
	list(GET _ls_arch_list 0 _ls_arch)
	list(GET _ls_arch_list 1 _ls_list)
	string(APPEND _ls_reexport_flags " -Xarch_${_ls_arch} -Wl,-reexported_symbols_list,\"${CMAKE_CURRENT_SOURCE_DIR}/${_ls_list}\"")
endforeach ()
set_property(TARGET LaunchServices APPEND_STRING PROPERTY LINK_FLAGS "${_ls_reexport_flags}")
set_property(TARGET LaunchServices APPEND PROPERTY LINK_DEPENDS
	${CMAKE_CURRENT_SOURCE_DIR}/reexport-i386.exp ${CMAKE_CURRENT_SOURCE_DIR}/reexport-objc2.exp)

# The ppc slice (opt-in, see cmake/darling_ppc.cmake): the same sources, from a copy without the annotations GCC does
# not know, with the Mach transport to launchservicesd (LSDMachProtocol.h) and the registry under a lock in place of
# FMDatabaseQueue (LSDatabase.h). The modern application record, workspace and proxy classes are not in it.
if (DARLING_PPC)
	set(ls_ppc_mirror "${CMAKE_CURRENT_BINARY_DIR}/ppc-mirror/LaunchServices")
	set(cf_ppc_mirror_dir "${CMAKE_BINARY_DIR}/src/external/corefoundation/ppc-mirror")
	set(fnd_ppc_mirror "${CMAKE_BINARY_DIR}/src/external/foundation/ppc-mirror/foundation")
	set(fmdb_ppc_mirror "${CMAKE_BINARY_DIR}/src/external/fmdb/ppc-mirror/fmdb")
	set(ls_ppc_sources "")
	foreach (source IN ITEMS IconsCore.c LaunchServices.c LSRunning.m constants.c LSHostOpen.c
			LSHostOpenURL.c LSHostOpenBus.c LSInfo.m LSOpen.m UTType.m LSDMach.c LSClassic.c LSClassicIcon.c
			LSIIgsIcon.c LSIIgsIconFile.c LSIIgs.c LSAccessibility.c)
		list(APPEND ls_ppc_sources "${ls_ppc_mirror}/${source}")
	endforeach ()
	darling_ppc_mirror(launchservices_ppc_mirror_target "${CMAKE_CURRENT_SOURCE_DIR}" "${ls_ppc_mirror}"
		BYPRODUCTS ${ls_ppc_sources})
	# (the C++ source is not Objective-C and is compiled as it is, in the C++ of the other slices for ICU's headers)
	list(APPEND ls_ppc_sources LaunchServices.cpp ${IIGS_DIR}/iigs_file_type.c)
	set_source_files_properties(LaunchServices.cpp PROPERTIES PPC_COMPILE_FLAGS "-std=gnu++17")
	darling_ppc_library(LaunchServices
		SOURCES ${ls_ppc_sources}
		COMPILE_DEPENDS "${ls_ppc_mirror}.stamp" "${cf_ppc_mirror_dir}/corefoundation.stamp" "${fnd_ppc_mirror}.stamp"
			"${fmdb_ppc_mirror}.stamp"
		INCLUDE_DIRECTORIES "${ls_ppc_mirror}" "${IIGS_DIR}"
			"${cf_ppc_mirror_dir}/corefoundation" "${cf_ppc_mirror_dir}/corefoundation/include"
			"${fnd_ppc_mirror}/include" "${fnd_ppc_mirror}/include/Foundation" "${fmdb_ppc_mirror}"
			${DARLING_PPC_DBUS_INCLUDE_DIRS} "${CMAKE_SOURCE_DIR}/src/external/xnu/darling/include"
		DEFINITIONS -DU_SHOW_CPLUSPLUS_API=1
		COMPILE_OPTIONS -fconstant-cfstrings
		OUTPUT_NAME LaunchServices
		INSTALL_NAME /System/Library/Frameworks/CoreServices.framework/Versions/A/Frameworks/LaunchServices.framework/Versions/A/LaunchServices
		COMPATIBILITY_VERSION ${DYLIB_COMPAT_VERSION}
		CURRENT_VERSION ${DYLIB_CURRENT_VERSION}
		# libgcc_s.1: the unwinder of C++ code for Mac OS X 10.5 (_Unwind_Resume)
		LIBRARIES system objc CoreFoundation Foundation cxx icucore CarbonCore AE FMDB sqlite3 darling_dbus_loader gcc_s_1
		STATIC_LIBGCC)
	add_dependencies(LaunchServices_ppc launchservices_ppc_mirror_target cf_ppc_mirror foundation_ppc_mirror_target
		fmdb_ppc_mirror_target)
	darling_ppc_merge(LaunchServices LaunchServices)
endif ()

add_subdirectory(launchservicesd)
add_subdirectory(lsregister)
