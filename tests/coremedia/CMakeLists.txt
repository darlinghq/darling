cmake_minimum_required(VERSION 3.13)
# Builds Darling's CoreMedia and CoreVideo sources on a Mac, against Apple's CoreFoundation, and runs the tests of
# tests/src on them. Can be run without configuring Darling:
# cmake -S tests/coremedia -B /tmp/coremedia-tests -DCOREMEDIA_TEST_SANITIZERS=ON
# ctest --test-dir /tmp/coremedia-tests --output-on-failure
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(CoreMediaHostTests NONE)
    enable_testing()
endif()
if(NOT CMAKE_HOST_SYSTEM_NAME STREQUAL "Darwin")
    return()
endif()
option(COREMEDIA_TEST_SANITIZERS "Run the CoreMedia host tests with ASan/UBSan" OFF)
set(coremedia_test_args)
if(COREMEDIA_TEST_SANITIZERS)
    list(APPEND coremedia_test_args --sanitize)
endif()
add_test(NAME coremedia_host_tests
    COMMAND bash ${CMAKE_CURRENT_LIST_DIR}/run-tests.sh ${coremedia_test_args})
set_tests_properties(coremedia_host_tests PROPERTIES TIMEOUT 600)
add_test(NAME coremedia_host_diff
    COMMAND bash ${CMAKE_CURRENT_LIST_DIR}/run-diff.sh ${coremedia_test_args})
set_tests_properties(coremedia_host_diff PROPERTIES TIMEOUT 600 SKIP_RETURN_CODE 77)

# Proves the two runners above can fail, on mutated copies of the sources; about ten minutes.
add_test(NAME coremedia_host_mutants
    COMMAND bash ${CMAKE_CURRENT_LIST_DIR}/mutate.sh)
set_tests_properties(coremedia_host_mutants PROPERTIES TIMEOUT 3600 LABELS slow)
