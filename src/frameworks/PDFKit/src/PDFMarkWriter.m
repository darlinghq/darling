// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Darling Developers
// Text markup annotations (ISO 32000-1, 12.5.6.10) with an appearance stream (12.5.5), appended to the opened file as
// an incremental update (7.5.6). Each mark is a new object; of what the file has, only the dictionary of its page is
// written again, with the new references behind the entries of /Annots, which are kept as they are.

#import "PDFMarkWriter.h"
#import "PDFMarkShape.h"
#import "PDFLimits.h"
#import <Onyx2D/O2PDFArray.h>
#import <Onyx2D/O2PDFDictionary.h>
#import <Onyx2D/O2PDFDocument.h>
#import <Onyx2D/O2PDFObject_Integer.h>
#import <Onyx2D/O2PDFObject_Name.h>
#import <Onyx2D/O2PDFObject_R.h>
#import <Onyx2D/O2PDFObject_Real.h>
#import <Onyx2D/O2PDFPage.h>
#import <Onyx2D/O2PDFStream.h>
#import <Onyx2D/O2PDFString.h>
#import <Onyx2D/O2PDFUpdate.h>

// GUESS: far deeper than a real page tree is.
static const int maximumTreeDepth = 64;
// GUESS: far more annotations than a real file has.
static const NSUInteger maximumEntriesWritten = 1000000;

@implementation DarlingPDFMark

- (void)dealloc
{
    [subtype release];
    [quads release];
    [contents release];
    [userName release];
    [date release];
    [super dealloc];
}

@end

static id fail(NSString **reason, NSString *text)
{
    *reason = text;
    return nil;
}

// A certification signature says which changes the file allows (12.8.2.2); only 3 allows annotations.
static BOOL allowsAnnotations(O2PDFDictionary *catalog)
{
    O2PDFDictionary *permissions, *signature, *transform, *parameters;
    O2PDFArray *references;
    O2PDFObject *certification = [catalog getDictionaryForKey: "Perms" value: &permissions]
        ? [permissions rawObjectForKey: "DocMDP"] : nil;
    if (certification == nil)
        return YES;
    // 2 when not said
    O2PDFInteger level = 2;
    if ([permissions getDictionaryForKey: "DocMDP" value: &signature] &&
        [signature getArrayForKey: "Reference" value: &references]) {
        for (NSUInteger i = 0; i < [references count]; i++) {
            const char *method;
            if ([references getDictionaryAtIndex: i value: &transform] &&
                [transform getNameForKey: "TransformMethod" value: &method] && strcmp(method, "DocMDP") == 0 &&
                [transform getDictionaryForKey: "TransformParams" value: &parameters])
                [parameters getIntegerForKey: "P" value: &level];
        }
    }
    return level == 3;
}

// The references to the pages, in order. NO for a tree that is not sound; malformed input is bounded.
static BOOL collectPages(O2PDFObject *node, NSMutableArray *pages, NSUInteger limit, NSMutableIndexSet *nodes,
                         int depth)
{
    if (depth > maximumTreeDepth || [node objectTypeNoParsing] != O2PDFObjectType_R)
        return NO;
    O2PDFObject *object = [node realObject];
    O2PDFDictionary *dictionary;
    O2PDFArray *kids;
    if ([object objectType] != kO2PDFObjectTypeDictionary)
        return NO;
    dictionary = (O2PDFDictionary *) object;
    if (![dictionary getArrayForKey: "Kids" value: &kids]) {
        if ([pages count] >= limit)
            return NO;
        [pages addObject: node];
        return YES;
    }
    NSUInteger number = [(O2PDFObject_R *) node objectNumber];
    if ([nodes containsIndex: number])
        return NO;
    [nodes addIndex: number];
    for (NSUInteger i = 0; i < [kids count]; i++) {
        if (!collectPages([kids objectAtIndex: i], pages, limit, nodes, depth + 1))
            return NO;
    }
    return YES;
}

// A file holds no more than this of what a program computed.
static double rounded(double value)
{
    return round(value * 10000) / 10000;
}

static O2PDFArray *numberArray(const CGFloat *numbers, NSUInteger count)
{
    O2PDFArray *array = [O2PDFArray pdfArray];
    for (NSUInteger i = 0; i < count; i++)
        [array addNumber: rounded(numbers[i])];
    return array;
}

