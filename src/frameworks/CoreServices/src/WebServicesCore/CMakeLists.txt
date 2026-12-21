set(SUBFRAMEWORK_VERSION "A")

generate_sdk_subframework(WebServicesCore
	BASE_PATH ${coreservices_sdk_path}
	VERSION ${SUBFRAMEWORK_VERSION}
	HEADER "../../include/WebServicesCore"
)

add_framework(WebServicesCore
	FAT
	CURRENT_VERSION
	VERSION ${SUBFRAMEWORK_VERSION}
	PARENT "CoreServices"

	SOURCES
		constants.c

	DEPENDENCIES
		CoreFoundation
		system
)
