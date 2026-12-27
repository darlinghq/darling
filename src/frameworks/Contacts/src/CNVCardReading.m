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

#import "CNContactInternal.h"
#import "CNVCardInternal.h"
#import <Contacts/CNContactFormatter.h>
#import <Contacts/CNContactRelation.h>
#import <Contacts/CNInstantMessageAddress.h>
#import <Contacts/CNLabeledValue.h>
#import <Contacts/CNMutableContact.h>
#import <Contacts/CNMutablePostalAddress.h>
#import <Contacts/CNPhoneNumber.h>
#import <Contacts/CNSocialProfile.h>
#include <ctype.h>
#include <stdlib.h>

#if __LP64__

// Reads vCard 2.1, 3.0 and what 4.0 has in common with them. What is undocumented is black-box observation on macOS 26.7.3
// (tier 2). Test: tests/src/contacts_vcard.m
//
// Different from macOS on purpose, because macOS loses something there: a type without a name counts in every version and not
// only in 2.1, a byte order mark in UTF-8 is skipped, X-PHONETIC-ORG is read, escapes in the URL of a social profile are
// removed, a known social service always gets the name of its constant, and a service may have a space in its name.
//
// Not read, because no public source gives the names that macOS uses: the identifier of the user of a social profile, and
// Tencent Weibo, whose type in a card from macOS stays as it is.

// One line: group.NAME;PARAMETER=value:value
@interface CNVCardLine : NSObject
@end

@implementation CNVCardLine {
@public
	NSString *_group; // "" for none
	NSString *_name; // upper case
	NSMutableDictionary *_parameters; // upper case name -> array of values; those without a name are of TYPE
	NSString *_value; // still escaped
}

- (void)dealloc
{
	[_group release];
	[_name release];
	[_parameters release];
	[_value release];
	[super dealloc];
}

- (NSString *)parameter:(NSString *)name
{
	return [[_parameters objectForKey:name] firstObject];
}

- (BOOL)hasType:(NSString *)type
{
	for (NSString *other in [_parameters objectForKey:@"TYPE"])
		if ([other caseInsensitiveCompare:type] == NSOrderedSame)
			return YES;
	return NO;
}

@end

static BOOL equal(NSString *a, NSString *b)
{
	return a != nil && b != nil && [a caseInsensitiveCompare:b] == NSOrderedSame;
}

// Splits outside of double quotes and keeps the quotes.
static NSArray *splitUnquoted(NSString *text, unichar separator)
{
	NSMutableArray *parts = [NSMutableArray array];
	NSUInteger start = 0;
	BOOL quoted = NO;
	for (NSUInteger i = 0; i < [text length]; i++)
	{
		unichar c = [text characterAtIndex:i];
		if (c == '"')
			quoted = !quoted;
		else if (c == separator && !quoted)
		{
			[parts addObject:[text substringWithRange:NSMakeRange(start, i - start)]];
			start = i + 1;
		}
	}
	[parts addObject:[text substringFromIndex:start]];
	return parts;
}

static NSString *unquoted(NSString *text)
{
	return [text stringByReplacingOccurrencesOfString:@"\"" withString:@""];
}

// The parts between semicolons, or everything as one part, without escapes.
static NSArray *unescapedParts(NSString *value, BOOL split)
{
	NSMutableArray *parts = [NSMutableArray array];
	NSMutableString *part = [NSMutableString string];
	NSCharacterSet *special = [NSCharacterSet characterSetWithCharactersInString:split ? @"\\;" : @"\\"];
	NSUInteger length = [value length], start = 0;
	while (start < length)
	{
		NSRange found = [value rangeOfCharacterFromSet:special options:0 range:NSMakeRange(start, length - start)];
		NSUInteger end = found.location != NSNotFound ? found.location : length;
		[part appendString:[value substringWithRange:NSMakeRange(start, end - start)]];
		start = end + 1;
		if (end == length)
			break;
		if ([value characterAtIndex:end] == ';')
		{
			[parts addObject:part];
			part = [NSMutableString string];
		}
		else if (start < length)
		{
			NSString *next = [value substringWithRange:NSMakeRange(start++, 1)];
			[part appendString:[next isEqual:@"n"] || [next isEqual:@"N"] ? @"\n" : next];
		}
	}
	[parts addObject:part];
	return parts;
}

