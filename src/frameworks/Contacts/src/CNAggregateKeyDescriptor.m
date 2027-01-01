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

#import <Contacts/CNAggregateKeyDescriptor.h>
#import <Contacts/CNKeyDescriptor.h>
#import <darling-stub-forwarding.h>
#import "CNContactInternal.h"

// A key describes itself; the header declares the protocol.
@implementation NSString (Contacts)
@end

#if __LP64__

// A descriptor that stands for several keys.
@interface CNAggregateKeyDescriptor () <CNKeyDescriptor>
@end

@implementation CNAggregateKeyDescriptor {
	NSSet *_keys;
}

- (instancetype)initWithKeys:(NSSet *)keys
{
	if ((self = [super init]))
		_keys = [keys copy];
	return self;
}

- (void)dealloc
{
	[_keys release];
	[super dealloc];
}

- (NSSet *)_keys
{
	return _keys;
}

- (id)copyWithZone:(NSZone *)zone
{
	return [self retain];
}

- (BOOL)isEqual:(id)object
{
	return object == self || ([object isKindOfClass:[CNAggregateKeyDescriptor class]] && [_keys isEqual:[object _keys]]);
}

- (NSUInteger)hash
{
	return [_keys hash];
}

+ (BOOL)supportsSecureCoding
{
	return YES;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeObject:_keys forKey:@"_keys"];
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	NSSet *keys = [coder decodeObjectOfClasses:[NSSet setWithObjects:[NSSet class], [NSString class], nil] forKey:@"_keys"];
	if (![keys isKindOfClass:[NSSet class]])
	{
		[self release];
		return nil;
	}
	return [self initWithKeys:keys];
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

NSSet *CNContactKeysOfDescriptors(NSArray *descriptors)
{
	NSMutableSet *keys = [NSMutableSet set];
	for (id descriptor in descriptors)
	{
		if ([descriptor isKindOfClass:[CNAggregateKeyDescriptor class]])
			[keys unionSet:[descriptor _keys]];
		else
			[keys addObject:descriptor];
	}
	return keys;
}

id<CNKeyDescriptor> CNContactDescriptorForKeys(NSArray *keys)
{
	return [[[CNAggregateKeyDescriptor alloc] initWithKeys:[NSSet setWithArray:keys]] autorelease];
}

#else

@implementation CNAggregateKeyDescriptor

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
