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
reexport(UIKit PrintKitUI ${CMAKE_BINARY_DIR}/src/private-frameworks/PrintKitUI/PrintKitUI)
reexport(UIKit ShareSheet ${CMAKE_BINARY_DIR}/src/private-frameworks/ShareSheet/ShareSheet)
reexport(UIKit DocumentManager ${CMAKE_BINARY_DIR}/src/private-frameworks/DocumentManager/DocumentManager)
