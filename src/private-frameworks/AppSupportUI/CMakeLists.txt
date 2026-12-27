project(AppSupportUI)

set(DARLING_LIB_64BIT_ONLY TRUE)

set(AppSupportUI_sources
	src/NUIContainerBoxView.m
	src/NUIContainerGridView.m
	src/NUIContainerStackView.m
	src/NUIContainerView.m
)

add_framework(AppSupportUI
	PRIVATE
	CURRENT_VERSION
	VERSION "A"

	SOURCES
		${AppSupportUI_sources}
		src/NUICollectionViewContainerCell.m

	DEPENDENCIES
		system
		objc
		Foundation
		CoreFoundation
		AppKit
)
target_compile_options(AppSupportUI PRIVATE -fobjc-arc -fvisibility=hidden)

add_subdirectory(iOSSupport)
