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

#import <PDFKit/PDFAnnotation.h>
#import <PDFKit/PDFActionGoTo.h>
#import <PDFKit/PDFActionURL.h>
#import <PDFKit/PDFDestination.h>
#import <PDFKit/PDFDocument.h>
#import <PDFKit/PDFPage.h>
#import <AppKit/NSColor.h>
#import <Onyx2D/O2PDFString.h>
#import <darling-stub-forwarding.h>
#import <objc/runtime.h>
#import "PDFAnnotationInternal.h"
#import "PDFLimits.h"
#import "PDFTargetReader.h"
#import "PDFPageInternal.h"
#include <math.h>

// The strings are the ones Apple's library holds, read with dlsym.
// Test: tests/src/pdfkit_documented_constants.m
PDFAnnotationKey PDFAnnotationKeyAction = @"/A";
PDFAnnotationKey PDFAnnotationKeyAdditionalActions = @"/AA";
PDFAnnotationKey PDFAnnotationKeyAppearanceDictionary = @"/AP";
PDFAnnotationKey PDFAnnotationKeyAppearanceState = @"/AS";
PDFAnnotationKey PDFAnnotationKeyBorderStyle = @"/BS";
PDFAnnotationKey PDFAnnotationKeyContents = @"/Contents";
PDFAnnotationKey PDFAnnotationKeyDate = @"/M";
PDFAnnotationKey PDFAnnotationKeyDestination = @"/Dest";
PDFAnnotationKey PDFAnnotationKeyFlags = @"/F";
PDFAnnotationKey PDFAnnotationKeyHighlightingMode = @"/H";
PDFAnnotationKey PDFAnnotationKeyIconName = @"/Name";
PDFAnnotationKey PDFAnnotationKeyInklist = @"/InkList";
PDFAnnotationKey PDFAnnotationKeyInteriorColor = @"/IC";
PDFAnnotationKey PDFAnnotationKeyLineEndingStyles = @"/LE";
PDFAnnotationKey PDFAnnotationKeyLinePoints = @"/L";
PDFAnnotationKey PDFAnnotationKeyName = @"/NM";
PDFAnnotationKey PDFAnnotationKeyOpen = @"/Open";
PDFAnnotationKey PDFAnnotationKeyQuadPoints = @"/QuadPoints";
PDFAnnotationKey PDFAnnotationKeyQuadding = @"/Q";
PDFAnnotationKey PDFAnnotationKeyRect = @"/Rect";
PDFAnnotationKey PDFAnnotationKeyTextLabel = @"/T";
PDFAnnotationKey PDFAnnotationKeyWidgetAppearanceDictionary = @"/MK";
PDFAnnotationKey PDFAnnotationKeyWidgetBackgroundColor = @"/BG";
PDFAnnotationKey PDFAnnotationKeyWidgetBorderColor = @"/BC";
PDFAnnotationKey PDFAnnotationKeyWidgetCaption = @"/CA";
PDFAnnotationKey PDFAnnotationKeyWidgetDefaultValue = @"/DV";
PDFAnnotationKey PDFAnnotationKeyWidgetDownCaption = @"/AC";
PDFAnnotationKey PDFAnnotationKeyWidgetFieldFlags = @"/Ff";
PDFAnnotationKey PDFAnnotationKeyWidgetFieldType = @"/FT";
PDFAnnotationKey PDFAnnotationKeyWidgetMaxLen = @"/MaxLen";
PDFAnnotationKey PDFAnnotationKeyWidgetOptions = @"/Opt";
PDFAnnotationKey PDFAnnotationKeyWidgetRolloverCaption = @"/RC";
PDFAnnotationKey PDFAnnotationKeyWidgetRotation = @"/R";
PDFAnnotationKey PDFAnnotationKeyWidgetTextLabelUI = @"/TU";
PDFAnnotationKey PDFAnnotationKeyWidgetValue = @"/V";
PDFAnnotationKey kPDFAnnotationKey_Action = @"/A";
PDFAnnotationKey kPDFAnnotationKey_AdditionalActions = @"/AA";
PDFAnnotationKey kPDFAnnotationKey_AppearanceDictionary = @"/AP";
PDFAnnotationKey kPDFAnnotationKey_AppearanceState = @"/AS";
PDFAnnotationKey kPDFAnnotationKey_Border = @"/Border";
PDFAnnotationKey kPDFAnnotationKey_BorderStyle = @"/BS";
PDFAnnotationKey kPDFAnnotationKey_Color = @"/C";
PDFAnnotationKey kPDFAnnotationKey_Contents = @"/Contents";
PDFAnnotationKey kPDFAnnotationKey_Date = @"/M";
PDFAnnotationKey kPDFAnnotationKey_DefaultAppearance = @"/DA";
PDFAnnotationKey kPDFAnnotationKey_Destination = @"/Dest";
PDFAnnotationKey kPDFAnnotationKey_Flags = @"/F";
PDFAnnotationKey kPDFAnnotationKey_HighlightingMode = @"/H";
PDFAnnotationKey kPDFAnnotationKey_IconName = @"/Name";
PDFAnnotationKey kPDFAnnotationKey_Inklist = @"/Inklist";
PDFAnnotationKey kPDFAnnotationKey_InteriorColor = @"/IC";
PDFAnnotationKey kPDFAnnotationKey_LineEndingStyles = @"/LE";
PDFAnnotationKey kPDFAnnotationKey_LinePoints = @"/L";
PDFAnnotationKey kPDFAnnotationKey_Name = @"/NM";
PDFAnnotationKey kPDFAnnotationKey_Open = @"/Open";
PDFAnnotationKey kPDFAnnotationKey_Page = @"/P";
PDFAnnotationKey kPDFAnnotationKey_Parent = @"/Parent";
PDFAnnotationKey kPDFAnnotationKey_Popup = @"/Popup";
PDFAnnotationKey kPDFAnnotationKey_QuadPoints = @"/QuadPoints";
PDFAnnotationKey kPDFAnnotationKey_Quadding = @"/Q";
PDFAnnotationKey kPDFAnnotationKey_Rect = @"/Rect";
PDFAnnotationKey kPDFAnnotationKey_Subtype = @"/Subtype";
PDFAnnotationKey kPDFAnnotationKey_TextLabel = @"/T";
PDFAnnotationKey kPDFAnnotationKey_WidgetAppearanceDictionary = @"/MK";
PDFAnnotationKey kPDFAnnotationKey_WidgetDefaultValue = @"/DV";
PDFAnnotationKey kPDFAnnotationKey_WidgetFieldFlags = @"/Ff";
PDFAnnotationKey kPDFAnnotationKey_WidgetFieldType = @"/FT";
PDFAnnotationKey kPDFAnnotationKey_WidgetMaxLen = @"/MaxLen";
PDFAnnotationKey kPDFAnnotationKey_WidgetOptions = @"/Opt";
PDFAnnotationKey kPDFAnnotationKey_WidgetTextLabelUI = @"/TU";
PDFAnnotationKey kPDFAnnotationKey_WidgetValue = @"/V";
PDFAnnotationHighlightingMode PDFAnnotationHighlightingModeInvert = @"/I";
PDFAnnotationHighlightingMode PDFAnnotationHighlightingModeNone = @"/N";
PDFAnnotationHighlightingMode PDFAnnotationHighlightingModeOutline = @"/O";
PDFAnnotationHighlightingMode PDFAnnotationHighlightingModePush = @"/P";
PDFAnnotationLineEndingStyle PDFAnnotationLineEndingStyleCircle = @"/Circle";
PDFAnnotationLineEndingStyle PDFAnnotationLineEndingStyleClosedArrow = @"/ClosedArrow";
PDFAnnotationLineEndingStyle PDFAnnotationLineEndingStyleDiamond = @"/Diamond";
PDFAnnotationLineEndingStyle PDFAnnotationLineEndingStyleNone = @"/None";
PDFAnnotationLineEndingStyle PDFAnnotationLineEndingStyleOpenArrow = @"/OpenArrow";
PDFAnnotationLineEndingStyle PDFAnnotationLineEndingStyleSquare = @"/Square";
PDFAnnotationTextIconType PDFAnnotationTextIconTypeComment = @"/Comment";
PDFAnnotationTextIconType PDFAnnotationTextIconTypeHelp = @"/Help";
PDFAnnotationTextIconType PDFAnnotationTextIconTypeInsert = @"/Insert";
PDFAnnotationTextIconType PDFAnnotationTextIconTypeKey = @"/Key";
PDFAnnotationTextIconType PDFAnnotationTextIconTypeNewParagraph = @"/NewParagraph";
PDFAnnotationTextIconType PDFAnnotationTextIconTypeNote = @"/Note";
PDFAnnotationTextIconType PDFAnnotationTextIconTypeParagraph = @"/Paragraph";
PDFAnnotationWidgetSubtype PDFAnnotationWidgetSubtypeButton = @"/Btn";
PDFAnnotationWidgetSubtype PDFAnnotationWidgetSubtypeChoice = @"/Ch";
PDFAnnotationWidgetSubtype PDFAnnotationWidgetSubtypeSignature = @"/Sig";
PDFAnnotationWidgetSubtype PDFAnnotationWidgetSubtypeText = @"/Tx";

