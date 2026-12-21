project(DFRFoundation)

remove_sdk_framework(DFRFoundation
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(DFRFoundation
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/DFRFoundation"
	PRIVATE
)

add_framework(DFRFoundation
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/DFRFoundation.m

	DEPENDENCIES
		system
		objc
		Foundation
)
