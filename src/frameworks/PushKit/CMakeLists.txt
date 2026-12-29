project(PushKit)

remove_sdk_framework(PushKit)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

generate_sdk_framework(PushKit
    VERSION A
    HEADER "include/PushKit"
)

# The framework exists only for 64-bit processes, so no 32-bit slice is built.
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(PushKit
    CURRENT_VERSION
    VERSION A

    SOURCES
        src/PushKit.m

    DEPENDENCIES
        system
        objc
        Foundation
)
target_compile_options(PushKit PRIVATE -fobjc-arc)

# Guest regression test, run by ctest in a prefix: ctest -R PushKit
if(ENABLE_TESTS AND DARLING_ARCHS_64BIT)
	set(DARLING_TEST_RUNNER "darling;exec" CACHE STRING
		"Command list used to execute Darwin regression programs")
	add_darling_executable(PushKit_test "${CMAKE_SOURCE_DIR}/tests/src/pushkit.m")
	target_include_directories(PushKit_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
	target_link_libraries(PushKit_test objc Foundation PushKit)
	add_test(NAME PushKit COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:PushKit_test>)
	set_tests_properties(PushKit PROPERTIES TIMEOUT 60)
endif()
