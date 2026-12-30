set(SUBFRAMEWORK_VERSION "A")

remove_sdk_framework(AE)

generate_sdk_subframework(AE
	BASE_PATH ${coreservices_sdk_path}
	VERSION ${SUBFRAMEWORK_VERSION}
	HEADER "../../include/AE"
)

add_framework(AE
	FAT
	CURRENT_VERSION
	VERSION ${SUBFRAMEWORK_VERSION}
	PARENT "CoreServices"

	SOURCES
		empty.c
		AEBuild.c
		AEDescriptors.c
		AEEvents.c
		AEObjects.c
		AERemoteProcessResolver.c
		AEStream.c
		../../include/AE/AEMach.h
		../LaunchServices/LSDMach.c

	DEPENDENCIES
		CoreFoundation
		CarbonCore
		system
)

# The ppc slice (opt-in, see cmake/darling_ppc.cmake): the same sources, built with the GCC cross toolchain
if (DARLING_PPC)
	set(cf_ppc_mirror_dir "${CMAKE_BINARY_DIR}/src/external/corefoundation/ppc-mirror")
	darling_ppc_library(AE
		# with the Mach transport to launchservicesd (no XPC on ppc)
		SOURCES empty.c AEBuild.c AEDescriptors.c AEEvents.c AEObjects.c AERemoteProcessResolver.c AEStream.c ../LaunchServices/LSDMach.c
		COMPILE_DEPENDS "${cf_ppc_mirror_dir}/corefoundation.stamp"
		INCLUDE_DIRECTORIES "${cf_ppc_mirror_dir}/corefoundation" "${cf_ppc_mirror_dir}/corefoundation/include"
		OUTPUT_NAME AE
		INSTALL_NAME /System/Library/Frameworks/CoreServices.framework/Versions/A/Frameworks/AE.framework/Versions/A/AE
		LIBRARIES system CoreFoundation CarbonCore
		STATIC_LIBGCC)
	add_dependencies(AE_ppc cf_ppc_mirror)
	darling_ppc_merge(AE AE)
endif ()
