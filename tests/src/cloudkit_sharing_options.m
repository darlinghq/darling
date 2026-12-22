/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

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

// The CloudKit objects that serve the system sharing UI, checked against the public documentation: defaults,
// copying, NSSecureCoding and the observer's blocks. Prints PASS when everything holds; the exit code is the number of failed checks.

#import <Foundation/Foundation.h>
#import <CloudKit/CloudKit.h>

static int failures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while (0)

static void checkCopyAndCoding(BOOL accessRequests, BOOL inviteOthers)
{
    CKAllowedSharingOptions *options = [[CKAllowedSharingOptions alloc]
        initWithAllowedParticipantPermissionOptions:CKSharingParticipantPermissionOptionReadOnly
                    allowedParticipantAccessOptions:CKSharingParticipantAccessOptionSpecifiedRecipientsOnly];
    options.allowsAccessRequests = accessRequests;
    options.allowsParticipantsToInviteOthers = inviteOthers;

    NSError *error = nil;
    NSData *data = [NSKeyedArchiver archivedDataWithRootObject:options requiringSecureCoding:YES error:&error];
    CHECK(data != nil);
    CKAllowedSharingOptions *decoded = [NSKeyedUnarchiver unarchivedObjectOfClass:[CKAllowedSharingOptions class]
                                                                         fromData:data error:&error];
    CHECK(decoded != nil);
    CKAllowedSharingOptions *copy = [options copy];
    CHECK(copy != options);
    for (CKAllowedSharingOptions *other in @[ decoded ?: copy, copy ]) {
        CHECK(other.allowedParticipantPermissionOptions == CKSharingParticipantPermissionOptionReadOnly);
        CHECK(other.allowedParticipantAccessOptions == CKSharingParticipantAccessOptionSpecifiedRecipientsOnly);
        CHECK(other.allowsAccessRequests == accessRequests);
        CHECK(other.allowsParticipantsToInviteOthers == inviteOthers);
    }
}

// Archives the given keys and values under the class name of CKAllowedSharingOptions.
@interface ForgedOptions : NSObject <NSSecureCoding> {
    NSDictionary *_values;
}
@property (nonatomic, copy) NSDictionary *values;
@end

@implementation ForgedOptions

@synthesize values = _values;

+ (BOOL)supportsSecureCoding
{
    return YES;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    return [super init];
}

- (void)encodeWithCoder:(NSCoder *)coder
{
    for (NSString *key in self.values)
        [coder encodeObject:self.values[key] forKey:key];
}

@end

static id decodeForged(NSDictionary *values)
{
    ForgedOptions *forged = [[ForgedOptions alloc] init];
    forged.values = values;
    NSKeyedArchiver *archiver = [[NSKeyedArchiver alloc] initRequiringSecureCoding:YES];
    [archiver setClassName:@"CKAllowedSharingOptions" forClass:[ForgedOptions class]];
    [archiver encodeObject:forged forKey:NSKeyedArchiveRootObjectKey];
    [archiver finishEncoding];

    NSError *error = nil;
    @try {
        return [NSKeyedUnarchiver unarchivedObjectOfClass:[CKAllowedSharingOptions class]
                                                 fromData:archiver.encodedData error:&error];
    } @catch (NSException *exception) {
        return nil;
    }
}

// The keys are Darling's own, so this part does not apply to macOS.
static void testBadArchives(void)
{
    NSDictionary *good = @{
        @"AllowedParticipantPermissionOptions" : @1,
        @"AllowedParticipantAccessOptions" : @1,
        @"AllowsAccessRequests" : @YES,
        @"AllowsParticipantsToInviteOthers" : @NO,
    };
    CHECK(decodeForged(good) != nil);

    NSMutableDictionary *missing = [good mutableCopy];
    [missing removeObjectForKey:@"AllowsAccessRequests"];
    CHECK(decodeForged(missing) == nil);

    NSMutableDictionary *wrongType = [good mutableCopy];
    wrongType[@"AllowedParticipantAccessOptions"] = @"1";
    CHECK(decodeForged(wrongType) == nil);
}

static void testAllowedSharingOptions(void)
{
    CKAllowedSharingOptions *standard = CKAllowedSharingOptions.standardOptions;
    CHECK(standard.allowedParticipantPermissionOptions == CKSharingParticipantPermissionOptionAny);
    CHECK(standard.allowedParticipantAccessOptions == CKSharingParticipantAccessOptionAny);
    CHECK(!standard.allowsAccessRequests);
    CHECK(!standard.allowsParticipantsToInviteOthers);

    checkCopyAndCoding(NO, YES);
    checkCopyAndCoding(YES, NO);
}

// Setting up the observer works; no sharing UI exists to call its blocks.
static void testSystemSharingUIObserver(void)
{
    CKContainer *container = [CKContainer containerWithIdentifier:@"iCloud.org.darlinghq.tests"];
    CKSystemSharingUIObserver *observer = [[CKSystemSharingUIObserver alloc] initWithContainer:container];
    CHECK(observer != nil);
    CHECK(observer.systemSharingUIDidSaveShareBlock == nil);
    CHECK(observer.systemSharingUIDidStopSharingBlock == nil);

    observer.systemSharingUIDidSaveShareBlock = ^(CKRecordID *recordID, CKShare *share, NSError *error) {};
    observer.systemSharingUIDidStopSharingBlock = ^(CKRecordID *recordID, NSError *error) {};
    CHECK(observer.systemSharingUIDidSaveShareBlock != nil);
    CHECK(observer.systemSharingUIDidStopSharingBlock != nil);
}

int main(void)
{
    @autoreleasepool {
        testAllowedSharingOptions();
        testSystemSharingUIObserver();
        testBadArchives();
        if (failures == 0)
            printf("PASS\n");
    }
    return failures;
}
