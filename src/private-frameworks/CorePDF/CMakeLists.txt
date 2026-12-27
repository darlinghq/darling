project(CorePDF)

remove_sdk_framework(CorePDF
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(CorePDF
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/CorePDF"
	PRIVATE
)

add_framework(CorePDF
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/CorePDF.c

	DEPENDENCIES
		system
)
