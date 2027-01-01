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

#ifndef _ACCESSIBILITY_AXCHART_H_
#define _ACCESSIBILITY_AXCHART_H_

#import <Accessibility/AXFoundation.h>

NS_ASSUME_NONNULL_BEGIN

API_AVAILABLE(ios(15.0), tvos(15.0), watchos(8.0), macos(12.0))
@interface AXDataPointValue : NSObject <NSCopying>
{
@private
    double _number;
    NSString *_category;
}

+ (instancetype)valueWithNumber:(double)number NS_REFINED_FOR_SWIFT;
+ (instancetype)valueWithCategory:(NSString *)category NS_REFINED_FOR_SWIFT;

@property (nonatomic, assign) double number NS_REFINED_FOR_SWIFT;
@property (nonatomic, copy) NSString *category NS_REFINED_FOR_SWIFT;

- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;

@end

API_AVAILABLE(ios(15.0), tvos(15.0), watchos(8.0), macos(12.0))
@interface AXDataPoint : NSObject <NSCopying>
{
@private
    AXDataPointValue *_xValue;
    AXDataPointValue *_yValue;
    NSArray<AXDataPointValue *> *_additionalValues;
    NSString *_label;
    NSAttributedString *_attributedLabel;
}

- (instancetype)initWithX:(AXDataPointValue *)xValue y:(nullable AXDataPointValue *)yValue NS_REFINED_FOR_SWIFT;
- (instancetype)initWithX:(AXDataPointValue *)xValue
                        y:(nullable AXDataPointValue *)yValue
         additionalValues:(nullable NSArray<AXDataPointValue *> *)additionalValues NS_REFINED_FOR_SWIFT;
- (instancetype)initWithX:(AXDataPointValue *)xValue
                        y:(nullable AXDataPointValue *)yValue
         additionalValues:(nullable NSArray<AXDataPointValue *> *)additionalValues
                    label:(nullable NSString *)label NS_REFINED_FOR_SWIFT;

@property (nonatomic, copy) AXDataPointValue *xValue;
@property (nonatomic, copy, nullable) AXDataPointValue *yValue;
@property (nonatomic, copy) NSArray<AXDataPointValue *> *additionalValues NS_REFINED_FOR_SWIFT;
@property (nonatomic, copy, nullable) NSString *label;
@property (nonatomic, copy, nullable) NSAttributedString *attributedLabel;

- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;

@end

API_AVAILABLE(ios(15.0), tvos(15.0), watchos(8.0), macos(12.0))
@interface AXDataSeriesDescriptor : NSObject <NSCopying>
{
@private
    NSString *_name;
    NSAttributedString *_attributedName;
    BOOL _isContinuous;
    NSArray<AXDataPoint *> *_dataPoints;
}

- (instancetype)initWithName:(NSString *)name
                isContinuous:(BOOL)isContinuous
                  dataPoints:(NSArray<AXDataPoint *> *)dataPoints;
- (instancetype)initWithAttributedName:(NSAttributedString *)attributedName
                          isContinuous:(BOOL)isContinuous
                            dataPoints:(NSArray<AXDataPoint *> *)dataPoints;

@property (nonatomic, copy, nullable) NSString *name;
@property (nonatomic, copy) NSAttributedString *attributedName;
@property (nonatomic, assign) BOOL isContinuous;
@property (nonatomic, copy) NSArray<AXDataPoint *> *dataPoints;

- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;

@end

API_AVAILABLE(ios(15.0), tvos(15.0), watchos(8.0), macos(12.0))
@protocol AXDataAxisDescriptor <NSCopying>
@property (nonatomic, copy) NSString *title;
@property (nonatomic, copy) NSAttributedString *attributedTitle;
@end

// Numbers: macOS SDK, Accessibility/AXAudiograph.h.
typedef NS_ENUM(NSInteger, AXNumericDataAxisDescriptorScale) {
    AXScaleTypeLinear NS_SWIFT_NAME(linear),
    AXScaleTypeLog10 NS_SWIFT_NAME(log10),
    AXScaleTypeLn NS_SWIFT_NAME(ln),
} NS_SWIFT_NAME(AXNumericDataAxisDescriptor.ScaleType) API_AVAILABLE(ios(15.0), tvos(15.0), watchos(8.0), macos(12.0));

API_AVAILABLE(ios(15.0), tvos(15.0), watchos(8.0), macos(12.0))
@interface AXNumericDataAxisDescriptor : NSObject <AXDataAxisDescriptor>
{
@private
    NSString *_title;
    NSAttributedString *_attributedTitle;
    double _lowerBound;
    double _upperBound;
    NSArray<NSNumber *> *_gridlinePositions;
    AXNumericDataAxisDescriptorScale _scaleType;
    id _valueDescriptionProvider;
}

- (instancetype)initWithTitle:(NSString *)title
                   lowerBound:(double)lowerBound
                   upperBound:(double)upperBound
            gridlinePositions:(nullable NSArray<NSNumber *> *)gridlinePositions
     valueDescriptionProvider:(NSString *(^)(double))valueDescriptionProvider NS_REFINED_FOR_SWIFT;
- (instancetype)initWithAttributedTitle:(NSAttributedString *)attributedTitle
                             lowerBound:(double)lowerBound
                             upperBound:(double)upperBound
                      gridlinePositions:(nullable NSArray<NSNumber *> *)gridlinePositions
               valueDescriptionProvider:(NSString *(^)(double))valueDescriptionProvider NS_REFINED_FOR_SWIFT;

@property (nonatomic, copy) NSString *(^valueDescriptionProvider)(double);