static NSString *unescaped(NSString *value)
{
	return [unescapedParts(value, NO) objectAtIndex:0];
}

static NSString *decodedQuotedPrintable(NSString *text, NSString *charset)
{
	NSData *source = [text dataUsingEncoding:NSUTF8StringEncoding];
	const char *bytes = [source bytes];
	NSMutableData *result = [NSMutableData data];
	for (NSUInteger i = 0; i < [source length]; i++)
	{
		char hex[3] = {0}, c = bytes[i];
		if (c == '=' && i + 2 < [source length] && isxdigit((unsigned char)bytes[i + 1]) && isxdigit((unsigned char)bytes[i + 2]))
		{
			hex[0] = bytes[i + 1];
			hex[1] = bytes[i + 2];
			c = (char)strtol(hex, NULL, 16);
			i += 2;
		}
		[result appendBytes:&c length:1];
	}
	NSStringEncoding encoding = NSUTF8StringEncoding;
	CFStringEncoding named = charset != nil ? CFStringConvertIANACharSetNameToEncoding((CFStringRef)charset) : kCFStringEncodingInvalidId;
	if (named != kCFStringEncodingInvalidId)
		encoding = CFStringConvertEncodingToNSStringEncoding(named);
	NSString *decoded = [[[NSString alloc] initWithData:result encoding:encoding] autorelease];
	if (decoded == nil)
		decoded = [[[NSString alloc] initWithData:result encoding:NSISOLatin1StringEncoding] autorelease];
	return [decoded stringByReplacingOccurrencesOfString:@"\r\n" withString:@"\n"];
}

static CNVCardLine *parsedLine(NSString *text)
{
	NSUInteger colon = NSNotFound;
	BOOL quoted = NO;
	for (NSUInteger i = 0; i < [text length] && colon == NSNotFound; i++)
	{
		unichar c = [text characterAtIndex:i];
		if (c == '"')
			quoted = !quoted;
		else if (c == ':' && !quoted)
			colon = i;
	}
	if (colon == NSNotFound)
		colon = [text rangeOfString:@":"].location; // a quote without its pair
	if (colon == NSNotFound)
		return nil;
	CNVCardLine *line = [[[CNVCardLine alloc] init] autorelease];
	NSArray *head = splitUnquoted([text substringToIndex:colon], ';');
	NSString *name = [head objectAtIndex:0];
	NSRange dot = [name rangeOfString:@"."];
	line->_group = [(dot.location != NSNotFound ? [[name substringToIndex:dot.location] lowercaseString] : @"") copy];
	line->_name = [[(dot.location != NSNotFound ? [name substringFromIndex:NSMaxRange(dot)] : name) uppercaseString] copy];
	line->_parameters = [[NSMutableDictionary alloc] init];
	for (NSString *parameter in [head subarrayWithRange:NSMakeRange(1, [head count] - 1)])
	{
		NSRange equals = [parameter rangeOfString:@"="];
		NSString *key = equals.location != NSNotFound ? [[parameter substringToIndex:equals.location] uppercaseString] : @"TYPE";
		NSString *value = equals.location != NSNotFound ? [parameter substringFromIndex:NSMaxRange(equals)] : parameter;
		NSMutableArray *values = [line->_parameters objectForKey:key];
		if (values == nil)
			[line->_parameters setObject:values = [NSMutableArray array] forKey:key];
		[values addObjectsFromArray:[key isEqual:@"TYPE"] ? splitUnquoted(value, ',') : @[value]];
	}
	for (NSString *key in [line->_parameters allKeys])
	{
		NSMutableArray *values = [NSMutableArray array];
		for (NSString *value in [line->_parameters objectForKey:key])
			[values addObject:unquoted(value)];
		[line->_parameters setObject:values forKey:key];
	}
	// GUESS: spaces at the end are dropped too; only those at the start were observed.
	NSString *value = [[text substringFromIndex:colon + 1] stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceCharacterSet]];
	if (equal([line parameter:@"ENCODING"], @"QUOTED-PRINTABLE") || [line hasType:@"QUOTED-PRINTABLE"])
		value = decodedQuotedPrintable(value, [line parameter:@"CHARSET"]);
	line->_value = [value copy];
	return line;
}

