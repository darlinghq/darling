/*
 This file is part of Darling.

 Copyright (C) 2026 Darling developers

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

#ifndef _MKStandardMapConfiguration_H_
#define _MKStandardMapConfiguration_H_

#import <MapKit/MKMapConfiguration.h>
#import <MapKit/MKPointOfInterestFilter.h>

@class MKStandardMapConfiguration;

// Numbers: macOS SDK, MapKit/MKStandardMapConfiguration.h.
typedef NS_ENUM(NSInteger, MKStandardMapEmphasisStyle) {
    MKStandardMapEmphasisStyleDefault = 0,
    MKStandardMapEmphasisStyleMuted,
} NS_SWIFT_NAME(MKStandardMapConfiguration.EmphasisStyle);

NS_ASSUME_NONNULL_BEGIN

@interface MKStandardMapConfiguration : MKMapConfiguration
{
@private
    MKStandardMapEmphasisStyle _emphasisStyle;
    MKPointOfInterestFilter *_pointOfInterestFilter;
    BOOL _showsTraffic;
}

- (instancetype)init NS_DESIGNATED_INITIALIZER;
- (nullable instancetype)initWithCoder:(NSCoder *)coder NS_DESIGNATED_INITIALIZER;
- (instancetype)initWithElevationStyle:(MKMapElevationStyle)elevationStyle;
- (instancetype)initWithEmphasisStyle:(MKStandardMapEmphasisStyle)emphasisStyle;
- (instancetype)initWithElevationStyle:(MKMapElevationStyle)elevationStyle emphasisStyle:(MKStandardMapEmphasisStyle)emphasisStyle;

@property (nonatomic) MKStandardMapEmphasisStyle emphasisStyle;
@property (nonatomic, copy, nullable) MKPointOfInterestFilter *pointOfInterestFilter;
@property (nonatomic) BOOL showsTraffic;

@end

NS_ASSUME_NONNULL_END

#endif
