project(ExtensionKit)

# Both frameworks have the same name and share one link in framework-include. The iOSSupport one, generated last, has
# it; the macOS one names its headers itself.
remove_sdk_framework(ExtensionKit)
generate_sdk_framework(ExtensionKit
    VERSION A
    HEADER "macos/include/ExtensionKit"
    MODULE_MAP "macos/module.modulemap"
)

remove_sdk_framework(ExtensionKit IOSSUPPORT)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

generate_sdk_framework(ExtensionKit IOSSUPPORT
    VERSION A
    HEADER "include/ExtensionKit"
)

# The framework exists only for 64-bit processes, so no 32-bit slice is built.
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(ExtensionKit
    IOSSUPPORT
    CURRENT_VERSION
    VERSION A

    SOURCES
        src/EXHostViewController.m

    DEPENDENCIES
        UIKitCore
        system
        objc
        Foundation
)
target_include_directories(ExtensionKit PRIVATE
    ${CMAKE_SOURCE_DIR}/src/frameworks/UIKit/include
    ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_options(ExtensionKit PRIVATE -fobjc-arc)

# EXHostViewController.Configuration is Swift and names ExtensionFoundation's AppExtensionIdentity.
if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT)
    set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
    add_darling_swift_object(ExtensionKit
        SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/src/Configuration.swift"
        # AppKit: the SDK's headers import it, and its overlay is taken only if it is built by then.
        MODULES Foundation AppKit
        MODULE_SUBDIR iOSSupport
        FLAGS -F "${DARLING_SWIFT_SDK}/System/iOSSupport/System/Library/Frameworks"
            -import-underlying-module -enable-library-evolution -module-link-name ExtensionKit)
    target_sources(ExtensionKit PRIVATE ${ExtensionKit_OBJECT})
    set_property(TARGET ExtensionKit APPEND_STRING PROPERTY LINK_FLAGS
        " -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
    target_link_libraries(ExtensionKit PRIVATE "${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib" swiftFoundation swiftExtensionFoundation)
    add_dependencies(ExtensionKit swiftFoundation swiftExtensionFoundation)
    if (TARGET swiftAppKit)
        add_dependencies(ExtensionKit swiftAppKit)
    endif()
endif()

# The macOS framework of the same name, in its own directory.
add_subdirectory(macos)
