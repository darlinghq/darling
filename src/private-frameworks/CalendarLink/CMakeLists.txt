# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(CalendarLink)

# The protocol takes EventKit classes; EventKit's target also builds the Swift module of the same name.
if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET EventKit AND TARGET swiftFoundation)
	set(DYLIB_COMPAT_VERSION "1.0.0")
	set(DYLIB_CURRENT_VERSION "1.0.0")
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_TOP_DIRECTORY}/src/external/swift/stdlib-modules")
	set(DARLING_SWIFT_RUNTIME_DIR "${DARLING_TOP_DIRECTORY}/src/external/swift")

	add_darling_swift_library(CalendarLink
		PRIVATE_FRAMEWORK
		SOURCES src/CalendarLink.swift
		NATIVE_SOURCES src/CalendarLink.m
		MODULES Foundation EventKit
		FLAGS -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
		LINK_FLAGS -Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift
		# Named here as nothing is autolinked.
		LIBRARIES EventKit Foundation "${DARLING_SWIFT_RUNTIME_DIR}/libswift_Concurrency.dylib"
	)
	add_dependencies(swiftCalendarLink EventKit)
else ()
	message(STATUS "Skipping CalendarLink.framework: it needs a Swift toolchain, a 64-bit slice, EventKit and swiftFoundation")
endif()
