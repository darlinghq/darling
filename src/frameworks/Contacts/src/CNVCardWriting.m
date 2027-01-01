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

#import "CNVCardInternal.h"
#import <Contacts/CNContactFormatter.h>
#import <Contacts/CNContactRelation.h>
#import <Contacts/CNInstantMessageAddress.h>
#import <Contacts/CNLabeledValue.h>
#import <Contacts/CNMutableContact.h>
#import <Contacts/CNMutablePostalAddress.h>
#import <Contacts/CNPhoneNumber.h>
#import <Contacts/CNSocialProfile.h>

#if __LP64__

// The format is vCard 3.0 (RFC 2426) with the extensions that macOS writes. Which properties are written, in which order and
// with which types is undocumented; black-box observation on macOS 26.7.3 (tier 2). Every name of an extension is in vCards
// that others published: test/ios-full.vcf of cozy/cozy-vcard, test.vcf of relikd/abcddb2vcard, and for the two extra parts
// of an address https://talk.macpowerusers.com/t/32206. Test: tests/src/contacts_vcard.m
// QUIRK: neither the note nor the picture is written, and long lines are not folded.

NSDictionary *CNVCardMessageSchemes(void)
{
	return @{CNInstantMessageServiceAIM: @"aim", CNInstantMessageServiceFacebook: @"xmpp", CNInstantMessageServiceGoogleTalk: @"xmpp",
		CNInstantMessageServiceICQ: @"aim", CNInstantMessageServiceJabber: @"xmpp", CNInstantMessageServiceMSN: @"msnim",
		CNInstantMessageServiceSkype: @"skype", CNInstantMessageServiceYahoo: @"ymsgr"};
}

NSDictionary *CNVCardMessageProperties(void)
{
	return @{CNInstantMessageServiceAIM: @"X-AIM", CNInstantMessageServiceJabber: @"X-JABBER", CNInstantMessageServiceMSN: @"X-MSN",
		CNInstantMessageServiceYahoo: @"X-YAHOO", CNInstantMessageServiceICQ: @"X-ICQ"};
}

static NSString *escaped(NSString *value)
{
	NSMutableString *result = [NSMutableString stringWithString:value ?: @""];
	NSArray *pairs = @[@"\\", @"\\\\", @"\r\n", @"\\n", @"\n", @"\\n", @"\r", @"\\n", @",", @"\\,", @";", @"\\;"];
	for (NSUInteger i = 0; i < [pairs count]; i += 2)
		[result replaceOccurrencesOfString:[pairs objectAtIndex:i] withString:[pairs objectAtIndex:i + 1] options:NSLiteralSearch range:NSMakeRange(0, [result length])];
	return result;
}

// A parameter has no escapes: control characters and quotes are left out, and quotes go around the separators.
static NSString *parameterValue(NSString *value)
{
	NSMutableCharacterSet *removed = [[[NSCharacterSet controlCharacterSet] mutableCopy] autorelease];
	[removed addCharactersInString:@"\"\u2028\u2029"];
	value = [[value componentsSeparatedByCharactersInSet:removed] componentsJoinedByString:@""];
	if ([value rangeOfCharacterFromSet:[NSCharacterSet characterSetWithCharactersInString:@";:,"]].location != NSNotFound)
		return [NSString stringWithFormat:@"\"%@\"", value];
	return value;
}

static NSString *joined(NSArray *values)
{
	NSMutableArray *parts = [NSMutableArray array];
	for (NSString *value in values)
		[parts addObject:escaped(value)];
	return [parts componentsJoinedByString:@";"];
}

