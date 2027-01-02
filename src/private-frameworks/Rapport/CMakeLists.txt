project(Rapport)

remove_sdk_framework(Rapport
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(Rapport
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/Rapport"
	PRIVATE
)

add_framework(Rapport
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/Rapport.m

	DEPENDENCIES
		system
		objc
		Foundation
)
