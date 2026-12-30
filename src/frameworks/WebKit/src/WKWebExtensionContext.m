/*
 Copyright (C) 2026 Lubos Dolezel
 Darling is free software under the GNU GPL version 3 or later.
*/

#import <WebKit/WKWebExtensionContext.h>
#import <WebKit/WKWebExtensionMatchPattern.h>
#import <WebKit/WKWebView.h>

#if __LP64__ && __BLOCKS__

NSErrorDomain const WKWebExtensionContextErrorDomain = @"WKWebExtensionContextErrorDomain";

static BOOL permissionIsCurrent(NSDate *expiration) {
    return expiration && expiration.timeIntervalSinceNow > 0;
}

static NSSet *currentPermissionKeys(NSDictionary *permissions) {
    NSMutableSet *keys = [NSMutableSet set];
    for (id key in permissions) {
        if (permissionIsCurrent(permissions[key])) {
            [keys addObject:key];
        }
    }
    return keys;
}

static void setPermission(NSMutableDictionary *granted, NSMutableDictionary *denied, id key,
    WKWebExtensionContextPermissionStatus status, NSDate *expiration)
    API_AVAILABLE(macos(15.4), ios(18.4), visionos(2.4));

static void setPermission(NSMutableDictionary *granted, NSMutableDictionary *denied, id key,
    WKWebExtensionContextPermissionStatus status, NSDate *expiration) {
    if (status != WKWebExtensionContextPermissionStatusGrantedExplicitly
        && status != WKWebExtensionContextPermissionStatusDeniedExplicitly
        && status != WKWebExtensionContextPermissionStatusUnknown) {
        [NSException raise:NSInvalidArgumentException format:@"Only explicit grants, explicit denials and unknown status can be set."];
    }
    expiration = expiration ?: [NSDate distantFuture];
    granted[key] = status == WKWebExtensionContextPermissionStatusGrantedExplicitly ? expiration : nil;
    denied[key] = status == WKWebExtensionContextPermissionStatusDeniedExplicitly ? expiration : nil;
}

@implementation WKWebExtensionContext

+ (instancetype)contextForExtension:(WKWebExtension *)extension {
    return [[self alloc] initForExtension:extension];
}

- (instancetype)initForExtension:(WKWebExtension *)extension {
    if ((self = [super init])) {
        _webExtension = extension;
        _uniqueIdentifier = NSUUID.UUID.UUIDString.lowercaseString;
        _baseURL = [NSURL URLWithString:[NSString stringWithFormat:@"webkit-extension://%@/", _uniqueIdentifier]];
        _unsupportedAPIs = [NSSet set];
        _grantedPermissions = @{};
        _deniedPermissions = @{};
        _grantedPermissionMatchPatterns = @{};
        _deniedPermissionMatchPatterns = @{};
    }
    return self;
}

- (void)setBaseURL:(NSURL *)URL {
    if (!URL.scheme.length || !URL.host.length || [WKWebView handlesURLScheme:URL.scheme]) {
        [NSException raise:NSInvalidArgumentException format:@"An extension base URL requires a custom scheme and a host."];
    }
    NSURLComponents *parts = [NSURLComponents new];
    parts.scheme = URL.scheme;
    parts.host = URL.host;
    parts.path = @"/";
    _baseURL = parts.URL;
}

- (void)setUnsupportedAPIs:(NSSet<NSString *> *)unsupportedAPIs {
    _unsupportedAPIs = [unsupportedAPIs copy] ?: [NSSet set];
}

- (NSArray<NSError *> *)errors { return _webExtension.errors ?: @[]; }
- (NSArray<WKWebExtensionCommand *> *)commands { return @[]; }
- (NSArray<id<WKWebExtensionWindow>> *)openWindows { return @[]; }
- (NSSet<id<WKWebExtensionTab>> *)openTabs { return [NSSet set]; }
- (BOOL)hasInjectedContent { return _webExtension.hasInjectedContent; }
- (BOOL)hasContentModificationRules { return _webExtension.hasContentModificationRules; }

- (NSSet<WKWebExtensionPermission> *)currentPermissions { return currentPermissionKeys(_grantedPermissions); }
- (NSSet<WKWebExtensionMatchPattern *> *)currentPermissionMatchPatterns { return currentPermissionKeys(_grantedPermissionMatchPatterns); }

- (WKWebExtensionContextPermissionStatus)permissionStatusForPermission:(WKWebExtensionPermission)permission {
    return [self permissionStatusForPermission:permission inTab:nil];
}

