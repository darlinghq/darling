
set(SUBFRAMEWORK_VERSION "A")

generate_sdk_subframework(DictionaryServices
	BASE_PATH ${coreservices_sdk_path}
	VERSION ${SUBFRAMEWORK_VERSION}
	HEADER "../../include/DictionaryServices"
)

add_framework(DictionaryServices
	FAT
	CURRENT_VERSION
	VERSION ${SUBFRAMEWORK_VERSION}
	PARENT "CoreServices"

	SOURCES
		Dictionaries.c
		DictionaryServices.c
	RESOURCES
		Info.plist Info.plist

	DEPENDENCIES
		CoreFoundation
		system
)

if (DARLING_PPC)
	darling_ppc_framework(DictionaryServices PARENT CoreServices SOURCES Dictionaries.c DictionaryServices.c LIBRARIES CoreFoundation)
endif ()
