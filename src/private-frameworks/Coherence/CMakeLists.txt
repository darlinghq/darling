# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(Coherence)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(Coherence
	CURRENT_VERSION
	PRIVATE
	VERSION "A"

	SOURCES
		src/Coherence.c

	DEPENDENCIES
		system
		objc
		Foundation

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftFoundation)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
	add_darling_swift_object(Coherence
		SOURCES
			swift/CoreTypes.swift
			swift/CoreProtocols.swift
			swift/Values.swift
			swift/StdlibConformances.swift
			swift/Registers.swift
			swift/Sets.swift
			swift/CRDictionary.swift
			swift/CROrderedDictionary.swift
			swift/AttributedString.swift
			swift/CapsuleAndRef.swift
			swift/CRStructBase.swift
			swift/CRStructLow.swift
			swift/CRStructMid.swift
			swift/CRStructHigh.swift
		MODULES Foundation
		MODULE_SUBDIR Coherence
		FLAGS -enable-library-evolution -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc "-fmodule-map-file=${DARLING_SWIFT_SOURCE_DIR}/overlays/shims/overlay-shims.modulemap")
	target_sources(Coherence PRIVATE ${Coherence_OBJECT})
	set_property(TARGET Coherence APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
	target_link_libraries(Coherence PRIVATE
		"${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib"
		"$<TARGET_FILE:swiftFoundation>")
	add_dependencies(Coherence swiftFoundation)
endif()
