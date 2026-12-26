project(CallsXPC)

remove_sdk_framework(CallsXPC
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(CallsXPC
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/CallsXPC"
	PRIVATE
)

add_framework(CallsXPC
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/CallsXPC.c

	DEPENDENCIES
		system
)
