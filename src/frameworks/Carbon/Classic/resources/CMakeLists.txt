# SPDX-License-Identifier: GPL-3.0-only
# ClassicSystem.rsrc: the resources a classic Mac OS application expects to find in the System file, written by
# Darling (see PROVENANCE.md). The .r files are the source; rsrc_compile.py (Python 3, which the build needs anyway)
# compiles the subset of the Rez language they use into a data fork resource file, the raw bytes of a resource fork,
# which FSOpenResourceFile reads. It is installed next to the classic launcher (LaunchCFMApp), which opens it before the
# application's own file so that it ends up after it in the resource chain, as the System file was.
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
	cmake_minimum_required(VERSION 3.16)  # SKIP_RETURN_CODE, FIXTURES_SETUP
	project(classic-system-resources NONE)
	enable_testing()
endif()

find_package(Python3 REQUIRED COMPONENTS Interpreter)

set(CLASSIC_SYSTEM_SOURCES
	Patterns.r
	Cursors.r
	Icons.r
	Keyboard.r
	NumberAndDate.r
	StringManipulation.r
	Tokens.r
	Dialogs.r
	Lists.r
	SystemFont.r
	Sounds.r
	Windows.r
	Controls.r
	Packages.r
)

set(CLASSIC_SYSTEM_RSRC ${CMAKE_CURRENT_BINARY_DIR}/ClassicSystem.rsrc)
list(TRANSFORM CLASSIC_SYSTEM_SOURCES PREPEND ${CMAKE_CURRENT_SOURCE_DIR}/ OUTPUT_VARIABLE _sources)

add_custom_command(OUTPUT ${CLASSIC_SYSTEM_RSRC}
	COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/rsrc_compile.py ${CLASSIC_SYSTEM_RSRC} ${_sources}
	DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/rsrc_compile.py ${_sources}
	COMMENT "Compiling ClassicSystem.rsrc"
	VERBATIM)
add_custom_target(ClassicSystem ALL DEPENDS ${CLASSIC_SYSTEM_RSRC})

# The fixed place the launcher looks (cfm_system.h): the Resources directory of the Carbon framework
install(FILES ${CLASSIC_SYSTEM_RSRC}
	DESTINATION libexec/darling/System/Library/Frameworks/Carbon.framework/Versions/A/Resources)
# The system font in it (SystemFont.r) is under the SIL Open Font License, which goes with every copy of the font
install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/OFL-ArkPixel.txt
	DESTINATION libexec/darling/System/Library/Frameworks/Carbon.framework/Versions/A/Resources
	RENAME ClassicSystem-Font-OFL.txt)

add_test(NAME classic_system_compile
	COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/rsrc_compile_test.py ${CMAKE_CURRENT_SOURCE_DIR}/rsrc_compile.py)
# SystemFont.r is made from BDF fonts by bdf_to_nfnt.py (not at build time: the source font is not in the tree; PROVENANCE.md)
add_test(NAME classic_system_font_converter
	COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/bdf_to_nfnt_test.py ${CMAKE_CURRENT_SOURCE_DIR}/bdf_to_nfnt.py
		${CMAKE_CURRENT_SOURCE_DIR}/SystemFont.r)
# Sounds.r is made by gen_snd.py (the beep is synthesised, not recorded); the test fails when the checked-in file differs
add_test(NAME classic_system_sound_generator
	COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/gen_snd.py --check ${CMAKE_CURRENT_SOURCE_DIR}/Sounds.r)
add_test(NAME classic_system
	COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/classic_system_test.py ${CLASSIC_SYSTEM_RSRC})
add_test(NAME classic_system_build
	COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR} --target ClassicSystem)
set_tests_properties(classic_system_build PROPERTIES FIXTURES_SETUP classic_system TIMEOUT 120)
set_tests_properties(classic_system PROPERTIES FIXTURES_REQUIRED classic_system TIMEOUT 60)
