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

/* UIPasteboard+ItemProviders.m */
@interface UIPasteboard (UIKitPendingItemProviders)
- (NSArray<NSArray<NSString *> *> *)_pendingItemTypes;
@end

/* The type identifiers of plain text and URLs (public UTIs). */
static NSString *const plainTextType = @"public.utf8-plain-text";

// The values were read from a Mac Catalyst process on macOS 27.3.
UIPasteboardOption const UIPasteboardOptionExpirationDate = @"expirationDate";
UIPasteboardOption const UIPasteboardOptionLocalOnly = @"localOnly";
UIPasteboardOption const UIPasteboardOptionConcealed = @"concealed";
UIPasteboardName const UIPasteboardNameGeneral = @"com.apple.UIKit.pboard.general";
NSString *const UIPasteboardNameFind = @"com.apple.UIKit.pboard.find";
NSNotificationName const UIPasteboardChangedNotification = @"UIPasteboardChangedNotification";
NSNotificationName const UIPasteboardRemovedNotification = @"UIPasteboardRemovedNotification";
NSString *const UIPasteboardChangedTypesAddedKey = @"UIPasteboardChangedTypesAddedKey";
NSString *const UIPasteboardChangedTypesRemovedKey = @"UIPasteboardChangedTypesRemovedKey";
UIPasteboardDetectionPattern const UIPasteboardDetectionPatternProbableWebURL = @"com.apple.uikit.pasteboard-detection-pattern.probable-web-url";
UIPasteboardDetectionPattern const UIPasteboardDetectionPatternProbableWebSearch = @"com.apple.uikit.pasteboard-detection-pattern.probable-web-search";
UIPasteboardDetectionPattern const UIPasteboardDetectionPatternNumber = @"com.apple.uikit.pasteboard-detection-pattern.number";
UIPasteboardDetectionPattern const UIPasteboardDetectionPatternLink = @"com.apple.uikit.pasteboard-detection-pattern.dd.link";
UIPasteboardDetectionPattern const UIPasteboardDetectionPatternPhoneNumber = @"com.apple.uikit.pasteboard-detection-pattern.dd.phone";
UIPasteboardDetectionPattern const UIPasteboardDetectionPatternEmailAddress = @"com.apple.uikit.pasteboard-detection-pattern.dd.email";
UIPasteboardDetectionPattern const UIPasteboardDetectionPatternPostalAddress = @"com.apple.uikit.pasteboard-detection-pattern.dd.address";
UIPasteboardDetectionPattern const UIPasteboardDetectionPatternCalendarEvent = @"com.apple.uikit.pasteboard-detection-pattern.dd.event";
UIPasteboardDetectionPattern const UIPasteboardDetectionPatternShipmentTrackingNumber = @"com.apple.uikit.pasteboard-detection-pattern.dd.shipment";
UIPasteboardDetectionPattern const UIPasteboardDetectionPatternFlightNumber = @"com.apple.uikit.pasteboard-detection-pattern.dd.flight";
UIPasteboardDetectionPattern const UIPasteboardDetectionPatternMoneyAmount = @"com.apple.uikit.pasteboard-detection-pattern.dd.money";
NSArray<NSString *> *UIPasteboardTypeListURL;
NSArray<NSString *> *UIPasteboardTypeListImage;
NSArray<NSString *> *UIPasteboardTypeListColor;

/* The type of the colors this pasteboard stores (an array of RGBA components). */
static NSString *const colorType = @"com.apple.uikit.color";
NSString *const UIPasteboardTypeAutomatic = @"com.apple.uikit.type-automatic";
NSArray<NSString *> *UIPasteboardTypeListString;

__attribute__((constructor)) static void UIPasteboardInitializeTypeLists(void)
{
	UIPasteboardTypeListString = [[NSArray alloc] initWithObjects:@"public.utf8-plain-text", @"public.text", nil];
	UIPasteboardTypeListURL = [[NSArray alloc] initWithObjects:@"public.url", nil];
	UIPasteboardTypeListImage = [[NSArray alloc] initWithObjects:@"public.png", @"public.jpeg", @"com.compuserve.gif",
		@"com.apple.uikit.image", nil];
	UIPasteboardTypeListColor = [[NSArray alloc] initWithObjects:@"com.apple.uikit.color", nil];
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
    UIPasteboard *pasteboard = [[UIPasteboard alloc] initWithPasteboard:[UIMHPasteboard pasteboardWithName:name]];
    [pasteboard->_pasteboard releaseGlobally];
    [[NSNotificationCenter defaultCenter] postNotificationName:UIPasteboardRemovedNotification object:pasteboard];
}

