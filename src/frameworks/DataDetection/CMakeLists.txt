project(DataDetection)

remove_sdk_framework(DataDetection
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "821.7.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(DataDetection
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/DataDetection"
)

add_framework(DataDetection
	FAT
	CURRENT_VERSION
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/DataDetection.c

	DEPENDENCIES
		system
)

if(ENABLE_TESTS)
	set(DARLING_TEST_RUNNER "darling;exec" CACHE STRING
		"Command list used to execute Darwin regression programs")
	add_darling_executable(minimal_leaf_fw_dylib_test "${CMAKE_SOURCE_DIR}/tests/src/minimal_leaf_fw_dylib.c")
	target_link_libraries(minimal_leaf_fw_dylib_test system)
	add_test(NAME minimal_leaf_fw_dylib COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:minimal_leaf_fw_dylib_test>)
	set_tests_properties(minimal_leaf_fw_dylib PROPERTIES TIMEOUT 60)
endif()
