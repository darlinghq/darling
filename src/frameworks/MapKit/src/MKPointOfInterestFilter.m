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

#import <MapKit/MKPointOfInterestFilter.h>

// GUESS: Apple does not document the archive keys.
static NSString *const kMKPointOfInterestFilterCategoriesKey = @"categories";
static NSString *const kMKPointOfInterestFilterExcludingKey = @"excluding";

@implementation MKPointOfInterestFilter

+ (BOOL)supportsSecureCoding
{
    return YES;
}

+ (MKPointOfInterestFilter *)filterIncludingAllCategories
{
    return [[[self alloc] initExcludingCategories:@[]] autorelease];
}

+ (MKPointOfInterestFilter *)filterExcludingAllCategories
{
    return [[[self alloc] initIncludingCategories:@[]] autorelease];
}

// GUESS: -init is not documented; it filters nothing out.
- (instancetype)init
{
    return [self initExcludingCategories:@[]];
}

- (instancetype)initIncludingCategories:(NSArray<MKPointOfInterestCategory> *)categories
{
    if ((self = [super init])) {
        _categories = [[NSSet alloc] initWithArray:categories];
        _excluding = NO;
    }
    return self;
}

- (instancetype)initExcludingCategories:(NSArray<MKPointOfInterestCategory> *)categories
{
    if ((self = [super init])) {
        _categories = [[NSSet alloc] initWithArray:categories];
        _excluding = YES;
    }
    return self;
}

- (nullable instancetype)initWithCoder:(NSCoder *)coder
{
    if ((self = [super init])) {
        if (![coder allowsKeyedCoding]) {
            [self release];
            return nil;
        }
        NSSet *allowed = [NSSet setWithObjects:[NSSet class], [NSString class], nil];
        NSSet *categories = [coder decodeObjectOfClasses:allowed forKey:kMKPointOfInterestFilterCategoriesKey];
        BOOL valid = [categories isKindOfClass:[NSSet class]];
        if (valid) {
            for (id category in categories) {
                valid = valid && [category isKindOfClass:[NSString class]];
            }
        }
        if (!valid) {
            [self release];
            return nil;
        }
        _categories = [categories copy];
        _excluding = [coder decodeBoolForKey:kMKPointOfInterestFilterExcludingKey];
    }
    return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
    if ([coder allowsKeyedCoding]) {
        [coder encodeObject:_categories forKey:kMKPointOfInterestFilterCategoriesKey];
        [coder encodeBool:_excluding forKey:kMKPointOfInterestFilterExcludingKey];
    }
}

- (id)copyWithZone:(NSZone *)zone
{
    // Immutable.
    return [self retain];
}

- (void)dealloc
{
    [_categories release];
    [super dealloc];
}

- (BOOL)includesCategory:(MKPointOfInterestCategory)category
{
    return [_categories containsObject:category] != _excluding;
}

- (BOOL)excludesCategory:(MKPointOfInterestCategory)category
{
    return ![self includesCategory:category];
}

// GUESS: isEqual: and hash are not documented.
- (BOOL)isEqual:(id)object
{
    if (self == object) {
        return YES;
    }
    if (![object isMemberOfClass:[self class]]) {
        return NO;
    }
    MKPointOfInterestFilter *other = (MKPointOfInterestFilter *)object;
    return _excluding == other->_excluding && [_categories isEqualToSet:other->_categories];
}

- (NSUInteger)hash
{
    return [_categories count] * 2 + (_excluding ? 1 : 0);
}

@end
