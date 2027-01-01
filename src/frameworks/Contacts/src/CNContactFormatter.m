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

#import <Contacts/CNContactFormatter.h>
#import <darling-stub-forwarding.h>
#import "CNContactInternal.h"

#if __LP64__

typedef enum { ScriptNone, ScriptOther, ScriptEastAsian, ScriptKatakana } Script;

// Whether a name is written only in Han, Hiragana, Katakana or Hangul, and whether only in Katakana.
static Script scriptOfNames(NSString *names)
{
	if ([names length] == 0)
		return ScriptNone;
	BOOL katakana = YES;
	for (NSUInteger i = 0; i < [names length]; i++)
	{
		unichar c = [names characterAtIndex:i];
		if (c == 0x3099 || c == 0x309A) // the combining sound marks of both kana
			continue;
		BOOL kana = (c >= 0x30A0 && c <= 0x30FF) || (c >= 0x31F0 && c <= 0x31FF) || (c >= 0xFF66 && c <= 0xFF9F);
		BOOL han = (c >= 0x2E80 && c <= 0x2FDF) || c == 0x3005 || (c >= 0x3400 && c <= 0x9FFF) || (c >= 0xF900 && c <= 0xFAFF)
			|| (c >= 0xD840 && c <= 0xD88D) || (c >= 0xDC00 && c <= 0xDFFF); // the supplementary planes 2 and 3, as surrogates
		BOOL other = (c >= 0x3040 && c <= 0x309F) || (c >= 0x1100 && c <= 0x11FF) || (c >= 0x3130 && c <= 0x318F) || (c >= 0xAC00 && c <= 0xD7AF);
		if (!kana && !han && !other)
			return ScriptOther;
		if (!kana)
			katakana = NO;
	}
	return katakana ? ScriptKatakana : ScriptEastAsian;
}

static Script scriptOfContact(CNContact *contact)
{
	return scriptOfNames([contact.givenName stringByAppendingString:contact.familyName]);
}

@implementation CNContactFormatter {
	CNContactFormatterStyle _style;
}

@synthesize style = _style;

+ (id<CNKeyDescriptor>)descriptorForRequiredKeysForStyle:(CNContactFormatterStyle)style
{
	NSArray *keys = @[CNContactTypeKey, CNContactGivenNameKey, CNContactFamilyNameKey];
	if (style == CNContactFormatterStylePhoneticFullName)
		keys = [keys arrayByAddingObjectsFromArray:@[CNContactPhoneticGivenNameKey, CNContactPhoneticMiddleNameKey, CNContactPhoneticFamilyNameKey, CNContactPhoneticOrganizationNameKey]];
	else
		keys = [keys arrayByAddingObjectsFromArray:@[CNContactNamePrefixKey, CNContactMiddleNameKey, CNContactNameSuffixKey, CNContactNicknameKey, CNContactOrganizationNameKey]];
	return CNContactDescriptorForKeys(keys);
}

+ (id<CNKeyDescriptor>)descriptorForRequiredKeysForNameOrder
{
	return CNContactDescriptorForKeys(@[CNContactGivenNameKey, CNContactFamilyNameKey]);
}

+ (id<CNKeyDescriptor>)descriptorForRequiredKeysForDelimiter
{
	return CNContactDescriptorForKeys(@[CNContactGivenNameKey, CNContactFamilyNameKey]);
}

// QUIRK: the family name comes first if both names are written in Han, Kana or Hangul, and the names are then joined
// without a space, Katakana names with a middle dot. Undocumented; black-box observation on macOS 26.7.3 (tier 2), with the
// en_US locale. Test: tests/src/contacts_contact.m
// GUESS: the locale does not change the order, and any other character, even a space, makes the name a western one.
+ (CNContactDisplayNameOrder)nameOrderForContact:(CNContact *)contact
{
	return scriptOfContact(contact) >= ScriptEastAsian ? CNContactDisplayNameOrderFamilyNameFirst : CNContactDisplayNameOrderGivenNameFirst;
}

// QUIRK: nil and a contact without a name give a space. Apple documents an empty string for them.
// Black-box observation on macOS 26.7.3 (tier 2). Test: tests/src/contacts_contact.m
+ (NSString *)delimiterForContact:(CNContact *)contact
{
	switch (scriptOfContact(contact))
	{
		case ScriptEastAsian: return @"";
		case ScriptKatakana: return @"\u30FB";
		default: return @" ";
	}
}

