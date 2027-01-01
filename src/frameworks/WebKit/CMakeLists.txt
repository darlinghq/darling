project(WebKit)

# This directory is built in two ways:
#  - without the webkit component, the stub is Darling's WebKit.framework, for every slice;
#  - with it, the real WebKit (src/external/WebKit/darling) is the framework, but it only builds
#    for the 64-bit slices. The stub is then built for the i386 slice alone, as the i386 slice of
#    the real framework binary: the real build joins it to its own slices with lipo, and the
#    stub installs nothing itself.
if (COMPONENT_webkit)
    set(WEBKIT_STUB_SLICE_ONLY TRUE)
    set(WEBKIT_STUB_TARGET WebKit_i386_stub)
else ()
    set(WEBKIT_STUB_SLICE_ONLY FALSE)
    set(WEBKIT_STUB_TARGET WebKit)
    remove_sdk_framework(WebKit)
endif ()

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "605.1.33")

set(FRAMEWORK_VERSION "A")

set(webkit_modern_sources
    src/WKMailMessages.m
    src/NSAttributedString.m
    src/WKBackForwardList.m
    src/WKBackForwardListItem.m
    src/WKContentRuleList.m
    src/WKContentRuleListStore.m
    src/WKError.m
    src/WKFindConfiguration.m
    src/WKDownload.m
    src/WKFrameInfo.m
    src/WKHTTPCookieStore.m
    src/WKNavigation.m
    src/WKNavigationAction.m
    src/WKNavigationResponse.m
    src/WKOpenPanelParameters.m
    src/WKPDFConfiguration.m
    src/WKPreferences.m
    src/WKWebpagePreferences.m
    src/WKProcessPool.m
    src/WKScriptMessage.m
    src/WKSecurityOrigin.m
    src/WKSnapshotConfiguration.m
    src/WKURLSchemeTaskImpl.m
    src/WKUserContentController.m
    src/WKUserScript.m
    src/WKWebsiteDataRecord.m
    src/WKWebsiteDataStore.m
    src/WKUnavailableWebViewBackend.m
    src/WKWebView.m
    src/WKWebExtensionMatchPattern.m
    src/WKWebExtension.m
    src/WKWebExtensionController.m
    src/WKWebExtensionContext.m
    src/WKWebExtensionValues.m
    src/WKWebViewConfiguration.m
    src/WKWindowFeatures.m
)
set(webkit_arc_sources
    src/WKMailMessages.m
    src/WKURLSchemeTaskImpl.m
    src/WKFrameInfo.m
    src/WKNavigationAction.m
    src/WKNavigationResponse.m
    src/WKOpenPanelParameters.m
    src/WKWindowFeatures.m
    src/WKDownload.m
    src/WKContentRuleListStore.m
    src/WKHTTPCookieStore.m
    src/WKNavigation.m
    src/WKPDFConfiguration.m
    src/WKPreferences.m
    src/WKScriptMessage.m
    src/WKSnapshotConfiguration.m
    src/WKUnavailableWebViewBackend.m
    src/WKUserContentController.m
    src/WKUserScript.m
    src/WKWebView.m
    src/WKWebExtensionMatchPattern.m
    src/WKWebExtension.m
    src/WKWebExtensionController.m
    src/WKWebExtensionContext.m
    src/WKWebExtensionValues.m
    src/WKWebViewConfiguration.m
    src/WKWebsiteDataStore.m
)

# UIKitCore is supplied by the GUI component. The twin has its own output directory.
if (COMPONENT_gui AND DARLING_ARCHS_64BIT)
    add_subdirectory(WebKitLegacy) # re-exported by the twin
    add_subdirectory(iOSSupport)
endif ()

if (WEBKIT_STUB_SLICE_ONLY AND NOT "i386" IN_LIST DARLING_ARCHS)
    return ()
endif ()

