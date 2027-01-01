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

#import <Contacts/CNPostalAddressFormatter.h>
#import <darling-stub-forwarding.h>

#if __LP64__

// The parts of a layout: S street, L sublocality, C city, T state, P postal code, K country; "/" starts a line.
#define US_LAYOUT "S/C T P/K"

// QUIRK: these layouts leave out the parts that they do not name, such as the state in Germany. Undocumented. Evidence:
// black-box observation of the order of placeholder values on macOS 26.7.3 (tier 2). Test: tests/src/contacts_postal_formatter.m
static const struct { const char *layout, *countries; } sLayouts[] = {
	{ US_LAYOUT, "US CA AU IE" },
	{ "S/P C/K", "DE AT CH FR PT NL BE SE DK PL RO" },
	{ "S/P C T/K", "ES IT MX" },
	{ "S/C/T/P/K", "GB" },
	{ "S/T/C P/K", "NZ" },
	{ "S/C P/T/K", "IN" },
	{ "S/L/C T/P/K", "BR" },
	{ "S/C/T/K/P", "RU" },
	{ "P/T C/S/K", "JP" },
	{ "K/T/C L/S/P", "CN" },
	{ "K/T/C/S/P", "KR" },
	{ "K/P T C/S", "TW" },
	// GUESS: the countries below were not measured, and any that is in no row has the layout of the US. Whether the postal code
	// comes before or after the city is taken from the public address data of libaddressinput
	// (https://github.com/google/libaddressinput, data under CC BY 4.0). The state always has a place, so that nothing of it is
	// lost. That data puts the street after the city in BY, KG, KZ and UA, and has no postal code for GI.
	{ "S/P C/T/K", "AM AR AX AZ BA BG BL BY CL CR CV CY CZ DO DZ EC EE EH ET FI FO GE GF GL GN GP GR GT GW HR HT IS KG KW KZ LA LI LR LT LU "
		"MA MC MD ME MF MG MK MQ MU MY NC NE NI NO OM PF PH PM PY RE RS SI SJ SK SM SN SV TJ TM TN TR UA UY UZ VA WF XK YT ZM" },
	{ "S/C P/T/K", "BD BH BM BN CK IL JO KH LB LS LV MM MT MV NG NP PG PK SA VE" },
	{ "S/C/T/P/K", "EG FK GG GI GS IM IO JE KE LK PN SH SZ TC ZA" },
};

static const char *layoutForCountry(NSString *code)
{
	const char *country = [[code uppercaseString] UTF8String];
	if (country != NULL && strlen(country) == 2)
		for (size_t i = 0; i < sizeof(sLayouts) / sizeof(sLayouts[0]); i++)
			if (strstr(sLayouts[i].countries, country) != NULL)
				return sLayouts[i].layout;
	return US_LAYOUT; // also without a country code, whatever the name of the country is
}

static NSString *keyForPart(char part)
{
	switch (part)
	{
		case 'S': return CNPostalAddressStreetKey;
		case 'L': return CNPostalAddressSubLocalityKey;
		case 'C': return CNPostalAddressCityKey;
		case 'T': return CNPostalAddressStateKey;
		case 'P': return CNPostalAddressPostalCodeKey;
		default: return CNPostalAddressCountryKey;
	}
}

@implementation CNPostalAddressFormatter {
	CNPostalAddressFormatterStyle _style;
}

@synthesize style = _style;

// QUIRK: a line break between two parts has no attributes, a space has the default ones, and a value is used as it is, with
// its white space. On macOS the localized name of the country part is not the one of +localizedStringForKey:, and -copy gives
// the same object. Undocumented; black-box observation on macOS 26.7.3 (tier 2). Test: tests/src/contacts_postal_formatter.m
+ (NSAttributedString *)attributedStringFromPostalAddress:(CNPostalAddress *)address style:(CNPostalAddressFormatterStyle)style withDefaultAttributes:(NSDictionary *)attributes
{
	NSMutableAttributedString *result = [[[NSMutableAttributedString alloc] init] autorelease];
	BOOL startsLine = NO;
	for (const char *part = layoutForCountry(address.ISOCountryCode); *part != 0; part++)
	{
		if (*part == '/')
			startsLine = YES;
		if (*part == '/' || *part == ' ')
			continue;
		NSString *key = keyForPart(*part), *value = [address valueForKey:key];
		if ([value length] == 0)
			continue;
		if ([result length] > 0)
			[result appendAttributedString:[[[NSAttributedString alloc] initWithString:startsLine ? @"\n" : @" " attributes:startsLine ? nil : attributes] autorelease]];
		startsLine = NO;
		NSMutableDictionary *marked = [NSMutableDictionary dictionaryWithDictionary:attributes ?: @{}];
		[marked setObject:key forKey:CNPostalAddressPropertyAttribute];
		[marked setObject:[CNPostalAddress localizedStringForKey:key] forKey:CNPostalAddressLocalizedPropertyNameAttribute];
		[result appendAttributedString:[[[NSAttributedString alloc] initWithString:value attributes:marked] autorelease]];
	}
	return result;
}

+ (NSString *)stringFromPostalAddress:(CNPostalAddress *)address style:(CNPostalAddressFormatterStyle)style
{
	return [[self attributedStringFromPostalAddress:address style:style withDefaultAttributes:@{}] string];
}

- (NSString *)stringFromPostalAddress:(CNPostalAddress *)address
{
	return [[self class] stringFromPostalAddress:address style:_style];
}

- (NSAttributedString *)attributedStringFromPostalAddress:(CNPostalAddress *)address withDefaultAttributes:(NSDictionary *)attributes
{
	return [[self class] attributedStringFromPostalAddress:address style:_style withDefaultAttributes:attributes];
}

- (NSString *)stringForObjectValue:(id)object
{
	return [object isKindOfClass:[CNPostalAddress class]] ? [self stringFromPostalAddress:object] : nil;
}

- (NSAttributedString *)attributedStringForObjectValue:(id)object withDefaultAttributes:(NSDictionary *)attributes
{
	return [object isKindOfClass:[CNPostalAddress class]] ? [self attributedStringFromPostalAddress:object withDefaultAttributes:attributes] : nil;
}

- (id)copyWithZone:(NSZone *)zone
{
	CNPostalAddressFormatter *copy = [[[self class] allocWithZone:zone] init];
	copy.style = _style;
	return copy;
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

@implementation CNPostalAddressFormatter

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
