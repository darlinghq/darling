project(Recap)

remove_sdk_framework(Recap
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(Recap
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/Recap"
	PRIVATE
)

add_framework(Recap
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/Recap.c

	DEPENDENCIES
		system
)
