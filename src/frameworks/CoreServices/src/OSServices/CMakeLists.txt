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
		KeychainCore.c
		NSLCore.c
		Power.c
		SystemSound.c
		SCSI.c
		OTUtils.c
		OTEngine.c
		OTEndpoint.c
		OTInet.c
		OTOptions.c
		OTProtocol.c
		OTNBP.c
		OTAlloc.c
		../../include/OSServices/NSLCore.h
		../../include/OSServices/SCSI.h
		../../include/OSServices/SystemSound.h

	DEPENDENCIES
		CarbonCore
		AudioToolbox
		CoreFoundation
		system
)

if (DARLING_PPC)
	darling_ppc_framework(OSServices PARENT CoreServices SOURCES KeychainCore.c NSLCore.c Power.c SystemSound.c SCSI.c OTUtils.c OTEngine.c OTEndpoint.c OTInet.c OTOptions.c OTProtocol.c OTNBP.c OTAlloc.c LIBRARIES CoreFoundation CarbonCore AudioToolbox)
endif ()
