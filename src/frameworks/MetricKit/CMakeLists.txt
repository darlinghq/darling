project(MetricKit)

remove_sdk_framework(MetricKit)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

generate_sdk_framework(MetricKit
    VERSION A
    HEADER "include/MetricKit"
)

# The framework exists only for 64-bit processes, so no 32-bit slice is built.
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(MetricKit
    CURRENT_VERSION
    VERSION A

    SOURCES
        src/MetricKit.m

    DEPENDENCIES
        system
        objc
        Foundation
)
target_compile_options(MetricKit PRIVATE -fobjc-arc)