- (void)_changed
{
    [[NSNotificationCenter defaultCenter] postNotificationName:UIPasteboardChangedNotification object:self];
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
    NSArray *pending = [self _pendingItemTypes];
    return (NSInteger)[pending ?: [_pasteboard items] count];
}

- (NSArray *)pasteboardTypes
{
    NSArray *pending = [self _pendingItemTypes];
    if (pending == nil)
        return [_pasteboard types];
    NSMutableOrderedSet *types = [NSMutableOrderedSet orderedSet];
    for (NSArray *itemTypes in pending)
        [types addObjectsFromArray:itemTypes];
    return [types array];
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
    [self _changed];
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

/* The host pasteboard has no expiry and no local-only mode: items with an
 * expiration date are removed at that time unless the contents changed. */
- (void)setItems:(NSArray *)items options:(NSDictionary *)options
{
    [self setItems:items];
    NSDate *expiration = options[UIPasteboardOptionExpirationDate];
    if (![expiration isKindOfClass:[NSDate class]])
        return;
    NSInteger count = [self changeCount];
    __weak UIPasteboard *weakSelf = self;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(MAX(0, [expiration timeIntervalSinceNow]) * NSEC_PER_SEC)),
        dispatch_get_main_queue(), ^{
            if ([weakSelf changeCount] == count)
                [weakSelf setItems:@[]];
        });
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
    [self _changed];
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
    NSMutableArray *strings = [NSMutableArray array];
    for (NSDictionary *item in [_pasteboard items]) {
        id value = item[plainTextType] ?: item[urlType];
        if ([value isKindOfClass:[NSData class]])
            value = [[NSString alloc] initWithData:value encoding:NSUTF8StringEncoding];
        if ([value isKindOfClass:[NSString class]])
            [strings addObject:value];
    }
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

- (BOOL)isPersistent { return YES; }
- (void)setPersistent:(BOOL)persistent { }

#pragma mark - Images and colors

static NSData *colorData(UIColor *color)
{
    CGFloat r = 0, g = 0, b = 0, a = 0, white = 0;
    if (![color getRed:&r green:&g blue:&b alpha:&a]) {
        if (![color getWhite:&white alpha:&a])
            return nil;
        r = g = b = white;
    }
    return [NSPropertyListSerialization dataWithPropertyList:@[@(r), @(g), @(b), @(a)]
        format:NSPropertyListBinaryFormat_v1_0 options:0 error:NULL];
}

static UIColor *colorFromData(NSData *data)
{
    NSArray *c = [NSPropertyListSerialization propertyListWithData:data options:0 format:NULL error:NULL];
    if (![c isKindOfClass:[NSArray class]] || [c count] != 4)
        return nil;
    return [UIColor colorWithRed:[c[0] doubleValue] green:[c[1] doubleValue] blue:[c[2] doubleValue] alpha:[c[3] doubleValue]];
}

- (NSArray *)images
{
    NSMutableArray *images = [NSMutableArray array];
    for (NSDictionary *item in [_pasteboard items]) {
        for (NSString *type in UIPasteboardTypeListImage) {
            NSData *data = item[type];
            UIImage *image = [data isKindOfClass:[NSData class]] ? [UIImage imageWithData:data] : nil;
            if (image != nil) {
                [images addObject:image];
                break;
            }
        }
    }
    return [images count] ? images : nil;
}

- (void)setImages:(NSArray *)images
{
    NSMutableArray *items = [NSMutableArray array];
    for (UIImage *image in images) {
        NSData *data = UIImagePNGRepresentation(image);
        if (data != nil)
            [items addObject:@{@"public.png": data}];
    }
    [self setItems:items];
}

- (UIImage *)image { return [[self images] firstObject]; }
- (void)setImage:(UIImage *)image { [self setImages:image ? @[image] : @[]]; }
- (BOOL)hasImages { return [self images] != nil; }

