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

// The icons that came with the pages of this process, in memory only: the runner's WebKit keeps the files in its
// cache, and a page brings its icon again when it is loaded.

#import <WebKit/WebIconDatabase.h>
#import "WebViewInternal.h"

NSString *WebIconDatabaseDidAddIconNotification = @"WebIconDatabaseDidAddIconNotification";
NSString *WebIconDatabaseDidRemoveAllIconsNotification = @"WebIconDatabaseDidRemoveAllIconsNotification";
NSString *WebIconNotificationUserInfoURLKey = @"WebIconNotificationUserInfoURLKey";
NSString *WebIconDatabaseDirectoryDefaultsKey = @"WebIconDatabaseDirectoryDefaultsKey";

NSSize WebIconSmallSize = { 16, 16 };
NSSize WebIconMediumSize = { 32, 32 };
NSSize WebIconLargeSize = { 128, 128 };

// The pages whose icons are kept at most, besides those retained.
#define WKR_ICON_MAX 1000

@interface WebIconDatabasePrivate : NSObject {
@public
    NSMutableDictionary *icons;        // page URL -> NSImage
    NSMutableDictionary *iconURLs;     // page URL -> string
    NSMutableArray *order;             // page URLs, oldest first
    NSCountedSet *retained;            // page URLs
    id delegate;                       // not retained
}
@end

@implementation WebIconDatabasePrivate
- (id)init {
    self = [super init];
    if (self != nil) {
        icons = [[NSMutableDictionary alloc] init];
        iconURLs = [[NSMutableDictionary alloc] init];
        order = [[NSMutableArray alloc] init];
        retained = [[NSCountedSet alloc] init];
    }
    return self;
}

- (void)dealloc {
    [icons release];
    [iconURLs release];
    [order release];
    [retained release];
    [super dealloc];
}
@end

static NSImage *sizedCopy(NSImage *icon, NSSize size) {
    NSImage *copy = [[icon copy] autorelease];
    [copy setScalesWhenResized:YES];
    [copy setSize:size];
    return copy;
}

@implementation WebIconDatabase

+ (WebIconDatabase *)sharedIconDatabase {
    static WebIconDatabase *database;
    if (database == nil) {
        database = [[WebIconDatabase alloc] init];
    }
    return database;
}

- (id)init {
    self = [super init];
    if (self != nil) {
        _private = [[WebIconDatabasePrivate alloc] init];
    }
    return self;
}

- (void)dealloc {
    [_private release];
    [super dealloc];
}

- (NSImage *)iconForURL:(NSString *)URL withSize:(NSSize)size {
    return [self iconForURL:URL withSize:size cache:YES];
}

- (NSImage *)iconForURL:(NSString *)URL withSize:(NSSize)size cache:(BOOL)cache {
    NSImage *icon = URL != nil ? [_private->icons objectForKey:URL] : nil;
    (void)cache;
    return icon != nil ? sizedCopy(icon, size) : [self defaultIconForURL:URL withSize:size];
}

- (NSString *)iconURLForURL:(NSString *)URL {
    return URL != nil ? [_private->iconURLs objectForKey:URL] : nil;
}

// A page with a folded corner.
- (NSImage *)defaultIconWithSize:(NSSize)size {
    static NSImage *page;
    if (page == nil) {
        NSBezierPath *path = [NSBezierPath bezierPath];
        NSImage *image = [[NSImage alloc] initWithSize:NSMakeSize(16, 16)];
        [image lockFocus];
        [path moveToPoint:NSMakePoint(2.5, 0.5)];
        [path lineToPoint:NSMakePoint(2.5, 15.5)];
        [path lineToPoint:NSMakePoint(9.5, 15.5)];
        [path lineToPoint:NSMakePoint(13.5, 11.5)];
        [path lineToPoint:NSMakePoint(13.5, 0.5)];
        [path closePath];
        [[NSColor whiteColor] set];
        [path fill];
        [path moveToPoint:NSMakePoint(9.5, 15.5)];
        [path lineToPoint:NSMakePoint(9.5, 11.5)];
        [path lineToPoint:NSMakePoint(13.5, 11.5)];
        [[NSColor grayColor] set];
        [path stroke];
        [image unlockFocus];
        page = image;
    }
    return sizedCopy(page, size);
}

- (NSImage *)defaultIconForURL:(NSString *)URL withSize:(NSSize)size {
    (void)URL;
    return [self defaultIconWithSize:size];
}

- (void)retainIconForURL:(NSString *)URL {
    if (URL != nil) {
        [_private->retained addObject:URL];
    }
}

- (void)releaseIconForURL:(NSString *)URL {
    if (URL != nil) {
        [_private->retained removeObject:URL];
    }
}

// Nothing is removed from disk here, so there is nothing to hold up.
+ (void)delayDatabaseCleanup {
}

+ (void)allowDatabaseCleanup {
}

- (void)setDelegate:(id)delegate { _private->delegate = delegate; }
- (id)delegate { return _private->delegate; }

- (void)_setIcon:(NSImage *)icon iconURL:(NSString *)iconURL forURL:(NSString *)URL {
    NSUInteger i = 0;
    if (icon == nil || URL == nil) {
        return;
    }
    URL = [[URL copy] autorelease];
    [_private->order removeObject:URL];
    while ([_private->order count] >= WKR_ICON_MAX && i < [_private->order count]) {
        NSString *old = [[[_private->order objectAtIndex:i] retain] autorelease];
        if ([_private->retained containsObject:old]) {
            i++;
            continue;
        }
        [_private->order removeObjectAtIndex:i];
        [_private->icons removeObjectForKey:old];
        [_private->iconURLs removeObjectForKey:old];
    }
    [_private->order addObject:URL];
    [_private->icons setObject:icon forKey:URL];
    if (iconURL != nil) {
        [_private->iconURLs setObject:iconURL forKey:URL];
    } else {
        [_private->iconURLs removeObjectForKey:URL];
    }
    [[NSNotificationCenter defaultCenter] postNotificationName:WebIconDatabaseDidAddIconNotification object:self
        userInfo:[NSDictionary dictionaryWithObject:URL forKey:WebIconNotificationUserInfoURLKey]];
}

@end
