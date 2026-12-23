project(TWAIN)

# The TWAIN Data Source Manager of Mac OS X 10.2 and later (TWAIN specification 1.9) and the data source
# that drives the host's SANE scanners.
include(darling_bundle)

remove_sdk_framework(TWAIN)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(TWAIN
    VERSION ${FRAMEWORK_VERSION}
    HEADER "include/TWAIN"
)

add_framework(TWAIN
    FAT
    CURRENT_VERSION
    VERSION ${FRAMEWORK_VERSION}

    SOURCES
        src/DSM.m

    DEPENDENCIES
        system
        objc
        CoreFoundation
        CoreServices
        Foundation
        AppKit
)

add_darling_bundle(TWAIN_SANE_source "" SANE/SANEDataSource.m ../ScannerSupport/SANEScanner.m)
make_fat(TWAIN_SANE_source)
target_include_directories(TWAIN_SANE_source PRIVATE
    ${CMAKE_SOURCE_DIR}/src/startup/mldr/elfcalls
    ${CMAKE_SOURCE_DIR}/src/startup/mldr/host-sane
    ${CMAKE_CURRENT_SOURCE_DIR}/../ScannerSupport
)
target_link_libraries(TWAIN_SANE_source
    system
    objc
    CoreFoundation
    CoreServices
    Foundation
    AppKit
    # QuickDraw, for the PicHandle of native transfers (32-bit only, as on macOS)
    QD
    TWAIN
)
set_target_properties(TWAIN_SANE_source PROPERTIES OUTPUT_NAME "SANE" PREFIX "" SUFFIX "")
set(sane_source_contents "libexec/darling/Library/Image Capture/TWAIN Data Sources/SANE.ds/Contents")
install(TARGETS TWAIN_SANE_source DESTINATION "${sane_source_contents}/MacOS")
install(FILES SANE/Info.plist DESTINATION "${sane_source_contents}")
