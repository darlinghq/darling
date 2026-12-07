project(ForceFeedback)

remove_sdk_framework(ForceFeedback)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.2")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(ForceFeedback
    VERSION ${FRAMEWORK_VERSION}
    HEADER "include/ForceFeedback"
)

add_framework(ForceFeedback
    FAT
    CURRENT_VERSION
    VERSION ${FRAMEWORK_VERSION}

    SOURCES
        src/ForceFeedback.c

    DEPENDENCIES
        system
)

# The ppc slice (opt-in, see cmake/darling_ppc.cmake): ForceFeedback is Mac OS X 10.2 and later API
if (DARLING_PPC)
	darling_ppc_library(ForceFeedback
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/src/ForceFeedback.c"
		OUTPUT_NAME ForceFeedback
		INSTALL_NAME /System/Library/Frameworks/ForceFeedback.framework/Versions/A/ForceFeedback
		COMPATIBILITY_VERSION ${DYLIB_COMPAT_VERSION}
		CURRENT_VERSION ${DYLIB_CURRENT_VERSION}
		LIBRARIES system
		STATIC_LIBGCC)
	darling_ppc_merge(ForceFeedback ForceFeedback)
endif ()
