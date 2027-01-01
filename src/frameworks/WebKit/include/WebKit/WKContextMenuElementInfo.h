/*
 Copyright (C) 2026 Lubos Dolezel
 Darling is free software under the GNU GPL version 3 or later.
*/

#import <Foundation/Foundation.h>
#import <TargetConditionals.h>

#if defined(DARLING_WEBKIT_UIKIT) || TARGET_OS_MACCATALYST || TARGET_OS_IPHONE

API_AVAILABLE(ios(13.0))
@interface WKContextMenuElementInfo : NSObject
- (instancetype)init NS_UNAVAILABLE;
@property (nonatomic, readonly, nullable) NSURL *linkURL;
@end
#endif