if (WEBKIT_STUB_SLICE_ONLY)
    set(WEBKIT_STUB_FRAMEWORK_ARGS NO_INSTALL TARGET_NAME ${WEBKIT_STUB_TARGET} VERSION ${FRAMEWORK_VERSION})
    set(DARLING_LIB_ARCHS i386)
else ()
    generate_sdk_framework(WebKit
        VERSION ${FRAMEWORK_VERSION}
        HEADER "include/WebKit"
    )
    set(WEBKIT_STUB_FRAMEWORK_ARGS FAT CURRENT_VERSION VERSION ${FRAMEWORK_VERSION})
endif ()

add_framework(WebKit
    ${WEBKIT_STUB_FRAMEWORK_ARGS}

    SOURCES
        ${webkit_modern_sources}
        src/WebKit.m
        src/WebPreferences.m
        src/WebViewConstants.m
        src/_WKActivatedElementInfo.m
        src/_WKApplicationManifest.m
        src/_WKAttachmentDisplayOptions.m
        src/_WKAttachment.m
        src/_WKAutomationSession.m
        src/_WKAutomationSessionConfiguration.m
        src/_WKContextMenuElementInfo.m
        src/_WKDownload.m
        src/_WKExperimentalFeature.m
        src/_WKFrameHandle.m
        src/_WKHitTestResult.m
        src/_WKLinkIconParameters.m
        src/_WKProcessPoolConfiguration.m
        src/_WKRemoteObjectInterface.m
        src/_WKRemoteObjectRegistry.m
        src/_WKRemoteWebInspectorViewController.m
        src/_WKSessionState.m
        src/_WKThumbnailView.m
        src/_WKUserContentExtensionStore.m
        src/_WKUserContentFilter.m
        src/_WKUserContentWorld.m
        src/_WKUserInitiatedAction.m
        src/_WKUserStyleSheet.m
        src/_WKVisitedLinkStore.m
        src/_WKWebsiteDataSize.m
        src/_WKWebsiteDataStore.m
        src/_WKWebsiteDataStoreConfiguration.m
        src/_WKWebsitePolicies.m
        src/DOMCore.m
        src/DOMStylesheets.m
        src/DOMCSS.m
        src/DOMEvents.m
        src/DOMHTML.m
        src/DOMRanges.m
        src/DOMTraversal.m
        src/DOMViews.m
        src/DOMXPath.m
        src/WebView.m
        src/WebArchive.m
        src/WebAppStringConstants.m
        src/WebBackForwardList.m
        src/WebDataSource.m
        src/WebDownload.m
        src/WebFrame.m
        src/WebFrameView.m
        src/WebHistory.m
        src/WebHistoryItem.m
        src/WebIconDatabase.m
        src/WebPolicyDelegate.m
        src/WebPrivateClasses.m
        src/WebEnginelessClasses.m
        src/WebResource.m
        src/WebScriptObject.m
        src/WKCustomProtocolLoader.m
        src/WKCustomProtocol.m
        src/WKNetworkSessionDelegate.m
        src/WKPDFPluginAccessibilityObject.m
        src/WKPDFPluginScrollbarLayer.m
        src/WKPDFLayerControllerDelegate.m
        src/WKAnimationDelegate.m
        src/WKPlaceholderModalWindow.m
        src/WKRemoteWebInspectorProxyObjCAdapter.m
        src/WKLayerHostView.m
        src/WKSwipeCancellationTracker.m
        src/WKUserDataWrapper.m
        src/WKSelectionHandlerWrapper.m
        src/WKMenuTarget.m
        src/WKWebInspectorProxyObjCAdapter.m
        src/WKPaymentAuthorizationViewControllerDelegate.m
        src/WKAccessibilitySettingsObserver.m
        src/WKWindowVisibilityObserver.m
        src/WKEditCommandObjC.m
        src/WKEditorUndoTargetObjC.m
        src/WKFlippedView.m
        src/WKResponderChainSink.m
        src/WKTextListTouchBarViewController.m
        src/WKTextTouchBarItemController.m
        src/WKAccessibilityWebPageObjectBase.m
        src/WKAccessibilityWebPageObject.m
        src/WKBrowsingContextController.m
        src/WKBrowsingContextGroup.m
        src/WKBrowsingContextHandle.m
        src/WKConnection.m
        src/WKDOMDocument.m
        src/WKDOMElement.m
        src/WKDOMNode.m
        src/WKDOMRange.m
        src/WKDOMText.m
        src/WKDOMTextIterator.m
        src/WKFullKeyboardAccessWatcher.m
        src/WKFullScreenWindowController.m
        src/WKAnimationController.m
        src/WKImmediateActionController.m
        src/WKInspectorViewController.m
        src/WKInspectorWKWebView.m
        src/WKNavigationData.m
        src/WKNSArray.m
        src/WKNSData.m
        src/WKNSDictionary.m
        src/WKNSError.m
        src/WKNSNumber.m
        src/WKNSString.m
        src/WKNSURL.m
        src/WKNSURLAuthenticationChallenge.m
        src/WKNSURLAuthenticationChallengeSender.m
        src/WKNSURLRequest.m
        src/WKObject.m
        src/WKObservablePageState.m
        src/WKPrintingView.m
        src/WKProcessGroup.m
        src/WKReloadFrameErrorRecoveryAttempter.m
        src/WKRemoteObject.m
        src/WKRemoteObjectEncoder.m
        src/WKRemoteObjectDecoder.m
        src/WKSharingServicePickerDelegate.m
        src/WKTextFinderMatch.m
        src/WKTextFinderClient.m
        src/WKTextInputView.m
        src/WKTextInputPanel.m
        src/WKTextInputWindowController.m
        src/WKTypeRefWrapper.m
        src/WKViewData.m
        src/WKView.m
        src/WKViewLayoutStrategy.m
        src/WKViewViewSizeLayoutStrategy.m
        src/WKViewFixedSizeLayoutStrategy.m
        src/WKViewDynamicSizeComputedFromViewScaleLayoutStrategy.m
        src/WKViewDynamicSizeComputedFromMinimumDocumentSizeLayoutStrategy.m
        src/WKWebProcessBundleParameters.m
        src/WKWebProcessPlugInController.m
        src/WKWebProcessPlugInBrowserContextController.m
        src/WKWebProcessPlugInFrame.m
        src/WKWebProcessPlugInHitTestResult.m
        src/WKWebProcessPlugInNodeHandle.m
        src/WKWebProcessPlugInPageGroup.m
        src/WKWebProcessPlugInRangeHandle.m
        src/WKWebProcessPlugInScriptWorld.m
        src/proxy/WKRClient.m
        src/proxy/WKRRemoteView.m
        src/proxy/WKRInput.m
        RunnerProtocol/WKRInputWire.c
        src/proxy/WKRLegacyCoding.m
        src/proxy/WKRLegacyDelegates.m
        src/proxy/WKRLegacyLoading.m
        src/proxy/WKRDownload.m
        RunnerProtocol/WKRCookies.m
        src/proxy/WKRWebViewBackend.m
        src/proxy/WKRWebViewValue.m
        RunnerProtocol/WKRLegacyWire.c
        src/proxy/WKRScript.m
        src/proxy/WKRDOM.m
        src/HIWebView.m
        src/CarbonUtils.m
        RunnerProtocol/WKRChannel.c
        RunnerProtocol/WKRWire.c
        RunnerProtocol/WKRValue.c

    DEPENDENCIES
        system
        objc
        CoreFoundation
        CoreGraphics
        Foundation
        CFNetwork
        AppKit
        Carbon
)
unset(DARLING_LIB_ARCHS)

