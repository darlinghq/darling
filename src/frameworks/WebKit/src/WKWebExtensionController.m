/*
 Copyright (C) 2026 Lubos Dolezel
 Darling is free software under the GNU GPL version 3 or later.
*/

#import <WebKit/WKWebExtensionController.h>
#import <WebKit/WKWebExtensionControllerConfiguration.h>
#import <WebKit/WKWebExtensionControllerDelegate.h>
#import <WebKit/WKWebExtensionContext.h>

#if __LP64__ && __BLOCKS__

@implementation WKWebExtensionController

- (instancetype)init {
    if ((self = [super init])) {
        _configuration = [WKWebExtensionControllerConfiguration defaultConfiguration];
    }
    return self;
}

- (instancetype)initWithConfiguration:(WKWebExtensionControllerConfiguration *)configuration {
    if ((self = [super init])) {
        _configuration = [configuration copy];
    }
    return self;
}

- (BOOL)loadExtensionContext:(WKWebExtensionContext *)context error:(NSError **)error {
    if (error) {
        *error = [NSError errorWithDomain:WKWebExtensionContextErrorDomain code:WKWebExtensionContextErrorUnknown
            userInfo:@{NSLocalizedDescriptionKey: @"Web extensions are unavailable."}];
    }
    return NO;
}

- (BOOL)unloadExtensionContext:(WKWebExtensionContext *)context error:(NSError **)error {
    if (error) {
        *error = [NSError errorWithDomain:WKWebExtensionContextErrorDomain code:WKWebExtensionContextErrorNotLoaded userInfo:nil];
    }
    return NO;
}

- (WKWebExtensionContext *)extensionContextForExtension:(WKWebExtension *)extension { return nil; }
- (WKWebExtensionContext *)extensionContextForURL:(NSURL *)URL { return nil; }
- (NSSet<WKWebExtension *> *)extensions { return [NSSet set]; }
- (NSSet<WKWebExtensionContext *> *)extensionContexts { return [NSSet set]; }

+ (NSSet<WKWebExtensionDataType> *)allExtensionDataTypes {
    return [NSSet setWithObjects:WKWebExtensionDataTypeLocal, WKWebExtensionDataTypeSession, WKWebExtensionDataTypeSynchronized, nil];
}

- (void)fetchDataRecordsOfTypes:(NSSet<WKWebExtensionDataType> *)dataTypes completionHandler:(void (^)(NSArray<WKWebExtensionDataRecord *> *))handler {
    if (handler) {
        dispatch_async(dispatch_get_main_queue(), ^{ handler(@[]); });
    }
}

- (void)fetchDataRecordOfTypes:(NSSet<WKWebExtensionDataType> *)dataTypes forExtensionContext:(WKWebExtensionContext *)context completionHandler:(void (^)(WKWebExtensionDataRecord *))handler {
    if (handler) {
        dispatch_async(dispatch_get_main_queue(), ^{ handler(nil); });
    }
}

- (void)removeDataOfTypes:(NSSet<WKWebExtensionDataType> *)dataTypes fromDataRecords:(NSArray<WKWebExtensionDataRecord *> *)records completionHandler:(void (^)(void))handler {
    // There are no records created by this controller to remove.
    if (handler) {
        dispatch_async(dispatch_get_main_queue(), handler);
    }
}

// These notifications are delivered to extensions. This controller has no loaded extensions.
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