- (NSArray *)colors
{
    NSMutableArray *colors = [NSMutableArray array];
    for (NSDictionary *item in [_pasteboard items]) {
        NSData *data = item[colorType];
        UIColor *color = [data isKindOfClass:[NSData class]] ? colorFromData(data) : nil;
        if (color != nil)
            [colors addObject:color];
    }
    return [colors count] ? colors : nil;
}

- (void)setColors:(NSArray *)colors
{
    NSMutableArray *items = [NSMutableArray array];
    for (UIColor *color in colors) {
        NSData *data = colorData(color);
        if (data != nil)
            [items addObject:@{colorType: data}];
    }
    [self setItems:items];
}

- (UIColor *)color { return [[self colors] firstObject]; }
- (void)setColor:(UIColor *)color { [self setColors:color ? @[color] : @[]]; }
- (BOOL)hasColors { return [self colors] != nil; }

#pragma mark - Item sets

- (NSArray<NSDictionary *> *)_itemsInSet:(NSIndexSet *)set
{
    NSArray *items = [_pasteboard items];
    if (set == nil)
        return items;
    NSMutableArray *result = [NSMutableArray array];
    [set enumerateIndexesUsingBlock:^(NSUInteger i, BOOL *stop) {
        if (i < [items count])
            [result addObject:items[i]];
    }];
    return result;
}

/* The types of each item, including the items of item providers whose data
 * is still loading. */
- (NSArray<NSArray *> *)_itemTypes
{
    NSArray *pending = [self _pendingItemTypes];
    if (pending != nil)
        return pending;
    NSMutableArray *result = [NSMutableArray array];
    for (NSDictionary *item in [_pasteboard items])
        [result addObject:[item allKeys]];
    return result;
}

- (NSArray<NSArray *> *)_itemTypesInSet:(NSIndexSet *)set
{
    NSArray *all = [self _itemTypes];
    if (set == nil)
        return all;
    NSMutableArray *result = [NSMutableArray array];
    [set enumerateIndexesUsingBlock:^(NSUInteger i, BOOL *stop) {
        if (i < [all count])
            [result addObject:all[i]];
    }];
    return result;
}

- (NSArray *)pasteboardTypesForItemSet:(NSIndexSet *)set
{
    return [self _itemTypesInSet:set];
}

- (NSIndexSet *)itemSetWithPasteboardTypes:(NSArray *)types
{
    NSArray *all = [self _itemTypes];
    NSMutableIndexSet *result = [NSMutableIndexSet indexSet];
    for (NSUInteger i = 0; i < [all count]; i++)
        for (NSString *type in types)
            if ([all[i] containsObject:type])
                [result addIndex:i];
    return result;
}

- (BOOL)containsPasteboardTypes:(NSArray *)types inItemSet:(NSIndexSet *)set
{
    for (NSArray *itemTypes in [self _itemTypesInSet:set])
        for (NSString *type in types)
            if ([itemTypes containsObject:type])
                return YES;
    return NO;
}

- (NSArray *)dataForPasteboardType:(NSString *)type inItemSet:(NSIndexSet *)set
{
    NSMutableArray *result = [NSMutableArray array];
    for (NSDictionary *item in [self _itemsInSet:set]) {
        id value = item[type];
        if ([value isKindOfClass:[NSString class]])
            value = [value dataUsingEncoding:NSUTF8StringEncoding];
        if (value != nil)
            [result addObject:value];
    }
    return result;
}

