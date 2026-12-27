/*
 This file is part of Darling.

 Copyright (C) 2017 Lubos Dolezel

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
#import "WKStubForwarding.h"

// The new implementation is 64-bit only, like WebKit2 on macOS; the 32-bit slice keeps the stub.
#if __LP64__

@implementation WKContentWorld {
    NSString *_name;
}

@synthesize name = _name;

- (instancetype)_initWithName:(NSString *)name {
    if ((self = [super init])) {
        _name = [name copy];
    }
    return self;
}

+ (WKContentWorld *)pageWorld {
    static WKContentWorld *world;
    static dispatch_once_t once;
    dispatch_once(&once, ^{ world = [[WKContentWorld alloc] _initWithName:nil]; });
    return world;
}

+ (WKContentWorld *)defaultClientWorld {
    static WKContentWorld *world;
    static dispatch_once_t once;
    dispatch_once(&once, ^{ world = [[WKContentWorld alloc] _initWithName:nil]; });
    return world;
}

+ (WKContentWorld *)worldWithName:(NSString *)name {
    static NSMutableDictionary<NSString *, WKContentWorld *> *worlds;
    static dispatch_once_t once;
    dispatch_once(&once, ^{ worlds = [NSMutableDictionary new]; });
    @synchronized(worlds) {
        NSString *key = name ?: @"";
        WKContentWorld *world = worlds[key];
        if (!world) {
            world = [[WKContentWorld alloc] _initWithName:name];
            worlds[key] = world;
        }
        return world;
    }
}

WK_FORWARD_UNIMPLEMENTED_SELECTORS

@end

@implementation WKWebpagePreferences

@synthesize preferredContentMode = _preferredContentMode;
@synthesize allowsContentJavaScript = _allowsContentJavaScript;

- (instancetype)init {
    if ((self = [super init])) {
        _preferredContentMode = WKContentModeRecommended;
        _allowsContentJavaScript = YES;
    }
    return self;
}

- (id)copyWithZone:(NSZone *)zone {
    WKWebpagePreferences *copy = [[[self class] allocWithZone:zone] init];
    copy.preferredContentMode = _preferredContentMode;
    copy.allowsContentJavaScript = _allowsContentJavaScript;
    return copy;
}

WK_FORWARD_UNIMPLEMENTED_SELECTORS

@end

@implementation WKWebViewConfiguration {
    NSMutableDictionary<NSString *, id <WKURLSchemeHandler>> *_schemeHandlers;
    BOOL _allowUniversalAccess;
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
        _allowsPictureInPictureMediaPlayback = YES;
        _schemeHandlers = [NSMutableDictionary new];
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
    return copy;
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

// Programs reach this by key-value coding, as "allowUniversalAccessFromFileURLs"; on macOS
// only the underscored accessors exist. The value is only stored: the renderer is not told.
- (BOOL)_allowUniversalAccessFromFileURLs { return _allowUniversalAccess; }
- (void)_setAllowUniversalAccessFromFileURLs:(BOOL)flag { _allowUniversalAccess = flag; }

WK_FORWARD_UNIMPLEMENTED_SELECTORS

@end

#else

// The 32-bit slice has the fragile Objective-C runtime (no instance variables beyond the public
// header's, which has none) and manual reference counting: the values are associated objects.
#pragma clang diagnostic ignored "-Wobjc-property-implementation"
#pragma clang diagnostic ignored "-Wincomplete-implementation"
#import <objc/runtime.h>

static char kProcessPool, kPreferences, kContentController, kDataStore, kSchemeHandlers, kApplicationName,
    kSuppresses, kAirPlay, kMediaTypes, kAppBound, kUniversalAccess;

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
