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

#import <Accessibility/AXChart.h>

// -[NSAttributedString copy] can return a mutable object here, so build an immutable one.
static NSAttributedString *AXCopyAttributed(NSAttributedString *text)
{
    return text != nil ? [[NSAttributedString alloc] initWithAttributedString:text] : nil;
}

// A plain string and its attributed form (title, name, label) are one value: the last one set
// wins. That, and what the initializers keep, is what macOS 26.7.3 answers to a program using
// the public API.
static NSAttributedString *AXAttributedOrPlain(NSAttributedString *text, NSString *plain)
{
    if (text != nil) {
        return [[text retain] autorelease];
    }
    return [[[NSAttributedString alloc] initWithString:plain != nil ? plain : @""] autorelease];
}

static void AXSetPlain(NSString **plain, NSAttributedString **attributed, NSString *text)
{
    NSString *copy = [text copy];
    [*plain release];
    *plain = copy;
    [*attributed release];
    *attributed = nil;
}

static void AXSetAttributed(NSString **plain, NSAttributedString **attributed, NSAttributedString *text)
{
    NSAttributedString *copy = AXCopyAttributed(text);
    NSString *string = [[text string] copy];
    [*plain release];
    *plain = string;
    [*attributed release];
    *attributed = copy;
}

// GUESS: -copyWithZone: is not a deep copy. It keeps every setting, although macOS drops a
// numeric axis's scaleType and a chart's contentDirection and contentFrame, which looks like
// an omission there.

@implementation AXDataPointValue

@synthesize number = _number;
@synthesize category = _category;

// QUIRK: the category of a value with a number is nil, although it is declared nonnull; the number of a value with a
// category is 0. Not documented. Evidence: black-box observation on macOS 26.7.3 (tier 2).
// Test: src/frameworks/Accessibility/tests/accessibility_chart.m
+ (instancetype)valueWithNumber:(double)number
{
    // The cast: -init is unavailable to callers of this class, not to its own factory methods.
    AXDataPointValue *value = (id)[[(NSObject *)[self alloc] init] autorelease];
    value.number = number;
    return value;
}

+ (instancetype)valueWithCategory:(NSString *)category
{
    // The cast: -init is unavailable to callers of this class, not to its own factory methods.
    AXDataPointValue *value = (id)[[(NSObject *)[self alloc] init] autorelease];
    value.category = category;
    return value;
}

- (id)copyWithZone:(NSZone *)zone
{
    AXDataPointValue *copy = (id)[(NSObject *)[[self class] allocWithZone:zone] init];
    copy.number = _number;
    copy.category = _category;
    return copy;
}

- (void)dealloc
{
    [_category release];
    [super dealloc];
}

@end

@implementation AXDataPoint

@synthesize xValue = _xValue;
@synthesize yValue = _yValue;
@synthesize additionalValues = _additionalValues;
@synthesize label = _label;
@synthesize attributedLabel = _attributedLabel;

- (instancetype)initWithX:(AXDataPointValue *)xValue y:(AXDataPointValue *)yValue
{
    return [self initWithX:xValue y:yValue additionalValues:nil label:nil];
}

- (instancetype)initWithX:(AXDataPointValue *)xValue
                        y:(AXDataPointValue *)yValue
         additionalValues:(NSArray<AXDataPointValue *> *)additionalValues
{
    return [self initWithX:xValue y:yValue additionalValues:additionalValues label:nil];
}

- (instancetype)initWithX:(AXDataPointValue *)xValue
                        y:(AXDataPointValue *)yValue
         additionalValues:(NSArray<AXDataPointValue *> *)additionalValues
                    label:(NSString *)label
{
    self = [super init];
    if (self != nil) {
        // QUIRK: xValue is kept as passed, although the property is documented as copy. Evidence:
        // black-box observation on macOS 26.7.3 (tier 2).
        // Test: src/frameworks/Accessibility/tests/accessibility_chart.m
        _xValue = [xValue retain];
        _yValue = [yValue copy];
        // QUIRK: without additional values the property is nil, although it is declared nonnull. Evidence:
        // black-box observation on macOS 26.7.3 (tier 2).
        // Test: src/frameworks/Accessibility/tests/accessibility_chart.m
        _additionalValues = [additionalValues copy];
        _label = [label copy];
    }
    return self;
}

