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
#import "UIKitPrivate.h"

/* The type identifiers of plain text and URLs (public UTIs). */
static NSString *const plainTextType = @"public.utf8-plain-text";

// The values were read from a Mac Catalyst process on macOS 27.3.
UIPasteboardOption const UIPasteboardOptionExpirationDate = @"expirationDate";
UIPasteboardOption const UIPasteboardOptionLocalOnly = @"localOnly";
NSString *const UIPasteboardTypeAutomatic = @"com.apple.uikit.type-automatic";
NSArray<NSString *> *UIPasteboardTypeListString;

__attribute__((constructor)) static void UIPasteboardInitializeTypeLists(void)
{
	UIPasteboardTypeListString = [[NSArray alloc] initWithObjects:@"public.utf8-plain-text", @"public.text", nil];
}
static NSString *const urlType = @"public.url";

@implementation UIPasteboard {
    UIMHPasteboard *_pasteboard;
}

- (instancetype)initWithPasteboard:(UIMHPasteboard *)pasteboard
{
    if ((self = [super init]))
        _pasteboard = pasteboard;
    return self;
}

+ (UIPasteboard *)generalPasteboard
{
    static UIPasteboard *general;
    static dispatch_once_t once;
    dispatch_once(&once, ^{ general = [[UIPasteboard alloc] initWithPasteboard:[UIMHPasteboard generalPasteboard]]; });
    return general;
}

+ (UIPasteboard *)pasteboardWithName:(NSString *)name create:(BOOL)create
{
    if (!create && ![[self existingNames] containsObject:name])
        return nil;
    [[self existingNames] addObject:name];
    return [[UIPasteboard alloc] initWithPasteboard:[UIMHPasteboard pasteboardWithName:name]];
}

+ (UIPasteboard *)pasteboardWithUniqueName
{
    UIMHPasteboard *pasteboard = [UIMHPasteboard pasteboardWithUniqueName];
    [[self existingNames] addObject:[pasteboard name]];
    return [[UIPasteboard alloc] initWithPasteboard:pasteboard];
}

+ (void)removePasteboardWithName:(NSString *)name
{
    [[self existingNames] removeObject:name];
    [[UIMHPasteboard pasteboardWithName:name] releaseGlobally];
}

// The names of the named pasteboards this process created or looked up, as the create: flag asks whether one exists.
+ (NSMutableSet *)existingNames
{
    static NSMutableSet *names;
    static dispatch_once_t once;
    dispatch_once(&once, ^{ names = [[NSMutableSet alloc] init]; });
    return names;
}

- (NSString *)name
{
    return [_pasteboard name];
}

- (NSInteger)changeCount
{
    return [_pasteboard changeCount];
}

- (NSInteger)numberOfItems
{
    return (NSInteger)[[_pasteboard items] count];
}

- (NSArray *)pasteboardTypes
{
    return [_pasteboard types];
}

- (BOOL)containsPasteboardTypes:(NSArray *)types
{
    NSArray *have = [self pasteboardTypes];
    for (NSString *type in types) {
        if (![have containsObject:type])
            return NO;
    }
    return YES;
}

- (NSData *)dataForPasteboardType:(NSString *)type
{
    return [_pasteboard dataForType:type];
}

- (id)valueForPasteboardType:(NSString *)type
{
    NSData *data = [_pasteboard dataForType:type];
    if (!data)
        return nil;
    if ([type isEqualToString:plainTextType] || [type isEqualToString:urlType]) {
        NSString *string = [[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding];
        return [type isEqualToString:urlType] ? [NSURL URLWithString:string] : string;
    }
    return data;
}

- (void)setData:(NSData *)data forPasteboardType:(NSString *)type
{
    [_pasteboard clearContents];
    [_pasteboard addItems:@[@{type: data}]];
}

- (void)setValue:(id)value forPasteboardType:(NSString *)type
{
    if ([value isKindOfClass:[NSData class]])
        [self setData:value forPasteboardType:type];
    else if ([value isKindOfClass:[NSURL class]])
        [self setData:[[value absoluteString] dataUsingEncoding:NSUTF8StringEncoding] forPasteboardType:type];
    else if ([value isKindOfClass:[NSString class]])
        [self setData:[value dataUsingEncoding:NSUTF8StringEncoding] forPasteboardType:type];
}

- (NSArray *)items
{
    return [_pasteboard items];
}

- (void)setItems:(NSArray *)items
{
    [_pasteboard clearContents];
    [self addItems:items ?: @[]];
}

/* URLs are stored as their absolute strings. */
- (void)addItems:(NSArray *)items
{
    NSMutableArray *converted = [NSMutableArray array];
    for (NSDictionary *entry in items) {
        NSMutableDictionary *item = [NSMutableDictionary dictionary];
        for (NSString *type in entry) {
            id value = entry[type];
            if ([value isKindOfClass:[NSURL class]])
                value = [value absoluteString];
            if ([value isKindOfClass:[NSString class]] || [value isKindOfClass:[NSData class]])
                item[type] = value;
        }
        [converted addObject:item];
    }
    [_pasteboard addItems:converted];
}

- (NSArray *)_stringsOfType:(NSString *)type
{
    NSMutableArray *strings = [NSMutableArray array];
    for (NSDictionary *item in [_pasteboard items]) {
        id value = item[type];
        if ([value isKindOfClass:[NSData class]])
            value = [[NSString alloc] initWithData:value encoding:NSUTF8StringEncoding];
        if ([value isKindOfClass:[NSString class]])
            [strings addObject:value];
    }
    return strings;
}

- (NSArray *)strings
{
    NSArray *strings = [self _stringsOfType:plainTextType];
    return [strings count] ? strings : nil;
}

- (void)setStrings:(NSArray *)strings
{
    [_pasteboard clearContents];
    NSMutableArray *items = [NSMutableArray array];
    for (NSString *string in strings)
        [items addObject:@{plainTextType: string}];
    [self addItems:items];
}

- (NSString *)string
{
    return [[self strings] firstObject];
}

- (void)setString:(NSString *)string
{
    [self setStrings:string ? @[string] : @[]];
}

- (NSArray *)URLs
{
    NSMutableArray *urls = [NSMutableArray array];
    for (NSString *string in [self _stringsOfType:urlType]) {
        NSURL *url = [NSURL URLWithString:string];
        if (url)
            [urls addObject:url];
    }
    return [urls count] ? urls : nil;
}

- (void)setURLs:(NSArray *)urls
{
    [_pasteboard clearContents];
    NSMutableArray *items = [NSMutableArray array];
    for (NSURL *url in urls)
        [items addObject:@{urlType: url}];
    [self addItems:items];
}

- (NSURL *)URL
{
    return [[self URLs] firstObject];
}

- (void)setURL:(NSURL *)url
{
    [self setURLs:url ? @[url] : @[]];
}

- (BOOL)hasStrings
{
    return [self strings] != nil;
}

- (BOOL)hasURLs
{
    return [self URLs] != nil;
}

@end
