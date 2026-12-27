project(MathTypesetting)

remove_sdk_framework(MathTypesetting
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(MathTypesetting
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/MathTypesetting"
	PRIVATE
)

add_framework(MathTypesetting
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/MathTypesetting.c

	DEPENDENCIES
		system
)