// A text string (7.9.2): the bytes of ASCII text, else UTF-16BE behind a byte order mark.
static O2PDFString *textString(NSString *text)
{
    NSUInteger length = [text length], i = 0;
    while (i < length) {
        unichar c = [text characterAtIndex: i];
        if (c > 126 || (c < 32 && c != '\t' && c != '\n' && c != '\r'))
            break;
        i++;
    }
    BOOL plain = i == length;
    NSMutableData *bytes = [NSMutableData data];
    if (!plain)
        [bytes appendBytes: "\xfe\xff" length: 2];
    for (i = 0; i < length; i++) {
        unichar c = [text characterAtIndex: i];
        unsigned char pair[2] = {c >> 8, c & 0xff};
        if (plain)
            [bytes appendBytes: pair + 1 length: 1];
        else
            [bytes appendBytes: pair length: 2];
    }
    return [O2PDFString pdfObjectWithBytes: [bytes bytes] length: [bytes length]];
}

// The form that shows the mark, in page space: its box is the rectangle of the annotation, which is widened to hold
// what is painted, since a viewer clips to it.
static O2PDFStream *appearance(DarlingPDFMark *mark)
{
    BOOL highlight = [mark->subtype isEqualToString: @"Highlight"];
    NSMutableData *content = [NSMutableData data];
    NSUInteger painted = 0;
    char line[320];
    // The colour is written as integers of a ten thousandth, so that no locale changes the decimal point.
    int c[3];
    for (int i = 0; i < 3; i++)
        c[i] = (int) (mark->color[i] * 10000 + 0.5);
    snprintf(line, sizeof(line), "/G gs %d.%04d %d.%04d %d.%04d rg\n", c[0] / 10000, c[0] % 10000, c[1] / 10000,
             c[1] % 10000, c[2] / 10000, c[2] % 10000);
    [content appendBytes: line length: strlen(line)];
    for (NSUInteger q = 0; q + 8 <= [mark->quads count]; q += 8) {
        CGPoint quad[4], shape[4];
        for (int i = 0; i < 4; i++)
            quad[i] = CGPointMake([[mark->quads objectAtIndex: q + 2 * i] doubleValue],
                                  [[mark->quads objectAtIndex: q + 2 * i + 1] doubleValue]);
        if (!DarlingPDFMarkShape(highlight, [mark->subtype isEqualToString: @"StrikeOut"], quad, shape))
            continue;
        for (int i = 0; i < 4; i++) {
            mark->rect[0] = MIN(mark->rect[0], shape[i].x), mark->rect[1] = MIN(mark->rect[1], shape[i].y);
            mark->rect[2] = MAX(mark->rect[2], shape[i].x), mark->rect[3] = MAX(mark->rect[3], shape[i].y);
        }
        static const int order[4] = {0, 1, 3, 2};
        for (int i = 0; i < 4; i++) {
            long long x = llround(shape[order[i]].x * 10000), y = llround(shape[order[i]].y * 10000);
            snprintf(line, sizeof(line), "%s%lld.%04lld %s%lld.%04lld %c\n", x < 0 ? "-" : "", llabs(x) / 10000,
                     llabs(x) % 10000, y < 0 ? "-" : "", llabs(y) / 10000, llabs(y) % 10000, i == 0 ? 'm' : 'l');
            [content appendBytes: line length: strlen(line)];
        }
        [content appendBytes: "h\n" length: 2];
        painted++;
    }
    if (painted == 0 || !(mark->rect[2] > mark->rect[0] && mark->rect[3] > mark->rect[1]))
        return nil;
    // one path, filled once: where two quadrilaterals overlap, the colour is not multiplied twice
    [content appendBytes: "f\n" length: 2];

    O2PDFStream *stream = [O2PDFStream pdfStreamWithData: content];
    O2PDFDictionary *form = [stream dictionary];
    O2PDFDictionary *state = [O2PDFDictionary pdfDictionary];
    O2PDFDictionary *states = [O2PDFDictionary pdfDictionary];
    O2PDFDictionary *resources = [O2PDFDictionary pdfDictionary];
    [state setNameForKey: "BM" value: highlight ? "Multiply" : "Normal"];
    [state setNumberForKey: "ca" value: rounded(mark->color[3])];
    [states setObjectForKey: "G" value: state];
    [resources setObjectForKey: "ExtGState" value: states];
    [form setNameForKey: "Type" value: "XObject"];
    [form setNameForKey: "Subtype" value: "Form"];
    [form setObjectForKey: "BBox" value: numberArray(mark->rect, 4)];
    [form setObjectForKey: "Resources" value: resources];
    return stream;
}