// The documentation gives no string values for these annotation keys and subtypes. The values are
// the ISO 32000-1 annotation dictionary key names (Border, C, DA, P, Parent, Popup, Subtype) and
// Table 169 annotation subtype names with a leading slash: Highlight, StrikeOut, and Underline
// follow what macOS 26.7.3 and 10.14.4 report, and the remaining subtypes from
// PDFAnnotationUtilities.h (Text, Link, FreeText, Line, Square, Circle, Ink, Stamp, Popup, Widget)
// follow the same ISO 32000-1 Table 169 naming pattern.
// Test: tests/src/pdfkit_constants.m
PDFAnnotationKey PDFAnnotationKeyBorder = @"/Border";
PDFAnnotationKey PDFAnnotationKeyColor = @"/C";
PDFAnnotationKey PDFAnnotationKeyDefaultAppearance = @"/DA";
PDFAnnotationKey PDFAnnotationKeyPage = @"/P";
PDFAnnotationKey PDFAnnotationKeyParent = @"/Parent";
PDFAnnotationKey PDFAnnotationKeyPopup = @"/Popup";
PDFAnnotationKey PDFAnnotationKeySubtype = @"/Subtype";

PDFAnnotationSubtype PDFAnnotationSubtypeCircle = @"/Circle";
PDFAnnotationSubtype PDFAnnotationSubtypeFreeText = @"/FreeText";
PDFAnnotationSubtype PDFAnnotationSubtypeHighlight = @"/Highlight";
PDFAnnotationSubtype PDFAnnotationSubtypeInk = @"/Ink";
PDFAnnotationSubtype PDFAnnotationSubtypeLine = @"/Line";
PDFAnnotationSubtype PDFAnnotationSubtypeLink = @"/Link";
PDFAnnotationSubtype PDFAnnotationSubtypePopup = @"/Popup";
PDFAnnotationSubtype PDFAnnotationSubtypeSquare = @"/Square";
PDFAnnotationSubtype PDFAnnotationSubtypeStamp = @"/Stamp";
PDFAnnotationSubtype PDFAnnotationSubtypeStrikeOut = @"/StrikeOut";
PDFAnnotationSubtype PDFAnnotationSubtypeText = @"/Text";
PDFAnnotationSubtype PDFAnnotationSubtypeUnderline = @"/Underline";
PDFAnnotationSubtype PDFAnnotationSubtypeWidget = @"/Widget";

// Apple PDFKit reports a doubled "Notification" suffix for this exported string (black-box dlsym).
// Test: tests/src/pdfkit_preview_constants.m
NSNotificationName const PDFAnnotationPropertiesChangedNotification = @"PDFAnnotationPropertiesChangedNotificationNotification";

// GUESS: limits far above what a real annotation has.
static const NSUInteger maximumNesting = 8;
static const NSUInteger maximumValues = 10000;
static const NSUInteger maximumBytes = 1 << 20;

// The flags of ISO 32000-1 table 165.
enum { flagHidden = 1 << 1, flagPrint = 1 << 2, flagNoView = 1 << 5 };

static id objectFromPDF(CGPDFObjectRef object, NSUInteger depth, DarlingPDFReadBudget *budget);

typedef struct {
    CGPDFObjectRef values[256];
    const char *keys[256];
    NSUInteger count;
} Entries;

static void collectEntry(const char *key, CGPDFObjectRef value, void *info)
{
    Entries *entries = info;
    if (value && entries->count < 256) {
        entries->keys[entries->count] = key;
        entries->values[entries->count++] = value;
    }
}

// Collects the entries of a dictionary, counted against the budget; NO when there is not enough left.
static BOOL collectEntries(CGPDFDictionaryRef dictionary, Entries *entries, DarlingPDFReadBudget *budget)
{
    size_t size = CGPDFDictionaryGetCount(dictionary);
    if (size > budget->values) {
        budget->reached |= 1u << DarlingPDFLimitValues;
        return NO;
    }
    budget->values -= size;
    CGPDFDictionaryApplyFunction(dictionary, collectEntry, entries);
    return YES;
}

