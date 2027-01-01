// CFLAGS: -DDARLING=1 -framework Accessibility -framework Foundation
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

#import <Accessibility/Accessibility.h>
#import <Foundation/Foundation.h>
#include <stdio.h>

static int failures = 0;

#define CHECK(cond) do { \
    if (!(cond)) { \
        printf("FAIL line %d: %s\n", __LINE__, #cond); \
        failures++; \
    } \
} while (0)

@interface AXTestChart : NSObject <AXChart>
{
@private
    AXChartDescriptor *_accessibilityChartDescriptor;
}
@end

@implementation AXTestChart

@synthesize accessibilityChartDescriptor = _accessibilityChartDescriptor;

- (void)dealloc
{
    [_accessibilityChartDescriptor release];
    [super dealloc];
}

@end

static void test_data_points(void)
{
    AXDataPointValue *x = [AXDataPointValue valueWithCategory:@"AB"];
    AXDataPointValue *y = [AXDataPointValue valueWithNumber:4.5];
    CHECK([x.category isEqualToString:@"AB"]);
    CHECK(y.number == 4.5);
    // The unused half
    CHECK(x.number == 0);
    CHECK(y.category == nil);
    AXDataPointValue *valueCopy = [[y copy] autorelease];
    CHECK(valueCopy.number == 4.5 && valueCopy.category == nil);

    AXDataPoint *point = [[[AXDataPoint alloc] initWithX:x y:y] autorelease];
    CHECK(point.additionalValues == nil);
    CHECK(point.label == nil && point.attributedLabel == nil);

    // The initializer keeps the value it is given, although the property says copy.
    x.category = @"O";
    CHECK(point.xValue == x && [point.xValue.category isEqualToString:@"O"]);

    NSMutableArray *values = [NSMutableArray arrayWithObject:y];
    NSMutableString *label = [NSMutableString stringWithString:@"first"];
    point = [[[AXDataPoint alloc] initWithX:x y:nil additionalValues:values label:label] autorelease];
    [values removeAllObjects];
    [label setString:@"changed"];
    CHECK(point.yValue == nil);
    CHECK(point.additionalValues.count == 1);
    CHECK([point.label isEqualToString:@"first"]);

    NSMutableAttributedString *styled = [[[NSMutableAttributedString alloc] initWithString:@"styled"] autorelease];
    point.attributedLabel = styled;
    [styled replaceCharactersInRange:NSMakeRange(0, styled.length) withString:@"changed"];
    CHECK([point.attributedLabel.string isEqualToString:@"styled"]);
    // The plain and the attributed label are one value: the last one set wins.
    CHECK([point.label isEqualToString:@"styled"]);
    point.label = @"again";
    CHECK([point.attributedLabel.string isEqualToString:@"again"]);

    AXDataPoint *copy = [[point copy] autorelease];
    CHECK(copy != point && [copy.label isEqualToString:@"again"]);
    CHECK([copy.attributedLabel.string isEqualToString:@"again"]);
    CHECK(copy.additionalValues.count == 1);
}

static void test_series(void)
{
    AXDataPoint *point = [[[AXDataPoint alloc] initWithX:[AXDataPointValue valueWithNumber:1] y:nil] autorelease];
    NSMutableArray *points = [NSMutableArray arrayWithObject:point];
    AXDataSeriesDescriptor *series = [[[AXDataSeriesDescriptor alloc] initWithName:@"cars"
        isContinuous:YES dataPoints:points] autorelease];
    [points removeAllObjects];
    CHECK(series.isContinuous);
    CHECK(series.dataPoints.count == 1);
    CHECK([series.attributedName.string isEqualToString:@"cars"]);

    AXDataSeriesDescriptor *copy = [[series copy] autorelease];
    copy.name = @"trucks";
    CHECK([series.name isEqualToString:@"cars"]);
    CHECK([copy.attributedName.string isEqualToString:@"trucks"]);

    NSAttributedString *styled = [[[NSAttributedString alloc] initWithString:@"bikes"] autorelease];
    series = [[[AXDataSeriesDescriptor alloc] initWithAttributedName:styled
        isContinuous:NO dataPoints:@[ point ]] autorelease];
    CHECK([series.name isEqualToString:@"bikes"]);
    CHECK([series.attributedName isEqualToAttributedString:styled]);
    CHECK(!series.isContinuous);

    // The plain and the attributed name are one value: the last one set wins.
    series.name = @"vans";
    CHECK([series.name isEqualToString:@"vans"]);
    CHECK([series.attributedName.string isEqualToString:@"vans"]);

    series = [[[AXDataSeriesDescriptor alloc] initWithName:@"cars"
        isContinuous:NO dataPoints:@[ point ]] autorelease];
    series.attributedName = styled;
    CHECK([series.name isEqualToString:@"bikes"]);
    CHECK([series.attributedName isEqualToAttributedString:styled]);
}

