project(CommonPanels)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "101.0.0")

set(SUBFRAMEWORK_VERSION "A")

generate_sdk_subframework(CommonPanels
	BASE_PATH ${carbon_sdk_path}
	VERSION ${SUBFRAMEWORK_VERSION}
	HEADER "include/CommonPanels"
)

add_framework(CommonPanels
	FAT
	CURRENT_VERSION
	VERSION ${SUBFRAMEWORK_VERSION}
	PARENT "Carbon"

	SOURCES
		src/CommonPanels.m
		src/ColorConversion.c
		src/NSL.c
		include/CommonPanels/NSL.h

	DEPENDENCIES
		system
		objc
		Foundation
		CoreServices
		CoreFoundation
		HIToolbox
)

# The ppc slice (opt-in, see cmake/darling_ppc.cmake)
if (DARLING_PPC)
	set(cf_ppc_mirror_dir "${CMAKE_BINARY_DIR}/src/external/corefoundation/ppc-mirror")
	set(fnd_ppc_mirror "${CMAKE_BINARY_DIR}/src/external/foundation/ppc-mirror/foundation")
	darling_ppc_library(CommonPanels
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/src/CommonPanels.m" "${CMAKE_CURRENT_SOURCE_DIR}/src/ColorConversion.c"
			"${CMAKE_CURRENT_SOURCE_DIR}/src/NSL.c"
		COMPILE_DEPENDS "${cf_ppc_mirror_dir}/corefoundation.stamp" "${fnd_ppc_mirror}.stamp"
		INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/include"
			"${cf_ppc_mirror_dir}/corefoundation" "${cf_ppc_mirror_dir}/corefoundation/include"
			"${fnd_ppc_mirror}/include" "${fnd_ppc_mirror}/include/Foundation"
		COMPILE_OPTIONS -fconstant-cfstrings
		OUTPUT_NAME CommonPanels
		INSTALL_NAME /System/Library/Frameworks/Carbon.framework/Versions/A/Frameworks/CommonPanels.framework/Versions/A/CommonPanels
		COMPATIBILITY_VERSION ${DYLIB_COMPAT_VERSION}
		CURRENT_VERSION ${DYLIB_CURRENT_VERSION}
		LIBRARIES system objc CoreFoundation Foundation CoreServices HIToolbox
		STATIC_LIBGCC)
	add_dependencies(CommonPanels_ppc cf_ppc_mirror foundation_ppc_mirror_target)
	darling_ppc_merge(CommonPanels CommonPanels)
endif ()
