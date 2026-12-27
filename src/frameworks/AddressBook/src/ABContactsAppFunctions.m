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

// The English names. A label or property that is not known stays as it is.
NSString *ABLocalizedPropertyOrLabel(NSString *name)
{
    static NSDictionary *names;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        NSMutableDictionary *table = [NSMutableDictionary dictionaryWithObjectsAndKeys:@"None", @"", @"Date", @"ABDate",
            @"Department", @"ABDepartment", @"AIM", @"AIMInstant", @"Facebook", @"FacebookInstant", @"Gadu-Gadu", @"GaduGaduInstant",
            @"Google Talk", @"GoogleTalkInstant", @"List Name", @"GroupName", @"Homepage", @"HomePage", @"ICQ", @"ICQInstant",
            @"Instant Message", @"InstantMessage", @"Jabber", @"JabberInstant", @"Job Title", @"JobTitle", @"Maiden Name", @"MaidenName",
            @"MSN", @"MSNInstant", @"Company", @"Organization", @"QQ", @"QQInstant", @"Skype", @"SkypeInstant", @"Prefix", @"Title",
            @"URL", @"URLs", @"Yahoo", @"YahooInstant", @"home page", @"_$!<HomePage>!$_", @"home fax", @"_$!<HomeFAX>!$_",
            @"work fax", @"_$!<WorkFAX>!$_", @"other fax", @"_$!<OtherFAX>!$_", @"iPhone", @"_$!<iPhone>!$_", nil];
        for (NSString *label in [@"Anniversary Assistant Brother Child Father Friend Home Main Manager Mobile Mother Other Pager "
                "Parent Partner School Sister Spouse Unknown Work" componentsSeparatedByString:@" "]) {
            [table setObject:[label lowercaseString] forKey:[NSString stringWithFormat:@"_$!<%@>!$_", label]];
        }
        names = [table copy];
    });
    return name ? ([names objectForKey:name] ?: name) : nil;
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

void ABRunWithLock(id<NSLocking> lock, void (^block)(void))
{
    [lock lock];
    @try {
        block();
    } @finally {
        [lock unlock];
    }
}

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
