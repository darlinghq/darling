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

// A mutable string that carries attributes, for accessibility labels. The behavior was measured on macOS 26.7.3.
// Test: tests/src/axruntime_attributed_string.m
#import <AXRuntime/AXRuntime.h>

@implementation AXAttributedString

+ (instancetype)axAttributedStringWithString:(NSString *)string
{
	return [[[self alloc] initWithString:string] autorelease];
}

- (instancetype)init
{
	if ((self = [super init])) {
		_string = [NSMutableAttributedString new];
	}
	return self;
}

- (instancetype)initWithString:(NSString *)string
{
	if ((self = [self init])) {
		[self appendString:string ? string : @""];
	}
	return self;
}

- (instancetype)initWithCFAttributedString:(CFAttributedStringRef)string
{
	if ((self = [self init])) {
		if (string == NULL) {
			[self release];
			return nil;
		}
		[_string setAttributedString:(NSAttributedString *)string];
	}
	return self;
}

- (void)dealloc
{
	[_string release];
	[super dealloc];
}

- (id)copyWithZone:(NSZone *)zone
{
	return [[[self class] allocWithZone:zone] initWithString:self];
}

- (id)mutableCopyWithZone:(NSZone *)zone
{
	return [self copyWithZone:zone];
}

// An archive keeps only the characters.
- (Class)classForCoder
{
	return [NSString class];
}

- (NSUInteger)length
{
	return [_string length];
}

- (unichar)characterAtIndex:(NSUInteger)index
{
	return [[_string string] characterAtIndex:index];
}

- (void)getCharacters:(unichar *)buffer range:(NSRange)range
{
	[[_string string] getCharacters:buffer range:range];
}

- (NSString *)substringWithRange:(NSRange)range
{
	CFAttributedStringRef part = (CFAttributedStringRef)[_string attributedSubstringFromRange:range];
	return [[[[self class] alloc] initWithCFAttributedString:part] autorelease];
}

- (void)replaceCharactersInRange:(NSRange)range withString:(NSString *)string
{
	[_string replaceCharactersInRange:range withString:string];
}

// Appended text brings its own attributes or none; the other edits extend the attributes around them.
- (void)appendString:(NSString *)string
{
	if ([string isAXAttributedString]) {
		[self appendAXAttributedString:(AXAttributedString *)string];
	} else {
		[_string appendAttributedString:[[[NSAttributedString alloc] initWithString:string] autorelease]];
	}
}

- (void)appendFormat:(NSString *)format, ...
{
	va_list arguments;
	va_start(arguments, format);
	NSString *string = [[NSString alloc] initWithFormat:format arguments:arguments];
	va_end(arguments);
	[self appendString:string];
	[string release];
}

- (void)appendAXAttributedString:(AXAttributedString *)string
{
	if (string != nil) {
		// A copy, because a string can be appended to itself
		NSAttributedString *added = [(NSAttributedString *)[string cfAttributedString] copy];
		[_string appendAttributedString:added];
		[added release];
	}
}

// These two keep only the attributes of the first character.
- (NSString *)uppercaseString
{
	AXAttributedString *result = [[self copy] autorelease];
	[result setString:[[self string] uppercaseString]];
	return result;
}

- (NSString *)lowercaseString
{
	AXAttributedString *result = [[self copy] autorelease];
	[result setString:[[self string] lowercaseString]];
	return result;
}

- (NSString *)string
{
	return [[[_string string] copy] autorelease];
}

- (NSAttributedString *)attributedString
{
	return _string;
}

- (CFAttributedStringRef)cfAttributedString
{
	return (CFAttributedStringRef)_string;
}

- (BOOL)isAXAttributedString
{
	return YES;
}

- (void)setAttribute:(id)value forKey:(NSString *)key
{
	[self setAttribute:value forKey:key withRange:NSMakeRange(0, [self length])];
}

// A nil value removes the attribute. A range that is not inside the string changes nothing.
- (void)setAttribute:(id)value forKey:(NSString *)key withRange:(NSRange)range
{
	if (key == nil || range.location > [self length] || range.length > [self length] - range.location) {
		return;
	}
	if (value != nil) {
		[_string addAttribute:key value:value range:range];
	} else {
		[_string removeAttribute:key range:range];
	}
}

- (void)setAttributes:(NSDictionary *)attributes
{
	[self setAttributes:attributes withRange:NSMakeRange(0, [self length])];
}

// Adds to the attributes that are there.
- (void)setAttributes:(NSDictionary *)attributes withRange:(NSRange)range
{
	for (NSString *key in attributes) {
		[self setAttribute:[attributes objectForKey:key] forKey:key withRange:range];
	}
}

- (void)removeAttributes:(id<NSFastEnumeration>)keys
{
	for (NSString *key in keys) {
		[self setAttribute:nil forKey:key];
	}
}

- (NSDictionary *)attributesAtIndex:(NSUInteger)index effectiveRange:(NSRange *)range
{
	return [_string attributesAtIndex:index effectiveRange:range];
}

- (void)enumerateAttributesUsingBlock:(void (^)(NSDictionary *attributes, NSRange range, BOOL *stop))block
{
	[_string enumerateAttributesInRange:NSMakeRange(0, [_string length]) options:0 usingBlock:block];
}

// The first value of the attribute anywhere in the string
- (id)attributeValueForKey:(NSString *)key
{
	__block id found = nil;
	if (key != nil) {
		[self enumerateAttributesUsingBlock:^(NSDictionary *attributes, NSRange range, BOOL *stop) {
			found = [attributes objectForKey:key];
			*stop = found != nil;
		}];
	}
	return [[found retain] autorelease];
}

- (BOOL)hasAttribute:(NSString *)key
{
	return [self attributeValueForKey:key] != nil;
}

// All attributes of the string; the last value wins.
- (NSDictionary *)coalescedAttributes
{
	NSMutableDictionary *all = [NSMutableDictionary dictionary];
	[self enumerateAttributesUsingBlock:^(NSDictionary *attributes, NSRange range, BOOL *stop) {
		[all addEntriesFromDictionary:attributes];
	}];
	return all;
}

@end

@implementation NSString (AXAttributedString)

- (BOOL)isAXAttributedString
{
	return NO;
}

@end
