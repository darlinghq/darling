/*
 Copyright (C) 2026 Lubos Dolezel
 Darling is free software under the GNU GPL version 3 or later.
*/

#import <Foundation/Foundation.h>

@class WKScriptMessage, WKUserContentController;

API_AVAILABLE(macos(11.0), ios(14.0))
@protocol WKScriptMessageHandlerWithReply <NSObject>
#if __BLOCKS__
- (void)userContentController:(WKUserContentController *)userContentController didReceiveScriptMessage:(WKScriptMessage *)message replyHandler:(void (^)(id _Nullable reply, NSString * _Nullable errorMessage))replyHandler;
#endif
@end
