project(ATS)

remove_sdk_framework(ATS)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "236.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(ATS
    VERSION ${FRAMEWORK_VERSION}
    HEADER "include/ATS"
)

add_framework(ATS
    FAT
    CURRENT_VERSION
    VERSION ${FRAMEWORK_VERSION}
    PARENT ApplicationServices

    SOURCES
        include/ATS/ATSTypes.h
        include/ATS/ATSLayoutTypes.h
        include/ATS/ATSFont.h
        src/ATSUAccess.inc
        src/ATSUFlatten.inc
        src/ATSUGlyphPaths.c
        src/ATSUGlyphMetrics.c
        src/ATSUFontTracking.c
        src/ATSUCallbacks.c
        src/ATSCallbacks.c
        src/ATSFontActivation.c
        src/ATSFontQuery.c
        src/ATSFontTables.c
        src/ATSFontSync.c
        src/ATSFontLegacy.c
    	src/ATS.c
    	src/ATSFonts.c
    	src/ATSUI.c

    DEPENDENCIES
	CarbonCore
	CoreFoundation
	CoreGraphics
	CoreText
	QD
        system
)

set(DYLIB_INSTALL_NAME "/System/Library/Frameworks/ApplicationServices.framework/Versions/A/Frameworks/ATS.framework/Versions/A/Resources/libFontRegistry.dylib")
add_darling_library(FontRegistry SHARED
	src/FontRegistry.c
)
make_fat(FontRegistry)
target_link_libraries(FontRegistry system CoreFoundation CoreText)
set_property(TARGET FontRegistry PROPERTY DYLIB_INSTALL_NAME ${DYLIB_INSTALL_NAME})
install(TARGETS FontRegistry DESTINATION libexec/darling/System/Library/Frameworks/ApplicationServices.framework/Versions/A/Frameworks/ATS.framework/Versions/A/Resources)

if (DARLING_PPC)
	darling_ppc_framework(ATS PARENT ApplicationServices SOURCES src/ATSFontSync.c src/ATSUGlyphMetrics.c src/ATSUFontTracking.c src/ATSUGlyphPaths.c src/ATSUCallbacks.c src/ATSCallbacks.c src/ATSFontActivation.c src/ATSFontQuery.c src/ATSFontTables.c src/ATSFontLegacy.c src/ATS.c src/ATSFonts.c src/ATSUI.c LIBRARIES CarbonCore CoreFoundation CoreGraphics CoreText QD)
endif ()

if (ENABLE_TESTS)
	set(DARLING_TEST_RUNNER "darling;exec" CACHE STRING
		"Command list used to execute Darwin regression programs")
	foreach (arch IN ITEMS x86_64 i386)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif ()
		foreach (source IN ITEMS ats_font_family_name atsui_highlight font_registry)
			set(test ${source}_${arch})
			add_darling_executable(${test} ARCHS ${arch} SOURCES ${CMAKE_SOURCE_DIR}/tests/src/${source}.c)
			target_link_libraries(${test} ApplicationServices)
			add_test(NAME ${test} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${test}>)
			set_tests_properties(${test} PROPERTIES TIMEOUT 90)
		endforeach ()
	endforeach ()
	# Font features, with the fonts of cocotron's test fixtures
	set(feature_fonts "/Volumes/SystemRoot${CMAKE_SOURCE_DIR}/src/external/cocotron/tests/font-features")
	foreach (arch IN ITEMS x86_64 i386)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif ()
		foreach (source IN ITEMS atsui_style atsui_font_features)
			set(test ${source}_${arch})
			add_darling_executable(${test} ARCHS ${arch} SOURCES ${CMAKE_SOURCE_DIR}/tests/src/${source}.c)
			target_link_libraries(${test} ApplicationServices)
			add_test(NAME ${test} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${test}> ${feature_fonts})
			set_tests_properties(${test} PROPERTIES TIMEOUT 90)
		endforeach ()
	endforeach ()
	if (TARGET ATS_ppc)
		darling_ppc_executable(atsui_font_features
			SOURCES ${CMAKE_SOURCE_DIR}/tests/src/atsui_font_features.c
			START_FILE crt1.10.5
			LIBRARIES ApplicationServices system)
		add_custom_target(atsui_font_features_ppc_build ALL)
		add_dependencies(atsui_font_features_ppc_build atsui_font_features_ppc)
		add_test(NAME atsui_font_features_ppc COMMAND ${DARLING_TEST_RUNNER}
			"$<TARGET_PROPERTY:atsui_font_features_ppc,PPC_FILE>" ${feature_fonts})
		set_tests_properties(atsui_font_features_ppc PROPERTIES TIMEOUT 600)
	endif ()
endif ()