// GUESS: entries that lead to other objects of the document are left out at every depth: page,
// parent, popup, replies, kids, appearances and actions.
static BOOL isLeftOut(const char *key)
{
    static const char *left[] = {"P", "Parent", "Popup", "AP", "A", "AA", "Dest", "IRT", "Kids"};
    for (size_t i = 0; i < sizeof left / sizeof *left; i++) {
        if (!strcmp(key, left[i]))
            return YES;
    }
    return NO;
}

// Whether a name of the file can be taken; counted against the budget.
static BOOL takeName(const char *name, DarlingPDFReadBudget *budget)
{
    size_t length = strnlen(name, DARLING_PDF_MAXIMUM_NAME_LENGTH + 1);
    BOOL fits = length <= DARLING_PDF_MAXIMUM_NAME_LENGTH && length < budget->bytes;
    if (!fits && length <= DARLING_PDF_MAXIMUM_NAME_LENGTH)
        budget->reached |= 1u << DarlingPDFLimitBytes;
    budget->bytes -= MIN(length, budget->bytes);
    return fits;
}

// Adds the value of a key, which is written with a slash as the annotation keys are.
static void addValue(NSMutableDictionary *values, const char *key, CGPDFObjectRef object, NSUInteger depth,
    DarlingPDFReadBudget *budget)
{
    // malformed input is bounded
    if (!takeName(key, budget) || isLeftOut(key))
        return;
    NSString *name = [NSString stringWithFormat: @"/%s", key];
    if (!name || [values objectForKey: name])
        return;
    id value = objectFromPDF(object, depth, budget);
    if (value)
        [values setObject: value forKey: name];
}

// Numbers, strings (names keep their slash), arrays and dictionaries; nil for anything else, such as
// a stream, and once the budget is used up.
static id objectFromPDF(CGPDFObjectRef object, NSUInteger depth, DarlingPDFReadBudget *budget)
{
    if (budget->values == 0) {
        budget->reached |= 1u << DarlingPDFLimitValues;
        return nil;
    }
    budget->values--;
    if (!object)
        return nil;
    switch (CGPDFObjectGetType(object)) {
    case kCGPDFObjectTypeBoolean: {
        CGPDFBoolean value;
        return CGPDFObjectGetValue(object, kCGPDFObjectTypeBoolean, &value) ? [NSNumber numberWithBool: value] : nil;
    }
    case kCGPDFObjectTypeInteger: {
        CGPDFInteger value;
        return CGPDFObjectGetValue(object, kCGPDFObjectTypeInteger, &value) ? [NSNumber numberWithLong: value] : nil;
    }
    case kCGPDFObjectTypeReal: {
        CGPDFReal value;
        return CGPDFObjectGetValue(object, kCGPDFObjectTypeReal, &value) && isfinite(value)
            ? [NSNumber numberWithDouble: value] : nil;
    }
    case kCGPDFObjectTypeName: {
        const char *name;
        if (!CGPDFObjectGetValue(object, kCGPDFObjectTypeName, &name) || !takeName(name, budget))
            return nil;
        return [NSString stringWithFormat: @"/%s", name];
    }
    case kCGPDFObjectTypeString: {
        CGPDFStringRef string;
        if (!CGPDFObjectGetValue(object, kCGPDFObjectTypeString, &string))
            return nil;
        if (CGPDFStringGetLength(string) > budget->bytes) {
            budget->reached |= 1u << DarlingPDFLimitBytes;
            return nil;
        }
        budget->bytes -= CGPDFStringGetLength(string);
        return [(NSString *)CGPDFStringCopyTextString(string) autorelease];
    }
    case kCGPDFObjectTypeArray: {
        CGPDFArrayRef array;
        if (depth >= maximumNesting || !CGPDFObjectGetValue(object, kCGPDFObjectTypeArray, &array))
            return nil;
        NSMutableArray *result = [NSMutableArray array];
        size_t count = CGPDFArrayGetCount(array);
        for (size_t i = 0; i < count; i++) {
            if (budget->values == 0) {
                budget->reached |= 1u << DarlingPDFLimitValues;
                break;
            }
            CGPDFObjectRef element = NULL;
            CGPDFArrayGetObject(array, i, &element);
            // what cannot be copied keeps its place
            [result addObject: objectFromPDF(element, depth + 1, budget) ?: (id)[NSNull null]];
        }
        return result;
    }
    case kCGPDFObjectTypeDictionary: {
        CGPDFDictionaryRef dictionary;
        if (depth >= maximumNesting || !CGPDFObjectGetValue(object, kCGPDFObjectTypeDictionary, &dictionary))
            return nil;
        Entries entries = { .count = 0 };
        if (!collectEntries(dictionary, &entries, budget))
            return nil;
        NSMutableDictionary *result = [NSMutableDictionary dictionary];
        for (NSUInteger i = 0; i < entries.count; i++)
            addValue(result, entries.keys[i], entries.values[i], depth + 1, budget);
        return result;
    }
    default:
        return nil;
    }
}

// Adds one entry of a dictionary. The annotation is kept without one that cannot be read.
static void addEntry(NSMutableDictionary *values, CGPDFDictionaryRef dictionary, const char *key,
    DarlingPDFReadBudget *budget)
{
    @try {
        CGPDFObjectRef object;
        if (CGPDFDictionaryGetObject(dictionary, key, &object) && object)
            addValue(values, key, object, 0, budget);
    } @catch (NSException *exception) {
        NSLog(@"PDFKit: /%s of an annotation not read: %@", key, exception);
    }
}

// The entries of an annotation dictionary.
static NSDictionary *annotationValues(CGPDFDictionaryRef dictionary, DarlingPDFReadBudget *budget)
{
    // What places and shows an annotation is small and has a budget of its own, so that one is not
    // lost to what others have used up. Of the rest, what is drawn comes first.
    static const char *needed[] = {"Subtype", "Rect", "F", "C", "BS", "Border"};
    static const char *drawn[] = {"QuadPoints", "Contents"};
    NSMutableDictionary *values = [NSMutableDictionary dictionary];
    DarlingPDFReadBudget small = {64, 1024};
    for (size_t i = 0; i < sizeof needed / sizeof *needed; i++)
        addEntry(values, dictionary, needed[i], &small);
    budget->reached |= small.reached;
    for (size_t i = 0; i < sizeof drawn / sizeof *drawn; i++)
        addEntry(values, dictionary, drawn[i], budget);
    // this resolves every entry before the first is seen, so one of them may lose all the others
    @try {
        Entries entries = { .count = 0 };
        collectEntries(dictionary, &entries, budget);
        for (NSUInteger i = 0; i < entries.count; i++)
            addValue(values, entries.keys[i], entries.values[i], 0, budget);
    } @catch (NSException *exception) {
        NSLog(@"PDFKit: entries of an annotation not read: %@", exception);
    }
    return values;
}

