project(PassKitUIFoundation)

remove_sdk_framework(PassKitUIFoundation
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(PassKitUIFoundation
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/PassKitUIFoundation"
	PRIVATE
)

add_framework(PassKitUIFoundation
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/PassKitUIFoundation.c

	DEPENDENCIES
		system
)
