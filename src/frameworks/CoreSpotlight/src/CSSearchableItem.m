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

#import <CoreSpotlight/CSSearchableItem.h>

static const NSTimeInterval kCSDefaultExpirationInterval = 30.0 * 24.0 * 3600.0;

@implementation CSSearchableItem

@synthesize attributeSet = _attributeSet;
@synthesize isUpdate = _isUpdate;

+ (BOOL)supportsSecureCoding { return YES; }

- (instancetype)init
{
    CSSearchableItemAttributeSet *emptySet = [[[CSSearchableItemAttributeSet alloc] init] autorelease];
    return [self initWithUniqueIdentifier:nil domainIdentifier:nil attributeSet:emptySet];
}

- (instancetype)initWithUniqueIdentifier:(nullable NSString *)uniqueIdentifier
                        domainIdentifier:(nullable NSString *)domainIdentifier
                            attributeSet:(CSSearchableItemAttributeSet *)attributeSet
{
    if ((self = [super init])) {
        _uniqueIdentifier = uniqueIdentifier != nil ? [uniqueIdentifier copy] : [[[NSUUID UUID] UUIDString] copy];
        _domainIdentifier = [domainIdentifier copy];
        _expirationDate = [[NSDate alloc] initWithTimeIntervalSinceNow:kCSDefaultExpirationInterval];
        _attributeSet = [attributeSet retain];
    }
    return self;
}

- (void)dealloc
{
    [_uniqueIdentifier release];
    [_domainIdentifier release];
    [_expirationDate release];
    [_attributeSet release];
    [super dealloc];
}

- (NSString *)uniqueIdentifier { return [[_uniqueIdentifier retain] autorelease]; }
- (void)setUniqueIdentifier:(NSString *)uniqueIdentifier
{
    NSString *next = uniqueIdentifier != nil ? [uniqueIdentifier copy] : [[[NSUUID UUID] UUIDString] copy];
    [_uniqueIdentifier release];
    _uniqueIdentifier = next;
}

- (NSString *)domainIdentifier { return [[_domainIdentifier retain] autorelease]; }
- (void)setDomainIdentifier:(NSString *)domainIdentifier
{
    if (_domainIdentifier != domainIdentifier) {
        [_domainIdentifier release];
        _domainIdentifier = [domainIdentifier copy];
    }
}

- (NSDate *)expirationDate { return [[_expirationDate retain] autorelease]; }
- (void)setExpirationDate:(NSDate *)expirationDate
{
    NSDate *next = expirationDate != nil ? [expirationDate copy] : [[NSDate alloc] initWithTimeIntervalSinceNow:kCSDefaultExpirationInterval];
    [_expirationDate release];
    _expirationDate = next;
}

- (CSSearchableItemUpdateListenerOptions)updateListenerOptions
{
    return (CSSearchableItemUpdateListenerOptions)_updateListenerOptions;
}

- (void)setUpdateListenerOptions:(CSSearchableItemUpdateListenerOptions)updateListenerOptions
{
    _updateListenerOptions = (NSUInteger)updateListenerOptions;
}

- (NSComparisonResult)compareByRank:(CSSearchableItem *)other
{
    if (other == nil) {
        return NSOrderedAscending;
    }
    double lhs = [_attributeSet.rankingHint doubleValue];
    double rhs = [other->_attributeSet.rankingHint doubleValue];
    if (lhs > rhs) {
        return NSOrderedAscending;
    }
    if (lhs < rhs) {
        return NSOrderedDescending;
    }
    return NSOrderedSame;
}

- (id)copyWithZone:(NSZone *)zone
{
    CSSearchableItemAttributeSet *attrCopy = [_attributeSet copyWithZone:zone];
    CSSearchableItem *copy = [[[self class] allocWithZone:zone] initWithUniqueIdentifier:_uniqueIdentifier
                                                                        domainIdentifier:_domainIdentifier
                                                                            attributeSet:attrCopy];
    [attrCopy release];
    [copy setExpirationDate:_expirationDate];
    copy->_isUpdate = _isUpdate;
    copy->_updateListenerOptions = _updateListenerOptions;
    return copy;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
    if (![coder allowsKeyedCoding]) {
        return;
    }
    [coder encodeObject:_uniqueIdentifier forKey:@"uniqueIdentifier"];
    [coder encodeObject:_domainIdentifier forKey:@"domainIdentifier"];
    [coder encodeObject:_expirationDate forKey:@"expirationDate"];
    [coder encodeObject:_attributeSet forKey:@"attributeSet"];
    [coder encodeBool:_isUpdate forKey:@"isUpdate"];
    [coder encodeInteger:(NSInteger)_updateListenerOptions forKey:@"updateListenerOptions"];
}

- (nullable instancetype)initWithCoder:(NSCoder *)coder
{
    if (![coder allowsKeyedCoding]) {
        [self release];
        return nil;
    }
    NSString *uid = [coder decodeObjectOfClass:[NSString class] forKey:@"uniqueIdentifier"];
    NSString *domain = [coder decodeObjectOfClass:[NSString class] forKey:@"domainIdentifier"];
    NSDate *exp = [coder decodeObjectOfClass:[NSDate class] forKey:@"expirationDate"];
    CSSearchableItemAttributeSet *attrs = [coder decodeObjectOfClass:[CSSearchableItemAttributeSet class] forKey:@"attributeSet"];
    if (([coder respondsToSelector:@selector(error)] && [coder error] != nil) || uid == nil || attrs == nil) {
        [self release];
        return nil;
    }
    if ((self = [self initWithUniqueIdentifier:uid domainIdentifier:domain attributeSet:attrs])) {
        if (exp != nil) {
            [self setExpirationDate:exp];
        }
        _isUpdate = [coder decodeBoolForKey:@"isUpdate"];
        _updateListenerOptions = (NSUInteger)[coder decodeIntegerForKey:@"updateListenerOptions"];
    }
    return self;
}

@end
