project(ChronoUIServices)

remove_sdk_framework(ChronoUIServices
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(ChronoUIServices
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/ChronoUIServices"
	PRIVATE
)

add_framework(ChronoUIServices
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/ChronoUIServices.c

	DEPENDENCIES
		system
)
