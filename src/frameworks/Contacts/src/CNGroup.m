/*
 This file is part of Darling.

 Copyright (C) 2017 Lubos Dolezel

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

#import <Contacts/CNGroup.h>
#import <Contacts/CNMutableGroup.h>
#import "CNContactInternal.h"
#import "CNContactStoreInternal.h"
#import <darling-stub-forwarding.h>

// The strings are the ones Apple's library holds, read with dlsym.
// Test: tests/src/contacts_key_constants.m
NSString * const CNGroupIdentifierKey = @"identifier";
NSString * const CNGroupNameKey = @"name";

// 64-bit only, like CNContact. The 32-bit slice keeps the forwarding stub.
#if __LP64__

@implementation CNGroup {
	NSString *_identifier;
	NSString *_name;
}

- (instancetype)initWithIdentifier:(NSString *)identifier name:(NSString *)name
{
	if ((self = [super init]))
	{
		_identifier = [identifier copy];
		_name = [(name ?: @"") copy];
	}
	return self;
}

- (instancetype)init
{
	return [self initWithIdentifier:[[NSUUID UUID] UUIDString] name:nil];
}

- (void)dealloc
{
	[_identifier release];
	[_name release];
	[super dealloc];
}

- (NSString *)identifier
{
	return _identifier;
}

- (NSString *)name
{
	return [[_name retain] autorelease];
}

- (void)_setName:(NSString *)name
{
	name = [(name ?: @"") copy];
	[_name release];
	_name = name;
}

+ (NSPredicate *)predicateForGroupsWithIdentifiers:(NSArray *)identifiers
{
	return [CNPredicate predicateWithKind:CNPredicateKindGroupsWithIdentifiers argument:identifiers];
}

+ (NSPredicate *)predicateForSubgroupsInGroupWithIdentifier:(NSString *)parentGroupIdentifier
{
	return [CNPredicate predicateWithKind:CNPredicateKindSubgroupsOfGroup argument:parentGroupIdentifier];
}

+ (NSPredicate *)predicateForGroupsInContainerWithIdentifier:(NSString *)containerIdentifier
{
	return [CNPredicate predicateWithKind:CNPredicateKindGroupsInContainer argument:containerIdentifier];
}

- (id)copyWithZone:(NSZone *)zone
{
	return [[CNGroup alloc] initWithIdentifier:_identifier name:_name];
}

- (id)mutableCopyWithZone:(NSZone *)zone
{
	return [[CNMutableGroup alloc] initWithIdentifier:_identifier name:_name];
}

- (BOOL)isEqual:(id)object
{
	return object == self || ([object isKindOfClass:[CNGroup class]] && [_identifier isEqual:[object identifier]] && [_name isEqual:[object name]]);
}

- (NSUInteger)hash
{
	return [_identifier hash];
}

- (NSString *)description
{
	return CNDescribe(self, self, @[@"name", @"identifier"]);
}

+ (BOOL)supportsSecureCoding
{
	return YES;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeObject:_identifier forKey:@"_identifier"];
	[coder encodeObject:_name forKey:@"_name"];
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	NSString *identifier = [coder decodeObjectOfClass:[NSString class] forKey:@"_identifier"];
	NSString *name = [coder decodeObjectOfClass:[NSString class] forKey:@"_name"];
	// The decoder does not check the class of every plain value.
	if (![identifier isKindOfClass:[NSString class]] || ![name isKindOfClass:[NSString class]])
	{
		[self release];
		return nil;
	}
	return [self initWithIdentifier:identifier name:name];
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

@end

#else

// The properties and methods of the public header have no implementation in the 32-bit stub.
#pragma clang diagnostic ignored "-Wobjc-property-implementation"
#pragma clang diagnostic ignored "-Wincomplete-implementation"
#pragma clang diagnostic ignored "-Wprotocol"

@implementation CNGroup

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

@end

#endif
