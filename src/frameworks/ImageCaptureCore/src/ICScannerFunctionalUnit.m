/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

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

#import "ICScannerPrivate.h"
#import <darling-stub-forwarding.h>
#include <math.h>

@implementation ICScannerFunctionalUnit

@synthesize type = _type;
@synthesize measurementUnit = _measurementUnit;
@synthesize pixelDataType = _pixelDataType;
@synthesize bitDepth = _bitDepth;
@synthesize resolution = _resolution;
@synthesize overviewResolution = _overviewResolution;
@synthesize usesThresholdForBlackAndWhiteScanning = _usesThreshold;
@synthesize thresholdForBlackAndWhiteScanning = _threshold;
@synthesize scanInProgress = _scanInProgress;
@synthesize overviewScanInProgress = _overviewScanInProgress;
@synthesize scanProgressPercentDone = _progress;
@synthesize overviewImage = _overviewImage;
@synthesize vendorFeatures = _vendorFeatures;

+ (instancetype)unitWithDescription:(ICScannerUnitDescription *)description
{
    Class class = [ICScannerFunctionalUnitFlatbed class];
    switch (description->type) {
        case ICScannerFunctionalUnitTypePositiveTransparency:
            class = [ICScannerFunctionalUnitPositiveTransparency class];
            break;
        case ICScannerFunctionalUnitTypeNegativeTransparency:
            class = [ICScannerFunctionalUnitNegativeTransparency class];
            break;
        case ICScannerFunctionalUnitTypeDocumentFeeder:
            class = [ICScannerFunctionalUnitDocumentFeeder class];
            break;
        default:
            break;
    }
    ICScannerFunctionalUnit *unit = [[[class alloc] init] autorelease];
    unit->_description = [description retain];
    unit->_type = (ICScannerFunctionalUnitType)description->type;
    unit->_measurementUnit = ICScannerMeasurementUnitInches;
    unit->_pixelDataType = (ICScannerPixelDataType)description->pixelDataType;
    unit->_bitDepth = description->pixelDataType == ICScannerBackendPixelBW
        ? ICScannerBitDepth1Bit : ICScannerBitDepth8Bits;
    unit->_resolution = description->resolution;
    NSUInteger low = [description->resolutions indexGreaterThanOrEqualToIndex:50];
    unit->_overviewResolution = low != NSNotFound ? low : [description->resolutions lastIndex];
    unit->_threshold = 128;

    NSMutableArray *features = [NSMutableArray array];
    if (description->brightness) {
        [features addObject:[[[ICScannerFeatureRange alloc] initWithName:@"brightness" title:@"Brightness"
            range:description->brightness] autorelease]];
    }
    if (description->contrast) {
        [features addObject:[[[ICScannerFeatureRange alloc] initWithName:@"contrast" title:@"Contrast"
            range:description->contrast] autorelease]];
    }
    unit->_vendorFeatures = [features copy];
    return unit;
}

- (void)dealloc
{
    [_description release];
    [_vendorFeatures release];
    CGImageRelease(_overviewImage);
    [super dealloc];
}

#pragma mark Lengths

- (double)unitsPerInch
{
    switch (_measurementUnit) {
        case ICScannerMeasurementUnitCentimeters:
            return 2.54;
        case ICScannerMeasurementUnitPicas:
            return 6;
        case ICScannerMeasurementUnitPoints:
            return 72;
        case ICScannerMeasurementUnitTwips:
            return 1440;
        case ICScannerMeasurementUnitPixels:
            return _resolution;
        default:
            return 1;
    }
}

- (NSIndexSet *)supportedMeasurementUnits
{
    return [NSIndexSet indexSetWithIndexesInRange:NSMakeRange(0, ICScannerMeasurementUnitPixels + 1)];
}

- (NSSize)physicalSize
{
    double scale = [self unitsPerInch];
    return NSMakeSize(_description->width * scale, _description->height * scale);
}

// Kept in inches, so that a change of the measurement unit keeps the area.
- (NSRect)scanArea
{
    double scale = [self unitsPerInch];
    return NSMakeRect(_scanArea.origin.x * scale, _scanArea.origin.y * scale,
        _scanArea.size.width * scale, _scanArea.size.height * scale);
}

- (void)setScanArea:(NSRect)area
{
    double scale = [self unitsPerInch];
    _scanArea = NSMakeRect(area.origin.x / scale, area.origin.y / scale,
        area.size.width / scale, area.size.height / scale);
}

#pragma mark Resolution

- (NSIndexSet *)supportedResolutions
{
    return _description->resolutions;
}

- (NSIndexSet *)preferredResolutions
{
    static const NSUInteger usual[] = { 75, 100, 150, 200, 300, 600, 1200, 2400 };
    NSMutableIndexSet *set = [NSMutableIndexSet indexSet];
    for (size_t i = 0; i < sizeof(usual) / sizeof(usual[0]); i++) {
        if ([_description->resolutions containsIndex:usual[i]]) {
            [set addIndex:usual[i]];
        }
    }
    return [set count] ? set : _description->resolutions;
}

