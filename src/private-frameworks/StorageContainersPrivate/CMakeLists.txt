project(StorageContainersPrivate)

remove_sdk_framework(StorageContainersPrivate
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(StorageContainersPrivate
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/StorageContainersPrivate"
	PRIVATE
)

add_framework(StorageContainersPrivate
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/StorageContainersPrivate.c

	DEPENDENCIES
		system
)
