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
#import <UIKit/UIPasteboard.h>

@implementation UIPasteboard {
    NSPasteboard *_pasteboard;
}

- (instancetype)initWithPasteboard:(NSPasteboard *)pasteboard
{
    if ((self = [super init]))
        _pasteboard = pasteboard;
    return self;
}

+ (UIPasteboard *)generalPasteboard
{
    static UIPasteboard *general;
    static dispatch_once_t once;
    dispatch_once(&once, ^{ general = [[UIPasteboard alloc] initWithPasteboard:[NSPasteboard generalPasteboard]]; });
    return general;
}

+ (UIPasteboard *)pasteboardWithName:(NSString *)name create:(BOOL)create
{
    if (!create && ![[self existingNames] containsObject:name])
        return nil;
    [[self existingNames] addObject:name];
    return [[UIPasteboard alloc] initWithPasteboard:[NSPasteboard pasteboardWithName:name]];
}

+ (UIPasteboard *)pasteboardWithUniqueName
{
    NSPasteboard *pasteboard = [NSPasteboard pasteboardWithUniqueName];
    [[self existingNames] addObject:[pasteboard name]];
    return [[UIPasteboard alloc] initWithPasteboard:pasteboard];
}

+ (void)removePasteboardWithName:(NSString *)name
{
    [[self existingNames] removeObject:name];
    [[NSPasteboard pasteboardWithName:name] releaseGlobally];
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
    return (NSInteger)[[_pasteboard pasteboardItems] count];
}

- (NSArray *)pasteboardTypes
{
    return [_pasteboard types] ?: @[];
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
    if ([type isEqualToString:NSPasteboardTypeString] || [type isEqualToString:NSPasteboardTypeURL]) {
        NSString *string = [[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding];
        return [type isEqualToString:NSPasteboardTypeURL] ? [NSURL URLWithString:string] : string;
    }
    return data;
}

- (void)setData:(NSData *)data forPasteboardType:(NSString *)type
{
    [_pasteboard clearContents];
    NSPasteboardItem *item = [[NSPasteboardItem alloc] init];
    [item setData:data forType:type];
    [_pasteboard writeObjects:@[item]];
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
    NSMutableArray *items = [NSMutableArray array];
    for (NSPasteboardItem *item in [_pasteboard pasteboardItems]) {
        NSMutableDictionary *entry = [NSMutableDictionary dictionary];
        for (NSString *type in [item types]) {
            id value = [item dataForType:type];
            if ([type isEqualToString:NSPasteboardTypeString])
                value = [item stringForType:type];
            if (value)
                entry[type] = value;
        }
        [items addObject:entry];
    }
    return items;
}

- (void)setItems:(NSArray *)items
{
    [_pasteboard clearContents];
    [self addItems:items ?: @[]];
}

- (void)addItems:(NSArray *)items
{
    NSMutableArray *objects = [NSMutableArray array];
    for (NSDictionary *entry in items) {
        NSPasteboardItem *item = [[NSPasteboardItem alloc] init];
        for (NSString *type in entry) {
            id value = entry[type];
            if ([value isKindOfClass:[NSString class]])
                [item setString:value forType:type];
            else if ([value isKindOfClass:[NSData class]])
                [item setData:value forType:type];
            else if ([value isKindOfClass:[NSURL class]])
                [item setString:[value absoluteString] forType:type];
        }
        [objects addObject:item];
    }
    [_pasteboard writeObjects:objects];
}

- (NSArray *)strings
{
    NSMutableArray *strings = [NSMutableArray array];
    for (NSPasteboardItem *item in [_pasteboard pasteboardItems]) {
        NSString *string = [item stringForType:NSPasteboardTypeString];
        if (string)
            [strings addObject:string];
    }
    return [strings count] ? strings : nil;
}

- (void)setStrings:(NSArray *)strings
{
    [_pasteboard clearContents];
    NSMutableArray *items = [NSMutableArray array];
    for (NSString *string in strings)
        [items addObject:@{NSPasteboardTypeString: string}];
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
    for (NSPasteboardItem *item in [_pasteboard pasteboardItems]) {
        NSString *string = [item stringForType:NSPasteboardTypeURL];
        NSURL *url = string ? [NSURL URLWithString:string] : nil;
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
        [items addObject:@{NSPasteboardTypeURL: url}];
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
