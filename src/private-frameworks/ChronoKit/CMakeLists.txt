project(ChronoKit)

remove_sdk_framework(ChronoKit
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "664.6.2")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(ChronoKit
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/ChronoKit"
	PRIVATE
)

add_framework(ChronoKit
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/ChronoKit.c

	DEPENDENCIES
		system
)
