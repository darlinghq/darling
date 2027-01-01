# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(AudioSession)

remove_sdk_framework(AudioSession
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

add_framework(AudioSession
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/AudioSession.c

	DEPENDENCIES
		system
)

target_compile_options(AudioSession PRIVATE -fvisibility=hidden)

# AVAudioSession and AVAudioSessionInterruptionNotification are implemented in AVFAudio.
# Re-export AVFAudio so clients that link AudioSession.framework directly (such as Xcode 26)
# resolve the real AVAudioSession class and notification constants with no duplicate ObjC class.
# No cycle: AVFAudio depends only on system, objc, Foundation, CoreFoundation, CoreAudio, AudioToolbox.
if (NOT TARGET AVFAudio)
	message(FATAL_ERROR "AudioSession requires AVFAudio target")
endif()

set(avfaudio_binary "${CMAKE_BINARY_DIR}/src/frameworks/AVFAudio/AVFAudio")
reexport(AudioSession AVFAudio "${avfaudio_binary}")
string(REPLACE " " "\\ " avfaudio_binary "${avfaudio_binary}")
target_link_libraries(AudioSession INTERFACE
	"-Wl,-dylib_file,/System/Library/Frameworks/AVFAudio.framework/Versions/A/AVFAudio:${avfaudio_binary}")
