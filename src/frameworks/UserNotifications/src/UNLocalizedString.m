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

#import <UserNotifications/UNLocalizedString.h>

// Substitutes the objects of `arguments` for the object specifiers of `format`: %@ takes the next object, %n$@ the nth
// (counting from 1), %% is a percent sign. An object specifier that has no argument, and any other conversion, stays as
// written.
static NSString *UNSubstituteArguments(NSString *format, NSArray *arguments)
{
	NSMutableString *result = [NSMutableString stringWithCapacity:format.length];
	NSUInteger length = format.length;
	NSUInteger next = 0;
	NSUInteger i = 0;
	while (i < length)
	{
		unichar c = [format characterAtIndex:i++];
		if (c != '%' || i == length)
		{
			[result appendFormat:@"%C", c];
			continue;
		}

		unichar spec = [format characterAtIndex:i];
		if (spec == '%')
		{
			[result appendString:@"%"];
			i++;
			continue;
		}

		NSUInteger digitsEnd = i;
		NSUInteger position = 0;
		while (digitsEnd < length && [format characterAtIndex:digitsEnd] >= '0' && [format characterAtIndex:digitsEnd] <= '9')
			position = position * 10 + ([format characterAtIndex:digitsEnd++] - '0');

		NSUInteger specEnd = 0;
		NSUInteger index = 0;
		if (spec == '@')
		{
			specEnd = i + 1;
			index = next;
		}
		else if (position > 0 && digitsEnd + 1 < length && [format characterAtIndex:digitsEnd] == '$' && [format characterAtIndex:digitsEnd + 1] == '@')
		{
			specEnd = digitsEnd + 2;
			index = position - 1;
		}

		if (specEnd == 0 || index >= arguments.count)
		{
			[result appendString:@"%"];
			continue;
		}
		if (spec == '@')
			next++;
		[result appendString:[arguments[index] description]];
		i = specEnd;
	}
	return result;
}

@implementation UNLocalizedString

+ (BOOL)supportsSecureCoding
{
	return YES;
}

// QUIRK: a nil or empty key gives nil instead of a string (the documented contract takes a non-nil key). Evidence: black-box
// observation on macOS 26.7.3 and 10.14.4 (tier 2). Test: tests/src/usernotifications_localized_string.m (nil and empty key).
+ (instancetype)localizedStringWithKey:(NSString *)key arguments:(NSArray *)arguments
{
	if (![key isKindOfClass:[NSString class]] || key.length == 0)
		return nil;
	UNLocalizedString *string = [[self alloc] init];
	string->_key = [key copy];
	string->_arguments = [arguments copy];
	return [string autorelease];
}

- (void)dealloc
{
	[_key release];
	[_arguments release];
	[super dealloc];
}

- (NSString *)key
{
	return _key;
}

- (NSArray *)arguments
{
	return _arguments;
}

// The characters of the string are the key's: localization happens at delivery, not here.
- (NSUInteger)length
{
	return _key.length;
}

- (unichar)characterAtIndex:(NSUInteger)index
{
	return [_key characterAtIndex:index];
}

- (void)getCharacters:(unichar *)buffer range:(NSRange)range
{
	[_key getCharacters:buffer range:range];
}

- (BOOL)isEqual:(id)other
{
	if (other == self)
		return YES;
	if (![other isKindOfClass:[UNLocalizedString class]])
		return NO;
	UNLocalizedString *o = other;
	return [_key isEqualToString:o->_key] && (_arguments == o->_arguments || [_arguments isEqual:o->_arguments]);
}

- (NSUInteger)hash
{
	return [_key hash] ^ [_arguments hash];
}

- (id)copyWithZone:(NSZone *)zone
{
	return [self retain];
}

// Archives as a UNLocalizedString, not as the plain NSString its characters would make it.
- (Class)classForCoder
{
	return [UNLocalizedString class];
}

- (Class)classForKeyedArchiver
{
	return [UNLocalizedString class];
}

- (id)initWithCoder:(NSCoder *)coder
{
	if (![coder allowsKeyedCoding])
	{
		[self release];
		return nil;
	}
	NSString *key = [coder decodeObjectOfClass:[NSString class] forKey:@"key"];
	NSArray *arguments = [coder decodeObjectOfClasses:[NSSet setWithObjects:[NSArray class], [NSString class], [NSNumber class],
	                                                  [NSDate class], [NSData class], [NSDictionary class], nil]
	                                           forKey:@"arguments"];
	[self release];
	return [[UNLocalizedString localizedStringWithKey:key arguments:arguments] retain];
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	if (![coder allowsKeyedCoding])
		return;
	[coder encodeObject:_key forKey:@"key"];
	[coder encodeObject:_arguments forKey:@"arguments"];
}

- (NSString *)resolvedString
{
	return [self resolvedStringUsingBundle:[NSBundle mainBundle]];
}

- (NSString *)resolvedStringUsingBundle:(NSBundle *)bundle
{
	NSString *format = [bundle localizedStringForKey:_key value:_key table:nil];
	return UNSubstituteArguments(format, _arguments ?: @[]);
}

@end
