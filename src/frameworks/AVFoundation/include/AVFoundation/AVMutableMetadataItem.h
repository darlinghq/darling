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

#import <AVFoundation/AVMetadataItem.h>

NS_ASSUME_NONNULL_BEGIN

@interface AVMutableMetadataItem : AVMetadataItem

+ (AVMutableMetadataItem *)metadataItem;

@property (nonatomic, readwrite, copy, nullable) NSString *identifier;
@property (nonatomic, readwrite, copy, nullable) AVMetadataKeySpace keySpace;
@property (nonatomic, readwrite, copy, nullable) id<NSObject, NSCopying> key;
@property (nonatomic, readwrite, copy, nullable) id<NSObject, NSCopying> value;
@property (nonatomic, readwrite, copy, nullable) NSString *dataType;

@end

NS_ASSUME_NONNULL_END
