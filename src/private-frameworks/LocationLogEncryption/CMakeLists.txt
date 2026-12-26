project(LocationLogEncryption)

remove_sdk_framework(LocationLogEncryption
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "0.0.0")
set(DYLIB_CURRENT_VERSION "3077.0.4")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(LocationLogEncryption
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/LocationLogEncryption"
	PRIVATE
)

add_framework(LocationLogEncryption
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/LocationLogEncryption.c

	DEPENDENCIES
		system
)
