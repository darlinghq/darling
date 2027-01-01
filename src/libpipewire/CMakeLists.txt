project(libpipewire)
darling_use_pipewire()

# The portal parts of camera and ScreenCast-backed screen capture. The PipeWire client they use,
# as the audio backend does, is the host library darling-pwclient (src/startup/mldr/CMakeLists.txt).
add_darling_static_library(darling_pipewire_client FAT
	SOURCES
		camera_portal.c
		portal_common.c
		screencast_portal.c
		screen_capture_backend.c
)

target_include_directories(darling_pipewire_client BEFORE PRIVATE
	${CMAKE_CURRENT_SOURCE_DIR}/compat
)

target_include_directories(darling_pipewire_client PUBLIC
	${CMAKE_CURRENT_SOURCE_DIR}/include
)

# libspa's inline string helpers use newlocale/uselocale; Darling's global
# -D_DARWIN_C_SOURCE otherwise hides those declarations from glibc.
target_compile_definitions(darling_pipewire_client PRIVATE _GNU_SOURCE)

# The client is linked statically into each framework that uses it; its functions are
# not part of any framework's interface, so they are not exported from the dylibs.
target_compile_options(darling_pipewire_client PRIVATE -fvisibility=hidden)

target_link_libraries(darling_pipewire_client PUBLIC
	darling_dbus_loader
	# The PipeWire client is a host library: its callbacks run on PipeWire's threads, which are not
	# threads of macOS code and must not run it.
	darling-pwclient
	# for darling_pipewire_available, which tells whether the host has the library at all
	pipewire
)

if (Python3_Interpreter_FOUND)
	add_test(NAME pipe_audio_info_host
		COMMAND ${Python3_EXECUTABLE}
			${CMAKE_CURRENT_SOURCE_DIR}/tests/pipe_audio_info_host.py ${CMAKE_SOURCE_DIR})
	add_test(NAME screen_capture_answers_host
		COMMAND ${Python3_EXECUTABLE}
			${CMAKE_CURRENT_SOURCE_DIR}/tests/screen_capture_answers_host.py ${CMAKE_SOURCE_DIR})
	add_test(NAME camera_portal_host
		COMMAND ${Python3_EXECUTABLE}
			${CMAKE_CURRENT_SOURCE_DIR}/tests/camera_portal_host.py ${CMAKE_SOURCE_DIR})
	add_test(NAME camera_frame_conversion_host
		COMMAND ${Python3_EXECUTABLE}
			${CMAKE_CURRENT_SOURCE_DIR}/tests/camera_frame_host.py ${CMAKE_SOURCE_DIR})
	add_test(NAME video_buffer_marks_host
		COMMAND ${Python3_EXECUTABLE}
			${CMAKE_CURRENT_SOURCE_DIR}/tests/video_buffer_marks_host.py ${CMAKE_SOURCE_DIR})
	add_test(NAME screencast_portal_host
		COMMAND ${Python3_EXECUTABLE}
			${CMAKE_CURRENT_SOURCE_DIR}/tests/screencast_portal_host.py ${CMAKE_SOURCE_DIR})
	add_test(NAME screen_capture_choice_host
		COMMAND ${Python3_EXECUTABLE}
			${CMAKE_CURRENT_SOURCE_DIR}/tests/screen_capture_choice_host.py ${CMAKE_SOURCE_DIR})
	add_test(NAME screen_capture_conversion_host
		COMMAND ${Python3_EXECUTABLE}
			${CMAKE_CURRENT_SOURCE_DIR}/tests/screen_capture_conversion_host.py ${CMAKE_SOURCE_DIR})
	add_test(NAME screen_capture_place_host
		COMMAND ${Python3_EXECUTABLE}
			${CMAKE_CURRENT_SOURCE_DIR}/tests/screen_capture_place_host.py ${CMAKE_SOURCE_DIR})
	add_test(NAME screen_capture_remote_host
		COMMAND ${Python3_EXECUTABLE}
			${CMAKE_CURRENT_SOURCE_DIR}/tests/screen_capture_remote_host.py ${CMAKE_SOURCE_DIR})
	add_test(NAME screen_input_contract_host
		COMMAND ${Python3_EXECUTABLE}
			${CMAKE_CURRENT_SOURCE_DIR}/tests/screen_input_contract_host.py ${CMAKE_SOURCE_DIR})
endif ()
