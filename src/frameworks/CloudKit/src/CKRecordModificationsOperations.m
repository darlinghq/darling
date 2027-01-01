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

#import "CKInternal.h"

// Our own format (a keyed archive of the records and the record IDs), not the one Apple's CloudKit writes.

@implementation CKSerializeRecordModificationsOperation

@synthesize recordsToSave = _recordsToSave;
@synthesize recordIDsToDelete = _recordIDsToDelete;
@synthesize serializedModifications = _serializedModifications;
@synthesize serializeCompletionBlock = _serializeCompletionBlock;

- (instancetype)initWithRecordsToSave:(NSArray<CKRecord *> *)records recordIDsToDelete:(NSArray<CKRecordID *> *)recordIDs
{
    if ((self = [self init])) {
        _recordsToSave = [records copy];
        _recordIDsToDelete = [recordIDs copy];
    }
    return self;
}

- (BOOL)_needsAccount
{
    return NO;
}

- (void)_performWithError:(NSError *)error
{
    NSData *data = nil;
    if (error == nil && self.isCancelled)
        error = CKCancelledError();
    if (error == nil) {
        NSError *cause = nil;
        data = [NSKeyedArchiver archivedDataWithRootObject:@[_recordsToSave ?: @[], _recordIDsToDelete ?: @[]]
                                     requiringSecureCoding:YES error:&cause];
        if (data == nil)
            error = CKInvalidArgumentsError(@"The record modifications could not be serialized", cause);
    }
    self.serializedModifications = data;
    if (_serializeCompletionBlock)
        _serializeCompletionBlock(data, error);
}
@end

static BOOL CKAllOfClass(id array, Class expected)
{
    if (![array isKindOfClass:[NSArray class]])
        return NO;
    for (id element in array) {
        if (![element isKindOfClass:expected])
            return NO;
    }
    return YES;
}

@implementation CKDeserializeRecordModificationsOperation

@synthesize serializedModifications = _serializedModifications;
@synthesize recordsToSave = _recordsToSave;
@synthesize recordIDsToDelete = _recordIDsToDelete;
@synthesize deserializeCompletionBlock = _deserializeCompletionBlock;

- (instancetype)initWithSerializedModifications:(NSData *)serializedModifications
{
    if ((self = [self init]))
        _serializedModifications = [serializedModifications copy];
    return self;
}

- (BOOL)_needsAccount
{
    return NO;
}

- (void)_performWithError:(NSError *)error
{
    NSArray *records = nil;
    NSArray *recordIDs = nil;
    if (error == nil && self.isCancelled)
        error = CKCancelledError();
    if (error == nil) {
        NSError *cause = nil;
        NSSet *classes = [NSSet setWithObjects:[NSArray class], [CKRecord class], [CKRecordID class], nil];
        id root = [NSKeyedUnarchiver unarchivedObjectOfClasses:classes fromData:_serializedModifications error:&cause];
        if ([root isKindOfClass:[NSArray class]] && [root count] == 2
            && CKAllOfClass(root[0], [CKRecord class]) && CKAllOfClass(root[1], [CKRecordID class])) {
            records = root[0];
            recordIDs = root[1];
        } else {
            error = CKInvalidArgumentsError(@"The serialized record modifications are not valid", cause);
        }
    }
    self.recordsToSave = records;
    self.recordIDsToDelete = recordIDs;
    if (_deserializeCompletionBlock)
        _deserializeCompletionBlock(records, recordIDs, error);
}
@end
