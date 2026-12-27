project(AppSupportUI)

set(DARLING_LIB_64BIT_ONLY TRUE)

set(AppSupportUI_sources
	src/NUIContainerView.m
)

add_framework(AppSupportUI
	PRIVATE
	CURRENT_VERSION
	VERSION "A"

	SOURCES
		${AppSupportUI_sources}

	DEPENDENCIES
		system
		objc
		Foundation
		CoreFoundation
		AppKit
)
target_compile_options(AppSupportUI PRIVATE -fobjc-arc -fvisibility=hidden)
