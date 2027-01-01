// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>

// CorePhoneNumbers.framework has no header.
CFTypeRef CFPhoneNumberCreate(CFAllocatorRef allocator, CFStringRef number, CFStringRef country);
CFStringRef CFPhoneNumberCopyFormattedRepresentation(CFTypeRef number);

@interface TUCallCenter : NSObject
@end

NSBundle *TUBundle(void)
{
	return [NSBundle bundleForClass:[TUCallCenter class]];
}

// Darling is not an Apple-internal installation, and has no real-time text for calls.
BOOL _TUIsInternalInstall(void)
{
	return NO;
}

BOOL _TUAssertShouldCrashApplication(void)
{
	return NO;
}

BOOL TUCallScreeningRTTEnabled(void)
{
	return NO;
}

NSString *TUStringKeyForNetworkAndProduct(NSString *name)
{
	return [NSString stringWithFormat:@"%@_WIFI_MAC", name];
}

// The region of the user's locale, in lower case.
NSString *TUHomeCountryCode(void)
{
	return [[[NSLocale currentLocale] objectForKey:NSLocaleCountryCode] lowercaseString];
}

// The country of the call is not looked up: macOS gives the home country as well when the call says nothing.
NSString *TUCountryCodeForIncomingCall(id call)
{
	(void)call;
	return TUHomeCountryCode();
}

void TUAddLocalNSObserver(id observer, SEL selector, NSString *name, id object)
{
	[[NSNotificationCenter defaultCenter] addObserver:observer selector:selector name:name object:object];
}

NSString *TUFormattedPhoneNumber(NSString *number, NSString *country)
{
	if (!number.length) return nil;

	// QUIRK: without a country macOS 26.7.3 formats like in the US, also when the home country is another one
	// (run 52017309401 in PROVENANCE.md, tests/src/telephonyutilities_functions.m).
	CFTypeRef phoneNumber = CFPhoneNumberCreate(NULL, (CFStringRef)number, country ? (CFStringRef)country : CFSTR("us"));
	if (phoneNumber) {
		NSString *formatted = (NSString *)CFPhoneNumberCopyFormattedRepresentation(phoneNumber);
		CFRelease(phoneNumber);
		return [formatted autorelease];
	}

	// The country is empty or unknown: the number only loses its spaces and punctuation.
	NSMutableCharacterSet *kept = [NSMutableCharacterSet alphanumericCharacterSet];
	[kept addCharactersInString:@"+*#,;"];
	return [[number componentsSeparatedByCharactersInSet:[kept invertedSet]] componentsJoinedByString:@""];
}

// The type of the argument is not known: macOS crashes with a string and with nil.
id TUNumberToDial(id argument)
{
	(void)argument;
	NSLog(@"TUNumberToDial is not implemented, the call will have no number");
	return nil;
}