// /AP /N is a stream, or a dictionary of one for each state, of which /AS names one.
static CGPDFStreamRef normalAppearance(CGPDFDictionaryRef dictionary, CGPDFDictionaryRef *states)
{
    CGPDFDictionaryRef appearances;
    CGPDFStreamRef stream;
    const char *state;
    if (!CGPDFDictionaryGetDictionary(dictionary, "AP", &appearances))
        return NULL;
    if (CGPDFDictionaryGetStream(appearances, "N", &stream))
        return stream;
    return CGPDFDictionaryGetDictionary(appearances, "N", states)
        && CGPDFDictionaryGetName(dictionary, "AS", &state) && DarlingPDFIsShortName(state)
        && CGPDFDictionaryGetStream(*states, state, &stream)
        ? stream : NULL;
}

// The numbers of an array of exactly this many, else NO.
static BOOL getNumbers(id value, CGFloat *numbers, NSUInteger count)
{
    if (![value isKindOfClass: [NSArray class]] || [value count] != count)
        return NO;
    for (NSUInteger i = 0; i < count; i++) {
        id number = [value objectAtIndex: i];
        if (![number isKindOfClass: [NSNumber class]] || !isfinite([number doubleValue]))
            return NO;
        numbers[i] = [number doubleValue];
    }
    return YES;
}

static id deepCopy(id value, NSUInteger depth)
{
    if (depth > maximumNesting)
        return nil;
    if ([value isKindOfClass: [NSArray class]]) {
        NSMutableArray *copy = [NSMutableArray array];
        for (id element in value)
            [copy addObject: deepCopy(element, depth + 1) ?: (id)[NSNull null]];
        return [[copy copy] autorelease];
    }
    if ([value isKindOfClass: [NSDictionary class]]) {
        NSMutableDictionary *copy = [NSMutableDictionary dictionary];
        for (id key in value) {
            id element = deepCopy([value objectForKey: key], depth + 1);
            if (element)
                [copy setObject: element forKey: key];
        }
        return [[copy copy] autorelease];
    }
    if ([value isKindOfClass: [NSString class]])
        return [[value copy] autorelease];
    return value;
}

static NSString *slashed(NSString *name)
{
    return !name || [name hasPrefix: @"/"] ? name : [@"/" stringByAppendingString: name];
}

static NSArray *rectArray(NSRect rect)
{
    return [NSArray arrayWithObjects:
        [NSNumber numberWithDouble: NSMinX(rect)], [NSNumber numberWithDouble: NSMinY(rect)],
        [NSNumber numberWithDouble: NSMaxX(rect)], [NSNumber numberWithDouble: NSMaxY(rect)], nil];
}

// Whether a key can hold the value. GUESS: the documentation says only what some keys expect.
static BOOL accepts(NSString *key, id value)
{
    CGFloat numbers[4];
    // a page or an annotation under another key would make a circle of objects that keep each other
    if ([value isKindOfClass: [PDFPage class]]
            || ([value isKindOfClass: [PDFAnnotation class]] && ![key isEqualToString: PDFAnnotationKeyPopup]))
        return NO;
    if ([key isEqualToString: PDFAnnotationKeyColor]) {
        if ([value isKindOfClass: [NSColor class]])
            return YES;
        NSUInteger count = [value isKindOfClass: [NSArray class]] ? [value count] : 2;
        return count == 0 || (count != 2 && count <= 4 && getNumbers(value, numbers, count));
    }
    if ([key isEqualToString: PDFAnnotationKeyRect])
        return getNumbers(value, numbers, 4);
    if ([key isEqualToString: PDFAnnotationKeyContents] || [key isEqualToString: PDFAnnotationKeyTextLabel]
            || [key isEqualToString: PDFAnnotationKeySubtype]
            || [key isEqualToString: PDFAnnotationKeyAppearanceState])
        return [value isKindOfClass: [NSString class]];
    if ([key isEqualToString: PDFAnnotationKeyDate])
        return [value isKindOfClass: [NSString class]] || [value isKindOfClass: [NSDate class]];
    if ([key isEqualToString: PDFAnnotationKeyFlags])
        return [value isKindOfClass: [NSNumber class]];
    if ([key isEqualToString: PDFAnnotationKeyBorder])
        return [value isKindOfClass: [NSArray class]] || [value isKindOfClass: [PDFBorder class]];
    if ([key isEqualToString: PDFAnnotationKeyBorderStyle])
        return [value isKindOfClass: [NSDictionary class]] || [value isKindOfClass: [PDFBorder class]];
    if ([key isEqualToString: PDFAnnotationKeyQuadPoints])
        return [value isKindOfClass: [NSArray class]];
    if ([key isEqualToString: PDFAnnotationKeyAction])
        return [value isKindOfClass: [PDFAction class]];
    if ([key isEqualToString: PDFAnnotationKeyDestination])
        return [value isKindOfClass: [PDFDestination class]];
    if ([key isEqualToString: PDFAnnotationKeyPopup])
        return [value isKindOfClass: [PDFAnnotation class]];
    return YES;
}

@implementation PDFAnnotation

- (instancetype)init
{
    if ((self = [super init]))
        _darlingState = calloc(1, sizeof *_darlingState);
    return self;
}

- (instancetype)initWithBounds:(NSRect)bounds forType:(PDFAnnotationSubtype)annotationType
                withProperties:(NSDictionary *)properties
{
    NSMutableDictionary *values = [NSMutableDictionary dictionaryWithDictionary: properties ?: [NSDictionary dictionary]];
    if (annotationType)
        [values setObject: slashed(annotationType) forKey: PDFAnnotationKeySubtype];
    [values setObject: rectArray(bounds) forKey: PDFAnnotationKeyRect];
    return [self initWithDictionary: values forPage: nil];
}

- (instancetype)initWithDictionary:(NSDictionary *)dictionary forPage:(PDFPage *)page
{
    if ((self = [super init])) {
        _darlingState = calloc(1, sizeof *_darlingState);
        _darlingState->values = [dictionary copy];
        objc_storeWeak(&_darlingState->page, page);
    }
    return self;
}

