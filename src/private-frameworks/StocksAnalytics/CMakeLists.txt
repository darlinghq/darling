# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(StocksAnalytics)

# A framework of /System/iOSSupport, for Mac Catalyst applications.
set(missing)
foreach(target swiftTeaSettings swiftTeaFoundation swiftAppAnalytics _AppIntents_UIKit)
	if (NOT TARGET ${target})
		list(APPEND missing ${target})
	endif()
endforeach()

if (NOT SWIFT_TOOLCHAIN_FOUND)
	message(STATUS "Skipping StocksAnalytics.framework: no Swift toolchain")
elseif (missing)
	message(STATUS "Skipping StocksAnalytics.framework: missing targets ${missing}")
elseif (BUILD_TARGET_64BIT)
	set(DYLIB_COMPAT_VERSION "1.0.0")
	set(DYLIB_CURRENT_VERSION "1.0.0")
	set(DARLING_LIB_64BIT_ONLY TRUE)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_TOP_DIRECTORY}/src/external/swift/stdlib-modules")

	add_darling_swift_object(StocksAnalytics
		SOURCES src/Analytics.swift src/Settings.swift src/Services.swift
		MODULES Foundation AppAnalytics TeaSettings TeaFoundation Combine AppIntents
		MODULE_SUBDIR iOSSupport
		SUBDIR_MODULES iOSSupport/UIKit iOSSupport/_AppIntents_UIKit
		FLAGS -F "${DARLING_SWIFT_SDK}/System/iOSSupport/System/Library/Frameworks"
			-Xcc -fmodule-map-file=${DARLING_TOP_DIRECTORY}/src/external/swift/overlays/shims/overlay-shims.modulemap
			-Xcc -fmodule-map-file=${CMAKE_CURRENT_SOURCE_DIR}/../TeaFoundation/shim/module.modulemap
			-disable-cross-import-overlays -enable-library-evolution
			-Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols)

	add_framework(StocksAnalytics
		IOSSUPPORT
		PRIVATE
		CURRENT_VERSION
		VERSION A
		SOURCES ${StocksAnalytics_OBJECT}
		DEPENDENCIES UIKitCore system objc Foundation
	)
	set_target_properties(StocksAnalytics PROPERTIES LINKER_LANGUAGE C)
	set_property(TARGET StocksAnalytics APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_TOP_DIRECTORY}/src/external/swift\"")
	target_link_libraries(StocksAnalytics PRIVATE "${DARLING_TOP_DIRECTORY}/src/external/swift/libswiftCore.dylib"
		_AppIntents_UIKit swiftAppIntents swiftAppAnalytics swiftTeaSettings swiftTeaFoundation swiftFoundation swiftObjectiveC)
	add_dependencies(StocksAnalytics swiftAppIntents swiftAppAnalytics swiftTeaSettings swiftTeaFoundation swiftFoundation swiftObjectiveC)
endif()
