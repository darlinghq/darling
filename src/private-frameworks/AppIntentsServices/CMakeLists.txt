project(AppIntentsServices)

remove_sdk_framework(AppIntentsServices
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "0.0.0")
set(DYLIB_CURRENT_VERSION "40.5.2")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(AppIntentsServices
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/AppIntentsServices"
	PRIVATE
)

add_framework(AppIntentsServices
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/AppIntentsServices.c

	DEPENDENCIES
		system
)