- (WKWebExtensionContextPermissionStatus)permissionStatusForPermission:(WKWebExtensionPermission)permission inTab:(id<WKWebExtensionTab>)tab {
    if (permissionIsCurrent(_deniedPermissions[permission])) {
        return WKWebExtensionContextPermissionStatusDeniedExplicitly;
    }
    if (permissionIsCurrent(_grantedPermissions[permission])) {
        return WKWebExtensionContextPermissionStatusGrantedExplicitly;
    }
    if ([_webExtension.requestedPermissions containsObject:permission] || [_webExtension.optionalPermissions containsObject:permission]) {
        return WKWebExtensionContextPermissionStatusRequestedExplicitly;
    }
    return WKWebExtensionContextPermissionStatusUnknown;
}

- (BOOL)hasPermission:(WKWebExtensionPermission)permission { return [self hasPermission:permission inTab:nil]; }
- (BOOL)hasPermission:(WKWebExtensionPermission)permission inTab:(id<WKWebExtensionTab>)tab {
    return [self permissionStatusForPermission:permission inTab:tab] >= WKWebExtensionContextPermissionStatusGrantedImplicitly;
}

- (void)setPermissionStatus:(WKWebExtensionContextPermissionStatus)status forPermission:(WKWebExtensionPermission)permission {
    [self setPermissionStatus:status forPermission:permission expirationDate:nil];
}

- (void)setPermissionStatus:(WKWebExtensionContextPermissionStatus)status forPermission:(WKWebExtensionPermission)permission expirationDate:(NSDate *)expiration {
    NSMutableDictionary *granted = [_grantedPermissions mutableCopy];
    NSMutableDictionary *denied = [_deniedPermissions mutableCopy];
    setPermission(granted, denied, permission, status, expiration);
    self.grantedPermissions = granted;
    self.deniedPermissions = denied;
}

- (WKWebExtensionContextPermissionStatus)permissionStatusForMatchPattern:(WKWebExtensionMatchPattern *)pattern {
    return [self permissionStatusForMatchPattern:pattern inTab:nil];
}

- (WKWebExtensionContextPermissionStatus)permissionStatusForMatchPattern:(WKWebExtensionMatchPattern *)pattern inTab:(id<WKWebExtensionTab>)tab {
    if (permissionIsCurrent(_deniedPermissionMatchPatterns[pattern])) {
        return WKWebExtensionContextPermissionStatusDeniedExplicitly;
    }
    if (permissionIsCurrent(_grantedPermissionMatchPatterns[pattern])) {
        return WKWebExtensionContextPermissionStatusGrantedExplicitly;
    }
    for (WKWebExtensionMatchPattern *denied in currentPermissionKeys(_deniedPermissionMatchPatterns)) {
        if ([denied matchesPattern:pattern]) {
            return WKWebExtensionContextPermissionStatusDeniedImplicitly;
        }
    }
    for (WKWebExtensionMatchPattern *granted in self.currentPermissionMatchPatterns) {
        if ([granted matchesPattern:pattern]) {
            return WKWebExtensionContextPermissionStatusGrantedImplicitly;
        }
    }
    for (WKWebExtensionMatchPattern *requested in _webExtension.allRequestedMatchPatterns) {
        if ([requested isEqual:pattern]) {
            return WKWebExtensionContextPermissionStatusRequestedExplicitly;
        }
        if ([requested matchesPattern:pattern]) {
            return WKWebExtensionContextPermissionStatusRequestedImplicitly;
        }
    }
    return WKWebExtensionContextPermissionStatusUnknown;
}

- (void)setPermissionStatus:(WKWebExtensionContextPermissionStatus)status forMatchPattern:(WKWebExtensionMatchPattern *)pattern {
    [self setPermissionStatus:status forMatchPattern:pattern expirationDate:nil];
}

- (void)setPermissionStatus:(WKWebExtensionContextPermissionStatus)status forMatchPattern:(WKWebExtensionMatchPattern *)pattern expirationDate:(NSDate *)expiration {
    NSMutableDictionary *granted = [_grantedPermissionMatchPatterns mutableCopy];
    NSMutableDictionary *denied = [_deniedPermissionMatchPatterns mutableCopy];
    setPermission(granted, denied, pattern, status, expiration);
    self.grantedPermissionMatchPatterns = granted;
    self.deniedPermissionMatchPatterns = denied;
}

- (WKWebExtensionContextPermissionStatus)permissionStatusForURL:(NSURL *)URL {
    return [self permissionStatusForURL:URL inTab:nil];
}

- (WKWebExtensionContextPermissionStatus)permissionStatusForURL:(NSURL *)URL inTab:(id<WKWebExtensionTab>)tab {
    for (WKWebExtensionMatchPattern *denied in currentPermissionKeys(_deniedPermissionMatchPatterns)) {
        if ([denied matchesURL:URL]) {
            return WKWebExtensionContextPermissionStatusDeniedImplicitly;
        }
    }
    for (WKWebExtensionMatchPattern *granted in self.currentPermissionMatchPatterns) {
        if ([granted matchesURL:URL]) {
            return WKWebExtensionContextPermissionStatusGrantedImplicitly;
        }
    }
    for (WKWebExtensionMatchPattern *requested in _webExtension.allRequestedMatchPatterns) {
        if ([requested matchesURL:URL]) {
            return WKWebExtensionContextPermissionStatusRequestedImplicitly;
        }
    }
    return WKWebExtensionContextPermissionStatusUnknown;
}