// The physical lines, with folded ones put together again.
static NSArray *unfoldedLines(NSString *text)
{
	NSMutableArray *lines = [NSMutableArray array];
	BOOL quotedPrintable = NO, softBreak = NO;
	text = [[text stringByReplacingOccurrencesOfString:@"\r\n" withString:@"\n"] stringByReplacingOccurrencesOfString:@"\r" withString:@"\n"];
	for (NSString *line in [text componentsSeparatedByString:@"\n"])
	{
		NSMutableString *last = [lines lastObject];
		BOOL folded = [line hasPrefix:@" "] || [line hasPrefix:@"\t"];
		if (last != nil && (folded || softBreak))
			[last appendString:folded && !softBreak ? [line substringFromIndex:1] : line];
		else
		{
			[lines addObject:last = [NSMutableString stringWithString:line]];
			// Decided once for a line, by its parameters.
			NSString *head = [line substringToIndex:MIN([line length], [line rangeOfString:@":"].location)];
			quotedPrintable = [head rangeOfString:@"QUOTED-PRINTABLE" options:NSCaseInsensitiveSearch].location != NSNotFound;
		}
		softBreak = quotedPrintable && [last hasSuffix:@"="];
		if (softBreak)
			[last deleteCharactersInRange:NSMakeRange([last length] - 1, 1)];
	}
	return lines;
}

// 1980-02-03, 19800203, both with a time after them, --0203 and --02-03.
static NSDateComponents *dateOfLine(CNVCardLine *line, NSString *calendar)
{
	NSString *text = [[line->_value componentsSeparatedByString:@"T"] objectAtIndex:0];
	BOOL noYear = [text hasPrefix:@"--"];
	NSString *digits = [text stringByReplacingOccurrencesOfString:@"-" withString:@""];
	if ([digits length] != (noYear ? 4 : 8) || [digits rangeOfCharacterFromSet:[[NSCharacterSet characterSetWithCharactersInString:@"0123456789"] invertedSet]].location != NSNotFound)
		return nil;
	NSInteger year = noYear ? 0 : [[digits substringToIndex:4] integerValue], rest = [[digits substringFromIndex:noYear ? 0 : 4] integerValue];
	NSInteger month = rest / 100, day = rest % 100;
	NSCalendar *system = [NSCalendar calendarWithIdentifier:calendar];
	if (month < 1 || month > ([calendar isEqual:NSCalendarIdentifierGregorian] ? 12 : 13) || day < 1 || day > 31 || system == nil)
		return nil;
	NSDateComponents *date = [[[NSDateComponents alloc] init] autorelease];
	[date setCalendar:system];
	if (!noYear && year != [[line parameter:@"X-APPLE-OMIT-YEAR"] integerValue])
		[date setYear:year];
	[date setMonth:month];
	[date setDay:day];
	return date;
}

