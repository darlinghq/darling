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
