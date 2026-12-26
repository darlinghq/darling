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
    	src/ATS.c
    	src/ATSFonts.c
    	src/ATSUI.c

    DEPENDENCIES
	CoreFoundation
	CoreGraphics
	CoreText
	QD
        system
)

if (DARLING_PPC)
	darling_ppc_framework(ATS PARENT ApplicationServices SOURCES src/ATS.c src/ATSFonts.c src/ATSUI.c LIBRARIES CoreFoundation CoreGraphics CoreText QD)
endif ()

if (ENABLE_TESTS)
	set(DARLING_TEST_RUNNER "darling;exec" CACHE STRING
		"Command list used to execute Darwin regression programs")
	foreach (arch IN ITEMS x86_64 i386)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif ()
		set(test ats_font_family_name_${arch})
		add_darling_executable(${test} ARCHS ${arch} SOURCES ${CMAKE_SOURCE_DIR}/tests/src/ats_font_family_name.c)
		target_link_libraries(${test} ApplicationServices)
		add_test(NAME ${test} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${test}>)
		set_tests_properties(${test} PROPERTIES TIMEOUT 90)
	endforeach ()
endif ()