// QUIRK: FAX alone is the work fax, the first known type wins, and an unknown one is the label as it is.
static NSString *labelOfTypes(CNVCardLine *line)
{
	NSDictionary *labels = @{@"HOME": CNLabelHome, @"WORK": CNLabelWork, @"OTHER": CNLabelOther};
	if ([line->_name isEqual:@"TEL"])
	{
		if ([line hasType:@"FAX"])
			return [line hasType:@"HOME"] ? CNLabelPhoneNumberHomeFax : ([line hasType:@"OTHER"] ? CNLabelPhoneNumberOtherFax : CNLabelPhoneNumberWorkFax);
		if ([line hasType:@"IPHONE"])
			return CNLabelPhoneNumberiPhone;
		labels = @{@"HOME": CNLabelHome, @"WORK": CNLabelWork, @"OTHER": CNLabelOther, @"CELL": CNLabelPhoneNumberMobile, @"MAIN": CNLabelPhoneNumberMain, @"PAGER": CNLabelPhoneNumberPager};
	}
	NSString *unknown = nil;
	for (NSString *type in [line->_parameters objectForKey:@"TYPE"])
	{
		NSString *label = [labels objectForKey:[type uppercaseString]];
		if (label != nil)
			return label;
		if (unknown == nil && [type length] != 0 && !equal(type, @"pref") && !equal(type, @"INTERNET") && !equal(type, @"VOICE") && !equal(type, @"QUOTED-PRINTABLE"))
			unknown = type;
	}
	return unknown ?: ([line hasType:@"VOICE"] ? @"VOICE" : nil);
}

static NSString *knownService(NSString *service, NSArray *known)
{
	for (NSString *name in known)
		if (equal(service, name))
			return name;
	return service;
}

static CNPostalAddress *addressOfLine(CNVCardLine *line, NSDictionary *extras)
{
	NSMutableArray *parts = [NSMutableArray arrayWithArray:unescapedParts(line->_value, YES)];
	while ([parts count] < 7)
		[parts addObject:@""];
	// QUIRK: the post office box comes before the street and the extended address after it.
	NSMutableArray *street = [NSMutableArray array];
	for (NSNumber *index in @[@0, @2, @1])
		if ([[parts objectAtIndex:[index unsignedIntegerValue]] length] != 0)
			[street addObject:[parts objectAtIndex:[index unsignedIntegerValue]]];
	CNMutablePostalAddress *address = [[[CNMutablePostalAddress alloc] init] autorelease];
	[address setStreet:[street componentsJoinedByString:@"\n"]];
	[address setCity:[parts objectAtIndex:3]];
	[address setState:[parts objectAtIndex:4]];
	[address setPostalCode:[parts objectAtIndex:5]];
	[address setCountry:[parts objectAtIndex:6]];
	[address setISOCountryCode:[extras objectForKey:@"X-ABADR"] ?: @""];
	[address setSubLocality:[extras objectForKey:@"X-APPLE-SUBLOCALITY"] ?: @""];
	[address setSubAdministrativeArea:[extras objectForKey:@"X-APPLE-SUBADMINISTRATIVEAREA"] ?: @""];
	return [[address copy] autorelease];
}

static CNInstantMessageAddress *messageAddressOfLine(CNVCardLine *line)
{
	NSString *user = unescaped(line->_value);
	NSString *service = [[CNVCardMessageProperties() allKeysForObject:line->_name] firstObject];
	if (service == nil)
	{
		NSRange colon = [user rangeOfString:@":"];
		NSString *scheme = colon.location != NSNotFound ? [user substringToIndex:colon.location] : nil;
		if (scheme != nil)
			user = [user substringFromIndex:NSMaxRange(colon)];
		user = [user stringByRemovingPercentEncoding] ?: user;
		NSDictionary *schemes = @{@"aim": CNInstantMessageServiceAIM, @"xmpp": CNInstantMessageServiceJabber, @"msnim": CNInstantMessageServiceMSN,
			@"ymsgr": CNInstantMessageServiceYahoo, @"skype": CNInstantMessageServiceSkype, @"x-apple": @""};
		service = [line parameter:@"X-SERVICE-TYPE"];
		if (service == nil && scheme != nil)
			service = [schemes objectForKey:[scheme lowercaseString]] ?: scheme;
		service = knownService(service, @[CNInstantMessageServiceAIM, CNInstantMessageServiceFacebook, CNInstantMessageServiceGaduGadu, CNInstantMessageServiceGoogleTalk,
			CNInstantMessageServiceICQ, CNInstantMessageServiceJabber, CNInstantMessageServiceMSN, CNInstantMessageServiceQQ, CNInstantMessageServiceSkype, CNInstantMessageServiceYahoo]);
	}
	return [user length] != 0 ? [[[CNInstantMessageAddress alloc] initWithUsername:user service:service ?: @""] autorelease] : nil;
}

