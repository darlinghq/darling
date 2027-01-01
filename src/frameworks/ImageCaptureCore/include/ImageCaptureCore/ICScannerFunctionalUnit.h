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

#ifndef _ICScannerFunctionalUnit_H_
#define _ICScannerFunctionalUnit_H_

#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>

@class ICScannerFeature, ICScannerUnitDescription;

typedef NS_ENUM(NSUInteger, ICScannerFunctionalUnitType) {
	ICScannerFunctionalUnitTypeFlatbed = 0,
	ICScannerFunctionalUnitTypePositiveTransparency = 1,
	ICScannerFunctionalUnitTypeNegativeTransparency = 2,
	ICScannerFunctionalUnitTypeDocumentFeeder = 3,
};

typedef NS_ENUM(NSUInteger, ICScannerMeasurementUnit) {
	ICScannerMeasurementUnitInches = 0,
	ICScannerMeasurementUnitCentimeters = 1,
	ICScannerMeasurementUnitPicas = 2,
	ICScannerMeasurementUnitPoints = 3,
	ICScannerMeasurementUnitTwips = 4,
	ICScannerMeasurementUnitPixels = 5,
};

typedef NS_ENUM(NSUInteger, ICScannerBitDepth) {
	ICScannerBitDepth1Bit = 1,
	ICScannerBitDepth8Bits = 8,
	ICScannerBitDepth16Bits = 16,
};

typedef NS_ENUM(NSUInteger, ICScannerPixelDataType) {
	ICScannerPixelDataTypeBW = 0,
	ICScannerPixelDataTypeGray = 1,
	ICScannerPixelDataTypeRGB = 2,
	ICScannerPixelDataTypePalette = 3,
	ICScannerPixelDataTypeCMY = 4,
	ICScannerPixelDataTypeCMYK = 5,
	ICScannerPixelDataTypeYUV = 6,
	ICScannerPixelDataTypeYUVK = 7,
	ICScannerPixelDataTypeCIEXYZ = 8,
};

typedef NS_OPTIONS(NSUInteger, ICScannerFunctionalUnitState) {
	ICScannerFunctionalUnitStateReady = 1 << 0,
	ICScannerFunctionalUnitStateScanInProgress = 1 << 1,
	ICScannerFunctionalUnitStateOverviewScanInProgress = 1 << 2,
};

@interface ICScannerFunctionalUnit : NSObject {
@protected
	ICScannerUnitDescription *_description;
	ICScannerFunctionalUnitType _type;
	ICScannerMeasurementUnit _measurementUnit;
	ICScannerPixelDataType _pixelDataType;
	ICScannerBitDepth _bitDepth;
	NSUInteger _resolution;
	NSUInteger _overviewResolution;
	NSRect _scanArea;
	UInt8 _threshold;
	BOOL _usesThreshold;
	BOOL _scanInProgress;
	BOOL _overviewScanInProgress;
	CGFloat _progress;
	CGImageRef _overviewImage;
	NSArray *_vendorFeatures;
}

@property(readonly) ICScannerFunctionalUnitType type;
@property(readonly) ICScannerFunctionalUnitState state;

// All lengths are in the measurement unit.
@property(nonatomic) ICScannerMeasurementUnit measurementUnit;
@property(readonly) NSIndexSet *supportedMeasurementUnits;
@property(readonly) NSSize physicalSize;
@property(nonatomic) NSRect scanArea;

@property(nonatomic) NSUInteger resolution;
@property(readonly) NSIndexSet *supportedResolutions;
@property(readonly) NSIndexSet *preferredResolutions;
@property(readonly) NSUInteger nativeXResolution;
@property(readonly) NSUInteger nativeYResolution;
@property(nonatomic) NSUInteger scaleFactor;
@property(readonly) NSIndexSet *supportedScaleFactors;
@property(readonly) NSIndexSet *preferredScaleFactors;

@property(nonatomic) ICScannerPixelDataType pixelDataType;
@property(nonatomic) ICScannerBitDepth bitDepth;
@property(readonly) NSIndexSet *supportedBitDepths;

@property(readonly) BOOL acceptsThresholdForBlackAndWhiteScanning;
@property BOOL usesThresholdForBlackAndWhiteScanning;
@property(readonly) UInt8 defaultThresholdForBlackAndWhiteScanning;
@property UInt8 thresholdForBlackAndWhiteScanning;

@property(readonly) BOOL canPerformOverviewScan;
@property(nonatomic) NSUInteger overviewResolution;
@property(readonly) CGImageRef overviewImage;
@property(readonly) BOOL overviewScanInProgress;
@property(readonly) BOOL scanInProgress;
@property(readonly) CGFloat scanProgressPercentDone;

@property(readonly) NSArray *templates;
@property(readonly) NSArray<ICScannerFeature *> *vendorFeatures;

@end

#endif
