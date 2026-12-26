project(CoreTransparency)

remove_sdk_framework(CoreTransparency
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(CoreTransparency
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/CoreTransparency"
	PRIVATE
)

add_framework(CoreTransparency
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/CoreTransparency.c

	DEPENDENCIES
		system
)
