project(IntelligenceFlowShared)

remove_sdk_framework(IntelligenceFlowShared
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "3525.11.14")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(IntelligenceFlowShared
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/IntelligenceFlowShared"
	PRIVATE
)

add_framework(IntelligenceFlowShared
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/IntelligenceFlowShared.c

	DEPENDENCIES
		system
)
