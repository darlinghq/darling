/*
 This file is part of Darling.

 Copyright (C) 2017 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#include <Foundation/Foundation.h>

typedef NS_ENUM(NSInteger, WKCookiePolicy) {
    WKCookiePolicyAllow,
    WKCookiePolicyDisallow,
} API_AVAILABLE(macos(14.0), ios(17.0));

@class WKHTTPCookieStore;

API_AVAILABLE(macos(10.13), ios(11.0))
@protocol WKHTTPCookieStoreObserver <NSObject>
@optional
- (void)cookiesDidChangeInCookieStore:(WKHTTPCookieStore *)cookieStore;
@end

API_AVAILABLE(macos(10.13), ios(11.0))
@interface WKHTTPCookieStore : NSObject
- (instancetype)init NS_UNAVAILABLE;
#if __BLOCKS__
- (void)getAllCookies:(void (^)(NSArray<NSHTTPCookie *> *))completionHandler;
- (void)setCookie:(NSHTTPCookie *)cookie completionHandler:(void (^ _Nullable)(void))completionHandler;
- (void)setCookies:(NSArray<NSHTTPCookie *> *)cookies completionHandler:(void (^ _Nullable)(void))completionHandler API_AVAILABLE(macos(26.0), ios(26.0));
- (void)deleteCookie:(NSHTTPCookie *)cookie completionHandler:(void (^ _Nullable)(void))completionHandler;
- (void)setCookiePolicy:(WKCookiePolicy)policy completionHandler:(void (^ _Nullable)(void))completionHandler API_AVAILABLE(macos(14.0), ios(17.0));
- (void)getCookiePolicy:(void (^)(WKCookiePolicy))completionHandler API_AVAILABLE(macos(14.0), ios(17.0));
#endif
- (void)addObserver:(id<WKHTTPCookieStoreObserver>)observer;
- (void)removeObserver:(id<WKHTTPCookieStoreObserver>)observer;
@end