- (instancetype)_initWithCGPDFDictionary:(CGPDFDictionaryRef)dictionary reader:(PDFDocumentReader *)reader
                                    page:(PDFPage *)page budget:(DarlingPDFReadBudget *)budget
{
    const char *subtype;
    if (!CGPDFDictionaryGetName(dictionary, "Subtype", &subtype)) {
        [self release];
        return nil;
    }
    DarlingPDFReadBudget own = {MIN(budget->values, maximumValues), MIN(budget->bytes, maximumBytes)};
    DarlingPDFReadBudget before = own;
    NSDictionary *values = annotationValues(dictionary, &own);
    budget->values -= before.values - own.values;
    budget->bytes -= before.bytes - own.bytes;
    budget->reached |= own.reached;
    if ((self = [self initWithDictionary: values forPage: page])) {
        _darlingState->reader = [reader retain];
        _darlingState->dictionary = dictionary;
        @try {
            _darlingState->appearance = normalAppearance(dictionary, &_darlingState->states);
            CGPDFObjectRef destination;
            _darlingState->hasDest = CGPDFDictionaryGetObject(dictionary, "Dest", &destination) && destination
                && !CGPDFObjectGetValue(destination, kCGPDFObjectTypeNull, NULL);
        } @catch (NSException *exception) {
            NSLog(@"PDFKit: appearance of an annotation not read: %@", exception);
        }
    }
    return self;
}

- (void)dealloc
{
    // none yet where reading gave up
    if (_darlingState) {
        objc_storeWeak(&_darlingState->page, nil);
        [_darlingState->values release];
        [_darlingState->read release];
        [_darlingState->border release];
        [_darlingState->action release];
        [_darlingState->reader release];
        free(_darlingState);
    }
    [super dealloc];
}

- (PDFPage *)page
{
    return objc_loadWeak(&_darlingState->page);
}

// Border and action are made on first use and stored under this lock; the first one stays. The values
// are never changed where they are: a setter puts other ones in their place, under this lock too.
- (id)_darlingLock
{
    return _darlingState->reader ?: (id)self;
}

- (NSDictionary *)_darlingValues
{
    @synchronized ([self _darlingLock]) {
        return [[_darlingState->values retain] autorelease];
    }
}

- (id)_darlingValue:(NSString *)key
{
    return [[self _darlingValues] objectForKey: key];
}

- (void)_darlingSetPage:(PDFPage *)page
{
    objc_storeWeak(&_darlingState->page, page);
}

- (NSString *)stringForKey:(PDFAnnotationKey)key
{
    id value = [self _darlingValue: key];
    return [value isKindOfClass: [NSString class]] ? value : nil;
}

- (NSString *)type
{
    NSString *subtype = [self stringForKey: PDFAnnotationKeySubtype];
    return [subtype hasPrefix: @"/"] ? [subtype substringFromIndex: 1] : subtype;
}

- (NSRect)bounds
{
    CGFloat corners[4];
    if (!getNumbers([self _darlingValue: PDFAnnotationKeyRect], corners, 4))
        return NSZeroRect;
    return NSMakeRect(MIN(corners[0], corners[2]), MIN(corners[1], corners[3]),
        fabs(corners[2] - corners[0]), fabs(corners[3] - corners[1]));
}

- (NSString *)contents
{
    return [self stringForKey: PDFAnnotationKeyContents];
}

// GUESS: nil without a color; an empty array, which the specification calls transparent, too.
static NSColor *colorOfValue(id value)
{
    if ([value isKindOfClass: [NSColor class]])
        return value;
    CGFloat c[4];
    if (getNumbers(value, c, 1))
        return [NSColor colorWithDeviceWhite: c[0] alpha: 1];
    if (getNumbers(value, c, 3))
        return [NSColor colorWithDeviceRed: c[0] green: c[1] blue: c[2] alpha: 1];
    if (getNumbers(value, c, 4))
        return [NSColor colorWithDeviceCyan: c[0] magenta: c[1] yellow: c[2] black: c[3] alpha: 1];
    return nil;
}

- (NSColor *)color
{
    return colorOfValue([self _darlingValue: PDFAnnotationKeyColor]);
}

- (BOOL)_darlingIsFromFile
{
    return _darlingState->reader != nil;
}

- (BOOL)_darlingIsAsRead
{
    NSDictionary *read, *values;
    @synchronized ([self _darlingLock]) {
        if (_darlingState->touched || [_darlingState->action _darlingChanged])
            return NO;
        read = [[_darlingState->read retain] autorelease];
        values = [[_darlingState->values retain] autorelease];
    }
    if (!read)
        return YES;
    NSMutableSet *keys = [NSMutableSet setWithArray: [read allKeys]];
    [keys addObjectsFromArray: [values allKeys]];
    for (NSString *key in keys) {
        id before = [read objectForKey: key], now = [values objectForKey: key];
        if (before == now || [before isEqual: now])
            continue;
        // A colour set back, as an undo does, is held as the object it was given.
        if (![key isEqualToString: PDFAnnotationKeyColor] || !colorOfValue(before)
                || ![colorOfValue(before) isEqual: colorOfValue(now)])
            return NO;
    }
    return YES;
}

// The finite, non-negative numbers of a dash array; nil, a solid line, when none is above zero
// (ISO 32000-1, 8.4.3.6).
static NSArray *dashPattern(id value)
{
    if (![value isKindOfClass: [NSArray class]])
        return nil;
    NSMutableArray *kept = [NSMutableArray array];
    BOOL dashed = NO;
    for (id number in value) {
        if ([number isKindOfClass: [NSNumber class]] && isfinite([number doubleValue]) && [number doubleValue] >= 0) {
            [kept addObject: number];
            dashed = dashed || [number doubleValue] > 0;
        }
    }
    return dashed ? kept : nil;
}

// /BS, else /Border [horizontal vertical width dashes]; nil when the file has neither.
- (PDFBorder *)border
{
    @synchronized ([self _darlingLock]) {
        if (_darlingState->border)
            return [[_darlingState->border retain] autorelease];
    }
    NSDictionary *values = [self _darlingValues];
    id style = [values objectForKey: PDFAnnotationKeyBorderStyle];
    id array = [values objectForKey: PDFAnnotationKeyBorder];
    // an application gives the object itself
    if ([style isKindOfClass: [PDFBorder class]])
        return style;
    if ([array isKindOfClass: [PDFBorder class]])
        return array;
    CGFloat width = 1;
    PDFBorderStyle kind = kPDFBorderStyleSolid;
    id dashes = nil;
    if ([style isKindOfClass: [NSDictionary class]]) {
        id number = [style objectForKey: @"/W"], name = [style objectForKey: @"/S"];
        if ([number isKindOfClass: [NSNumber class]])
            width = [number doubleValue];
        if ([name isKindOfClass: [NSString class]]) {
            kind = [name isEqualToString: @"/D"] ? kPDFBorderStyleDashed
                : [name isEqualToString: @"/B"] ? kPDFBorderStyleBeveled
                : [name isEqualToString: @"/I"] ? kPDFBorderStyleInset
                : [name isEqualToString: @"/U"] ? kPDFBorderStyleUnderline : kPDFBorderStyleSolid;
        }
        if (kind == kPDFBorderStyleDashed)
            dashes = [style objectForKey: @"/D"] ?: [NSArray arrayWithObject: [NSNumber numberWithInt: 3]];
    } else if ([array isKindOfClass: [NSArray class]] && [array count] >= 3) {
        id number = [array objectAtIndex: 2];
        if ([number isKindOfClass: [NSNumber class]])
            width = [number doubleValue];
        if ([array count] > 3) {
            dashes = [array objectAtIndex: 3];
            kind = kPDFBorderStyleDashed;
        }
    } else {
        return nil;
    }
    NSArray *pattern = dashPattern(dashes);
    if (!pattern && kind == kPDFBorderStyleDashed)
        kind = kPDFBorderStyleSolid;
    PDFBorder *border = [[[PDFBorder alloc] _initWithLineWidth: width > 0 ? width : 0 style: kind
        dashPattern: pattern] autorelease];
    @synchronized ([self _darlingLock]) {
        if (!_darlingState->border)
            _darlingState->border = [border retain];
        return [[_darlingState->border retain] autorelease];
    }
}

