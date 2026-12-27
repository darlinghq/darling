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

#ifndef CONTACTS_CNSAVEREQUEST_H
#define CONTACTS_CNSAVEREQUEST_H

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

@class CNMutableContact, CNMutableGroup, CNContact, CNGroup;

API_AVAILABLE(macos(10.11))
@interface CNSaveRequest : NSObject

- (void)addContact:(CNMutableContact *)contact toContainerWithIdentifier:(nullable NSString *)identifier;
- (void)updateContact:(CNMutableContact *)contact;
- (void)deleteContact:(CNMutableContact *)contact;
- (void)addGroup:(CNMutableGroup *)group toContainerWithIdentifier:(nullable NSString *)identifier;
- (void)updateGroup:(CNMutableGroup *)group;
- (void)deleteGroup:(CNMutableGroup *)group;
- (void)addSubgroup:(CNGroup *)subgroup toGroup:(CNGroup *)group;
- (void)removeSubgroup:(CNGroup *)subgroup fromGroup:(CNGroup *)group;
- (void)addMember:(CNContact *)contact toGroup:(CNGroup *)group;
- (void)removeMember:(CNContact *)contact fromGroup:(CNGroup *)group;

@property (nullable, copy, NS_NONATOMIC_IOSONLY) NSString *transactionAuthor API_AVAILABLE(macos(12.3));
@property (NS_NONATOMIC_IOSONLY) BOOL shouldRefetchContacts API_AVAILABLE(macos(12.3));

@end

NS_ASSUME_NONNULL_END

#endif