// The types that stand for a label, nil when only a separate X-ABLabel line can say it.
static NSArray *typesOfLabel(NSString *property, NSString *label)
{
	if ([label length] == 0)
		return @[];
	NSDictionary *types = @{CNLabelHome: @[@"HOME"], CNLabelWork: @[@"WORK"]};
	if ([property isEqual:@"TEL"])
		types = @{CNLabelHome: @[@"HOME", @"VOICE"], CNLabelWork: @[@"WORK", @"VOICE"], CNLabelOther: @[@"OTHER", @"VOICE"],
			CNLabelPhoneNumberMobile: @[@"CELL", @"VOICE"], CNLabelPhoneNumberiPhone: @[@"IPHONE", @"CELL", @"VOICE"], CNLabelPhoneNumberMain: @[@"MAIN"],
			CNLabelPhoneNumberHomeFax: @[@"HOME", @"FAX"], CNLabelPhoneNumberWorkFax: @[@"WORK", @"FAX"], CNLabelPhoneNumberOtherFax: @[@"OTHER", @"FAX"],
			CNLabelPhoneNumberPager: @[@"PAGER"]};
	else if ([property isEqual:@"ADR"])
		types = @{CNLabelHome: @[@"HOME"], CNLabelWork: @[@"WORK"], CNLabelOther: @[@"OTHER"]};
	else if ([property hasPrefix:@"X-AB"])
		types = @{};
	return [types objectForKey:label];
}

@interface CNVCardText : NSObject
@end

@implementation CNVCardText {
	NSMutableString *_text;
	NSUInteger _items; // lines that belong together have the same "itemN."
}

- (instancetype)init
{
	if ((self = [super init]))
		_text = [[NSMutableString alloc] init];
	return self;
}

- (void)dealloc
{
	[_text release];
	[super dealloc];
}

- (NSString *)text
{
	return _text;
}

- (void)addLine:(NSString *)name value:(NSString *)value
{
	[_text appendFormat:@"%@:%@\r\n", name, value];
}

- (void)addLine:(NSString *)name text:(NSString *)value
{
	if ([value length] != 0)
		[self addLine:name value:escaped(value)];
}

// property may have parameters. The extra lines, name and value in turn, belong to the same item.
- (void)addProperty:(NSString *)property label:(NSString *)label preferred:(BOOL)preferred value:(NSString *)value extra:(NSArray *)extra
{
	NSString *name = [[property componentsSeparatedByString:@";"] objectAtIndex:0];
	NSArray *types = typesOfLabel(name, label);
	NSMutableString *line = [NSMutableString string];
	NSString *item = @"";
	if (types == nil || [extra count] != 0)
		item = [NSString stringWithFormat:@"item%lu.", (unsigned long)++_items];
	[line appendFormat:@"%@%@", item, property];
	for (NSString *type in types)
		[line appendFormat:@";type=%@", type];
	if (preferred)
		[line appendString:@";type=pref"];
	[self addLine:line value:value];
	if (types == nil)
		[self addLine:[item stringByAppendingString:@"X-ABLabel"] text:label];
	for (NSUInteger i = 0; i < [extra count]; i += 2)
		[self addLine:[item stringByAppendingString:[extra objectAtIndex:i]] text:[extra objectAtIndex:i + 1]];
}

// The first value of a property is the preferred one. The block gives nil for a value that is left out.
- (void)addValues:(NSArray *)values property:(NSString *)property text:(NSString *(^)(id value))block
{
	BOOL preferred = YES;
	for (CNLabeledValue *value in values)
	{
		NSString *text = block([value value]);
		if ([text length] == 0)
			continue;
		[self addProperty:property label:[value label] preferred:preferred value:text extra:nil];
		preferred = NO;
	}
}

@end

// 1604 is a leap year that stands for no year.
static NSString *dateText(NSDateComponents *date, NSString **parameter)
{
	BOOL noYear = [date year] == NSDateComponentUndefined;
	*parameter = noYear ? @";X-APPLE-OMIT-YEAR=1604" : @"";
	if ([date month] == NSDateComponentUndefined || [date day] == NSDateComponentUndefined)
		return nil;
	return [NSString stringWithFormat:@"%04ld-%02ld-%02ld", noYear ? 1604L : (long)[date year], (long)[date month], (long)[date day]];
}

