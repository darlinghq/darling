project(URLFormatting)

remove_sdk_framework(URLFormatting
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "296.12.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(URLFormatting
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/URLFormatting"
	PRIVATE
)

add_framework(URLFormatting
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/URLFormatting.c

	DEPENDENCIES
		system
)
