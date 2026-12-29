project(SystemPolicy)

remove_sdk_framework(SystemPolicy
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(SystemPolicy
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/SystemPolicy"
	PRIVATE
)

add_framework(SystemPolicy
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/SystemPolicy.c

	DEPENDENCIES
		system
)
