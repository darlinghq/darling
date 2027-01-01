project(Print)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "271.0.0")

set(SUBFRAMEWORK_VERSION "A")

generate_sdk_subframework(Print
	BASE_PATH ${carbon_sdk_path}
	VERSION ${SUBFRAMEWORK_VERSION}
	HEADER "include/Print"
)

add_framework(Print
	FAT
	CURRENT_VERSION
	VERSION ${SUBFRAMEWORK_VERSION}
	PARENT "Carbon"

	SOURCES
		src/Print.c
		src/PMApplication.c
		src/PMLegacyDialogs.c
		src/PMDialogs.m

	DEPENDENCIES
		system
		objc
		CoreFoundation
		Foundation
		ApplicationServices
		PrintCore
		HIToolbox
		CarbonCore
)

# The ppc slice (opt-in, see cmake/darling_ppc.cmake)
if (DARLING_PPC)
	set(cf_ppc_mirror_dir "${CMAKE_BINARY_DIR}/src/external/corefoundation/ppc-mirror")
	set(fnd_ppc_mirror "${CMAKE_BINARY_DIR}/src/external/foundation/ppc-mirror/foundation")
	set(print_ppc_sources src/Print.c src/PMApplication.c src/PMLegacyDialogs.c src/PMDialogs.m)
	list(TRANSFORM print_ppc_sources PREPEND "${CMAKE_CURRENT_SOURCE_DIR}/")
	darling_ppc_library(Print
		SOURCES ${print_ppc_sources}
		COMPILE_DEPENDS "${cf_ppc_mirror_dir}/corefoundation.stamp" "${fnd_ppc_mirror}.stamp"
		INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/include"
			"${cf_ppc_mirror_dir}/corefoundation" "${cf_ppc_mirror_dir}/corefoundation/include"
			"${fnd_ppc_mirror}/include" "${fnd_ppc_mirror}/include/Foundation"
		COMPILE_OPTIONS -fconstant-cfstrings
		OUTPUT_NAME Print
		INSTALL_NAME /System/Library/Frameworks/Carbon.framework/Versions/A/Frameworks/Print.framework/Versions/A/Print
		COMPATIBILITY_VERSION ${DYLIB_COMPAT_VERSION}
		CURRENT_VERSION ${DYLIB_CURRENT_VERSION}
		LIBRARIES system objc CoreFoundation Foundation ApplicationServices CarbonCore PrintCore HIToolbox
		STATIC_LIBGCC)
	add_dependencies(Print_ppc cf_ppc_mirror foundation_ppc_mirror_target)
	darling_ppc_merge(Print Print)
endif ()