static void test_axes(void)
{
    // The numbers a program built with the macOS SDK passes.
    CHECK(AXScaleTypeLinear == 0 && AXScaleTypeLog10 == 1 && AXScaleTypeLn == 2);
    CHECK(AXChartContentDirectionLeftToRight == 0 && AXChartContentDirectionRightToLeft == 1);
    CHECK(AXChartContentDirectionTopToBottom == 2 && AXChartContentDirectionBottomToTop == 3);
    CHECK(AXChartContentDirectionRadialClockwise == 4 && AXChartContentDirectionRadialCounterClockwise == 5);

    // gridlinePositions may be nil.
    AXNumericDataAxisDescriptor *bare = [[[AXNumericDataAxisDescriptor alloc] initWithTitle:@"bare"
        lowerBound:0 upperBound:1 gridlinePositions:nil
        valueDescriptionProvider:^NSString *(double value) { return @""; }] autorelease];
    CHECK(bare != nil && bare.gridlinePositions.count == 0);

    AXNumericDataAxisDescriptor *numeric = [[[AXNumericDataAxisDescriptor alloc] initWithTitle:@"speed"
        lowerBound:0 upperBound:10 gridlinePositions:@[ @5 ]
        valueDescriptionProvider:^NSString *(double value) {
            return [NSString stringWithFormat:@"%.0f km/h", value];
        }] autorelease];
    CHECK(numeric.lowerBound == 0 && numeric.upperBound == 10);
    CHECK(numeric.gridlinePositions.count == 1);
    CHECK(numeric.scaleType == AXScaleTypeLinear);
    CHECK([numeric.attributedTitle.string isEqualToString:@"speed"]);
    numeric.scaleType = AXScaleTypeLog10;

    AXNumericDataAxisDescriptor *copy = [[numeric copy] autorelease];
    CHECK([copy conformsToProtocol:@protocol(AXDataAxisDescriptor)]);
    CHECK(copy.upperBound == 10);
#ifdef DARLING
    // Darling's copy keeps the scale; macOS drops it.
    CHECK(copy.scaleType == AXScaleTypeLog10);
#endif
    CHECK([copy.valueDescriptionProvider(3) isEqualToString:@"3 km/h"]);

    NSAttributedString *styled = [[[NSAttributedString alloc] initWithString:@"blood type"] autorelease];
    NSMutableArray *order = [NSMutableArray arrayWithObjects:@"AB", @"A", nil];
    AXCategoricalDataAxisDescriptor *categorical = [[[AXCategoricalDataAxisDescriptor alloc]
        initWithAttributedTitle:styled categoryOrder:order] autorelease];
    [order removeAllObjects];
    CHECK([categorical.title isEqualToString:@"blood type"]);
    CHECK([categorical.attributedTitle isEqualToAttributedString:styled]);
    // The initializer keeps the caller's array, although the property says copy.
    CHECK(categorical.categoryOrder.count == 0);
    CHECK([[[categorical copy] autorelease] categoryOrder].count == 0);

    // The plain and the attributed title are one value: the last one set wins.
    categorical.title = @"group";
    CHECK([categorical.title isEqualToString:@"group"]);
    CHECK([categorical.attributedTitle.string isEqualToString:@"group"]);
    numeric.attributedTitle = styled;
    CHECK([numeric.title isEqualToString:@"blood type"]);
    CHECK([numeric.attributedTitle isEqualToAttributedString:styled]);
    numeric.title = @"plain";
    CHECK([numeric.attributedTitle.string isEqualToString:@"plain"]);
}

static void test_chart(void)
{
    AXCategoricalDataAxisDescriptor *x = [[[AXCategoricalDataAxisDescriptor alloc]
        initWithTitle:@"type" categoryOrder:@[ @"AB" ]] autorelease];
    NSAttributedString *styled = [[[NSAttributedString alloc] initWithString:@"donors"] autorelease];
    NSMutableArray *series = [NSMutableArray arrayWithObject:[[[AXDataSeriesDescriptor alloc]
        initWithName:@"2024" isContinuous:NO dataPoints:@[]] autorelease]];
    AXChartDescriptor *chart = [[[AXChartDescriptor alloc] initWithAttributedTitle:styled summary:nil
        xAxisDescriptor:x yAxisDescriptor:nil additionalAxes:nil series:series] autorelease];
    [series removeAllObjects];
    CHECK([chart.title isEqualToString:@"donors"]);
    CHECK([chart.attributedTitle isEqualToAttributedString:styled]);
    CHECK(chart.summary == nil && chart.yAxis == nil && chart.additionalAxes == nil);
    CHECK(chart.xAxis == x && chart.series.count == 1);
    chart.contentDirection = AXChartContentDirectionRadialClockwise;
    chart.contentFrame = CGRectMake(1, 2, 3, 4);

    AXChartDescriptor *copy = [[chart copy] autorelease];
    CHECK([copy.title isEqualToString:@"donors"] && copy.series.count == 1);
#ifdef DARLING
    // Darling's copy keeps these; macOS drops them.
    CHECK(copy.contentDirection == AXChartContentDirectionRadialClockwise);
    CHECK(copy.contentFrame.origin.x == 1 && copy.contentFrame.size.height == 4);
#endif

    // The plain and the attributed title are one value: the last one set wins.
    chart.title = @"recipients";
    CHECK([chart.title isEqualToString:@"recipients"]);
    CHECK([chart.attributedTitle.string isEqualToString:@"recipients"]);
    copy.title = @"plain";
    CHECK([copy.attributedTitle.string isEqualToString:@"plain"]);
    copy.attributedTitle = styled;
    CHECK([copy.title isEqualToString:@"donors"]);
    CHECK([copy.attributedTitle isEqualToAttributedString:styled]);

    AXTestChart *view = [[[AXTestChart alloc] init] autorelease];
    view.accessibilityChartDescriptor = chart;
    CHECK(view.accessibilityChartDescriptor == chart);
}

int main(void)
{
    @autoreleasepool {
        test_data_points();
        test_series();
        test_axes();
        test_chart();
    }

    if (failures == 0) {
        printf("PASS: accessibility_chart\n");
    }
    return failures == 0 ? 0 : 1;
}
