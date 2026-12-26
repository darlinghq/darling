# Optional PipeWire support, in two parts:
#
# ENABLE_PIPEWIRE (on by default): the audio backend of CoreAudio. It takes over from the PulseAudio one when a PipeWire
# server with audio devices (or no PulseAudio server) is reachable, in programs of every architecture: CoreAudio calls
# PipeWire through a host library of ours (darling-pwclient), so no 32-bit PipeWire libraries are needed. PulseAudio
# (which PipeWire servers also offer through pipewire-pulse) stays the backend everywhere else.
#
# ENABLE_PIPEWIRE_CAPTURE (off by default, experimental): the camera backend of AVFoundation and the screen capture
# backend of CoreGraphics and AVFoundation. They ask the desktop portal for permission, so a program that only reads
# the screen's contents puts a dialog on the user's desktop, and they have not been tested against real devices.
#
# The PipeWire libraries are host libraries, reached through a wrap_elf()
# wrapper just like FFmpeg and PulseAudio. Detection is deliberately soft: a
# Darling tree can still be configured on hosts without PipeWire development
# files (or with those of a release before 1.0.5), in which case neither part is built.
#
# Results:
#   HAVE_PIPEWIRE_LIBRARY  either part is built (the wrapper of libpipewire is needed)
#   HAVE_PIPEWIRE_AUDIO    the audio backend is built
#   HAVE_PIPEWIRE          the capture backends are built; the name that CoreGraphics (in darling-cocotron) looks at

option(ENABLE_PIPEWIRE "Build the PipeWire audio backend when the development files are available" ON)
option(ENABLE_PIPEWIRE_CAPTURE "Build the PipeWire camera and screen-capture backends when available (experimental)" OFF)

set(HAVE_PIPEWIRE 0)
set(HAVE_PIPEWIRE_AUDIO 0)
set(HAVE_PIPEWIRE_LIBRARY 0)

if (ENABLE_PIPEWIRE OR ENABLE_PIPEWIRE_CAPTURE)
	find_package(PkgConfig QUIET)
	if (PkgConfig_FOUND)
		# 1.0.5 introduced pw_buffer.time, which the client reads
		pkg_check_modules(PC_PIPEWIRE QUIET libpipewire-0.3>=1.0.5)
	endif ()

	if (PC_PIPEWIRE_FOUND)
		find_path(PIPEWIRE_INCLUDE_DIR
			NAMES pipewire/pipewire.h
			HINTS ${PC_PIPEWIRE_INCLUDE_DIRS}
		)
		string(REGEX REPLACE "(^|[ ;])-l" "\\1" _pipewire_link_libraries "${PC_PIPEWIRE_LIBRARIES}")
		find_library(PIPEWIRE_ELF_LIBRARY
			NAMES ${_pipewire_link_libraries} pipewire-0.3 pipewire
			HINTS ${PC_PIPEWIRE_LIBRARY_DIRS}
		)

		if (PIPEWIRE_INCLUDE_DIR AND PIPEWIRE_ELF_LIBRARY)
			set(HAVE_PIPEWIRE_LIBRARY 1)
			if (ENABLE_PIPEWIRE)
				set(HAVE_PIPEWIRE_AUDIO 1)
			endif ()
			if (ENABLE_PIPEWIRE_CAPTURE)
				set(HAVE_PIPEWIRE 1)
			endif ()
		endif ()
	endif ()
endif ()

# One status line. A build directory configured before ENABLE_PIPEWIRE was on by default keeps its OFF.
if (HAVE_PIPEWIRE_AUDIO)
	set(_pipewire_status "enabled (${PIPEWIRE_ELF_LIBRARY})")
elseif (ENABLE_PIPEWIRE)
	set(_pipewire_status "not built (no development files of libpipewire-0.3 1.0.5 or newer), using PulseAudio")
else ()
	set(_pipewire_status "off, using PulseAudio (this build directory's setting; -DENABLE_PIPEWIRE=ON turns it on)")
endif ()
if (HAVE_PIPEWIRE)
	string(APPEND _pipewire_status "; camera and screen capture (experimental): enabled")
elseif (ENABLE_PIPEWIRE_CAPTURE)
	string(APPEND _pipewire_status "; camera and screen capture: not built")
endif ()
message(STATUS "PipeWire audio: ${_pipewire_status}")

# Components that use the PipeWire backends call this from their own directory: the
# compile definition and the host include directories are scoped to them instead of
# being added to every translation unit of the tree.
macro(darling_use_pipewire)
	include_directories(${PIPEWIRE_INCLUDE_DIR} ${PC_PIPEWIRE_INCLUDE_DIRS})
	add_compile_definitions(HAVE_PIPEWIRE=1)
endmacro()
