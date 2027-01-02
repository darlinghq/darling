/*
 * Copyright (C) 2027 Lubos Dolezel
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */
#import <AppKit/NSImageView.h>
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>

enum Expectation { Present, Informal, Pending };

static const struct {
    const char *className;
    char method;
    const char *selector;
    enum Expectation expectation;
} selectors[] = {
    {"NSAppleScript", '-', "richTextSource", Present},
    {"NSBundle", '-', "contextHelpForKey:", Present},
    {"NSCalendar", '-', "calendarIdentifier", Present},
    {"NSCalendar", '-', "components:fromDate:", Present},
    {"NSCalendar", '-', "components:fromDate:toDate:options:", Present},
    {"NSCalendar", '-', "dateByAddingComponents:toDate:options:", Present},
    {"NSCalendar", '-', "dateFromComponents:", Present},
    {"NSCalendar", '-', "firstWeekday", Present},
    {"NSCalendar", '-', "initWithCalendarIdentifier:", Present},
    {"NSCalendar", '-', "locale", Present},
    {"NSCalendar", '-', "maximumRangeOfUnit:", Present},
    {"NSCalendar", '-', "minimumDaysInFirstWeek", Present},
    {"NSCalendar", '-', "minimumRangeOfUnit:", Present},
    {"NSCalendar", '-', "ordinalityOfUnit:inUnit:forDate:", Present},
    {"NSCalendar", '-', "rangeOfUnit:inUnit:forDate:", Present},
    {"NSCalendar", '-', "setFirstWeekday:", Present},
    {"NSCalendar", '-', "setLocale:", Present},
    {"NSCalendar", '-', "setMinimumDaysInFirstWeek:", Present},
    {"NSCalendar", '-', "setTimeZone:", Present},
    {"NSCalendar", '-', "timeZone", Present},
    {"NSConnection", '+', "currentConversation", Present},
    {"NSConnection", '-', "localObjects", Present},
    {"NSConnection", '-', "remoteObjects", Present},
    {"NSConnection", '-', "statistics", Present},
    {"NSDirectoryEnumerator", '-', "isEnumeratingDirectoryPostOrder", Present},
    {"NSExtensionContext", '-', "cancelRequestWithError:", Present},
    {"NSExtensionContext", '-', "completeRequestReturningItems:completionHandler:", Present},
    {"NSExtensionContext", '-', "inputItems", Present},
    {"NSExtensionContext", '-', "openURL:completionHandler:", Present},
    {"NSFileHandle", '-', "acceptConnectionInBackgroundAndNotify", Present},
    {"NSFileHandle", '-', "acceptConnectionInBackgroundAndNotifyForModes:", Present},
    {"NSFileHandle", '-', "initWithFileDescriptor:", Present},
    {"NSFileHandle", '-', "initWithFileDescriptor:closeOnDealloc:", Present},
    {"NSFileHandle", '-', "readInBackgroundAndNotify", Present},
    {"NSFileHandle", '-', "readInBackgroundAndNotifyForModes:", Present},
    {"NSFileHandle", '-', "readToEndOfFileInBackgroundAndNotify", Present},
    {"NSFileHandle", '-', "readToEndOfFileInBackgroundAndNotifyForModes:", Present},
    {"NSFileHandle", '-', "waitForDataInBackgroundAndNotify", Present},
    {"NSFileHandle", '-', "waitForDataInBackgroundAndNotifyForModes:", Present},
    {"NSFileManager", '+', "fileManagerWithAuthorization:", Present},
    {"NSFileManager", '-', "linkPath:toPath:handler:", Present},
    {"NSFileProviderService", '-', "getFileProviderConnectionWithCompletionHandler:", Pending},
    {"NSFileProviderService", '-', "name", Pending},
    {"NSFileVersion", '+', "getNonlocalVersionsOfItemAtURL:completionHandler:", Present},
    {"NSFileVersion", '-', "hasLocalContents", Present},
    {"NSFileVersion", '-', "hasThumbnail", Present},
    {"NSFileVersion", '-', "originatorNameComponents", Present},
    {"NSFileWrapper", '-', "addFileWithPath:", Present},
    {"NSFileWrapper", '-', "addSymbolicLinkWithDestination:preferredFilename:", Present},
    {"NSFileWrapper", '-', "icon", Present},
    {"NSFileWrapper", '-', "initWithCoder:", Present},
    {"NSFileWrapper", '-', "setIcon:", Present},
    {"NSFileWrapper", '-', "writeToURL:options:originalContentsURL:error:", Present},
    {"NSHTTPCookieStorage", '+', "sharedCookieStorageForGroupContainerIdentifier:", Pending},
    {"NSItemProvider", '-', "containerFrame", Present},
    {"NSItemProvider", '-', "preferredPresentationSize", Present},
    {"NSItemProvider", '-', "registerCloudKitShare:container:", Pending},
    {"NSItemProvider", '-', "registerCloudKitShareWithPreparationHandler:", Pending},
    {"NSItemProvider", '-', "sourceFrame", Present},
    {"NSKeyValueSharedObservers", '+', "new", Present},
    {"NSKeyValueSharedObservers", '-', "addObserver:forKeyPath:options:context:", Present},
    {"NSKeyValueSharedObservers", '-', "addSharedObserver:forKey:options:context:", Present},
    {"NSKeyValueSharedObservers", '-', "init", Present},
    {"NSKeyValueSharedObservers", '-', "initWithObservableClass:", Present},
    {"NSKeyValueSharedObservers", '-', "snapshot", Present},
    {"NSKeyValueSharedObserversSnapshot", '+', "new", Present},
    {"NSKeyValueSharedObserversSnapshot", '-', "init", Present},
    {"NSLocalizedNumberFormatRule", '+', "automatic", Pending},
    {"NSLocalizedNumberFormatRule", '+', "new", Pending},
    {"NSLocalizedNumberFormatRule", '-', "init", Pending},
    {"NSMessagePortNameServer", '+', "sharedInstance", Present},
    {"NSMessagePortNameServer", '-', "portForName:", Present},
    {"NSMessagePortNameServer", '-', "portForName:host:", Present},
    {"NSMetadataItem", '-', "initWithURL:", Present},
    {"NSMetadataQuery", '-', "enumerateResultsUsingBlock:", Present},
    {"NSMetadataQuery", '-', "enumerateResultsWithOptions:usingBlock:", Present},
    {"NSMetadataQuery", '-', "operationQueue", Present},
    {"NSMetadataQuery", '-', "searchItems", Present},
    {"NSMetadataQuery", '-', "setOperationQueue:", Present},
    {"NSMetadataQuery", '-', "setSearchItems:", Present},
    {"NSMutableURLRequest", '-', "allowsUltraConstrainedNetworkAccess", Present},
    {"NSMutableURLRequest", '-', "requiresDNSSECValidation", Present},
    {"NSMutableURLRequest", '-', "setAllowsUltraConstrainedNetworkAccess:", Present},
    {"NSMutableURLRequest", '-', "setRequiresDNSSECValidation:", Present},
    {"NSNetService", '-', "includesPeerToPeer", Present},
    {"NSNetService", '-', "setIncludesPeerToPeer:", Present},
    {"NSNumber", '-', "boolValue", Present},
    {"NSNumber", '-', "charValue", Present},
    {"NSNumber", '-', "descriptionWithLocale:", Present},
    {"NSNumber", '-', "doubleValue", Present},
    {"NSNumber", '-', "floatValue", Present},
    {"NSNumber", '-', "intValue", Present},
    {"NSNumber", '-', "longLongValue", Present},
    {"NSNumber", '-', "longValue", Present},
    {"NSNumber", '-', "shortValue", Present},
    {"NSNumber", '-', "unsignedCharValue", Present},
    {"NSNumber", '-', "unsignedIntValue", Present},
    {"NSNumber", '-', "unsignedLongLongValue", Present},
    {"NSNumber", '-', "unsignedLongValue", Present},
    {"NSNumber", '-', "unsignedShortValue", Present},
    {"NSObject", '+', "defaultPlaceholderForMarker:withBinding:", Pending},
    {"NSObject", '+', "setDefaultPlaceholder:forMarker:withBinding:", Pending},
    {"NSObject", '-', "URL:resourceDataDidBecomeAvailable:", Informal},
    {"NSObject", '-', "URL:resourceDidFailLoadingWithReason:", Informal},
    {"NSObject", '-', "URLResourceDidCancelLoading:", Informal},
    {"NSObject", '-', "URLResourceDidFinishLoading:", Informal},
    {"NSObject", '-', "accessibilityActionDescription:", Informal},
    {"NSObject", '-', "accessibilityActionNames", Informal},
    {"NSObject", '-', "accessibilityArrayAttributeCount:", Informal},
    {"NSObject", '-', "accessibilityArrayAttributeValues:index:maxCount:", Informal},
    {"NSObject", '-', "accessibilityAttributeNames", Informal},
    {"NSObject", '-', "accessibilityAttributeValue:", Informal},
    {"NSObject", '-', "accessibilityAttributeValue:forParameter:", Informal},
    {"NSObject", '-', "accessibilityFocusedUIElement", Informal},
    {"NSObject", '-', "accessibilityHitTest:", Informal},
    {"NSObject", '-', "accessibilityIndexOfChild:", Informal},
    {"NSObject", '-', "accessibilityIsAttributeSettable:", Informal},
    {"NSObject", '-', "accessibilityIsIgnored", Informal},
    {"NSObject", '-', "accessibilityNotifiesWhenDestroyed", Informal},
    {"NSObject", '-', "accessibilityParameterizedAttributeNames", Informal},
    {"NSObject", '-', "accessibilityPerformAction:", Informal},
    {"NSObject", '-', "accessibilitySetValue:forAttribute:", Informal},
    {"NSObject", '-', "application:delegateHandlesKey:", Informal},
    {"NSObject", '-', "attemptRecoveryFromError:optionIndex:", Informal},
    {"NSObject", '-', "attemptRecoveryFromError:optionIndex:delegate:didRecoverSelector:contextInfo:", Informal},
    {"NSObject", '-', "changeColor:", Informal},
    {"NSObject", '-', "changeFont:", Informal},
    {"NSObject", '-', "commitEditing", Informal},
    {"NSObject", '-', "commitEditingAndReturnError:", Informal},
    {"NSObject", '-', "commitEditingWithDelegate:didCommitSelector:contextInfo:", Informal},
    {"NSObject", '-', "controlTextDidBeginEditing:", Informal},
    {"NSObject", '-', "controlTextDidChange:", Informal},
    {"NSObject", '-', "controlTextDidEndEditing:", Informal},
    {"NSObject", '-', "discardEditing", Informal},
    {"NSObject", '-', "draggedImage:beganAt:", Informal},
    {"NSObject", '-', "draggedImage:endedAt:deposited:", Informal},
    {"NSObject", '-', "draggedImage:endedAt:operation:", Informal},
    {"NSObject", '-', "draggedImage:movedTo:", Informal},
    {"NSObject", '-', "draggingSourceOperationMaskForLocal:", Informal},
    {"NSObject", '-', "fileManager:shouldProceedAfterError:", Informal},
    {"NSObject", '-', "fileManager:willProcessPath:", Informal},
    {"NSObject", '-', "fontManager:willIncludeFont:", Informal},
    {"NSObject", '-', "ignoreModifierKeysWhileDragging", Informal},
    {"NSObject", '-', "layer:shouldInheritContentsScale:fromWindow:", Informal},
    {"NSObject", '-', "namesOfPromisedFilesDroppedAtDestination:", Informal},
    {"NSObject", '-', "objectDidBeginEditing:", Informal},
    {"NSObject", '-', "objectDidEndEditing:", Informal},
    {"NSObject", '-', "optionDescriptionsForBinding:", Pending},
    {"NSObject", '-', "panel:compareFilename:with:caseSensitive:", Informal},
    {"NSObject", '-', "panel:directoryDidChange:", Informal},
    {"NSObject", '-', "panel:isValidFilename:", Informal},
    {"NSObject", '-', "panel:shouldShowFilename:", Informal},
    {"NSObject", '-', "pasteboard:provideDataForType:", Informal},
    {"NSObject", '-', "pasteboardChangedOwner:", Informal},
    {"NSObject", '-', "prepareForInterfaceBuilder", Informal},
    {"NSObject", '-', "scriptingBeginsWith:", Informal},
    {"NSObject", '-', "scriptingContains:", Informal},
    {"NSObject", '-', "scriptingEndsWith:", Informal},
    {"NSObject", '-', "scriptingIsEqualTo:", Informal},
    {"NSObject", '-', "scriptingIsGreaterThan:", Informal},
    {"NSObject", '-', "scriptingIsGreaterThanOrEqualTo:", Informal},
    {"NSObject", '-', "scriptingIsLessThan:", Informal},
    {"NSObject", '-', "scriptingIsLessThanOrEqualTo:", Informal},
    {"NSObject", '-', "setSharedObservers:", Present},
    {"NSObject", '-', "tableView:writeRows:toPasteboard:", Informal},
    {"NSObject", '-', "textStorageDidProcessEditing:", Informal},
    {"NSObject", '-', "textStorageWillProcessEditing:", Informal},
    {"NSObject", '-', "validModesForFontPanel:", Informal},
    {"NSObject", '-', "validateMenuItem:", Informal},
    {"NSObject", '-', "validateToolbarItem:", Informal},
    {"NSObject", '-', "valueClassForBinding:", Pending},
    {"NSObject", '-', "view:stringForToolTip:point:userData:", Informal},
    {"NSPredicate", '+', "predicateFromMetadataQueryString:", Pending},
    {"NSPredicate", '-', "allowEvaluationWithValidator:error:", Pending},
    {"NSScriptObjectSpecifier", '+', "objectSpecifierWithDescriptor:", Pending},
    {"NSScriptObjectSpecifier", '-', "descriptor", Pending},
    {"NSScriptSuiteRegistry", '-', "aeteResource:", Pending},
    {"NSSet", '+', "setWithCollectionViewIndexPath:", Present},
    {"NSSet", '+', "setWithCollectionViewIndexPaths:", Present},
    {"NSSet", '-', "enumerateIndexPathsWithOptions:usingBlock:", Present},
    {"NSSocketPortNameServer", '+', "sharedInstance", Present},
    {"NSSocketPortNameServer", '-', "defaultNameServerPortNumber", Present},
    {"NSSocketPortNameServer", '-', "portForName:host:nameServerPortNumber:", Present},
    {"NSSocketPortNameServer", '-', "registerPort:name:nameServerPortNumber:", Present},
    {"NSSocketPortNameServer", '-', "setDefaultNameServerPortNumber:", Present},
    {"NSSpellServer", '-', "delegate", Present},
    {"NSSpellServer", '-', "isWordInUserDictionaries:caseSensitive:", Present},
    {"NSSpellServer", '-', "registerLanguage:byVendor:", Present},
    {"NSSpellServer", '-', "run", Present},
    {"NSSpellServer", '-', "setDelegate:", Present},
    {"NSString", '-', "initWithCString:", Present},
    {"NSString", '-', "initWithCString:length:", Present},
    {"NSString", '-', "initWithCStringNoCopy:length:freeWhenDone:", Present},
    {"NSSymbolAppearEffect", '+', "appearDownEffect", Present},
    {"NSSymbolAppearEffect", '+', "appearUpEffect", Present},
    {"NSSymbolAppearEffect", '+', "effect", Present},
    {"NSSymbolAppearEffect", '-', "effectWithByLayer", Present},
    {"NSSymbolAppearEffect", '-', "effectWithWholeSymbol", Present},
    {"NSSymbolAutomaticContentTransition", '+', "transition", Present},
    {"NSSymbolBounceEffect", '+', "bounceDownEffect", Present},
    {"NSSymbolBounceEffect", '+', "bounceUpEffect", Present},
    {"NSSymbolBounceEffect", '+', "effect", Present},
    {"NSSymbolBounceEffect", '-', "effectWithByLayer", Present},
    {"NSSymbolBounceEffect", '-', "effectWithWholeSymbol", Present},
    {"NSSymbolBreatheEffect", '+', "breathePlainEffect", Present},
    {"NSSymbolBreatheEffect", '+', "breathePulseEffect", Present},
    {"NSSymbolBreatheEffect", '+', "effect", Present},
    {"NSSymbolBreatheEffect", '-', "effectWithByLayer", Present},
    {"NSSymbolBreatheEffect", '-', "effectWithWholeSymbol", Present},
    {"NSSymbolContentTransition", '+', "new", Present},
    {"NSSymbolContentTransition", '-', "init", Present},
    {"NSSymbolDisappearEffect", '+', "disappearDownEffect", Present},
    {"NSSymbolDisappearEffect", '+', "disappearUpEffect", Present},
    {"NSSymbolDisappearEffect", '+', "effect", Present},
    {"NSSymbolDisappearEffect", '-', "effectWithByLayer", Present},
    {"NSSymbolDisappearEffect", '-', "effectWithWholeSymbol", Present},
    {"NSSymbolDrawOffEffect", '+', "effect", Present},
    {"NSSymbolDrawOffEffect", '-', "effectWithByLayer", Present},
    {"NSSymbolDrawOffEffect", '-', "effectWithIndividually", Present},
    {"NSSymbolDrawOffEffect", '-', "effectWithNonReversed", Present},
    {"NSSymbolDrawOffEffect", '-', "effectWithReversed", Present},
    {"NSSymbolDrawOffEffect", '-', "effectWithWholeSymbol", Present},
    {"NSSymbolDrawOnEffect", '+', "effect", Present},
    {"NSSymbolDrawOnEffect", '-', "effectWithByLayer", Present},
    {"NSSymbolDrawOnEffect", '-', "effectWithIndividually", Present},
    {"NSSymbolDrawOnEffect", '-', "effectWithWholeSymbol", Present},
    {"NSSymbolEffect", '+', "new", Present},
    {"NSSymbolEffect", '-', "init", Present},
    {"NSSymbolEffectOptions", '+', "new", Present},
    {"NSSymbolEffectOptions", '+', "options", Present},
    {"NSSymbolEffectOptions", '+', "optionsWithNonRepeating", Present},
    {"NSSymbolEffectOptions", '+', "optionsWithRepeatBehavior:", Present},
    {"NSSymbolEffectOptions", '+', "optionsWithRepeatCount:", Present},
    {"NSSymbolEffectOptions", '+', "optionsWithRepeating", Present},
    {"NSSymbolEffectOptions", '+', "optionsWithSpeed:", Present},
    {"NSSymbolEffectOptions", '-', "init", Present},
    {"NSSymbolEffectOptions", '-', "optionsWithNonRepeating", Present},
    {"NSSymbolEffectOptions", '-', "optionsWithRepeatBehavior:", Present},
    {"NSSymbolEffectOptions", '-', "optionsWithRepeatCount:", Present},
    {"NSSymbolEffectOptions", '-', "optionsWithRepeating", Present},
    {"NSSymbolEffectOptions", '-', "optionsWithSpeed:", Present},
    {"NSSymbolEffectOptionsRepeatBehavior", '+', "behaviorContinuous", Present},
    {"NSSymbolEffectOptionsRepeatBehavior", '+', "behaviorPeriodic", Present},
    {"NSSymbolEffectOptionsRepeatBehavior", '+', "behaviorPeriodicWithCount:", Present},
    {"NSSymbolEffectOptionsRepeatBehavior", '+', "behaviorPeriodicWithCount:delay:", Present},
    {"NSSymbolEffectOptionsRepeatBehavior", '+', "behaviorPeriodicWithDelay:", Present},
    {"NSSymbolEffectOptionsRepeatBehavior", '+', "new", Present},
    {"NSSymbolEffectOptionsRepeatBehavior", '-', "init", Present},
    {"NSSymbolPulseEffect", '+', "effect", Present},
    {"NSSymbolPulseEffect", '-', "effectWithByLayer", Present},
    {"NSSymbolPulseEffect", '-', "effectWithWholeSymbol", Present},
    {"NSSymbolReplaceContentTransition", '+', "magicTransitionWithFallback:", Present},
    {"NSSymbolReplaceContentTransition", '+', "replaceDownUpTransition", Present},
    {"NSSymbolReplaceContentTransition", '+', "replaceOffUpTransition", Present},
    {"NSSymbolReplaceContentTransition", '+', "replaceUpUpTransition", Present},
    {"NSSymbolReplaceContentTransition", '+', "transition", Present},
    {"NSSymbolReplaceContentTransition", '-', "transitionWithByLayer", Present},
    {"NSSymbolReplaceContentTransition", '-', "transitionWithWholeSymbol", Present},
    {"NSSymbolRotateEffect", '+', "effect", Present},
    {"NSSymbolRotateEffect", '+', "rotateClockwiseEffect", Present},
    {"NSSymbolRotateEffect", '+', "rotateCounterClockwiseEffect", Present},
    {"NSSymbolRotateEffect", '-', "effectWithByLayer", Present},
    {"NSSymbolRotateEffect", '-', "effectWithWholeSymbol", Present},
    {"NSSymbolScaleEffect", '+', "effect", Present},
    {"NSSymbolScaleEffect", '+', "scaleDownEffect", Present},
    {"NSSymbolScaleEffect", '+', "scaleUpEffect", Present},
    {"NSSymbolScaleEffect", '-', "effectWithByLayer", Present},
    {"NSSymbolScaleEffect", '-', "effectWithWholeSymbol", Present},
    {"NSSymbolVariableColorEffect", '+', "effect", Present},
    {"NSSymbolVariableColorEffect", '-', "effectWithCumulative", Present},
    {"NSSymbolVariableColorEffect", '-', "effectWithDimInactiveLayers", Present},
    {"NSSymbolVariableColorEffect", '-', "effectWithHideInactiveLayers", Present},
    {"NSSymbolVariableColorEffect", '-', "effectWithIterative", Present},
    {"NSSymbolVariableColorEffect", '-', "effectWithNonReversing", Present},
    {"NSSymbolVariableColorEffect", '-', "effectWithReversing", Present},
    {"NSSymbolWiggleEffect", '+', "effect", Present},
    {"NSSymbolWiggleEffect", '+', "wiggleBackwardEffect", Present},
    {"NSSymbolWiggleEffect", '+', "wiggleClockwiseEffect", Present},
    {"NSSymbolWiggleEffect", '+', "wiggleCounterClockwiseEffect", Present},
    {"NSSymbolWiggleEffect", '+', "wiggleCustomAngleEffect:", Present},
    {"NSSymbolWiggleEffect", '+', "wiggleDownEffect", Present},
    {"NSSymbolWiggleEffect", '+', "wiggleForwardEffect", Present},
    {"NSSymbolWiggleEffect", '+', "wiggleLeftEffect", Present},
    {"NSSymbolWiggleEffect", '+', "wiggleRightEffect", Present},
    {"NSSymbolWiggleEffect", '+', "wiggleUpEffect", Present},
    {"NSSymbolWiggleEffect", '-', "effectWithByLayer", Present},
    {"NSSymbolWiggleEffect", '-', "effectWithWholeSymbol", Present},
    {"NSTask", '-', "launchRequirementData", Present},
    {"NSTask", '-', "setLaunchRequirementData:", Present},
    {"NSTextCheckingResult", '+', "correctionCheckingResultWithRange:replacementString:alternativeStrings:", Present},
    {"NSTextCheckingResult", '-', "alternativeStrings", Present},
    {"NSTextCheckingResult", '-', "resultByAdjustingRangesWithOffset:", Present},
    {"NSTimer", '-', "initWithFireDate:interval:repeats:block:", Present},
    {"NSURL", '-', "URLHandleUsingCache:", Present},
    {"NSURL", '-', "loadResourceDataNotifyingClient:usingCache:", Present},
    {"NSURL", '-', "propertyForKey:", Present},
    {"NSURL", '-', "resourceDataUsingCache:", Present},
    {"NSURL", '-', "setProperty:forKey:", Present},
    {"NSURL", '-', "setResourceData:", Present},
    {"NSURLProtocol", '+', "canInitWithTask:", Present},
    {"NSURLProtocol", '-', "initWithTask:cachedResponse:client:", Present},
    {"NSURLProtocol", '-', "task", Present},
    {"NSURLRequest", '-', "allowsUltraConstrainedNetworkAccess", Present},
    {"NSURLRequest", '-', "requiresDNSSECValidation", Present},
    {"NSURLSession", '-', "configuration", Present},
    {"NSURLSession", '-', "delegate", Present},
    {"NSURLSession", '-', "delegateQueue", Present},
    {"NSURLSession", '-', "finishTasksAndInvalidate", Present},
    {"NSURLSession", '-', "flushWithCompletionHandler:", Present},
    {"NSURLSession", '-', "getAllTasksWithCompletionHandler:", Present},
    {"NSURLSession", '-', "getTasksWithCompletionHandler:", Present},
    {"NSURLSession", '-', "invalidateAndCancel", Present},
    {"NSURLSession", '-', "resetWithCompletionHandler:", Present},
    {"NSURLSession", '-', "sessionDescription", Present},
    {"NSURLSession", '-', "setSessionDescription:", Present},
    {"NSURLSession", '-', "streamTaskWithHostName:port:", Present},
    {"NSURLSession", '-', "streamTaskWithNetService:", Present},
    {"NSURLSession", '-', "uploadTaskWithResumeData:", Present},
    {"NSURLSession", '-', "uploadTaskWithResumeData:completionHandler:", Present},
    {"NSURLSession", '-', "webSocketTaskWithRequest:", Present},
    {"NSURLSession", '-', "webSocketTaskWithURL:", Present},
    {"NSURLSession", '-', "webSocketTaskWithURL:protocols:", Present},
    {"NSURLSessionConfiguration", '-', "HTTPAdditionalHeaders", Present},
    {"NSURLSessionConfiguration", '-', "HTTPCookieAcceptPolicy", Present},
    {"NSURLSessionConfiguration", '-', "HTTPCookieStorage", Present},
    {"NSURLSessionConfiguration", '-', "HTTPMaximumConnectionsPerHost", Present},
    {"NSURLSessionConfiguration", '-', "HTTPShouldSetCookies", Present},
    {"NSURLSessionConfiguration", '-', "HTTPShouldUsePipelining", Present},
    {"NSURLSessionConfiguration", '-', "TLSMaximumSupportedProtocol", Present},
    {"NSURLSessionConfiguration", '-', "TLSMaximumSupportedProtocolVersion", Present},
    {"NSURLSessionConfiguration", '-', "TLSMinimumSupportedProtocol", Present},
    {"NSURLSessionConfiguration", '-', "TLSMinimumSupportedProtocolVersion", Present},
    {"NSURLSessionConfiguration", '-', "URLCache", Present},
    {"NSURLSessionConfiguration", '-', "URLCredentialStorage", Present},
    {"NSURLSessionConfiguration", '-', "allowsCellularAccess", Present},
    {"NSURLSessionConfiguration", '-', "allowsConstrainedNetworkAccess", Present},
    {"NSURLSessionConfiguration", '-', "allowsExpensiveNetworkAccess", Present},
    {"NSURLSessionConfiguration", '-', "allowsUltraConstrainedNetworkAccess", Present},
    {"NSURLSessionConfiguration", '-', "connectionProxyDictionary", Present},
    {"NSURLSessionConfiguration", '-', "enablesEarlyData", Present},
    {"NSURLSessionConfiguration", '-', "identifier", Present},
    {"NSURLSessionConfiguration", '-', "isDiscretionary", Present},
    {"NSURLSessionConfiguration", '-', "multipathServiceType", Present},
    {"NSURLSessionConfiguration", '-', "networkServiceType", Present},
    {"NSURLSessionConfiguration", '-', "protocolClasses", Present},
    {"NSURLSessionConfiguration", '-', "requestCachePolicy", Present},
    {"NSURLSessionConfiguration", '-', "requiresDNSSECValidation", Present},
    {"NSURLSessionConfiguration", '-', "sessionSendsLaunchEvents", Present},
    {"NSURLSessionConfiguration", '-', "setAllowsCellularAccess:", Present},
    {"NSURLSessionConfiguration", '-', "setAllowsConstrainedNetworkAccess:", Present},
    {"NSURLSessionConfiguration", '-', "setAllowsExpensiveNetworkAccess:", Present},
    {"NSURLSessionConfiguration", '-', "setAllowsUltraConstrainedNetworkAccess:", Present},
    {"NSURLSessionConfiguration", '-', "setConnectionProxyDictionary:", Present},
    {"NSURLSessionConfiguration", '-', "setDiscretionary:", Present},
    {"NSURLSessionConfiguration", '-', "setEnablesEarlyData:", Present},
    {"NSURLSessionConfiguration", '-', "setHTTPAdditionalHeaders:", Present},
    {"NSURLSessionConfiguration", '-', "setHTTPCookieAcceptPolicy:", Present},
    {"NSURLSessionConfiguration", '-', "setHTTPCookieStorage:", Present},
    {"NSURLSessionConfiguration", '-', "setHTTPMaximumConnectionsPerHost:", Present},
    {"NSURLSessionConfiguration", '-', "setHTTPShouldSetCookies:", Present},
    {"NSURLSessionConfiguration", '-', "setHTTPShouldUsePipelining:", Present},
    {"NSURLSessionConfiguration", '-', "setMultipathServiceType:", Present},
    {"NSURLSessionConfiguration", '-', "setNetworkServiceType:", Present},
    {"NSURLSessionConfiguration", '-', "setProtocolClasses:", Present},
    {"NSURLSessionConfiguration", '-', "setRequestCachePolicy:", Present},
    {"NSURLSessionConfiguration", '-', "setRequiresDNSSECValidation:", Present},
    {"NSURLSessionConfiguration", '-', "setSessionSendsLaunchEvents:", Present},
    {"NSURLSessionConfiguration", '-', "setSharedContainerIdentifier:", Present},
    {"NSURLSessionConfiguration", '-', "setShouldUseExtendedBackgroundIdleMode:", Present},
    {"NSURLSessionConfiguration", '-', "setTLSMaximumSupportedProtocol:", Present},
    {"NSURLSessionConfiguration", '-', "setTLSMaximumSupportedProtocolVersion:", Present},
    {"NSURLSessionConfiguration", '-', "setTLSMinimumSupportedProtocol:", Present},
    {"NSURLSessionConfiguration", '-', "setTLSMinimumSupportedProtocolVersion:", Present},
    {"NSURLSessionConfiguration", '-', "setTimeoutIntervalForRequest:", Present},
    {"NSURLSessionConfiguration", '-', "setTimeoutIntervalForResource:", Present},
    {"NSURLSessionConfiguration", '-', "setURLCache:", Present},
    {"NSURLSessionConfiguration", '-', "setURLCredentialStorage:", Present},
    {"NSURLSessionConfiguration", '-', "setUsesClassicLoadingMode:", Present},
    {"NSURLSessionConfiguration", '-', "setWaitsForConnectivity:", Present},
    {"NSURLSessionConfiguration", '-', "sharedContainerIdentifier", Present},
    {"NSURLSessionConfiguration", '-', "shouldUseExtendedBackgroundIdleMode", Present},
    {"NSURLSessionConfiguration", '-', "timeoutIntervalForRequest", Present},
    {"NSURLSessionConfiguration", '-', "timeoutIntervalForResource", Present},
    {"NSURLSessionConfiguration", '-', "usesClassicLoadingMode", Present},
    {"NSURLSessionConfiguration", '-', "waitsForConnectivity", Present},
    {"NSURLSessionDownloadTask", '-', "cancelByProducingResumeData:", Present},
    {"NSURLSessionStreamTask", '+', "new", Present},
    {"NSURLSessionStreamTask", '-', "captureStreams", Present},
    {"NSURLSessionStreamTask", '-', "closeRead", Present},
    {"NSURLSessionStreamTask", '-', "closeWrite", Present},
    {"NSURLSessionStreamTask", '-', "init", Present},
    {"NSURLSessionStreamTask", '-', "readDataOfMinLength:maxLength:timeout:completionHandler:", Present},
    {"NSURLSessionStreamTask", '-', "startSecureConnection", Present},
    {"NSURLSessionStreamTask", '-', "stopSecureConnection", Present},
    {"NSURLSessionStreamTask", '-', "writeData:timeout:completionHandler:", Present},
    {"NSURLSessionTask", '-', "cancel", Present},
    {"NSURLSessionTask", '-', "countOfBytesClientExpectsToReceive", Present},
    {"NSURLSessionTask", '-', "countOfBytesClientExpectsToSend", Present},
    {"NSURLSessionTask", '-', "countOfBytesExpectedToReceive", Present},
    {"NSURLSessionTask", '-', "countOfBytesExpectedToSend", Present},
    {"NSURLSessionTask", '-', "countOfBytesReceived", Present},
    {"NSURLSessionTask", '-', "countOfBytesSent", Present},
    {"NSURLSessionTask", '-', "currentRequest", Present},
    {"NSURLSessionTask", '-', "delegate", Present},
    {"NSURLSessionTask", '-', "earliestBeginDate", Present},
    {"NSURLSessionTask", '-', "error", Present},
    {"NSURLSessionTask", '-', "originalRequest", Present},
    {"NSURLSessionTask", '-', "prefersIncrementalDelivery", Present},
    {"NSURLSessionTask", '-', "priority", Present},
    {"NSURLSessionTask", '-', "progress", Present},
    {"NSURLSessionTask", '-', "response", Present},
    {"NSURLSessionTask", '-', "resume", Present},
    {"NSURLSessionTask", '-', "setCountOfBytesClientExpectsToReceive:", Present},
    {"NSURLSessionTask", '-', "setCountOfBytesClientExpectsToSend:", Present},
    {"NSURLSessionTask", '-', "setDelegate:", Present},
    {"NSURLSessionTask", '-', "setEarliestBeginDate:", Present},
    {"NSURLSessionTask", '-', "setPrefersIncrementalDelivery:", Present},
    {"NSURLSessionTask", '-', "setPriority:", Present},
    {"NSURLSessionTask", '-', "setTaskDescription:", Present},
    {"NSURLSessionTask", '-', "state", Present},
    {"NSURLSessionTask", '-', "suspend", Present},
    {"NSURLSessionTask", '-', "taskDescription", Present},
    {"NSURLSessionTask", '-', "taskIdentifier", Present},
    {"NSURLSessionUploadTask", '-', "cancelByProducingResumeData:", Present},
    {"NSURLSessionWebSocketTask", '-', "cancelWithCloseCode:reason:", Present},
    {"NSURLSessionWebSocketTask", '-', "receiveMessageWithCompletionHandler:", Present},
    {"NSURLSessionWebSocketTask", '-', "sendMessage:completionHandler:", Present},
    {"NSURLSessionWebSocketTask", '-', "sendPingWithPongReceiveHandler:", Present},
    {"NSUserActivity", '+', "deleteAllSavedUserActivitiesWithCompletionHandler:", Present},
    {"NSUserActivity", '+', "deleteSavedUserActivitiesWithPersistentIdentifiers:completionHandler:", Present},
    {"NSUserAppleScriptTask", '-', "executeWithAppleEvent:completionHandler:", Present},
    {"NSUserAutomatorTask", '-', "executeWithInput:completionHandler:", Present},
    {"NSUserAutomatorTask", '-', "setVariables:", Present},
    {"NSUserAutomatorTask", '-', "variables", Present},
    {"NSUserNotificationCenter", '-', "setScheduledNotifications:", Pending},
    {"NSXMLNode", '-', "setURI:", Present},
};