static O2PDFDictionary *annotationDictionary(DarlingPDFMark *mark, O2PDFObject_R *page, O2PDFObject_R *form)
{
    O2PDFDictionary *dictionary = [O2PDFDictionary pdfDictionary];
    O2PDFDictionary *appearances = [O2PDFDictionary pdfDictionary];
    CGFloat quads[8];
    O2PDFArray *points = [O2PDFArray pdfArray];
    for (NSUInteger q = 0; q + 8 <= [mark->quads count]; q += 8) {
        for (int i = 0; i < 8; i++) {
            quads[i] = [[mark->quads objectAtIndex: q + i] doubleValue];
            [points addNumber: rounded(quads[i])];
        }
    }
    [dictionary setNameForKey: "Type" value: "Annot"];
    [dictionary setNameForKey: "Subtype" value: [mark->subtype UTF8String]];
    [dictionary setObjectForKey: "Rect" value: numberArray(mark->rect, 4)];
    [dictionary setObjectForKey: "QuadPoints" value: points];
    [dictionary setObjectForKey: "C" value: numberArray(mark->color, 3)];
    if (mark->color[3] < 1)
        [dictionary setNumberForKey: "CA" value: rounded(mark->color[3])];
    [dictionary setIntegerForKey: "F" value: mark->flags];
    [dictionary setObjectForKey: "P" value: page];
    if (mark->contents != nil)
        [dictionary setObjectForKey: "Contents" value: textString(mark->contents)];
    if (mark->userName != nil)
        [dictionary setObjectForKey: "T" value: textString(mark->userName)];
    if (mark->date != nil)
        [dictionary setObjectForKey: "M" value: textString(mark->date)];
    [appearances setObjectForKey: "N" value: form];
    [dictionary setObjectForKey: "AP" value: appearances];
    return dictionary;
}

static void copyEntry(const char *key, O2PDFObject *value, void *info)
{
    [(O2PDFDictionary *) info setObjectForKey: key value: value];
}

// The page's /Annots as the file writes it, direct or not; empty without one, nil for what is no array and for a page
// that lists it twice: a save would put one of the two in place of both.
// hasDoubledKey: comes with darling-cocotron's Onyx2D. Against one without it the build is to fail here, not to leave
// the question out.
#pragma clang diagnostic push
#pragma clang diagnostic error "-Wobjc-method-access"
static O2PDFArray *annotationsOfPage(O2PDFDictionary *page)
{
    O2PDFArray *annotations;
    // asked of the dictionary as read: a copy of it holds each key once
    if ([page hasDoubledKey: "Annots"])
        return nil;
    O2PDFObject *raw = [page rawObjectForKey: "Annots"];
    // A reference that our parser cannot resolve is not taken for null: with a wrong offset in the table other readers
    // find the array, and the annotations in it would be gone after a save.
    if (raw == nil || [raw objectTypeNoParsing] == kO2PDFObjectTypeNull)
        return [O2PDFArray pdfArray];
    return [page getArrayForKey: "Annots" value: &annotations] ? annotations : nil;
}
#pragma clang diagnostic pop

// Adds the marks of one page to the update. Returns how many entries /Annots had before, or -1 with the reason.
static long addToPage(O2PDFDocument *document, O2PDFUpdate *update, O2PDFObject_R *pageReference, NSArray *marks,
                      NSUInteger *room, NSString **reason)
{
    O2PDFDictionary *page = (O2PDFDictionary *) [pageReference realObject];
    O2PDFArray *before = annotationsOfPage(page);
    if (before == nil) {
        *reason = @"a page of the file is damaged (/Annots)";
        return -1;
    }
    // malformed input is bounded
    if ([before count] > *room) {
        *reason = @"the file has too many annotations to be saved";
        return -1;
    }
    if ([before count] + [marks count] > DarlingPDFMaximumAnnotationsOfPage) {
        *reason = @"a page has more annotations than are read, so the added ones would be lost";
        return -1;
    }
    *room -= [before count];
    O2PDFArray *annotations = [O2PDFArray pdfArray];
    for (NSUInteger i = 0; i < [before count]; i++)
        [annotations addObject: [before objectAtIndex: i]];
    for (DarlingPDFMark *mark in marks) {
        O2PDFStream *form = appearance(mark);
        if (form == nil) {
            *reason = @"a mark has no area to show";
            return -1;
        }
        O2PDFInteger formNumber = [update reserveObjectNumber], markNumber = [update reserveObjectNumber];
        O2PDFObject_R *formReference = [O2PDFObject_R pdfObjectWithNumber: formNumber generation: 0
                                                                     xref: [document xref]];
        [update setObject: form forNumber: formNumber];
        [update setObject: annotationDictionary(mark, pageReference, formReference) forNumber: markNumber];
        [annotations addObject: [O2PDFObject_R pdfObjectWithNumber: markNumber generation: 0 xref: [document xref]]];
    }
    O2PDFDictionary *replaced = [O2PDFDictionary pdfDictionary];
    [page applyRawFunction: copyEntry info: replaced];
    [replaced setObjectForKey: "Annots" value: annotations];
    [update setObject: replaced forNumber: [pageReference objectNumber]];
    return [before count];
}

