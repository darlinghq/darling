project(PromotedContentUI)

# The views for ads in Mac Catalyst applications such as News; written in Swift, so not built without a toolchain.
if (NOT SWIFT_TOOLCHAIN_FOUND)
    return()
endif()
set(DARLING_LIB_64BIT_ONLY TRUE)
set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")

set(pcui_sources swift/PromotedContentUI.swift)
set(pcui_modules Foundation CoreGraphics)
# No autolinking: it would add AppKit and more, which UIKit's headers mention.
set(pcui_flags
    -F "${DARLING_SWIFT_SDK}/System/iOSSupport/System/Library/Frameworks"
    -Xcc -fmodule-map-file=${DARLING_SWIFT_SOURCE_DIR}/overlays/shims/overlay-shims.modulemap
    -enable-library-evolution -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols)
if (TARGET swiftSwiftUI)
    list(APPEND pcui_sources swift/PromotedContentUI+SwiftUI.swift)
    list(APPEND pcui_modules SwiftUI)
    get_directory_property(swiftui_flags DIRECTORY "${DARLING_SWIFT_SOURCE_DIR}" DEFINITION osui_swiftui_test_flags)
    list(APPEND pcui_flags ${swiftui_flags})
endif()

# The first module only declares what PromotedContentUI's interface names; its object is not linked.
add_darling_swift_object(PromotedContent
    SOURCES swift/PromotedContent/PromotedContent.swift
    MODULE_SUBDIR PromotedContentUI
    FLAGS -enable-library-evolution)
add_darling_swift_object(PromotedContentUI
    SOURCES ${pcui_sources}
    MODULES ${pcui_modules}
    MODULE_SUBDIR iOSSupport
    SUBDIR_MODULES PromotedContentUI/PromotedContent iOSSupport/UIKit
    FLAGS ${pcui_flags})

add_framework(PromotedContentUI
    IOSSUPPORT
    PRIVATE
    CURRENT_VERSION
    VERSION A
    SOURCES
        ${PromotedContentUI_OBJECT}
    DEPENDENCIES
        UIKitCore
        system
        objc
        Foundation
        CoreFoundation
        CoreGraphics
)
set_target_properties(PromotedContentUI PROPERTIES LINKER_LANGUAGE C)
set_property(TARGET PromotedContentUI APPEND_STRING PROPERTY LINK_FLAGS
    " -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
target_link_libraries(PromotedContentUI PRIVATE "${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib" swiftFoundation swiftCoreGraphics)
add_dependencies(PromotedContentUI swiftFoundation swiftCoreGraphics)
if (TARGET swiftSwiftUI)
    target_link_libraries(PromotedContentUI PRIVATE "$<TARGET_FILE:swiftSwiftUI>")
    add_dependencies(PromotedContentUI swiftSwiftUI)
    target_link_options(PromotedContentUI PRIVATE "$<TARGET_PROPERTY:swiftSwiftUI,INTERFACE_LINK_OPTIONS>")
endif()
