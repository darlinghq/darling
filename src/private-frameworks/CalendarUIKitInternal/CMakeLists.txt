# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(CalendarUIKitInternal)

# Extensions of EventKit and ReminderKit classes. EventKit's target also builds the Swift module of the same name, so
# compile after it.
if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET EventKit AND TARGET ReminderKit AND TARGET swiftFoundation)
	set(DYLIB_COMPAT_VERSION "1.0.0")
	set(DYLIB_CURRENT_VERSION "1.0.0")
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_TOP_DIRECTORY}/src/external/swift/stdlib-modules")
	set(DARLING_SWIFT_RUNTIME_DIR "${DARLING_TOP_DIRECTORY}/src/external/swift")

	add_darling_swift_library(CalendarUIKitInternal
		PRIVATE_FRAMEWORK
		SOURCES src/CalendarUIKitInternal.swift
		NATIVE_SOURCES src/CalendarUIKitInternal.m
		NATIVE_FLAGS -fno-objc-arc
		MODULES Foundation EventKit
		FLAGS -F "${DARLING_SWIFT_SDK}/System/Library/PrivateFrameworks"
			-Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
		LINK_FLAGS -Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift
		LIBRARIES EventKit ReminderKit Foundation
	)
	add_dependencies(swiftCalendarUIKitInternal EventKit ReminderKit)
else ()
	message(STATUS "Skipping CalendarUIKitInternal.framework: it needs a Swift toolchain, a 64-bit slice, EventKit, ReminderKit and swiftFoundation")
endif()
