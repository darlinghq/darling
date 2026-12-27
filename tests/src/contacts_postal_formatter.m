// CFLAGS: -framework Foundation -framework Contacts
// Copyright (C) 2026 Darling developers
//
// CNPostalAddressFormatter (https://developer.apple.com/documentation/contacts/cnpostaladdressformatter). The layouts of the
// countries are observations of the order of these placeholder values on macOS 26.7.3 (see CNPostalAddressFormatter.m).
// Prints PASS, or the failures with a non-zero exit status.
#import <Foundation/Foundation.h>
#import <Contacts/Contacts.h>
#include <stdio.h>

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static CNMutablePostalAddress *address(NSString *code)
{
	CNMutablePostalAddress *address = [[[CNMutablePostalAddress alloc] init] autorelease];
	address.street = @"Street";
	address.subLocality = @"Part";
	address.city = @"City";
	address.subAdministrativeArea = @"County";
	address.state = @"State";
	address.postalCode = @"12345";
	address.country = @"Country";
	address.ISOCountryCode = code;
	return address;
}

static NSString *text(CNPostalAddress *address)
{
	return [CNPostalAddressFormatter stringFromPostalAddress:address style:CNPostalAddressFormatterStyleMailingAddress];
}

int main(void)
{
	@autoreleasepool {
		NSDictionary *layouts = @{
			@"": @"Street\nCity State 12345\nCountry",
			@"us": @"Street\nCity State 12345\nCountry",
			@"US": @"Street\nCity State 12345\nCountry",
			@"zz": @"Street\nCity State 12345\nCountry",
			@"de": @"Street\n12345 City\nCountry",
			@"fr": @"Street\n12345 City\nCountry",
			@"it": @"Street\n12345 City State\nCountry",
			@"gb": @"Street\nCity\nState\n12345\nCountry",
			@"nz": @"Street\nState\nCity 12345\nCountry",
			@"in": @"Street\nCity 12345\nState\nCountry",
			@"br": @"Street\nPart\nCity State\n12345\nCountry",
			@"ru": @"Street\nCity\nState\nCountry\n12345",
			@"jp": @"12345\nState City\nStreet\nCountry",
			@"cn": @"Country\nState\nCity Part\nStreet\n12345",
			@"kr": @"Country\nState\nCity\nStreet\n12345",
			@"tw": @"Country\n12345 State City\nStreet",
		};
		NSDictionary *same = @{@"us": @"ca au ie", @"de": @"at ch pt nl be se dk pl ro", @"it": @"es mx"};
		for (NSString *code in same)
			for (NSString *other in [same[code] componentsSeparatedByString:@" "])
				if (![text(address(other)) isEqual:layouts[code]]) {
					printf("FAIL layout of \"%s\"\n", [other UTF8String]);
					g_failures++;
				}
		for (NSString *code in layouts)
			if (![text(address(code)) isEqual:layouts[code]]) {
				printf("FAIL layout of \"%s\"\n", [code UTF8String]);
				g_failures++;
			}

		// Missing parts leave no separators; white space and lines within a value stay.
		CNMutablePostalAddress *some = address(@"us");
		some.state = some.country = @"";
		some.street = @"Street\n\nHouse";
		CHECK([text(some) isEqual:@"Street\n\nHouse\nCity 12345"]);
		some.city = @" ";
		CHECK([text(some) isEqual:@"Street\n\nHouse\n  12345"]);
		CHECK([text([[[CNPostalAddress alloc] init] autorelease]) isEqual:@""]);
		// The name of a country does not choose the layout.
		some = address(@"");
		some.country = @"Germany";
		CHECK([text(some) isEqual:@"Street\nCity State 12345\nGermany"]);

		CNPostalAddressFormatter *formatter = [[[CNPostalAddressFormatter alloc] init] autorelease];
		CHECK([formatter isKindOfClass:[NSFormatter class]]);
		CHECK(formatter.style == CNPostalAddressFormatterStyleMailingAddress);
		CHECK([[formatter stringFromPostalAddress:address(@"de")] isEqual:text(address(@"de"))]);
		CHECK([[formatter stringForObjectValue:address(@"de")] isEqual:text(address(@"de"))]);
		CHECK([formatter stringForObjectValue:@"Street"] == nil);
		CHECK([[[formatter copy] autorelease] isKindOfClass:[CNPostalAddressFormatter class]]);

		NSAttributedString *marked = [formatter attributedStringFromPostalAddress:address(@"us") withDefaultAttributes:@{@"own": @1}];
		CHECK([[marked string] isEqual:text(address(@"us"))]);
		NSRange range;
		NSDictionary *street = [marked attributesAtIndex:0 effectiveRange:&range];
		CHECK(NSEqualRanges(range, NSMakeRange(0, 6)));
		CHECK([street[CNPostalAddressPropertyAttribute] isEqual:CNPostalAddressStreetKey]);
		CHECK([street[CNPostalAddressLocalizedPropertyNameAttribute] isEqual:[CNPostalAddress localizedStringForKey:CNPostalAddressStreetKey]]);
		CHECK([street[@"own"] isEqual:@1]);
		CHECK([[marked attributesAtIndex:6 effectiveRange:NULL] count] == 0); // the line break
		CHECK([[marked attributesAtIndex:7 effectiveRange:NULL][CNPostalAddressPropertyAttribute] isEqual:CNPostalAddressCityKey]);
		CHECK([[marked attributesAtIndex:11 effectiveRange:NULL] isEqual:@{@"own": @1}]); // the space
		NSAttributedString *empty = [formatter attributedStringFromPostalAddress:[[[CNPostalAddress alloc] init] autorelease] withDefaultAttributes:@{}];
		CHECK(empty != nil && [empty length] == 0);
	}
	if (g_failures == 0)
		printf("PASS\n");
	return g_failures != 0;
}
