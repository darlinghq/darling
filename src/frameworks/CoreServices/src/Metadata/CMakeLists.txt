
set(SUBFRAMEWORK_VERSION "A")

generate_sdk_subframework(Metadata
	BASE_PATH ${coreservices_sdk_path}
	VERSION ${SUBFRAMEWORK_VERSION}
	HEADER "../../include/Metadata"
)

add_framework(Metadata
	FAT
	CURRENT_VERSION
	VERSION ${SUBFRAMEWORK_VERSION}
	PARENT "CoreServices"

	SOURCES
		MDQuery.c
		MDItem.c
		../../include/Metadata/MDItem.h
		MDLabel.c
		MDSchema.c
		MDPrivate.c
		NSMetadataConstants.c
	RESOURCES
		Info.plist Info.plist

	DEPENDENCIES
		CoreFoundation
		system
)

if (DARLING_PPC)
	darling_ppc_framework(Metadata PARENT CoreServices SOURCES MDQuery.c MDItem.c LIBRARIES CoreFoundation)
endif ()
