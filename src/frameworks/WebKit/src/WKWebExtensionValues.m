/*
 Copyright (C) 2026 Lubos Dolezel
 Darling is free software under the GNU GPL version 3 or later.
*/

#import <WebKit/WKWebExtensionAction.h>
#import <WebKit/WKWebExtensionCommand.h>
#import <WebKit/WKWebExtensionDataRecord.h>
#import <WebKit/WKWebExtensionMessagePort.h>
#import <WebKit/WKWebExtensionTabConfiguration.h>
#import <WebKit/WKWebExtensionWindowConfiguration.h>

#if __LP64__ && __BLOCKS__

WKWebExtensionDataType const WKWebExtensionDataTypeLocal = @"local";
WKWebExtensionDataType const WKWebExtensionDataTypeSession = @"session";
WKWebExtensionDataType const WKWebExtensionDataTypeSynchronized = @"synchronized";
NSErrorDomain const WKWebExtensionMessagePortErrorDomain = @"WKWebExtensionMessagePortErrorDomain";

@implementation WKWebExtensionTabConfiguration

- (instancetype)_initWithWindow:(id<WKWebExtensionWindow>)window index:(NSUInteger)index
    parentTab:(id<WKWebExtensionTab>)parentTab URL:(NSURL *)URL active:(BOOL)active
    selected:(BOOL)selected pinned:(BOOL)pinned muted:(BOOL)muted readerMode:(BOOL)readerMode {
    if ((self = [super init])) {
        _window = window;
        _index = index;
        _parentTab = parentTab;
        _url = [URL copy];
        _shouldBeActive = active;
        _shouldAddToSelection = selected;
        _shouldBePinned = pinned;
        _shouldBeMuted = muted;
        _shouldReaderModeBeActive = readerMode;
    }
    return self;
}

@end

@implementation WKWebExtensionWindowConfiguration

- (instancetype)_initWithType:(WKWebExtensionWindowType)type state:(WKWebExtensionWindowState)state
    frame:(CGRect)frame tabURLs:(NSArray<NSURL *> *)URLs tabs:(NSArray<id<WKWebExtensionTab>> *)tabs
    focused:(BOOL)focused privateWindow:(BOOL)privateWindow {
    if ((self = [super init])) {
        _windowType = type;
        _windowState = state;
        _frame = frame;
        _tabURLs = [URLs copy] ?: @[];
        _tabs = [tabs copy] ?: @[];
        _shouldBeFocused = focused;
        _shouldBePrivate = privateWindow;
    }
    return self;
}

@end

@implementation WKWebExtensionDataRecord {
    NSDictionary<WKWebExtensionDataType, NSNumber *> *_sizes;
}

- (instancetype)_initWithDisplayName:(NSString *)name identifier:(NSString *)identifier
    sizes:(NSDictionary<WKWebExtensionDataType, NSNumber *> *)sizes errors:(NSArray<NSError *> *)errors {
    if ((self = [super init])) {
        _displayName = [name copy];
        _uniqueIdentifier = [identifier copy];
        _sizes = [sizes copy];
        _errors = [errors copy] ?: @[];
    }
    return self;
}

- (NSSet<WKWebExtensionDataType> *)containedDataTypes {
    return [NSSet setWithArray:_sizes.allKeys ?: @[]];
}

- (NSUInteger)sizeInBytesOfTypes:(NSSet<WKWebExtensionDataType> *)dataTypes {
    NSUInteger bytes = 0;
    for (WKWebExtensionDataType type in dataTypes) {
        NSUInteger size = [_sizes[type] unsignedIntegerValue];
        if (NSUIntegerMax - bytes < size) {
            return NSUIntegerMax;
        }
        bytes += size;
    }
    return bytes;
}

- (NSUInteger)totalSizeInBytes {
    return [self sizeInBytesOfTypes:self.containedDataTypes];
}

@end

#ifdef DARLING_WEBKIT_UIKIT
typedef UIImage WKActionImage;
#else
typedef NSImage WKActionImage;
#endif

@implementation WKWebExtensionAction

- (WKActionImage *)iconForSize:(CGSize)size { return nil; }

// No popup exists without a loaded extension.
- (void)closePopup {}

@end

@implementation WKWebExtensionCommand
@end

@implementation WKWebExtensionMessagePort

- (BOOL)isDisconnected { return YES; }

- (void)sendMessage:(id)message completionHandler:(void (^)(NSError *))handler {
    if (handler) {
        dispatch_async(dispatch_get_main_queue(), ^{
            handler([NSError errorWithDomain:WKWebExtensionMessagePortErrorDomain
                code:WKWebExtensionMessagePortErrorNotConnected userInfo:nil]);
        });
    }
}

// There is no live connection to close without an extension.
- (void)disconnect {}
- (void)disconnectWithError:(NSError *)error {}

@end

#endif
