project(WebKitRunner)

# The WebKit runner (see RunnerProtocol/WKRProtocol.h): a 64-bit helper of WebKit.framework that
# hosts web views of the real WebKit for the framework's proxy slices (i386, ppc), which the real
# WebKit is not built for. It links the real WebKit, so it only exists with the webkit component,
# and is built after it (src/CMakeLists.txt adds this directory after external/WebKit/darling).

add_darling_executable(WebKitRunner
    WKRRunnerMain.m
    WKRHostedView.m
    WKRHostedView+Input.m
    WKRHostedView+Legacy.m
    WKRHostedView+Modern.m
    WKRHostedView+Script.m
    WKREventSynthesis.m
    WKRRunnerDOM.m
    WKRRunnerDownload.m
    WKRHandleTable.m
    ../src/proxy/WKRLegacyCoding.m
    ../src/proxy/WKRWebViewValue.m
    ../RunnerProtocol/WKRCookies.m
    ../RunnerProtocol/WKRInputWire.c
    ../RunnerProtocol/WKRLegacyWire.c
    ../RunnerProtocol/WKRChannel.c
    ../RunnerProtocol/WKRWire.c
    ../RunnerProtocol/WKRValue.c
)
target_include_directories(WebKitRunner PRIVATE ../RunnerProtocol ../src/proxy)
set_source_files_properties(WKRRunnerMain.m WKRHostedView.m WKRHostedView+Input.m WKRHostedView+Legacy.m
    WKRHostedView+Modern.m WKRHostedView+Script.m WKREventSynthesis.m WKRHandleTable.m WKRRunnerDOM.m WKRRunnerDownload.m
    ../src/proxy/WKRLegacyCoding.m ../src/proxy/WKRWebViewValue.m
    PROPERTIES COMPILE_FLAGS "-fobjc-arc")
target_link_libraries(WebKitRunner objc CoreFoundation CoreGraphics Foundation AppKit WebKit)

install(TARGETS WebKitRunner
    DESTINATION libexec/darling/System/Library/Frameworks/WebKit.framework/Versions/A/Helpers)
