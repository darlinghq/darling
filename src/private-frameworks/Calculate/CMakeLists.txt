set(FRAMEWORK_VERSION "A")

generate_sdk_framework(Calculate
    VERSION ${FRAMEWORK_VERSION}
    HEADER "include/Calculate"
    PRIVATE
)

add_framework(Calculate
    FAT
    CURRENT_VERSION
    PRIVATE
    VERSION ${FRAMEWORK_VERSION}

    SOURCES
        src/Calculate.c
        src/CalculateKeys.m
        src/CalculateResult.m
        src/CalculateTerm.m
        src/CalculateUnit.m
        src/CalculateUnitCollection.m
        src/CalculateCurrencyCache.m

    DEPENDENCIES
        system
        objc
        Foundation
)

# The implementations are written for ARC.
target_compile_options(Calculate PRIVATE -fobjc-arc)
target_include_directories(Calculate PRIVATE include)
