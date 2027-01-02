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

option(DARLING_VDEC_DARLINGHOST "Use libdarlinghost video decode backend" OFF)

set(QT_EXTRA_SOURCES "")
set(QT_EXTRA_DEPS "")
if (DARLING_VDEC_DARLINGHOST)
    include_directories(${CMAKE_SOURCE_DIR}/src/desktop-integration/darlinghost/include)
    add_compile_definitions(DARLING_VDEC_DARLINGHOST)
    set(QT_EXTRA_SOURCES src/qt_video_dh.c)
    set(QT_EXTRA_DEPS darlinghost)
endif()

add_framework(QuickTime
    FAT
    CURRENT_VERSION
    VERSION ${FRAMEWORK_VERSION}

    SOURCES
        src/QuickTime.c
        src/qt_time_records.c
        src/qt_timeline.c
        src/qt_timebase.c
        src/qt_edits.c
        src/QTGraphicsImporter.c
        src/ImageCompression.c
        src/qt_mov_probe.c
        src/qt_mov_writer.c
        src/qt_music_events.c
        src/qt_music_player.c
        src/qt_sound_import.c
        src/qt_sound_player.c
        src/qt_controller.c
        src/qt_video.c
        ${QT_EXTRA_SOURCES}
        src/qt_note_allocator.c
        src/qt_tune_player.c

    DEPENDENCIES
        system
        CarbonCore
        CoreFoundation
        CoreServices
        CoreGraphics
        ImageIO
        ApplicationServices
        AudioToolbox
        Carbon
        ${QT_EXTRA_DEPS}
)

