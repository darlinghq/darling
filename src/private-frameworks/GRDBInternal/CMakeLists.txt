project(GRDBInternal)

remove_sdk_framework(GRDBInternal
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(GRDBInternal
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/GRDBInternal"
	PRIVATE
)

add_framework(GRDBInternal
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/GRDBInternal.c

	DEPENDENCIES
		system
)