// Whether the written file, opened again, has the mark at this place of the page's /Annots.
static BOOL reads(O2PDFDictionary *page, NSUInteger index, DarlingPDFMark *mark)
{
    O2PDFArray *annotations, *rect, *points;
    O2PDFDictionary *dictionary, *appearances;
    O2PDFStream *form;
    const char *subtype;
    O2PDFReal number;
    if (![page getArrayForKey: "Annots" value: &annotations] ||
        ![annotations getDictionaryAtIndex: index value: &dictionary] ||
        ![dictionary getNameForKey: "Subtype" value: &subtype] || strcmp(subtype, [mark->subtype UTF8String]) != 0 ||
        ![dictionary getArrayForKey: "Rect" value: &rect] || [rect count] != 4 ||
        ![dictionary getArrayForKey: "QuadPoints" value: &points] || [points count] != [mark->quads count] ||
        ![dictionary getDictionaryForKey: "AP" value: &appearances] ||
        ![appearances getStreamForKey: "N" value: &form])
        return NO;
    for (NSUInteger i = 0; i < 4; i++) {
        if (![rect getNumberAtIndex: i value: &number] || fabs(number - mark->rect[i]) > 0.01)
            return NO;
    }
    for (NSUInteger i = 0; i < [points count]; i++) {
        if (![points getNumberAtIndex: i value: &number] ||
            fabs(number - [[mark->quads objectAtIndex: i] doubleValue]) > 0.01)
            return NO;
    }
    return YES;
}

NSData *DarlingPDFWriteMarks(O2PDFDocument *document, NSArray *marks, NSString **reason)
{
    O2PDFUpdate *update = [[[O2PDFUpdate alloc] initWithDocument: document] autorelease];
    if (update == nil)
        return fail(reason, [document encryptDictionary] != nil
            ? @"the file is encrypted" : @"the file cannot be extended");
    if (!allowsAnnotations([document catalog]))
        return fail(reason, @"the file is signed and its signature does not allow annotations");

    NSMutableArray *pages = [NSMutableArray array];
    NSUInteger count = [document pageCount];
    if (!collectPages([[document catalog] rawObjectForKey: "Pages"], pages, count, [NSMutableIndexSet indexSet], 0) || [pages count] != count)
        return fail(reason, @"the file's page tree is damaged");

    // by page index, in the order the marks were given
    NSMutableDictionary *byPage = [NSMutableDictionary dictionary];
    NSMutableArray *marked = [NSMutableArray array];
    for (DarlingPDFMark *mark in marks) {
        NSNumber *key = [NSNumber numberWithUnsignedInteger: mark->pageIndex];
        NSMutableArray *list = [byPage objectForKey: key];
        if (list == nil) {
            if (mark->pageIndex >= count)
                return fail(reason, @"a mark is on a page the file does not have");
            list = [NSMutableArray array];
            [byPage setObject: list forKey: key];
            [marked addObject: key];
        }
        [list addObject: mark];
    }

    NSMutableArray *had = [NSMutableArray array];
    NSUInteger room = maximumEntriesWritten;
    for (NSNumber *key in marked) {
        NSUInteger index = [key unsignedIntegerValue];
        O2PDFObject_R *reference = [pages objectAtIndex: index];
        NSUInteger uses = 0;
        for (O2PDFObject_R *other in pages)
            uses += [other objectNumber] == [reference objectNumber];
        // the page that is shown, and no other one
        if (uses != 1 || [reference realObject] != (O2PDFObject *) [[document pageAtNumber: index + 1] dictionary])
            return fail(reason, @"the file's page tree is damaged");
        long before = addToPage(document, update, reference, [byPage objectForKey: key], &room, reason);
        if (before < 0)
            return nil;
        [had addObject: [NSNumber numberWithLong: before]];
    }

    NSData *data = [update data];
    if (data == nil)
        return fail(reason, @"the file cannot be extended");

    // A last look with the reader that will open it next.
    O2PDFDocument *written = [[[O2PDFDocument alloc] initWithData: data] autorelease];
    if (written == nil || [written pageCount] != (int) count)
        return fail(reason, @"the written file did not read back");
    for (NSUInteger m = 0; m < [marked count]; m++) {
        NSUInteger index = [[marked objectAtIndex: m] unsignedIntegerValue];
        NSArray *list = [byPage objectForKey: [marked objectAtIndex: m]];
        O2PDFDictionary *page = [[written pageAtNumber: index + 1] dictionary];
        NSUInteger first = [[had objectAtIndex: m] unsignedIntegerValue];
        for (NSUInteger i = 0; i < [list count]; i++) {
            if (!reads(page, first + i, [list objectAtIndex: i]))
                return fail(reason, @"the written file did not read back");
        }
    }
    return data;
}