static id representative(const char *name, NSURLSession *session)
{
    if (strcmp(name, "NSNumber") == 0)
        return [NSNumber numberWithDouble:2.5];
    if (strcmp(name, "NSString") == 0)
        return [NSString alloc];
    if (strcmp(name, "NSCalendar") == 0)
        return [NSCalendar currentCalendar];
    if (strcmp(name, "NSFileHandle") == 0)
        return [NSFileHandle fileHandleWithStandardInput];
    if (strcmp(name, "NSTask") == 0)
        return [[[NSTask alloc] init] autorelease];
    if (strcmp(name, "NSFileWrapper") == 0)
        return [[[NSFileWrapper alloc] initRegularFileWithContents:[NSData data]] autorelease];
    if (strcmp(name, "NSTimer") == 0)
        return [NSTimer alloc];
    if (strcmp(name, "NSTextCheckingResult") == 0)
        return [NSTextCheckingResult spellCheckingResultWithRange:NSMakeRange(0, 0)];
    if (strcmp(name, "NSURL") == 0)
        return [NSURL fileURLWithPath:@"/"];
    if (strcmp(name, "NSURLSessionConfiguration") == 0)
        return [session configuration];
    if (strcmp(name, "NSURLSession") == 0)
        return session;

    NSURL *url = [NSURL URLWithString:@"http://127.0.0.1:1/"];
    if (strcmp(name, "NSURLSessionTask") == 0)
        return [session dataTaskWithURL:url];
    if (strcmp(name, "NSURLSessionDownloadTask") == 0)
        return [session downloadTaskWithURL:url];
    if (strcmp(name, "NSURLSessionUploadTask") == 0)
        return [session uploadTaskWithRequest:[NSURLRequest requestWithURL:url] fromData:[NSData data]];
    if (strcmp(name, "NSURLSessionStreamTask") == 0)
        return [session streamTaskWithHostName:@"127.0.0.1" port:1];
    if (strcmp(name, "NSURLSessionWebSocketTask") == 0) {
        if (@available(macOS 10.15, *))
            return [session webSocketTaskWithURL:[NSURL URLWithString:@"ws://127.0.0.1:1/"]];
    }
    return nil;
}