// Without a service the host of the URL is taken, and the user of a twitter.com URL is its end (both observed).
static CNSocialProfile *socialProfileOfLine(CNVCardLine *line)
{
	NSString *url = unescaped(line->_value), *user = [line parameter:@"X-USER"], *service = nil;
	for (NSString *type in [line->_parameters objectForKey:@"TYPE"])
		if (service == nil && !equal(type, @"pref"))
			service = type;
	service = knownService(service, @[CNSocialProfileServiceFacebook, CNSocialProfileServiceFlickr,
		CNSocialProfileServiceGameCenter, CNSocialProfileServiceLinkedIn, CNSocialProfileServiceMySpace, CNSocialProfileServiceSinaWeibo, CNSocialProfileServiceTencentWeibo,
		CNSocialProfileServiceTwitter, CNSocialProfileServiceYelp]);
	if ([url length] == 0)
		return nil;
	if ([[url lowercaseString] hasPrefix:@"x-apple:"])
	{
		user = [url substringFromIndex:[@"x-apple:" length]];
		url = nil;
	}
	else if (user == nil && [service isEqual:CNSocialProfileServiceTwitter] && equal([[NSURL URLWithString:url] host], @"twitter.com"))
	{
		NSString *last = [[[NSURL URLWithString:url] path] lastPathComponent];
		user = [last length] != 0 && ![last isEqual:@"/"] ? last : nil;
	}
	if (service == nil)
		service = [[NSURL URLWithString:url ?: @""] host];
	return [[[CNSocialProfile alloc] initWithUrlString:url username:user userIdentifier:nil service:service] autorelease];
}

// GUESS: how a full name is divided. Observed were only a title before it, a generation after it, and an organization of the
// same name, which makes the contact one.
static void readFullName(CNMutableContact *contact, NSString *name)
{
	if ([name isEqual:[contact organizationName]])
	{
		[contact setContactType:CNContactTypeOrganization];
		return;
	}
	NSMutableArray *words = [NSMutableArray array];
	for (NSString *word in [name componentsSeparatedByCharactersInSet:[NSCharacterSet whitespaceAndNewlineCharacterSet]])
		if ([word length] != 0)
			[words addObject:word];
	if ([words count] > 1 && [@[@"Dr.", @"Mr.", @"Mrs.", @"Ms.", @"Prof."] containsObject:[words objectAtIndex:0]])
	{
		[contact setNamePrefix:[words objectAtIndex:0]];
		[words removeObjectAtIndex:0];
	}
	if ([words count] > 1 && [@[@"Jr.", @"Sr.", @"II", @"III", @"IV"] containsObject:[words lastObject]])
	{
		[contact setNameSuffix:[words lastObject]];
		[words removeLastObject];
	}
	if ([words count] == 0)
		return;
	[contact setGivenName:[words objectAtIndex:0]];
	if ([words count] > 1)
		[contact setFamilyName:[words lastObject]];
	if ([words count] > 2)
		[contact setMiddleName:[[words subarrayWithRange:NSMakeRange(1, [words count] - 2)] componentsJoinedByString:@" "]];
}

static NSData *pictureOfLine(CNVCardLine *line)
{
	NSString *encoding = [line parameter:@"ENCODING"];
	if (!equal(encoding, @"b") && !equal(encoding, @"BASE64") && ![line hasType:@"BASE64"])
		return nil;
	NSString *text = [[line->_value componentsSeparatedByCharactersInSet:[NSCharacterSet whitespaceCharacterSet]] componentsJoinedByString:@""];
	NSData *data = [[[NSData alloc] initWithBase64EncodedString:text options:0] autorelease];
	return [data length] != 0 ? data : nil;
}

