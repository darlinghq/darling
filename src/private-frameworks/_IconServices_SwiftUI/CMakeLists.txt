project(_IconServices_SwiftUI)

remove_sdk_framework(_IconServices_SwiftUI
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "743.5.2")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(_IconServices_SwiftUI
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/_IconServices_SwiftUI"
	PRIVATE
)

add_framework(_IconServices_SwiftUI
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/_IconServices_SwiftUI.c

	DEPENDENCIES
		system
)

if(ENABLE_TESTS)
	set(DARLING_TEST_RUNNER "darling;exec" CACHE STRING
		"Command list used to execute Darwin regression programs")
	add_darling_executable(minimal_leaf_pfw1_test "${CMAKE_SOURCE_DIR}/tests/src/minimal_leaf_pfw1.c")
	target_link_libraries(minimal_leaf_pfw1_test system)
	add_test(NAME minimal_leaf_pfw1 COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:minimal_leaf_pfw1_test>)
	set_tests_properties(minimal_leaf_pfw1 PROPERTIES TIMEOUT 60)
endif()