- (void)setLabel:(NSString *)label
{
    AXSetPlain(&_label, &_attributedLabel, label);
}

- (NSAttributedString *)attributedLabel
{
    return _label != nil ? AXAttributedOrPlain(_attributedLabel, _label) : nil;
}

- (void)setAttributedLabel:(NSAttributedString *)attributedLabel
{
    AXSetAttributed(&_label, &_attributedLabel, attributedLabel);
}

- (id)copyWithZone:(NSZone *)zone
{
    AXDataPoint *copy = [[[self class] allocWithZone:zone] initWithX:_xValue
                                                                  y:_yValue
                                                   additionalValues:_additionalValues
                                                              label:_label];
    if (_attributedLabel != nil) {
        copy.attributedLabel = _attributedLabel;
    }
    return copy;
}

- (void)dealloc
{
    [_xValue release];
    [_yValue release];
    [_additionalValues release];
    [_label release];
    [_attributedLabel release];
    [super dealloc];
}

@end

@implementation AXDataSeriesDescriptor

@synthesize name = _name;
@synthesize isContinuous = _isContinuous;
@synthesize dataPoints = _dataPoints;

- (instancetype)initWithName:(NSString *)name
                isContinuous:(BOOL)isContinuous
                  dataPoints:(NSArray<AXDataPoint *> *)dataPoints
{
    self = [super init];
    if (self != nil) {
        _name = [name copy];
        _isContinuous = isContinuous;
        _dataPoints = [dataPoints copy];
    }
    return self;
}

- (instancetype)initWithAttributedName:(NSAttributedString *)attributedName
                          isContinuous:(BOOL)isContinuous
                            dataPoints:(NSArray<AXDataPoint *> *)dataPoints
{
    self = [self initWithName:[attributedName string] isContinuous:isContinuous dataPoints:dataPoints];
    if (self != nil) {
        _attributedName = AXCopyAttributed(attributedName);
    }
    return self;
}

- (void)setName:(NSString *)name
{
    AXSetPlain(&_name, &_attributedName, name);
}

- (NSAttributedString *)attributedName
{
    return AXAttributedOrPlain(_attributedName, _name);
}

- (void)setAttributedName:(NSAttributedString *)attributedName
{
    AXSetAttributed(&_name, &_attributedName, attributedName);
}

- (id)copyWithZone:(NSZone *)zone
{
    AXDataSeriesDescriptor *copy = [[[self class] allocWithZone:zone] initWithName:_name
                                                                      isContinuous:_isContinuous
                                                                        dataPoints:_dataPoints];
    if (_attributedName != nil) {
        copy.attributedName = _attributedName;
    }
    return copy;
}

- (void)dealloc
{
    [_name release];
    [_attributedName release];
    [_dataPoints release];
    [super dealloc];
}

@end

@implementation AXNumericDataAxisDescriptor

@synthesize title = _title;
@synthesize lowerBound = _lowerBound;
@synthesize upperBound = _upperBound;
@synthesize gridlinePositions = _gridlinePositions;
@synthesize scaleType = _scaleType;
@synthesize valueDescriptionProvider = _valueDescriptionProvider;

- (instancetype)initWithTitle:(NSString *)title
                   lowerBound:(double)lowerBound
                   upperBound:(double)upperBound
            gridlinePositions:(NSArray<NSNumber *> *)gridlinePositions
     valueDescriptionProvider:(NSString *(^)(double))valueDescriptionProvider
{
    self = [super init];
    if (self != nil) {
        _title = [title copy];
        _lowerBound = lowerBound;
        _upperBound = upperBound;
        _gridlinePositions = [gridlinePositions copy];
        _valueDescriptionProvider = [valueDescriptionProvider copy];
    }
    return self;
}

