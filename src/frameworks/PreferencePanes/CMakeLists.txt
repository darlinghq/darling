project(PreferencePanes)

remove_sdk_framework(PreferencePanes)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "16.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(PreferencePanes
    VERSION ${FRAMEWORK_VERSION}
    HEADER "include/PreferencePanes"
)

add_framework(PreferencePanes
    FAT
    CURRENT_VERSION
    VERSION ${FRAMEWORK_VERSION}

    SOURCES
        src/NSPreferencePane.m
        src/NSPrefPanePrivateStubs.m

    DEPENDENCIES
        system
        objc
        Foundation
        AppKit
)
target_include_directories(PreferencePanes PRIVATE include)
# ARC: the pane's instance variables must be strong in its ivar layout, as on macOS (see NSPreferencePane.m)
target_compile_options(PreferencePanes PRIVATE -fobjc-arc)

# The ppc slice (opt-in, see cmake/darling_ppc.cmake): the same source, from a copy without the annotations GCC does not
# parse. The classes of AppKit that the header names come from the headers of AppKit's own ppc copy.
if (DARLING_PPC)
	set(pp_ppc_mirror "${CMAKE_CURRENT_BINARY_DIR}/ppc-mirror/preferencepanes")
	set(cocoa_ppc_cocotron "${CMAKE_BINARY_DIR}/src/external/cocotron/AppKit/ppc-mirror/cocotron")
	set(cocoa_ppc_mirrors "${CMAKE_BINARY_DIR}/src/external/cocotron")
	set(cf_ppc_mirror_dir "${CMAKE_BINARY_DIR}/src/external/corefoundation/ppc-mirror")
	set(fnd_ppc_mirror "${CMAKE_BINARY_DIR}/src/external/foundation/ppc-mirror/foundation")
	set(preferencepanes_ppc_sources "${pp_ppc_mirror}/src/NSPreferencePane.m")
	darling_ppc_mirror(preferencepanes_ppc_mirror_target "${CMAKE_CURRENT_SOURCE_DIR}" "${pp_ppc_mirror}"
		BYPRODUCTS ${preferencepanes_ppc_sources})
	darling_ppc_library(PreferencePanes
		SOURCES ${preferencepanes_ppc_sources}
		COMPILE_DEPENDS "${pp_ppc_mirror}.stamp" "${cocoa_ppc_cocotron}.stamp" "${cf_ppc_mirror_dir}/corefoundation.stamp"
			"${fnd_ppc_mirror}.stamp"
		DEFINITIONS -DDEPLOYMENT_TARGET_MACOSX=1 -D__CONSTANT_CFSTRINGS__=1 -D__CONSTANT_STRINGS__=1
			-DOBJC_OLD_DISPATCH_PROTOTYPES=1
		INCLUDE_DIRECTORIES
			"${pp_ppc_mirror}/include"
			"${cocoa_ppc_cocotron}/Cocoa/include" "${cocoa_ppc_cocotron}/AppKit/include"
			"${CMAKE_BINARY_DIR}/src/private-frameworks/UIFoundation/ppc-mirror/uifoundation/include"
			"${cocoa_ppc_mirrors}/QuartzCore/ppc-mirror/quartzcore/include"
			"${cocoa_ppc_mirrors}/AppKit/ppc-mirror/coreimage-include" "${cocoa_ppc_mirrors}/AppKit/ppc-mirror/corevideo-include"
			"${cocoa_ppc_mirrors}/CoreData/ppc-mirror/coredata/include" "${cocoa_ppc_mirrors}/CoreText/ppc-mirror/coretext/include"
			"${cocoa_ppc_mirrors}/CoreGraphics/ppc-mirror/coregraphics/include"
			"${cocoa_ppc_mirrors}/Onyx2D/ppc-mirror/onyx2d/include"
			"${cf_ppc_mirror_dir}/corefoundation" "${cf_ppc_mirror_dir}/corefoundation/include"
			"${fnd_ppc_mirror}/include" "${fnd_ppc_mirror}/include/Foundation"
		COMPILE_OPTIONS
			-x objective-c -fnext-runtime -fobjc-exceptions -fconstant-cfstrings
		OUTPUT_NAME PreferencePanes
		INSTALL_NAME /System/Library/Frameworks/PreferencePanes.framework/Versions/A/PreferencePanes
		COMPATIBILITY_VERSION ${DYLIB_COMPAT_VERSION}
		CURRENT_VERSION ${DYLIB_CURRENT_VERSION}
		LIBRARIES system objc Foundation CoreFoundation AppKit
		STATIC_LIBGCC)
	add_dependencies(PreferencePanes_ppc preferencepanes_ppc_mirror_target AppKit_ppc cf_ppc_mirror foundation_ppc_mirror_target)
	darling_ppc_merge(PreferencePanes PreferencePanes)
endif ()