// The file gives page coordinates; values an application gave are points already.
- (NSArray<NSValue *> *)quadrilateralPoints
{
    id value = [self _darlingValue: PDFAnnotationKeyQuadPoints];
    if (![value isKindOfClass: [NSArray class]] || [value count] == 0)
        return nil;
    if ([[value objectAtIndex: 0] isKindOfClass: [NSValue class]]
            && ![[value objectAtIndex: 0] isKindOfClass: [NSNumber class]])
        return value;
    NSUInteger count = [value count];
    if (count % 8 != 0)
        return nil;
    NSPoint origin = [self bounds].origin;
    NSMutableArray *points = [NSMutableArray arrayWithCapacity: count / 2];
    for (NSUInteger i = 0; i < count; i += 2) {
        CGFloat xy[2];
        if (!getNumbers([value subarrayWithRange: NSMakeRange(i, 2)], xy, 2))
            return nil;
        [points addObject: [NSValue valueWithPoint: NSMakePoint(xy[0] - origin.x, xy[1] - origin.y)]];
    }
    return points;
}

// GUESS: one made by an application prints until its flags say otherwise; in a file no /F means no flag.
- (NSUInteger)flags
{
    id value = [self _darlingValue: PDFAnnotationKeyFlags];
    if ([value isKindOfClass: [NSNumber class]])
        return [value unsignedIntegerValue];
    return _darlingState->reader ? 0 : flagPrint;
}

- (BOOL)shouldDisplay
{
    return ([self flags] & (flagHidden | flagNoView)) == 0;
}

- (BOOL)shouldPrint
{
    return ([self flags] & (flagHidden | flagPrint)) == flagPrint;
}

- (NSString *)userName
{
    return [self stringForKey: PDFAnnotationKeyTextLabel];
}

// A file, and an application that sets the key, may give a PDF date string (ISO 32000-1, 7.9.4).
- (NSDate *)modificationDate
{
    id value = [self _darlingValue: PDFAnnotationKeyDate];
    if ([value isKindOfClass: [NSDate class]])
        return value;
    // a date is far shorter than this; malformed input is bounded
    const char *text = [value isKindOfClass: [NSString class]] && [value length] <= 64 ? [value UTF8String] : NULL;
    if (!text)
        return nil;
    return [(NSDate *)CGPDFStringCopyDate((CGPDFStringRef)[O2PDFString pdfObjectWithCString: text]) autorelease];
}

- (PDFAnnotation *)popup
{
    id value = [self _darlingValue: PDFAnnotationKeyPopup];
    return [value isKindOfClass: [PDFAnnotation class]] ? value : nil;
}

- (BOOL)isHighlighted
{
    return _darlingState->highlighted;
}

- (BOOL)hasAppearanceStream
{
    return _darlingState->appearance != NULL;
}

// Read on first use, as it may ask the document for another page. nil when the document is gone first.
- (PDFAction *)action
{
    CGPDFDictionaryRef dictionary;
    @synchronized ([self _darlingLock]) {
        if (_darlingState->action)
            return [[_darlingState->action retain] autorelease];
        dictionary = _darlingState->dictionary;
    }
    // outside the lock: the document and its pages may be an application's
    PDFAction *action = nil;
    if (dictionary) {
        PDFDocument *document = [[self page] document];
        DarlingPDFTargetReader *targets = [document _reader] == _darlingState->reader ? [document _targets] : nil;
        if (!targets)
            return nil;
        action = [targets actionOfDictionary: dictionary];
    } else {
        // given by an application; a file's are not among the values
        NSDictionary *values = [self _darlingValues];
        id given = [values objectForKey: PDFAnnotationKeyAction];
        id destination = [values objectForKey: PDFAnnotationKeyDestination];
        if ([given isKindOfClass: [PDFAction class]])
            action = given;
        else if ([destination isKindOfClass: [PDFDestination class]])
            action = [[[PDFActionGoTo alloc] initWithDestination: destination] autorelease];
    }
    @synchronized ([self _darlingLock]) {
        if (!_darlingState->action)
            _darlingState->action = [action retain];
        _darlingState->dictionary = NULL;
        return [[_darlingState->action retain] autorelease];
    }
}

- (PDFDestination *)destination
{
    PDFAction *action = [self action];
    return [action isKindOfClass: [PDFActionGoTo class]] ? [(PDFActionGoTo *)action destination] : nil;
}

- (NSURL *)URL
{
    PDFAction *action = [self action];
    return [action isKindOfClass: [PDFActionURL class]] ? [(PDFActionURL *)action URL] : nil;
}

- (NSDictionary *)annotationKeyValues
{
    return deepCopy([self _darlingValues] ?: [NSDictionary dictionary], 0);
}

- (id)valueForAnnotationKey:(PDFAnnotationKey)key
{
    NSString *name = slashed(key);
    return name ? deepCopy([self _darlingValue: name], 0) : nil;
}

#pragma mark Changing

- (void)_darlingPostChanged
{
    [[NSNotificationCenter defaultCenter] postNotificationName: PDFAnnotationPropertiesChangedNotification
        object: self];
}

