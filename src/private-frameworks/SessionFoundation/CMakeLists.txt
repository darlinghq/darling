project(SessionFoundation)

remove_sdk_framework(SessionFoundation
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(SessionFoundation
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/SessionFoundation"
	PRIVATE
)

add_framework(SessionFoundation
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/SessionFoundation.c

	DEPENDENCIES
		system
)
