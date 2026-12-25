project(CallsPersistence)

remove_sdk_framework(CallsPersistence
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(CallsPersistence
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/CallsPersistence"
	PRIVATE
)

add_framework(CallsPersistence
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/CallsPersistence.c

	DEPENDENCIES
		system
)
