set(FRAMEWORK_VERSION "A")

generate_sdk_framework(Calculate
    VERSION ${FRAMEWORK_VERSION}
    HEADER "include/Calculate"
    PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(Calculate_NATIVE_SOURCES
    src/Calculate.c
    src/CalculateKeys.m
    src/CalculateResult.m
    src/CalculateTerm.m
    src/CalculateUnit.m
    src/CalculateUnitCollection.m
    src/CalculateCurrencyCache.m
)

if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT)
    set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_TOP_DIRECTORY}/src/external/swift/stdlib-modules")
    set(DARLING_SWIFT_RUNTIME_DIR "${DARLING_TOP_DIRECTORY}/src/external/swift")

    # One dylib holds the Swift and the Objective-C halves, as on macOS. The Swift runtime has no 32-bit slice, so
    # only the 64-bit slices are built here.
    add_darling_swift_library(Calculate
        PRIVATE_FRAMEWORK
        SOURCES
            src/Calculate.swift
        MODULES
            Foundation
            ObjectiveC
            Darwin
        FLAGS
            -Xcc -fmodule-map-file=${DARLING_TOP_DIRECTORY}/src/external/swift/overlays/shims/overlay-shims.modulemap
        NATIVE_SOURCES
            ${Calculate_NATIVE_SOURCES}
        # The implementations are written for ARC.
        NATIVE_FLAGS
            -fobjc-arc
        LIBRARIES
            Foundation
        LINK_FLAGS
            -Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift
    )
    target_include_directories(swiftCalculate PRIVATE include)
else ()
    add_framework(Calculate
        FAT
        CURRENT_VERSION
        PRIVATE
        VERSION ${FRAMEWORK_VERSION}

        SOURCES
            ${Calculate_NATIVE_SOURCES}

        DEPENDENCIES
            system
            objc
            Foundation
    )

    # The implementations are written for ARC.
    target_compile_options(Calculate PRIVATE -fobjc-arc)
    target_include_directories(Calculate PRIVATE include)
endif ()
