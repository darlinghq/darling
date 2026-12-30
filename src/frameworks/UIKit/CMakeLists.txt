project(UIKit)

remove_sdk_framework(UIKit)
generate_sdk_framework(UIKit VERSION A HEADER "include/UIKit")

# UIKit exists only for 64-bit processes, so no 32-bit slice is built.
set(DARLING_LIB_64BIT_ONLY TRUE)

# UIKit is the public umbrella of a Mac Catalyst process: the headers are
# UIKit's, while the classes and functions are implemented in the private
# UIKitCore framework, which UIKit re-exports.
add_framework(UIKit
    IOSSUPPORT
    CURRENT_VERSION
    VERSION A
    RESOURCES
        Info.plist Info.plist
    SOURCES
        src/UIKit.c
    DEPENDENCIES
        system
)
# Nothing below applies without the library: UIKitCore and the others it re-exports are not added then.
darling_return_if_skipped(UIKit)

reexport(UIKit UIKitCore ${CMAKE_BINARY_DIR}/src/private-frameworks/UIKitCore/UIKitCore)

# The library Swift code links for `import UIKit`: the Swift API itself is in UIKitCore.
set(DYLIB_INSTALL_NAME "/System/iOSSupport/usr/lib/swift/libswiftUIKit.dylib")
add_darling_library(swiftUIKit SHARED swift/libswiftUIKit.S)
target_link_libraries(swiftUIKit system)
set_target_properties(swiftUIKit PROPERTIES LINKER_LANGUAGE C OUTPUT_NAME "swiftUIKit")
reexport(swiftUIKit UIKit ${CMAKE_CURRENT_BINARY_DIR}/UIKit)
# UIKit re-exports UIKitCore by install name, which the linker has to find in the build tree.
set_property(TARGET swiftUIKit APPEND_STRING PROPERTY LINK_FLAGS
    " -Wl,-dylib_file,/System/iOSSupport/System/Library/PrivateFrameworks/UIKitCore.framework/Versions/A/UIKitCore:${CMAKE_BINARY_DIR}/src/private-frameworks/UIKitCore/UIKitCore")
install(TARGETS swiftUIKit DESTINATION libexec/darling/System/iOSSupport/usr/lib/swift)
reexport(UIKit PrintKitUI ${CMAKE_BINARY_DIR}/src/private-frameworks/PrintKitUI/PrintKitUI)
set_property(TARGET swiftUIKit APPEND_STRING PROPERTY LINK_FLAGS
    " -Wl,-dylib_file,/System/iOSSupport/System/Library/PrivateFrameworks/PrintKitUI.framework/Versions/A/PrintKitUI:${CMAKE_BINARY_DIR}/src/private-frameworks/PrintKitUI/PrintKitUI")
reexport(UIKit ShareSheet ${CMAKE_BINARY_DIR}/src/private-frameworks/ShareSheet/ShareSheet)
reexport(UIKit DocumentManager ${CMAKE_BINARY_DIR}/src/private-frameworks/DocumentManager/DocumentManager)
set_property(TARGET swiftUIKit APPEND_STRING PROPERTY LINK_FLAGS
    " -Wl,-dylib_file,/System/iOSSupport/System/Library/PrivateFrameworks/ShareSheet.framework/Versions/A/ShareSheet:${CMAKE_BINARY_DIR}/src/private-frameworks/ShareSheet/ShareSheet -Wl,-dylib_file,/System/iOSSupport/System/Library/PrivateFrameworks/DocumentManager.framework/Versions/A/DocumentManager:${CMAKE_BINARY_DIR}/src/private-frameworks/DocumentManager/DocumentManager")
