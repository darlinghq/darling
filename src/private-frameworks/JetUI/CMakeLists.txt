project(JetUI)

remove_sdk_framework(JetUI
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(JetUI
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/JetUI"
	PRIVATE
)

add_framework(JetUI
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/JetUI.c

	DEPENDENCIES
		system
)
