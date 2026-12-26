project(WidgetKit)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_TOP_DIRECTORY}/src/external/swift/stdlib-modules")
	set(DARLING_SWIFT_RUNTIME_DIR "${DARLING_TOP_DIRECTORY}/src/external/swift")

	add_darling_swift_library(WidgetKit
		FRAMEWORK
		SOURCES
			src/ControlCenter.swift
			src/WidgetKit.swift
			src/WidgetRenderingMode.swift
		MODULES
			Foundation
			ObjectiveC
			Darwin
		NATIVE_SOURCES
			src/WGWidgetUserInfoKeys.m
		FLAGS
			-Xcc -fmodule-map-file=${DARLING_TOP_DIRECTORY}/src/external/swift/overlays/shims/overlay-shims.modulemap
		LINK_FLAGS
			"\"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\""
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
