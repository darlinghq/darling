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

__attribute__((visibility("hidden")))
static BOOL CSIsValidCustomKeyName(NSString *keyName)
{
    NSUInteger length;
    NSUInteger i;
    if (![keyName isKindOfClass:[NSString class]]) {
        return NO;
    }
    length = [keyName length];
    if (length == 0 || [keyName hasPrefix:@"kMD"]) {
        return NO;
    }
    for (i = 0; i < length; i++) {
        unichar ch = [keyName characterAtIndex:i];
        BOOL ok = (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || (ch == '_');
        if (!ok) {
            return NO;
        }
    }
    return YES;
}

@implementation CSCustomAttributeKey

@synthesize searchable = _searchable;
@synthesize searchableByDefault = _searchableByDefault;
@synthesize unique = _unique;
@synthesize multiValued = _multiValued;

+ (BOOL)supportsSecureCoding { return YES; }

- (instancetype)init
{
    [self release];
    [NSException raise:NSInvalidArgumentException format:@"-[CSCustomAttributeKey init] is unavailable"];
    return nil;
}

- (nullable instancetype)initWithKeyName:(NSString *)keyName
{
    return [self initWithKeyName:keyName searchable:YES searchableByDefault:NO unique:NO multiValued:NO];
}

- (nullable instancetype)initWithKeyName:(NSString *)keyName
                              searchable:(BOOL)searchable
                     searchableByDefault:(BOOL)searchableByDefault
                                  unique:(BOOL)unique
                             multiValued:(BOOL)multiValued
{
    if (!CSIsValidCustomKeyName(keyName)) {
        [self release];
        return nil;
    }
    if ((self = [super init])) {
        _keyName = [keyName copy];
        _searchable = searchable ? YES : NO;
        _searchableByDefault = searchableByDefault ? YES : NO;
        _unique = unique ? YES : NO;
        _multiValued = multiValued ? YES : NO;
    }
    return self;
}

- (void)dealloc
{
    [_keyName release];
    [super dealloc];
}

- (NSString *)keyName { return [[_keyName retain] autorelease]; }
- (id)copyWithZone:(NSZone *)zone { (void)zone; return [self retain]; }

- (BOOL)isEqual:(id)other
{
    if (other == self) {
        return YES;
    }
    if (![other isKindOfClass:[CSCustomAttributeKey class]]) {
        return NO;
    }
    CSCustomAttributeKey *o = (CSCustomAttributeKey *)other;
    return [_keyName isEqualToString:o->_keyName] &&
           _searchable == o->_searchable &&
           _searchableByDefault == o->_searchableByDefault &&
           _unique == o->_unique &&
           _multiValued == o->_multiValued;
}

- (NSUInteger)hash
{
    return [_keyName hash] ^ ((NSUInteger)_searchable << 0) ^ ((NSUInteger)_searchableByDefault << 1) ^
           ((NSUInteger)_unique << 2) ^ ((NSUInteger)_multiValued << 3);
}

- (void)encodeWithCoder:(NSCoder *)coder
{
    if (![coder allowsKeyedCoding]) {
        return;
    }
    [coder encodeObject:_keyName forKey:@"keyName"];
    [coder encodeBool:_searchable forKey:@"searchable"];
    [coder encodeBool:_searchableByDefault forKey:@"searchableByDefault"];
    [coder encodeBool:_unique forKey:@"unique"];
    [coder encodeBool:_multiValued forKey:@"multiValued"];
}

- (nullable instancetype)initWithCoder:(NSCoder *)coder
{
    if (![coder allowsKeyedCoding]) {
        [self release];
        return nil;
    }
    NSString *keyName = [coder decodeObjectOfClass:[NSString class] forKey:@"keyName"];
    BOOL searchable = [coder decodeBoolForKey:@"searchable"];
    BOOL searchableByDefault = [coder decodeBoolForKey:@"searchableByDefault"];
    BOOL unique = [coder decodeBoolForKey:@"unique"];
    BOOL multiValued = [coder decodeBoolForKey:@"multiValued"];
    if ([coder respondsToSelector:@selector(error)] && [coder error] != nil) {
        [self release];
        return nil;
    }
    return [self initWithKeyName:keyName searchable:searchable searchableByDefault:searchableByDefault unique:unique multiValued:multiValued];
}

@end
