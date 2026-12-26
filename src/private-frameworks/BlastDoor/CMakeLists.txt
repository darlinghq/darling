project(BlastDoor)

remove_sdk_framework(BlastDoor
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(BlastDoor
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/BlastDoor"
	PRIVATE
)

add_framework(BlastDoor
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/BlastDoor.c

	DEPENDENCIES
		system
)
