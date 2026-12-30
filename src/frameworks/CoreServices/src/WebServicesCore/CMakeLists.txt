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
		WSTypes.c
		WSInvocation.c
		WSXMLRPC.c
		WSInternal.h
		../../include/WebServicesCore/WSProtocolHandler.h
		../../include/WebServicesCore/WSTypes.h

	DEPENDENCIES
		CoreFoundation
		CFNetwork
		system
)

if (DARLING_PPC)
	darling_ppc_framework(WebServicesCore PARENT CoreServices
		SOURCES constants.c WSTypes.c WSInvocation.c WSXMLRPC.c
		LIBRARIES CoreFoundation CFNetwork)
endif ()
