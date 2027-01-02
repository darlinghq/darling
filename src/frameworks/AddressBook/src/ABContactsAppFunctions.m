/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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
#import <AddressBook/ABPersonEntry.h>
#import <AddressBook/ABRecord.h>
#import <Foundation/Foundation.h>
#include <stdarg.h>
#include <unistd.h>

// Private functions, blocks and values that Contacts links. Behaviour measured on macOS 26.7.3 through the exported symbols.
// Test: tests/src/addressbook_contacts_names.m

@interface NSObject (ABRecordAccess)
- (BOOL)isReadOnly;
@end

const NSInteger ABPersonListDefaultSectioningThreshold = 20;
const uint32_t ABImportFromAirDropKeyword = 'ABAD';
int ABPerfLogFlags = 0;

NSBundle *ABAddressBookFrameworkBundle(void)
{
    return [NSBundle bundleForClass:[ABRecord class]];
}

// Nil for now: Darling has no AddressBookCore.
NSBundle *ABAddressBookCoreFrameworkBundle(void)
{
    return [NSBundle bundleWithPath:@"/System/Library/PrivateFrameworks/AddressBookCore.framework"];
}

// There are no string tables here, so the English key is the answer.
NSString *ABAddressBookCoreLocalizedString(NSString *key)
{
    return key;
}

NSString *ABEnglishLocalizedPropertyOrLabel(NSString *name)
{
    return name;
}

// "WorkFAX" as "Work FAX": a space before each capital that follows a small letter.
static NSString *separateWords(NSString *name)
{
    NSMutableString *words = [NSMutableString string];
    for (NSUInteger i = 0; i < [name length]; i++) {
        unichar c = [name characterAtIndex:i];
        if (i > 0 && c >= 'A' && c <= 'Z' && [[NSCharacterSet lowercaseLetterCharacterSet] characterIsMember:[name characterAtIndex:i - 1]])
            [words appendString:@" "];
        [words appendFormat:@"%C", c];
    }
    return words;
}

// The name to show for a label or a property. The wording is ours and comes from the identifier itself: the label
// _$!<WorkFAX>!$_ is shown as "work fax", the property JobTitle as "Job Title". The empty label gets a name, any other stays as it is.
NSString *ABLocalizedPropertyOrLabel(NSString *name)
{
    NSArray *labels = [@"Anniversary Assistant Brother Child Father Friend Home HomeFAX HomePage Main Manager Mobile Mother Other "
        "OtherFAX Pager Parent Partner School Sister Spouse Unknown Work WorkFAX" componentsSeparatedByString:@" "];
    NSArray *properties = [@"ABDate ABDepartment AIMInstant FacebookInstant GaduGaduInstant GoogleTalkInstant GroupName HomePage "
        "ICQInstant InstantMessage JabberInstant JobTitle MaidenName MSNInstant QQInstant SkypeInstant YahooInstant"
        componentsSeparatedByString:@" "];
    if ([name hasPrefix:@"_$!<"] && [name hasSuffix:@">!$_"] && [name length] > 8) {
        NSString *label = [name substringWithRange:NSMakeRange(4, [name length] - 8)];
        if ([label isEqualToString:@"iPhone"])
            return label;
        return [labels containsObject:label] ? [separateWords(label) lowercaseString] : name;
    }
    if (name && [name length] == 0)
        return @"no label";
    if (![properties containsObject:name])
        return name;
    if ([name hasPrefix:@"AB"])
        name = [name substringFromIndex:2];
    if ([name hasSuffix:@"Instant"])
        name = [name substringToIndex:[name length] - 7];
    return separateWords(name);
}

NSString *ABUserActivitySpotlightIdentifierKey(void)
{
    return @"kCSSearchableItemActivityIdentifier";
}

NSString *ABUserActivityTypeSpotlightSearchableItem(void)
{
    return @"com.apple.corespotlightitem";
}

