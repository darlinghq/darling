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

#include <Foundation/Foundation.h>

// A property of an address book record that has several values, each with a label and an identifier (for example the phone
// numbers of a person). Darling has no address book store, so a multi-value has no entries.
@interface ABMultiValue : NSObject

- (NSUInteger) count;
- (id) valueAtIndex: (NSUInteger) index;
- (NSString *) labelAtIndex: (NSUInteger) index;
- (NSString *) identifierAtIndex: (NSUInteger) index;
- (NSUInteger) indexForIdentifier: (NSString *) identifier;
- (id) valueForIdentifier: (NSString *) identifier;
- (NSString *) labelForIdentifier: (NSString *) identifier;
- (NSString *) primaryIdentifier;

@end
