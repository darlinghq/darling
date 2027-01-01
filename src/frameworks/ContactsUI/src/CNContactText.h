/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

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

// Not installed. The text of contacts and their values, for the card and the picker.
#import <Contacts/Contacts.h>

// In Contacts, for ContactsUI: one descriptor for several.
@interface CNContact (DarlingContactsUI)
+ (id<CNKeyDescriptor>)_darlingDescriptorForDescriptors:(NSArray *)descriptors;
@end

// The name to show, never empty.
__attribute__((visibility("hidden"))) NSString *CNUINameOfContact(CNContact *contact);

// The values of a key as properties; none if it was not fetched or has no value.
__attribute__((visibility("hidden"))) NSArray<CNContactProperty *> *CNUIPropertiesOfContact(CNContact *contact, NSString *key);

// The label of a labeled value, or else the name of the key.
__attribute__((visibility("hidden"))) NSString *CNUITitleOfProperty(CNContactProperty *property);

__attribute__((visibility("hidden"))) NSString *CNUITextOfProperty(CNContactProperty *property);
