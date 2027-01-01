project(QD)

remove_sdk_framework(QD)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

# elfcalls.h: whether the pixels of a window port were written (QDDrawing.c)
include_directories("${CMAKE_SOURCE_DIR}/src/startup/mldr/elfcalls")

generate_sdk_framework(QD
    VERSION ${FRAMEWORK_VERSION}
    HEADER "include/QD"
)

add_framework(QD
    FAT
    CURRENT_VERSION
    VERSION ${FRAMEWORK_VERSION}
    PARENT ApplicationServices

    SOURCES
        src/QDNamedCursors.c
        src/QDColorMatching.c
        src/QDCursorComponents.c
        include/QD/ATSUnicodeTypes.h
        include/QD/ATSUnicodeGlyphs.h
        include/QD/ATSUnicodeDrawing.h
        include/QD/ATSUnicodeFlattening.h
        include/QD/ATSUnicodeDirectAccess.h
        include/QD/ATSUnicodeFonts.h
        include/QD/ATSUnicodeObjects.h
        include/QD/Quickdraw.h
        include/QD/QuickdrawText.h
        include/QD/Palettes.h
        include/QD/Fonts.h
		include/QD/FontSync.h
        include/QD/Displays.h
        include/QD/Video.h
        include/QD/PictUtils.h
        include/QD/QDPictToCGContext.h
        src/QDLegacy.c
    	src/QD.c
    	src/QDRects.c
    	src/QDRegions.c
    	src/QDLines.c
    	src/QDPorts.c
    	src/QDCallerPorts.c
    	src/QDPortState.c
    	src/QDRgnDef.c
    	src/QDPolygons.c
    	src/QDDevices.c
    	src/QDDisplayManager.c
    	src/QDColor.c
    	src/QDCursor.c
    	src/QDProcs.c
    	src/QDPictures.c
    	src/QDPictInfo.c
    	src/QDShapes.c
    	src/QDDrawing.c
    	src/QDBridge.c
    	src/QDText.c
		src/QDTextFlags.c
    	src/QDTextLayout.c
    	src/QDFonts.c
    	src/QDBitmapFont.c
    	src/QDUtils.c
    	src/QDPixPat.c
    	src/QDPalettes.c

    DEPENDENCIES
	CarbonCore
	CoreFoundation
	CoreGraphics
	ColorSyncLegacy
	CoreText
        system
)

if (ENABLE_TESTS AND "i386" IN_LIST DARLING_ARCHS)
	# Worlds of 1 to 8 bits over the program's memory; no window is made
	set(DARLING_TEST_RUNNER "darling;exec" CACHE STRING
		"Command list used to execute Darwin regression programs")
	add_darling_executable(qd_gworld_from_ptr_indexed ARCHS i386 SOURCES ${CMAKE_SOURCE_DIR}/tests/src/qd_gworld_from_ptr_indexed.c)
	target_link_libraries(qd_gworld_from_ptr_indexed Carbon CoreGraphics CoreFoundation)
	add_test(NAME qd_gworld_from_ptr_indexed COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:qd_gworld_from_ptr_indexed>)
	set_tests_properties(qd_gworld_from_ptr_indexed PROPERTIES TIMEOUT 90)
endif ()

if (DARLING_PPC)
	set(qd_ppc_sources "")
	foreach (source IN ITEMS QDColorMatching.c QDNamedCursors.c QDCursorComponents.c QDLegacy.c QD.c QDRects.c QDRegions.c QDLines.c QDPorts.c QDCallerPorts.c QDPortState.c QDRgnDef.c QDPolygons.c QDDevices.c QDDisplayManager.c
			QDColor.c QDCursor.c QDProcs.c QDPictures.c QDPictInfo.c QDShapes.c QDDrawing.c QDBridge.c QDText.c QDTextFlags.c QDTextLayout.c QDFonts.c QDBitmapFont.c QDUtils.c
			QDPixPat.c QDPalettes.c)
		list(APPEND qd_ppc_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/${source}")
	endforeach ()
	set(cf_ppc_mirror_dir "${CMAKE_BINARY_DIR}/src/external/corefoundation/ppc-mirror")
	set(cg_ppc_mirror "${CMAKE_BINARY_DIR}/src/external/cocotron/CoreGraphics/ppc-mirror/coregraphics")
	set(o2_ppc_mirror "${CMAKE_BINARY_DIR}/src/external/cocotron/Onyx2D/ppc-mirror/onyx2d")
	darling_ppc_library(QD
		SOURCES ${qd_ppc_sources}
		COMPILE_DEPENDS "${cf_ppc_mirror_dir}/corefoundation.stamp" "${cg_ppc_mirror}.stamp" "${o2_ppc_mirror}.stamp"
		INCLUDE_DIRECTORIES
			"${CMAKE_CURRENT_SOURCE_DIR}/src" "${CMAKE_SOURCE_DIR}/src/startup/mldr/elfcalls"
			"${cg_ppc_mirror}/include" "${o2_ppc_mirror}/include"
			"${cf_ppc_mirror_dir}/corefoundation" "${cf_ppc_mirror_dir}/corefoundation/include"
		OUTPUT_NAME QD
		INSTALL_NAME /System/Library/Frameworks/ApplicationServices.framework/Versions/A/Frameworks/QD.framework/Versions/A/QD
		COMPATIBILITY_VERSION ${DYLIB_COMPAT_VERSION}
		CURRENT_VERSION ${DYLIB_CURRENT_VERSION}
		LIBRARIES system CarbonCore CoreFoundation CoreGraphics CoreText ColorSyncLegacy
		STATIC_LIBGCC)
	add_dependencies(QD_ppc cf_ppc_mirror coregraphics_ppc_mirror_target onyx2d_ppc_mirror_target)
	darling_ppc_merge(QD QD)
endif ()
