project(ImageCapture)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "5.0.0")

set(SUBFRAMEWORK_VERSION "A")

generate_sdk_subframework(ImageCapture
	BASE_PATH ${carbon_sdk_path}
	VERSION ${SUBFRAMEWORK_VERSION}
	HEADER "include/ImageCapture"
)

add_framework(ImageCapture
	FAT
	CURRENT_VERSION
	VERSION ${SUBFRAMEWORK_VERSION}
	PARENT "Carbon"

	SOURCES
		src/ImageCapture.m
		src/ICAConstants.c
		# The scanners, on the private scanner library (../../ScannerSupport)
		src/ICAScanner.m

	DEPENDENCIES
		system
		objc
		CoreFoundation
		CoreServices
		Foundation
		DarlingScanner
)

# The headers of the scanner backend, with the host adapter's types.
target_include_directories(ImageCapture PRIVATE
	${CMAKE_SOURCE_DIR}/src/startup/mldr/elfcalls
	${CMAKE_SOURCE_DIR}/src/startup/mldr/host-sane
	${CMAKE_CURRENT_SOURCE_DIR}/../../ScannerSupport
)

# The ppc slice (opt-in, see cmake/darling_ppc.cmake)
if (DARLING_PPC)
	set(cf_ppc_mirror_dir "${CMAKE_BINARY_DIR}/src/external/corefoundation/ppc-mirror")
	set(fnd_ppc_mirror "${CMAKE_BINARY_DIR}/src/external/foundation/ppc-mirror/foundation")
	darling_ppc_library(ImageCapture
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/src/ImageCapture.m" "${CMAKE_CURRENT_SOURCE_DIR}/src/ICAConstants.c"
		COMPILE_DEPENDS "${cf_ppc_mirror_dir}/corefoundation.stamp" "${fnd_ppc_mirror}.stamp"
		INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/include"
			"${cf_ppc_mirror_dir}/corefoundation" "${cf_ppc_mirror_dir}/corefoundation/include"
			"${fnd_ppc_mirror}/include" "${fnd_ppc_mirror}/include/Foundation"
		COMPILE_OPTIONS -fconstant-cfstrings
		OUTPUT_NAME ImageCapture
		INSTALL_NAME /System/Library/Frameworks/Carbon.framework/Versions/A/Frameworks/ImageCapture.framework/Versions/A/ImageCapture
		COMPATIBILITY_VERSION ${DYLIB_COMPAT_VERSION}
		CURRENT_VERSION ${DYLIB_CURRENT_VERSION}
		LIBRARIES system objc CoreFoundation Foundation
		STATIC_LIBGCC)
	add_dependencies(ImageCapture_ppc cf_ppc_mirror foundation_ppc_mirror_target)
	darling_ppc_merge(ImageCapture ImageCapture)
endif ()
