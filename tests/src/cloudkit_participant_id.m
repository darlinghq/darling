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

// CFLAGS: -framework Foundation -framework CloudKit
// CKShareParticipant.participantID: its form, and what keeps it. Passes on macOS 26.

#import <Foundation/Foundation.h>
#import <CloudKit/CloudKit.h>

static int failures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while (0)

static CKShare *makeShare(void)
{
    CKRecordZoneID *zone = [[CKRecordZoneID alloc] initWithZoneName:@"zone" ownerName:CKCurrentUserDefaultName];
    return [[CKShare alloc] initWithRecordZoneID:zone];
}

int main(void)
{
    @autoreleasepool {
        CKShare *share = makeShare();
        CKShareParticipant *owner = share.owner;
        NSString *participantID = owner.participantID;
        CHECK([[NSUUID alloc] initWithUUIDString:participantID] != nil);
        CHECK([share.owner.participantID isEqualToString:participantID]);
        CHECK([[(CKShareParticipant *)[owner copy] participantID] isEqualToString:participantID]);
        CHECK(![makeShare().owner.participantID isEqualToString:participantID]);

        NSError *error = nil;
        NSData *data = [NSKeyedArchiver archivedDataWithRootObject:owner requiringSecureCoding:YES error:&error];
        CKShareParticipant *decoded = [NSKeyedUnarchiver unarchivedObjectOfClass:[CKShareParticipant class] fromData:data error:&error];
        CHECK(decoded != nil);
        CHECK([decoded.participantID isEqualToString:participantID]);
    }
    printf("%s\n", failures == 0 ? "PASS" : "FAIL");
    return failures;
}
