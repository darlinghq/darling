project(IntelligenceFlow)

remove_sdk_framework(IntelligenceFlow
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "3525.11.14")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(IntelligenceFlow
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/IntelligenceFlow"
	PRIVATE
)

add_framework(IntelligenceFlow
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/IntelligenceFlow.c

	DEPENDENCIES
		system
)

if(ENABLE_TESTS)
	set(DARLING_TEST_RUNNER "darling;exec" CACHE STRING
		"Command list used to execute Darwin regression programs")
	add_darling_executable(minimal_pfw_wave1_d_test "${CMAKE_SOURCE_DIR}/tests/src/minimal_pfw_wave1_d.c")
	target_link_libraries(minimal_pfw_wave1_d_test system)
	add_test(NAME minimal_pfw_wave1_d COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:minimal_pfw_wave1_d_test>)
	set_tests_properties(minimal_pfw_wave1_d PROPERTIES TIMEOUT 60)
endif()
