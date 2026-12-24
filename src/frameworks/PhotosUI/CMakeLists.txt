project(PhotosUI)

remove_sdk_framework(PhotosUI IOSSUPPORT)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

generate_sdk_framework(PhotosUI IOSSUPPORT
    VERSION A
    HEADER "include/PhotosUI"
)

# The framework exists only for 64-bit processes, so no 32-bit slice is built.
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(PhotosUI
    IOSSUPPORT
    CURRENT_VERSION
    VERSION A

    SOURCES
        src/PhotosUI.m

    DEPENDENCIES
        UIKitCore
        system
        objc
        Foundation
)
target_include_directories(PhotosUI PRIVATE
    ${CMAKE_SOURCE_DIR}/src/frameworks/UIKit/include)
target_compile_options(PhotosUI PRIVATE -fobjc-arc)

# The library Swift code links for `import PhotosUI`.
set(DYLIB_INSTALL_NAME "/System/iOSSupport/usr/lib/swift/libswiftPhotosUI.dylib")
add_darling_library(swiftPhotosUI SHARED swift/libswiftPhotosUI.S)
target_link_libraries(swiftPhotosUI system)
set_target_properties(swiftPhotosUI PROPERTIES LINKER_LANGUAGE C OUTPUT_NAME "swiftPhotosUI")
reexport(swiftPhotosUI PhotosUI ${CMAKE_CURRENT_BINARY_DIR}/PhotosUI)
install(TARGETS swiftPhotosUI DESTINATION libexec/darling/System/iOSSupport/usr/lib/swift)
