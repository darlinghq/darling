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

#ifndef CONTACTS_CNCONTACT_PREDICATES_H
#define CONTACTS_CNCONTACT_PREDICATES_H

#import <Contacts/CNContact.h>

NS_ASSUME_NONNULL_BEGIN

@interface CNContact (Predicates)

+ (NSPredicate *)predicateForContactsMatchingName:(NSString *)name API_AVAILABLE(macos(10.11));
+ (NSPredicate *)predicateForContactsMatchingEmailAddress:(NSString *)emailAddress API_AVAILABLE(macos(10.13));
+ (NSPredicate *)predicateForContactsMatchingPhoneNumber:(CNPhoneNumber *)phoneNumber API_AVAILABLE(macos(10.13));
+ (NSPredicate *)predicateForContactsWithIdentifiers:(NSArray<NSString *> *)identifiers API_AVAILABLE(macos(10.11));
+ (NSPredicate *)predicateForContactsInGroupWithIdentifier:(NSString *)groupIdentifier API_AVAILABLE(macos(10.11));
+ (NSPredicate *)predicateForContactsInContainerWithIdentifier:(NSString *)containerIdentifier API_AVAILABLE(macos(10.11));

@end

NS_ASSUME_NONNULL_END

#endif