// NSNull removes a key. A reshaped or recolored annotation that can be drawn without the appearance of
// its file loses it, so that the change is seen (GUESS). Tells of a change, outside the lock.
- (void)_darlingChange:(NSDictionary *)changes reshaping:(BOOL)reshaping
{
    // compared outside the lock: the values may be an application's objects
    NSDictionary *old = [self _darlingValues];
    BOOL changed = NO;
    for (NSString *key in changes) {
        id value = [changes objectForKey: key], before = [old objectForKey: key];
        changed = changed || (value == [NSNull null] ? before != nil : ![value isEqual: before]);
    }
    // others would vanish without it; it can also be removed by its key
    BOOL drops = [changes objectForKey: PDFAnnotationKeyAppearanceDictionary]
        || (reshaping && [self _darlingDrawsWithoutAppearance]);
    PDFBorder *border = nil;
    PDFAction *action = nil;
    @synchronized ([self _darlingLock]) {
        NSMutableDictionary *values = [NSMutableDictionary dictionaryWithDictionary: _darlingState->values];
        if (_darlingState->reader && !_darlingState->read)
            _darlingState->read = [_darlingState->values retain];
        for (NSString *key in changes) {
            id value = [changes objectForKey: key];
            if (value == [NSNull null])
                [values removeObjectForKey: key];
            else
                [values setObject: value forKey: key];
            if ([key isEqualToString: PDFAnnotationKeyBorder] || [key isEqualToString: PDFAnnotationKeyBorderStyle]) {
                border = border ?: _darlingState->border;
                _darlingState->border = nil;
            }
            // one read from the file, or not read yet, is not among the values
            if ([key isEqualToString: PDFAnnotationKeyAction] || [key isEqualToString: PDFAnnotationKeyDestination]) {
                action = action ?: _darlingState->action;
                _darlingState->action = nil;
                _darlingState->dictionary = NULL;
                _darlingState->touched = _darlingState->reader != nil;
                _darlingState->hasDest = NO;
                changed = YES;
            }
        }
        if ([changes objectForKey: PDFAnnotationKeyAppearanceDictionary]
                && (_darlingState->appearance || _darlingState->states))
            _darlingState->touched = YES;
        if (drops && _darlingState->appearance) {
            _darlingState->appearance = NULL;
            changed = YES;
        }
        // the appearance follows the state; one it has nothing for shows none, as in a file
        if (drops) {
            _darlingState->states = NULL;
        } else if (_darlingState->states && [changes objectForKey: PDFAnnotationKeyAppearanceState]) {
            id state = [values objectForKey: PDFAnnotationKeyAppearanceState];
            const char *name = [state isKindOfClass: [NSString class]] && [state hasPrefix: @"/"]
                ? [[state substringFromIndex: 1] UTF8String] : NULL;
            CGPDFStreamRef shown = NULL;
            @try {
                CGPDFStreamRef stream;
                if (name && CGPDFDictionaryGetStream(_darlingState->states, name, &stream))
                    shown = stream;
            } @catch (NSException *exception) {
                NSLog(@"PDFKit: appearance of an annotation not read: %@", exception);
            }
            _darlingState->appearance = shown;
        }
        old = _darlingState->values;
        _darlingState->values = [values copy];
    }
    // releasing may run an application's code
    [old release];
    [border release];
    [action release];
    if (changed)
        [self _darlingPostChanged];
}

- (void)_darlingSet:(id)value forKey:(NSString *)key reshaping:(BOOL)reshaping
{
    [self _darlingChange: [NSDictionary dictionaryWithObject: value ?: (id)[NSNull null] forKey: key]
        reshaping: reshaping];
}

// The quadrilaterals move with the bounds. Moving alone keeps the appearance: it is fitted to the bounds.
- (void)setBounds:(NSRect)bounds
{
    if (!isfinite(bounds.origin.x) || !isfinite(bounds.origin.y)
            || !isfinite(NSMaxX(bounds)) || !isfinite(NSMaxY(bounds))) {
        NSLog(@"PDFKit: bounds that are not finite are not taken");
        return;
    }
    NSRect before = [self bounds];
    if (NSEqualRects(before, bounds) && [self _darlingValue: PDFAnnotationKeyRect])
        return;
    NSMutableDictionary *changes = [NSMutableDictionary dictionaryWithObject: rectArray(bounds)
        forKey: PDFAnnotationKeyRect];
    id quads = [self _darlingValue: PDFAnnotationKeyQuadPoints];
    if ([quads isKindOfClass: [NSArray class]] && [quads count]
            && [[quads objectAtIndex: 0] isKindOfClass: [NSNumber class]]) {
        NSMutableArray *moved = [NSMutableArray array];
        CGFloat by[2] = {NSMinX(bounds) - NSMinX(before), NSMinY(bounds) - NSMinY(before)};
        for (NSUInteger i = 0; i < [quads count]; i++) {
            id number = [quads objectAtIndex: i];
            [moved addObject: [number isKindOfClass: [NSNumber class]]
                ? [NSNumber numberWithDouble: [number doubleValue] + by[i % 2]] : number];
        }
        [changes setObject: moved forKey: PDFAnnotationKeyQuadPoints];
    }
    [self _darlingChange: changes reshaping: !NSEqualSizes(before.size, bounds.size)];
}

- (void)setContents:(NSString *)contents
{
    [self _darlingSet: [[contents copy] autorelease] forKey: PDFAnnotationKeyContents reshaping: NO];
}

- (void)setUserName:(NSString *)userName
{
    [self _darlingSet: [[userName copy] autorelease] forKey: PDFAnnotationKeyTextLabel reshaping: NO];
}

- (void)setModificationDate:(NSDate *)date
{
    [self _darlingSet: [[date copy] autorelease] forKey: PDFAnnotationKeyDate reshaping: NO];
}

- (void)setColor:(NSColor *)color
{
    NSColor *before = [self color];
    if (color == before || [color isEqual: before])
        return;
    [self _darlingSet: [[color copy] autorelease] forKey: PDFAnnotationKeyColor reshaping: YES];
}

// The border takes the place of both keys a file may have it under.
- (void)setBorder:(PDFBorder *)border
{
    if (border == [self border])
        return;
    [self _darlingChange: [NSDictionary dictionaryWithObjectsAndKeys: border ?: (id)[NSNull null],
        PDFAnnotationKeyBorder, [NSNull null], PDFAnnotationKeyBorderStyle, nil] reshaping: YES];
}

// Given relative to the origin of the bounds, kept in page coordinates as a file has them.
- (void)setQuadrilateralPoints:(NSArray<NSValue *> *)points
{
    NSArray *before = [self quadrilateralPoints];
    if (points == before || [points isEqualToArray: before])
        return;
    NSPoint origin = [self bounds].origin;
    NSMutableArray *numbers = [NSMutableArray array];
    for (NSValue *value in points) {
        NSPoint point = [value pointValue];
        [numbers addObject: [NSNumber numberWithDouble: origin.x + point.x]];
        [numbers addObject: [NSNumber numberWithDouble: origin.y + point.y]];
    }
    [self _darlingSet: [numbers count] ? numbers : nil forKey: PDFAnnotationKeyQuadPoints reshaping: YES];
}

// GUESS: NoView hides from display only, and Hidden, which hides from paper too, gives way to it.
- (void)_darlingSetFlags:(NSUInteger)flags
{
    if (flags != [self flags])
        [self _darlingSet: [NSNumber numberWithUnsignedInteger: flags] forKey: PDFAnnotationKeyFlags reshaping: NO];
}

