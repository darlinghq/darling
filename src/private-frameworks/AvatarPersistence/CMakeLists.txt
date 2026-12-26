project(AvatarPersistence)

remove_sdk_framework(AvatarPersistence
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "395.255.1")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(AvatarPersistence
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/AvatarPersistence"
	PRIVATE
)

add_framework(AvatarPersistence
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/AvatarPersistence.c

	DEPENDENCIES
		system
)
