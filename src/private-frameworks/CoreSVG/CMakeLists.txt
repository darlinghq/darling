set(core_svg_sources
    CoreSVG.c
    SVGRenderer.c
)
set(core_svg_includes
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
    "${CMAKE_SOURCE_DIR}/src/startup/mldr/elfcalls"
    "${CMAKE_SOURCE_DIR}/src/startup/mldr/host-svg"
)

remove_sdk_framework(CoreSVG PRIVATE)

generate_sdk_framework(CoreSVG
    VERSION A
    HEADER "include/CoreSVG"
    PRIVATE
)

add_framework(CoreSVG
    FAT
    CURRENT_VERSION
    PRIVATE
    VERSION A

    SOURCES ${core_svg_sources}

    DEPENDENCIES
        system
        CoreFoundation
        CoreGraphics
)

target_include_directories(CoreSVG PRIVATE ${core_svg_includes})

if (DARLING_PPC)
    set(cf "${CMAKE_BINARY_DIR}/src/external/corefoundation/ppc-mirror")
    darling_ppc_library(CoreSVG
        SOURCES ${core_svg_sources}
        COMPILE_DEPENDS "${cf}/corefoundation.stamp"
        INCLUDE_DIRECTORIES ${core_svg_includes} "${cf}/corefoundation" "${cf}/corefoundation/include"
        OUTPUT_NAME CoreSVG
        INSTALL_NAME "/System/Library/PrivateFrameworks/CoreSVG.framework/Versions/A/CoreSVG"
        LIBRARIES system CoreFoundation CoreGraphics
        STATIC_LIBGCC
    )
    add_dependencies(CoreSVG_ppc cf_ppc_mirror)
    darling_ppc_merge(CoreSVG CoreSVG)
endif()
