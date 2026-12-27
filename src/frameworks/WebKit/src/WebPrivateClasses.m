/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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

// Private classes of the open-source WebKitLegacy that Mail links. Values were measured on macOS 26.7.3.
// Test: tests/src/legacy_webkit_mail_classes.m
#import <AppKit/AppKit.h>
#import <Foundation/Foundation.h>
#include <dispatch/dispatch.h>
#import "WKStubForwarding.h"

@interface NSObject (WebKitPolicy)
- (void)use;
- (void)ignore;
@end

@interface WebCache : NSObject
@end

// Nothing is cached here.
@implementation WebCache

static BOOL cacheDisabled;

WK_FORWARD_UNIMPLEMENTED_SELECTORS

// Counts, sizes, live sizes and decoded sizes
+ (NSArray *)statistics
{
    NSNumber *none = [NSNumber numberWithInt:0];
    NSDictionary *kinds = [NSDictionary dictionaryWithObjectsAndKeys:none, @"Images", none, @"CSS", none, @"XSL", none, @"JavaScript", nil];
    return [NSArray arrayWithObjects:kinds, kinds, kinds, kinds, nil];
}

+ (void)empty
{
}

+ (void)setDisabled:(BOOL)disabled
{
    cacheDisabled = disabled;
}

+ (BOOL)isDisabled
{
    return cacheDisabled;
}

@end

@protocol WebPolicyDelegate <NSObject>
@end

@interface WebDefaultPolicyDelegate : NSObject <WebPolicyDelegate>
@end

@implementation WebDefaultPolicyDelegate

WK_FORWARD_UNIMPLEMENTED_SELECTORS

static BOOL isOneOf(NSString *name, NSString *names)
{
    return [[names componentsSeparatedByString:@" "] containsObject:name];
}

// The types that macOS 26.7.3 shows, of about 60 tried
static BOOL canShow(NSString *type)
{
    type = [type lowercaseString];
    if ([type hasPrefix:@"text/"]) {
        return !isOneOf([type substringFromIndex:5], @"calendar x-calendar x-vcalendar vcalendar vcard x-vcard directory ldif "
            "qif x-qif x-csv x-vcf rtf");
    }
    if ([type hasPrefix:@"image/"]) {
        return isOneOf([type substringFromIndex:6], @"png jpeg jpg pjpeg gif tiff bmp x-icon vnd.microsoft.icon svg+xml webp "
            "heic heif avif");
    }
    return isOneOf(type, @"application/pdf application/xhtml+xml application/xml application/json application/javascript "
        "application/x-javascript application/rss+xml application/atom+xml application/x-webarchive multipart/x-mixed-replace "
        "audio/mpeg video/mp4 video/quicktime");
}

+ (instancetype)sharedPolicyDelegate
{
    static id shared;
    static dispatch_once_t once;
    dispatch_once(&once, ^{ shared = [self new]; });
    return shared;
}

- (void)webView:(id)webView decidePolicyForMIMEType:(NSString *)type request:(NSURLRequest *)request frame:(id)frame
    decisionListener:(id)listener
{
    BOOL isDirectory = NO, exists = YES;
    if ([[request URL] isFileURL]) {
        exists = [[NSFileManager defaultManager] fileExistsAtPath:[[request URL] path] isDirectory:&isDirectory];
    }
    if (exists && !isDirectory && canShow(type)) {
        [listener use];
    } else {
        [listener ignore];
    }
}

// What WebKit cannot load goes to the program that can.
- (void)webView:(id)webView decidePolicyForNavigationAction:(NSDictionary *)action request:(NSURLRequest *)request
    frame:(id)frame decisionListener:(id)listener
{
    // WebKit itself loads two schemes and whatever a plug-in asks for.
    enum { kNavigationTypePlugInRequest = 6 };
    NSString *scheme = [[[request URL] scheme] lowercaseString];
    if ([NSURLConnection canHandleRequest:request] || [scheme isEqualToString:@"applewebdata"] || [scheme isEqualToString:@"blob"] ||
        [[action objectForKey:@"WebActionNavigationTypeKey"] intValue] == kNavigationTypePlugInRequest) {
        [listener use];
        return;
    }
    if (![[request URL] isFileURL]) {
        [[NSWorkspace sharedWorkspace] openURL:[request URL]];
    }
    [listener ignore];
}

- (void)webView:(id)webView decidePolicyForNewWindowAction:(NSDictionary *)action request:(NSURLRequest *)request
    newFrameName:(NSString *)name decisionListener:(id)listener
{
    [listener use];
}

- (void)webView:(id)webView unableToImplementPolicyWithError:(NSError *)error frame:(id)frame
{
}

@end

@interface WebScriptWorld : NSObject
@end

@implementation WebScriptWorld

WK_FORWARD_UNIMPLEMENTED_SELECTORS

+ (WebScriptWorld *)standardWorld
{
    static id standard;
    static dispatch_once_t once;
    dispatch_once(&once, ^{ standard = [WebScriptWorld new]; });
    return standard;
}

+ (WebScriptWorld *)world
{
    return [[self new] autorelease];
}

- (void)unregisterWorld
{
}

