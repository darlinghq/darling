project(LiftUI)

remove_sdk_framework(LiftUI
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(LiftUI
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/LiftUI"
	PRIVATE
)

add_framework(LiftUI
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/LiftUI.c

	DEPENDENCIES
		system
)
