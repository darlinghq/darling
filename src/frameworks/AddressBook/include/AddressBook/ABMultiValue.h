/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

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

#ifndef _ADDRESSBOOK_ABMULTIVALUE_H_
#define _ADDRESSBOOK_ABMULTIVALUE_H_

#import <Foundation/Foundation.h>
#import <AddressBook/ABTypedefs.h>

// A property of an address book record that holds several values, each with a label and an identifier (for example the phone
// numbers of a person). The values of one multi-value are of one type. An index can go stale when somebody adds, removes or
// reorders values; an identifier is a unique id that stays with its value/label pair.
//
// The classes are toll-free bridged with ABMultiValueRef / ABMutableMultiValueRef of ABAddressBookC.h.
@interface ABMultiValue : NSObject <NSCopying, NSMutableCopying, NSFastEnumeration>
{
@protected
	NSMutableArray *_values;
	NSMutableArray *_labels;
	NSMutableArray *_identifiers;
	NSString *_primaryIdentifier;
}

// The number of value/label pairs.
- (NSUInteger)count;
// These three raise NSInvalidArgumentException when the index is out of bounds.
- (id)valueAtIndex:(NSUInteger)index;
- (NSString *)labelAtIndex:(NSUInteger)index;
- (NSString *)identifierAtIndex:(NSUInteger)index;
// NSNotFound when there is no such identifier. Raises NSInvalidArgumentException for nil.
- (NSUInteger)indexForIdentifier:(NSString *)identifier;
// The identifier of the primary value (the first value added, until another is made primary); nil when empty.
- (NSString *)primaryIdentifier;
// kABMultiXXXXProperty for the type shared by all values, or kABErrorInProperty when the multi-value is empty or its values are
// of different types.
- (ABPropertyType)propertyType;
// Raise NSInvalidArgumentException for a nil identifier, answer nil when there is no such identifier.
- (id)valueForIdentifier:(NSString *)identifier;
- (id)labelForIdentifier:(NSString *)identifier;

@end

@interface ABMutableMultiValue : ABMultiValue

// Add or insert a value/label pair and answer its identifier. Raise NSInvalidArgumentException for a nil value or label, and for
// an index beyond the count.
- (NSString *)addValue:(id)value withLabel:(NSString *)label;
- (NSString *)insertValue:(id)value withLabel:(NSString *)label atIndex:(NSUInteger)index;
// Raise NSInvalidArgumentException when the index is out of bounds (and the value or label is nil).
- (BOOL)removeValueAndLabelAtIndex:(NSUInteger)index;
- (BOOL)replaceValueAtIndex:(NSUInteger)index withValue:(id)value;
- (BOOL)replaceLabelAtIndex:(NSUInteger)index withLabel:(NSString *)label;
// NO when there is no such identifier. Raises NSInvalidArgumentException for nil.
- (BOOL)setPrimaryIdentifier:(NSString *)identifier;

@end

#endif
