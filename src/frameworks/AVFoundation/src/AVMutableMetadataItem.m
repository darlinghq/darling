/*
 This file is part of Darling.

 Copyright (C) 2017 Lubos Dolezel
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

#import "AVPlaybackPrivate.h"
#import <AVFoundation/AVMutableMetadataItem.h>
#import <AVFoundation/AVMetadataItemInternal.h>

@implementation AVMutableMetadataItem

@dynamic identifier, keySpace, key, value, dataType;

+ (AVMutableMetadataItem *)metadataItem
{
    return [[[self alloc] init] autorelease];
}

- (id)copyWithZone:(NSZone *)zone
{
    return [self _copyWithClass:[AVMetadataItem class] zone:zone];
}

- (void)setIdentifier:(NSString *)identifier
{
    AVMetadataItemInternal *state = [self _internal];
    NSString *copied = [identifier copy];
    [state->identifier release];
    state->identifier = copied;
}

- (void)setKeySpace:(AVMetadataKeySpace)keySpace
{
    AVMetadataItemInternal *state = [self _internal];
    AVMetadataKeySpace copied = [keySpace copy];
    [state->keySpace release];
    state->keySpace = copied;
}

- (void)setKey:(id<NSObject, NSCopying>)key
{
    AVMetadataItemInternal *state = [self _internal];
    id<NSObject, NSCopying> copied = [key copyWithZone:nil];
    [state->key release];
    state->key = copied;
}

- (void)setValue:(id<NSObject, NSCopying>)value
{
    AVMetadataItemInternal *state = [self _internal];
    id<NSObject, NSCopying> copied = [value copyWithZone:nil];
    [state->value release];
    state->value = copied;
    [state->dataValue release];
    state->dataValue = nil;
}

- (void)setDataType:(NSString *)dataType
{
    AVMetadataItemInternal *state = [self _internal];
    NSString *copied = [dataType copy];
    [state->dataType release];
    state->dataType = copied;
}

@end
