project(GRDBInternal)

remove_sdk_framework(GRDBInternal
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "15.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(GRDBInternal
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/GRDBInternal"
	PRIVATE
)

add_framework(GRDBInternal
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/GRDBInternal.c

	DEPENDENCIES
		system
)

if(ENABLE_TESTS)
	set(DARLING_TEST_RUNNER "darling;exec" CACHE STRING
		"Command list used to execute Darwin regression programs")
	add_darling_executable(minimal_leaf_pfw2_test "${CMAKE_SOURCE_DIR}/tests/src/minimal_leaf_pfw2.c")
	target_link_libraries(minimal_leaf_pfw2_test system)
	add_test(NAME minimal_leaf_pfw2 COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:minimal_leaf_pfw2_test>)
	set_tests_properties(minimal_leaf_pfw2 PROPERTIES TIMEOUT 60)
endif()
