project(Settings)

remove_sdk_framework(Settings
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "0.0.0")
set(DYLIB_CURRENT_VERSION "224.4.3")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(Settings
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/Settings"
	PRIVATE
)

add_framework(Settings
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/Settings.c

	DEPENDENCIES
		system
)