- (void)setPermissionStatus:(WKWebExtensionContextPermissionStatus)status forURL:(NSURL *)URL {
    [self setPermissionStatus:status forURL:URL expirationDate:nil];
}

- (void)setPermissionStatus:(WKWebExtensionContextPermissionStatus)status forURL:(NSURL *)URL expirationDate:(NSDate *)expiration {
    WKWebExtensionMatchPattern *pattern = [WKWebExtensionMatchPattern matchPatternWithScheme:URL.scheme
        host:URL.host ?: @"" path:@"/*"];
    if (pattern) {
        [self setPermissionStatus:status forMatchPattern:pattern expirationDate:expiration];
    }
}

- (BOOL)hasAccessToURL:(NSURL *)URL { return [self hasAccessToURL:URL inTab:nil]; }
- (BOOL)hasAccessToURL:(NSURL *)URL inTab:(id<WKWebExtensionTab>)tab {
    return [self permissionStatusForURL:URL inTab:tab] >= WKWebExtensionContextPermissionStatusGrantedImplicitly;
}

- (BOOL)hasAccessToAllURLs {
    for (WKWebExtensionMatchPattern *pattern in self.currentPermissionMatchPatterns) {
        if (pattern.matchesAllURLs) {
            return YES;
        }
    }
    return NO;
}

- (BOOL)hasAccessToAllHosts {
    for (WKWebExtensionMatchPattern *pattern in self.currentPermissionMatchPatterns) {
        if (pattern.matchesAllHosts) {
            return YES;
        }
    }
    return NO;
}

- (BOOL)hasInjectedContentForURL:(NSURL *)URL { return NO; }

- (void)loadBackgroundContentWithCompletionHandler:(void (^)(NSError *))handler {
    if (handler) {
        dispatch_async(dispatch_get_main_queue(), ^{
            handler([NSError errorWithDomain:WKWebExtensionContextErrorDomain code:WKWebExtensionContextErrorNotLoaded userInfo:nil]);
        });
    }
}

// Without a loaded extension there is no action, command, menu item or user gesture to deliver.
- (WKWebExtensionAction *)actionForTab:(id<WKWebExtensionTab>)tab { return nil; }
- (void)performActionForTab:(id<WKWebExtensionTab>)tab {}
- (void)performCommand:(WKWebExtensionCommand *)command {}
#ifdef DARLING_WEBKIT_UIKIT
- (BOOL)performCommandForKeyCommand:(UIKeyCommand *)command { return NO; }
- (NSArray<UIMenuElement *> *)menuItemsForTab:(id<WKWebExtensionTab>)tab { return @[]; }
#else
- (BOOL)performCommandForEvent:(NSEvent *)event { return NO; }
- (WKWebExtensionCommand *)commandForEvent:(NSEvent *)event { return nil; }
- (NSArray<NSMenuItem *> *)menuItemsForTab:(id<WKWebExtensionTab>)tab { return @[]; }
#endif
- (void)userGesturePerformedInTab:(id<WKWebExtensionTab>)tab {}
- (BOOL)hasActiveUserGestureInTab:(id<WKWebExtensionTab>)tab { return NO; }
- (void)clearUserGestureInTab:(id<WKWebExtensionTab>)tab {}

- (void)didOpenWindow:(id<WKWebExtensionWindow>)window {}
- (void)didCloseWindow:(id<WKWebExtensionWindow>)window {}
- (void)didFocusWindow:(id<WKWebExtensionWindow>)window {}
- (void)didOpenTab:(id<WKWebExtensionTab>)tab {}
- (void)didCloseTab:(id<WKWebExtensionTab>)tab windowIsClosing:(BOOL)closing {}
- (void)didActivateTab:(id<WKWebExtensionTab>)tab previousActiveTab:(id<WKWebExtensionTab>)previous {}
- (void)didSelectTabs:(NSArray<id<WKWebExtensionTab>> *)tabs {}
- (void)didDeselectTabs:(NSArray<id<WKWebExtensionTab>> *)tabs {}
- (void)didMoveTab:(id<WKWebExtensionTab>)tab fromIndex:(NSUInteger)index inWindow:(id<WKWebExtensionWindow>)window {}
- (void)didReplaceTab:(id<WKWebExtensionTab>)oldTab withTab:(id<WKWebExtensionTab>)newTab {}
- (void)didChangeTabProperties:(WKWebExtensionTabChangedProperties)properties forTab:(id<WKWebExtensionTab>)tab {}

@end

#endif