// QUIRK: an organization shows its name, or else that of a person; a person shows the name, or else nickname or
// organization, and what is only white space gives nil. Undocumented; black-box observation on macOS 26.7.3 (tier 2). Test:
// tests/src/contacts_contact.m
+ (NSAttributedString *)attributedStringFromContact:(CNContact *)contact style:(CNContactFormatterStyle)style defaultAttributes:(NSDictionary *)attributes
{
	BOOL familyFirst = [self nameOrderForContact:contact] == CNContactDisplayNameOrderFamilyNameFirst;
	NSArray *person, *organization, *nickname = @[];
	NSString *delimiter = @" ";
	if (style == CNContactFormatterStylePhoneticFullName)
	{
		person = familyFirst ? @[CNContactPhoneticFamilyNameKey, CNContactPhoneticGivenNameKey, CNContactPhoneticMiddleNameKey]
			: @[CNContactPhoneticGivenNameKey, CNContactPhoneticMiddleNameKey, CNContactPhoneticFamilyNameKey];
		organization = @[CNContactPhoneticOrganizationNameKey];
	}
	else
	{
		person = familyFirst ? @[CNContactNamePrefixKey, CNContactFamilyNameKey, CNContactGivenNameKey, CNContactMiddleNameKey, CNContactNameSuffixKey]
			: @[CNContactNamePrefixKey, CNContactGivenNameKey, CNContactMiddleNameKey, CNContactFamilyNameKey, CNContactNameSuffixKey];
		organization = @[CNContactOrganizationNameKey];
		nickname = @[CNContactNicknameKey];
		delimiter = [self delimiterForContact:contact];
	}
	NSArray *choices = contact.contactType == CNContactTypeOrganization ? @[organization, person, nickname] : @[person, nickname, organization];
	for (NSArray *keys in choices)
	{
		NSMutableAttributedString *result = [[[NSMutableAttributedString alloc] init] autorelease];
		for (NSString *key in keys)
		{
			NSString *part = [contact valueForKey:key];
			if ([part length] == 0)
				continue;
			if ([result length] > 0)
				[result appendAttributedString:[[[NSAttributedString alloc] initWithString:delimiter attributes:attributes] autorelease]];
			NSMutableDictionary *marked = [NSMutableDictionary dictionaryWithDictionary:attributes ?: @{}];
			[marked setObject:key forKey:CNContactPropertyAttribute];
			[result appendAttributedString:[[[NSAttributedString alloc] initWithString:part attributes:marked] autorelease]];
		}
		if ([result length] > 0)
			return [[[result string] stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceAndNewlineCharacterSet]] length] > 0 ? result : nil;
	}
	return nil;
}

+ (NSString *)stringFromContact:(CNContact *)contact style:(CNContactFormatterStyle)style
{
	return [[self attributedStringFromContact:contact style:style defaultAttributes:nil] string];
}

- (NSString *)stringFromContact:(CNContact *)contact
{
	return [[self class] stringFromContact:contact style:_style];
}

- (NSAttributedString *)attributedStringFromContact:(CNContact *)contact defaultAttributes:(NSDictionary *)attributes
{
	return [[self class] attributedStringFromContact:contact style:_style defaultAttributes:attributes];
}

- (NSString *)stringForObjectValue:(id)object
{
	return [object isKindOfClass:[CNContact class]] ? [self stringFromContact:object] : nil;
}

- (NSAttributedString *)attributedStringForObjectValue:(id)object withDefaultAttributes:(NSDictionary *)attributes
{
	return [object isKindOfClass:[CNContact class]] ? [self attributedStringFromContact:object defaultAttributes:attributes] : nil;
}

- (id)copyWithZone:(NSZone *)zone
{
	CNContactFormatter *copy = [[[self class] allocWithZone:zone] init];
	copy.style = _style;
	return copy;
}

+ (BOOL)supportsSecureCoding
{
	return YES;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[super encodeWithCoder:coder];
	[coder encodeInteger:_style forKey:@"style"];
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super initWithCoder:coder]))
		_style = [coder decodeIntegerForKey:@"style"];
	return self;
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

@implementation CNContactFormatter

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
