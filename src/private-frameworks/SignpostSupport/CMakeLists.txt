project(SignpostSupport)

remove_sdk_framework(SignpostSupport
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(SignpostSupport
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/SignpostSupport"
	PRIVATE
)

add_framework(SignpostSupport
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/SignpostSupportObjectExtractor.m
		src/SignpostSupportSubsystemCategoryAllowlist.m

	DEPENDENCIES
		system
		objc
		Foundation
)