- (void)setShouldDisplay:(BOOL)shouldDisplay
{
    NSUInteger flags = [self flags];
    [self _darlingSetFlags: shouldDisplay ? flags & ~(NSUInteger)(flagHidden | flagNoView) : flags | flagNoView];
}

- (void)setShouldPrint:(BOOL)shouldPrint
{
    NSUInteger flags = [self flags];
    if (shouldPrint && (flags & flagHidden))
        flags = (flags & ~(NSUInteger)flagHidden) | flagNoView;
    [self _darlingSetFlags: shouldPrint ? flags | flagPrint : flags & ~(NSUInteger)flagPrint];
}

// A state of the application's, not one of the file's; nothing is drawn differently for it (GUESS).
- (void)setHighlighted:(BOOL)highlighted
{
    if (_darlingState->highlighted == highlighted)
        return;
    _darlingState->highlighted = highlighted;
    [self _darlingPostChanged];
}

- (void)setAction:(PDFAction *)action
{
    if (action == [self action])
        return;
    [self _darlingChange: [NSDictionary dictionaryWithObjectsAndKeys: action ?: (id)[NSNull null],
        PDFAnnotationKeyAction, [NSNull null], PDFAnnotationKeyDestination, nil] reshaping: NO];
}

// nil takes away only an action of the same kind.
- (void)setDestination:(PDFDestination *)destination
{
    if (destination && destination != [self destination])
        [self setAction: [[[PDFActionGoTo alloc] initWithDestination: destination] autorelease]];
    else if (!destination && [self destination])
        [self setAction: nil];
}

- (void)setURL:(NSURL *)url
{
    if (url && ![url isEqual: [self URL]])
        [self setAction: [[[PDFActionURL alloc] initWithURL: url] autorelease]];
    else if (!url && [self URL])
        [self setAction: nil];
}

// A pop-up comes to the page of its annotation and leaves with it (GUESS). One that has a pop-up of its
// own is refused, so that no circle of annotations that keep each other can be made.
- (void)setPopup:(PDFAnnotation *)popup
{
    PDFAnnotation *before = [self popup];
    if (popup == before)
        return;
    if (popup == self || [popup popup]) {
        NSLog(@"PDFKit: an annotation with a pop-up of its own cannot be a pop-up");
        return;
    }
    PDFPage *page = [self page];
    BOOL listed = [[page annotations] indexOfObjectIdenticalTo: self] != NSNotFound;
    [self _darlingSet: popup forKey: PDFAnnotationKeyPopup reshaping: NO];
    if (listed && before)
        [page removeAnnotation: before];
    if (listed && popup)
        [page addAnnotation: popup];
}

// The pop-up of a file's annotation, while the page is read: nothing is told of it.
- (void)_darlingLinkPopup:(PDFAnnotation *)popup
{
    NSMutableDictionary *values = [NSMutableDictionary dictionaryWithDictionary: _darlingState->values];
    [values setObject: popup forKey: PDFAnnotationKeyPopup];
    [_darlingState->values release];
    _darlingState->values = [values copy];
}

- (BOOL)setValue:(id)value forAnnotationKey:(PDFAnnotationKey)key
{
    NSString *name = slashed(key);
    if (!name || !value || !accepts(name, value))
        return NO;
    value = deepCopy(value, 0);
    if (!value)
        return NO;
    if ([name isEqualToString: PDFAnnotationKeyRect]) {
        CGFloat c[4];
        getNumbers(value, c, 4);
        [self setBounds: NSMakeRect(MIN(c[0], c[2]), MIN(c[1], c[3]), fabs(c[2] - c[0]), fabs(c[3] - c[1]))];
    } else if ([name isEqualToString: PDFAnnotationKeyPopup]) {
        [self setPopup: value];
        return [self popup] == value;
    } else {
        // both are names
        if ([name isEqualToString: PDFAnnotationKeySubtype] || [name isEqualToString: PDFAnnotationKeyAppearanceState])
            value = slashed(value);
        NSMutableDictionary *changes = [NSMutableDictionary dictionaryWithObject: value forKey: name];
        if ([name isEqualToString: PDFAnnotationKeyBorder])
            [changes setObject: [NSNull null] forKey: PDFAnnotationKeyBorderStyle];
        else if ([name isEqualToString: PDFAnnotationKeyBorderStyle])
            [changes setObject: [NSNull null] forKey: PDFAnnotationKeyBorder];
        // an annotation goes to one place
        else if ([name isEqualToString: PDFAnnotationKeyDestination])
            [changes setObject: [NSNull null] forKey: PDFAnnotationKeyAction];
        else if ([name isEqualToString: PDFAnnotationKeyAction])
            [changes setObject: [NSNull null] forKey: PDFAnnotationKeyDestination];
        // the same value again is no change
        BOOL reshaping = ![value isEqual: [self _darlingValue: name]] && [[NSArray arrayWithObjects:
            PDFAnnotationKeyColor, PDFAnnotationKeyBorder, PDFAnnotationKeyBorderStyle,
            PDFAnnotationKeyQuadPoints, nil] containsObject: name];
        [self _darlingChange: changes reshaping: reshaping];
    }
    return YES;
}

- (BOOL)setBoolean:(BOOL)value forAnnotationKey:(PDFAnnotationKey)key
{
    return [self setValue: [NSNumber numberWithBool: value] forAnnotationKey: key];
}

- (void)removeValueForAnnotationKey:(PDFAnnotationKey)key
{
    NSString *name = slashed(key);
    if (!name)
        return;
    if ([name isEqualToString: PDFAnnotationKeyPopup]) {
        [self setPopup: nil];
        return;
    }
    // /Dest wins over /A, so taking /A from an annotation that has only a destination takes nothing.
    if ([name isEqualToString: PDFAnnotationKeyAction] && ![self _darlingValue: name]
            && (_darlingState->hasDest || [self _darlingValue: PDFAnnotationKeyDestination]))
        return;
    // A file's targets are not among the values: one that does not go to a destination has none to remove.
    if ([name isEqualToString: PDFAnnotationKeyDestination] && ![self _darlingValue: name]) {
        PDFAction *action = [self action];
        if (action && ![action isKindOfClass: [PDFActionGoTo class]])
            return;
    }
    BOOL reshaping = [self _darlingValue: name] && [[NSArray arrayWithObjects: PDFAnnotationKeyColor,
        PDFAnnotationKeyBorder, PDFAnnotationKeyBorderStyle, PDFAnnotationKeyQuadPoints, nil]
        containsObject: name];
    [self _darlingSet: nil forKey: name reshaping: reshaping];
}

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
