project(FindMyBase)

remove_sdk_framework(FindMyBase
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(FindMyBase
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/FindMyBase"
	PRIVATE
)

add_framework(FindMyBase
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/FindMyBase.c

	DEPENDENCIES
		system
)
