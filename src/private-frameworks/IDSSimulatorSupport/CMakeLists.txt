project(IDSSimulatorSupport)

remove_sdk_framework(IDSSimulatorSupport
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(IDSSimulatorSupport
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/IDSSimulatorSupport"
	PRIVATE
)

add_framework(IDSSimulatorSupport
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/IDSSimulatorSupport.m

	DEPENDENCIES
		system
		objc
		Foundation
)
