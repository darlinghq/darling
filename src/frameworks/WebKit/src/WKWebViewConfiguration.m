/*
 This file is part of Darling.

 Copyright (C) 2017 Lubos Dolezel
 Copyright (C) 2026 Marco Rolappe

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#import <WebKit/WKWebViewConfiguration.h>
#import <WebKit/WKWebView.h>
#import "WKStubForwarding.h"

// The new implementation is 64-bit only, like WebKit2 on macOS; the 32-bit slice keeps the stub.
#if __LP64__

@implementation WKWebViewConfiguration {
    NSMutableDictionary<NSString *, id <WKURLSchemeHandler>> *_schemeHandlers;
    BOOL _allowUniversalAccess;
    BOOL _drawsBackground;
#ifdef DARLING_WEBKIT_UIKIT
    // Only kept: selection is by character whatever it says.
    WKSelectionGranularity _selectionGranularity;
#endif
}

@synthesize processPool = _processPool;
@synthesize preferences = _preferences;
@synthesize userContentController = _userContentController;
@synthesize websiteDataStore = _websiteDataStore;
@synthesize defaultWebpagePreferences = _defaultWebpagePreferences;
@synthesize suppressesIncrementalRendering = _suppressesIncrementalRendering;
@synthesize applicationNameForUserAgent = _applicationNameForUserAgent;
@synthesize allowsAirPlayForMediaPlayback = _allowsAirPlayForMediaPlayback;
@synthesize allowsInlineMediaPlayback = _allowsInlineMediaPlayback;
@synthesize allowsPictureInPictureMediaPlayback = _allowsPictureInPictureMediaPlayback;
@synthesize mediaTypesRequiringUserActionForPlayback = _mediaTypesRequiringUserActionForPlayback;
@synthesize limitsNavigationsToAppBoundDomains = _limitsNavigationsToAppBoundDomains;

- (instancetype)init {
    if ((self = [super init])) {
        _processPool = [WKProcessPool new];
        _preferences = [WKPreferences new];
        _userContentController = [WKUserContentController new];
        _websiteDataStore = [WKWebsiteDataStore defaultDataStore];
        _defaultWebpagePreferences = [WKWebpagePreferences new];
        _allowsAirPlayForMediaPlayback = YES;
        _allowsPictureInPictureMediaPlayback = YES;
        _showsSystemScreenTimeBlockingView = YES;
        _upgradeKnownHostsToHTTPS = YES;
#ifdef DARLING_WEBKIT_UIKIT
        // QUIRK: these Mac Catalyst defaults differ from the macOS ones and, for the user agent
        // name, are not documented. Observed on macOS 26.7.3 (black box). Test:
        // tests/src/wkwebview_values.m.
        _mediaTypesRequiringUserActionForPlayback = WKAudiovisualMediaTypeAudio;
        _allowsInlineMediaPlayback = YES;
        _applicationNameForUserAgent = @"Mobile/15E148";
#endif
        _schemeHandlers = [NSMutableDictionary new];
        _drawsBackground = YES;
    }
    return self;
}

// A copy refers to the same process pool, preferences, content controller and data store.
- (id)copyWithZone:(NSZone *)zone {
    WKWebViewConfiguration *copy = [[[self class] allocWithZone:zone] init];
    copy.processPool = _processPool;
    copy.preferences = _preferences;
    copy.userContentController = _userContentController;
    copy.websiteDataStore = _websiteDataStore;
    copy.defaultWebpagePreferences = _defaultWebpagePreferences;
    copy.suppressesIncrementalRendering = _suppressesIncrementalRendering;
    copy.applicationNameForUserAgent = _applicationNameForUserAgent;
    copy.allowsAirPlayForMediaPlayback = _allowsAirPlayForMediaPlayback;
    copy.allowsInlineMediaPlayback = _allowsInlineMediaPlayback;
    copy.allowsPictureInPictureMediaPlayback = _allowsPictureInPictureMediaPlayback;
    copy.mediaTypesRequiringUserActionForPlayback = _mediaTypesRequiringUserActionForPlayback;
    copy.limitsNavigationsToAppBoundDomains = _limitsNavigationsToAppBoundDomains;
    [copy->_schemeHandlers addEntriesFromDictionary:_schemeHandlers];
    copy->_allowUniversalAccess = _allowUniversalAccess;
    copy->_drawsBackground = _drawsBackground;
    copy->_webExtensionController = _webExtensionController;
    copy->_showsSystemScreenTimeBlockingView = _showsSystemScreenTimeBlockingView;
    copy->_upgradeKnownHostsToHTTPS = _upgradeKnownHostsToHTTPS;
    copy->_allowsInlinePredictions = _allowsInlinePredictions;
    copy->_supportsAdaptiveImageGlyph = _supportsAdaptiveImageGlyph;
    copy->_writingToolsBehavior = _writingToolsBehavior;
#ifdef DARLING_WEBKIT_UIKIT
    copy->_dataDetectorTypes = _dataDetectorTypes;
    copy->_selectionGranularity = _selectionGranularity;
    copy->_ignoresViewportScaleLimits = _ignoresViewportScaleLimits;
#else
    copy->_userInterfaceDirectionPolicy = _userInterfaceDirectionPolicy;
#endif
    return copy;
}

- (void)setDefaultWebpagePreferences:(WKWebpagePreferences *)preferences {
    _defaultWebpagePreferences = preferences ? [preferences copy] : [WKWebpagePreferences new];
}

#ifdef DARLING_WEBKIT_UIKIT
- (WKSelectionGranularity)selectionGranularity { return _selectionGranularity; }
- (void)setSelectionGranularity:(WKSelectionGranularity)granularity { _selectionGranularity = granularity; }

- (BOOL)mediaPlaybackRequiresUserAction {
    return _mediaTypesRequiringUserActionForPlayback == WKAudiovisualMediaTypeAll;
}

- (void)setMediaPlaybackRequiresUserAction:(BOOL)requiresGesture {
    self.mediaTypesRequiringUserActionForPlayback = requiresGesture ? WKAudiovisualMediaTypeAll : WKAudiovisualMediaTypeNone;
}

- (BOOL)requiresUserActionForMediaPlayback { return self.mediaPlaybackRequiresUserAction; }
- (void)setRequiresUserActionForMediaPlayback:(BOOL)requiresGesture { self.mediaPlaybackRequiresUserAction = requiresGesture; }
- (BOOL)mediaPlaybackAllowsAirPlay { return self.allowsAirPlayForMediaPlayback; }
- (void)setMediaPlaybackAllowsAirPlay:(BOOL)allowsAirPlay { self.allowsAirPlayForMediaPlayback = allowsAirPlay; }
#endif

static NSArray<NSString *> *boolConfigurationKeys(void) {
    return @[@"suppressesIncrementalRendering", @"allowsAirPlayForMediaPlayback",
        @"showsSystemScreenTimeBlockingView", @"upgradeKnownHostsToHTTPS",
        @"limitsNavigationsToAppBoundDomains", @"allowsInlinePredictions", @"supportsAdaptiveImageGlyph",
        @"allowsInlineMediaPlayback", @"allowsPictureInPictureMediaPlayback", @"drawsBackground",
#ifdef DARLING_WEBKIT_UIKIT
        @"ignoresViewportScaleLimits",
#endif
    ];
}

static NSArray<NSString *> *integerConfigurationKeys(void) {
    return @[@"mediaTypesRequiringUserActionForPlayback", @"writingToolsBehavior",
#ifdef DARLING_WEBKIT_UIKIT
        @"dataDetectorTypes",
#else
        @"userInterfaceDirectionPolicy",
#endif
    ];
}

+ (BOOL)supportsSecureCoding { return YES; }

- (void)encodeWithCoder:(NSCoder *)coder {
    [coder encodeObject:_processPool forKey:@"processPool"];
    [coder encodeObject:_preferences forKey:@"preferences"];
    [coder encodeObject:_userContentController forKey:@"userContentController"];
    [coder encodeObject:_websiteDataStore forKey:@"websiteDataStore"];
    [coder encodeObject:_applicationNameForUserAgent forKey:@"applicationNameForUserAgent"];
    for (NSString *key in boolConfigurationKeys()) {
        [coder encodeBool:[[self valueForKey:key] boolValue] forKey:key];
    }
    for (NSString *key in integerConfigurationKeys()) {
        [coder encodeInteger:[[self valueForKey:key] integerValue] forKey:key];
    }
}

- (instancetype)initWithCoder:(NSCoder *)coder {
    if ((self = [self init])) {
        _processPool = [coder decodeObjectOfClass:[WKProcessPool class] forKey:@"processPool"] ?: _processPool;
        _preferences = [coder decodeObjectOfClass:[WKPreferences class] forKey:@"preferences"] ?: _preferences;
        _userContentController = [coder decodeObjectOfClass:[WKUserContentController class] forKey:@"userContentController"] ?: _userContentController;
        _websiteDataStore = [coder decodeObjectOfClass:[WKWebsiteDataStore class] forKey:@"websiteDataStore"] ?: _websiteDataStore;
        _applicationNameForUserAgent = [[coder decodeObjectOfClass:[NSString class] forKey:@"applicationNameForUserAgent"] copy];
        for (NSString *key in boolConfigurationKeys()) {
            if ([coder containsValueForKey:key]) {
                [self setValue:[NSNumber numberWithBool:[coder decodeBoolForKey:key]] forKey:key];
            }
        }
        for (NSString *key in integerConfigurationKeys()) {
            if ([coder containsValueForKey:key]) {
                [self setValue:[NSNumber numberWithInteger:[coder decodeIntegerForKey:key]] forKey:key];
            }
        }
    }
    return self;
}

- (void)setURLSchemeHandler:(id <WKURLSchemeHandler>)urlSchemeHandler forURLScheme:(NSString *)urlScheme {
    NSString *scheme = [urlScheme lowercaseString];
    if (urlSchemeHandler) {
        _schemeHandlers[scheme] = urlSchemeHandler;
    } else {
        [_schemeHandlers removeObjectForKey:scheme];
    }
}

- (id <WKURLSchemeHandler>)urlSchemeHandlerForURLScheme:(NSString *)urlScheme {
    return _schemeHandlers[[urlScheme lowercaseString]];
}

#ifdef DARLING_WEBKIT_UIKIT
- (NSArray<NSString *> *)_wkr_urlSchemes {
    return [_schemeHandlers allKeys];
}
#endif

// Programs reach this by key-value coding, as "allowUniversalAccessFromFileURLs"; on macOS
// only the underscored accessors exist. The value is only stored: the renderer is not told.
- (BOOL)_allowUniversalAccessFromFileURLs { return _allowUniversalAccess; }
- (void)_setAllowUniversalAccessFromFileURLs:(BOOL)flag { _allowUniversalAccess = flag; }
// Likewise "drawsBackground".
- (BOOL)_drawsBackground { return _drawsBackground; }
- (void)_setDrawsBackground:(BOOL)flag { _drawsBackground = flag; }

@end

#else

// The 32-bit slice has the fragile Objective-C runtime (no instance variables beyond the public
// header's, which has none) and manual reference counting: the values are associated objects.
#pragma clang diagnostic ignored "-Wobjc-property-implementation"
#pragma clang diagnostic ignored "-Wincomplete-implementation"
#pragma clang diagnostic ignored "-Wprotocol"
#import <objc/runtime.h>

static char kProcessPool, kPreferences, kContentController, kDataStore, kSchemeHandlers, kApplicationName,
    kSuppresses, kAirPlay, kMediaTypes, kAppBound, kUniversalAccess, kDrawsBackground;

#define WKR_SET(key, value, policy) objc_setAssociatedObject(self, &(key), (value), (policy))
#define WKR_SET_NUMBER(key, number) WKR_SET(key, (number), OBJC_ASSOCIATION_RETAIN_NONATOMIC)
#define WKR_GET(key) objc_getAssociatedObject(self, &(key))

@implementation WKWebViewConfiguration

- (instancetype)init {
    if ((self = [super init])) {
        WKR_SET(kProcessPool, [[[WKProcessPool alloc] init] autorelease], OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        WKR_SET(kPreferences, [[[WKPreferences alloc] init] autorelease], OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        WKR_SET(kContentController, [[[WKUserContentController alloc] init] autorelease], OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        // there is no data store object in this slice; the runner uses WebKit's default
        WKR_SET(kSchemeHandlers, [NSMutableDictionary dictionary], OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        WKR_SET_NUMBER(kDrawsBackground, [NSNumber numberWithBool:YES]);
    }
    return self;
}

- (WKProcessPool *)processPool { return WKR_GET(kProcessPool); }
- (void)setProcessPool:(WKProcessPool *)pool { WKR_SET(kProcessPool, pool, OBJC_ASSOCIATION_RETAIN_NONATOMIC); }
- (WKPreferences *)preferences { return WKR_GET(kPreferences); }
- (void)setPreferences:(WKPreferences *)preferences { WKR_SET(kPreferences, preferences, OBJC_ASSOCIATION_RETAIN_NONATOMIC); }
- (WKUserContentController *)userContentController { return WKR_GET(kContentController); }
- (void)setUserContentController:(WKUserContentController *)controller { WKR_SET(kContentController, controller, OBJC_ASSOCIATION_RETAIN_NONATOMIC); }
- (WKWebsiteDataStore *)websiteDataStore { return WKR_GET(kDataStore); }
- (void)setWebsiteDataStore:(WKWebsiteDataStore *)store { WKR_SET(kDataStore, store, OBJC_ASSOCIATION_RETAIN_NONATOMIC); }
- (NSString *)applicationNameForUserAgent { return WKR_GET(kApplicationName); }
- (void)setApplicationNameForUserAgent:(NSString *)name { WKR_SET(kApplicationName, name, OBJC_ASSOCIATION_COPY_NONATOMIC); }
- (BOOL)suppressesIncrementalRendering { return [WKR_GET(kSuppresses) boolValue]; }
- (void)setSuppressesIncrementalRendering:(BOOL)flag { WKR_SET_NUMBER(kSuppresses, [NSNumber numberWithBool:flag]); }
- (BOOL)allowsAirPlayForMediaPlayback { return [WKR_GET(kAirPlay) boolValue]; }
- (void)setAllowsAirPlayForMediaPlayback:(BOOL)flag { WKR_SET_NUMBER(kAirPlay, [NSNumber numberWithBool:flag]); }
- (WKAudiovisualMediaTypes)mediaTypesRequiringUserActionForPlayback { return (WKAudiovisualMediaTypes)[WKR_GET(kMediaTypes) unsignedIntegerValue]; }
- (void)setMediaTypesRequiringUserActionForPlayback:(WKAudiovisualMediaTypes)types { WKR_SET_NUMBER(kMediaTypes, [NSNumber numberWithUnsignedInteger:types]); }
- (BOOL)limitsNavigationsToAppBoundDomains { return [WKR_GET(kAppBound) boolValue]; }
- (void)setLimitsNavigationsToAppBoundDomains:(BOOL)flag { WKR_SET_NUMBER(kAppBound, [NSNumber numberWithBool:flag]); }

// Only stored, see above.
- (BOOL)_allowUniversalAccessFromFileURLs { return [WKR_GET(kUniversalAccess) boolValue]; }
- (void)_setAllowUniversalAccessFromFileURLs:(BOOL)flag { WKR_SET_NUMBER(kUniversalAccess, [NSNumber numberWithBool:flag]); }
- (BOOL)_drawsBackground { return [WKR_GET(kDrawsBackground) boolValue]; }
- (void)_setDrawsBackground:(BOOL)flag { WKR_SET_NUMBER(kDrawsBackground, [NSNumber numberWithBool:flag]); }

// A copy refers to the same process pool, preferences, content controller and data store.
- (id)copyWithZone:(NSZone *)zone {
    WKWebViewConfiguration *copy = [[[self class] allocWithZone:zone] init];
    [copy setProcessPool:[self processPool]];
    [copy setPreferences:[self preferences]];
    [copy setUserContentController:[self userContentController]];
    [copy setWebsiteDataStore:[self websiteDataStore]];
    [copy setApplicationNameForUserAgent:[self applicationNameForUserAgent]];
    [copy setSuppressesIncrementalRendering:[self suppressesIncrementalRendering]];
    [copy setAllowsAirPlayForMediaPlayback:[self allowsAirPlayForMediaPlayback]];
    [copy setMediaTypesRequiringUserActionForPlayback:[self mediaTypesRequiringUserActionForPlayback]];
    [copy setLimitsNavigationsToAppBoundDomains:[self limitsNavigationsToAppBoundDomains]];
    [objc_getAssociatedObject(copy, &kSchemeHandlers) addEntriesFromDictionary:WKR_GET(kSchemeHandlers)];
    [copy _setAllowUniversalAccessFromFileURLs:[self _allowUniversalAccessFromFileURLs]];
    [copy _setDrawsBackground:[self _drawsBackground]];
    return copy;
}

- (void)setURLSchemeHandler:(id <WKURLSchemeHandler>)urlSchemeHandler forURLScheme:(NSString *)urlScheme {
    NSString *scheme = [urlScheme lowercaseString];
    if (urlSchemeHandler) {
        [WKR_GET(kSchemeHandlers) setObject:urlSchemeHandler forKey:scheme];
    } else {
        [WKR_GET(kSchemeHandlers) removeObjectForKey:scheme];
    }
}

- (id <WKURLSchemeHandler>)urlSchemeHandlerForURLScheme:(NSString *)urlScheme {
    return [WKR_GET(kSchemeHandlers) objectForKey:[urlScheme lowercaseString]];
}

WK_FORWARD_UNIMPLEMENTED_SELECTORS

@end

#endif
