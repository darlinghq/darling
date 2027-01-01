/*
 Copyright (C) 2026 Lubos Dolezel
 Darling is free software under the GNU GPL version 3 or later.
*/

#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import <TargetConditionals.h>
#import <WebKit/WKWebExtension.h>
#import <WebKit/WKWebExtensionTab.h>
#import <WebKit/WKWebExtensionDataRecord.h>

@class WKWebExtension, WKWebExtensionContext, WKWebExtensionControllerConfiguration, WKWebExtensionDataRecord;
@protocol WKWebExtensionControllerDelegate, WKWebExtensionTab, WKWebExtensionWindow;

NS_ASSUME_NONNULL_BEGIN

API_AVAILABLE(macos(15.4), ios(18.4), visionos(2.4))
@interface WKWebExtensionController : NSObject
- (instancetype)init NS_DESIGNATED_INITIALIZER;
- (instancetype)initWithConfiguration:(WKWebExtensionControllerConfiguration *)configuration NS_DESIGNATED_INITIALIZER;
@property (nonatomic, weak) id <WKWebExtensionControllerDelegate> delegate;
@property (nonatomic, readonly, copy) WKWebExtensionControllerConfiguration *configuration;
- (BOOL)loadExtensionContext:(WKWebExtensionContext *)extensionContext error:(NSError **)error;
- (BOOL)unloadExtensionContext:(WKWebExtensionContext *)extensionContext error:(NSError **)error;
- (nullable WKWebExtensionContext *)extensionContextForExtension:(WKWebExtension *)extension;
- (nullable WKWebExtensionContext *)extensionContextForURL:(NSURL *)URL;
@property (nonatomic, readonly, copy) NSSet<WKWebExtension *> *extensions;
@property (nonatomic, readonly, copy) NSSet<WKWebExtensionContext *> *extensionContexts;
@property (class, nonatomic, readonly, copy) NSSet<WKWebExtensionDataType> *allExtensionDataTypes;
#if __BLOCKS__
- (void)fetchDataRecordsOfTypes:(NSSet<WKWebExtensionDataType> *)dataTypes completionHandler:(void (^)(NSArray<WKWebExtensionDataRecord *> *))completionHandler;
- (void)fetchDataRecordOfTypes:(NSSet<WKWebExtensionDataType> *)dataTypes forExtensionContext:(WKWebExtensionContext *)extensionContext completionHandler:(void (^)(WKWebExtensionDataRecord * _Nullable))completionHandler;
- (void)removeDataOfTypes:(NSSet<WKWebExtensionDataType> *)dataTypes fromDataRecords:(NSArray<WKWebExtensionDataRecord *> *)dataRecords completionHandler:(void (^)(void))completionHandler;
#endif
- (void)didOpenWindow:(id <WKWebExtensionWindow>)newWindow;
- (void)didCloseWindow:(id <WKWebExtensionWindow>)closedWindow;
- (void)didFocusWindow:(nullable id <WKWebExtensionWindow>)focusedWindow;
- (void)didOpenTab:(id <WKWebExtensionTab>)newTab;
- (void)didCloseTab:(id <WKWebExtensionTab>)closedTab windowIsClosing:(BOOL)windowIsClosing;
- (void)didActivateTab:(id<WKWebExtensionTab>)activatedTab previousActiveTab:(nullable id<WKWebExtensionTab>)previousTab;
- (void)didSelectTabs:(NSArray<id <WKWebExtensionTab>> *)selectedTabs;
- (void)didDeselectTabs:(NSArray<id <WKWebExtensionTab>> *)deselectedTabs;
- (void)didMoveTab:(id <WKWebExtensionTab>)movedTab fromIndex:(NSUInteger)index inWindow:(nullable id <WKWebExtensionWindow>)oldWindow;
- (void)didReplaceTab:(id <WKWebExtensionTab>)oldTab withTab:(id <WKWebExtensionTab>)newTab;
- (void)didChangeTabProperties:(WKWebExtensionTabChangedProperties)properties forTab:(id <WKWebExtensionTab>)changedTab;
@end

NS_ASSUME_NONNULL_END
