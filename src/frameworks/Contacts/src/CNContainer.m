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

#import <Contacts/CNContainer.h>
#import "CNContactStoreInternal.h"
#import <darling-stub-forwarding.h>

// The strings are the ones Apple's library holds, read with dlsym.
// Test: tests/src/contacts_key_constants.m
NSString * const CNContainerIdentifierKey = @"identifier";
NSString * const CNContainerNameKey = @"name";
NSString * const CNContainerTypeKey = @"type";

// 64-bit only, like CNContact. The 32-bit slice keeps the forwarding stub.
#if __LP64__

@implementation CNContainer {
	NSString *_identifier;
	NSString *_name;
	CNContainerType _type;
}

@synthesize identifier = _identifier;
@synthesize name = _name;
@synthesize type = _type;

- (instancetype)initWithIdentifier:(NSString *)identifier name:(NSString *)name type:(CNContainerType)type
{
	if ((self = [super init]))
	{
		_identifier = [identifier copy];
		_name = [name copy];
		_type = type;
	}
	return self;
}

- (void)dealloc
{
	[_identifier release];
	[_name release];
	[super dealloc];
}

+ (NSPredicate *)predicateForContainersWithIdentifiers:(NSArray *)identifiers
{
	return [CNPredicate predicateWithKind:CNPredicateKindContainersWithIdentifiers argument:identifiers];
}

+ (NSPredicate *)predicateForContainerOfContactWithIdentifier:(NSString *)contactIdentifier
{
	return [CNPredicate predicateWithKind:CNPredicateKindContainerOfContact argument:contactIdentifier];
}

+ (NSPredicate *)predicateForContainerOfGroupWithIdentifier:(NSString *)groupIdentifier
{
	return [CNPredicate predicateWithKind:CNPredicateKindContainerOfGroup argument:groupIdentifier];
}

- (id)copyWithZone:(NSZone *)zone
{
	return [self retain];
}

- (BOOL)isEqual:(id)object
{
	return object == self || ([object isKindOfClass:[CNContainer class]] && [_identifier isEqual:[object identifier]] && [_name isEqual:[object name]] && _type == [(CNContainer *)object type]);
}

- (NSUInteger)hash
{
	return [_identifier hash];
}

+ (BOOL)supportsSecureCoding
{
	return YES;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeObject:_identifier forKey:@"_identifier"];
	[coder encodeObject:_name forKey:@"_name"];
	[coder encodeInteger:_type forKey:@"_type"];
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
	return [self initWithIdentifier:identifier name:name type:[coder decodeIntegerForKey:@"_type"]];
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

@implementation CNContainer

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
