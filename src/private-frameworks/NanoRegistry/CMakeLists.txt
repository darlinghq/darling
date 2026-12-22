project(NanoRegistry)

remove_sdk_framework(NanoRegistry
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(NanoRegistry
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/NanoRegistry"
	PRIVATE
)

add_framework(NanoRegistry
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/NanoRegistry.m

	DEPENDENCIES
		system
		objc
		Foundation
)
