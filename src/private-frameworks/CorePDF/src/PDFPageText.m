/*
 This file is part of Darling.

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

#import <CorePDF/PDFPageText.h>
#import "PDFTextFont.h"
#import <Onyx2D/O2PDFStream.h>
#include <math.h>

// Limits against hostile files, tested in tests/src/pdfkit_text.m.
#define PDFTextMaxFormDepth 16
static const NSUInteger PDFTextMaxForms = 4096;
static const NSUInteger PDFTextMaxOperators = 250000;
static const NSUInteger PDFTextMaxCharacters = 200000;
static const NSUInteger PDFTextMaxFonts = 256;
// The decoded bytes of forms, counted each time one is drawn.
static const size_t PDFTextMaxFormBytes = 64 << 20;

// Fractions of the font size: a baseline that moves further across the writing direction starts a
// new line, and a wider gap along it (or a jump back by more than a size) separates two words.
static const CGFloat PDFTextLineShift = 0.5;
static const CGFloat PDFTextWordGap = 0.15;

// Where a UTF-16 unit is: in page space, and in the frame of its text, which is page space
// turned back by the writing angle.
typedef struct {
    CGRect page, local;
    CGFloat angle;
} PDFTextBox;

typedef struct {
    CGAffineTransform ctm;
    CGFloat charSpace, wordSpace, scale, leading, size, rise;
    PDFTextFont *font; // owned by the reader
} TextState;

typedef struct {
    TextState state;
    CGAffineTransform textMatrix, lineMatrix;
    CGPDFOperatorTableRef table;
    NSMutableData *saved; // TextState for each q
    NSUInteger savedFloor;
    NSMutableDictionary *fonts;
    PDFTextShared shared;
    size_t formBytes;
    PDFTextFont *noFont;
    NSMutableString *string;
    NSMutableData *bounds;
    CGPDFDictionaryRef activeForms[PDFTextMaxFormDepth];
    NSUInteger depth, forms, operators, glyphs;
    BOOL stopped;
    // the end of the last glyph that had text
    BOOL hasPrevious;
    CGPoint end, endBottom, endTop;
    CGVector direction;
    CGFloat width, height; // the font size along the writing direction and across it
} Reader;

static BOOL popNumbers(CGPDFScannerRef scanner, CGFloat *numbers, int count)
{
    for (int i = count - 1; i >= 0; i--) {
        CGPDFReal number;
        if (!CGPDFScannerPopNumber(scanner, &number) || !isfinite(number))
            return NO;
        numbers[i] = number;
    }
    return YES;
}

static void appendUnit(Reader *r, unichar unit, PDFTextBox box)
{
    if ([r->string length] >= PDFTextMaxCharacters) {
        r->stopped = YES;
        return;
    }
    if (!isfinite(box.page.origin.x) || !isfinite(box.page.origin.y) || !isfinite(box.page.size.width) ||
            !isfinite(box.page.size.height))
        box = (PDFTextBox){ CGRectZero, CGRectZero, 0 };
    CFStringAppendCharacters((CFMutableStringRef)r->string, &unit, 1);
    [r->bounds appendBytes:&box length:sizeof(box)];
}

// The box of an inserted space or line break, in the frame of the text before it.
static PDFTextBox gapBox(Reader *r, CGRect bounds)
{
    CGFloat angle = atan2(r->direction.dy, r->direction.dx);
    return (PDFTextBox){ bounds, CGRectApplyAffineTransform(bounds, CGAffineTransformMakeRotation(-angle)), angle };
}

static CGRect boundsOfPoints(const CGPoint *points, int count)
{
    CGFloat minX = points[0].x, maxX = points[0].x, minY = points[0].y, maxY = points[0].y;
    for (int i = 1; i < count; i++) {
        minX = fmin(minX, points[i].x);
        maxX = fmax(maxX, points[i].x);
        minY = fmin(minY, points[i].y);
        maxY = fmax(maxY, points[i].y);
    }
    return CGRectMake(minX, minY, maxX - minX, maxY - minY);
}

// A space or a line break between the last glyph and one that starts at origin.
static void separate(Reader *r, unichar next, CGPoint origin, CGPoint bottom, CGPoint top, CGFloat width,
    CGFloat height)
{
    NSUInteger length = [r->string length];
    if (!r->hasPrevious || length == 0)
        return;
    NSCharacterSet *white = [NSCharacterSet whitespaceAndNewlineCharacterSet];
    unichar last = [r->string characterAtIndex:length - 1];
    CGFloat dx = origin.x - r->end.x, dy = origin.y - r->end.y;
    CGFloat along = dx * r->direction.dx + dy * r->direction.dy;
    CGFloat across = fabs(dx * r->direction.dy - dy * r->direction.dx);
    CGFloat em = fmax(width, r->width);
    CGFloat size = fmax(height, r->height);
    CGPoint corners[4] = { r->endBottom, r->endTop, bottom, top };
    if (across > PDFTextLineShift * size) {
        if (last != '\n')
            appendUnit(r, '\n', gapBox(r, boundsOfPoints(corners, 2)));
    } else if ((along > PDFTextWordGap * em || along < -em) && ![white characterIsMember:last] &&
            ![white characterIsMember:next]) {
        appendUnit(r, ' ', gapBox(r, boundsOfPoints(corners, 4)));
    }
}

static void moveAlong(Reader *r, CGFloat distance)
{
    r->textMatrix = CGAffineTransformConcat(CGAffineTransformMakeTranslation(distance, 0), r->textMatrix);
}

// The advance of 9.4.4.
static void showString(Reader *r, CGPDFStringRef string)
{
    const uint8_t *bytes = CGPDFStringGetBytePtr(string);
    size_t length = CGPDFStringGetLength(string);
    PDFTextFont *font = r->state.font;
    CGFloat ascent = [font ascent], descent = [font descent];
    for (size_t i = 0; i < length && !r->stopped; ) {
        if (++r->glyphs > PDFTextMaxCharacters) {
            r->stopped = YES;
            break;
        }
        uint32_t code;
        size_t taken = [font readCode:&code bytes:bytes + i length:length - i];
        i += taken;
        CGFloat width = [font widthForCode:code];
        NSString *text = [font stringForCode:code];
        CGAffineTransform rendering = CGAffineTransformConcat(CGAffineTransformConcat(
            CGAffineTransformMake(r->state.size * r->state.scale, 0, 0, r->state.size, 0, r->state.rise),
            r->textMatrix), r->state.ctm);
        if ([text length] > 0) {
            CGPoint origin = CGPointApplyAffineTransform(CGPointZero, rendering);
            CGFloat emWidth = hypot(rendering.a, rendering.b), height = hypot(rendering.c, rendering.d);
            separate(r, [text characterAtIndex:0], origin,
                CGPointApplyAffineTransform(CGPointMake(0, descent), rendering),
                CGPointApplyAffineTransform(CGPointMake(0, ascent), rendering), emWidth, height);
            CGRect glyph = CGRectMake(0, descent, width, ascent - descent);
            CGFloat angle = atan2(rendering.b, rendering.a);
            PDFTextBox box = { CGRectApplyAffineTransform(glyph, rendering),
                CGRectApplyAffineTransform(glyph,
                    CGAffineTransformConcat(rendering, CGAffineTransformMakeRotation(-angle))),
                angle };
            for (NSUInteger u = 0; u < [text length] && !r->stopped; u++)
                appendUnit(r, [text characterAtIndex:u], box);
            r->hasPrevious = YES;
            r->endBottom = CGPointApplyAffineTransform(CGPointMake(width, descent), rendering);
            r->endTop = CGPointApplyAffineTransform(CGPointMake(width, ascent), rendering);
            r->direction = emWidth > 0 ? CGVectorMake(rendering.a / emWidth, rendering.b / emWidth) : CGVectorMake(1, 0);
            r->width = emWidth;
            r->height = height;
        }
        CGFloat wordSpace = taken == 1 && code == 32 ? r->state.wordSpace : 0;
        moveAlong(r, (width * r->state.size + r->state.charSpace + wordSpace) * r->state.scale);
        // Gaps are measured from where the pen is now: character and word spacing are none.
        if ([text length] > 0)
            r->end = CGPointApplyAffineTransform(CGPointMake(0, r->state.rise),
                CGAffineTransformConcat(r->textMatrix, r->state.ctm));
    }
}

static void moveLine(Reader *r, CGFloat x, CGFloat y)
{
    r->lineMatrix = CGAffineTransformConcat(CGAffineTransformMakeTranslation(x, y), r->lineMatrix);
    r->textMatrix = r->lineMatrix;
}

static void showPoppedString(CGPDFScannerRef scanner, Reader *r)
{
    CGPDFStringRef string;
    if (CGPDFScannerPopString(scanner, &string))
        showString(r, string);
}

// An operator callback: counted against the limit, and no exception gets into the scanner.
#define OPERATOR(function) \
    static void function(CGPDFScannerRef scanner, Reader *r); \
    static void function##Callback(CGPDFScannerRef scanner, void *info) \
    { \
        Reader *r = info; \
        if (r->stopped || ++r->operators > PDFTextMaxOperators) { \
            r->stopped = YES; \
            return; \
        } \
        @try { \
            function(scanner, r); \
        } @catch (id exception) { \
            NSLog(@"PDFKit: reading the text of a page: %@", exception); \
            r->stopped = YES; \
        } \
    } \
    static void function(CGPDFScannerRef scanner, Reader *r)

OPERATOR(saveState)
{
    [r->saved appendBytes:&r->state length:sizeof(r->state)];
}

OPERATOR(restoreState)
{
    NSUInteger count = [r->saved length] / sizeof(r->state);
    if (count <= r->savedFloor)
        return;
    [r->saved getBytes:&r->state range:NSMakeRange((count - 1) * sizeof(r->state), sizeof(r->state))];
    [r->saved setLength:(count - 1) * sizeof(r->state)];
}

OPERATOR(concatMatrix)
{
    CGFloat m[6];
    if (popNumbers(scanner, m, 6))
        r->state.ctm = CGAffineTransformConcat(CGAffineTransformMake(m[0], m[1], m[2], m[3], m[4], m[5]), r->state.ctm);
}

OPERATOR(beginText)
{
    r->textMatrix = r->lineMatrix = CGAffineTransformIdentity;
}

OPERATOR(setFont)
{
    CGFloat size;
    const char *name;
    if (!popNumbers(scanner, &size, 1) || !CGPDFScannerPopName(scanner, &name))
        return;
    r->state.size = size;
    r->state.font = r->noFont;
    CGPDFObjectRef object = CGPDFContentStreamGetResource(CGPDFScannerGetContentStream(scanner), "Font", name);
    CGPDFDictionaryRef dictionary;
    if (object == NULL || !CGPDFObjectGetValue(object, kCGPDFObjectTypeDictionary, &dictionary))
        return;
    NSValue *key = [NSValue valueWithPointer:dictionary];
    PDFTextFont *font = [r->fonts objectForKey:key];
    if (font == nil && [r->fonts count] < PDFTextMaxFonts) {
        font = [[[PDFTextFont alloc] initWithDictionary:dictionary shared:&r->shared] autorelease];
        [r->fonts setObject:font forKey:key];
    }
    if (font != nil)
        r->state.font = font;
}

OPERATOR(moveText)
{
    CGFloat t[2];
    if (popNumbers(scanner, t, 2))
        moveLine(r, t[0], t[1]);
}

OPERATOR(moveTextSetLeading)
{
    CGFloat t[2];
    if (popNumbers(scanner, t, 2)) {
        r->state.leading = -t[1];
        moveLine(r, t[0], t[1]);
    }
}

OPERATOR(setTextMatrix)
{
    CGFloat m[6];
    if (popNumbers(scanner, m, 6))
        r->textMatrix = r->lineMatrix = CGAffineTransformMake(m[0], m[1], m[2], m[3], m[4], m[5]);
}

OPERATOR(nextLine)
{
    moveLine(r, 0, -r->state.leading);
}

OPERATOR(setCharSpace)
{
    popNumbers(scanner, &r->state.charSpace, 1);
}

OPERATOR(setWordSpace)
{
    popNumbers(scanner, &r->state.wordSpace, 1);
}

OPERATOR(setScale)
{
    CGFloat percent;
    if (popNumbers(scanner, &percent, 1))
        r->state.scale = percent / 100;
}

OPERATOR(setLeading)
{
    popNumbers(scanner, &r->state.leading, 1);
}

OPERATOR(setRise)
{
    popNumbers(scanner, &r->state.rise, 1);
}

OPERATOR(showText)
{
    showPoppedString(scanner, r);
}

OPERATOR(showTextNextLine)
{
    moveLine(r, 0, -r->state.leading);
    showPoppedString(scanner, r);
}

OPERATOR(showTextWithSpacing)
{
    CGPDFStringRef string;
    CGFloat spacing[2];
    if (!CGPDFScannerPopString(scanner, &string) || !popNumbers(scanner, spacing, 2))
        return;
    r->state.wordSpace = spacing[0];
    r->state.charSpace = spacing[1];
    moveLine(r, 0, -r->state.leading);
    showString(r, string);
}

OPERATOR(showTextArray)
{
    CGPDFArrayRef array;
    if (!CGPDFScannerPopArray(scanner, &array))
        return;
    for (size_t i = 0; i < CGPDFArrayGetCount(array) && !r->stopped; i++) {
        CGPDFStringRef string;
        CGPDFReal number;
        if (CGPDFArrayGetString(array, i, &string))
            showString(r, string);
        else if (CGPDFArrayGetNumber(array, i, &number) && isfinite(number))
            moveAlong(r, -number / 1000 * r->state.size * r->state.scale);
    }
}

static void scanContent(Reader *r, CGPDFContentStreamRef content)
{
    CGPDFScannerRef scanner = CGPDFScannerCreate(content, r->table, r);
    @try {
        CGPDFScannerScan(scanner);
    } @finally {
        CGPDFScannerRelease(scanner);
    }
}

// Do, for a form XObject (8.10). A form that is being read is not entered again.
OPERATOR(drawObject)
{
    const char *name, *subtype;
    if (!CGPDFScannerPopName(scanner, &name))
        return;
    CGPDFContentStreamRef parent = CGPDFScannerGetContentStream(scanner);
    CGPDFObjectRef object = CGPDFContentStreamGetResource(parent, "XObject", name);
    CGPDFStreamRef stream;
    if (object == NULL || !CGPDFObjectGetValue(object, kCGPDFObjectTypeStream, &stream))
        return;
    CGPDFDictionaryRef dictionary = CGPDFStreamGetDictionary(stream);
    if (!CGPDFDictionaryGetName(dictionary, "Subtype", &subtype) || strcmp(subtype, "Form") != 0 ||
            r->depth >= PDFTextMaxFormDepth || r->forms >= PDFTextMaxForms)
        return;
    for (NSUInteger i = 0; i < r->depth; i++) {
        if (r->activeForms[i] == dictionary)
            return;
    }
    // What the scanner will parse, all filters decoded. The stream keeps it.
    r->formBytes += [[(O2PDFStream *)stream data] length];
    if (r->formBytes > PDFTextMaxFormBytes) {
        r->stopped = YES;
        return;
    }

    TextState state = r->state;
    CGAffineTransform textMatrix = r->textMatrix, lineMatrix = r->lineMatrix;
    NSUInteger savedFloor = r->savedFloor;
    r->savedFloor = [r->saved length] / sizeof(r->state);
    CGPDFArrayRef matrix;
    if (CGPDFDictionaryGetArray(dictionary, "Matrix", &matrix)) {
        CGPDFReal m[6];
        int count = 0;
        while (count < 6 && CGPDFArrayGetNumber(matrix, count, &m[count]) && isfinite(m[count]))
            count++;
        if (count == 6)
            r->state.ctm = CGAffineTransformConcat(CGAffineTransformMake(m[0], m[1], m[2], m[3], m[4], m[5]), r->state.ctm);
    }
    CGPDFDictionaryRef resources = NULL;
    CGPDFDictionaryGetDictionary(dictionary, "Resources", &resources);
    CGPDFContentStreamRef content = CGPDFContentStreamCreateWithStream(stream, resources, parent);
    r->forms++;
    r->activeForms[r->depth++] = dictionary;
    @try {
        scanContent(r, content);
    } @finally {
        CGPDFContentStreamRelease(content);
        r->depth--;
        [r->saved setLength:r->savedFloor * sizeof(r->state)];
        r->savedFloor = savedFloor;
        r->state = state;
        r->textMatrix = textMatrix;
        r->lineMatrix = lineMatrix;
    }
}

static CGPDFOperatorTableRef createOperatorTable(void)
{
    static const struct { const char *name; CGPDFOperatorCallback callback; } operators[] = {
        {"q", saveStateCallback}, {"Q", restoreStateCallback}, {"cm", concatMatrixCallback},
        {"BT", beginTextCallback}, {"Tf", setFontCallback}, {"Td", moveTextCallback},
        {"TD", moveTextSetLeadingCallback}, {"Tm", setTextMatrixCallback}, {"T*", nextLineCallback},
        {"Tc", setCharSpaceCallback}, {"Tw", setWordSpaceCallback}, {"Tz", setScaleCallback},
        {"TL", setLeadingCallback}, {"Ts", setRiseCallback}, {"Tj", showTextCallback},
        {"TJ", showTextArrayCallback}, {"'", showTextNextLineCallback},
        {"\"", showTextWithSpacingCallback}, {"Do", drawObjectCallback},
    };
    CGPDFOperatorTableRef table = CGPDFOperatorTableCreate();
    for (size_t i = 0; i < sizeof(operators) / sizeof(operators[0]); i++)
        CGPDFOperatorTableSetCallback(table, operators[i].name, operators[i].callback);
    return table;
}

@implementation PDFPageText

- (instancetype)initWithPage:(CGPDFPageRef)page
{
    if (!(self = [super init]))
        return nil;
    Reader reader = {
        .state = { .ctm = CGAffineTransformIdentity, .scale = 1 },
        .textMatrix = CGAffineTransformIdentity,
        .lineMatrix = CGAffineTransformIdentity,
    };
    @autoreleasepool {
        reader.string = [NSMutableString string];
        reader.bounds = [NSMutableData data];
        reader.saved = [NSMutableData data];
        reader.fonts = [NSMutableDictionary dictionary];
        reader.shared.cMaps = [NSMutableDictionary dictionary];
        reader.noFont = [[[PDFTextFont alloc] initWithDictionary:NULL shared:&reader.shared] autorelease];
        reader.state.font = reader.noFont;
        reader.table = createOperatorTable();
        CGPDFContentStreamRef content = NULL;
        @try {
            content = CGPDFContentStreamCreateWithPage(page);
            scanContent(&reader, content);
        } @catch (NSException *exception) {
            // what was read so far stays
            NSLog(@"PDFKit: reading the text of a page: %@", exception);
        } @finally {
            CGPDFContentStreamRelease(content);
            CGPDFOperatorTableRelease(reader.table);
        }
        _string = [reader.string copy];
        _bounds = [reader.bounds copy];
    }
    return self;
}

- (void)dealloc
{
    [_string release];
    [_bounds release];
    [super dealloc];
}

- (NSString *)string
{
    return _string;
}

- (PDFTextBox)_boxAtIndex:(NSUInteger)index
{
    if (index >= [_bounds length] / sizeof(PDFTextBox))
        return (PDFTextBox){ CGRectZero, CGRectZero, 0 };
    return ((const PDFTextBox *)[_bounds bytes])[index];
}

- (CGRect)boundsAtIndex:(NSUInteger)index
{
    return [self _boxAtIndex:index].page;
}

- (CGRect)textBoundsAtIndex:(NSUInteger)index
{
    return [self _boxAtIndex:index].local;
}

- (CGFloat)angleAtIndex:(NSUInteger)index
{
    return [self _boxAtIndex:index].angle;
}

@end
