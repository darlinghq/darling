project(RemoteUI)

remove_sdk_framework(RemoteUI
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(RemoteUI
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/RemoteUI"
	PRIVATE
)

add_framework(RemoteUI
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/RemoteUI.c

	DEPENDENCIES
		system
)
