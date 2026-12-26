project(AvatarKitContent)

remove_sdk_framework(AvatarKitContent
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "356.255.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(AvatarKitContent
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/AvatarKitContent"
	PRIVATE
)

add_framework(AvatarKitContent
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/AvatarKitContent.c

	DEPENDENCIES
		system
)
