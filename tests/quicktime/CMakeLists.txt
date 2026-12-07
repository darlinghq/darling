cmake_minimum_required(VERSION 3.13)
# Can be run without configuring Darwin dependencies:
# cmake -S tests/quicktime -B /tmp/qt-tests -DQUICKTIME_TEST_SANITIZERS=ON
# ctest --test-dir /tmp/qt-tests --output-on-failure
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(QuickTimeNativeTests NONE)
    enable_testing()
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
endif()
option(QUICKTIME_TEST_SANITIZERS "Run portable QuickTime tests with ASan/UBSan" OFF)
set(qt_test_args)
if(QUICKTIME_TEST_SANITIZERS)
    list(APPEND qt_test_args --sanitize)
endif()
add_test(NAME quicktime_native
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_LIST_DIR}/native.py ${qt_test_args})
set_tests_properties(quicktime_native PROPERTIES TIMEOUT 120)

add_test(NAME quicktime_native_runner_timeout
    COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_LIST_DIR}/native.py --self-test-timeout)
set_tests_properties(quicktime_native_runner_timeout PROPERTIES TIMEOUT 10)