static void addNames(CNVCardText *card, CNContact *contact)
{
	NSArray *names = @[[contact familyName], [contact givenName], [contact middleName], [contact namePrefix], [contact nameSuffix]];
	BOOL company = [contact contactType] == CNContactTypeOrganization;
	[card addLine:@"N" value:joined(names)];
	if (company) // QUIRK: no line at all without the name of the organization
		[card addLine:@"FN" text:[contact organizationName]];
	else if ([[names componentsJoinedByString:@""] length] != 0)
		[card addLine:@"FN" text:[CNContactFormatter stringFromContact:contact style:CNContactFormatterStyleFullName]];
	[card addLine:@"NICKNAME" text:[contact nickname]];
	[card addLine:@"X-MAIDENNAME" text:[contact previousFamilyName]];
	[card addLine:@"X-PHONETIC-FIRST-NAME" text:[contact phoneticGivenName]];
	[card addLine:@"X-PHONETIC-MIDDLE-NAME" text:[contact phoneticMiddleName]];
	[card addLine:@"X-PHONETIC-LAST-NAME" text:[contact phoneticFamilyName]];
	if ([[contact organizationName] length] != 0 || [[contact departmentName] length] != 0)
		[card addLine:@"ORG" value:joined(@[[contact organizationName], [contact departmentName]])];
	[card addLine:@"X-PHONETIC-ORG" text:[contact phoneticOrganizationName]];
	[card addLine:@"TITLE" text:[contact jobTitle]];
}

static void addAddresses(CNVCardText *card, CNContact *contact)
{
	BOOL preferred = YES;
	for (CNLabeledValue *value in [contact postalAddresses])
	{
		CNPostalAddress *address = [value value];
		NSMutableArray *extra = [NSMutableArray array];
		NSArray *pairs = @[@"X-ABADR", [address ISOCountryCode], @"X-APPLE-SUBLOCALITY", [address subLocality], @"X-APPLE-SUBADMINISTRATIVEAREA", [address subAdministrativeArea]];
		for (NSUInteger i = 0; i < [pairs count]; i += 2)
			if ([[pairs objectAtIndex:i + 1] length] != 0)
				[extra addObjectsFromArray:[pairs subarrayWithRange:NSMakeRange(i, 2)]];
		NSString *text = joined(@[@"", @"", [address street], [address city], [address state], [address postalCode], [address country]]);
		[card addProperty:@"ADR" label:[value label] preferred:preferred value:text extra:extra];
		preferred = NO;
	}
}

// QUIRK: the label is not written, and most known services are written in lower case. macOS has names of its own for
// two things that no public source gives: the identifier of the user, which is not written here, and the type for Tencent
// Weibo, which is written as the value of its constant.
// A profile with a URL and a user name has the name in x-user, as in published cards. macOS 26.7.3 does not give the name
// back after writing and reading such a profile.
static void addSocialProfiles(CNVCardText *card, CNContact *contact)
{
	NSSet *lowerCase = [NSSet setWithObjects:CNSocialProfileServiceFacebook, CNSocialProfileServiceFlickr, CNSocialProfileServiceLinkedIn,
		CNSocialProfileServiceMySpace, CNSocialProfileServiceSinaWeibo, CNSocialProfileServiceTwitter, nil];
	for (CNLabeledValue *value in [contact socialProfiles])
	{
		CNSocialProfile *profile = [value value];
		NSString *service = [profile service];
		if ([lowerCase containsObject:service])
			service = [service lowercaseString];
		NSMutableString *line = [NSMutableString stringWithString:@"X-SOCIALPROFILE"];
		if ([service length] != 0)
			[line appendFormat:@";type=%@", parameterValue(service)];
		if ([[profile urlString] length] != 0)
		{
			if ([[profile username] length] != 0)
				[line appendFormat:@";x-user=%@", parameterValue([profile username])];
			[card addLine:line text:[profile urlString]];
		}
		else if ([[profile username] length] != 0)
			[card addLine:line text:[@"x-apple:" stringByAppendingString:[profile username]]];
	}
}

