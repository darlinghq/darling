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

// Not installed. The contacts, groups and memberships of the user in one file, shared by all processes of the user.
#import <Contacts/CNContact.h>
#import <Contacts/CNContainer.h>
#import <Contacts/CNGroup.h>
#import <Contacts/CNSaveRequest.h>

__attribute__((visibility("hidden"))) NSError *CNContactStoreError(NSInteger code, NSString *identifier, id record);

__attribute__((visibility("hidden")))
@interface CNContactDatabase : NSObject

// What the file holds now. nil with an error when it cannot be read; a missing file is an empty database.
+ (instancetype)databaseWithError:(NSError **)error;

// Carries out all steps or none.
+ (BOOL)executeSaveRequest:(CNSaveRequest *)request error:(NSError **)error;

+ (CNContainer *)container;

// With all keys, in no particular order.
- (NSArray *)contacts;
- (CNContact *)contactWithIdentifier:(NSString *)identifier;
- (NSArray *)groups;
- (CNGroup *)groupWithIdentifier:(NSString *)identifier;
- (NSSet *)memberIdentifiersOfGroup:(NSString *)identifier;
- (NSSet *)subgroupIdentifiersOfGroup:(NSString *)identifier;

@end
