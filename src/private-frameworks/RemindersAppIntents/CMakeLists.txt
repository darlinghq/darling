# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(RemindersAppIntents)

if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftAppKit AND TARGET swiftAppIntents
	AND TARGET ReminderKit)
	set(DYLIB_COMPAT_VERSION "1.0.0")
	set(DYLIB_CURRENT_VERSION "1.0.0")
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_TOP_DIRECTORY}/src/external/swift/stdlib-modules")
	set(DARLING_SWIFT_RUNTIME_DIR "${DARLING_TOP_DIRECTORY}/src/external/swift")

	add_darling_swift_library(RemindersAppIntents
		PRIVATE_FRAMEWORK
		SOURCES src/Entities.swift src/InCalendar.swift src/Intents.swift
		MODULES Foundation AppKit AppIntents
		FLAGS
			-Xcc -fmodule-map-file=${CMAKE_CURRENT_SOURCE_DIR}/shims/module.modulemap
			-Xcc -I${CMAKE_CURRENT_SOURCE_DIR}/../ReminderKit/include
			-Xcc -fmodule-map-file=${DARLING_TOP_DIRECTORY}/src/external/swift/overlays/shims/overlay-shims.modulemap
		LINK_FLAGS "\"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\""
		LIBRARIES Foundation AppKit ReminderKit swiftAppKit swiftAppIntents
	)
elseif (NOT SWIFT_TOOLCHAIN_FOUND)
	message(STATUS "Skipping RemindersAppIntents.framework: no Swift toolchain")
endif()
