# Copyright (C) 2026 Lubos Dolezel

# Catalyst resolves the macOS path here too, so build the WK API directly.
project(WebKit_iOSSupport)

list(TRANSFORM webkit_modern_sources PREPEND "../")
list(TRANSFORM webkit_arc_sources PREPEND "../")
set_source_files_properties(${webkit_arc_sources} ../src/WKPreviewElementInfo.m
    PROPERTIES COMPILE_OPTIONS "-fobjc-arc")

set(runner_client_sources
    ../src/proxy/WKRClient.m
    ../src/proxy/WKRLegacyCoding.m
    ../src/proxy/WKRRemoteView.m
    ../src/proxy/WKRUIKitInput.m
    ../src/proxy/WKRWebViewBackend.m
    ../src/proxy/WKRWebViewValue.m
    ../RunnerProtocol/WKRChannel.c
    ../RunnerProtocol/WKRInputWire.c
    ../RunnerProtocol/WKRLegacyWire.c
    ../RunnerProtocol/WKRValue.c
    ../RunnerProtocol/WKRWire.c
)
set_source_files_properties(../src/proxy/WKRUIKitInput.m PROPERTIES COMPILE_OPTIONS "-fobjc-arc")

set(DARLING_LIB_64BIT_ONLY TRUE)
set(CMAKE_INSTALL_DEFAULT_COMPONENT_NAME gui)
add_framework(WebKit
    IOSSUPPORT
    CURRENT_VERSION
    VERSION A
    TARGET_NAME WebKit_iOSSupport
    LINK_FLAGS "-Wl,-unexported_symbol,_WKR*"
    SOURCES ${webkit_modern_sources} ${runner_client_sources} ../src/WKPreviewElementInfo.m
        ../src/WKBrowsingContextController.m
    DEPENDENCIES system objc CoreFoundation CoreGraphics Foundation CFNetwork QuartzCore UIKitCore
)

target_compile_definitions(WebKit_iOSSupport PRIVATE DARLING_WEBKIT_UIKIT=1)
target_include_directories(WebKit_iOSSupport BEFORE PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/../include"
    "${CMAKE_CURRENT_SOURCE_DIR}/../RunnerProtocol"
    "${CMAKE_CURRENT_SOURCE_DIR}/../src/proxy"
    "${CMAKE_SOURCE_DIR}/src/frameworks/UIKit/include")
reexport(WebKit_iOSSupport objc ${CMAKE_BINARY_DIR}/src/external/objc4/runtime/libobjc.A.dylib)
reexport(WebKit_iOSSupport WebKitLegacy_iOSSupport ${CMAKE_BINARY_DIR}/src/frameworks/WebKit/WebKitLegacy/WebKitLegacy)
# ld64 reads the re-exported library when something links this framework.
target_link_options(WebKit_iOSSupport INTERFACE
    "-Wl,-dylib_file,/System/iOSSupport/System/Library/PrivateFrameworks/WebKitLegacy.framework/Versions/A/WebKitLegacy:${CMAKE_BINARY_DIR}/src/frameworks/WebKit/WebKitLegacy/WebKitLegacy")
