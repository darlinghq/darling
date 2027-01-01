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

#import <Contacts/CNContactFetchRequest.h>
#import <Contacts/CNPredicate.h>
#import <darling-stub-forwarding.h>

// 64-bit only, like CNContact. The 32-bit slice keeps the forwarding stub.
#if __LP64__

@implementation CNContactFetchRequest {
	NSPredicate *_predicate;
	NSArray *_keysToFetch;
	BOOL _mutableObjects;
	BOOL _unifyResults;
	CNContactSortOrder _sortOrder;
}

@synthesize predicate = _predicate;
@synthesize keysToFetch = _keysToFetch;
@synthesize mutableObjects = _mutableObjects;
@synthesize unifyResults = _unifyResults;
@synthesize sortOrder = _sortOrder;

- (instancetype)initWithKeysToFetch:(NSArray *)keysToFetch
{
	if ((self = [super init]))
	{
		_keysToFetch = [keysToFetch copy];
		_unifyResults = YES;
	}
	return self;
}

- (void)dealloc
{
	[_predicate release];
	[_keysToFetch release];
	[super dealloc];
}

+ (BOOL)supportsSecureCoding
{
	return YES;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeObject:_predicate forKey:@"_predicate"];
	[coder encodeObject:_keysToFetch forKey:@"_keysToFetch"];
	[coder encodeBool:_mutableObjects forKey:@"_mutableObjects"];
	[coder encodeBool:_unifyResults forKey:@"_unifyResults"];
	[coder encodeInteger:_sortOrder forKey:@"_sortOrder"];
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	NSArray *keys = [coder decodeObjectOfClasses:[NSSet setWithObjects:[NSArray class], [NSString class], NSClassFromString(@"CNAggregateKeyDescriptor"), nil] forKey:@"_keysToFetch"];
	NSPredicate *predicate = [coder decodeObjectOfClass:[CNPredicate class] forKey:@"_predicate"];
	if (![keys isKindOfClass:[NSArray class]] || (predicate != nil && ![predicate isKindOfClass:[CNPredicate class]]))
	{
		[self release];
		return nil;
	}
	if ((self = [self initWithKeysToFetch:keys]))
	{
		_predicate = [predicate copy];
		_mutableObjects = [coder decodeBoolForKey:@"_mutableObjects"];
		_unifyResults = [coder decodeBoolForKey:@"_unifyResults"];
		_sortOrder = [coder decodeIntegerForKey:@"_sortOrder"];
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

@implementation CNContactFetchRequest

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
