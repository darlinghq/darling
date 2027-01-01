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

#ifndef CONTACTS_CNCONTACTSTORE_H
#define CONTACTS_CNCONTACTSTORE_H

#import <Contacts/CNContact.h>
#import <Contacts/CNContact+Predicates.h>

NS_ASSUME_NONNULL_BEGIN

@class CNContactFetchRequest, CNSaveRequest, CNGroup, CNContainer;

typedef NS_ENUM(NSInteger, CNEntityType) {
	CNEntityTypeContacts,
} API_AVAILABLE(macos(10.11));

typedef NS_ENUM(NSInteger, CNAuthorizationStatus) {
	CNAuthorizationStatusNotDetermined = 0,
	CNAuthorizationStatusRestricted,
	CNAuthorizationStatusDenied,
	CNAuthorizationStatusAuthorized,
} API_AVAILABLE(macos(10.11));

extern NSString * const CNContactStoreDidChangeNotification API_AVAILABLE(macos(10.11));

API_AVAILABLE(macos(10.11))
@interface CNContactStore : NSObject

+ (CNAuthorizationStatus)authorizationStatusForEntityType:(CNEntityType)entityType;
- (void)requestAccessForEntityType:(CNEntityType)entityType completionHandler:(void (^)(BOOL granted, NSError * _Nullable error))completionHandler;

- (nullable NSArray<CNContact *> *)unifiedContactsMatchingPredicate:(NSPredicate *)predicate keysToFetch:(NSArray<id<CNKeyDescriptor>> *)keys error:(NSError **)error;
- (nullable CNContact *)unifiedContactWithIdentifier:(NSString *)identifier keysToFetch:(NSArray<id<CNKeyDescriptor>> *)keys error:(NSError **)error;
- (nullable CNContact *)unifiedMeContactWithKeysToFetch:(NSArray<id<CNKeyDescriptor>> *)keys error:(NSError **)error;
- (BOOL)enumerateContactsWithFetchRequest:(CNContactFetchRequest *)fetchRequest error:(NSError **)error usingBlock:(void (NS_NOESCAPE ^)(CNContact *contact, BOOL *stop))block;

// No predicate gives all of them.
- (nullable NSArray<CNGroup *> *)groupsMatchingPredicate:(nullable NSPredicate *)predicate error:(NSError **)error;
- (nullable NSArray<CNContainer *> *)containersMatchingPredicate:(nullable NSPredicate *)predicate error:(NSError **)error;

- (BOOL)executeSaveRequest:(CNSaveRequest *)saveRequest error:(NSError **)error;
- (NSString *)defaultContainerIdentifier;

@end

NS_ASSUME_NONNULL_END

#endif