// The key and the value of a line that can be there more than once.
static id valueOfLine(CNVCardLine *line, NSDictionary *extras, NSString **key)
{
	NSString *name = line->_name, *text = nil;
	if ([@[@"TEL", @"EMAIL", @"URL", @"X-ABRELATEDNAMES"] containsObject:name])
		text = unescaped(line->_value);
	if ([name isEqual:@"TEL"])
	{
		*key = CNContactPhoneNumbersKey;
		return [text length] != 0 ? [CNPhoneNumber phoneNumberWithStringValue:text] : nil;
	}
	if ([name isEqual:@"EMAIL"] || [name isEqual:@"URL"])
	{
		*key = [name isEqual:@"URL"] ? CNContactUrlAddressesKey : CNContactEmailAddressesKey;
		return [text length] != 0 ? text : nil;
	}
	if ([name isEqual:@"ADR"])
	{
		*key = CNContactPostalAddressesKey;
		return addressOfLine(line, extras);
	}
	if ([name isEqual:@"X-SOCIALPROFILE"])
	{
		*key = CNContactSocialProfilesKey;
		return socialProfileOfLine(line);
	}
	if ([name isEqual:@"IMPP"] || [[CNVCardMessageProperties() allValues] containsObject:name])
	{
		*key = CNContactInstantMessageAddressesKey;
		return messageAddressOfLine(line);
	}
	if ([name isEqual:@"X-ABDATE"])
	{
		*key = CNContactDatesKey;
		return dateOfLine(line, NSCalendarIdentifierGregorian);
	}
	if ([name isEqual:@"X-ABRELATEDNAMES"])
	{
		*key = CNContactRelationsKey;
		return [text length] != 0 ? [CNContactRelation contactRelationWithName:text] : nil;
	}
	return nil;
}

// A line that is there once; the last one counts.
static void readSingleLine(CNMutableContact *contact, CNVCardLine *line)
{
	NSDictionary *keys = @{@"NICKNAME": CNContactNicknameKey, @"TITLE": CNContactJobTitleKey, @"NOTE": CNContactNoteKey, @"X-MAIDENNAME": CNContactPreviousFamilyNameKey,
		@"X-PHONETIC-FIRST-NAME": CNContactPhoneticGivenNameKey, @"X-PHONETIC-MIDDLE-NAME": CNContactPhoneticMiddleNameKey,
		@"X-PHONETIC-LAST-NAME": CNContactPhoneticFamilyNameKey,
		// macOS writes this one but does not read it (observed). Reading it loses nothing.
		@"X-PHONETIC-ORG": CNContactPhoneticOrganizationNameKey};
	NSString *name = line->_name, *key = [keys objectForKey:name];
	if (key != nil)
		[contact _setValue:unescaped(line->_value) forContactKey:key];
	else if ([name isEqual:@"N"] || [name isEqual:@"ORG"])
	{
		NSArray *parts = unescapedParts(line->_value, YES);
		NSArray *order = [name isEqual:@"N"] ? @[CNContactFamilyNameKey, CNContactGivenNameKey, CNContactMiddleNameKey, CNContactNamePrefixKey, CNContactNameSuffixKey]
			: @[CNContactOrganizationNameKey, CNContactDepartmentNameKey];
		for (NSUInteger i = 0; i < [order count]; i++)
			[contact _setValue:i < [parts count] ? [parts objectAtIndex:i] : nil forContactKey:[order objectAtIndex:i]];
	}
	else if ([name isEqual:@"BDAY"])
		[contact setBirthday:dateOfLine(line, NSCalendarIdentifierGregorian)];
	else if ([name isEqual:@"X-ALTBDAY"])
		[contact setNonGregorianBirthday:dateOfLine(line, [[line parameter:@"CALSCALE"] lowercaseString] ?: @"")];
	else if ([name isEqual:@"PHOTO"])
		[contact setImageData:pictureOfLine(line)];
	else if ([name isEqual:@"X-ABSHOWAS"] && equal(line->_value, @"COMPANY"))
		[contact setContactType:CNContactTypeOrganization];
}

