project(NavigationServices)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "226.0.0")

set(SUBFRAMEWORK_VERSION "A")

generate_sdk_subframework(NavigationServices
	BASE_PATH ${carbon_sdk_path}
	VERSION ${SUBFRAMEWORK_VERSION}
	HEADER "include/NavigationServices"
)

add_framework(NavigationServices
	FAT
	CURRENT_VERSION
	VERSION ${SUBFRAMEWORK_VERSION}
	PARENT "Carbon"

	SOURCES
		src/Navigation.m

	DEPENDENCIES
		system
		CoreFoundation
		CoreServices
		Foundation
		objc
		HIToolbox
		QD
)

# The ppc slice (opt-in, see cmake/darling_ppc.cmake)
if (DARLING_PPC)
	set(cf_ppc_mirror_dir "${CMAKE_BINARY_DIR}/src/external/corefoundation/ppc-mirror")
	set(fnd_ppc_mirror "${CMAKE_BINARY_DIR}/src/external/foundation/ppc-mirror/foundation")
	darling_ppc_library(NavigationServices
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/src/Navigation.m"
		COMPILE_DEPENDS "${cf_ppc_mirror_dir}/corefoundation.stamp" "${fnd_ppc_mirror}.stamp"
		INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/include"
			"${cf_ppc_mirror_dir}/corefoundation" "${cf_ppc_mirror_dir}/corefoundation/include"
			"${fnd_ppc_mirror}/include" "${fnd_ppc_mirror}/include/Foundation"
		COMPILE_OPTIONS -fconstant-cfstrings
		OUTPUT_NAME NavigationServices
		INSTALL_NAME /System/Library/Frameworks/Carbon.framework/Versions/A/Frameworks/NavigationServices.framework/Versions/A/NavigationServices
		COMPATIBILITY_VERSION ${DYLIB_COMPAT_VERSION}
		CURRENT_VERSION ${DYLIB_CURRENT_VERSION}
		LIBRARIES system objc CoreFoundation Foundation CoreServices HIToolbox QD
		STATIC_LIBGCC)
	add_dependencies(NavigationServices_ppc cf_ppc_mirror foundation_ppc_mirror_target)
	darling_ppc_merge(NavigationServices NavigationServices)
endif ()
