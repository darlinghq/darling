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

#import <Contacts/CNPredicate.h>
#import <Contacts/CNPhoneNumber.h>
#import "CNContactStoreInternal.h"
#import <darling-stub-forwarding.h>

// 64-bit only, like CNContact. The 32-bit slice keeps the forwarding stub.
#if __LP64__

@implementation CNPredicate {
	CNPredicateKind _kind;
	id _argument;
}

+ (CNPredicate *)predicateWithKind:(CNPredicateKind)kind argument:(id)argument
{
	CNPredicate *predicate = [[[self alloc] init] autorelease];
	predicate->_kind = kind;
	predicate->_argument = [argument copy];
	return predicate;
}

- (void)dealloc
{
	[_argument release];
	[super dealloc];
}

- (CNPredicateKind)kind
{
	return _kind;
}

- (id)argument
{
	return _argument;
}

// QUIRK: only a store evaluates it; for an array of contacts the result is always NO. Undocumented; black-box observation on
// macOS 26.7.3 (tier 2). Test: tests/src/contacts_store.m
- (BOOL)evaluateWithObject:(id)object
{
	return NO;
}

- (BOOL)evaluateWithObject:(id)object substitutionVariables:(NSDictionary *)variables
{
	return NO;
}

- (NSString *)predicateFormat
{
	return [self description];
}

- (NSString *)description
{
	return [NSString stringWithFormat:@"<%@: %p: kind=%ld, argument=%@>", [self class], self, (long)_kind, _argument];
}

- (id)copyWithZone:(NSZone *)zone
{
	return [self retain];
}

- (BOOL)isEqual:(id)object
{
	return object == self || ([object isKindOfClass:[CNPredicate class]] && _kind == [(CNPredicate *)object kind] && (_argument == [object argument] || [_argument isEqual:[object argument]]));
}

- (NSUInteger)hash
{
	return _kind ^ [_argument hash];
}

+ (BOOL)supportsSecureCoding
{
	return YES;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeInteger:_kind forKey:@"_kind"];
	[coder encodeObject:_argument forKey:@"_argument"];
}

static BOOL isArgument(CNPredicateKind kind, id argument)
{
	switch (kind)
	{
		case CNPredicateKindContactsWithPhoneNumber:
			return argument == nil || [argument isKindOfClass:[CNPhoneNumber class]];
		case CNPredicateKindContactsWithIdentifiers:
		case CNPredicateKindGroupsWithIdentifiers:
		case CNPredicateKindContainersWithIdentifiers:
			if (argument != nil && ![argument isKindOfClass:[NSArray class]])
				return NO;
			for (id identifier in argument)
				if (![identifier isKindOfClass:[NSString class]])
					return NO;
			return YES;
		default:
			return argument == nil || [argument isKindOfClass:[NSString class]];
	}
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super init]))
	{
		_kind = [coder decodeIntegerForKey:@"_kind"];
		_argument = [[coder decodeObjectOfClasses:[NSSet setWithObjects:[NSArray class], [NSString class], [CNPhoneNumber class], nil] forKey:@"_argument"] copy];
		// The decoder does not check the class of every plain value.
		if (!isArgument(_kind, _argument))
		{
			[self release];
			return nil;
		}
	}
	return self;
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

@implementation CNPredicate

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