// nil for a card without any value.
static CNContact *contactOfLines(NSArray *lines)
{
	CNMutableContact *contact = [[[CNMutableContact alloc] init] autorelease];
	NSMutableDictionary *groups = [NSMutableDictionary dictionary]; // group -> property -> text
	NSString *fullName = nil;
	for (CNVCardLine *line in lines)
	{
		if ([line->_name isEqual:@"FN"])
			fullName = unescaped(line->_value);
		if ([line->_group length] == 0 || ![line->_name hasPrefix:@"X-A"])
			continue;
		if ([groups objectForKey:line->_group] == nil)
			[groups setObject:[NSMutableDictionary dictionary] forKey:line->_group];
		[[groups objectForKey:line->_group] setObject:unescaped(line->_value) forKey:line->_name];
	}

	NSMutableDictionary *lists = [NSMutableDictionary dictionary], *preferred = [NSMutableDictionary dictionary]; // by key
	NSMutableSet *messages = [NSMutableSet set];
	for (CNVCardLine *line in lines)
	{
		readSingleLine(contact, line);
		NSDictionary *extras = [groups objectForKey:line->_group];
		NSString *key = nil;
		id value = valueOfLine(line, extras, &key);
		if (value == nil)
			continue;
		if ([value isKindOfClass:[CNInstantMessageAddress class]])
		{
			// The same address is often there as IMPP and as an older property.
			if ([messages containsObject:value])
				continue;
			[messages addObject:value];
		}
		// QUIRK: the label of a social profile is lost, and a URL without one is the home page.
		NSString *label = [extras objectForKey:@"X-ABLABEL"] ?: labelOfTypes(line);
		if ([key isEqual:CNContactSocialProfilesKey])
			label = nil;
		else if (label == nil && [key isEqual:CNContactUrlAddressesKey])
			label = CNLabelURLAddressHomePage;
		// QUIRK: preferred values come first.
		NSMutableDictionary *target = [line hasType:@"pref"] ? preferred : lists;
		if ([target objectForKey:key] == nil)
			[target setObject:[NSMutableArray array] forKey:key];
		[[target objectForKey:key] addObject:[CNLabeledValue labeledValueWithLabel:label value:value]];
	}
	for (NSString *key in [NSSet setWithArray:[[lists allKeys] arrayByAddingObjectsFromArray:[preferred allKeys]]])
		[contact _setValue:[[preferred objectForKey:key] ?: @[] arrayByAddingObjectsFromArray:[lists objectForKey:key] ?: @[]] forContactKey:key];

	NSString *names = [@[[contact namePrefix], [contact givenName], [contact middleName], [contact familyName], [contact nameSuffix]] componentsJoinedByString:@""];
	if (fullName != nil && [names length] == 0 && [contact contactType] == CNContactTypePerson)
		readFullName(contact, fullName);
	return [[contact _values] count] != 0 ? [[contact copy] autorelease] : nil;
}

// QUIRK: reading stops at anything but an empty line between the cards, and a card without an end is left out.
NSArray *CNContactsFromVCardString(NSString *string)
{
	NSMutableArray *contacts = [NSMutableArray array];
	NSMutableArray *card = nil;
	for (NSString *text in unfoldedLines(string ?: @""))
	{
		NSString *trimmed = [text stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceCharacterSet]];
		if (card == nil)
		{
			if ([trimmed length] == 0)
				continue;
			if (!equal(trimmed, @"BEGIN:VCARD"))
				break;
			card = [NSMutableArray array];
		}
		else if (equal(trimmed, @"END:VCARD"))
		{
			@autoreleasepool
			{
				CNContact *contact = contactOfLines(card);
				if (contact != nil)
					[contacts addObject:contact];
			}
			card = nil;
		}
		else
		{
			CNVCardLine *line = parsedLine(text);
			if (line != nil)
				[card addObject:line];
		}
	}
	return contacts;
}

#endif
