project(CarouselServices)

remove_sdk_framework(CarouselServices
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(CarouselServices
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/CarouselServices"
	PRIVATE
)

add_framework(CarouselServices
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/CarouselServices.m

	DEPENDENCIES
		system
		objc
		Foundation
)
