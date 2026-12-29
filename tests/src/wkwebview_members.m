// Copyright (C) 2026 Lubos Dolezel

#import <Foundation/Foundation.h>
#import <WebKit/WKDownloadDelegate.h>
#import <WebKit/WKHTTPCookieStore.h>
#import <WebKit/WKScriptMessageHandlerWithReply.h>
#import <WebKit/WKURLSchemeTask.h>
#import <WebKit/WKWebExtensionControllerDelegate.h>
#import <WebKit/WKWebExtensionTab.h>
#import <WebKit/WKWebExtensionWindow.h>
#import <WebKit/WKWebView.h>
#ifdef DARLING_WEBKIT_UIKIT
#import <WebKit/WKPreviewActionItem.h>
#endif
#import <objc/runtime.h>
#include <stdio.h>
#include <string.h>

struct ExpectedType {
	const char *name;
	const char *superclass;
	const char *selectors;
};

static const struct ExpectedType sharedClasses[] = {
	{ "NSAttributedString", "NSObject",
		"+loadFromHTMLWithData:options:completionHandler: +loadFromHTMLWithFileURL:options:completionHandler: "
		"+loadFromHTMLWithRequest:options:completionHandler: +loadFromHTMLWithString:options:completionHandler:" },
	{ "WKBackForwardList", "NSObject",
		"-backItem -backList -currentItem -forwardItem -forwardList -itemAtIndex:" },
	{ "WKBackForwardListItem", "NSObject",
		"-URL -initialURL -title" },
	{ "WKContentRuleList", "NSObject",
		"-identifier" },
	{ "WKContentRuleListStore", "NSObject",
		"+defaultStore +storeWithURL: "
		"-compileContentRuleListForIdentifier:encodedContentRuleList:completionHandler: "
		"-getAvailableContentRuleListIdentifiers: -lookUpContentRuleListForIdentifier:completionHandler: "
		"-removeContentRuleListForIdentifier:completionHandler:" },
	{ "WKContentWorld", "NSObject",
		"+defaultClientWorld +pageWorld +worldWithName: -name" },
	{ "WKDownload", "NSObject",
		"-cancel: -delegate -isUserInitiated -originalRequest -originatingFrame -setDelegate: -webView" },
	{ "WKFindConfiguration", "NSObject",
		"-backwards -caseSensitive -setBackwards: -setCaseSensitive: -setWraps: -wraps" },
	{ "WKFindResult", "NSObject",
		"-matchFound" },
	{ "WKFrameInfo", "NSObject",
		"-isMainFrame -request -securityOrigin -webView" },
	{ "WKHTTPCookieStore", "NSObject",
		"-addObserver: -deleteCookie:completionHandler: -getAllCookies: -getCookiePolicy: -removeObserver: "
		"-setCookie:completionHandler: -setCookiePolicy:completionHandler: -setCookies:completionHandler:" },
	{ "WKNavigation", "NSObject",
		"" },
	{ "WKNavigationAction", "NSObject",
		"-buttonNumber -isContentRuleListRedirect -modifierFlags -navigationType -request -shouldPerformDownload "
		"-sourceFrame -targetFrame" },
	{ "WKNavigationResponse", "NSObject",
		"-canShowMIMEType -isForMainFrame -response" },
	{ "WKOpenPanelParameters", "NSObject",
		"-allowsDirectories -allowsMultipleSelection" },
	{ "WKPDFConfiguration", "NSObject",
		"-allowTransparentBackground -rect -setAllowTransparentBackground: -setRect:" },
	{ "WKPreferences", "NSObject",
		"-inactiveSchedulingPolicy -isElementFullscreenEnabled -isFraudulentWebsiteWarningEnabled "
		"-isSiteSpecificQuirksModeEnabled -isTextInteractionEnabled -javaScriptCanOpenWindowsAutomatically "
		"-javaScriptEnabled -minimumFontSize -setElementFullscreenEnabled: -setFraudulentWebsiteWarningEnabled: "
		"-setInactiveSchedulingPolicy: -setJavaScriptCanOpenWindowsAutomatically: -setJavaScriptEnabled: "
		"-setMinimumFontSize: -setShouldPrintBackgrounds: -setSiteSpecificQuirksModeEnabled: "
		"-setTextInteractionEnabled: -shouldPrintBackgrounds" },
	{ "WKProcessPool", "NSObject",
		"" },
	{ "WKScriptMessage", "NSObject",
		"-body -frameInfo -name -webView -world" },
	{ "WKSecurityOrigin", "NSObject",
		"-host -port -protocol" },
	{ "WKSnapshotConfiguration", "NSObject",
		"-afterScreenUpdates -rect -setAfterScreenUpdates: -setRect: -setSnapshotWidth: -snapshotWidth" },
	{ "WKUserContentController", "NSObject",
		"-addContentRuleList: -addScriptMessageHandler:contentWorld:name: -addScriptMessageHandler:name: "
		"-addScriptMessageHandlerWithReply:contentWorld:name: -addUserScript: -removeAllContentRuleLists "
		"-removeAllScriptMessageHandlers -removeAllScriptMessageHandlersFromContentWorld: -removeAllUserScripts "
		"-removeContentRuleList: -removeScriptMessageHandlerForName: "
		"-removeScriptMessageHandlerForName:contentWorld: -userScripts" },
	{ "WKUserScript", "NSObject",
		"-initWithSource:injectionTime:forMainFrameOnly: "
		"-initWithSource:injectionTime:forMainFrameOnly:inContentWorld: -injectionTime -isForMainFrameOnly -source" },
	{ "WKWebExtension", "NSObject",
		"+extensionWithAppExtensionBundle:completionHandler: +extensionWithResourceBaseURL:completionHandler: "
		"-actionIconForSize: -allRequestedMatchPatterns -defaultLocale -displayActionLabel -displayDescription "
		"-displayName -displayShortName -displayVersion -errors -hasBackgroundContent -hasCommands "
		"-hasContentModificationRules -hasInjectedContent -hasOptionsPage -hasOverrideNewTabPage "
		"-hasPersistentBackgroundContent -iconForSize: -manifest -manifestVersion -optionalPermissionMatchPatterns "
		"-optionalPermissions -requestedPermissionMatchPatterns -requestedPermissions -supportsManifestVersion: "
		"-version" },
	{ "WKWebExtensionAction", "NSObject",
		"-associatedTab -badgeText -closePopup -hasUnreadBadgeText -iconForSize: -inspectionName -isEnabled -label "
		"-menuItems -popupWebView -presentsPopup -setHasUnreadBadgeText: -setInspectionName: -webExtensionContext" },
	{ "WKWebExtensionCommand", "NSObject",
		"-activationKey -identifier -menuItem -modifierFlags -setActivationKey: -setModifierFlags: -title "
		"-webExtensionContext" },
	{ "WKWebExtensionContext", "NSObject",
		"+contextForExtension: -actionForTab: -baseURL -clearUserGestureInTab: -commands "
		"-currentPermissionMatchPatterns -currentPermissions -deniedPermissionMatchPatterns -deniedPermissions "
		"-didActivateTab:previousActiveTab: -didChangeTabProperties:forTab: -didCloseTab:windowIsClosing: "
		"-didCloseWindow: -didDeselectTabs: -didFocusWindow: -didMoveTab:fromIndex:inWindow: -didOpenTab: "
		"-didOpenWindow: -didReplaceTab:withTab: -didSelectTabs: -errors -focusedWindow "
		"-grantedPermissionMatchPatterns -grantedPermissions -hasAccessToAllHosts -hasAccessToAllURLs "
		"-hasAccessToPrivateData -hasAccessToURL: -hasAccessToURL:inTab: -hasActiveUserGestureInTab: "
		"-hasContentModificationRules -hasInjectedContent -hasInjectedContentForURL: -hasPermission: "
		"-hasPermission:inTab: -hasRequestedOptionalAccessToAllHosts -initForExtension: -inspectionName "
		"-isInspectable -isLoaded -loadBackgroundContentWithCompletionHandler: -menuItemsForTab: -openTabs "
		"-openWindows -optionsPageURL -overrideNewTabPageURL -performActionForTab: -performCommand: "
		"-permissionStatusForMatchPattern: -permissionStatusForMatchPattern:inTab: -permissionStatusForPermission: "
		"-permissionStatusForPermission:inTab: -permissionStatusForURL: -permissionStatusForURL:inTab: "
		"-setBaseURL: -setDeniedPermissionMatchPatterns: -setDeniedPermissions: "
		"-setGrantedPermissionMatchPatterns: -setGrantedPermissions: -setHasAccessToPrivateData: "
		"-setHasRequestedOptionalAccessToAllHosts: -setInspectable: -setInspectionName: "
		"-setPermissionStatus:forMatchPattern: -setPermissionStatus:forMatchPattern:expirationDate: "
		"-setPermissionStatus:forPermission: -setPermissionStatus:forPermission:expirationDate: "
		"-setPermissionStatus:forURL: -setPermissionStatus:forURL:expirationDate: -setUniqueIdentifier: "
		"-setUnsupportedAPIs: -uniqueIdentifier -unsupportedAPIs -userGesturePerformedInTab: -webExtension "
		"-webExtensionController -webViewConfiguration" },
	{ "WKWebExtensionController", "NSObject",
		"+allExtensionDataTypes -configuration -delegate -didActivateTab:previousActiveTab: "
		"-didChangeTabProperties:forTab: -didCloseTab:windowIsClosing: -didCloseWindow: -didDeselectTabs: "
		"-didFocusWindow: -didMoveTab:fromIndex:inWindow: -didOpenTab: -didOpenWindow: -didReplaceTab:withTab: "
		"-didSelectTabs: -extensionContextForExtension: -extensionContextForURL: -extensionContexts -extensions "
		"-fetchDataRecordOfTypes:forExtensionContext:completionHandler: "
		"-fetchDataRecordsOfTypes:completionHandler: -init -initWithConfiguration: -loadExtensionContext:error: "
		"-removeDataOfTypes:fromDataRecords:completionHandler: -setDelegate: -unloadExtensionContext:error:" },
	{ "WKWebExtensionControllerConfiguration", "NSObject",
		"+configurationWithIdentifier: +defaultConfiguration +nonPersistentConfiguration -defaultWebsiteDataStore "
		"-identifier -isPersistent -setDefaultWebsiteDataStore: -setWebViewConfiguration: -webViewConfiguration" },
	{ "WKWebExtensionDataRecord", "NSObject",
		"-containedDataTypes -displayName -errors -sizeInBytesOfTypes: -totalSizeInBytes -uniqueIdentifier" },
	{ "WKWebExtensionMatchPattern", "NSObject",
		"+allHostsAndSchemesMatchPattern +allURLsMatchPattern +matchPatternWithScheme:host:path: "
		"+matchPatternWithString: +registerCustomURLScheme: -host -initWithScheme:host:path:error: "
		"-initWithString:error: -matchesAllHosts -matchesAllURLs -matchesPattern: -matchesPattern:options: "
		"-matchesURL: -matchesURL:options: -path -scheme -string" },
	{ "WKWebExtensionMessagePort", "NSObject",
		"-applicationIdentifier -disconnect -disconnectHandler -disconnectWithError: -isDisconnected "
		"-messageHandler -sendMessage:completionHandler: -setDisconnectHandler: -setMessageHandler:" },
	{ "WKWebExtensionTabConfiguration", "NSObject",
		"-index -parentTab -shouldAddToSelection -shouldBeActive -shouldBeMuted -shouldBePinned "
		"-shouldReaderModeBeActive -url -window" },
	{ "WKWebExtensionWindowConfiguration", "NSObject",
		"-frame -shouldBeFocused -shouldBePrivate -tabURLs -tabs -windowState -windowType" },
	{ "WKWebView", NULL,
		"+handlesURLScheme: -UIDelegate -URL -allowsBackForwardNavigationGestures -allowsLinkPreview "
		"-backForwardList -callAsyncJavaScript:arguments:inFrame:inContentWorld:completionHandler: "
		"-cameraCaptureState -canGoBack -canGoForward -certificateChain -closeAllMediaPresentations "
		"-closeAllMediaPresentationsWithCompletionHandler: -configuration "
		"-createPDFWithConfiguration:completionHandler: -createWebArchiveDataWithCompletionHandler: "
		"-customUserAgent -estimatedProgress -evaluateJavaScript:completionHandler: "
		"-evaluateJavaScript:inFrame:inContentWorld:completionHandler: -fetchDataOfTypes:completionHandler: "
		"-findString:withConfiguration:completionHandler: -fullscreenState -goBack -goBack: -goForward -goForward: "
		"-goToBackForwardListItem: -hasOnlySecureContent -initWithCoder: -initWithFrame:configuration: "
		"-interactionState -isBlockedByScreenTime -isInspectable -isLoading -isWritingToolsActive "
		"-loadData:MIMEType:characterEncodingName:baseURL: -loadFileRequest:allowingReadAccessToURL: "
		"-loadFileURL:allowingReadAccessToURL: -loadHTMLString:baseURL: -loadRequest: "
		"-loadSimulatedRequest:response:responseData: -loadSimulatedRequest:responseHTMLString: "
		"-loadSimulatedRequest:withResponse:responseData: -loadSimulatedRequest:withResponseHTMLString: "
		"-maximumViewportInset -mediaType -microphoneCaptureState -minimumViewportInset -navigationDelegate "
		"-obscuredContentInsets -pageZoom -pauseAllMediaPlayback: -pauseAllMediaPlaybackWithCompletionHandler: "
		"-reload -reload: -reloadFromOrigin -reloadFromOrigin: -requestMediaPlaybackState: "
		"-requestMediaPlaybackStateWithCompletionHandler: -restoreData:completionHandler: -resumeAllMediaPlayback: "
		"-resumeDownloadFromResumeData:completionHandler: -serverTrust "
		"-setAllMediaPlaybackSuspended:completionHandler: -setAllowsBackForwardNavigationGestures: "
		"-setAllowsLinkPreview: -setCameraCaptureState:completionHandler: -setCustomUserAgent: -setInspectable: "
		"-setInteractionState: -setMediaType: -setMicrophoneCaptureState:completionHandler: "
		"-setMinimumViewportInset:maximumViewportInset: -setNavigationDelegate: -setObscuredContentInsets: "
		"-setPageZoom: -setUIDelegate: -setUnderPageBackgroundColor: -startDownloadUsingRequest:completionHandler: "
		"-stopLoading -stopLoading: -suspendAllMediaPlayback: -takeSnapshotWithConfiguration:completionHandler: "
		"-themeColor -title -underPageBackgroundColor" },
	{ "WKWebViewConfiguration", "NSObject",
		"-allowsAirPlayForMediaPlayback -allowsInlinePredictions -applicationNameForUserAgent "
		"-defaultWebpagePreferences -limitsNavigationsToAppBoundDomains -mediaTypesRequiringUserActionForPlayback "
		"-preferences -processPool -setAllowsAirPlayForMediaPlayback: -setAllowsInlinePredictions: "
		"-setApplicationNameForUserAgent: -setDefaultWebpagePreferences: -setLimitsNavigationsToAppBoundDomains: "
		"-setMediaTypesRequiringUserActionForPlayback: -setPreferences: -setProcessPool: "
		"-setShowsSystemScreenTimeBlockingView: -setSupportsAdaptiveImageGlyph: "
		"-setSuppressesIncrementalRendering: -setURLSchemeHandler:forURLScheme: -setUpgradeKnownHostsToHTTPS: "
		"-setUserContentController: -setWebExtensionController: -setWebsiteDataStore: -setWritingToolsBehavior: "
		"-showsSystemScreenTimeBlockingView -supportsAdaptiveImageGlyph -suppressesIncrementalRendering "
		"-upgradeKnownHostsToHTTPS -urlSchemeHandlerForURLScheme: -userContentController -webExtensionController "
		"-websiteDataStore -writingToolsBehavior" },
	{ "WKWebpagePreferences", "NSObject",
		"-allowsContentJavaScript -isLockdownModeEnabled -preferredContentMode -preferredHTTPSNavigationPolicy "
		"-setAllowsContentJavaScript: -setLockdownModeEnabled: -setPreferredContentMode: "
		"-setPreferredHTTPSNavigationPolicy:" },
	{ "WKWebsiteDataRecord", "NSObject",
		"-dataTypes -displayName" },
	{ "WKWebsiteDataStore", "NSObject",
		"+allWebsiteDataTypes +dataStoreForIdentifier: +defaultDataStore +fetchAllDataStoreIdentifiers: "
		"+nonPersistentDataStore +removeDataStoreForIdentifier:completionHandler: "
		"-fetchDataOfTypes:completionHandler: -fetchDataRecordsOfTypes:completionHandler: -httpCookieStore "
		"-identifier -isPersistent -proxyConfigurations -removeDataOfTypes:forDataRecords:completionHandler: "
		"-removeDataOfTypes:modifiedSince:completionHandler: -restoreData:completionHandler: "
		"-setProxyConfigurations:" },
	{ "WKWindowFeatures", "NSObject",
		"-allowsResizing -height -menuBarVisibility -statusBarVisibility -toolbarsVisibility -width -x -y" },
};

