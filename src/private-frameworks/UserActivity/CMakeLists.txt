project(UserActivity)

remove_sdk_framework(UserActivity
    PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "551.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(UserActivity
    VERSION ${FRAMEWORK_VERSION}
    HEADER "include/UserActivity"
    PRIVATE
)

add_framework(UserActivity
    FAT
    CURRENT_VERSION
    PRIVATE
    VERSION ${FRAMEWORK_VERSION}

    SOURCES
        src/UAUserActivityProxy.m

    DEPENDENCIES
        system
        objc
        Foundation
)

target_include_directories(UserActivity PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

# Guest regression test, run by ctest in a prefix: ctest -R UserActivity
if(ENABLE_TESTS)
    set(DARLING_TEST_RUNNER "darling;exec" CACHE STRING
        "Command list used to execute Darwin regression programs")
    add_darling_executable(UserActivity_test "${CMAKE_SOURCE_DIR}/tests/src/useractivity-proxy.m")
    target_include_directories(UserActivity_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
    target_link_libraries(UserActivity_test system objc Foundation UserActivity)
    add_test(NAME UserActivity COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:UserActivity_test>)
    set_tests_properties(UserActivity PROPERTIES TIMEOUT 60)
endif()
