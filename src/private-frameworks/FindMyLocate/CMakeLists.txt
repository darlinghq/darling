project(FindMyLocate)

remove_sdk_framework(FindMyLocate
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(FindMyLocate
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/FindMyLocate"
	PRIVATE
)

add_framework(FindMyLocate
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/FindMyLocate.c

	DEPENDENCIES
		system
)

if(ENABLE_TESTS)
	set(DARLING_TEST_RUNNER "darling;exec" CACHE STRING
		"Command list used to execute Darwin regression programs")
	add_darling_executable(minimal_pfw_wave1_c_test "${CMAKE_SOURCE_DIR}/tests/src/minimal_pfw_wave1_c.c")
	target_link_libraries(minimal_pfw_wave1_c_test system)
	add_test(NAME minimal_pfw_wave1_c COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:minimal_pfw_wave1_c_test>)
	set_tests_properties(minimal_pfw_wave1_c PROPERTIES TIMEOUT 60)
endif()