# macOS's WebKit re-exports libobjc (and WebKitLegacy), so a binary linked only against WebKit binds
# _OBJC_EHTYPE_id and the other libobjc symbols through it (WebKitLegacy has no library here to
# re-export). The stub is the framework binary of the slices it builds.
reexport(${WEBKIT_STUB_TARGET} objc ${CMAKE_BINARY_DIR}/src/external/objc4/runtime/libobjc.A.dylib)

# The SDK's WebKit headers belong to the real WebKit (src/external/WebKit), which does not carry
# the stub's private _WK* headers. Let <WebKit/...> resolve to the stub's own headers first when
# the stub is what is being built.
set(WEBKIT_STUB_INCLUDE "${CMAKE_CURRENT_BINARY_DIR}/stub-include")
file(MAKE_DIRECTORY "${WEBKIT_STUB_INCLUDE}")
file(CREATE_LINK "${CMAKE_CURRENT_SOURCE_DIR}/include/WebKit" "${WEBKIT_STUB_INCLUDE}/WebKit" SYMBOLIC)
target_include_directories(${WEBKIT_STUB_TARGET} BEFORE PRIVATE "${WEBKIT_STUB_INCLUDE}")

# The proxy of the slices the real WebKit is not built for: its views show pages that the WebKit
# runner (Runner/, 64-bit, only with the webkit component) renders. Without a runner installed the
# classes behave as the stub always did.
target_include_directories(${WEBKIT_STUB_TARGET} PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/RunnerProtocol"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/proxy")

