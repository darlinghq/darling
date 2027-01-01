project(JetEngine)

remove_sdk_framework(JetEngine
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(JetEngine
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/JetEngine"
	PRIVATE
)

add_framework(JetEngine
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/JetEngine.c

	DEPENDENCIES
		system
)
