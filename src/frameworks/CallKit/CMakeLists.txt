project(CallKit)

remove_sdk_framework(CallKit)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

generate_sdk_framework(CallKit
    VERSION A
    HEADER "include/CallKit"
)

# The framework exists only for 64-bit processes, so no 32-bit slice is built.
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(CallKit
    CURRENT_VERSION
    VERSION A

    SOURCES
        src/CallKit.m

    DEPENDENCIES
        system
        objc
        Foundation
)
target_compile_options(CallKit PRIVATE -fobjc-arc)

# The library Swift code built for older releases links for `import CallKit`.
set(DYLIB_INSTALL_NAME "/usr/lib/swift/libswiftCallKit.dylib")
add_darling_library(swiftCallKit SHARED libswiftCallKit.S)
target_link_libraries(swiftCallKit system)
set_target_properties(swiftCallKit PROPERTIES LINKER_LANGUAGE C OUTPUT_NAME "swiftCallKit")
reexport(swiftCallKit CallKit ${CMAKE_CURRENT_BINARY_DIR}/CallKit)
install(TARGETS swiftCallKit DESTINATION libexec/darling/usr/lib/swift)
unset(DYLIB_INSTALL_NAME)
