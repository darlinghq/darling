project(SafariServices)

remove_sdk_framework(SafariServices)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(SafariServices
    VERSION ${FRAMEWORK_VERSION}
    HEADER "include/SafariServices"
    MODULE_MAP "module.modulemap"
)

add_framework(SafariServices
    FAT
    CURRENT_VERSION
    VERSION ${FRAMEWORK_VERSION}

    SOURCES
        src/SFUniversalLink.m

    DEPENDENCIES
        system
        objc
        Foundation
)

# The Mac Catalyst framework of the same name: the classes that exist only on UIKit, over this framework.
add_subdirectory(iOSSupport)
