// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>

#define EXPORT __attribute__((visibility("default")))

// CorePhoneNumbers.framework has no header. Of its styles, 0 is the plain number and 2 the plain international number.
CFTypeRef CFPhoneNumberCreate(CFAllocatorRef allocator, CFStringRef number, CFStringRef country);
CFStringRef CFPhoneNumberCreateString(CFAllocatorRef allocator, CFTypeRef number, CFIndex style);

EXPORT NSString *const IDSSendMessageOptionEncryptPayloadKey = @"IDSSendMessageOptionEncryptPayload";
// GUESS: nothing here watches the availability of a service, so this notification is never posted.
EXPORT NSString *const IDSServiceAvailabilityDidChangeNotification = @"__IDSServiceAvailabilityDidChangeNotification";

static NSString *homeCountry(void)
{
	NSString *country = [[NSLocale currentLocale] objectForKey:NSLocaleCountryCode];
	return [[NSLocale ISOCountryCodes] containsObject:country] ? country : @"US";
}

// The address in a destination: a@example.com in mailto:a@example.com and in token:0123/mailto:a@example.com
EXPORT CFStringRef IDSCopyRawAddressForDestination(CFStringRef destination)
{
	if (!destination) return NULL;
	@autoreleasepool {
		NSString *address = (NSString *)destination;
		for (NSString *prefix in @[ @"token:", @"self-token:" ]) {
			if (![address hasPrefix:prefix]) continue;
			NSRange slash = [address rangeOfString:@"/"];
			if (slash.location == NSNotFound) return NULL; // a token alone has no address
			address = [address substringFromIndex:NSMaxRange(slash)];
			break;
		}
		for (NSString *prefix in @[ @"tel:", @"mailto:", @"device:", @"group:" ]) {
			NSRange range = [address rangeOfString:prefix options:NSCaseInsensitiveSearch | NSAnchoredSearch];
			if (range.location == NSNotFound) continue;
			address = [address substringFromIndex:NSMaxRange(range)];
			break;
		}
		return (CFStringRef)[address copy];
	}
}

EXPORT CFStringRef IDSCopyIDForEmailAddress(CFStringRef email)
{
	@autoreleasepool {
		NSString *address = [(NSString *)email lowercaseString];
		if (!address.length) return NULL;
		return (CFStringRef)([address hasPrefix:@"mailto:"] ? [address copy] : [[@"mailto:" stringByAppendingString:address] copy]);
	}
}

// The international number where that is known, see CorePhoneNumbers.
EXPORT CFStringRef IDSCopyIDForPhoneNumber(CFStringRef phoneNumber)
{
	@autoreleasepool {
		NSString *text = (NSString *)phoneNumber;
		if (!text.length) return NULL;
		if ([text hasPrefix:@"tel:"]) return (CFStringRef)[text copy];

		CFTypeRef number = CFPhoneNumberCreate(NULL, phoneNumber, (CFStringRef)homeCountry());
		if (!number) return NULL;
		NSString *plain = [(NSString *)CFPhoneNumberCreateString(NULL, number, 2) autorelease];
		if (!plain) plain = [(NSString *)CFPhoneNumberCreateString(NULL, number, 0) autorelease];
		CFRelease(number);
		return (CFStringRef)[[@"tel:" stringByAppendingString:plain ?: @""] copy];
	}
}

// Which text macOS makes of an account is not known, only this one without an account.
EXPORT CFStringRef IDSCopyIDForAccount(id account)
{
	if (!account) return CFSTR("____--SENTINEL--SELF--ALIAS--V0--____");
	@autoreleasepool {
		NSLog(@"IDSCopyIDForAccount: unknown for %@", [account class]);
	}
	return NULL;
}

// Which text macOS makes of a device is not known.
EXPORT CFStringRef IDSCopyForDevice(id device)
{
	if (device) {
		@autoreleasepool {
			NSLog(@"IDSCopyForDevice: unknown for %@", [device class]);
		}
	}
	return NULL;
}
