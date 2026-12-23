project(DarlingScanner)

# The host's SANE scanners for ImageCaptureCore and Carbon's ImageCapture: one private library, so that a process
# using both has one queue and one table of open devices. It stands where macOS has its Image Capture daemon.
include(darling_lib)

set(DYLIB_INSTALL_NAME "/usr/lib/darling/libDarlingScanner.dylib")
set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

add_darling_library(DarlingScanner SHARED
    ICScannerBackend.m
    SANEScanner.m
    ScannerImage.m
)
make_fat(DarlingScanner)
target_include_directories(DarlingScanner PRIVATE
    ${CMAKE_SOURCE_DIR}/src/startup/mldr/elfcalls
    ${CMAKE_SOURCE_DIR}/src/startup/mldr/host-sane
)
target_link_libraries(DarlingScanner system objc CoreFoundation Foundation CoreGraphics ImageIO)

install(TARGETS DarlingScanner DESTINATION libexec/darling/usr/lib/darling)
