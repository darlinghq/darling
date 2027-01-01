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

// Private classes of the open-source WebKitLegacy that need no AppKit, for the macOS framework and for
// the Mac Catalyst WebKitLegacy. Values were measured on macOS 26.7.3.
// Test: tests/src/legacy_webkit_mail_classes.m

#import <Foundation/Foundation.h>
#include <dispatch/dispatch.h>
#import "WKStubForwarding.h"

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
