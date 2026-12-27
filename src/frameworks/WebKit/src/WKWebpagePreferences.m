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

// The configuration objects of WKWebView that the stub framework offers, for builds without the webkit
// component: they keep what a program sets.

#import <Foundation/Foundation.h>
#import <objc/runtime.h>
#include <string.h>

typedef NSInteger WKContentMode;

@interface WKContentWorld : NSObject {
    NSString *_name;
}
@end

@implementation WKContentWorld

static WKContentWorld *namedWorld(Class cls, NSString *key, NSString *name)
{
    static NSMutableDictionary *worlds;
    static dispatch_once_t once;
    dispatch_once(&once, ^{ worlds = [NSMutableDictionary new]; });
    @synchronized (worlds) {
        WKContentWorld *world = [worlds objectForKey:key];
        if (world == nil) {
            world = [[[cls alloc] init] autorelease];
            world->_name = [name copy];
            [worlds setObject:world forKey:key];
        }
        return world;
    }
}

+ (WKContentWorld *)pageWorld
{
    return namedWorld(self, @"page", nil);
}

+ (WKContentWorld *)defaultClientWorld
{
    return namedWorld(self, @"client", nil);
}

+ (WKContentWorld *)worldWithName:(NSString *)name
{
    return namedWorld(self, [@"name:" stringByAppendingString:name], name);
}

- (NSString *)name
{
    return _name;
}

- (void)dealloc
{
    [_name release];
    [super dealloc];
}

@end

// Private, from the open-source WebKit (Source/WebKit/UIProcess/API/Cocoa/_WKCustomHeaderFields.h). It keeps only
// valid headers whose name starts with "X-". Measured on macOS 26.7.3.
// Test: tests/src/webkit_custom_header_fields.m

static BOOL isTokenCharacter(unichar c)
{
    return c > ' ' && c < 0x7f && strchr("\"(),/:;<=>?@[\\]{}", c) == NULL;
}

static BOOL isToken(NSString *name)
{
    for (NSUInteger i = 0; i < [name length]; i++) {
        if (!isTokenCharacter([name characterAtIndex:i])) {
            return NO;
        }
    }
    return [name length] != 0;
}

// A value is a row of tokens, quoted strings and comments in parentheses.
// QUIRK: any one character ends a token, even a line break or a delimiter. Two delimiters in a row are not valid,
// which also refuses URLs.
static BOOL isHeaderValue(NSString *value)
{
    enum { BETWEEN, TOKEN, QUOTED, COMMENT } state = BETWEEN;
    NSUInteger depth = 0;
    BOOL empty = YES;

    for (NSUInteger i = 0; i < [value length]; i++) {
        unichar c = [value characterAtIndex:i];
        if (state == TOKEN) {
            if (!isTokenCharacter(c)) {
                state = BETWEEN;
            }
        } else if (state == BETWEEN) {
            if (c == ' ' || c == '\t') {
                continue;
            }
            empty = NO;
            if (c == '(') {
                state = COMMENT;
                depth = 1;
            } else if (c == '"') {
                state = QUOTED;
            } else if (isTokenCharacter(c)) {
                state = TOKEN;
            } else {
                return NO;
            }
        } else {
            BOOL escaped = c == '\\';
            if (escaped) {
                if (++i == [value length]) {
                    return NO;
                }
                c = [value characterAtIndex:i];
            }
            if ((c < ' ' && c != '\t') || c == 0x7f || c > 0xff) {
                return NO;
            }
            if (escaped) {
                continue;
            }
            if (state == QUOTED && c == '"') {
                state = BETWEEN;
            } else if (state == COMMENT && c == '(') {
                depth++;
            } else if (state == COMMENT && c == ')' && --depth == 0) {
                state = BETWEEN;
            }
        }
    }
    return !empty && (state == BETWEEN || state == TOKEN);
}

@interface _WKCustomHeaderFields : NSObject {
    NSDictionary *_fields;
    NSArray *_thirdPartyDomains;
}
@end

@implementation _WKCustomHeaderFields

- (instancetype)init
{
    if ((self = [super init])) {
        _fields = [NSDictionary new];
        _thirdPartyDomains = [NSArray new];
    }
    return self;
}

- (void)dealloc
{
    [_fields release];
    [_thirdPartyDomains release];
    [super dealloc];
}

- (NSDictionary *)fields
{
    return _fields;
}

- (void)setFields:(NSDictionary *)fields
{
    NSCharacterSet *space = [NSCharacterSet characterSetWithCharactersInString:@" \t"];
    NSMutableDictionary *valid = [NSMutableDictionary dictionary];

    for (NSString *key in fields) {
        NSString *name = [key stringByTrimmingCharactersInSet:space];
        NSString *value = [[fields objectForKey:key] stringByTrimmingCharactersInSet:space];
        if ([[name lowercaseString] hasPrefix:@"x-"] && isToken(name) && isHeaderValue(value)) {
            [valid setObject:value forKey:name];
        }
    }
    [_fields release];
    _fields = [valid copy];
}

- (NSArray *)thirdPartyDomains
{
    return _thirdPartyDomains;
}

- (void)setThirdPartyDomains:(NSArray *)domains
{
    NSArray *copy = domains ? [domains copy] : [NSArray new];
    [_thirdPartyDomains release];
    _thirdPartyDomains = copy;
}

@end

// The preferences and the program never share an element.
static NSArray *copiesOf(NSArray *headers)
{
    NSMutableArray *copies = [NSMutableArray array];
    for (_WKCustomHeaderFields *header in headers) {
        _WKCustomHeaderFields *copy = [_WKCustomHeaderFields new];
        [copy setFields:[header fields]];
        [copy setThirdPartyDomains:[header thirdPartyDomains]];
        [copies addObject:copy];
        [copy release];
    }
    return copies;
}

@interface WKWebpagePreferences : NSObject <NSCopying> {
    WKContentMode _preferredContentMode;
    BOOL _allowsContentJavaScript;
    NSArray *_customHeaderFields;
}
@end

@implementation WKWebpagePreferences

- (instancetype)init
{
    if ((self = [super init])) {
        _allowsContentJavaScript = YES;
    }
    return self;
}

- (void)dealloc
{
    [_customHeaderFields release];
    [super dealloc];
}

- (WKContentMode)preferredContentMode
{
    return _preferredContentMode;
}

- (void)setPreferredContentMode:(WKContentMode)mode
{
    _preferredContentMode = mode;
}

- (BOOL)allowsContentJavaScript
{
    return _allowsContentJavaScript;
}

- (void)setAllowsContentJavaScript:(BOOL)allows
{
    _allowsContentJavaScript = allows;
}

// Kept, not sent: no page load here asks for them.
- (NSArray *)_customHeaderFields
{
    return copiesOf(_customHeaderFields);
}

- (void)_setCustomHeaderFields:(NSArray *)fields
{
    NSArray *copies = [copiesOf(fields) retain];
    [_customHeaderFields release];
    _customHeaderFields = copies;
}

- (id)copyWithZone:(NSZone *)zone
{
    WKWebpagePreferences *copy = [[[self class] allocWithZone:zone] init];
    copy->_preferredContentMode = _preferredContentMode;
    copy->_allowsContentJavaScript = _allowsContentJavaScript;
    [copy _setCustomHeaderFields:_customHeaderFields];
    return copy;
}

@end
