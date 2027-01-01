project(WidgetKit)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_TOP_DIRECTORY}/src/external/swift/stdlib-modules")
	set(DARLING_SWIFT_RUNTIME_DIR "${DARLING_TOP_DIRECTORY}/src/external/swift")

	set(widgetkit_sources
		src/ControlCenter.swift
		src/Timeline.swift
		src/WidgetAccentedRenderingMode.swift
		src/WidgetKit.swift
		src/WidgetRenderingMode.swift
	)
	set(widgetkit_modules Foundation ObjectiveC Darwin)
	set(widgetkit_flags -Xcc -fmodule-map-file=${DARLING_TOP_DIRECTORY}/src/external/swift/overlays/shims/overlay-shims.modulemap)
	set(widgetkit_link_flags "\"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\"")
	if (TARGET swiftAppIntents)
		list(APPEND widgetkit_sources src/AppIntentTimelineProvider.swift)
		list(APPEND widgetkit_modules AppIntents)
		list(APPEND widgetkit_link_flags "\"-Wl,-L,${CMAKE_BINARY_DIR}/src/frameworks/AppIntents\"")
	endif()
	# A Mac Catalyst process loads this same binary and finds its own SwiftUI in /System/iOSSupport.
	if (TARGET swiftSwiftUI)
		get_directory_property(swiftui_flags DIRECTORY "${DARLING_SWIFT_RUNTIME_DIR}" DEFINITION osui_swiftui_test_flags)
		list(APPEND widgetkit_sources src/Configuration.swift src/SwiftUI.swift)
		if (TARGET swiftAppIntents)
			list(APPEND widgetkit_sources src/AppIntentConfiguration.swift)
		endif()
		list(APPEND widgetkit_modules SwiftUI)
		list(APPEND widgetkit_flags ${swiftui_flags})
	endif()

	add_darling_swift_library(WidgetKit
		FRAMEWORK
		SOURCES
			${widgetkit_sources}
		MODULES
			${widgetkit_modules}
		NATIVE_SOURCES
			src/WGWidgetUserInfoKeys.m
		FLAGS
			${widgetkit_flags}
		LINK_FLAGS
			${widgetkit_link_flags}
		LIBRARIES Foundation
	)

	install(FILES Info.plist
		DESTINATION libexec/darling/System/Library/Frameworks/WidgetKit.framework/Versions/A/Resources
	)
	InstallSymlink("Versions/Current/Resources"
		"${CMAKE_INSTALL_PREFIX}/libexec/darling/System/Library/Frameworks/WidgetKit.framework/Resources"
	)
	# Mac Catalyst binaries load WidgetKit at its /System/iOSSupport path.
	darling_iossupport_alias(WidgetKit)
elseif (NOT SWIFT_TOOLCHAIN_FOUND)
	message(STATUS "Skipping WidgetKit.framework: no Swift toolchain")
endif()
