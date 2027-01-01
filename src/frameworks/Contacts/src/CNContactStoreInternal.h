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

// Not installed.
#import <Contacts/CNContainer.h>
#import <Contacts/CNGroup.h>
#import <Contacts/CNPredicate.h>
#import <Contacts/CNSaveRequest.h>

typedef NS_ENUM(NSInteger, CNPredicateKind) {
	CNPredicateKindContactsWithName,
	CNPredicateKindContactsWithEmailAddress,
	CNPredicateKindContactsWithPhoneNumber,
	CNPredicateKindContactsWithIdentifiers,
	CNPredicateKindContactsInGroup,
	CNPredicateKindContactsInContainer,
	CNPredicateKindGroupsWithIdentifiers,
	CNPredicateKindSubgroupsOfGroup,
	CNPredicateKindGroupsInContainer,
	CNPredicateKindContainersWithIdentifiers,
	CNPredicateKindContainerOfContact,
	CNPredicateKindContainerOfGroup,
};

@interface CNPredicate ()
+ (CNPredicate *)predicateWithKind:(CNPredicateKind)kind argument:(id)argument;
- (CNPredicateKind)kind;
- (id)argument;
@end

@interface CNGroup ()
- (instancetype)initWithIdentifier:(NSString *)identifier name:(NSString *)name;
- (void)_setName:(NSString *)name;
@end

@interface CNContainer ()
- (instancetype)initWithIdentifier:(NSString *)identifier name:(NSString *)name type:(CNContainerType)type;
@end

// One step of a save request: what to do and with which objects.
typedef enum {
	CNSaveAddContact, CNSaveUpdateContact, CNSaveDeleteContact, CNSaveAddGroup, CNSaveUpdateGroup, CNSaveDeleteGroup,
	CNSaveAddSubgroup, CNSaveRemoveSubgroup, CNSaveAddMember, CNSaveRemoveMember,
} CNSaveAction;

@interface CNSaveRequest ()
// Calls the block for each step in the order they were added; other is the container identifier or the group.
- (void)enumerateSteps:(void (^)(CNSaveAction action, id object, id other, BOOL *stop))block;
@end
