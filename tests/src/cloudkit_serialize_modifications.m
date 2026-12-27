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

// CKSerializeRecordModificationsOperation and CKDeserializeRecordModificationsOperation: a round trip through
// the data, and the errors. The data format is Darling's own, so this is not a test against macOS.
// Prints PASS when everything holds; the exit code is the number of failed checks.

#import <Foundation/Foundation.h>
#import <CloudKit/CloudKit.h>
#import <CoreLocation/CoreLocation.h>

static int failures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while (0)

static void run(NSOperation *operation, BOOL cancel)
{
    NSOperationQueue *queue = [[NSOperationQueue alloc] init];
    if (cancel)
        [operation cancel];
    [queue addOperations:@[operation] waitUntilFinished:YES];
    CHECK(operation.isFinished);
}

static BOOL isCKError(NSError *error, CKErrorCode code)
{
    return [error.domain isEqualToString:CKErrorDomain] && error.code == code;
}

static NSData *serialize(NSArray *records, NSArray *recordIDs, BOOL cancel, NSError **error)
{
    CKSerializeRecordModificationsOperation *operation =
        [[CKSerializeRecordModificationsOperation alloc] initWithRecordsToSave:records recordIDsToDelete:recordIDs];
    __block int calls = 0;
    __block NSData *data = nil;
    __block NSError *failure = nil;
    operation.serializeCompletionBlock = ^(NSData *result, NSError *operationError) {
        calls++;
        data = result;
        failure = operationError;
    };
    run(operation, cancel);
    CHECK(calls == 1);
    CHECK((data == nil) == (failure != nil));
    CHECK(operation.serializedModifications == data || [operation.serializedModifications isEqual:data]);
    *error = failure;
    return data;
}

static NSError *deserialize(NSData *data, BOOL cancel, NSArray **records, NSArray **recordIDs)
{
    CKDeserializeRecordModificationsOperation *operation =
        [[CKDeserializeRecordModificationsOperation alloc] initWithSerializedModifications:data];
    __block int calls = 0;
    __block NSArray *saved = nil;
    __block NSArray *deleted = nil;
    __block NSError *failure = nil;
    operation.deserializeCompletionBlock = ^(NSArray<CKRecord *> *recordsToSave, NSArray<CKRecordID *> *recordIDsToDelete, NSError *error) {
        calls++;
        saved = recordsToSave;
        deleted = recordIDsToDelete;
        failure = error;
    };
    run(operation, cancel);
    CHECK(calls == 1);
    *records = saved;
    *recordIDs = deleted;
    return failure;
}

int main(void)
{
    @autoreleasepool {
        CHECK([CKSerializeRecordModificationsOperation superclass] == [CKDatabaseOperation class]);
        CHECK([CKDeserializeRecordModificationsOperation superclass] == [CKDatabaseOperation class]);

        CKRecord *record = [[CKRecord alloc] initWithRecordType:@"Note" recordID:[[CKRecordID alloc] initWithRecordName:@"saved"]];
        record[@"title"] = @"hello";
        record[@"count"] = @42;
        record[@"date"] = [NSDate dateWithTimeIntervalSinceReferenceDate:12345];
        record[@"location"] = [[CLLocation alloc] initWithLatitude:45.5 longitude:-73.5];
        record[@"reference"] = [[CKReference alloc] initWithRecordID:[[CKRecordID alloc] initWithRecordName:@"target"]
                                                              action:CKReferenceActionDeleteSelf];
        NSURL *file = [NSURL fileURLWithPath:[NSTemporaryDirectory() stringByAppendingPathComponent:@"asset"]];
        record[@"asset"] = [[CKAsset alloc] initWithFileURL:file];
        CKShare *share = [[CKShare alloc] initWithRootRecord:record];
        share[CKShareTitleKey] = @"shared";
        CKRecordID *gone = [[CKRecordID alloc] initWithRecordName:@"deleted"];

        NSError *error = nil;
        NSArray *records = nil, *recordIDs = nil;
        NSData *data = serialize(@[record, share], @[gone], NO, &error);
        CHECK(data.length > 0 && error == nil);
        CHECK(deserialize(data, NO, &records, &recordIDs) == nil);
        CHECK(records.count == 2 && recordIDs.count == 1);
        CKRecord *restored = records.firstObject;
        CHECK([restored.recordType isEqualToString:@"Note"] && [restored.recordID isEqual:record.recordID]);
        CHECK([restored[@"title"] isEqual:@"hello"] && [restored[@"count"] isEqual:@42]);
        CHECK([restored[@"date"] isEqual:record[@"date"]]);
        CLLocation *location = (CLLocation *)restored[@"location"];
        CHECK(location.coordinate.latitude == 45.5 && location.coordinate.longitude == -73.5);
        CHECK([restored[@"reference"] isEqual:record[@"reference"]]);
        CHECK([((CKAsset *)restored[@"asset"]).fileURL isEqual:file]);
        CKShare *restoredShare = records.lastObject;
        CHECK([restoredShare isKindOfClass:[CKShare class]] && [restoredShare.recordID isEqual:share.recordID]);
        CHECK([restoredShare[CKShareTitleKey] isEqual:@"shared"] && restoredShare.participants.count == 1);
        CHECK([recordIDs.firstObject isEqual:gone]);
        NSData *whole = data;

        data = serialize(nil, nil, NO, &error);
        CHECK(data.length > 0 && error == nil);
        CHECK(deserialize(data, NO, &records, &recordIDs) == nil);
        CHECK(records != nil && records.count == 0 && recordIDs != nil && recordIDs.count == 0);

        NSData *garbage = [@"not an archive" dataUsingEncoding:NSUTF8StringEncoding];
        NSData *truncated = [whole subdataWithRange:NSMakeRange(0, whole.length / 2)];
        NSMutableArray<NSData *> *invalid = [@[garbage, [NSData data], truncated] mutableCopy];
        // Valid archives with something else at the root.
        for (id root in @[ @"text", @{}, @[], @[ @[], @"ids" ], @[ @[ @"record" ], @[] ], @[ @[], @[ record ] ] ])
            [invalid addObject:[NSKeyedArchiver archivedDataWithRootObject:root requiringSecureCoding:YES error:NULL]];
        for (NSData *bad in invalid) {
            CHECK(isCKError(deserialize(bad, NO, &records, &recordIDs), CKErrorInvalidArguments));
            CHECK(records == nil && recordIDs == nil);
        }

        CHECK(serialize(@[record], nil, YES, &error) == nil);
        CHECK(isCKError(error, CKErrorOperationCancelled));
        CHECK(isCKError(deserialize(garbage, YES, &records, &recordIDs), CKErrorOperationCancelled));

        if (failures == 0)
            printf("PASS\n");
    }
    return failures;
}
