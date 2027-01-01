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

#ifndef CONTACTS_CNCONTACTFETCHREQUEST_H
#define CONTACTS_CNCONTACTFETCHREQUEST_H

#import <Contacts/CNContact.h>
#import <Contacts/CNFetchRequest.h>
#import <Contacts/CNKeyDescriptor.h>

NS_ASSUME_NONNULL_BEGIN

API_AVAILABLE(macos(10.11))
@interface CNContactFetchRequest : CNFetchRequest <NSSecureCoding>

- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;
- (instancetype)initWithKeysToFetch:(NSArray<id<CNKeyDescriptor>> *)keysToFetch NS_DESIGNATED_INITIALIZER;

// nil fetches all contacts.
@property (nullable, copy, NS_NONATOMIC_IOSONLY) NSPredicate *predicate;
@property (copy, NS_NONATOMIC_IOSONLY) NSArray<id<CNKeyDescriptor>> *keysToFetch;
@property (NS_NONATOMIC_IOSONLY) BOOL mutableObjects API_AVAILABLE(macos(10.12));
@property (NS_NONATOMIC_IOSONLY) BOOL unifyResults;
@property (NS_NONATOMIC_IOSONLY) CNContactSortOrder sortOrder;

@end

NS_ASSUME_NONNULL_END

#endif
