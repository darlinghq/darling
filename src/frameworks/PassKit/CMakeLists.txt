project(PassKit)

remove_sdk_framework(PassKit IOSSUPPORT)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

generate_sdk_framework(PassKit IOSSUPPORT
    VERSION A
    HEADER "include/PassKit"
)

# The framework exists only for 64-bit processes, so no 32-bit slice is built.
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(PassKit
    IOSSUPPORT
    CURRENT_VERSION
    VERSION A

    SOURCES
        src/PassKit.m

    DEPENDENCIES
        UIKitCore
        system
        objc
        Foundation
)
target_include_directories(PassKit PRIVATE
    ${CMAKE_SOURCE_DIR}/src/frameworks/UIKit/include)
target_compile_options(PassKit PRIVATE -fobjc-arc)
reexport(PassKit PassKitCore ${CMAKE_BINARY_DIR}/src/private-frameworks/PassKitCore/PassKitCore)

# The library Swift code built for older releases links for `import PassKit`.
set(DYLIB_INSTALL_NAME "/usr/lib/swift/libswiftPassKit.dylib")
add_darling_library(swiftPassKit SHARED libswiftPassKit.S)
target_link_libraries(swiftPassKit system)
set_target_properties(swiftPassKit PROPERTIES LINKER_LANGUAGE C OUTPUT_NAME "swiftPassKit")
reexport(swiftPassKit PassKit ${CMAKE_CURRENT_BINARY_DIR}/PassKit)
# PassKit re-exports PassKitCore by install name, which the linker has to find in the build tree.
set_property(TARGET swiftPassKit APPEND_STRING PROPERTY LINK_FLAGS
	" -Wl,-dylib_file,/System/Library/PrivateFrameworks/PassKitCore.framework/Versions/A/PassKitCore:${CMAKE_BINARY_DIR}/src/private-frameworks/PassKitCore/PassKitCore")
install(TARGETS swiftPassKit DESTINATION libexec/darling/usr/lib/swift)
unset(DYLIB_INSTALL_NAME)
