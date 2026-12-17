project(TextInput)

remove_sdk_framework(TextInput
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(TextInput
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/TextInput"
)

include_directories(include)

add_framework(TextInput
	PRIVATE
	FAT
	CURRENT_VERSION
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/TIKeyboardShortcut.m

	DEPENDENCIES
		system
		objc
		Foundation
)
