project(CloudKitCode)

remove_sdk_framework(CloudKitCode
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "2360.120.2")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(CloudKitCode
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/CloudKitCode"
	PRIVATE
)

add_framework(CloudKitCode
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/CloudKitCode.c

	DEPENDENCIES
		system
)
