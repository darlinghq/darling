project(FindMyCommon)

remove_sdk_framework(FindMyCommon
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(FindMyCommon
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/FindMyCommon"
	PRIVATE
)

add_framework(FindMyCommon
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/FindMyCommon.c

	DEPENDENCIES
		system
)