// Every address as IMPP and, for five services, before that as the older property too.
static void addMessageAddresses(CNVCardText *card, CNContact *contact)
{
	// The characters of a URL path, RFC 3986.
	NSCharacterSet *allowed = [NSCharacterSet characterSetWithCharactersInString:@"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-._~!$&'()*+,;=:@/"];
	NSArray *values = [contact instantMessageAddresses];
	for (NSString *service in @[CNInstantMessageServiceAIM, CNInstantMessageServiceJabber, CNInstantMessageServiceMSN, CNInstantMessageServiceYahoo, CNInstantMessageServiceICQ])
		[card addValues:values property:[CNVCardMessageProperties() objectForKey:service] text:^NSString *(CNInstantMessageAddress *address) {
			return [[address service] isEqual:service] ? escaped([address username]) : nil;
		}];
	BOOL preferred = YES;
	for (CNLabeledValue *value in values)
	{
		CNInstantMessageAddress *address = [value value];
		NSString *user = [[address username] stringByAddingPercentEncodingWithAllowedCharacters:allowed];
		if ([user length] == 0)
			continue;
		NSString *service = [[address service] length] != 0 ? [@"IMPP;X-SERVICE-TYPE=" stringByAppendingString:parameterValue([address service])] : @"IMPP";
		NSString *scheme = [CNVCardMessageSchemes() objectForKey:[address service]] ?: @"x-apple";
		[card addProperty:service label:[value label] preferred:preferred value:escaped([NSString stringWithFormat:@"%@:%@", scheme, user]) extra:nil];
		preferred = NO;
	}
}

static void addDates(CNVCardText *card, CNContact *contact)
{
	BOOL preferred = YES;
	for (CNLabeledValue *value in [contact dates])
	{
		NSString *parameter = nil, *text = dateText([value value], &parameter);
		if (text == nil)
			continue;
		[card addProperty:[@"X-ABDATE" stringByAppendingString:parameter] label:[value label] preferred:preferred value:text extra:nil];
		preferred = NO;
	}
}

static void addBirthdays(CNVCardText *card, CNContact *contact)
{
	NSString *parameter = nil, *text = dateText([contact birthday], &parameter);
	if ([contact birthday] != nil && text != nil)
		[card addLine:[@"BDAY" stringByAppendingString:parameter] value:text];
	NSDateComponents *other = [contact nonGregorianBirthday];
	if (other == nil || [other month] == NSDateComponentUndefined || [other day] == NSDateComponentUndefined || [[other calendar] calendarIdentifier] == nil)
		return;
	// GUESS: a year would come first; only a date without one was observed. The era and a leap month are not kept.
	NSString *year = [other year] == NSDateComponentUndefined ? @"--" : [NSString stringWithFormat:@"%04ld", (long)[other year]];
	[card addLine:[@"X-ALTBDAY;CALSCALE=" stringByAppendingString:parameterValue([[other calendar] calendarIdentifier])] value:[NSString stringWithFormat:@"%@%02ld%02ld", year, (long)[other month], (long)[other day]]];
}

NSString *CNVCardStringFromContact(CNContact *contact)
{
	CNVCardText *card = [[[CNVCardText alloc] init] autorelease];
	[card addLine:@"BEGIN" value:@"VCARD"];
	[card addLine:@"VERSION" value:@"3.0"];
	[card addLine:@"PRODID" value:@"-//Darling//Contacts//EN"];
	addNames(card, contact);
	[card addValues:[contact emailAddresses] property:@"EMAIL;type=INTERNET" text:^NSString *(NSString *value) { return escaped(value); }];
	[card addValues:[contact phoneNumbers] property:@"TEL" text:^NSString *(CNPhoneNumber *value) { return escaped([value stringValue]); }];
	addAddresses(card, contact);
	addSocialProfiles(card, contact);
	[card addValues:[contact urlAddresses] property:@"URL" text:^NSString *(NSString *value) { return escaped(value); }];
	addBirthdays(card, contact);
	addMessageAddresses(card, contact);
	addDates(card, contact);
	[card addValues:[contact contactRelations] property:@"X-ABRELATEDNAMES" text:^NSString *(CNContactRelation *value) { return escaped([value name]); }];
	if ([contact contactType] == CNContactTypeOrganization)
		[card addLine:@"X-ABShowAs" value:@"COMPANY"];
	[card addLine:@"END" value:@"VCARD"];
	return [card text];
}

#endif
