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

#import <AddressBook/ABMultiValue.h>
#import <AddressBook/ABAddressBookC.h>

#define ABRaiseUnless(cond) \
	do { if (!(cond)) [NSException raise:NSInvalidArgumentException format:@"Invalid parameter not satisfying '%s'", #cond]; } while (0)

static NSString *ABNewIdentifier(void)
{
	CFUUIDRef uuid = CFUUIDCreate(kCFAllocatorDefault);
	NSString *identifier = (NSString *) CFUUIDCreateString(kCFAllocatorDefault, uuid);
	CFRelease(uuid);
	return [identifier autorelease];
}

// Values and labels are kept as copies, so that changing a mutable string afterwards does not change the multi-value.
static id ABCopyOf(id object)
{
	return [object respondsToSelector:@selector(copyWithZone:)] ? [object copy] : [object retain];
}

@implementation ABMultiValue

- (id)init
{
	self = [super init];
	if (self != nil)
	{
		_values = [[NSMutableArray alloc] init];
		_labels = [[NSMutableArray alloc] init];
		_identifiers = [[NSMutableArray alloc] init];
	}
	return self;
}

- (void)dealloc
{
	[_values release];
	[_labels release];
	[_identifiers release];
	[_primaryIdentifier release];
	[super dealloc];
}

- (void)_setEntriesFrom:(ABMultiValue *)other
{
	[_values setArray:other->_values];
	[_labels setArray:other->_labels];
	[_identifiers setArray:other->_identifiers];
	[_primaryIdentifier release];
	_primaryIdentifier = [other->_primaryIdentifier retain];
}

// The immutable class answers itself, the mutable one a new mutable multi-value (as on macOS: a copy of a mutable multi-value is
// still mutable). Identifiers are kept by every copy.
- (id)copyWithZone:(NSZone *)zone
{
	return [self retain];
}

- (id)mutableCopyWithZone:(NSZone *)zone
{
	ABMultiValue *copy = [[ABMutableMultiValue allocWithZone:zone] init];
	[copy _setEntriesFrom:self];
	return copy;
}

- (NSUInteger)count
{
	return [_values count];
}

- (id)valueAtIndex:(NSUInteger)index
{
	ABRaiseUnless(index < [self count]);
	return [_values objectAtIndex:index];
}

- (NSString *)labelAtIndex:(NSUInteger)index
{
	ABRaiseUnless(index < [self count]);
	return [_labels objectAtIndex:index];
}

- (NSString *)identifierAtIndex:(NSUInteger)index
{
	ABRaiseUnless(index < [self count]);
	return [_identifiers objectAtIndex:index];
}

- (NSUInteger)indexForIdentifier:(NSString *)identifier
{
	ABRaiseUnless(identifier != nil);
	return [_identifiers indexOfObject:identifier];
}

- (NSString *)primaryIdentifier
{
	return _primaryIdentifier;
}

- (id)valueForIdentifier:(NSString *)identifier
{
	NSUInteger index = [self indexForIdentifier:identifier];
	return index == NSNotFound ? nil : [_values objectAtIndex:index];
}

- (id)labelForIdentifier:(NSString *)identifier
{
	NSUInteger index = [self indexForIdentifier:identifier];
	return index == NSNotFound ? nil : [_labels objectAtIndex:index];
}

// The type of one value, or kABErrorInProperty when it is not one of the property types. Booleans have no property type.
static ABPropertyType ABTypeOfValue(id value)
{
	if ([value isKindOfClass:[NSString class]])
		return kABStringProperty;
	if ([value isKindOfClass:[NSNumber class]])
	{
		if (CFGetTypeID((CFTypeRef) value) == CFBooleanGetTypeID())
			return kABErrorInProperty;
		return CFNumberIsFloatType((CFNumberRef) value) ? kABRealProperty : kABIntegerProperty;
	}
	if ([value isKindOfClass:[NSDate class]])
		return kABDateProperty;
	if ([value isKindOfClass:[NSArray class]])
		return kABArrayProperty;
	if ([value isKindOfClass:[NSDictionary class]])
		return kABDictionaryProperty;
	if ([value isKindOfClass:[NSData class]])
		return kABDataProperty;
	return kABErrorInProperty;
}

- (ABPropertyType)propertyType
{
	if ([_values count] == 0)
		return kABErrorInProperty;
	ABPropertyType type = ABTypeOfValue([_values objectAtIndex:0]);
	for (id value in _values)
	{
		if (ABTypeOfValue(value) != type)
			return kABErrorInProperty;
	}
	return type == kABErrorInProperty ? kABErrorInProperty : (type | kABMultiValueMask);
}

- (NSUInteger)countByEnumeratingWithState:(NSFastEnumerationState *)state objects:(id *)buffer count:(NSUInteger)len
{
	// Enumerates the identifiers, in order.
	return [_identifiers countByEnumeratingWithState:state objects:buffer count:len];
}

- (BOOL)isEqual:(id)other
{
	if (other == self)
		return YES;
	if (![other isKindOfClass:[ABMultiValue class]] || [other class] != [self class])
		return NO;
	ABMultiValue *o = other;
	return [_values isEqual:o->_values] && [_labels isEqual:o->_labels] && [_identifiers isEqual:o->_identifiers] &&
	       (_primaryIdentifier == o->_primaryIdentifier || [_primaryIdentifier isEqual:o->_primaryIdentifier]);
}

- (NSUInteger)hash
{
	return [_identifiers hash];
}

@end

@implementation ABMutableMultiValue

// A copy of a mutable multi-value is a new mutable multi-value.
- (id)copyWithZone:(NSZone *)zone
{
	return [self mutableCopyWithZone:zone];
}

- (NSString *)insertValue:(id)value withLabel:(NSString *)label atIndex:(NSUInteger)index
{
	ABRaiseUnless(value != nil && label != nil && index <= [self count]);
	NSString *identifier = ABNewIdentifier();
	id valueCopy = ABCopyOf(value);
	id labelCopy = ABCopyOf(label);
	[_values insertObject:valueCopy atIndex:index];
	[_labels insertObject:labelCopy atIndex:index];
	[_identifiers insertObject:identifier atIndex:index];
	[valueCopy release];
	[labelCopy release];
	if (_primaryIdentifier == nil)
		_primaryIdentifier = [identifier retain];
	return identifier;
}

- (NSString *)addValue:(id)value withLabel:(NSString *)label
{
	ABRaiseUnless(value != nil && label != nil);
	return [self insertValue:value withLabel:label atIndex:[self count]];
}

- (BOOL)removeValueAndLabelAtIndex:(NSUInteger)index
{
	ABRaiseUnless(index < [self count]);
	NSString *identifier = [[_identifiers objectAtIndex:index] retain];
	[_values removeObjectAtIndex:index];
	[_labels removeObjectAtIndex:index];
	[_identifiers removeObjectAtIndex:index];
	if ([identifier isEqualToString:_primaryIdentifier])
	{
		// The first remaining value becomes the primary one.
		[_primaryIdentifier release];
		_primaryIdentifier = [_identifiers count] > 0 ? [[_identifiers objectAtIndex:0] retain] : nil;
	}
	[identifier release];
	return YES;
}

- (BOOL)replaceValueAtIndex:(NSUInteger)index withValue:(id)value
{
	ABRaiseUnless(index < [self count] && value != nil);
	id copy = ABCopyOf(value);
	[_values replaceObjectAtIndex:index withObject:copy];
	[copy release];
	return YES;
}

- (BOOL)replaceLabelAtIndex:(NSUInteger)index withLabel:(NSString *)label
{
	ABRaiseUnless(index < [self count] && label != nil);
	id copy = ABCopyOf(label);
	[_labels replaceObjectAtIndex:index withObject:copy];
	[copy release];
	return YES;
}

- (BOOL)setPrimaryIdentifier:(NSString *)identifier
{
	ABRaiseUnless(identifier != nil);
	NSUInteger index = [_identifiers indexOfObject:identifier];
	if (index == NSNotFound)
		return NO;
	[_primaryIdentifier release];
	_primaryIdentifier = [[_identifiers objectAtIndex:index] retain];
	return YES;
}

@end

// The C API. The references are the Objective-C objects themselves. Where an Objective-C method raises, the function answers
// false or NULL.

static ABMultiValue *ABObject(ABMultiValueRef ref)
{
	return (ABMultiValue *) ref;
}

static BOOL ABIndexInRange(ABMultiValueRef ref, CFIndex index)
{
	return index >= 0 && (NSUInteger) index < [ABObject(ref) count];
}

ABMultiValueRef ABMultiValueCreate(void)
{
	return (ABMultiValueRef) [[ABMultiValue alloc] init];
}

ABMutableMultiValueRef ABMultiValueCreateMutable(void)
{
	return (ABMutableMultiValueRef) [[ABMutableMultiValue alloc] init];
}

CFIndex ABMultiValueCount(ABMultiValueRef multiValue)
{
	return (CFIndex) [ABObject(multiValue) count];
}

CFTypeRef ABMultiValueCopyValueAtIndex(ABMultiValueRef multiValue, CFIndex index)
{
	return ABIndexInRange(multiValue, index) ? (CFTypeRef) [[ABObject(multiValue) valueAtIndex:index] retain] : NULL;
}

CFStringRef ABMultiValueCopyLabelAtIndex(ABMultiValueRef multiValue, CFIndex index)
{
	return ABIndexInRange(multiValue, index) ? (CFStringRef) [[ABObject(multiValue) labelAtIndex:index] retain] : NULL;
}

CFStringRef ABMultiValueCopyIdentifierAtIndex(ABMultiValueRef multiValue, CFIndex index)
{
	return ABIndexInRange(multiValue, index) ? (CFStringRef) [[ABObject(multiValue) identifierAtIndex:index] retain] : NULL;
}

CFStringRef ABMultiValueCopyPrimaryIdentifier(ABMultiValueRef multiValue)
{
	return (CFStringRef) [[ABObject(multiValue) primaryIdentifier] retain];
}

CFIndex ABMultiValueIndexForIdentifier(ABMultiValueRef multiValue, CFStringRef identifier)
{
	if (identifier == NULL)
		return NSNotFound;
	return (CFIndex) [ABObject(multiValue) indexForIdentifier:(NSString *) identifier];
}

ABPropertyType ABMultiValuePropertyType(ABMultiValueRef multiValue)
{
	return [ABObject(multiValue) propertyType];
}

ABMultiValueRef ABMultiValueCreateCopy(ABMultiValueRef multiValue)
{
	return (ABMultiValueRef) [ABObject(multiValue) copy];
}

ABMutableMultiValueRef ABMultiValueCreateMutableCopy(ABMultiValueRef multiValue)
{
	return (ABMutableMultiValueRef) [ABObject(multiValue) mutableCopy];
}

bool ABMultiValueInsert(ABMutableMultiValueRef multiValue, CFTypeRef value, CFStringRef label, CFIndex index, CFStringRef *outIdentifier)
{
	ABMutableMultiValue *object = (ABMutableMultiValue *) multiValue;
	if (value == NULL || label == NULL || index < 0 || (NSUInteger) index > [object count])
		return false;
	NSString *identifier = [object insertValue:(id) value withLabel:(NSString *) label atIndex:index];
	if (outIdentifier != NULL)
		*outIdentifier = (CFStringRef) [identifier retain];
	return true;
}

bool ABMultiValueAdd(ABMutableMultiValueRef multiValue, CFTypeRef value, CFStringRef label, CFStringRef *outIdentifier)
{
	return ABMultiValueInsert(multiValue, value, label, [(ABMultiValue *) multiValue count], outIdentifier);
}

bool ABMultiValueRemove(ABMutableMultiValueRef multiValue, CFIndex index)
{
	return ABIndexInRange(multiValue, index) && [(ABMutableMultiValue *) multiValue removeValueAndLabelAtIndex:index];
}

bool ABMultiValueReplaceValue(ABMutableMultiValueRef multiValue, CFTypeRef value, CFIndex index)
{
	return value != NULL && ABIndexInRange(multiValue, index) && [(ABMutableMultiValue *) multiValue replaceValueAtIndex:index withValue:(id) value];
}

bool ABMultiValueReplaceLabel(ABMutableMultiValueRef multiValue, CFStringRef label, CFIndex index)
{
	return label != NULL && ABIndexInRange(multiValue, index) && [(ABMutableMultiValue *) multiValue replaceLabelAtIndex:index withLabel:(NSString *) label];
}

bool ABMultiValueSetPrimaryIdentifier(ABMutableMultiValueRef multiValue, CFStringRef identifier)
{
	return identifier != NULL && [(ABMutableMultiValue *) multiValue setPrimaryIdentifier:(NSString *) identifier];
}
