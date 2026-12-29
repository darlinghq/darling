project(ToolKit)

remove_sdk_framework(ToolKit
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(ToolKit
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/ToolKit"
	PRIVATE
)

add_framework(ToolKit
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/ToolKit.c

	DEPENDENCIES
		system
)
