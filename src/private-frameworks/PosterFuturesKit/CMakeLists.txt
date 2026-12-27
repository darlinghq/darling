project(PosterFuturesKit)

remove_sdk_framework(PosterFuturesKit
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(PosterFuturesKit
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/PosterFuturesKit"
	PRIVATE
)

add_framework(PosterFuturesKit
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/PosterFuturesKit.c

	DEPENDENCIES
		system
)
