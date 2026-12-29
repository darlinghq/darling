project(CoreSpotlight)

remove_sdk_framework(CoreSpotlight)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "2400.18.255")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(CoreSpotlight
    VERSION ${FRAMEWORK_VERSION}
    HEADER "include/CoreSpotlight"
    MODULE_MAP "module.modulemap"
)

add_separated_framework(CoreSpotlight
    CURRENT_VERSION
    VERSION ${FRAMEWORK_VERSION}

    SOURCES
        src/CSPrivateSearchableIndex.m
        src/CSUnhousedSearchableIndex.m
        src/CSPrivateSearchQuery.m
        src/CSUnhousedSearchQuery.m
        src/CSConstants.m
        src/CSCustomAttributeKey.m
        src/CSLocalizedString.m
        src/CSPerson.m
        src/CSSearchableItemAttributeSet.m
        src/CSSearchableItem.m
        src/CSSearchableIndex.m
        src/CSSearchQuery.m
        src/CSSuggestion.m
        src/CSSuggestionToken.m
        src/CSUserQuery.m
        src/CSUserQueryContext.m

    DEPENDENCIES
        system
        objc
        Foundation
        UniformTypeIdentifiers
)

target_include_directories(CoreSpotlight_obj PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

# The query results API is Swift; the Swift runtime and overlays exist for 64-bit slices only.
if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT)
    if (NOT TARGET swiftFoundation OR NOT TARGET swiftUniformTypeIdentifiers)
        message(FATAL_ERROR "CoreSpotlight requires swiftFoundation and swiftUniformTypeIdentifiers")
    endif ()
    _darling_swift_resource_dir(swift_resource_dir)
    file(MAKE_DIRECTORY "${DARLING_SWIFT_MODULE_CACHE}")
    set(swift_src "${CMAKE_CURRENT_SOURCE_DIR}/src/CoreSpotlightSwift.swift")

    foreach (arch IN LISTS DARLING_ARCHS_64BIT)
        set(module_dir "${DARLING_SWIFT_MODULE_DIR}/${arch}")
        file(MAKE_DIRECTORY "${module_dir}")
        set(swift_arch_flags)
        if (arch STREQUAL "arm64")
            if (NOT DARLING_ARM64_CPU)
                message(FATAL_ERROR "DARLING_ARM64_CPU must name the common ARM64 CPU baseline")
            endif ()
            list(APPEND swift_arch_flags -target-cpu "${DARLING_ARM64_CPU}")
        endif ()

        _darling_swift_compile("CoreSpotlight.${arch}" swift_objects_${arch}
            OBJECT "${CMAKE_CURRENT_BINARY_DIR}/CoreSpotlightSwift.${arch}.swift.o"
            MODULE "${module_dir}/CoreSpotlight.swiftmodule"
            SOURCES "${swift_src}"
            DEPENDS swiftFoundation "${module_dir}/Foundation.swiftmodule"
                swiftUniformTypeIdentifiers "${module_dir}/UniformTypeIdentifiers.swiftmodule"
            COMMON
                -target "${arch}-apple-macosx${DARLING_SWIFT_DEPLOYMENT_TARGET}"
                -sdk "${DARLING_SWIFT_SDK}"
                -resource-dir "${swift_resource_dir}"
                -I "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules"
                -I "${module_dir}"
                -module-cache-path "${DARLING_SWIFT_MODULE_CACHE}"
                -swift-version 5
                -module-name CoreSpotlight
                -enable-library-evolution
                -import-underlying-module
                -parse-as-library
                -O
                -define-availability "SwiftStdlib 5.7:macOS 13.0"
                ${DARLING_SWIFT_SDK_SUBFRAMEWORKS}
                ${swift_arch_flags}
            COMMENT "Compiling CoreSpotlightSwift.swift for ${arch}")
        set_source_files_properties(${swift_objects_${arch}} PROPERTIES EXTERNAL_OBJECT TRUE GENERATED TRUE)
        target_sources(CoreSpotlight_${arch} PRIVATE ${swift_objects_${arch}})
        set_property(TARGET CoreSpotlight_${arch} APPEND_STRING PROPERTY LINK_FLAGS
            " -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
        target_link_libraries(CoreSpotlight_${arch} PRIVATE
            "${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib"
            swiftFoundation swiftUniformTypeIdentifiers)
    endforeach ()
endif ()