NSArray *ABValueVisibilityDefaultKeys(void)
{
    return [@"ABPhoneticFieldsVisible ABTitleVisible ABMiddlenameVisible ABSuffixVisible ABNicknameVisible ABPhoneticCompanyVisible "
        "ABJobTitleVisible ABAddressingGrammarVisible ABDepartmentVisible ABMaidenameVisible ABPhonesVisible ABEmailsVisible "
        "ABURLsVisible ABBirthDayVisible ABAlternateBirthdayVisible ABDatesVisible ABRelatedRecordsVisible ABInstantMessagesVisible "
        "ABSocialProfilesVisible ABAddressesVisible note ABAccountKeyVisible" componentsSeparatedByString:@" "];
}

NSDictionary *ABUserInfoWithMyProcessInfo(void)
{
    NSProcessInfo *process = [NSProcessInfo processInfo];
    return [NSMutableDictionary dictionaryWithObjectsAndKeys:[NSNumber numberWithInt:[process processIdentifier]], @"ABSenderProcessID",
        [process processName], @"ABSenderProcessName", [NSNumber numberWithUnsignedInt:getuid()], @"kABUserUID", nil];
}

// Would list the records behind changed database rows. There is no database here.
NSDictionary *ABUserInfoFromCoreDataUserInfo(NSDictionary *info)
{
    return [NSMutableDictionary dictionary];
}

void ABPostDatabaseResetNotificationWithExtraInfo(NSDictionary *info)
{
    NSLog(@"Stub called: ABPostDatabaseResetNotificationWithExtraInfo");
}

id ABMake(Class class)
{
    return [[[class alloc] init] autorelease];
}

#if __BLOCKS__
void ABRunWithLock(id<NSLocking> lock, void (^block)(void))
{
    [lock lock];
    @try {
        block();
    } @finally {
        [lock unlock];
    }
}
#endif

// Keeps the proportions and never enlarges.
NSSize ABScaleDownSizeToFitSize(NSSize size, NSSize fit)
{
    CGFloat scale = 1;
    if (size.width > fit.width) {
        scale = fit.width / size.width;
    }
    if (size.height * scale > fit.height) {
        scale = fit.height / size.height;
    }
    return NSMakeSize(size.width * scale, size.height * scale);
}

// Names separated by commas, then one double for each: the layout metrics counterpart of NSDictionaryOfVariableBindings
NSDictionary *_ABDictionaryOfMetrics(NSString *names, ...)
{
    NSMutableDictionary *metrics = [NSMutableDictionary dictionary];
    if ([names length] == 0) {
        return metrics;
    }
    va_list values;
    va_start(values, names);
    for (NSString *name in [names componentsSeparatedByString:@","]) {
        [metrics setObject:[NSNumber numberWithDouble:va_arg(values, double)]
                    forKey:[name stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceAndNewlineCharacterSet]]];
    }
    va_end(values);
    return metrics;
}

#if __BLOCKS__
BOOL (^ABValueIsNotNull)(id<NSCopying> key, id value) = ^BOOL(id<NSCopying> key, id value) { return value != [NSNull null]; };
BOOL (^ABTableEntryIsPersonEntry)(id entry) = ^BOOL(id entry) { return [entry isKindOfClass:[ABPersonEntry class]]; };
BOOL (^sABRecordIsReadOnly)(id record) = ^BOOL(id record) { return [record isReadOnly]; };
BOOL (^sABRecordIsEditable)(id record) = ^BOOL(id record) { return ![record isReadOnly]; };
id (^ABRecordToUniqueIdTransform)(id record) = ^id(id record) {
    return [record isKindOfClass:[ABRecord class]] ? [(ABRecord *)record uniqueId] : nil;
};
// Entries have no backing records here.
NSArray *(^ABPersonEntryBackingRecordIdentifiersTransform)(id entry) = ^NSArray *(id entry) {
    return [entry isKindOfClass:[ABPersonEntry class]] ? [NSArray array] : nil;
};
#endif
