/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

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

#import <AppKit/AppKit.h>

@class WebIconDatabasePrivate;

extern NSString *WebIconDatabaseDidAddIconNotification;
extern NSString *WebIconDatabaseDidRemoveAllIconsNotification;
extern NSString *WebIconNotificationUserInfoURLKey;
extern NSString *WebIconDatabaseDirectoryDefaultsKey;

extern NSSize WebIconSmallSize;     // 16 x 16
extern NSSize WebIconMediumSize;    // 32 x 32
extern NSSize WebIconLargeSize;     // 128 x 128

// The icons of the sites shown, by page URL.
@interface WebIconDatabase : NSObject {
@private
    WebIconDatabasePrivate *_private;
}
+ (WebIconDatabase *)sharedIconDatabase;
- (NSImage *)iconForURL:(NSString *)URL withSize:(NSSize)size;
- (NSImage *)iconForURL:(NSString *)URL withSize:(NSSize)size cache:(BOOL)cache;
- (NSString *)iconURLForURL:(NSString *)URL;
- (NSImage *)defaultIconWithSize:(NSSize)size;
- (NSImage *)defaultIconForURL:(NSString *)URL withSize:(NSSize)size;
- (void)retainIconForURL:(NSString *)URL;
- (void)releaseIconForURL:(NSString *)URL;
+ (void)delayDatabaseCleanup;
+ (void)allowDatabaseCleanup;
- (void)setDelegate:(id)delegate;
- (id)delegate;
@end
