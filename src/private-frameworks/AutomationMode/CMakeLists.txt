project(AutomationMode)

remove_sdk_framework(AutomationMode
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(AutomationMode
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/AutomationMode"
	PRIVATE
)

add_framework(AutomationMode
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/AutomationMode.m

	DEPENDENCIES
		system
		objc
		Foundation
)
