project(OpenScripting)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(SUBFRAMEWORK_VERSION "A")

generate_sdk_subframework(OpenScripting
	BASE_PATH ${carbon_sdk_path}
	VERSION ${SUBFRAMEWORK_VERSION}
	HEADER "include/OpenScripting"
)

add_framework(OpenScripting
	FAT
	CURRENT_VERSION
	VERSION ${SUBFRAMEWORK_VERSION}
	PARENT "Carbon"

	SOURCES
		src/OpenScripting.m

	DEPENDENCIES
		system
		objc
		Foundation
)

# The ppc slice (opt-in, see cmake/darling_ppc.cmake), with the functions of Mac OS X 10.4 and 10.5
if (DARLING_PPC)
	set(cf_ppc_mirror_dir "${CMAKE_BINARY_DIR}/src/external/corefoundation/ppc-mirror")
	set(fnd_ppc_mirror "${CMAKE_BINARY_DIR}/src/external/foundation/ppc-mirror/foundation")
	darling_ppc_library(OpenScripting
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/src/OpenScripting.m"
		COMPILE_DEPENDS "${cf_ppc_mirror_dir}/corefoundation.stamp" "${fnd_ppc_mirror}.stamp"
		INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/include"
			"${cf_ppc_mirror_dir}/corefoundation" "${cf_ppc_mirror_dir}/corefoundation/include"
			"${fnd_ppc_mirror}/include" "${fnd_ppc_mirror}/include/Foundation"
		OUTPUT_NAME OpenScripting
		INSTALL_NAME /System/Library/Frameworks/Carbon.framework/Versions/A/Frameworks/OpenScripting.framework/Versions/A/OpenScripting
		COMPATIBILITY_VERSION ${DYLIB_COMPAT_VERSION}
		CURRENT_VERSION ${DYLIB_CURRENT_VERSION}
		LIBRARIES system objc CoreFoundation Foundation
		STATIC_LIBGCC)
	add_dependencies(OpenScripting_ppc cf_ppc_mirror foundation_ppc_mirror_target)
	darling_ppc_merge(OpenScripting OpenScripting)
endif ()
