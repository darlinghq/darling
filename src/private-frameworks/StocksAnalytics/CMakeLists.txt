# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(StocksAnalytics)

# A framework of /System/iOSSupport, for Mac Catalyst applications.
set(missing)
foreach(target swiftTeaSettings swiftTeaFoundation swiftCoreGraphics NewsAds swiftAppAnalytics _AppIntents_UIKit)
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

	set(sources src/Analytics.swift src/Settings.swift src/Services.swift)
	set(modules Foundation CoreGraphics Combine AppAnalytics TeaFoundation TeaSettings AppIntents)
	set(subdir_modules iOSSupport/UIKit iOSSupport/_AppIntents_UIKit iOSSupport/NewsAds)
	set(flags -F "${DARLING_SWIFT_SDK}/System/iOSSupport/System/Library/Frameworks"
		-Xcc -fmodule-map-file=${DARLING_TOP_DIRECTORY}/src/external/swift/overlays/shims/overlay-shims.modulemap
		-Xcc -fmodule-map-file=${CMAKE_CURRENT_SOURCE_DIR}/../TeaFoundation/shim/module.modulemap
		-disable-cross-import-overlays -enable-library-evolution
		-Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols)
	set(libraries NewsAds swiftCoreGraphics swiftTeaFoundation)
	# TeaUI, which the debug menu rows need, is part of the gui component only.
	if (TARGET TeaUI)
		list(APPEND sources src/DebugItems.swift)
		list(APPEND modules ObjectiveC Dispatch)
		list(APPEND subdir_modules iOSSupport/TeaUI)
		list(APPEND libraries TeaUI)
		if (TARGET swiftSwiftUI)
			get_directory_property(swiftui_flags DIRECTORY "${DARLING_TOP_DIRECTORY}/src/external/swift"
				DEFINITION osui_swiftui_test_flags)
			list(APPEND modules SwiftUI)
			list(APPEND flags ${swiftui_flags})
		endif()
	endif()

	add_darling_swift_object(StocksAnalytics
		SOURCES ${sources}
		MODULES ${modules}
		MODULE_SUBDIR iOSSupport
		SUBDIR_MODULES ${subdir_modules}
		FLAGS ${flags})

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
		_AppIntents_UIKit swiftAppIntents swiftAppAnalytics swiftTeaSettings swiftFoundation swiftObjectiveC ${libraries})
	add_dependencies(StocksAnalytics ${libraries} swiftAppIntents swiftAppAnalytics swiftTeaSettings swiftFoundation swiftObjectiveC)
endif()
