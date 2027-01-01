# Copyright (C) 2026 Lubos Dolezel

# The legacy WebKit API of Mac Catalyst, which the iOSSupport WebKit.framework re-exports, as on macOS.
# It has the classes of the macOS stub that need no AppKit; there is no engine behind them.
project(WebKitLegacy_iOSSupport)

set(legacy_sources
    ../src/WebPreferences.m
    ../src/WebViewConstants.m
    ../src/WebAppStringConstants.m
    ../src/WebEnginelessClasses.m
    ../src/WebFrame.m
    ../src/WebDataSource.m
    ../src/WebResource.m
    ../src/WebArchive.m
    ../src/WebHistory.m
    ../src/WebHistoryItem.m
    ../src/WebBackForwardList.m
    ../src/WebDownload.m
    ../src/WebPolicyDelegate.m
    ../src/WebScriptObject.m
    ../src/DOMCore.m
    ../src/DOMStylesheets.m
    ../src/DOMCSS.m
    ../src/DOMEvents.m
    ../src/DOMHTML.m
    ../src/DOMRanges.m
    ../src/DOMTraversal.m
    ../src/DOMViews.m
    ../src/DOMXPath.m
    src/WebView.m
    src/WebFrameView.m
    src/WebPolicyDecisionListener.m
    src/NoEngine.m
)

set(DARLING_LIB_64BIT_ONLY TRUE)
set(CMAKE_INSTALL_DEFAULT_COMPONENT_NAME gui)
set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "605.1.33")
add_framework(WebKitLegacy
    PRIVATE
    IOSSUPPORT
    CURRENT_VERSION
    VERSION A
    TARGET_NAME WebKitLegacy_iOSSupport
    LINK_FLAGS "-Wl,-unexported_symbol,_WKR* -Wl,-unexported_symbol,__WKMenuItemIdentifier* -Wl,-unexported_symbol,_WebURL*PboardType -Wl,-unexported_symbol,_OBJC_*Private* -Wl,-unexported_symbol,_OBJC_*WebProxyRepresentation"
    SOURCES ${legacy_sources}
    DEPENDENCIES system objc CoreFoundation Foundation CFNetwork
)

target_compile_definitions(WebKitLegacy_iOSSupport PRIVATE DARLING_WEBKIT_LEGACY_UIKIT=1)
# include/ has the headers that differ from the macOS ones.
target_include_directories(WebKitLegacy_iOSSupport BEFORE PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
    "${CMAKE_CURRENT_SOURCE_DIR}/../include"
    "${CMAKE_CURRENT_SOURCE_DIR}/../src"
    "${CMAKE_CURRENT_SOURCE_DIR}/../src/proxy"
    "${CMAKE_CURRENT_SOURCE_DIR}/../RunnerProtocol")
reexport(WebKitLegacy_iOSSupport objc ${CMAKE_BINARY_DIR}/src/external/objc4/runtime/libobjc.A.dylib)
