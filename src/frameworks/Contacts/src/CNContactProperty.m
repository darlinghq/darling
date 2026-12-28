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

#import <Contacts/CNContactProperty.h>
#import <Contacts/CNContact.h>
#import <darling-stub-forwarding.h>

#if __LP64__

@implementation CNContactProperty {
	CNContact *_contact;
	NSString *_key;
	NSString *_identifier; // which of the labeled values, nil for a single value
}

@synthesize contact = _contact;
@synthesize key = _key;
@synthesize identifier = _identifier;

// Darling's own, for ContactsUI: public API makes no property. nil if the contact has no such value, or if it is one of
// several and has no identifier.
- (instancetype)_darlingInitWithContact:(CNContact *)contact key:(NSString *)key identifier:(NSString *)identifier
{
	if ((self = [super init]))
	{
		_contact = [contact copy];
		_key = [key copy];
		_identifier = [identifier copy];
		if (_contact == nil || _key == nil || (_identifier ? [self _labeledValue] == nil : [[self value] isKindOfClass:[NSArray class]]))
		{
			[self release];
			return nil;
		}
	}
	return self;
}

- (void)dealloc
{
	[_contact release];
	[_key release];
	[_identifier release];
	[super dealloc];
}

- (CNLabeledValue *)_labeledValue
{
	id values = _identifier ? [_contact valueForKey:_key] : nil;
	if ([values isKindOfClass:[NSArray class]])
		for (CNLabeledValue *value in values)
			if ([[value identifier] isEqual:_identifier])
				return value;
	return nil;
}

- (id)value
{
	return _identifier ? [[self _labeledValue] value] : [_contact valueForKey:_key];
}

- (NSString *)label
{
	return [[self _labeledValue] label];
}

- (id)copyWithZone:(NSZone *)zone
{
	return [self retain];
}

// GUESS: equal if all the parts are.
- (BOOL)isEqual:(id)object
{
	if (self == object)
		return YES;
	if (![object isKindOfClass:[CNContactProperty class]])
		return NO;
	CNContactProperty *other = object;
	return [_contact isEqual:other->_contact] && [_key isEqual:other->_key] && (_identifier == other->_identifier || [_identifier isEqual:other->_identifier]);
}

- (NSUInteger)hash
{
	return [_contact hash] ^ [_key hash] ^ [_identifier hash];
}

+ (BOOL)supportsSecureCoding
{
	return YES;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeObject:_contact forKey:@"contact"];
	[coder encodeObject:_key forKey:@"key"];
	[coder encodeObject:_identifier forKey:@"identifier"];
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	CNContact *contact = [coder decodeObjectOfClass:[CNContact class] forKey:@"contact"];
	NSString *key = [coder decodeObjectOfClass:[NSString class] forKey:@"key"];
	NSString *identifier = [coder decodeObjectOfClass:[NSString class] forKey:@"identifier"];
	// The decoder does not check the class of every plain value, and an unknown key would raise later.
	if (![contact isKindOfClass:[CNContact class]] || ![key isKindOfClass:[NSString class]] || (identifier && ![identifier isKindOfClass:[NSString class]])
		|| ([CNContact localizedStringForKey:key] == nil || ![contact isKeyAvailable:key]))
	{
		[self release];
		return nil;
	}
	return [self _darlingInitWithContact:contact key:key identifier:identifier];
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

@end

#else

// The properties and methods of the public header have no implementation in the 32-bit stub.
#pragma clang diagnostic ignored "-Wobjc-property-implementation"
#pragma clang diagnostic ignored "-Wincomplete-implementation"
#pragma clang diagnostic ignored "-Wprotocol"

@implementation CNContactProperty

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

@end

#endif