- (instancetype)initWithAttributedTitle:(NSAttributedString *)attributedTitle
                             lowerBound:(double)lowerBound
                             upperBound:(double)upperBound
                      gridlinePositions:(NSArray<NSNumber *> *)gridlinePositions
               valueDescriptionProvider:(NSString *(^)(double))valueDescriptionProvider
{
    self = [self initWithTitle:[attributedTitle string]
                    lowerBound:lowerBound
                    upperBound:upperBound
             gridlinePositions:gridlinePositions
      valueDescriptionProvider:valueDescriptionProvider];
    if (self != nil) {
        _attributedTitle = AXCopyAttributed(attributedTitle);
    }
    return self;
}

- (void)setTitle:(NSString *)title
{
    AXSetPlain(&_title, &_attributedTitle, title);
}

- (NSAttributedString *)attributedTitle
{
    return AXAttributedOrPlain(_attributedTitle, _title);
}

- (void)setAttributedTitle:(NSAttributedString *)attributedTitle
{
    AXSetAttributed(&_title, &_attributedTitle, attributedTitle);
}

- (id)copyWithZone:(NSZone *)zone
{
    AXNumericDataAxisDescriptor *copy = [[[self class] allocWithZone:zone] init];
    copy.title = _title;
    if (_attributedTitle != nil) {
        copy.attributedTitle = _attributedTitle;
    }
    copy.lowerBound = _lowerBound;
    copy.upperBound = _upperBound;
    copy.gridlinePositions = _gridlinePositions;
    copy.scaleType = _scaleType;
    copy->_valueDescriptionProvider = [_valueDescriptionProvider copy];
    return copy;
}

- (void)dealloc
{
    [_title release];
    [_attributedTitle release];
    [_gridlinePositions release];
    [_valueDescriptionProvider release];
    [super dealloc];
}

@end

@implementation AXCategoricalDataAxisDescriptor

@synthesize title = _title;
@synthesize categoryOrder = _categoryOrder;

- (instancetype)initWithTitle:(NSString *)title categoryOrder:(NSArray<NSString *> *)categoryOrder
{
    self = [super init];
    if (self != nil) {
        _title = [title copy];
        // QUIRK: the caller's array is kept, although categoryOrder is documented as copy. Evidence:
        // black-box observation on macOS 26.7.3 (tier 2).
        // Test: src/frameworks/Accessibility/tests/accessibility_chart.m
        _categoryOrder = [categoryOrder retain];
    }
    return self;
}

- (instancetype)initWithAttributedTitle:(NSAttributedString *)attributedTitle
                          categoryOrder:(NSArray<NSString *> *)categoryOrder
{
    self = [self initWithTitle:[attributedTitle string] categoryOrder:categoryOrder];
    if (self != nil) {
        _attributedTitle = AXCopyAttributed(attributedTitle);
    }
    return self;
}

- (void)setTitle:(NSString *)title
{
    AXSetPlain(&_title, &_attributedTitle, title);
}

- (NSAttributedString *)attributedTitle
{
    return AXAttributedOrPlain(_attributedTitle, _title);
}

- (void)setAttributedTitle:(NSAttributedString *)attributedTitle
{
    AXSetAttributed(&_title, &_attributedTitle, attributedTitle);
}

- (id)copyWithZone:(NSZone *)zone
{
    AXCategoricalDataAxisDescriptor *copy =
        [[[self class] allocWithZone:zone] initWithTitle:_title categoryOrder:_categoryOrder];
    if (_attributedTitle != nil) {
        copy.attributedTitle = _attributedTitle;
    }
    return copy;
}

- (void)dealloc
{
    [_title release];
    [_attributedTitle release];
    [_categoryOrder release];
    [super dealloc];
}

@end

@implementation AXChartDescriptor

@synthesize title = _title;
@synthesize summary = _summary;
@synthesize xAxis = _xAxis;
@synthesize yAxis = _yAxis;
@synthesize additionalAxes = _additionalAxes;
@synthesize series = _series;
@synthesize contentDirection = _contentDirection;
@synthesize contentFrame = _contentFrame;

