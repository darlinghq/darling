# The Mac Catalyst StoreKit: the same classes, plus those that exist only on UIKit. A Mac Catalyst process looks in
# /System/iOSSupport first, so this framework is complete on its own (see darling_iossupport_twin).
set(DARLING_LIB_64BIT_ONLY TRUE)
if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT)
    set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
    add_darling_swift_object(StoreKit
        SOURCES "${PROJECT_SOURCE_DIR}/src/StoreKitSwift.swift"
        MODULES Foundation
        MODULE_SUBDIR iOSSupport
        FLAGS -F "${DARLING_SWIFT_SDK}/System/iOSSupport/System/Library/Frameworks"
            -enable-library-evolution -define-availability "SwiftStdlib 5.7:macOS 13.0")
    set(storekit_twin_swift ${StoreKit_OBJECT})
endif()

set(storekit_twin_objc)
foreach (source IN LISTS STOREKIT_OBJC_SOURCES)
    list(APPEND storekit_twin_objc "${PROJECT_SOURCE_DIR}/${source}")
endforeach()

add_framework(StoreKit
    IOSSUPPORT
    TARGET_NAME StoreKit_iOSSupport
    CURRENT_VERSION
    VERSION A
    SOURCES
        ${storekit_twin_objc}
        SKOverlay.m
        ${storekit_twin_swift}
    DEPENDENCIES
        UIKitCore
        system
        objc
        Foundation
)
target_include_directories(StoreKit_iOSSupport PRIVATE
    ${PROJECT_SOURCE_DIR}/include
    ${CMAKE_SOURCE_DIR}/src/frameworks/UIKit/include)
set_source_files_properties(SKOverlay.m PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT)
    set_property(TARGET StoreKit_iOSSupport APPEND_STRING PROPERTY LINK_FLAGS
        " -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
    target_link_libraries(StoreKit_iOSSupport PRIVATE
        "${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib" swiftFoundation)
    add_dependencies(StoreKit_iOSSupport swiftFoundation)
endif()
