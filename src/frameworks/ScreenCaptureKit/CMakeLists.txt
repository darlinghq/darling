project(ScreenCaptureKit)
remove_sdk_framework(ScreenCaptureKit)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(ScreenCaptureKit
    VERSION ${FRAMEWORK_VERSION}
    HEADER "include/ScreenCaptureKit"
)

# The framework exists only for 64-bit processes on macOS, so no 32-bit slice is built.
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(ScreenCaptureKit
    IOSSUPPORT_ALIAS
    CURRENT_VERSION
    VERSION ${FRAMEWORK_VERSION}

    SOURCES
        src/ScreenCaptureKit.m

    DEPENDENCIES
        system
        objc
        Foundation
        CoreGraphics
        CoreMedia
        CoreServices
        CoreVideo
        IOSurface
)

# The Swift API, part of the framework as on macOS.
if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT)
    set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
    add_darling_swift_object(ScreenCaptureKit
        SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/src/SCContentSharingPickerConfiguration.swift"
        MODULES Foundation CoreGraphics CoreMedia
        FLAGS -enable-library-evolution -module-link-name ScreenCaptureKit -import-underlying-module)
    target_sources(ScreenCaptureKit PRIVATE ${ScreenCaptureKit_OBJECT})
    set_property(TARGET ScreenCaptureKit APPEND_STRING PROPERTY LINK_FLAGS
        " -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
    target_link_libraries(ScreenCaptureKit PRIVATE "${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib" swiftFoundation)
    add_dependencies(ScreenCaptureKit swiftFoundation swiftCoreMedia)
endif()
