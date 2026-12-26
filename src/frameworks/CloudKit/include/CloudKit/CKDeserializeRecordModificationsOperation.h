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

#import <Foundation/Foundation.h>
#import <CloudKit/CKDatabaseOperation.h>
#import <CloudKit/CKRecord.h>
#import <CloudKit/CKRecordID.h>

NS_ASSUME_NONNULL_BEGIN

// Decodes the data of a CKSerializeRecordModificationsOperation, locally.
@interface CKDeserializeRecordModificationsOperation : CKDatabaseOperation {
@private
    NSData *_serializedModifications;
    NSArray<CKRecord *> *_recordsToSave;
    NSArray<CKRecordID *> *_recordIDsToDelete;
    void (^_deserializeCompletionBlock)(NSArray<CKRecord *> * _Nullable recordsToSave, NSArray<CKRecordID *> * _Nullable recordIDsToDelete, NSError * _Nullable error);
}

- (instancetype)initWithSerializedModifications:(nullable NSData *)serializedModifications;

@property (nonatomic, copy, nullable) NSData *serializedModifications;
@property (nonatomic, copy, nullable) NSArray<CKRecord *> *recordsToSave;
@property (nonatomic, copy, nullable) NSArray<CKRecordID *> *recordIDsToDelete;
@property (nonatomic, copy, nullable) void (^deserializeCompletionBlock)(NSArray<CKRecord *> * _Nullable recordsToSave, NSArray<CKRecordID *> * _Nullable recordIDsToDelete, NSError * _Nullable error);
@end

NS_ASSUME_NONNULL_END
