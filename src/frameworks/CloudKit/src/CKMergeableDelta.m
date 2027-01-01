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

#import <CloudKit/CKMergeableDelta.h>
#import "CKSecureDecoding.h"

static NSString * const CKMergeableDeltaDataKey = @"data";
static NSString * const CKMergeableDeltaFileURLKey = @"fileURL";

@implementation CKMergeableDelta

@synthesize data = _data;
@synthesize fileURL = _fileURL;

+ (BOOL)supportsSecureCoding
{
    return YES;
}

- (instancetype)init
{
    return [super init];
}

- (instancetype)initWithData:(NSData *)data
{
    self = [super init];
    if (self) {
        _data = [data copy];
    }
    return self;
}

- (instancetype)initWithFileURL:(NSURL *)fileURL
{
    self = [super init];
    if (self) {
        _fileURL = [fileURL copy];
    }
    return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    BOOL failed = NO;
    NSData *data = CKDecodeObject(coder, [NSData class], CKMergeableDeltaDataKey, &failed);
    NSURL *fileURL = CKDecodeObject(coder, [NSURL class], CKMergeableDeltaFileURLKey, &failed);
    if (failed || coder.error != nil)
        return nil;
    self = [super init];
    if (self) {
        _data = [data copy];
        _fileURL = [fileURL copy];
    }
    return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
    [coder encodeObject:_data forKey:CKMergeableDeltaDataKey];
    [coder encodeObject:_fileURL forKey:CKMergeableDeltaFileURLKey];
}

- (id)copyWithZone:(NSZone *)zone
{
    CKMergeableDelta *copy = [[[self class] allocWithZone:zone] init];
    copy->_data = [_data copyWithZone:zone];
    copy->_fileURL = [_fileURL copyWithZone:zone];
    return copy;
}

- (BOOL)isEqual:(id)object
{
    if (self == object)
        return YES;
    if (![object isKindOfClass:[CKMergeableDelta class]])
        return NO;
    CKMergeableDelta *other = (CKMergeableDelta *)object;
    BOOL dataEqual = (_data == other->_data) || [_data isEqualToData:other->_data];
    BOOL urlEqual = (_fileURL == other->_fileURL) || [_fileURL isEqual:other->_fileURL];
    return dataEqual && urlEqual;
}

- (NSUInteger)hash
{
    return [_data hash] ^ [_fileURL hash];
}

@end
