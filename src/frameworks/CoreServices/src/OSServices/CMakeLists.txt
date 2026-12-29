set(SUBFRAMEWORK_VERSION "A")

generate_sdk_subframework(OSServices
	BASE_PATH ${coreservices_sdk_path}
	VERSION ${SUBFRAMEWORK_VERSION}
	HEADER "../../include/OSServices"
)

add_framework(OSServices
	FAT
	CURRENT_VERSION
	VERSION ${SUBFRAMEWORK_VERSION}
	PARENT "CoreServices"

	SOURCES
		Power.c
		OTUtils.c
		OTEngine.c
		OTEndpoint.c
		OTInet.c
		OTOptions.c

	DEPENDENCIES
		CarbonCore
		CoreFoundation
		system
)

if (DARLING_PPC)
	darling_ppc_framework(OSServices PARENT CoreServices SOURCES Power.c OTUtils.c OTEngine.c OTEndpoint.c OTInet.c OTOptions.c LIBRARIES CoreFoundation CarbonCore)
endif ()
