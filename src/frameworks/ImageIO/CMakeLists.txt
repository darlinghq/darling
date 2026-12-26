project(ImageIO)

remove_sdk_framework(ImageIO)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")
set(heif_includes
    "${CMAKE_SOURCE_DIR}/src/startup/mldr/elfcalls"
    "${CMAKE_SOURCE_DIR}/src/startup/mldr/host-heif"
)

generate_sdk_framework(ImageIO
    VERSION ${FRAMEWORK_VERSION}
    HEADER "include/ImageIO"
)

add_framework(ImageIO
    FAT
    CURRENT_VERSION
    VERSION ${FRAMEWORK_VERSION}

    SOURCES
	    src/CGImageDestination.m
	    src/CGImageMetadata.c
	    src/CGImageMetadataXMP.m
	    src/CGImageProperties.m
	    src/CGImageSource.m
	    src/ImageIOASTC.m
	    src/ImageIOHEIF.m

    DEPENDENCIES
        system
        objc
        Foundation
	    CoreFoundation
	    Onyx2D # Should be independent?
	    darling_texturecodec # the ASTC decoder, static and not exported
)

target_include_directories(ImageIO PRIVATE ${heif_includes})

# The ppc slice (opt-in, see cmake/darling_ppc.cmake). ImageIO was part of ApplicationServices on Mac OS X 10.4 and
# 10.5; its API here has no Block.
if (DARLING_PPC)
	set(iio_ppc_mirror "${CMAKE_CURRENT_BINARY_DIR}/ppc-mirror/imageio")
	set(cf_ppc_mirror_dir "${CMAKE_BINARY_DIR}/src/external/corefoundation/ppc-mirror")
	set(fnd_ppc_mirror "${CMAKE_BINARY_DIR}/src/external/foundation/ppc-mirror/foundation")
	set(o2_ppc_mirror "${CMAKE_BINARY_DIR}/src/external/cocotron/Onyx2D/ppc-mirror/onyx2d")
	set(cg_ppc_mirror "${CMAKE_BINARY_DIR}/src/external/cocotron/CoreGraphics/ppc-mirror/coregraphics")
	set(imageio_ppc_sources "")
	foreach (source IN ITEMS CGImageDestination.m CGImageProperties.m CGImageSource.m ImageIOASTC.m ImageIOHEIF.m)
		list(APPEND imageio_ppc_sources "${iio_ppc_mirror}/src/${source}")
	endforeach ()
	darling_ppc_mirror(imageio_ppc_mirror_target "${CMAKE_CURRENT_SOURCE_DIR}" "${iio_ppc_mirror}"
		BYPRODUCTS ${imageio_ppc_sources})
	darling_ppc_library(ImageIO
		SOURCES ${imageio_ppc_sources}
		COMPILE_DEPENDS "${iio_ppc_mirror}.stamp" "${cf_ppc_mirror_dir}/corefoundation.stamp" "${fnd_ppc_mirror}.stamp"
			"${o2_ppc_mirror}.stamp" "${cg_ppc_mirror}.stamp"
		DEFINITIONS -DDEPLOYMENT_TARGET_MACOSX=1 -D__CONSTANT_CFSTRINGS__=1 -D__CONSTANT_STRINGS__=1
			-DOBJC_OLD_DISPATCH_PROTOTYPES=1 -DDTC_API=
		INCLUDE_DIRECTORIES
			"${iio_ppc_mirror}/src" "${iio_ppc_mirror}/include"
			"${cg_ppc_mirror}/include" "${o2_ppc_mirror}/include"
			"${cf_ppc_mirror_dir}/corefoundation" "${cf_ppc_mirror_dir}/corefoundation/include"
			"${fnd_ppc_mirror}/include" "${fnd_ppc_mirror}/include/Foundation"
			"${CMAKE_SOURCE_DIR}/src/libtexturecodec/include" ${heif_includes}
		COMPILE_OPTIONS
			-x objective-c -fnext-runtime -fobjc-exceptions -fconstant-cfstrings
			-include math.h -include stdlib.h -include CoreFoundation/CoreFoundation.h -include Foundation/Foundation.h
		OUTPUT_NAME ImageIO
		INSTALL_NAME /System/Library/Frameworks/ImageIO.framework/Versions/A/ImageIO
		COMPATIBILITY_VERSION ${DYLIB_COMPAT_VERSION}
		CURRENT_VERSION ${DYLIB_CURRENT_VERSION}
		LIBRARIES system objc Foundation CoreFoundation Onyx2D darling_texturecodec
		STATIC_LIBGCC)
	add_dependencies(ImageIO_ppc imageio_ppc_mirror_target coregraphics_ppc_mirror_target onyx2d_ppc_mirror_target
		cf_ppc_mirror foundation_ppc_mirror_target)
	darling_ppc_merge(ImageIO ImageIO)
endif ()

if (ENABLE_TESTS)
	set(DARLING_TEST_RUNNER "darling;exec" CACHE STRING
		"Command list used to execute Darwin regression programs")
	foreach (arch IN ITEMS x86_64 i386)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif ()
		set(test imageio_metadata_xmp_${arch})
		add_darling_executable(${test} ARCHS ${arch} SOURCES ${CMAKE_SOURCE_DIR}/tests/src/imageio_metadata_xmp.m)
		target_link_libraries(${test} objc Foundation CoreFoundation ImageIO)
		add_test(NAME ${test} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${test}>)
		set_tests_properties(${test} PROPERTIES TIMEOUT 90)
	endforeach ()
endif ()
