project(TWAIN)

# The TWAIN Data Source Manager of Mac OS X 10.2 and later (TWAIN specification 1.9) and the data source
# that drives the host's SANE scanners.
include(darling_bundle)

remove_sdk_framework(TWAIN)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(TWAIN
    VERSION ${FRAMEWORK_VERSION}
    HEADER "include/TWAIN"
)

add_framework(TWAIN
    FAT
    CURRENT_VERSION
    VERSION ${FRAMEWORK_VERSION}

    SOURCES
        src/DSM.m

    DEPENDENCIES
        system
        objc
        CoreFoundation
        CoreServices
        Foundation
        AppKit
)

add_darling_bundle(TWAIN_SANE_source "" SANE/SANEDataSource.m ../ScannerSupport/SANEScanner.m)
make_fat(TWAIN_SANE_source)
target_include_directories(TWAIN_SANE_source PRIVATE
    ${CMAKE_SOURCE_DIR}/src/startup/mldr/elfcalls
    ${CMAKE_SOURCE_DIR}/src/startup/mldr/host-sane
    ${CMAKE_CURRENT_SOURCE_DIR}/../ScannerSupport
)
target_link_libraries(TWAIN_SANE_source
    system
    objc
    CoreFoundation
    CoreServices
    Foundation
    AppKit
    # QuickDraw, for the PicHandle of native transfers (32-bit only, as on macOS)
    QD
    TWAIN
)
set_target_properties(TWAIN_SANE_source PROPERTIES OUTPUT_NAME "SANE" PREFIX "" SUFFIX "")
set(sane_source_contents "libexec/darling/Library/Image Capture/TWAIN Data Sources/SANE.ds/Contents")
install(TARGETS TWAIN_SANE_source DESTINATION "${sane_source_contents}/MacOS")
install(FILES SANE/Info.plist DESTINATION "${sane_source_contents}")

# The ppc slice (opt-in, see cmake/darling_ppc.cmake): only the Data Source Manager library is built for
# PowerPC so PPC applications that link TWAIN.framework load; TWAIN_SANE_source (which links QD and
# ScannerSupport's host SANE bridge) has no ppc slice, so findSources()/loadSource() skips SANE.ds on
# PowerPC and PPC apps see zero sources unless a PowerPC .ds bundle is installed.
if (DARLING_PPC)
	set(twain_ppc_mirror "${CMAKE_CURRENT_BINARY_DIR}/ppc-mirror/twain")
	set(cocoa_ppc_mirrors "${CMAKE_BINARY_DIR}/src/external/cocotron")
	set(cocoa_ppc_cocotron "${cocoa_ppc_mirrors}/AppKit/ppc-mirror/cocotron")
	set(appkit_ci_ppc_mirror "${cocoa_ppc_mirrors}/AppKit/ppc-mirror/coreimage-include")
	set(appkit_cv_ppc_mirror "${cocoa_ppc_mirrors}/AppKit/ppc-mirror/corevideo-include")
	set(uif_ppc_mirror "${CMAKE_BINARY_DIR}/src/private-frameworks/UIFoundation/ppc-mirror/uifoundation")
	set(qc_ppc_mirror "${cocoa_ppc_mirrors}/QuartzCore/ppc-mirror/quartzcore")
	set(cd_ppc_mirror "${cocoa_ppc_mirrors}/CoreData/ppc-mirror/coredata")
	set(ct_ppc_mirror "${cocoa_ppc_mirrors}/CoreText/ppc-mirror/coretext")
	set(cg_ppc_mirror "${cocoa_ppc_mirrors}/CoreGraphics/ppc-mirror/coregraphics")
	set(o2_ppc_mirror "${cocoa_ppc_mirrors}/Onyx2D/ppc-mirror/onyx2d")
	set(cf_ppc_mirror_dir "${CMAKE_BINARY_DIR}/src/external/corefoundation/ppc-mirror")
	set(fnd_ppc_mirror "${CMAKE_BINARY_DIR}/src/external/foundation/ppc-mirror/foundation")
	set(twain_ppc_sources "${twain_ppc_mirror}/src/DSM.m")
	darling_ppc_mirror(twain_ppc_mirror_target "${CMAKE_CURRENT_SOURCE_DIR}" "${twain_ppc_mirror}"
		BYPRODUCTS ${twain_ppc_sources})
	darling_ppc_library(TWAIN
		SOURCES ${twain_ppc_sources}
		COMPILE_DEPENDS "${twain_ppc_mirror}.stamp" "${cocoa_ppc_cocotron}.stamp"
			"${uif_ppc_mirror}.stamp" "${qc_ppc_mirror}.stamp"
			"${appkit_ci_ppc_mirror}.stamp" "${appkit_cv_ppc_mirror}.stamp"
			"${cd_ppc_mirror}.stamp" "${ct_ppc_mirror}.stamp"
			"${cg_ppc_mirror}.stamp" "${o2_ppc_mirror}.stamp"
			"${cf_ppc_mirror_dir}/corefoundation.stamp" "${fnd_ppc_mirror}.stamp"
		DEFINITIONS -DDEPLOYMENT_TARGET_MACOSX=1 -D__CONSTANT_CFSTRINGS__=1 -D__CONSTANT_STRINGS__=1
			-DOBJC_OLD_DISPATCH_PROTOTYPES=1
		INCLUDE_DIRECTORIES
			"${twain_ppc_mirror}/include"
			"${cocoa_ppc_cocotron}/Cocoa/include" "${cocoa_ppc_cocotron}/AppKit/include"
			"${uif_ppc_mirror}/include" "${qc_ppc_mirror}/include"
			"${appkit_ci_ppc_mirror}" "${appkit_cv_ppc_mirror}"
			"${cd_ppc_mirror}/include" "${ct_ppc_mirror}/include"
			"${cg_ppc_mirror}/include" "${o2_ppc_mirror}/include"
			"${cf_ppc_mirror_dir}/corefoundation" "${cf_ppc_mirror_dir}/corefoundation/include"
			"${fnd_ppc_mirror}/include" "${fnd_ppc_mirror}/include/Foundation"
		COMPILE_OPTIONS
			-x objective-c -fnext-runtime -fobjc-exceptions -fconstant-cfstrings
		OUTPUT_NAME TWAIN
		INSTALL_NAME /System/Library/Frameworks/TWAIN.framework/Versions/A/TWAIN
		COMPATIBILITY_VERSION ${DYLIB_COMPAT_VERSION}
		CURRENT_VERSION ${DYLIB_CURRENT_VERSION}
		LIBRARIES system objc CoreFoundation CoreServices Foundation AppKit
		STATIC_LIBGCC)
	add_dependencies(TWAIN_ppc twain_ppc_mirror_target appkit_ppc_mirror_target
		appkit_ci_ppc_mirror_target appkit_cv_ppc_mirror_target
		uifoundation_ppc_mirror_target quartzcore_ppc_mirror_target
		coredata_ppc_mirror_target coretext_ppc_mirror_target
		coregraphics_ppc_mirror_target onyx2d_ppc_mirror_target
		cf_ppc_mirror foundation_ppc_mirror_target)
	darling_ppc_merge(TWAIN TWAIN)
endif ()
