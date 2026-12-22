project(Accessibility)

remove_sdk_framework(Accessibility)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(Accessibility
    VERSION ${FRAMEWORK_VERSION}
    HEADER "include/Accessibility"
    MODULE_MAP "module.modulemap"
)

add_separated_framework(Accessibility
    CURRENT_VERSION
    VERSION ${FRAMEWORK_VERSION}

    SOURCES
        src/AXCustomContent.m
        src/AXChart.m
        src/AXRequest.m

    DEPENDENCIES
        system
        objc
        Foundation
)

target_include_directories(Accessibility_obj PRIVATE include)

# AccessibilityNotification, the AttributeScopes.AccessibilityAttributes keys and some chart initialisers are Swift
# API; the Swift runtime and overlays exist for 64-bit slices only.
if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT)
    if (NOT TARGET swiftFoundation)
        message(FATAL_ERROR "Accessibility requires swiftFoundation")
    endif ()
    _darling_swift_resource_dir(swift_resource_dir)
    file(MAKE_DIRECTORY "${DARLING_SWIFT_MODULE_CACHE}")
    set(swift_src
        "${CMAKE_CURRENT_SOURCE_DIR}/src/AccessibilityCharts.swift"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/AccessibilityNotification.swift")
    # The underlying Clang module, which the Swift compile reads through the SDK.
    file(GLOB clang_module_files CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/include/Accessibility/*.h")
    list(APPEND clang_module_files "${CMAKE_CURRENT_SOURCE_DIR}/module.modulemap")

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

        _darling_swift_compile("Accessibility.${arch}" swift_objects_${arch}
            OBJECT "${CMAKE_CURRENT_BINARY_DIR}/Accessibility.${arch}.swift.o"
            MODULE "${module_dir}/Accessibility.swiftmodule"
            SOURCES ${swift_src}
            DEPENDS swiftFoundation "${module_dir}/Foundation.swiftmodule" ${clang_module_files}
            COMMON
                -target "${arch}-apple-macosx${DARLING_SWIFT_DEPLOYMENT_TARGET}"
                -sdk "${DARLING_SWIFT_SDK}"
                -resource-dir "${swift_resource_dir}"
                -I "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules"
                -I "${module_dir}"
                -module-cache-path "${DARLING_SWIFT_MODULE_CACHE}"
                -swift-version 5
                -module-name Accessibility
                -import-underlying-module
                -enable-library-evolution
                -parse-as-library
                -O
                -define-availability "SwiftStdlib 5.7:macOS 13.0"
                ${DARLING_SWIFT_SDK_SUBFRAMEWORKS}
                ${swift_arch_flags}
            COMMENT "Compiling the Accessibility Swift module for ${arch}")
        set_source_files_properties(${swift_objects_${arch}} PROPERTIES EXTERNAL_OBJECT TRUE GENERATED TRUE)
        target_sources(Accessibility_${arch} PRIVATE ${swift_objects_${arch}})
        set_property(TARGET Accessibility_${arch} APPEND_STRING PROPERTY LINK_FLAGS
            " -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} -Wl,-L,${DARLING_SWIFT_SOURCE_DIR} -Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift")
        target_link_libraries(Accessibility_${arch} PRIVATE
            "${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib"
            swiftFoundation)
    endforeach ()
endif ()
