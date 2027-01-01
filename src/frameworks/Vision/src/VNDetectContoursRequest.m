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

#import <Vision/VNDetectContoursRequest.h>
#import <Vision/VNError.h>

// Darling has no Vision models, so a contour request fails when it is performed (see VNImageRequestHandler) and
// no observation or contour is ever made. The classes exist for the documented defaults and for programs that
// refer to them.

@implementation VNDetectContoursRequest

- (instancetype)initWithCompletionHandler:(VNRequestCompletionHandler)completionHandler
{
    if (!(self = [super initWithCompletionHandler: completionHandler]))
        return nil;
    _contrastAdjustment = 2.0f;
    _contrastPivot = [@0.5 retain];
    _detectsDarkOnLight = YES;
    _maximumImageDimension = 512;
    return self;
}

- (void)dealloc
{
    [_contrastPivot release];
    [super dealloc];
}

@synthesize contrastAdjustment = _contrastAdjustment;
@synthesize detectsDarkOnLight = _detectsDarkOnLight;
@synthesize maximumImageDimension = _maximumImageDimension;

- (NSNumber *)contrastPivot
{
    return _contrastPivot;
}

- (void)setContrastPivot:(NSNumber *)pivot
{
    pivot = [pivot copy];
    [_contrastPivot release];
    _contrastPivot = pivot;
}

- (id)copyWithZone:(NSZone *)zone
{
    VNDetectContoursRequest *copy = [super copyWithZone: zone];
    copy->_contrastAdjustment = _contrastAdjustment;
    copy->_contrastPivot = [_contrastPivot copy];
    copy->_detectsDarkOnLight = _detectsDarkOnLight;
    copy->_maximumImageDimension = _maximumImageDimension;
    return copy;
}

@end

static NSError *invalidContourIndex(void)
{
    return [NSError errorWithDomain: VNErrorDomain code: VNErrorInvalidArgument userInfo: nil];
}

@implementation VNContoursObservation

- (void)dealloc
{
    [_topLevelContours release];
    [super dealloc];
}

- (NSArray<VNContour *> *)topLevelContours
{
    return _topLevelContours ?: @[];
}

- (NSInteger)topLevelContourCount
{
    return [self.topLevelContours count];
}

- (NSInteger)contourCount
{
    return 0;
}

- (CGPathRef)normalizedPath
{
    return NULL;
}

- (VNContour *)contourAtIndex:(NSInteger)contourIndex error:(NSError **)error
{
    if (error)
        *error = invalidContourIndex();
    return nil;
}

- (VNContour *)contourAtIndexPath:(NSIndexPath *)indexPath error:(NSError **)error
{
    if (error)
        *error = invalidContourIndex();
    return nil;
}

@end

@implementation VNContour

- (void)dealloc
{
    [_indexPath release];
    [_childContours release];
    [_points release];
    [super dealloc];
}

- (id)copyWithZone:(NSZone *)zone
{
    return [self retain];
}

- (NSUInteger)requestRevision
{
    return 1;
}

- (NSIndexPath *)indexPath
{
    return _indexPath;
}

- (NSArray<VNContour *> *)childContours
{
    return _childContours ?: @[];
}

- (NSInteger)childContourCount
{
    return [self.childContours count];
}

- (NSInteger)pointCount
{
    return [_points length] / sizeof(simd_float2);
}

- (const simd_float2 *)normalizedPoints
{
    return [_points bytes];
}

- (CGPathRef)normalizedPath
{
    return NULL;
}

- (float)aspectRatio
{
    return 1.0f;
}

- (VNContour *)childContourAtIndex:(NSUInteger)childContourIndex error:(NSError **)error
{
    if (childContourIndex < [self.childContours count])
        return [self.childContours objectAtIndex: childContourIndex];
    if (error)
        *error = invalidContourIndex();
    return nil;
}

- (VNContour *)polygonApproximationWithEpsilon:(float)epsilon error:(NSError **)error
{
    if (error)
        *error = [NSError errorWithDomain: VNErrorDomain code: VNErrorNotImplemented userInfo: nil];
    return nil;
}

@end

@implementation VNHumanObservation

- (BOOL)upperBodyOnly
{
    return _upperBodyOnly;
}

@end