if (DARLING_PPC)
	# The ppc slice is built from the same sources as the other slices (the Movie Toolbox and the graphics importers).
	set(cf_ppc_mirror_dir "${CMAKE_BINARY_DIR}/src/external/corefoundation/ppc-mirror")
	set(cg_ppc_mirror "${CMAKE_BINARY_DIR}/src/external/cocotron/CoreGraphics/ppc-mirror/coregraphics")
	set(o2_ppc_mirror "${CMAKE_BINARY_DIR}/src/external/cocotron/Onyx2D/ppc-mirror/onyx2d")
	set(QT_PPC_EXTRA_SOURCES "")
	set(QT_PPC_EXTRA_INC "")
	set(QT_PPC_EXTRA_LIBS "")
	if (DARLING_VDEC_DARLINGHOST)
		set(QT_PPC_EXTRA_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/src/qt_video_dh.c")
		set(QT_PPC_EXTRA_INC "${CMAKE_SOURCE_DIR}/src/desktop-integration/darlinghost/include")
		set(QT_PPC_EXTRA_LIBS darlinghost)
	endif ()
	darling_ppc_library(QuickTime
		SOURCES
			"${CMAKE_CURRENT_SOURCE_DIR}/src/QuickTime.c"
			"${CMAKE_CURRENT_SOURCE_DIR}/src/qt_timeline.c"
			"${CMAKE_CURRENT_SOURCE_DIR}/src/qt_timebase.c"
			"${CMAKE_CURRENT_SOURCE_DIR}/src/qt_edits.c"
			"${CMAKE_CURRENT_SOURCE_DIR}/src/QTGraphicsImporter.c"
			"${CMAKE_CURRENT_SOURCE_DIR}/src/ImageCompression.c"
			"${CMAKE_CURRENT_SOURCE_DIR}/src/qt_mov_probe.c"
			"${CMAKE_CURRENT_SOURCE_DIR}/src/qt_mov_writer.c"
			"${CMAKE_CURRENT_SOURCE_DIR}/src/qt_music_events.c"
			"${CMAKE_CURRENT_SOURCE_DIR}/src/qt_music_player.c"
			"${CMAKE_CURRENT_SOURCE_DIR}/src/qt_sound_import.c"
			"${CMAKE_CURRENT_SOURCE_DIR}/src/qt_sound_player.c"
			"${CMAKE_CURRENT_SOURCE_DIR}/src/qt_controller.c"
			"${CMAKE_CURRENT_SOURCE_DIR}/src/qt_video.c"
			${QT_PPC_EXTRA_SOURCES}
			"${CMAKE_CURRENT_SOURCE_DIR}/src/qt_note_allocator.c"
			"${CMAKE_CURRENT_SOURCE_DIR}/src/qt_tune_player.c"
		COMPILE_DEPENDS "${cf_ppc_mirror_dir}/corefoundation.stamp" "${cg_ppc_mirror}.stamp" "${o2_ppc_mirror}.stamp"
		INCLUDE_DIRECTORIES
			"${CMAKE_CURRENT_SOURCE_DIR}/include"
			"${cg_ppc_mirror}/include" "${o2_ppc_mirror}/include"
			"${cf_ppc_mirror_dir}/corefoundation" "${cf_ppc_mirror_dir}/corefoundation/include"
			${QT_PPC_EXTRA_INC}
		OUTPUT_NAME QuickTime
		INSTALL_NAME /System/Library/Frameworks/QuickTime.framework/Versions/A/QuickTime
		COMPATIBILITY_VERSION ${DYLIB_COMPAT_VERSION}
		CURRENT_VERSION ${DYLIB_CURRENT_VERSION}
		LIBRARIES system CarbonCore CoreFoundation CoreGraphics ImageIO QD AudioToolbox HIToolbox ${QT_PPC_EXTRA_LIBS}
		STATIC_LIBGCC)
	add_dependencies(QuickTime_ppc cf_ppc_mirror coregraphics_ppc_mirror_target onyx2d_ppc_mirror_target)
	darling_ppc_merge(QuickTime QuickTime)
endif ()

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
            quicktime_track_edits_public
            quicktime_movie_box
            quicktime_time_records
            quicktime_time_base
            quicktime_resource_movie
            quicktime_sound_import
            quicktime_compressed_import
            quicktime_movie_controller
            quicktime_movie_video
            quicktime_decompress_image
            quicktime_tune_player)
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

    # The scripts below run the guest program themselves; like the other tests
    # they must use this build's launcher, not the one on PATH.
    # Plays a movie with a music track; silent here (see the script).
    add_quicktime_i386_executable(quicktime_music
        "${CMAKE_SOURCE_DIR}/tests/src/quicktime_music.c")
    target_link_libraries(quicktime_music QuickTime CarbonCore)
    target_include_directories(quicktime_music PRIVATE include)
    add_test(NAME quicktime_music
        COMMAND ${CMAKE_COMMAND} -E env "DARLING=$<TARGET_FILE:darling>"
            "${CMAKE_SOURCE_DIR}/tests/quicktime/check_music.sh"
            $<TARGET_FILE:quicktime_music> "${CMAKE_CURRENT_BINARY_DIR}/quicktime_music-data")
    set_tests_properties(quicktime_music PROPERTIES TIMEOUT 120)

    # Plays movies with a sound track; silent here (see the script).
    add_quicktime_i386_executable(quicktime_sound
        "${CMAKE_SOURCE_DIR}/tests/src/quicktime_sound.c")
    target_link_libraries(quicktime_sound QuickTime CarbonCore)
    target_include_directories(quicktime_sound PRIVATE include)
    add_test(NAME quicktime_sound
        COMMAND ${CMAKE_COMMAND} -E env "DARLING=$<TARGET_FILE:darling>"
            "${CMAKE_SOURCE_DIR}/tests/quicktime/check_sound.sh"
            $<TARGET_FILE:quicktime_sound> "${CMAKE_CURRENT_BINARY_DIR}/quicktime_sound-data")
    set_tests_properties(quicktime_sound PROPERTIES TIMEOUT 120)

    # The controller test also uses QuickDraw rectangles.
    target_link_libraries(quicktime_movie_controller ApplicationServices)
    target_link_libraries(quicktime_movie_video ApplicationServices)
    target_link_libraries(quicktime_decompress_image ApplicationServices)
endif()
