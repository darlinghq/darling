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

#import <Contacts/CNContact+Predicates.h>
#import "CNContactStoreInternal.h"

#if __LP64__

@implementation CNContact (Predicates)

+ (NSPredicate *)predicateForContactsMatchingName:(NSString *)name
{
	return [CNPredicate predicateWithKind:CNPredicateKindContactsWithName argument:name];
}

+ (NSPredicate *)predicateForContactsMatchingEmailAddress:(NSString *)emailAddress
{
	return [CNPredicate predicateWithKind:CNPredicateKindContactsWithEmailAddress argument:emailAddress];
}

+ (NSPredicate *)predicateForContactsMatchingPhoneNumber:(CNPhoneNumber *)phoneNumber
{
	return [CNPredicate predicateWithKind:CNPredicateKindContactsWithPhoneNumber argument:phoneNumber];
}

+ (NSPredicate *)predicateForContactsWithIdentifiers:(NSArray *)identifiers
{
	return [CNPredicate predicateWithKind:CNPredicateKindContactsWithIdentifiers argument:identifiers];
}

+ (NSPredicate *)predicateForContactsInGroupWithIdentifier:(NSString *)groupIdentifier
{
	return [CNPredicate predicateWithKind:CNPredicateKindContactsInGroup argument:groupIdentifier];
}

+ (NSPredicate *)predicateForContactsInContainerWithIdentifier:(NSString *)containerIdentifier
{
	return [CNPredicate predicateWithKind:CNPredicateKindContactsInContainer argument:containerIdentifier];
}

@end

#endif
