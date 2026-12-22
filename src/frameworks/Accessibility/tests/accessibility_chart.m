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

static void test_data_points(void)
{
    AXDataPointValue *x = [AXDataPointValue valueWithCategory:@"AB"];
    AXDataPointValue *y = [AXDataPointValue valueWithNumber:4.5];
    CHECK([x.category isEqualToString:@"AB"]);
    CHECK(y.number == 4.5);

    AXDataPoint *point = [[[AXDataPoint alloc] initWithX:x y:y] autorelease];
    CHECK(point.additionalValues != nil && point.additionalValues.count == 0);
    CHECK(point.label == nil && point.attributedLabel == nil);

    // xValue is a copy property: changing the argument leaves the point alone.
    x.category = @"O";
    CHECK([point.xValue.category isEqualToString:@"AB"]);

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

    AXDataPoint *copy = [[point copy] autorelease];
    CHECK(copy != point && [copy.label isEqualToString:@"first"]);
    CHECK([copy.attributedLabel.string isEqualToString:@"styled"]);
    CHECK(copy.additionalValues.count == 1);
}

int main(void)
{
    @autoreleasepool {
        test_data_points();
    }

    if (failures == 0) {
        printf("PASS: accessibility_chart\n");
    }
    return failures == 0 ? 0 : 1;
}
