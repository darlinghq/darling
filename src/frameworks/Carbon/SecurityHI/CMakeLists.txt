project(SecurityHI)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "55008.0.0")

set(SUBFRAMEWORK_VERSION "A")

generate_sdk_subframework(SecurityHI
	BASE_PATH ${carbon_sdk_path}
	VERSION ${SUBFRAMEWORK_VERSION}
	HEADER "include/SecurityHI"
)

add_framework(SecurityHI
	FAT
	CURRENT_VERSION
	VERSION ${SUBFRAMEWORK_VERSION}
	PARENT "Carbon"

	SOURCES
		src/SecurityHI.c
		src/KeychainHI.c
		include/SecurityHI/KeychainHI.h
		src/URLAccess.c
		include/SecurityHI/URLAccess.h

	DEPENDENCIES
		CarbonCore
		OSServices
		CoreFoundation
		system
)

if (DARLING_PPC)
	darling_ppc_framework(SecurityHI PARENT Carbon SOURCES src/SecurityHI.c src/KeychainHI.c src/URLAccess.c LIBRARIES CoreFoundation CarbonCore OSServices)
endif ()
