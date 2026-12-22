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

+ (instancetype)valueWithNumber:(double)number;
+ (instancetype)valueWithCategory:(NSString *)category;

@property (nonatomic, assign) double number;
@property (nonatomic, copy) NSString *category;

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

- (instancetype)initWithX:(AXDataPointValue *)xValue y:(nullable AXDataPointValue *)yValue;
// GUESS: no page says that additionalValues may be nil in the two initialisers below.
- (instancetype)initWithX:(AXDataPointValue *)xValue
                        y:(nullable AXDataPointValue *)yValue
         additionalValues:(nullable NSArray<AXDataPointValue *> *)additionalValues;
- (instancetype)initWithX:(AXDataPointValue *)xValue
                        y:(nullable AXDataPointValue *)yValue
         additionalValues:(nullable NSArray<AXDataPointValue *> *)additionalValues
                    label:(nullable NSString *)label;

@property (nonatomic, copy) AXDataPointValue *xValue;
@property (nonatomic, copy, nullable) AXDataPointValue *yValue;
@property (nonatomic, copy) NSArray<AXDataPointValue *> *additionalValues;
@property (nonatomic, copy, nullable) NSString *label;
@property (nonatomic, copy, nullable) NSAttributedString *attributedLabel;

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

@end

NS_ASSUME_NONNULL_END

#endif /* _ACCESSIBILITY_AXCHART_H_ */
