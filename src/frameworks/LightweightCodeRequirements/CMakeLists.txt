project(LightweightCodeRequirements)

if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND COMPONENT_system)
    set(DYLIB_COMPAT_VERSION "1.0.0")
    set(DYLIB_CURRENT_VERSION "1.0.0")
    set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_TOP_DIRECTORY}/src/external/swift/stdlib-modules")
    set(DARLING_SWIFT_RUNTIME_DIR "${DARLING_TOP_DIRECTORY}/src/external/swift")

    add_darling_swift_library(LightweightCodeRequirements
        FRAMEWORK
        SOURCES src/LaunchCodeRequirement.swift
        MODULES Foundation ObjectiveC
        LIBRARIES Security
        LINK_FLAGS "\"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\""
    )
endif()