int main(void)
{
    @autoreleasepool {
        // Keep the framework dependencies even with dead-dylib stripping.
        if ([NSImageView class] == Nil)
            return 1;
        // There is none for i386, or in a build without Swift.
        BOOL hasSymbols = dlopen("/System/Library/Frameworks/Symbols.framework/Symbols", RTLD_NOW) != NULL;
        NSURLSession *session = [NSURLSession sessionWithConfiguration:[NSURLSessionConfiguration ephemeralSessionConfiguration]];
        unsigned int failures = 0;
        unsigned int pending = 0;
        const char *previous = NULL;
        id instance = nil;
        for (size_t i = 0; i < sizeof(selectors) / sizeof(selectors[0]); ++i) {
            const char *name = selectors[i].className;
            if (!hasSymbols && strncmp(name, "NSSymbol", 8) == 0)
                continue;
#ifndef __OBJC2__
            // NSItemProvider's implementation requires the modern runtime.
            if (strcmp(name, "NSItemProvider") == 0)
                continue;
#endif
            Class cls = objc_getClass(name);
            if (previous == NULL || strcmp(previous, name) != 0) {
                instance = representative(name, session);
                previous = name;
            }
            SEL selector = sel_registerName(selectors[i].selector);
            BOOL present;
            if (selectors[i].method == '+')
                present = [cls respondsToSelector:selector];
            else if (instance != nil)
                present = [instance respondsToSelector:selector];
            else
                present = [cls instancesRespondToSelector:selector];

            switch (selectors[i].expectation) {
            case Pending:
                if (!present)
                    ++pending;
                break;
            case Present:
            case Informal:
                if (present != (selectors[i].expectation == Present)) {
                    fprintf(stderr, "%s %c%s was %s\n", name, selectors[i].method, selectors[i].selector,
                            present ? "present" : "missing");
                    ++failures;
                }
                break;
            }
        }
        [session finishTasksAndInvalidate];
        [session invalidateAndCancel];
        printf("Checked %zu selectors, %u pending and %u unexpected results\n",
               sizeof(selectors) / sizeof(selectors[0]), pending, failures);
        return failures != 0;
    }
}
