project(Accessibility)

remove_sdk_framework(Accessibility)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(Accessibility
    VERSION ${FRAMEWORK_VERSION}
    HEADER "include/Accessibility"
)

# Separate slices: the Swift object exists for the 64-bit ones only.
add_separated_framework(Accessibility
    CURRENT_VERSION
    VERSION ${FRAMEWORK_VERSION}

    SOURCES
        src/AXCustomContent.m
        src/AXChart.m
        src/AXRequest.m
        src/AXSettings.m

    DEPENDENCIES
        system
        objc
        Foundation
)
target_include_directories(Accessibility_obj PRIVATE include)


if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT)
    set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
    add_darling_swift_object(Accessibility
        SOURCES src/AccessibilityAttributes.swift src/AccessibilityCharts.swift src/AccessibilityNotification.swift
            src/AccessibilitySettings.swift
        MODULES Foundation
        FLAGS -enable-library-evolution -module-link-name Accessibility -import-underlying-module)
    list(GET DARLING_ARCHS_64BIT 0 first_arch)
    foreach (arch IN LISTS DARLING_ARCHS_64BIT)
        target_sources(Accessibility_${arch} PRIVATE ${Accessibility_OBJECT})
        # The slices share the object, and with Makefiles both would compile it at the same time.
        if (NOT arch STREQUAL first_arch)
            add_dependencies(Accessibility_${arch} Accessibility_${first_arch})
        endif()
        set_property(TARGET Accessibility_${arch} APPEND_STRING PROPERTY LINK_FLAGS
            " -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
        target_link_libraries(Accessibility_${arch} PRIVATE
            "${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib" swiftFoundation)
    endforeach()
endif()
