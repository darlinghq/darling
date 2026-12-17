/*
 This file is part of Darling.

 Copyright (C) 2026 Darling developers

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

#import <CoreSpotlight/CSSearchableItemAttributeSet.h>

@implementation CSLocalizedString

+ (BOOL)supportsSecureCoding { return YES; }

- (instancetype)initWithLocalizedStrings:(NSDictionary *)localizedStrings
{
    if ((self = [super init])) {
        NSMutableDictionary<NSString *, NSString *> *filtered = [[NSMutableDictionary alloc] init];
        if ([localizedStrings isKindOfClass:[NSDictionary class]]) {
            for (id key in localizedStrings) {
                id val = [localizedStrings objectForKey:key];
                if ([key isKindOfClass:[NSString class]] && [(NSString *)key length] > 0 &&
                    [val isKindOfClass:[NSString class]]) {
                    NSString *kCopy = [key copy];
                    NSString *vCopy = [val copy];
                    [filtered setObject:vCopy forKey:kCopy];
                    [kCopy release];
                    [vCopy release];
                }
            }
        }
        _localizedStrings = [filtered copy];
        [filtered release];
    }
    return self;
}

- (void)dealloc
{
    [_localizedStrings release];
    [super dealloc];
}

- (NSString *)localizedString
{
    for (NSString *lang in [NSLocale preferredLanguages]) {
        if (![lang isKindOfClass:[NSString class]]) {
            continue;
        }
        NSString *hit = [_localizedStrings objectForKey:lang];
        if (hit != nil) {
            return [[hit retain] autorelease];
        }
        NSString *normalized = [lang stringByReplacingOccurrencesOfString:@"_" withString:@"-"];
        hit = [_localizedStrings objectForKey:normalized];
        if (hit != nil) {
            return [[hit retain] autorelease];
        }
        NSString *prefix = normalized;
        while (YES) {
            NSRange dash = [prefix rangeOfString:@"-" options:NSBackwardsSearch];
            if (dash.location == NSNotFound || dash.location == 0) {
                break;
            }
            prefix = [prefix substringToIndex:dash.location];
            hit = [_localizedStrings objectForKey:prefix];
            if (hit != nil) {
                return [[hit retain] autorelease];
            }
        }
    }
    NSString *english = [_localizedStrings objectForKey:@"en"];
    if (english != nil) {
        return [[english retain] autorelease];
    }
    NSArray *sortedKeys = [[_localizedStrings allKeys] sortedArrayUsingSelector:@selector(compare:)];
    if ([sortedKeys count] > 0) {
        return [[[_localizedStrings objectForKey:[sortedKeys objectAtIndex:0]] retain] autorelease];
    }
    return @"";
}

- (NSUInteger)length { return [[self localizedString] length]; }
- (unichar)characterAtIndex:(NSUInteger)index { return [[self localizedString] characterAtIndex:index]; }
- (void)getCharacters:(unichar *)buffer range:(NSRange)range { [[self localizedString] getCharacters:buffer range:range]; }
- (id)copyWithZone:(NSZone *)zone { (void)zone; return [self retain]; }
- (Class)classForCoder { return [CSLocalizedString class]; }
- (Class)classForKeyedArchiver { return [CSLocalizedString class]; }

- (void)encodeWithCoder:(NSCoder *)coder
{
    if ([coder allowsKeyedCoding]) {
        [coder encodeObject:_localizedStrings forKey:@"localizedStrings"];
    }
}

- (nullable instancetype)initWithCoder:(NSCoder *)coder
{
    if (![coder allowsKeyedCoding]) {
        [self release];
        return nil;
    }
    NSSet *allowed = [NSSet setWithObjects:[NSDictionary class], [NSString class], nil];
    NSDictionary *strings = [coder decodeObjectOfClasses:allowed forKey:@"localizedStrings"];
    if (([coder respondsToSelector:@selector(error)] && [coder error] != nil) || ![strings isKindOfClass:[NSDictionary class]]) {
        [self release];
        return nil;
    }
    return [self initWithLocalizedStrings:strings];
}

@end