@end

@interface WebTextIterator : NSObject
@end

// Ranges of the document have no text here, so an iterator is at its end from the start.
@implementation WebTextIterator

WK_FORWARD_UNIMPLEMENTED_SELECTORS

- (instancetype)initWithRange:(id)range
{
    return [self init];
}

- (void)advance
{
}

- (BOOL)atEnd
{
    return YES;
}

- (NSUInteger)currentTextLength
{
    return 0;
}

@end

@interface WebURLsWithTitles : NSObject
@end

// A pasteboard entry of two lists, URL strings and titles
@implementation WebURLsWithTitles

static NSString *const URLsWithTitlesType = @"WebURLsWithTitlesPboardType";

+ (NSArray *)arrayWithIFURLsWithTitlesPboardType
{
    static NSArray *types;
    static dispatch_once_t once;
    dispatch_once(&once, ^{ types = [[NSArray alloc] initWithObjects:URLsWithTitlesType, nil]; });
    return types;
}

// Writes only when the type has been declared. Titles that do not match the URLs in number become empty.
+ (void)writeURLs:(NSArray *)URLs andTitles:(NSArray *)titles toPasteboard:(NSPasteboard *)pasteboard
{
    if ([URLs count] == 0 || ![[pasteboard types] containsObject:URLsWithTitlesType]) {
        return;
    }
    NSMutableArray *strings = [NSMutableArray array], *trimmed = [NSMutableArray array];
    BOOL matches = [titles count] == [URLs count];
    for (NSUInteger i = 0; i < [URLs count]; i++) {
        [strings addObject:[[URLs objectAtIndex:i] absoluteString]];
        [trimmed addObject:matches ? [[titles objectAtIndex:i]
            stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceAndNewlineCharacterSet]] : @""];
    }
    [pasteboard setPropertyList:[NSArray arrayWithObjects:strings, trimmed, nil] forType:URLsWithTitlesType];
}

+ (NSArray *)list:(NSUInteger)index fromPasteboard:(NSPasteboard *)pasteboard
{
    if (![[pasteboard types] containsObject:URLsWithTitlesType]) {
        return nil;
    }
    NSArray *lists = [pasteboard propertyListForType:URLsWithTitlesType];
    if (![lists isKindOfClass:[NSArray class]] || [lists count] <= index) {
        return nil;
    }
    NSArray *list = [lists objectAtIndex:index];
    return [list isKindOfClass:[NSArray class]] ? list : nil;
}

+ (NSArray *)titlesFromPasteboard:(NSPasteboard *)pasteboard
{
    return [self list:1 fromPasteboard:pasteboard];
}

// One URL for each title, so a list with an entry that is no URL is not used at all.
+ (NSArray *)URLsFromPasteboard:(NSPasteboard *)pasteboard
{
    NSArray *strings = [self list:0 fromPasteboard:pasteboard];
    if (strings == nil) {
        return nil;
    }
    NSMutableArray *URLs = [NSMutableArray array];
    for (NSString *string in strings) {
        NSURL *URL = [string isKindOfClass:[NSString class]] ? [NSURL URLWithString:string] : nil;
        if (URL == nil) {
            return nil;
        }
        [URLs addObject:URL];
    }
    return URLs;
}

@end

@interface WebDynamicScrollBarsView : NSScrollView {
    BOOL _horizontalForbidden, _horizontalHidden, _verticalHidden, _updating;
}
@end

// The scroll view of a web page: it has scrollers only while the document is larger than the view.
@implementation WebDynamicScrollBarsView

WK_FORWARD_UNIMPLEMENTED_SELECTORS

- (void)updateScrollers
{
    if (_updating) {
        return;
    }
    _updating = YES;
    NSSize document = [[self documentView] frame].size, room = [self bounds].size;
    BOOL horizontal = !_horizontalForbidden && !_horizontalHidden && document.width > room.width;
    BOOL vertical = !_verticalHidden && document.height > room.height;
    if (horizontal != [self hasHorizontalScroller] || vertical != [self hasVerticalScroller]) {
        [self setHasHorizontalScroller:horizontal];
        [self setHasVerticalScroller:vertical];
        [self tile];
    }
    _updating = NO;
}

- (void)reflectScrolledClipView:(NSClipView *)clipView
{
    if (clipView == [self contentView]) {
        [self updateScrollers];
    }
    [super reflectScrolledClipView:clipView];
}

- (BOOL)allowsHorizontalScrolling
{
    return !_horizontalForbidden;
}

- (void)setAllowsHorizontalScrolling:(BOOL)allows
{
    _horizontalForbidden = !allows;
    [self updateScrollers];
}

- (BOOL)allowsVerticalScrolling
{
    return YES;
}

- (void)setAlwaysHideHorizontalScroller:(BOOL)hide
{
    _horizontalHidden = hide;
    [self updateScrollers];
}

- (void)setAlwaysHideVerticalScroller:(BOOL)hide
{
    _verticalHidden = hide;
    [self updateScrollers];
}

// Scrollers never overlap the content here.
- (void)setAllowsScrollersToOverlapContent:(BOOL)allows
{
}

@end