- (NSArray *)valuesForPasteboardType:(NSString *)type inItemSet:(NSIndexSet *)set
{
    NSMutableArray *result = [NSMutableArray array];
    for (NSData *data in [self dataForPasteboardType:type inItemSet:set]) {
        if ([type isEqualToString:plainTextType] || [type isEqualToString:urlType]) {
            NSString *string = [[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding];
            id value = [type isEqualToString:urlType] ? [NSURL URLWithString:string] : string;
            if (value != nil)
                [result addObject:value];
        } else {
            [result addObject:data];
        }
    }
    return result;
}

#pragma mark - Pattern detection

static BOOL wholeMatch(NSString *string, NSString *pattern)
{
    return [string rangeOfString:pattern options:NSRegularExpressionSearch | NSCaseInsensitiveSearch].location == 0
        && [string rangeOfString:pattern options:NSRegularExpressionSearch | NSCaseInsensitiveSearch].length == [string length];
}

/* Detects the patterns that need no linguistic data: web URLs, searches,
 * numbers, e-mail addresses and phone numbers.  Dates, addresses, money,
 * flight and shipment numbers are not detected. */
static NSDictionary *valuesMatching(NSString *string, NSSet *patterns)
{
    NSString *text = [string stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceAndNewlineCharacterSet]];
    NSMutableDictionary *found = [NSMutableDictionary dictionary];
    if ([text length] == 0)
        return found;
    BOOL isURL = wholeMatch(text, @"(https?://\\S+|[a-z0-9-]+(\\.[a-z0-9-]+)*\\.[a-z]{2,}(/\\S*)?)");
    if (isURL) {
        if ([patterns containsObject:UIPasteboardDetectionPatternProbableWebURL])
            found[UIPasteboardDetectionPatternProbableWebURL] = text;
        if ([patterns containsObject:UIPasteboardDetectionPatternLink])
            found[UIPasteboardDetectionPatternLink] = text;
    } else if ([patterns containsObject:UIPasteboardDetectionPatternProbableWebSearch]) {
        found[UIPasteboardDetectionPatternProbableWebSearch] = text;
    }
    if ([patterns containsObject:UIPasteboardDetectionPatternNumber]
        && wholeMatch(text, @"[+-]?[0-9]+([.,][0-9]+)?"))
        found[UIPasteboardDetectionPatternNumber] = @([[text stringByReplacingOccurrencesOfString:@"," withString:@"."] doubleValue]);
    if ([patterns containsObject:UIPasteboardDetectionPatternEmailAddress]
        && wholeMatch(text, @"[^@\\s]+@[^@\\s]+\\.[a-z]{2,}"))
        found[UIPasteboardDetectionPatternEmailAddress] = text;
    if ([patterns containsObject:UIPasteboardDetectionPatternPhoneNumber]
        && wholeMatch(text, @"\\+?[0-9][0-9 ()-]{5,}[0-9]"))
        found[UIPasteboardDetectionPatternPhoneNumber] = text;
    return found;
}

- (NSDictionary *)_valuesMatching:(NSSet *)patterns
{
    return valuesMatching([self string], patterns);
}

- (NSArray<NSDictionary *> *)_valuesMatching:(NSSet *)patterns inItemSet:(NSIndexSet *)set
{
    NSMutableArray *result = [NSMutableArray array];
    for (NSDictionary *item in [self _itemsInSet:set]) {
        id value = item[plainTextType] ?: item[urlType];
        if ([value isKindOfClass:[NSData class]])
            value = [[NSString alloc] initWithData:value encoding:NSUTF8StringEncoding];
        [result addObject:valuesMatching([value isKindOfClass:[NSString class]] ? value : nil, patterns)];
    }
    return result;
}

- (void)detectPatternsForPatterns:(NSSet *)patterns inItemSet:(NSIndexSet *)set
    completionHandler:(void (^)(NSArray *, NSError *))completionHandler
{
    NSMutableArray *found = [NSMutableArray array];
    for (NSDictionary *values in [self _valuesMatching:patterns inItemSet:set])
        [found addObject:[NSSet setWithArray:[values allKeys]]];
    dispatch_async(dispatch_get_main_queue(), ^{ completionHandler(found, nil); });
}

- (void)detectValuesForPatterns:(NSSet *)patterns inItemSet:(NSIndexSet *)set
    completionHandler:(void (^)(NSArray *, NSError *))completionHandler
{
    NSArray *found = [self _valuesMatching:patterns inItemSet:set];
    dispatch_async(dispatch_get_main_queue(), ^{ completionHandler(found, nil); });
}

- (void)detectPatternsForPatterns:(NSSet *)patterns completionHandler:(void (^)(NSSet<UIPasteboardDetectionPattern> * _Nullable, NSError * _Nullable))completionHandler
{
    NSSet *found = [NSSet setWithArray:[[self _valuesMatching:patterns] allKeys]];
    dispatch_async(dispatch_get_main_queue(), ^{ completionHandler(found, nil); });
}

- (void)detectValuesForPatterns:(NSSet *)patterns completionHandler:(void (^)(NSDictionary<UIPasteboardDetectionPattern, id> * _Nullable, NSError * _Nullable))completionHandler
{
    NSDictionary *found = [self _valuesMatching:patterns];
    dispatch_async(dispatch_get_main_queue(), ^{ completionHandler(found, nil); });
}

@end
