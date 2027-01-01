project(DrawSprocket)

remove_sdk_framework(DrawSprocket)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(DrawSprocket
    VERSION ${FRAMEWORK_VERSION}
    HEADER "include/DrawSprocket"
)

add_framework(DrawSprocket
    FAT
    CURRENT_VERSION
    VERSION ${FRAMEWORK_VERSION}

    SOURCES
        src/DrawSprocket.c

    DEPENDENCIES
    	CoreFoundation
    	Carbon
		HIToolbox
		QD
        system
)

if (DARLING_PPC)
	darling_ppc_library(DrawSprocket
		SOURCES
			src/DrawSprocket.c
		OUTPUT_NAME DrawSprocket
		INSTALL_NAME /System/Library/Frameworks/DrawSprocket.framework/Versions/A/DrawSprocket
		COMPATIBILITY_VERSION ${DYLIB_COMPAT_VERSION}
		CURRENT_VERSION ${DYLIB_CURRENT_VERSION}
		LIBRARIES CoreFoundation Carbon HIToolbox QD system
		STATIC_LIBGCC)
	darling_ppc_merge(DrawSprocket DrawSprocket)
endif ()
