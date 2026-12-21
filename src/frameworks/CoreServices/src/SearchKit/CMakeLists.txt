set(SUBFRAMEWORK_VERSION "A")

generate_sdk_subframework(SearchKit
	BASE_PATH ${coreservices_sdk_path}
	VERSION ${SUBFRAMEWORK_VERSION}
	HEADER "../../include/SearchKit"
)

add_framework(SearchKit
	FAT
	CURRENT_VERSION
	VERSION ${SUBFRAMEWORK_VERSION}
	PARENT "CoreServices"

	SOURCES
		SKAnalysis.c
		SKIndex.c
		SKSearch.c
		SKSummary.c
	RESOURCES
		Info.plist Info.plist

	DEPENDENCIES
		CoreFoundation
		system
)

if (DARLING_PPC)
	darling_ppc_framework(SearchKit PARENT CoreServices SOURCES SKAnalysis.c SKIndex.c SKSearch.c SKSummary.c LIBRARIES CoreFoundation)
endif ()
