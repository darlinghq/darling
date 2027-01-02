# Copyright (C) 2027 Lubos Dolezel

# The Objective-C headers that PreferencePanes itself uses in the ppc build.
function(sp_ppc_image target)
	set(cocotron "${CMAKE_BINARY_DIR}/src/external/cocotron")
	set(appkit "${cocotron}/AppKit/ppc-mirror")
	set(cf "${CMAKE_BINARY_DIR}/src/external/corefoundation/ppc-mirror")
	set(foundation "${CMAKE_BINARY_DIR}/src/external/foundation/ppc-mirror/foundation")
	set(prefpanes "${CMAKE_BINARY_DIR}/src/frameworks/PreferencePanes/ppc-mirror/preferencepanes")
	cmake_parse_arguments(SP "BUNDLE" "START_FILE" "SOURCES;COMPILE_DEPENDS;LINK_OPTIONS" ${ARGN})
	set(options
		SOURCES ${SP_SOURCES}
		COMPILE_DEPENDS ${SP_COMPILE_DEPENDS} "${prefpanes}.stamp" "${appkit}/cocotron.stamp"
			"${cf}/corefoundation.stamp" "${foundation}.stamp"
		DEFINITIONS -DDEPLOYMENT_TARGET_MACOSX=1 -D__CONSTANT_CFSTRINGS__=1 -D__CONSTANT_STRINGS__=1
			-DOBJC_OLD_DISPATCH_PROTOTYPES=1
		INCLUDE_DIRECTORIES
			"${prefpanes}/include"
			"${appkit}/cocotron/Cocoa/include" "${appkit}/cocotron/AppKit/include"
			"${appkit}/cocotron/AppKit/private-include"
			"${CMAKE_BINARY_DIR}/src/private-frameworks/UIFoundation/ppc-mirror/uifoundation/include"
			"${cocotron}/QuartzCore/ppc-mirror/quartzcore/include"
			"${appkit}/coreimage-include" "${appkit}/corevideo-include"
			"${cocotron}/CoreData/ppc-mirror/coredata/include" "${cocotron}/CoreText/ppc-mirror/coretext/include"
			"${cocotron}/CoreGraphics/ppc-mirror/coregraphics/include"
			"${cocotron}/Onyx2D/ppc-mirror/onyx2d/include"
			"${cf}/corefoundation" "${cf}/corefoundation/include"
			"${foundation}/include" "${foundation}/include/Foundation"
		COMPILE_OPTIONS -fconstant-cfstrings
		LIBRARIES system objc Foundation CoreFoundation CoreGraphics AppKit PreferencePanes)
	if (SP_BUNDLE)
		darling_ppc_library(${target} BUNDLE STATIC_LIBGCC ${options})
	else ()
		darling_ppc_executable(${target} START_FILE ${SP_START_FILE} LINK_OPTIONS ${SP_LINK_OPTIONS} ${options})
	endif ()
	add_dependencies(${target}_ppc preferencepanes_ppc_mirror_target AppKit_ppc cf_ppc_mirror foundation_ppc_mirror_target)
endfunction()
