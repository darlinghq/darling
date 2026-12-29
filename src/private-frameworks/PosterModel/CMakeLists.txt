project(PosterModel)

remove_sdk_framework(PosterModel
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(PosterModel
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/PosterModel"
	PRIVATE
)

add_framework(PosterModel
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/PosterModel.c

	DEPENDENCIES
		system
)
