project(AppAnalytics)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

if (NOT SWIFT_TOOLCHAIN_FOUND OR NOT BUILD_TARGET_64BIT)
	return()
endif()
set(DARLING_SWIFT_STDLIB_MODULES "${CMAKE_SOURCE_DIR}/src/external/swift/stdlib-modules")
set(DARLING_SWIFT_RUNTIME_DIR "${CMAKE_SOURCE_DIR}/src/external/swift")

add_darling_swift_library(AppAnalytics
	PRIVATE_FRAMEWORK
	SOURCES
		src/Values.swift
		src/Data.swift
		src/Consent.swift
		src/Processors.swift
		src/Session.swift
		src/Tracker.swift
	MODULES
		Foundation
		ObjectiveC
		Dispatch
		Darwin
	FLAGS
		-Xcc -fmodule-map-file=${CMAKE_SOURCE_DIR}/src/external/swift/overlays/shims/overlay-shims.modulemap
	LINK_FLAGS
		"\"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\""
	LIBRARIES
		Foundation
)

install(FILES Info.plist
	DESTINATION libexec/darling/System/Library/PrivateFrameworks/AppAnalytics.framework/Versions/A/Resources
)
InstallSymlink("Versions/Current/Resources"
	"${CMAKE_INSTALL_PREFIX}/libexec/darling/System/Library/PrivateFrameworks/AppAnalytics.framework/Resources"
)
