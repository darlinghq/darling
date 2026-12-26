project(AvatarKit)

remove_sdk_framework(AvatarKit
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "356.255.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(AvatarKit
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/AvatarKit"
	PRIVATE
)

add_framework(AvatarKit
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/AvatarKit.c

	DEPENDENCIES
		system
)
