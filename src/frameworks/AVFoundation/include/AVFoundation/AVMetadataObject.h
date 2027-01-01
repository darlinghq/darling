/*
 This file is part of Darling.

 Copyright (C) 2017 Lubos Dolezel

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
#import <CoreGraphics/CGGeometry.h>
#import <CoreMedia/CMTime.h>

NS_ASSUME_NONNULL_BEGIN

typedef NSString * AVMetadataObjectType NS_TYPED_ENUM NS_SWIFT_NAME(AVMetadataObject.ObjectType);

extern AVMetadataObjectType const AVMetadataObjectTypeAztecCode API_AVAILABLE(macos(10.15));
extern AVMetadataObjectType const AVMetadataObjectTypeCatBody API_AVAILABLE(macos(10.15));
extern AVMetadataObjectType const AVMetadataObjectTypeCatHead API_AVAILABLE(macos(26.0));
extern AVMetadataObjectType const AVMetadataObjectTypeCodabarCode API_AVAILABLE(macos(12.3));
extern AVMetadataObjectType const AVMetadataObjectTypeCode128Code API_AVAILABLE(macos(10.15));
extern AVMetadataObjectType const AVMetadataObjectTypeCode39Code API_AVAILABLE(macos(10.15));
extern AVMetadataObjectType const AVMetadataObjectTypeCode39Mod43Code API_AVAILABLE(macos(10.15));
extern AVMetadataObjectType const AVMetadataObjectTypeCode93Code API_AVAILABLE(macos(10.15));
extern AVMetadataObjectType const AVMetadataObjectTypeDataMatrixCode API_AVAILABLE(macos(10.15));
extern AVMetadataObjectType const AVMetadataObjectTypeDogBody API_AVAILABLE(macos(10.15));
extern AVMetadataObjectType const AVMetadataObjectTypeDogHead API_AVAILABLE(macos(26.0));
extern AVMetadataObjectType const AVMetadataObjectTypeEAN13Code API_AVAILABLE(macos(10.15));
extern AVMetadataObjectType const AVMetadataObjectTypeEAN8Code API_AVAILABLE(macos(10.15));
extern AVMetadataObjectType const AVMetadataObjectTypeFace API_AVAILABLE(macos(10.10));
extern AVMetadataObjectType const AVMetadataObjectTypeGS1DataBarCode API_AVAILABLE(macos(12.3));
extern AVMetadataObjectType const AVMetadataObjectTypeGS1DataBarExpandedCode API_AVAILABLE(macos(12.3));
extern AVMetadataObjectType const AVMetadataObjectTypeGS1DataBarLimitedCode API_AVAILABLE(macos(12.3));
extern AVMetadataObjectType const AVMetadataObjectTypeHumanBody API_AVAILABLE(macos(10.15));
extern AVMetadataObjectType const AVMetadataObjectTypeHumanFullBody API_AVAILABLE(macos(14.0));
extern AVMetadataObjectType const AVMetadataObjectTypeITF14Code API_AVAILABLE(macos(10.15));
extern AVMetadataObjectType const AVMetadataObjectTypeInterleaved2of5Code API_AVAILABLE(macos(10.15));
extern AVMetadataObjectType const AVMetadataObjectTypeMicroPDF417Code API_AVAILABLE(macos(12.3));
extern AVMetadataObjectType const AVMetadataObjectTypeMicroQRCode API_AVAILABLE(macos(12.3));
extern AVMetadataObjectType const AVMetadataObjectTypePDF417Code API_AVAILABLE(macos(10.15));
extern AVMetadataObjectType const AVMetadataObjectTypeQRCode API_AVAILABLE(macos(10.15));
extern AVMetadataObjectType const AVMetadataObjectTypeSalientObject API_AVAILABLE(macos(10.15));
extern AVMetadataObjectType const AVMetadataObjectTypeUPCECode API_AVAILABLE(macos(10.15));

@interface AVMetadataObject : NSObject <NSCopying> {
@private
    CMTime _time;
    CMTime _duration;
    CGRect _bounds;
    AVMetadataObjectType _type;
}

@property (readonly) CMTime time;
@property (readonly) CMTime duration;
@property (readonly) CGRect bounds;
@property (readonly) AVMetadataObjectType type;

@end

// Darling recognizes nothing in captured video, so no metadata object is ever made.
API_AVAILABLE(macos(10.15))
@interface AVMetadataBodyObject : AVMetadataObject {
@private
    NSInteger _bodyID;
}

@property (readonly) NSInteger bodyID;

@end

API_AVAILABLE(macos(10.15))
@interface AVMetadataHumanBodyObject : AVMetadataBodyObject
@end

API_AVAILABLE(macos(14.0))
@interface AVMetadataHumanFullBodyObject : AVMetadataBodyObject
@end

API_AVAILABLE(macos(10.15))
@interface AVMetadataCatBodyObject : AVMetadataBodyObject
@end

API_AVAILABLE(macos(10.15))
@interface AVMetadataDogBodyObject : AVMetadataBodyObject
@end

API_AVAILABLE(macos(10.15))
@interface AVMetadataSalientObject : AVMetadataObject {
@private
    NSInteger _objectID;
}

@property (readonly) NSInteger objectID;

@end

NS_ASSUME_NONNULL_END
