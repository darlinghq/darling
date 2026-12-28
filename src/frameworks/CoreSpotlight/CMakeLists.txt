project(CoreSpotlight)

remove_sdk_framework(CoreSpotlight)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "2400.18.255")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(CoreSpotlight
    VERSION ${FRAMEWORK_VERSION}
    HEADER "include/CoreSpotlight"
    MODULE_MAP "module.modulemap"
)

add_framework(CoreSpotlight
    FAT
    CURRENT_VERSION
    VERSION ${FRAMEWORK_VERSION}

    SOURCES
        src/CSPrivateSearchableIndex.m
        src/CSUnhousedSearchableIndex.m
        src/CSPrivateSearchQuery.m
        src/CSUnhousedSearchQuery.m
        src/CSConstants.m
        src/CSCustomAttributeKey.m
        src/CSLocalizedString.m
        src/CSPerson.m
        src/CSSearchableItemAttributeSet.m
        src/CSSearchableItem.m
        src/CSSearchableIndex.m
        src/CSSearchQuery.m
        src/CSSuggestion.m
        src/CSSuggestionToken.m
        src/CSUserQuery.m
        src/CSUserQueryContext.m

    DEPENDENCIES
        system
        objc
        Foundation
        UniformTypeIdentifiers
)

target_include_directories(CoreSpotlight PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
