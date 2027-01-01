// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>

#define EXPORT __attribute__((visibility("default")))

// CorePhoneNumbers.framework has no header.
CFTypeRef CFPhoneNumberCreate(CFAllocatorRef allocator, CFStringRef number, CFStringRef country);
CFStringRef CFPhoneNumberCopyUnformattedRepresentation(CFTypeRef number);
CFStringRef PNCopyBestGuessCountryCodeForNumber(CFStringRef number);
CFStringRef _DarlingCFPhoneNumberGetCountry(CFTypeRef number);

EXPORT NSString *const CMFSyncAgentBlockListUpdated = @"CMFSyncAgentBlockListUpdated";

static NSString *const typeKey = @"__kCMFItemTypeKey"; // 0 phone number, 1 email address
static NSString *const versionKey = @"__kCMFItemVersionKey";
static NSString *const emailKey = @"__kCMFItemEmailUnformattedKey";
static NSString *const phoneNumberKey = @"__kCMFItemPhoneNumberUnformattedKey";
static NSString *const countryKey = @"__kCMFItemPhoneNumberCountryCodeKey";

// A phone number or an email address that can be blocked.
@interface CommunicationFilterItem : NSObject {
	NSDictionary *_values;
}
@end

@implementation CommunicationFilterItem

- (instancetype)initWithValues:(NSDictionary *)values
{
	if ((self = [super init])) _values = [values copy];
	return self;
}

- (void)dealloc
{
	[_values release];
	[super dealloc];
}

// What two equal items have in common. The case of an email address does not matter.
- (NSArray *)_identity
{
	NSString *email = [_values objectForKey:emailKey];
	if (email) return [NSArray arrayWithObject:[email lowercaseString]];
	return [NSArray arrayWithObjects:[_values objectForKey:phoneNumberKey], [_values objectForKey:countryKey], nil];
}

// An item without an address is equal to no other one.
- (BOOL)isEqual:(id)other
{
	return other == self || (_values && [other isKindOfClass:[CommunicationFilterItem class]]
		&& [[self _identity] isEqual:[(CommunicationFilterItem *)other _identity]]);
}

- (NSUInteger)hash
{
	return [[[self _identity] firstObject] hash];
}

// The address stays out of logs, like on macOS. The word for it is our own.
- (NSString *)description
{
	NSMutableDictionary *shown = [[_values mutableCopy] autorelease];
	for (NSString *key in [NSArray arrayWithObjects:emailKey, phoneNumberKey, nil])
		if ([shown objectForKey:key]) [shown setObject:@"hidden" forKey:key];
	return [NSString stringWithFormat:@"%@", shown];
}

@end

EXPORT CFTypeRef CMFItemCreateWithEmailAddress(CFStringRef address)
{
	NSDictionary *values = nil;
	NSString *copy = [[(NSString *)address copy] autorelease];
	if (copy) values = [NSDictionary dictionaryWithObjectsAndKeys:copy, emailKey, @1, typeKey, @1, versionKey, nil];
	return (CFTypeRef)[[CommunicationFilterItem alloc] initWithValues:values];
}

static CFTypeRef createPhoneItem(NSString *number, NSString *country)
{
	NSDictionary *values = [NSDictionary dictionaryWithObjectsAndKeys:@0, typeKey, @1, versionKey, number, phoneNumberKey, country, countryKey, nil];
	return (CFTypeRef)[[CommunicationFilterItem alloc] initWithValues:values];
}

// The argument is a CFPhoneNumber.
EXPORT CFTypeRef CMFItemCreateWithPhoneNumber(CFTypeRef phoneNumber)
{
	if (!phoneNumber) return (CFTypeRef)[[CommunicationFilterItem alloc] initWithValues:nil];

	NSString *number = [(NSString *)CFPhoneNumberCopyUnformattedRepresentation(phoneNumber) autorelease];
	return createPhoneItem(number, (NSString *)_DarlingCFPhoneNumberGetCountry(phoneNumber));
}

// QUIRK: on macOS 26.7.3 a phone number has two digits or more and neither letters nor @, so "10/12" is one and "555-FLOWERS" is not
// (runs 52023652263 and 52025807338 in PROVENANCE.md, tests/src/communicationsfilter.m).
static BOOL isPhoneNumber(NSString *string)
{
	NSMutableCharacterSet *others = [[[NSCharacterSet letterCharacterSet] mutableCopy] autorelease];
	[others addCharactersInString:@"@"];
	if ([string rangeOfCharacterFromSet:others].location != NSNotFound) return NO;

	NSCharacterSet *digits = [NSCharacterSet characterSetWithCharactersInString:@"0123456789"];
	return [[string componentsSeparatedByCharactersInSet:digits] count] > 2;
}

// The country of a number that begins with a calling code, otherwise the region of the user's locale.
static NSString *countryOf(NSString *number)
{
	NSString *country = [(NSString *)PNCopyBestGuessCountryCodeForNumber((CFStringRef)number) autorelease];
	if (!country) country = [[[NSLocale currentLocale] objectForKey:NSLocaleCountryCode] lowercaseString];
	// A region can also be a part of the world, like 419 for Latin America.
	return [[NSLocale ISOCountryCodes] containsObject:[country uppercaseString]] ? country : @"us";
}

// Everything that is not a phone number counts as an email address.
EXPORT CFTypeRef CreateCMFItemFromString(CFStringRef string)
{
	if (!string) return NULL;
	if (!isPhoneNumber((NSString *)string)) return CMFItemCreateWithEmailAddress(string);

	CFTypeRef number = CFPhoneNumberCreate(NULL, string, (CFStringRef)countryOf((NSString *)string));
	CFTypeRef item = CMFItemCreateWithPhoneNumber(number);
	if (number) CFRelease(number);
	return item;
}

// The type of the result is not known. 0 stands for a failure.
EXPORT BOOL CMFBlockListAddItemForAllServices(CFTypeRef item)
{
	NSLog(@"CMFBlockListAddItemForAllServices: there is no block list, nothing is blocked");
	return NO;
}
