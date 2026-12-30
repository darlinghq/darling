/*
 Copyright (C) 2026 Lubos Dolezel
 Darling is free software under the GNU GPL version 3 or later.
*/

#import <WebKit/WKWebExtension.h>
#import <WebKit/WKWebExtensionControllerConfiguration.h>
#import <WebKit/WKWebViewConfiguration.h>

#if __LP64__ && __BLOCKS__

NSErrorDomain const WKWebExtensionErrorDomain = @"WKWebExtensionErrorDomain";

#ifdef DARLING_WEBKIT_UIKIT
typedef UIImage WKIconImage;
#else
typedef NSImage WKIconImage;
#endif

@implementation WKWebExtension

// Extension processes are unavailable. Fail creation before any extension resources are loaded.
+ (void)_completeUnavailable:(void (^)(WKWebExtension *, NSError *))handler {
    if (handler) {
        dispatch_async(dispatch_get_main_queue(), ^{
            NSError *error = [NSError errorWithDomain:WKWebExtensionErrorDomain code:WKWebExtensionErrorUnknown
                userInfo:@{NSLocalizedDescriptionKey: @"Web extensions are unavailable."}];
            handler(nil, error);
        });
    }
}

+ (void)extensionWithAppExtensionBundle:(NSBundle *)bundle completionHandler:(void (^)(WKWebExtension *, NSError *))handler {
    [self _completeUnavailable:handler];
}

+ (void)extensionWithResourceBaseURL:(NSURL *)resourceBaseURL completionHandler:(void (^)(WKWebExtension *, NSError *))handler {
    [self _completeUnavailable:handler];
}

- (BOOL)supportsManifestVersion:(double)manifestVersion { return NO; }
- (WKIconImage *)iconForSize:(CGSize)size { return nil; }
- (WKIconImage *)actionIconForSize:(CGSize)size { return nil; }

@end

@implementation WKWebExtensionControllerConfiguration

+ (instancetype)defaultConfiguration {
    return [[self alloc] _initPersistent:YES identifier:nil];
}

+ (instancetype)nonPersistentConfiguration {
    return [[self alloc] _initPersistent:NO identifier:nil];
}

+ (instancetype)configurationWithIdentifier:(NSUUID *)identifier {
    if (![identifier isKindOfClass:[NSUUID class]]) {
        [NSException raise:NSInvalidArgumentException format:@"A persistent configuration needs a UUID."];
    }
    return [[self alloc] _initPersistent:YES identifier:identifier];
}

- (instancetype)_initPersistent:(BOOL)persistent identifier:(NSUUID *)identifier {
    if ((self = [super init])) {
        _persistent = persistent;
        _identifier = [identifier copy];
        _webViewConfiguration = [WKWebViewConfiguration new];
        _defaultWebsiteDataStore = [WKWebsiteDataStore defaultDataStore];
    }
    return self;
}

- (void)setWebViewConfiguration:(WKWebViewConfiguration *)configuration {
    _webViewConfiguration = [configuration copy] ?: [WKWebViewConfiguration new];
}

- (void)setDefaultWebsiteDataStore:(WKWebsiteDataStore *)store {
    _defaultWebsiteDataStore = store ?: [WKWebsiteDataStore defaultDataStore];
}

+ (BOOL)supportsSecureCoding { return YES; }

- (void)encodeWithCoder:(NSCoder *)coder {
    [coder encodeBool:_persistent forKey:@"persistent"];
    [coder encodeObject:_identifier forKey:@"identifier"];
    [coder encodeObject:_webViewConfiguration forKey:@"webViewConfiguration"];
    [coder encodeObject:_defaultWebsiteDataStore forKey:@"defaultWebsiteDataStore"];
}

- (instancetype)initWithCoder:(NSCoder *)coder {
    NSUUID *identifier = [coder decodeObjectOfClass:NSUUID.class forKey:@"identifier"];
    if ((self = [self _initPersistent:[coder decodeBoolForKey:@"persistent"] identifier:identifier])) {
        self.webViewConfiguration = [coder decodeObjectOfClass:WKWebViewConfiguration.class forKey:@"webViewConfiguration"];
        self.defaultWebsiteDataStore = [coder decodeObjectOfClass:WKWebsiteDataStore.class forKey:@"defaultWebsiteDataStore"];
    }
    return self;
}

- (id)copyWithZone:(NSZone *)zone {
    WKWebExtensionControllerConfiguration *copy = [[[self class] allocWithZone:zone] _initPersistent:_persistent identifier:_identifier];
    copy.webViewConfiguration = _webViewConfiguration;
    copy.defaultWebsiteDataStore = _defaultWebsiteDataStore;
    return copy;
}

@end

#endif
