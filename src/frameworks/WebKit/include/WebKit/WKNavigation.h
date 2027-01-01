/*
 Copyright (C) 2026 Lubos Dolezel
 Darling is free software under the GNU GPL version 3 or later.
*/

#import <Foundation/Foundation.h>
#import <TargetConditionals.h>

// Identifies one navigation; the web view's delegate receives it with each progress callback.
#if defined(DARLING_WEBKIT_UIKIT) || TARGET_OS_MACCATALYST || TARGET_OS_IPHONE
#import <WebKit/WKWebpagePreferences.h>
#endif

NS_ASSUME_NONNULL_BEGIN

@interface WKNavigation : NSObject
#if defined(DARLING_WEBKIT_UIKIT) || TARGET_OS_MACCATALYST || TARGET_OS_IPHONE
@property (nonatomic, readonly) WKContentMode effectiveContentMode API_AVAILABLE(ios(13.0));
#endif
@end

NS_ASSUME_NONNULL_END