- (instancetype)initWithTitle:(NSString *)title
                      summary:(NSString *)summary
              xAxisDescriptor:(id<AXDataAxisDescriptor>)xAxis
              yAxisDescriptor:(AXNumericDataAxisDescriptor *)yAxis
                       series:(NSArray<AXDataSeriesDescriptor *> *)series
{
    return [self initWithTitle:title summary:summary xAxisDescriptor:xAxis
               yAxisDescriptor:yAxis additionalAxes:nil series:series];
}

- (instancetype)initWithAttributedTitle:(NSAttributedString *)attributedTitle
                                summary:(NSString *)summary
                        xAxisDescriptor:(id<AXDataAxisDescriptor>)xAxis
                        yAxisDescriptor:(AXNumericDataAxisDescriptor *)yAxis
                                 series:(NSArray<AXDataSeriesDescriptor *> *)series
{
    return [self initWithAttributedTitle:attributedTitle summary:summary xAxisDescriptor:xAxis
                         yAxisDescriptor:yAxis additionalAxes:nil series:series];
}

- (instancetype)initWithTitle:(NSString *)title
                      summary:(NSString *)summary
              xAxisDescriptor:(id<AXDataAxisDescriptor>)xAxis
              yAxisDescriptor:(AXNumericDataAxisDescriptor *)yAxis
               additionalAxes:(NSArray<id<AXDataAxisDescriptor>> *)additionalAxes
                       series:(NSArray<AXDataSeriesDescriptor *> *)series
{
    self = [super init];
    if (self != nil) {
        _title = [title copy];
        _summary = [summary copy];
        _xAxis = [(id)xAxis retain];
        _yAxis = [yAxis retain];
        _additionalAxes = [additionalAxes copy];
        _series = [series copy];
        // GUESS: an unset contentDirection is the first case and an unset contentFrame is zero.
    }
    return self;
}

- (instancetype)initWithAttributedTitle:(NSAttributedString *)attributedTitle
                                summary:(NSString *)summary
                        xAxisDescriptor:(id<AXDataAxisDescriptor>)xAxis
                        yAxisDescriptor:(AXNumericDataAxisDescriptor *)yAxis
                         additionalAxes:(NSArray<id<AXDataAxisDescriptor>> *)additionalAxes
                                 series:(NSArray<AXDataSeriesDescriptor *> *)series
{
    self = [self initWithTitle:[attributedTitle string] summary:summary xAxisDescriptor:xAxis
               yAxisDescriptor:yAxis additionalAxes:additionalAxes series:series];
    if (self != nil) {
        _attributedTitle = AXCopyAttributed(attributedTitle);
    }
    return self;
}

- (void)setTitle:(NSString *)title
{
    AXSetPlain(&_title, &_attributedTitle, title);
}

- (NSAttributedString *)attributedTitle
{
    return _title != nil ? AXAttributedOrPlain(_attributedTitle, _title) : nil;
}

- (void)setAttributedTitle:(NSAttributedString *)attributedTitle
{
    AXSetAttributed(&_title, &_attributedTitle, attributedTitle);
}

- (id)copyWithZone:(NSZone *)zone
{
    AXChartDescriptor *copy = [[[self class] allocWithZone:zone] initWithTitle:_title
                                                                       summary:_summary
                                                               xAxisDescriptor:_xAxis
                                                               yAxisDescriptor:_yAxis
                                                                additionalAxes:_additionalAxes
                                                                        series:_series];
    if (_attributedTitle != nil) {
        copy.attributedTitle = _attributedTitle;
    }
    copy.contentDirection = _contentDirection;
    copy.contentFrame = _contentFrame;
    return copy;
}

- (void)dealloc
{
    [_title release];
    [_attributedTitle release];
    [_summary release];
    [(id)_xAxis release];
    [_yAxis release];
    [_additionalAxes release];
    [_series release];
    [super dealloc];
}

@end
