# The same views on UIKit, for Mac Catalyst programs.
set(DARLING_LIB_64BIT_ONLY TRUE)
set(sources)
foreach(source IN LISTS AppSupportUI_sources)
	list(APPEND sources "${PROJECT_SOURCE_DIR}/${source}")
endforeach()

add_framework(AppSupportUI
	IOSSUPPORT
	PRIVATE
	TARGET_NAME AppSupportUI_iOSSupport
	CURRENT_VERSION
	VERSION "A"

	SOURCES
		${sources}

	DEPENDENCIES
		system
		objc
		Foundation
		CoreFoundation
		UIKitCore
)
target_compile_definitions(AppSupportUI_iOSSupport PRIVATE NUI_UIKIT=1)
target_compile_options(AppSupportUI_iOSSupport PRIVATE -fobjc-arc -fvisibility=hidden)
target_include_directories(AppSupportUI_iOSSupport PRIVATE ${CMAKE_SOURCE_DIR}/src/frameworks/UIKit/include)
