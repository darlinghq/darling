project(AppleAccountUI)

remove_sdk_framework(AppleAccountUI
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(AppleAccountUI
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/AppleAccountUI"
	PRIVATE
)

add_framework(AppleAccountUI
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/AppleAccountUI.c

	DEPENDENCIES
		system
)
