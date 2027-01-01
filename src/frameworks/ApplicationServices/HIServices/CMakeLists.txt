project(HIServices)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "628.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(HIServices
    VERSION ${FRAMEWORK_VERSION}
    HEADER "include/HIServices"
)

add_framework(HIServices
    FAT
    CURRENT_VERSION
    VERSION ${FRAMEWORK_VERSION}
    PARENT ApplicationServices

    SOURCES
        src/HIServices.c
        src/Pasteboard.c
        src/HIShape.c
        src/Processes.cpp
        src/UniversalAccess.c
        src/AXTextMarker.c
        src/AXTextAttributes.c
        src/AXUIElement.c
        src/AXCodec.c
        src/AXRequests.c
        src/AXNotifications.c
        src/AXTransport.c
        src/AXValue.c
        src/Icons.c
        src/IconRefs.c
        src/InternetConfig.c

    DEPENDENCIES
	    CoreFoundation
        system
        cxx
        LaunchServices
        AE
        CoreGraphics
        CarbonCore
        QD
        ImageIO
)

if (DARLING_PPC)
	set(hiservices_ppc_sources "")
	foreach (source IN ITEMS HIServices.c Pasteboard.c HIShape.c Processes.cpp UniversalAccess.c AXTextMarker.c Icons.c
			IconRefs.c AXTextAttributes.c AXUIElement.c AXValue.c
			AXCodec.c AXRequests.c AXNotifications.c AXTransport.c InternetConfig.c)
		list(APPEND hiservices_ppc_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/${source}")
	endforeach ()
	set_source_files_properties(src/Processes.cpp PROPERTIES PPC_COMPILE_FLAGS "-std=gnu++17")
	set(cf_ppc_mirror_dir "${CMAKE_BINARY_DIR}/src/external/corefoundation/ppc-mirror")
	set(cg_ppc_mirror "${CMAKE_BINARY_DIR}/src/external/cocotron/CoreGraphics/ppc-mirror/coregraphics")
	set(o2_ppc_mirror "${CMAKE_BINARY_DIR}/src/external/cocotron/Onyx2D/ppc-mirror/onyx2d")
	darling_ppc_library(HIServices
		SOURCES ${hiservices_ppc_sources}
		COMPILE_DEPENDS "${cf_ppc_mirror_dir}/corefoundation.stamp" "${cg_ppc_mirror}.stamp" "${o2_ppc_mirror}.stamp"
		INCLUDE_DIRECTORIES
			"${CMAKE_CURRENT_SOURCE_DIR}/src"
			"${cg_ppc_mirror}/include" "${o2_ppc_mirror}/include"
			"${cf_ppc_mirror_dir}/corefoundation" "${cf_ppc_mirror_dir}/corefoundation/include"
		OUTPUT_NAME HIServices
		INSTALL_NAME /System/Library/Frameworks/ApplicationServices.framework/Versions/A/Frameworks/HIServices.framework/Versions/A/HIServices
		COMPATIBILITY_VERSION ${DYLIB_COMPAT_VERSION}
		CURRENT_VERSION ${DYLIB_CURRENT_VERSION}
		LIBRARIES system cxx CoreFoundation LaunchServices AE CoreGraphics CarbonCore QD ImageIO
		STATIC_LIBGCC)
	add_dependencies(HIServices_ppc cf_ppc_mirror coregraphics_ppc_mirror_target onyx2d_ppc_mirror_target)
	darling_ppc_merge(HIServices HIServices)
endif ()
