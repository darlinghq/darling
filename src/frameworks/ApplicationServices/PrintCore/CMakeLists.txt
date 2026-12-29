project(PrintCore)

remove_sdk_framework(PrintCore)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "503.8.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(PrintCore
    VERSION ${FRAMEWORK_VERSION}
    HEADER "include/PrintCore"
)

add_framework(PrintCore
    FAT
    CURRENT_VERSION
    VERSION ${FRAMEWORK_VERSION}
    PARENT ApplicationServices

    SOURCES
        src/PMLegacy.c
        src/PMOldRecord.c
        src/PMQuickDraw.c
        src/PrintCore.m
        src/PMInkChecker.m
        src/PMSession.c
        src/PMPaper.c
        src/PMPageFormat.c
        src/PMPrintSettings.c

    DEPENDENCIES
        system
        objc
        Foundation
        CoreFoundation
        CoreGraphics
        CoreServices
        CarbonCore
        QD
        ColorSync
        ColorSyncLegacy
)

# The ppc slice (opt-in, see cmake/darling_ppc.cmake): PrintCore is Mac OS X 10.4 and 10.5 API
if (DARLING_PPC)
	set(cf_ppc_mirror_dir "${CMAKE_BINARY_DIR}/src/external/corefoundation/ppc-mirror")
	set(fnd_ppc_mirror "${CMAKE_BINARY_DIR}/src/external/foundation/ppc-mirror/foundation")
	set(pc_ppc_mirror "${CMAKE_CURRENT_BINARY_DIR}/ppc-mirror/printcore")
	set(printcore_ppc_sources src/PMLegacy.c src/PMOldRecord.c src/PMQuickDraw.c src/PrintCore.m src/PMInkChecker.m src/PMSession.c src/PMPaper.c src/PMPageFormat.c
		src/PMPrintSettings.c)
	list(TRANSFORM printcore_ppc_sources PREPEND "${pc_ppc_mirror}/")
	darling_ppc_mirror(printcore_ppc_mirror_target "${CMAKE_CURRENT_SOURCE_DIR}" "${pc_ppc_mirror}"
		BYPRODUCTS ${printcore_ppc_sources})
	darling_ppc_library(PrintCore
		SOURCES ${printcore_ppc_sources}
		COMPILE_DEPENDS "${pc_ppc_mirror}.stamp" "${cf_ppc_mirror_dir}/corefoundation.stamp" "${fnd_ppc_mirror}.stamp"
		INCLUDE_DIRECTORIES
			"${pc_ppc_mirror}/include" "${pc_ppc_mirror}/src"
			"${cf_ppc_mirror_dir}/corefoundation" "${cf_ppc_mirror_dir}/corefoundation/include"
			"${fnd_ppc_mirror}/include" "${fnd_ppc_mirror}/include/Foundation"
		OUTPUT_NAME PrintCore
		INSTALL_NAME /System/Library/Frameworks/ApplicationServices.framework/Versions/A/Frameworks/PrintCore.framework/Versions/A/PrintCore
		COMPATIBILITY_VERSION ${DYLIB_COMPAT_VERSION}
		CURRENT_VERSION ${DYLIB_CURRENT_VERSION}
		LIBRARIES system objc Foundation CoreFoundation CoreGraphics CoreServices CarbonCore QD ColorSync ColorSyncLegacy
		STATIC_LIBGCC)
	add_dependencies(PrintCore_ppc printcore_ppc_mirror_target cf_ppc_mirror foundation_ppc_mirror_target)
	darling_ppc_merge(PrintCore PrintCore)
endif ()