- (NSUInteger)closestResolution:(NSUInteger)wanted
{
    NSIndexSet *set = _description->resolutions;
    NSUInteger above = [set indexGreaterThanOrEqualToIndex:wanted];
    NSUInteger below = [set indexLessThanOrEqualToIndex:wanted];
    if (above == NSNotFound) {
        return below;
    }
    return below == NSNotFound || above - wanted < wanted - below ? above : below;
}

- (void)setResolution:(NSUInteger)resolution
{
    _resolution = [self closestResolution:resolution];
}

- (void)setOverviewResolution:(NSUInteger)resolution
{
    _overviewResolution = [self closestResolution:resolution];
}

- (NSUInteger)nativeXResolution
{
    return [_description->resolutions lastIndex];
}

- (NSUInteger)nativeYResolution
{
    return [_description->resolutions lastIndex];
}

- (NSUInteger)scaleFactor
{
    return 100;
}

- (void)setScaleFactor:(NSUInteger)factor
{
}

- (NSIndexSet *)supportedScaleFactors
{
    return [NSIndexSet indexSetWithIndex:100];
}

- (NSIndexSet *)preferredScaleFactors
{
    return [NSIndexSet indexSetWithIndex:100];
}

#pragma mark Color

- (NSString *)modeFor:(ICScannerPixelDataType)type
{
    switch (type) {
        case ICScannerPixelDataTypeBW:
            return _description->lineartMode;
        case ICScannerPixelDataTypeGray:
            return _description->grayMode;
        case ICScannerPixelDataTypeRGB:
            return _description->colorMode;
        default:
            return nil;
    }
}

// A type the device cannot scan is ignored.
- (void)setPixelDataType:(ICScannerPixelDataType)type
{
    if ([self modeFor:type]) {
        _pixelDataType = type;
    }
}

- (NSIndexSet *)supportedBitDepths
{
    NSMutableIndexSet *set = [NSMutableIndexSet indexSet];
    if (_description->lineartMode) {
        [set addIndex:ICScannerBitDepth1Bit];
    }
    if (_description->grayMode || _description->colorMode || ![set count]) {
        [set addIndex:ICScannerBitDepth8Bits];
    }
    return set;
}

- (void)setBitDepth:(ICScannerBitDepth)depth
{
    if ([[self supportedBitDepths] containsIndex:depth]) {
        _bitDepth = depth;
    }
}

- (BOOL)acceptsThresholdForBlackAndWhiteScanning
{
    return _description->threshold != nil;
}

- (UInt8)defaultThresholdForBlackAndWhiteScanning
{
    return 128;
}

#pragma mark State

- (ICScannerFunctionalUnitState)state
{
    if (_overviewScanInProgress) {
        return ICScannerFunctionalUnitStateOverviewScanInProgress;
    }
    return _scanInProgress ? ICScannerFunctionalUnitStateScanInProgress : ICScannerFunctionalUnitStateReady;
}

- (BOOL)canPerformOverviewScan
{
    return _type != ICScannerFunctionalUnitTypeDocumentFeeder;
}

- (NSArray *)templates
{
    return @[];
}

- (void)setScanning:(BOOL)scanning overview:(BOOL)overview
{
    if (overview) {
        _overviewScanInProgress = scanning;
    } else {
        _scanInProgress = scanning;
    }
    if (scanning) {
        _progress = 0;
    }
}

- (void)setProgress:(CGFloat)percent
{
    _progress = percent;
}

- (void)setOverviewImage:(CGImageRef)image
{
    CGImageRetain(image);
    CGImageRelease(_overviewImage);
    _overviewImage = image;
}

// `settings` borrows the strings of the description.
- (void)getSettings:(ICScanSettings *)settings overview:(BOOL)overview
{
    settings->source = _description->source;
    settings->mode = [self modeFor:_pixelDataType];
    settings->depth = _pixelDataType == ICScannerPixelDataTypeBW ? 1 : 8;
    settings->resolution = overview ? _overviewResolution : _resolution;

    NSRect whole = NSMakeRect(0, 0, _description->width, _description->height);
    NSRect area = overview || NSIsEmptyRect(_scanArea) ? whole : NSIntersectionRect(_scanArea, whole);
    if (NSIsEmptyRect(area)) {
        area = whole;
    }
    settings->left = area.origin.x;
    settings->top = area.origin.y;
    settings->width = area.size.width;
    settings->height = area.size.height;

    settings->brightness = settings->contrast = settings->threshold = NAN;
    for (ICScannerFeatureRange *feature in _vendorFeatures) {
        if ([[feature internalName] isEqualToString:@"brightness"]) {
            settings->brightness = [feature currentValue];
        } else {
            settings->contrast = [feature currentValue];
        }
    }
    ICScannerRange *threshold = _description->threshold;
    if (threshold && _usesThreshold && _pixelDataType == ICScannerPixelDataTypeBW) {
        settings->threshold = threshold->minimum
            + _threshold / 255.0 * (threshold->maximum - threshold->minimum);
    }
}

// Members of the public class that are not implemented answer through the placeholder forwarding.
- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

@end