static const struct ExpectedType platformClasses[] = {
#ifdef DARLING_WEBKIT_UIKIT
	{ "WKContextMenuElementInfo", "NSObject",
		"-linkURL" },
	{ "WKNavigation", "NSObject",
		"-effectiveContentMode" },
	{ "WKPreviewElementInfo", "NSObject",
		"-linkURL" },
	{ "WKWebExtensionAction", "NSObject",
		"-popupViewController" },
	{ "WKWebExtensionCommand", "NSObject",
		"-keyCommand" },
	{ "WKWebExtensionContext", "NSObject",
		"-performCommandForKeyCommand:" },
	{ "WKWebView", "UIView",
		"-findInteraction -isFindInteractionEnabled -scrollView -setFindInteractionEnabled:" },
	{ "WKWebViewConfiguration", "NSObject",
		"-allowsInlineMediaPlayback -allowsPictureInPictureMediaPlayback -dataDetectorTypes "
		"-ignoresViewportScaleLimits -mediaPlaybackAllowsAirPlay -mediaPlaybackRequiresUserAction "
		"-requiresUserActionForMediaPlayback -selectionGranularity -setAllowsInlineMediaPlayback: "
		"-setAllowsPictureInPictureMediaPlayback: -setDataDetectorTypes: -setIgnoresViewportScaleLimits: "
		"-setMediaPlaybackAllowsAirPlay: -setMediaPlaybackRequiresUserAction: "
		"-setRequiresUserActionForMediaPlayback: -setSelectionGranularity:" },
	{ "WKWebpagePreferences", "NSObject",
		"-securityRestrictionMode -setSecurityRestrictionMode:" },
#else
	{ "WKPreferences", "NSObject",
		"-javaEnabled -plugInsEnabled -setJavaEnabled: -setPlugInsEnabled: -setTabFocusesLinks: -tabFocusesLinks" },
	{ "WKWebExtensionAction", "NSObject",
		"-popupPopover" },
	{ "WKWebExtensionContext", "NSObject",
		"-commandForEvent: -performCommandForEvent:" },
	{ "WKWebView", "NSView",
		"-allowsMagnification -magnification -printOperationWithPrintInfo: -setAllowsMagnification: "
		"-setMagnification: -setMagnification:centeredAtPoint:" },
	{ "WKWebViewConfiguration", "NSObject",
		"-setUserInterfaceDirectionPolicy: -userInterfaceDirectionPolicy" },
#endif
};

