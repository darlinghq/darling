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

// Not installed. The text of vCards.
#import <Contacts/CNContact.h>

__attribute__((visibility("hidden"))) NSString *CNVCardStringFromContact(CNContact *contact);
__attribute__((visibility("hidden"))) NSArray *CNContactsFromVCardString(NSString *string);

// Service -> URL scheme of an IMPP line, and service -> older property for the services that have one.
__attribute__((visibility("hidden"))) NSDictionary *CNVCardMessageSchemes(void);
__attribute__((visibility("hidden"))) NSDictionary *CNVCardMessageProperties(void);
