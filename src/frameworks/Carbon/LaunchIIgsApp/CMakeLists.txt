# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Lubos Dolezel
#
# LaunchIIgsApp, the helper that runs an Apple IIgs program, as LaunchCFMApp runs those of the classic Mac OS. It is for i386 only, since
# QuickDraw and the managers of HIToolbox are.
include(${CMAKE_CURRENT_SOURCE_DIR}/../IIgs/guest.cmake)
if (NOT TARGET iigs_guest)
	return()
endif()
add_darling_executable(LaunchIIgsApp ARCHS i386 SOURCES LaunchIIgsApp.c iigs_launch.c iigs_run.c iigs_requests.c iigs_alert.c iigs_gamepad.c
	$<TARGET_OBJECTS:iigs_guest>)
target_include_directories(LaunchIIgsApp PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../IIgs)
target_link_libraries(LaunchIIgsApp cxx CoreServices Carbon CoreMIDI IOKit)
# The windows and controls of a program for an old system
target_link_options(LaunchIIgsApp PRIVATE -Wl,-sdk_version,10.5)
set_source_files_properties(iigs_launch.c PROPERTIES COMPILE_OPTIONS "-fpascal-strings")
install(TARGETS LaunchIIgsApp DESTINATION libexec/darling/System/Library/Frameworks/Carbon.framework/Versions/A/Support)
