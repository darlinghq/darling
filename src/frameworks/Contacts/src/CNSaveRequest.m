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

#import <Contacts/CNSaveRequest.h>
#import <Contacts/CNContact.h>
#import <Contacts/CNMutableContact.h>
#import <Contacts/CNMutableGroup.h>
#import "CNContactStoreInternal.h"
#import <darling-stub-forwarding.h>

// 64-bit only, like CNContact. The 32-bit slice keeps the forwarding stub.
#if __LP64__

@implementation CNSaveRequest {
	NSMutableArray *_steps; // of action, object, other
	NSString *_transactionAuthor;
	BOOL _shouldRefetchContacts;
}

@synthesize transactionAuthor = _transactionAuthor;

// A save here changes nothing in the contacts of the request, so there is nothing to fetch again.
@synthesize shouldRefetchContacts = _shouldRefetchContacts;

- (instancetype)init
{
	if ((self = [super init]))
	{
		_steps = [[NSMutableArray alloc] init];
		_shouldRefetchContacts = YES;
	}
	return self;
}

- (void)dealloc
{
	[_steps release];
	[_transactionAuthor release];
	[super dealloc];
}

// GUESS: the request keeps the objects and reads them when it is executed, so later changes count.
- (void)_addStep:(CNSaveAction)action object:(id)object other:(id)other
{
	if (object == nil)
		[NSException raise:NSInvalidArgumentException format:@"A save request needs an object."];
	[_steps addObject:@[@(action), object, other ?: [NSNull null]]];
}

- (void)addContact:(CNMutableContact *)contact toContainerWithIdentifier:(NSString *)identifier
{
	[self _addStep:CNSaveAddContact object:contact other:identifier];
}

- (void)updateContact:(CNMutableContact *)contact
{
	[self _addStep:CNSaveUpdateContact object:contact other:nil];
}

- (void)deleteContact:(CNMutableContact *)contact
{
	[self _addStep:CNSaveDeleteContact object:contact other:nil];
}

- (void)addGroup:(CNMutableGroup *)group toContainerWithIdentifier:(NSString *)identifier
{
	[self _addStep:CNSaveAddGroup object:group other:identifier];
}

- (void)updateGroup:(CNMutableGroup *)group
{
	[self _addStep:CNSaveUpdateGroup object:group other:nil];
}

- (void)deleteGroup:(CNMutableGroup *)group
{
	[self _addStep:CNSaveDeleteGroup object:group other:nil];
}

- (void)addSubgroup:(CNGroup *)subgroup toGroup:(CNGroup *)group
{
	[self _addStep:CNSaveAddSubgroup object:subgroup other:group];
}

- (void)removeSubgroup:(CNGroup *)subgroup fromGroup:(CNGroup *)group
{
	[self _addStep:CNSaveRemoveSubgroup object:subgroup other:group];
}

- (void)addMember:(CNContact *)contact toGroup:(CNGroup *)group
{
	[self _addStep:CNSaveAddMember object:contact other:group];
}

- (void)removeMember:(CNContact *)contact fromGroup:(CNGroup *)group
{
	[self _addStep:CNSaveRemoveMember object:contact other:group];
}

- (void)enumerateSteps:(void (^)(CNSaveAction action, id object, id other, BOOL *stop))block
{
	BOOL stop = NO;
	for (NSArray *step in _steps)
	{
		id other = [step objectAtIndex:2];
		block([[step objectAtIndex:0] intValue], [step objectAtIndex:1], other == [NSNull null] ? nil : other, &stop);
		if (stop)
			break;
	}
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

@implementation CNSaveRequest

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
