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

#import <Photos/PHCloudIdentifier.h>
#import <PhotosUI/PHProjectElement.h>
#import "PHProjectMapElementAnnotation.h"

@implementation PHProjectElement

+ (BOOL)supportsSecureCoding
{
    return YES;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    if ((self = [super init])) {
        _weight = [coder decodeDoubleForKey:@"weight"];
        _placement = NSRectToCGRect([coder decodeRectForKey:@"placement"]);
    }
    return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
    [coder encodeDouble:_weight forKey:@"weight"];
    [coder encodeRect:NSRectFromCGRect(_placement) forKey:@"placement"];
}

@end

@implementation PHProjectAssetElement

+ (BOOL)supportsSecureCoding
{
    return YES;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    if ((self = [super initWithCoder:coder])) {
        _cloudAssetIdentifier = [coder decodeObjectOfClass:PHCloudIdentifier.class forKey:@"cloudAssetIdentifier"];
        _annotation = [coder decodeObjectOfClass:NSString.class forKey:@"annotation"];
        _cropRect = NSRectToCGRect([coder decodeRectForKey:@"cropRect"]);
        _regionsOfInterest = [coder decodeObjectOfClasses:[NSSet setWithObjects:NSArray.class, PHProjectRegionOfInterest.class, nil]
                                                   forKey:@"regionsOfInterest"];
        _horizontallyFlipped = [coder decodeBoolForKey:@"horizontallyFlipped"];
        _verticallyFlipped = [coder decodeBoolForKey:@"verticallyFlipped"];
        // QUIRK: does not decode without this value. Black-box observation (tier 2), macOS 26.7.3,
        // tests/src/photosui_project.m.
        if (_cloudAssetIdentifier == nil)
            return nil;
    }
    return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
    [super encodeWithCoder:coder];
    [coder encodeObject:_cloudAssetIdentifier forKey:@"cloudAssetIdentifier"];
    [coder encodeObject:_annotation forKey:@"annotation"];
    [coder encodeRect:NSRectFromCGRect(_cropRect) forKey:@"cropRect"];
    [coder encodeObject:_regionsOfInterest forKey:@"regionsOfInterest"];
    [coder encodeBool:_horizontallyFlipped forKey:@"horizontallyFlipped"];
    [coder encodeBool:_verticallyFlipped forKey:@"verticallyFlipped"];
}

@end

@implementation PHProjectTextElement

+ (BOOL)supportsSecureCoding
{
    return YES;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    if ((self = [super initWithCoder:coder])) {
        _text = [coder decodeObjectOfClass:NSString.class forKey:@"text"];
        _attributedText = [coder decodeObjectOfClass:NSAttributedString.class forKey:@"attributedText"];
        _textElementType = [coder decodeIntegerForKey:@"textElementType"];
        // QUIRK: does not decode without this value. Black-box observation (tier 2), macOS 26.7.3,
        // tests/src/photosui_project.m.
        if (_text == nil)
            return nil;
    }
    return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
    [super encodeWithCoder:coder];
    [coder encodeObject:_text forKey:@"text"];
    [coder encodeObject:_attributedText forKey:@"attributedText"];
    [coder encodeInteger:_textElementType forKey:@"textElementType"];
}

@end

@implementation PHProjectJournalEntryElement

+ (BOOL)supportsSecureCoding
{
    return YES;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    if ((self = [super initWithCoder:coder])) {
        _date = [coder decodeObjectOfClass:NSDate.class forKey:@"date"];
        _assetElement = [coder decodeObjectOfClass:PHProjectAssetElement.class forKey:@"assetElement"];
        _textElement = [coder decodeObjectOfClass:PHProjectTextElement.class forKey:@"textElement"];
        // QUIRK: an entry needs its date and an asset or a text, though the asset and the text are each documented as
        // optional. Black-box observation (tier 2), macOS 26.7.3, tests/src/photosui_project.m.
        if (_date == nil || (_assetElement == nil && _textElement == nil))
            return nil;
    }
    return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
    [super encodeWithCoder:coder];
    [coder encodeObject:_date forKey:@"date"];
    [coder encodeObject:_assetElement forKey:@"assetElement"];
    [coder encodeObject:_textElement forKey:@"textElement"];
}

@end

@implementation PHProjectMapElement

+ (BOOL)supportsSecureCoding
{
    return YES;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    if ((self = [super initWithCoder:coder])) {
        _mapType = [coder decodeIntegerForKey:@"mapType"];
        _centerCoordinate.latitude = [coder decodeDoubleForKey:@"centerLatitude"];
        _centerCoordinate.longitude = [coder decodeDoubleForKey:@"centerLongitude"];
        _heading = [coder decodeDoubleForKey:@"heading"];
        _pitch = [coder decodeDoubleForKey:@"pitch"];
        _altitude = [coder decodeDoubleForKey:@"altitude"];
        _annotations = [coder decodeObjectOfClasses:[NSSet setWithObjects:NSArray.class, PHProjectMapElementAnnotation.class, nil]
                                             forKey:@"annotations"];
    }
    return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
    [super encodeWithCoder:coder];
    [coder encodeInteger:_mapType forKey:@"mapType"];
    [coder encodeDouble:_centerCoordinate.latitude forKey:@"centerLatitude"];
    [coder encodeDouble:_centerCoordinate.longitude forKey:@"centerLongitude"];
    [coder encodeDouble:_heading forKey:@"heading"];
    [coder encodeDouble:_pitch forKey:@"pitch"];
    [coder encodeDouble:_altitude forKey:@"altitude"];
    [coder encodeObject:_annotations forKey:@"annotations"];
}

@end

@implementation PHProjectRegionOfInterest

+ (BOOL)supportsSecureCoding
{
    return YES;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    if ((self = [super init])) {
        _rect = NSRectToCGRect([coder decodeRectForKey:@"rect"]);
        _weight = [coder decodeDoubleForKey:@"weight"];
        _quality = [coder decodeDoubleForKey:@"quality"];
        _identifier = [coder decodeObjectOfClass:NSString.class forKey:@"identifier"];
    }
    return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
    [coder encodeRect:NSRectFromCGRect(_rect) forKey:@"rect"];
    [coder encodeDouble:_weight forKey:@"weight"];
    [coder encodeDouble:_quality forKey:@"quality"];
    [coder encodeObject:_identifier forKey:@"identifier"];
}

@end
