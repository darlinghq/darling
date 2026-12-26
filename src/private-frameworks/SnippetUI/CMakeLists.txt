project(SnippetUI)

remove_sdk_framework(SnippetUI
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(SnippetUI
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/SnippetUI"
	PRIVATE
)

add_framework(SnippetUI
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/SnippetUI.c

	DEPENDENCIES
		system
)

if(ENABLE_TESTS)
	set(DARLING_TEST_RUNNER "darling;exec" CACHE STRING
		"Command list used to execute Darwin regression programs")
	add_darling_executable(minimal_pfw_wave1_e_test "${CMAKE_SOURCE_DIR}/tests/src/minimal_pfw_wave1_e.c")
	target_link_libraries(minimal_pfw_wave1_e_test system)
	add_test(NAME minimal_pfw_wave1_e COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:minimal_pfw_wave1_e_test>)
	set_tests_properties(minimal_pfw_wave1_e PROPERTIES TIMEOUT 60)
endif()
