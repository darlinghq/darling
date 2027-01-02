project(CoreServices)

remove_sdk_framework(CoreServices)

set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -std=c++17")

include_directories(
	${CMAKE_SOURCE_DIR}/src/external/xnu/darling/src/libsystem_kernel/emulation/linux
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1239.200.12")

set(FRAMEWORK_VERSION "A")

get_path_preframework(coreservices_sdk_path)
append_path_sdk_subframework(${coreservices_sdk_path} coreservices_sdk_path CoreServices
    VERSION ${FRAMEWORK_VERSION}
)

add_subdirectory(src/AE)
add_subdirectory(src/CarbonCore)
add_subdirectory(src/DictionaryServices)
add_subdirectory(src/FSEvents)
add_subdirectory(src/LaunchServices)
add_subdirectory(src/Metadata)
add_subdirectory(src/OSServices)
add_subdirectory(src/SearchKit)
add_subdirectory(src/SharedFileList)
add_subdirectory(src/WebServicesCore)

generate_sdk_framework(CoreServices
    VERSION ${FRAMEWORK_VERSION}
    HEADER "include/CoreServices"
)

add_framework(CoreServices
	FAT
	CURRENT_VERSION
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		constants.m

	DEPENDENCIES
		FSEvents
		LaunchServices
		CarbonCore
		AE
		DictionaryServices
		Metadata
		SearchKit
		SharedFileList
		WebServicesCore
		OSServices
		system
		CoreFoundation
		${EXTRA_LIBS}

	RESOURCES
		Info.plist Info.plist
)

set(FSEvents_BUILD ${CMAKE_CURRENT_BINARY_DIR}/src/FSEvents/FSEvents)
set(LaunchServices_BUILD ${CMAKE_CURRENT_BINARY_DIR}/src/LaunchServices/LaunchServices)
set(CFNetwork_BUILD ${CMAKE_BINARY_DIR}/src/external/cfnetwork/src/CFNetwork)
set(CoreFoundation_BUILD ${CMAKE_BINARY_DIR}/src/external/corefoundation/CoreFoundation)
set(AE_BUILD ${CMAKE_CURRENT_BINARY_DIR}/src/AE/AE)
set(OSServices_BUILD ${CMAKE_CURRENT_BINARY_DIR}/src/OSServices/OSServices)
set(CarbonCore_BUILD ${CMAKE_CURRENT_BINARY_DIR}/src/CarbonCore/CarbonCore)
set(DictionaryServices_BUILD ${CMAKE_CURRENT_BINARY_DIR}/src/DictionaryServices/DictionaryServices)
set(Metadata_BUILD ${CMAKE_CURRENT_BINARY_DIR}/src/Metadata/Metadata)
set(SearchKit_BUILD ${CMAKE_CURRENT_BINARY_DIR}/src/SearchKit/SearchKit)
set(SharedFileList_BUILD ${CMAKE_CURRENT_BINARY_DIR}/src/SharedFileList/SharedFileList)
set(WebServicesCore_BUILD ${CMAKE_CURRENT_BINARY_DIR}/src/WebServicesCore/WebServicesCore)

reexport(CoreServices FSEvents ${FSEvents_BUILD})
reexport(CoreServices LaunchServices ${LaunchServices_BUILD})
reexport(CoreServices CFNetwork ${CFNetwork_BUILD})
reexport(CoreServices CoreFoundation ${CoreFoundation_BUILD})
reexport(CoreServices AE ${AE_BUILD})
reexport(CoreServices CarbonCore ${CarbonCore_BUILD})
reexport(CoreServices DictionaryServices ${DictionaryServices_BUILD})
reexport(CoreServices Metadata ${Metadata_BUILD})
reexport(CoreServices SearchKit ${SearchKit_BUILD})
reexport(CoreServices SharedFileList ${SharedFileList_BUILD})
reexport(CoreServices WebServicesCore ${WebServicesCore_BUILD})
reexport(CoreServices OSServices ${OSServices_BUILD})

# The umbrella's ppc slice re-exports the frameworks under it that have a ppc slice
if (DARLING_PPC)
	set(cf_ppc_mirror_dir "${CMAKE_BINARY_DIR}/src/external/corefoundation/ppc-mirror")
	darling_ppc_library(CoreServices
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/constants.m"
		COMPILE_DEPENDS "${cf_ppc_mirror_dir}/corefoundation.stamp"
		INCLUDE_DIRECTORIES "${cf_ppc_mirror_dir}/corefoundation" "${cf_ppc_mirror_dir}/corefoundation/include"
		COMPILE_OPTIONS -fconstant-cfstrings
		OUTPUT_NAME CoreServices
		INSTALL_NAME /System/Library/Frameworks/CoreServices.framework/Versions/A/CoreServices
		COMPATIBILITY_VERSION ${DYLIB_COMPAT_VERSION}
		CURRENT_VERSION ${DYLIB_CURRENT_VERSION}
		REEXPORT CoreFoundation CFNetwork CarbonCore AE LaunchServices OSServices DictionaryServices Metadata SearchKit WebServicesCore
		LIBRARIES system)
	add_dependencies(CoreServices_ppc cf_ppc_mirror)
	darling_ppc_merge(CoreServices CoreServices)
endif ()

# The arm64 slice reexports its own list of symbols
darling_archs(coreservices_intel_archs FAMILY x86)
darling_archs(coreservices_arm_archs FAMILY arm)
darling_xarch_flags(coreservices_intel_reexports ARCHS ${coreservices_intel_archs}
  OPTIONS "-Wl,-reexported_symbols_list,\"${CMAKE_CURRENT_SOURCE_DIR}/reexport.exp\"")
darling_xarch_flags(coreservices_arm_reexports ARCHS ${coreservices_arm_archs}
  OPTIONS "-Wl,-reexported_symbols_list,\"${CMAKE_CURRENT_SOURCE_DIR}/reexport_arm64.exp\"")
set_property(TARGET CoreServices APPEND_STRING PROPERTY
  LINK_FLAGS " ${coreservices_intel_reexports} ${coreservices_arm_reexports}")

# The release comes from the emulated kernel (libsystem_kernel), so that
# SystemVersion.plist, sw_vers and kern.osproductversion always agree.
get_property(DARLING_OS_PRODUCT_VERSION GLOBAL PROPERTY DARLING_OS_PRODUCT_VERSION)
get_property(DARLING_OS_BUILD_VERSION GLOBAL PROPERTY DARLING_OS_BUILD_VERSION)
if (NOT DARLING_OS_PRODUCT_VERSION OR NOT DARLING_OS_BUILD_VERSION)
	message(FATAL_ERROR "libsystem_kernel did not publish the emulated macOS version")
endif ()
configure_file(SystemVersion.plist.in SystemVersion.plist @ONLY)
configure_file(SystemVersionCompat.plist.in SystemVersionCompat.plist @ONLY)

install(FILES ${CMAKE_CURRENT_BINARY_DIR}/SystemVersion.plist DESTINATION "libexec/darling/System/Library/CoreServices")
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/SystemVersionCompat.plist DESTINATION "libexec/darling/System/Library/CoreServices")

# The CFNetwork submodule's sources are separate from the clean-room diagnostic implementation.
function(add_cfnetwork_diagnostics)
	if (TARGET CFNetwork_obj)
		target_sources(CFNetwork_obj PRIVATE "${CMAKE_SOURCE_DIR}/src/frameworks/CoreServices/src/CFNetDiagnostics.c")
	endif ()
endfunction()
cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL add_cfnetwork_diagnostics)
