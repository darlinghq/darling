# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(NewsArticles)

# A framework of /System/iOSSupport, for Mac Catalyst applications.
if (NOT SWIFT_TOOLCHAIN_FOUND)
	message(STATUS "Skipping NewsArticles.framework: no Swift toolchain")
elseif (NOT TARGET swiftTeaFoundation OR NOT TARGET swiftTeaSettings OR NOT TARGET swiftFoundation)
	message(STATUS "Skipping NewsArticles.framework: missing swiftTeaFoundation, swiftTeaSettings, or swiftFoundation")
elseif (BUILD_TARGET_64BIT)
	set(DYLIB_COMPAT_VERSION "1.0.0")
	set(DYLIB_CURRENT_VERSION "1.0.0")
	set(DARLING_LIB_64BIT_ONLY TRUE)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_TOP_DIRECTORY}/src/external/swift/stdlib-modules")

	add_darling_swift_object(NewsArticles
		SOURCES src/NewsArticles.swift
		MODULES Foundation Combine TeaFoundation TeaSettings
		MODULE_SUBDIR iOSSupport
		FLAGS -Xcc -fmodule-map-file=${DARLING_TOP_DIRECTORY}/src/external/swift/overlays/shims/overlay-shims.modulemap
			-Xcc -fmodule-map-file=${CMAKE_CURRENT_SOURCE_DIR}/../TeaFoundation/shim/module.modulemap
			-enable-library-evolution
			-Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols)

	add_framework(NewsArticles
		IOSSUPPORT
		PRIVATE
		CURRENT_VERSION
		VERSION A
		SOURCES
			${NewsArticles_OBJECT}
			src/NewsArticles.m
		DEPENDENCIES system objc Foundation
	)
	target_compile_options(NewsArticles PRIVATE -fvisibility=hidden -fno-objc-arc)
	set_target_properties(NewsArticles PROPERTIES LINKER_LANGUAGE C)
	set_property(TARGET NewsArticles APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_TOP_DIRECTORY}/src/external/swift\"")
	target_link_libraries(NewsArticles PRIVATE
		"${DARLING_TOP_DIRECTORY}/src/external/swift/libswiftCore.dylib"
		swiftTeaFoundation swiftTeaSettings swiftFoundation)
	add_dependencies(NewsArticles swiftTeaFoundation swiftTeaSettings swiftFoundation)
endif()