static int failures;

static void checkClass(const struct ExpectedType *expected)
{
	Class cls = objc_getClass(expected->name);
	if (!cls) {
		printf("FAIL: missing class %s\n", expected->name);
		failures++;
		return;
	}
	if (expected->superclass && class_getSuperclass(cls) != objc_getClass(expected->superclass)) {
		printf("FAIL: superclass of %s is %s, expected %s\n", expected->name,
		       class_getName(class_getSuperclass(cls)), expected->superclass);
		failures++;
	}
	for (const char *entry = expected->selectors; *entry; ) {
		size_t length = strcspn(entry, " ");
		NSString *name = [[NSString alloc] initWithBytes:entry + 1 length:length - 1 encoding:NSUTF8StringEncoding];
		SEL selector = NSSelectorFromString(name);
		Method method = *entry == '+' ? class_getClassMethod(cls, selector) : class_getInstanceMethod(cls, selector);
		if (!method) {
			printf("FAIL: missing %s %.*s\n", expected->name, (int)length, entry);
			failures++;
		}
		entry += length;
		if (*entry)
			entry++;
	}
}

static void checkProtocol(Protocol *protocol, const char *selectors)
{
	for (const char *entry = selectors; *entry; ) {
		size_t length = strcspn(entry, " ");
		NSString *name = [[NSString alloc] initWithBytes:entry + 1 length:length - 1 encoding:NSUTF8StringEncoding];
		SEL selector = NSSelectorFromString(name);
		BOOL instance = *entry == '-';
		struct objc_method_description required = protocol_getMethodDescription(protocol, selector, YES, instance);
		struct objc_method_description optional = protocol_getMethodDescription(protocol, selector, NO, instance);
		if (!required.name && !optional.name) {
			printf("FAIL: missing %s %.*s\n", protocol_getName(protocol), (int)length, entry);
			failures++;
		}
		entry += length;
		if (*entry)
			entry++;
	}
}

