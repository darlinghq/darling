/*
 Copyright (C) 2026 Lubos Dolezel
 Darling is free software under the GNU GPL version 3 or later.
*/

#import <Foundation/Foundation.h>
#import <WebKit/WKScriptMessageHandler.h>
#import <WebKit/WKScriptMessageHandlerWithReply.h>
#import <WebKit/WKUserScript.h>

@class WKContentWorld, WKContentRuleList;

NS_ASSUME_NONNULL_BEGIN

@interface WKUserContentController : NSObject <NSSecureCoding>

@property (nonatomic, readonly, copy) NSArray<WKUserScript *> *userScripts;

- (void)addUserScript:(WKUserScript *)userScript;
- (void)removeAllUserScripts;
- (void)addScriptMessageHandler:(id <WKScriptMessageHandler>)scriptMessageHandler name:(NSString *)name;
- (void)removeScriptMessageHandlerForName:(NSString *)name;
- (void)removeAllScriptMessageHandlers API_AVAILABLE(macos(11.0), ios(14.0));
- (void)addScriptMessageHandler:(id <WKScriptMessageHandler>)scriptMessageHandler contentWorld:(WKContentWorld *)world name:(NSString *)name API_AVAILABLE(macos(11.0), ios(14.0));
- (void)addScriptMessageHandlerWithReply:(id <WKScriptMessageHandlerWithReply>)scriptMessageHandlerWithReply contentWorld:(WKContentWorld *)world name:(NSString *)name API_AVAILABLE(macos(11.0), ios(14.0));
- (void)removeScriptMessageHandlerForName:(NSString *)name contentWorld:(WKContentWorld *)world API_AVAILABLE(macos(11.0), ios(14.0));
- (void)removeAllScriptMessageHandlersFromContentWorld:(WKContentWorld *)world API_AVAILABLE(macos(11.0), ios(14.0));
- (void)addContentRuleList:(WKContentRuleList *)contentRuleList API_AVAILABLE(macos(10.13), ios(11.0));
- (void)removeContentRuleList:(WKContentRuleList *)contentRuleList API_AVAILABLE(macos(10.13), ios(11.0));
- (void)removeAllContentRuleLists API_AVAILABLE(macos(10.13), ios(11.0));

@end

NS_ASSUME_NONNULL_END
