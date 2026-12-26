project(VisionKitCore)

remove_sdk_framework(VisionKitCore
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(VisionKitCore
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/VisionKitCore"
	PRIVATE
)

add_framework(VisionKitCore
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/VisionKitCore.c

	DEPENDENCIES
		system
)
