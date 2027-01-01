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

#import <Foundation/Foundation.h>
#import <CloudKit/CKRecordValue.h>
#import <CloudKit/CKMergeableDelta.h>

NS_ASSUME_NONNULL_BEGIN

// A CKRecord field value holding pending and unmerged deltas for mergeable CRDT values.
// Class name read from CloudKitCode imported symbols; internal storage and helpers are GUESS.
@interface CKMergeableRecordValue : NSObject <CKRecordValue, NSSecureCoding, NSCopying>
{
@private
    NSMutableArray<CKMergeableDelta *> *_deltasToSave;
    NSMutableArray<CKMergeableDelta *> *_unmergedDeltas;
}

@property (nonatomic, readonly, copy) NSArray<CKMergeableDelta *> *deltasToSave;
@property (nonatomic, readonly, copy) NSArray<CKMergeableDelta *> *unmergedDeltas;

- (instancetype)init;
- (void)addDeltaToSave:(CKMergeableDelta *)delta;
- (void)addUnmergedDelta:(CKMergeableDelta *)delta;
- (void)removeUnmergedDeltas:(NSArray<CKMergeableDelta *> *)deltas;

@end

NS_ASSUME_NONNULL_END