API_AVAILABLE(macos(26.0), ios(26.0))
int main(void)
{
	@autoreleasepool {
		[WKWebView class];
		for (size_t i = 0; i < sizeof(sharedClasses) / sizeof(sharedClasses[0]); ++i)
			checkClass(&sharedClasses[i]);
		for (size_t i = 0; i < sizeof(platformClasses) / sizeof(platformClasses[0]); ++i)
			checkClass(&platformClasses[i]);

		checkProtocol(@protocol(WKDownloadDelegate),
		"-download:decideDestinationUsingResponse:suggestedFilename:completionHandler: "
		"-download:didFailWithError:resumeData: -download:didReceiveAuthenticationChallenge:completionHandler: "
		"-download:willPerformHTTPRedirection:newRequest:decisionHandler: -downloadDidFinish:");
		checkProtocol(@protocol(WKHTTPCookieStoreObserver),
		"-cookiesDidChangeInCookieStore:");
		checkProtocol(@protocol(WKNavigationDelegate),
		"-webView:authenticationChallenge:shouldAllowDeprecatedTLS: "
		"-webView:decidePolicyForNavigationAction:decisionHandler: "
		"-webView:decidePolicyForNavigationAction:preferences:decisionHandler: "
		"-webView:decidePolicyForNavigationResponse:decisionHandler: -webView:didCommitNavigation: "
		"-webView:didFailNavigation:withError: -webView:didFailProvisionalNavigation:withError: "
		"-webView:didFinishNavigation: -webView:didReceiveAuthenticationChallenge:completionHandler: "
		"-webView:didReceiveServerRedirectForProvisionalNavigation: -webView:didStartProvisionalNavigation: "
		"-webView:navigationAction:didBecomeDownload: -webView:navigationResponse:didBecomeDownload: "
		"-webView:shouldGoToBackForwardListItem:willUseInstantBack:completionHandler: "
		"-webViewWebContentProcessDidTerminate:");
		checkProtocol(@protocol(WKScriptMessageHandler),
		"-userContentController:didReceiveScriptMessage:");
		checkProtocol(@protocol(WKScriptMessageHandlerWithReply),
		"-userContentController:didReceiveScriptMessage:replyHandler:");
		checkProtocol(@protocol(WKUIDelegate),
		"-webView:createWebViewWithConfiguration:forNavigationAction:windowFeatures: "
		"-webView:requestMediaCapturePermissionForOrigin:initiatedByFrame:type:decisionHandler: "
		"-webView:runJavaScriptAlertPanelWithMessage:initiatedByFrame:completionHandler: "
		"-webView:runJavaScriptConfirmPanelWithMessage:initiatedByFrame:completionHandler: "
		"-webView:runJavaScriptTextInputPanelWithPrompt:defaultText:initiatedByFrame:completionHandler: "
		"-webView:runOpenPanelWithParameters:initiatedByFrame:completionHandler: -webViewDidClose:");
		checkProtocol(@protocol(WKURLSchemeHandler),
		"-webView:startURLSchemeTask: -webView:stopURLSchemeTask:");
		checkProtocol(@protocol(WKURLSchemeTask),
		"-didFailWithError: -didFinish -didReceiveData: -didReceiveResponse: -request");
		checkProtocol(@protocol(WKWebExtensionControllerDelegate),
		"-webExtensionController:connectUsingMessagePort:forExtensionContext:completionHandler: "
		"-webExtensionController:didUpdateAction:forExtensionContext: "
		"-webExtensionController:focusedWindowForExtensionContext: "
		"-webExtensionController:openNewTabUsingConfiguration:forExtensionContext:completionHandler: "
		"-webExtensionController:openNewWindowUsingConfiguration:forExtensionContext:completionHandler: "
		"-webExtensionController:openOptionsPageForExtensionContext:completionHandler: "
		"-webExtensionController:openWindowsForExtensionContext: "
		"-webExtensionController:presentPopupForAction:forExtensionContext:completionHandler: "
		"-webExtensionController:promptForPermissionMatchPatterns:inTab:forExtensionContext:completionHandler: "
		"-webExtensionController:promptForPermissionToAccessURLs:inTab:forExtensionContext:completionHandler: "
		"-webExtensionController:promptForPermissions:inTab:forExtensionContext:completionHandler: "
		"-webExtensionController:sendMessage:toApplicationWithIdentifier:forExtensionContext:replyHandler:");
		checkProtocol(@protocol(WKWebExtensionTab),
		"-activateForWebExtensionContext:completionHandler: -closeForWebExtensionContext:completionHandler: "
		"-detectWebpageLocaleForWebExtensionContext:completionHandler: "
		"-duplicateUsingConfiguration:forWebExtensionContext:completionHandler: "
		"-goBackForWebExtensionContext:completionHandler: -goForwardForWebExtensionContext:completionHandler: "
		"-indexInWindowForWebExtensionContext: -isLoadingCompleteForWebExtensionContext: "
		"-isMutedForWebExtensionContext: -isPinnedForWebExtensionContext: -isPlayingAudioForWebExtensionContext: "
		"-isReaderModeActiveForWebExtensionContext: -isReaderModeAvailableForWebExtensionContext: "
		"-isSelectedForWebExtensionContext: -loadURL:forWebExtensionContext:completionHandler: "
		"-parentTabForWebExtensionContext: -pendingURLForWebExtensionContext: "
		"-reloadFromOrigin:forWebExtensionContext:completionHandler: "
		"-setMuted:forWebExtensionContext:completionHandler: "
		"-setParentTab:forWebExtensionContext:completionHandler: "
		"-setPinned:forWebExtensionContext:completionHandler: "
		"-setReaderModeActive:forWebExtensionContext:completionHandler: "
		"-setSelected:forWebExtensionContext:completionHandler: "
		"-setZoomFactor:forWebExtensionContext:completionHandler: -shouldBypassPermissionsForWebExtensionContext: "
		"-shouldGrantPermissionsOnUserGestureForWebExtensionContext: -sizeForWebExtensionContext: "
		"-takeSnapshotUsingConfiguration:forWebExtensionContext:completionHandler: -titleForWebExtensionContext: "
		"-urlForWebExtensionContext: -webViewForWebExtensionContext: -windowForWebExtensionContext: "
		"-zoomFactorForWebExtensionContext:");
		checkProtocol(@protocol(WKWebExtensionWindow),
		"-activeTabForWebExtensionContext: -closeForWebExtensionContext:completionHandler: "
		"-focusForWebExtensionContext:completionHandler: -frameForWebExtensionContext: "
		"-isPrivateForWebExtensionContext: -screenFrameForWebExtensionContext: "
		"-setFrame:forWebExtensionContext:completionHandler: "
		"-setWindowState:forWebExtensionContext:completionHandler: -tabsForWebExtensionContext: "
		"-windowStateForWebExtensionContext: -windowTypeForWebExtensionContext:");
#ifdef DARLING_WEBKIT_UIKIT
		checkProtocol(@protocol(WKDownloadDelegate),
		"-download:decidePlaceholderPolicy: -download:didReceiveFinalURL: "
		"-download:didReceivePlaceholderURL:completionHandler:");
		checkProtocol(@protocol(WKPreviewActionItem),
		"-identifier");
		checkProtocol(@protocol(WKUIDelegate),
		"-webView:commitPreviewingViewController: -webView:contextMenuConfigurationForElement:completionHandler: "
		"-webView:contextMenuDidEndForElement: -webView:contextMenuForElement:willCommitWithAnimator: "
		"-webView:contextMenuWillPresentForElement: -webView:previewingViewControllerForElement:defaultActions: "
		"-webView:requestDeviceOrientationAndMotionPermissionForOrigin:initiatedByFrame:decisionHandler: "
		"-webView:shouldPreviewElement: -webView:showLockdownModeFirstUseMessage:completionHandler: "
		"-webView:willDismissEditMenuWithAnimator: -webView:willPresentEditMenuWithAnimator:");
#endif

		printf("%s: WebKit classes and selectors\n", failures ? "FAIL" : "PASS");
	}
	return failures ? 1 : 0;
}
