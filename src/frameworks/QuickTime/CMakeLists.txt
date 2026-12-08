project(QuickTime)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "3039.0.0")
set(FRAMEWORK_VERSION "A")

remove_sdk_framework(QuickTime
)

generate_sdk_framework(QuickTime
    VERSION ${FRAMEWORK_VERSION}
    HEADER "include/QuickTime"
)

add_framework(QuickTime
    FAT
    CURRENT_VERSION
    VERSION ${FRAMEWORK_VERSION}

    SOURCES
        src/QuickTime.c
        src/qt_timeline.c
        src/qt_edits.c
        src/QTGraphicsImporter.c
        src/qt_mov_probe.c
        src/qt_mov_writer.c

    DEPENDENCIES
        system
        CarbonCore
        CoreFoundation
        CoreServices
        CoreGraphics
        ImageIO
        ApplicationServices
)

# The public Movie Toolbox API is 32-bit only.
# Keep these regression executables out of 64-bit configurations.
if(ENABLE_TESTS AND "i386" IN_LIST DARLING_ARCHS)
    # Movie Toolbox tests require the 32-bit public API,
    # including when the regular build also enables x86_64.
    # Programs are 64-bit only, so these name their slice.
    function(add_quicktime_i386_executable name)
        add_darling_executable(${name} ARCHS i386 SOURCES ${ARGN})
    endfunction()
    set(DARLING_TEST_RUNNER "darling;exec" CACHE STRING
        "Command list used to execute Darwin regression programs")

    foreach(qt_test IN ITEMS
            quicktime_movie_writer
            quicktime_track_edits_public)
        add_quicktime_i386_executable(${qt_test}
            "${CMAKE_SOURCE_DIR}/tests/src/${qt_test}.c")
        target_link_libraries(${qt_test} QuickTime CarbonCore)
        target_include_directories(${qt_test} PRIVATE include)

        set(qt_test_dir "${CMAKE_CURRENT_BINARY_DIR}/${qt_test}-data")
        file(MAKE_DIRECTORY "${qt_test_dir}")

        add_test(NAME ${qt_test}
            COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${qt_test}>)

        set_tests_properties(${qt_test} PROPERTIES
            TIMEOUT 90
            WORKING_DIRECTORY "${qt_test_dir}")
    endforeach()
endif()
