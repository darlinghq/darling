project(CommunicationTrust)

remove_sdk_framework(CommunicationTrust
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(CommunicationTrust
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/CommunicationTrust"
	PRIVATE
)

add_framework(CommunicationTrust
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/CommunicationTrust.c

	DEPENDENCIES
		system
)