@property (nonatomic, assign) double lowerBound NS_REFINED_FOR_SWIFT;
@property (nonatomic, assign) double upperBound NS_REFINED_FOR_SWIFT;
@property (nonatomic, copy) NSArray<NSNumber *> *gridlinePositions NS_REFINED_FOR_SWIFT;
@property (nonatomic, assign) AXNumericDataAxisDescriptorScale scaleType;

- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;

@end

API_AVAILABLE(ios(15.0), tvos(15.0), watchos(8.0), macos(12.0))
@interface AXCategoricalDataAxisDescriptor : NSObject <AXDataAxisDescriptor>
{
@private
    NSString *_title;
    NSAttributedString *_attributedTitle;
    NSArray<NSString *> *_categoryOrder;
}

- (instancetype)initWithTitle:(NSString *)title categoryOrder:(NSArray<NSString *> *)categoryOrder;
- (instancetype)initWithAttributedTitle:(NSAttributedString *)attributedTitle
                          categoryOrder:(NSArray<NSString *> *)categoryOrder;

@property (nonatomic, copy) NSArray<NSString *> *categoryOrder;

- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;

@end

// Numbers: macOS SDK, Accessibility/AXAudiograph.h.
typedef NS_ENUM(NSInteger, AXChartDescriptorContentDirection) {
    AXChartContentDirectionLeftToRight NS_SWIFT_NAME(leftToRight),
    AXChartContentDirectionRightToLeft NS_SWIFT_NAME(rightToLeft),
    AXChartContentDirectionTopToBottom NS_SWIFT_NAME(topToBottom),
    AXChartContentDirectionBottomToTop NS_SWIFT_NAME(bottomToTop),
    AXChartContentDirectionRadialClockwise NS_SWIFT_NAME(radialClockwise),
    AXChartContentDirectionRadialCounterClockwise NS_SWIFT_NAME(radialCounterClockwise),
} NS_SWIFT_NAME(AXChartDescriptor.ContentDirection) API_AVAILABLE(ios(15.0), tvos(15.0), watchos(8.0), macos(12.0));

API_AVAILABLE(ios(15.0), tvos(15.0), watchos(8.0), macos(12.0))
@interface AXChartDescriptor : NSObject <NSCopying>
{
@private
    NSString *_title;
    NSAttributedString *_attributedTitle;
    NSString *_summary;
    id<AXDataAxisDescriptor> _xAxis;
    AXNumericDataAxisDescriptor *_yAxis;
    NSArray<id<AXDataAxisDescriptor>> *_additionalAxes;
    NSArray<AXDataSeriesDescriptor *> *_series;
    AXChartDescriptorContentDirection _contentDirection;
    CGRect _contentFrame;
}

- (instancetype)initWithTitle:(nullable NSString *)title
                      summary:(nullable NSString *)summary
              xAxisDescriptor:(id<AXDataAxisDescriptor>)xAxis
              yAxisDescriptor:(nullable AXNumericDataAxisDescriptor *)yAxis
                       series:(NSArray<AXDataSeriesDescriptor *> *)series NS_REFINED_FOR_SWIFT;
- (instancetype)initWithAttributedTitle:(nullable NSAttributedString *)attributedTitle
                                summary:(nullable NSString *)summary
                        xAxisDescriptor:(id<AXDataAxisDescriptor>)xAxis
                        yAxisDescriptor:(AXNumericDataAxisDescriptor *)yAxis
                                 series:(NSArray<AXDataSeriesDescriptor *> *)series NS_REFINED_FOR_SWIFT;
- (instancetype)initWithTitle:(nullable NSString *)title
                      summary:(nullable NSString *)summary
              xAxisDescriptor:(id<AXDataAxisDescriptor>)xAxis
              yAxisDescriptor:(nullable AXNumericDataAxisDescriptor *)yAxis
               additionalAxes:(nullable NSArray<id<AXDataAxisDescriptor>> *)additionalAxes
                       series:(NSArray<AXDataSeriesDescriptor *> *)series NS_REFINED_FOR_SWIFT;
- (instancetype)initWithAttributedTitle:(nullable NSAttributedString *)attributedTitle
                                summary:(nullable NSString *)summary
                        xAxisDescriptor:(id<AXDataAxisDescriptor>)xAxis
                        yAxisDescriptor:(nullable AXNumericDataAxisDescriptor *)yAxis
                         additionalAxes:(nullable NSArray<id<AXDataAxisDescriptor>> *)additionalAxes
                                 series:(NSArray<AXDataSeriesDescriptor *> *)series NS_REFINED_FOR_SWIFT;

@property (nonatomic, copy, nullable) NSString *title;
@property (nonatomic, copy, nullable) NSAttributedString *attributedTitle;
@property (nonatomic, copy, nullable) NSString *summary;
@property (nonatomic, strong) id<AXDataAxisDescriptor> xAxis NS_REFINED_FOR_SWIFT;
@property (nonatomic, strong, nullable) AXNumericDataAxisDescriptor *yAxis;
@property (nonatomic, copy, nullable) NSArray<id<AXDataAxisDescriptor>> *additionalAxes NS_REFINED_FOR_SWIFT;
@property (nonatomic, copy) NSArray<AXDataSeriesDescriptor *> *series;
@property (nonatomic, assign) AXChartDescriptorContentDirection contentDirection;
@property (nonatomic, assign) CGRect contentFrame;

- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;

@end

API_AVAILABLE(ios(15.0), tvos(15.0), watchos(8.0), macos(12.0))
@protocol AXChart <NSObject>
@property (nonatomic, strong, nullable) AXChartDescriptor *accessibilityChartDescriptor;
@end

NS_ASSUME_NONNULL_END

#endif /* _ACCESSIBILITY_AXCHART_H_ */
