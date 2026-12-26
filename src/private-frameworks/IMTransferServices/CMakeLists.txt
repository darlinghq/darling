project(IMTransferServices)

remove_sdk_framework(IMTransferServices
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "800.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(IMTransferServices
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/IMTransferServices"
	PRIVATE
)

add_framework(IMTransferServices
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/IMTransferServices.c

	DEPENDENCIES
		system
)
