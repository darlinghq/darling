project(AccessibilityPlatformTranslation)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

# The macOS SDK exposes this framework only to 64-bit clients.
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(AccessibilityPlatformTranslation
	CURRENT_VERSION
	PRIVATE
	VERSION A

	SOURCES
		src/AccessibilityPlatformTranslation.m

	DEPENDENCIES
		system
		objc
		Foundation
		AppKit
)

target_compile_options(AccessibilityPlatformTranslation PRIVATE -fobjc-arc)
