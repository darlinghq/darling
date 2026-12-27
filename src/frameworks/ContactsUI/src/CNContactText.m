/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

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

#import "CNContactText.h"

#if __LP64__

@interface CNContactProperty (DarlingContactsUI)
- (instancetype)_darlingInitWithContact:(CNContact *)contact key:(NSString *)key identifier:(NSString *)identifier;
@end

NSString *CNUINameOfContact(CNContact *contact)
{
	NSString *name = [CNContactFormatter stringFromContact:contact style:CNContactFormatterStyleFullName];
	for (NSString *key in @[CNContactEmailAddressesKey, CNContactPhoneNumbersKey])
		if ([name length] == 0)
			name = CNUITextOfProperty([CNUIPropertiesOfContact(contact, key) firstObject]);
	return [name length] ? name : @"Unnamed contact";
}

NSArray *CNUIPropertiesOfContact(CNContact *contact, NSString *key)
{
	NSMutableArray *result = [NSMutableArray array];
	if ([CNContact localizedStringForKey:key] == nil || ![contact isKeyAvailable:key])
		return result;
	id value = [contact valueForKey:key];
	NSArray *identifiers = [value isKindOfClass:[NSArray class]] ? [value valueForKey:@"identifier"] : @[[NSNull null]];
	for (id identifier in value ? identifiers : @[])
	{
		CNContactProperty *property = [[[CNContactProperty alloc] _darlingInitWithContact:contact key:key
			identifier:identifier == [NSNull null] ? nil : identifier] autorelease];
		if ([CNUITextOfProperty(property) length] != 0)
			[result addObject:property];
	}
	return result;
}

NSString *CNUITitleOfProperty(CNContactProperty *property)
{
	NSString *label = [property label];
	return [label length] ? [CNLabeledValue localizedStringForLabel:label] : [CNContact localizedStringForKey:[property key]];
}

// The address as its country writes it. The parts that this leaves out follow: the card hides nothing of a contact.
static NSString *textOfAddress(CNPostalAddress *address)
{
	NSAttributedString *mailing = [CNPostalAddressFormatter attributedStringFromPostalAddress:address style:CNPostalAddressFormatterStyleMailingAddress withDefaultAttributes:@{}];
	NSMutableSet *shown = [NSMutableSet set];
	NSRange range;
	for (NSUInteger i = 0; i < [mailing length]; i = NSMaxRange(range))
	{
		NSString *key = [mailing attribute:CNPostalAddressPropertyAttribute atIndex:i effectiveRange:&range];
		if (key != nil)
			[shown addObject:key];
	}
	NSMutableArray *lines = [NSMutableArray array];
	if ([mailing length])
		[lines addObject:[mailing string]];
	for (NSString *key in @[CNPostalAddressSubLocalityKey, CNPostalAddressSubAdministrativeAreaKey, CNPostalAddressStateKey])
		if (![shown containsObject:key] && [[address valueForKey:key] length])
			[lines addObject:[address valueForKey:key]];
	return [lines componentsJoinedByString:@"\n"];
}

// A day of a year that has it, for a date without a year. The length of a month can depend on the year, as in the Hebrew
// calendar, and a year can have a number within a cycle, as in the Chinese one. A leap month of the Chinese
// calendar is shown as the ordinary month of that number.
static NSDate *dayWithoutYear(NSCalendar *calendar, NSDateComponents *date)
{
	NSDateComponents *now = [calendar components:NSCalendarUnitEra | NSCalendarUnitYear fromDate:[NSDate date]];
	for (NSInteger i = 0; i < 60; i++)
	{
		NSDateComponents *full = [[[NSDateComponents alloc] init] autorelease];
		[full setEra:[now era]];
		[full setYear:[now year] + i];
		[full setMonth:[date month]];
		[full setDay:[date day]];
		NSDate *day = [calendar dateFromComponents:full];
		NSDateComponents *found = day ? [calendar components:NSCalendarUnitMonth | NSCalendarUnitDay fromDate:day] : nil;
		if (found != nil && [found month] == [date month] && [found day] == [date day])
			return day;
	}
	return nil;
}

static NSString *textOfDate(NSDateComponents *date)
{
	if ([date month] == NSDateComponentUndefined || [date day] == NSDateComponentUndefined)
		return nil;
	BOOL hasYear = [date year] != NSDateComponentUndefined;
	NSCalendar *calendar = [[([date calendar] ?: [[[NSCalendar alloc] initWithCalendarIdentifier:NSCalendarIdentifierGregorian] autorelease]) copy] autorelease];
	NSDateComponents *full = [[date copy] autorelease];
	[full setTimeZone:nil]; // a day is the same day everywhere
	NSDate *day = hasYear ? [calendar dateFromComponents:full] : dayWithoutYear(calendar, date);
	if (day == nil)
		return nil;
	NSDateFormatter *formatter = [[[NSDateFormatter alloc] init] autorelease];
	[formatter setCalendar:calendar];
	[formatter setTimeZone:[calendar timeZone]];
	[formatter setDateFormat:[NSDateFormatter dateFormatFromTemplate:hasYear ? @"yMMMMd" : @"MMMMd" options:0 locale:[NSLocale currentLocale]]];
	return [formatter stringFromDate:day];
}

NSString *CNUITextOfProperty(CNContactProperty *property)
{
	id value = [property value];
	if ([value isKindOfClass:[NSString class]])
		return value;
	if ([value isKindOfClass:[CNPhoneNumber class]])
		return [value stringValue];
	if ([value isKindOfClass:[CNPostalAddress class]])
		return textOfAddress(value);
	if ([value isKindOfClass:[CNContactRelation class]])
		return [value name];
	if ([value isKindOfClass:[CNSocialProfile class]])
		return [[value username] length] ? [value username] : [value urlString];
	if ([value isKindOfClass:[CNInstantMessageAddress class]])
		return [value username];
	if ([value isKindOfClass:[NSDateComponents class]])
		return textOfDate(value);
	return nil; // pictures and the type
}

#endif
