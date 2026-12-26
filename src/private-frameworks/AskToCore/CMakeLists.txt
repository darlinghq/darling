project(AskToCore)

remove_sdk_framework(AskToCore
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(AskToCore
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/AskToCore"
	PRIVATE
)

add_framework(AskToCore
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/AskToCore.c

	DEPENDENCIES
		system
)
