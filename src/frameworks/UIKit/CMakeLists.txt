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
    SOURCES
        src/UIKit.c
    DEPENDENCIES
        system
)

reexport(UIKit UIKitCore ${CMAKE_BINARY_DIR}/src/private-frameworks/UIKitCore/UIKitCore)

# The library Swift code links for `import UIKit`: the Swift API itself is in UIKitCore.
set(DYLIB_INSTALL_NAME "/System/iOSSupport/usr/lib/swift/libswiftUIKit.dylib")
add_darling_library(swiftUIKit SHARED swift/libswiftUIKit.S)
target_link_libraries(swiftUIKit system)
set_target_properties(swiftUIKit PROPERTIES LINKER_LANGUAGE C OUTPUT_NAME "swiftUIKit")
reexport(swiftUIKit UIKit ${CMAKE_CURRENT_BINARY_DIR}/UIKit)
install(TARGETS swiftUIKit DESTINATION libexec/darling/System/iOSSupport/usr/lib/swift)
