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

#import <CloudKit/CKMergeableRecordValue.h>
#import "CKSecureDecoding.h"

static NSString * const CKDeltasToSaveKey = @"deltasToSave";
static NSString * const CKUnmergedDeltasKey = @"unmergedDeltas";

static NSMutableArray<CKMergeableDelta *> *CKDecodeDeltaArray(NSCoder *coder, NSString *key, BOOL *failed)
{
    NSSet<Class> *classes = [NSSet setWithObjects:[NSArray class], [CKMergeableDelta class], nil];
    id decoded = [coder decodeObjectOfClasses:classes forKey:key];
    if (decoded == nil) {
        if (coder.error != nil) {
            *failed = YES;
            return nil;
        }
        return [[NSMutableArray alloc] init];
    }
    if (![decoded isKindOfClass:[NSArray class]]) {
        CKFailDecoding(coder, key);
        *failed = YES;
        return nil;
    }
    NSMutableArray<CKMergeableDelta *> *result = [NSMutableArray arrayWithCapacity:[(NSArray *)decoded count]];
    for (id item in (NSArray *)decoded) {
        if (![item isKindOfClass:[CKMergeableDelta class]]) {
            CKFailDecoding(coder, key);
            *failed = YES;
            return nil;
        }
        [result addObject:item];
    }
    return result;
}

@implementation CKMergeableRecordValue

+ (BOOL)supportsSecureCoding
{
    return YES;
}

- (instancetype)init
{
    self = [super init];
    if (self) {
        _deltasToSave = [[NSMutableArray alloc] init];
        _unmergedDeltas = [[NSMutableArray alloc] init];
    }
    return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    BOOL failed = NO;
    NSMutableArray<CKMergeableDelta *> *toSave = CKDecodeDeltaArray(coder, CKDeltasToSaveKey, &failed);
    NSMutableArray<CKMergeableDelta *> *unmerged = CKDecodeDeltaArray(coder, CKUnmergedDeltasKey, &failed);
    if (failed || coder.error != nil)
        return nil;
    self = [super init];
    if (self) {
        _deltasToSave = toSave;
        _unmergedDeltas = unmerged;
    }
    return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
    @synchronized (self) {
        [coder encodeObject:[[NSArray alloc] initWithArray:_deltasToSave copyItems:YES] forKey:CKDeltasToSaveKey];
        [coder encodeObject:[[NSArray alloc] initWithArray:_unmergedDeltas copyItems:YES] forKey:CKUnmergedDeltasKey];
    }
}

- (NSArray<CKMergeableDelta *> *)deltasToSave
{
    @synchronized (self) {
        return [[NSArray alloc] initWithArray:_deltasToSave copyItems:YES];
    }
}

- (NSArray<CKMergeableDelta *> *)unmergedDeltas
{
    @synchronized (self) {
        return [[NSArray alloc] initWithArray:_unmergedDeltas copyItems:YES];
    }
}

- (void)addDeltaToSave:(CKMergeableDelta *)delta
{
    if (!delta)
        return;
    @synchronized (self) {
        [_deltasToSave addObject:[delta copy]];
    }
}

- (void)addUnmergedDelta:(CKMergeableDelta *)delta
{
    if (!delta)
        return;
    @synchronized (self) {
        [_unmergedDeltas addObject:[delta copy]];
    }
}

- (void)removeUnmergedDeltas:(NSArray<CKMergeableDelta *> *)deltas
{
    if (deltas.count == 0)
        return;
    @synchronized (self) {
        for (CKMergeableDelta *delta in deltas) {
            NSUInteger idx = [_unmergedDeltas indexOfObject:delta];
            if (idx != NSNotFound) {
                [_unmergedDeltas removeObjectAtIndex:idx];
            }
        }
    }
}

- (id)copyWithZone:(NSZone *)zone
{
    CKMergeableRecordValue *copy = [[[self class] allocWithZone:zone] init];
    @synchronized (self) {
        for (CKMergeableDelta *delta in _deltasToSave) {
            [copy->_deltasToSave addObject:[delta copyWithZone:zone]];
        }
        for (CKMergeableDelta *delta in _unmergedDeltas) {
            [copy->_unmergedDeltas addObject:[delta copyWithZone:zone]];
        }
    }
    return copy;
}

- (BOOL)isEqual:(id)object
{
    if (self == object)
        return YES;
    if (![object isKindOfClass:[CKMergeableRecordValue class]])
        return NO;
    CKMergeableRecordValue *other = (CKMergeableRecordValue *)object;
    NSArray<CKMergeableDelta *> *myToSave = [self deltasToSave];
    NSArray<CKMergeableDelta *> *myUnmerged = [self unmergedDeltas];
    NSArray<CKMergeableDelta *> *otherToSave = [other deltasToSave];
    NSArray<CKMergeableDelta *> *otherUnmerged = [other unmergedDeltas];
    return [myToSave isEqualToArray:otherToSave] && [myUnmerged isEqualToArray:otherUnmerged];
}

- (NSUInteger)hash
{
    return [[self deltasToSave] hash] ^ [[self unmergedDeltas] hash];
}

@end
