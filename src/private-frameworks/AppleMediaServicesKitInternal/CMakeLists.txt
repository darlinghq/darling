project(AppleMediaServicesKitInternal)

remove_sdk_framework(AppleMediaServicesKitInternal
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(AppleMediaServicesKitInternal
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/AppleMediaServicesKitInternal"
	PRIVATE
)

add_framework(AppleMediaServicesKitInternal
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/AppleMediaServicesKitInternal.c

	DEPENDENCIES
		system
)
