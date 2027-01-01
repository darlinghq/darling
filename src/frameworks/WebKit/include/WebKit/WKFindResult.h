/*
 Copyright (C) 2026 Lubos Dolezel
 Darling is free software under the GNU GPL version 3 or later.
*/

#import <Foundation/Foundation.h>

API_AVAILABLE(macos(10.15.4), ios(13.4))
@interface WKFindResult : NSObject
- (instancetype)init NS_UNAVAILABLE;
@property (nonatomic, readonly) BOOL matchFound;
@end