# The web view classes are written with ARC in the 64-bit slices. Their 32-bit branches use manual
# reference counting.
darling_xarch_flags(webkit_arc ARCHS ${DARLING_ARCHS_64BIT} OPTIONS -fobjc-arc)
set_source_files_properties(${webkit_arc_sources} PROPERTIES COMPILE_FLAGS "${webkit_arc}")

# The ppc slice (opt-in, see cmake/darling_ppc.cmake): the proxy only, from a copy of this directory
# without the annotations GCC does not parse: the WebKit 1 API over the runner (which is 64-bit) --
# WebPreferences, WebView, WebFrame, data sources, history, policy, input, WebScriptObject and the
# DOM classes --, the HIWebView of Carbon applications, and the channel to the runner. The
# other classes of the stub (WKWebView is 10.10 and later) are not part of it. With the webkit
# component, the slice is merged into the stub's i386 file, which the real WebKit's build joins to
# its own slices.
if (DARLING_PPC)
	set(wk_ppc_mirror "${CMAKE_CURRENT_BINARY_DIR}/ppc-mirror/webkit")
	set(cocoa_ppc_cocotron "${CMAKE_BINARY_DIR}/src/external/cocotron/AppKit/ppc-mirror/cocotron")
	set(cocoa_ppc_mirrors "${CMAKE_BINARY_DIR}/src/external/cocotron")
	set(cf_ppc_mirror_dir "${CMAKE_BINARY_DIR}/src/external/corefoundation/ppc-mirror")
	set(fnd_ppc_mirror "${CMAKE_BINARY_DIR}/src/external/foundation/ppc-mirror/foundation")
	set(webkit_ppc_sources "")
	foreach (source IN ITEMS src/WebKit.m src/WebPreferences.m src/WebViewConstants.m src/WebView.m src/WebFrame.m src/HIWebView.m src/CarbonUtils.m
			src/WebDataSource.m src/WebBackForwardList.m src/WebHistoryItem.m src/WebResource.m src/WebPolicyDelegate.m
			src/WebArchive.m src/WebDownload.m src/WebIconDatabase.m src/WebFrameView.m
			src/WebScriptObject.m src/DOMCore.m src/DOMStylesheets.m src/DOMCSS.m src/DOMEvents.m
			src/DOMHTML.m src/DOMRanges.m src/DOMTraversal.m src/DOMViews.m src/DOMXPath.m src/proxy/WKRDOM.m
			src/proxy/WKRClient.m src/proxy/WKRRemoteView.m src/proxy/WKRLegacyCoding.m src/proxy/WKRLegacyDelegates.m
			src/proxy/WKRInput.m src/proxy/WKRScript.m src/proxy/WKRLegacyLoading.m src/proxy/WKRDownload.m
			RunnerProtocol/WKRCookies.m
			RunnerProtocol/WKRChannel.c RunnerProtocol/WKRWire.c RunnerProtocol/WKRLegacyWire.c RunnerProtocol/WKRInputWire.c
			RunnerProtocol/WKRValue.c)
		list(APPEND webkit_ppc_sources "${wk_ppc_mirror}/${source}")
	endforeach ()
	darling_ppc_mirror(webkit_ppc_mirror_target "${CMAKE_CURRENT_SOURCE_DIR}" "${wk_ppc_mirror}"
		BYPRODUCTS ${webkit_ppc_sources})
	darling_ppc_library(WebKit
		SOURCES ${webkit_ppc_sources}
		COMPILE_DEPENDS "${wk_ppc_mirror}.stamp" "${cocoa_ppc_cocotron}.stamp" "${cf_ppc_mirror_dir}/corefoundation.stamp"
			"${fnd_ppc_mirror}.stamp"
		DEFINITIONS -DDEPLOYMENT_TARGET_MACOSX=1 -D__CONSTANT_CFSTRINGS__=1 -D__CONSTANT_STRINGS__=1
			-DOBJC_OLD_DISPATCH_PROTOTYPES=1
		INCLUDE_DIRECTORIES
			"${wk_ppc_mirror}/include" "${wk_ppc_mirror}/src" "${wk_ppc_mirror}/src/proxy" "${wk_ppc_mirror}/RunnerProtocol"
			"${cocoa_ppc_cocotron}/Cocoa/include" "${cocoa_ppc_cocotron}/AppKit/include"
			"${CMAKE_BINARY_DIR}/src/private-frameworks/UIFoundation/ppc-mirror/uifoundation/include"
			"${cocoa_ppc_mirrors}/QuartzCore/ppc-mirror/quartzcore/include"
			"${cocoa_ppc_mirrors}/AppKit/ppc-mirror/coreimage-include" "${cocoa_ppc_mirrors}/AppKit/ppc-mirror/corevideo-include"
			"${cocoa_ppc_mirrors}/CoreData/ppc-mirror/coredata/include" "${cocoa_ppc_mirrors}/CoreText/ppc-mirror/coretext/include"
			"${cocoa_ppc_mirrors}/CoreGraphics/ppc-mirror/coregraphics/include"
			"${cocoa_ppc_mirrors}/Onyx2D/ppc-mirror/onyx2d/include"
			"${cf_ppc_mirror_dir}/corefoundation" "${cf_ppc_mirror_dir}/corefoundation/include"
			"${fnd_ppc_mirror}/include" "${fnd_ppc_mirror}/include/Foundation"
		COMPILE_OPTIONS
			-fnext-runtime -fobjc-exceptions -fconstant-cfstrings
		OUTPUT_NAME WebKit
		INSTALL_NAME /System/Library/Frameworks/WebKit.framework/Versions/A/WebKit
		COMPATIBILITY_VERSION ${DYLIB_COMPAT_VERSION}
		CURRENT_VERSION ${DYLIB_CURRENT_VERSION}
		LIBRARIES system objc Foundation CoreFoundation CoreGraphics AppKit HIToolbox
		# the proxy's internal functions (WKRChannel*, WKRWrite*, ...) are not WebKit's API
		LINK_OPTIONS -unexported_symbol "_WKR*"
		STATIC_LIBGCC)
	add_dependencies(WebKit_ppc webkit_ppc_mirror_target AppKit_ppc cf_ppc_mirror foundation_ppc_mirror_target)
	darling_ppc_merge(${WEBKIT_STUB_TARGET} WebKit)
endif ()
