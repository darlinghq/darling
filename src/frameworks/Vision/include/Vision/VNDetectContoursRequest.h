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

#import <Vision/VNImageBasedRequest.h>
#import <Vision/VNObservation.h>
#import <Vision/VNRequestRevisionProviding.h>
#import <Vision/VNDetectedObjectObservation.h>
#import <CoreGraphics/CGPath.h>
#import <simd/simd.h>

NS_ASSUME_NONNULL_BEGIN

@class VNContour, VNContoursObservation;

// Finds the outlines of shapes in an image. The documented defaults: a contrast adjustment of 2, a pivot of 0.5,
// dark objects on a light background, and images reduced to at most 512 pixels on a side.
@interface VNDetectContoursRequest : VNImageBasedRequest {
    float _contrastAdjustment;
    NSNumber *_contrastPivot;
    BOOL _detectsDarkOnLight;
    NSUInteger _maximumImageDimension;
}

@property (readwrite, nonatomic, assign) float contrastAdjustment;
@property (readwrite, nonatomic, nullable, copy) NSNumber *contrastPivot;
@property (readwrite, nonatomic, assign) BOOL detectsDarkOnLight;
@property (readwrite, nonatomic, assign) NSUInteger maximumImageDimension;
@property (readonly, copy, nullable) NSArray<VNContoursObservation *> *results;

@end

// The contours a contour request found, as a tree.
@interface VNContoursObservation : VNObservation {
    NSArray<VNContour *> *_topLevelContours;
}

@property (readonly, nonatomic, assign) NSInteger contourCount;
@property (readonly, nonatomic, assign) NSInteger topLevelContourCount;
@property (readonly, nonatomic, copy) NSArray<VNContour *> *topLevelContours;
@property (readonly, nonatomic) CGPathRef normalizedPath;

- (nullable VNContour *)contourAtIndex:(NSInteger)contourIndex error:(NSError **)error;
- (nullable VNContour *)contourAtIndexPath:(NSIndexPath *)indexPath error:(NSError **)error;

@end

// One contour: its points in normalized coordinates and the contours inside it.
@interface VNContour : NSObject <NSCopying, VNRequestRevisionProviding> {
    NSIndexPath *_indexPath;
    NSArray<VNContour *> *_childContours;
    NSData *_points;
}

@property (readonly, nonatomic, strong) NSIndexPath *indexPath;
@property (readonly, nonatomic, assign) NSInteger childContourCount;
@property (readonly, nonatomic, copy) NSArray<VNContour *> *childContours;
@property (readonly, nonatomic, assign) NSInteger pointCount;
@property (readonly, nonatomic, assign) const simd_float2 *normalizedPoints NS_RETURNS_INNER_POINTER NS_REFINED_FOR_SWIFT;
@property (readonly, nonatomic) CGPathRef normalizedPath;
@property (readonly, nonatomic, assign) float aspectRatio;

- (nullable VNContour *)childContourAtIndex:(NSUInteger)childContourIndex error:(NSError **)error;
- (nullable VNContour *)polygonApproximationWithEpsilon:(float)epsilon error:(NSError **)error;

@end

// A person a human rectangles request found.
@interface VNHumanObservation : VNDetectedObjectObservation {
    BOOL _upperBodyOnly;
}

@property (readonly, nonatomic, assign) BOOL upperBodyOnly;

@end

NS_ASSUME_NONNULL_END
