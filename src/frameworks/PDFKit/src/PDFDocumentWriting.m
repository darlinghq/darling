// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Darling Developers
// Saving. What can be written is the opened file with the text markups added since, as an incremental update; every
// other change is refused, and the file on disk stays as it is. Opening or closing an outline item is how it is shown,
// not a change. A mark taken away and added again is written where it was, not on top. Nothing is reset by a save, so
// each one is made from
// the opened bytes again: a file that another program changed meanwhile is overwritten, as by any save (NSDocument
// asks first). The one place that decides is -_darlingData:.
// Test: tests/src/pdfkit_save.m

#import <PDFKit/PDFAnnotation.h>
#import <PDFKit/PDFDocument.h>
#import <PDFKit/PDFPage.h>
#import <AppKit/NSColor.h>
#import <AppKit/NSGraphics.h>
#import <Onyx2D/O2PDFDocument.h>
#import <Onyx2D/O2PDFxref.h>
#import "PDFAnnotationInternal.h"
#import "PDFPageInternal.h"
#import "PDFMarkWriter.h"
#import "PDFLimits.h"
#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <sys/stat.h>
#include <unistd.h>

// A date as a file writes it (7.9.4), nil for one that cannot be. Computed here because time_t has 32 bits on i386.
static NSString *fileDate(NSDate *date)
{
    NSTimeInterval seconds = [date timeIntervalSince1970];
    if (!(fabs(seconds) < 2e11))
        return nil;
    long long when = (long long) floor(seconds);
    long long days = when / 86400 - (when % 86400 < 0), left = when - days * 86400;
    // the civil date of a day, counted in eras of 400 years that begin on 1 March
    long long z = days + 719468, era = (z >= 0 ? z : z - 146096) / 146097, dayOfEra = z - era * 146097;
    long long yearOfEra = (dayOfEra - dayOfEra / 1460 + dayOfEra / 36524 - dayOfEra / 146096) / 365;
    long long dayOfYear = dayOfEra - (365 * yearOfEra + yearOfEra / 4 - yearOfEra / 100);
    long long month = (5 * dayOfYear + 2) / 153, day = dayOfYear - (153 * month + 2) / 5 + 1;
    month += month < 10 ? 3 : -9;
    long long year = yearOfEra + era * 400 + (month <= 2);
    if (year < 0 || year > 9999)
        return nil;
    return [NSString stringWithFormat: @"D:%04d%02d%02d%02d%02d%02dZ", (int) year, (int) month, (int) day,
        (int) (left / 3600), (int) (left / 60 % 60), (int) (left % 60)];
}

// The mark an added annotation stands for, or nil with why it cannot be saved.
static DarlingPDFMark *markOfAnnotation(PDFAnnotation *annotation, NSUInteger pageIndex, NSString **reason)
{
    NSString *type = [annotation type];
    if (![[NSArray arrayWithObjects: @"Highlight", @"Underline", @"StrikeOut", nil] containsObject: type]) {
        *reason = @"only highlights, underlines and strikeouts can be saved so far";
        return nil;
    }
    // Whether Preview adds pop-ups or further keys to its marks has not been watched (T0); a save with one fails.
    NSArray *written = [NSArray arrayWithObjects: PDFAnnotationKeySubtype, PDFAnnotationKeyRect,
        PDFAnnotationKeyQuadPoints, PDFAnnotationKeyColor, PDFAnnotationKeyContents, PDFAnnotationKeyTextLabel,
        PDFAnnotationKeyDate, PDFAnnotationKeyFlags, nil];
    NSDictionary *values = [annotation _darlingValues];
    for (NSString *key in values) {
        if (![written containsObject: key]) {
            *reason = [NSString stringWithFormat: @"a mark has a property that cannot be saved so far (%@)", key];
            return nil;
        }
    }

    // only -initWithBounds:forType:withProperties: takes a value of another type
    for (NSString *key in [NSArray arrayWithObjects: PDFAnnotationKeyContents, PDFAnnotationKeyTextLabel,
            PDFAnnotationKeyFlags, nil]) {
        id value = [values objectForKey: key];
        Class class = [key isEqualToString: PDFAnnotationKeyFlags] ? [NSNumber class] : [NSString class];
        if (value && ![value isKindOfClass: class]) {
            *reason = [NSString stringWithFormat: @"a mark has a %@ of a wrong type", key];
            return nil;
        }
    }

    DarlingPDFMark *mark = [[[DarlingPDFMark alloc] init] autorelease];
    mark->pageIndex = pageIndex;
    mark->subtype = [type copy];
    mark->flags = [annotation flags] & 0xffffffffu;
    mark->contents = [[annotation contents] copy];
    mark->userName = [[annotation userName] copy];
    id date = [values objectForKey: PDFAnnotationKeyDate];
    if ([date isKindOfClass: [NSDate class]])
        date = fileDate(date);
    if ([values objectForKey: PDFAnnotationKeyDate] && ![date isKindOfClass: [NSString class]]) {
        *reason = @"a mark has a date that cannot be saved";
        return nil;
    }
    mark->date = [date copy];

    NSRect bounds = [annotation bounds];
    mark->rect[0] = NSMinX(bounds);
    mark->rect[1] = NSMinY(bounds);
    mark->rect[2] = NSMaxX(bounds);
    mark->rect[3] = NSMaxY(bounds);
    BOOL finite = isfinite(mark->rect[0]) && isfinite(mark->rect[1]) && isfinite(mark->rect[2]) && isfinite(mark->rect[3]);

    NSArray *points = [annotation quadrilateralPoints];
    // as the drawing code does: a mark without quadrilaterals marks its bounds
    if (![values objectForKey: PDFAnnotationKeyQuadPoints]) {
        points = [NSArray arrayWithObjects:
            [NSValue valueWithPoint: NSMakePoint(0, NSHeight(bounds))],
            [NSValue valueWithPoint: NSMakePoint(NSWidth(bounds), NSHeight(bounds))],
            [NSValue valueWithPoint: NSZeroPoint], [NSValue valueWithPoint: NSMakePoint(NSWidth(bounds), 0)], nil];
    }
    NSMutableArray *quads = [NSMutableArray array];
    for (NSValue *value in points) {
        NSPoint point = [value pointValue];
        double x = NSMinX(bounds) + point.x, y = NSMinY(bounds) + point.y;
        // far outside any page, and beyond what is written as a number
        finite = finite && fabs(x) < 1e9 && fabs(y) < 1e9;
        [quads addObject: [NSNumber numberWithDouble: x]];
        [quads addObject: [NSNumber numberWithDouble: y]];
    }
    if (!finite || [points count] == 0 || [points count] % 4 != 0) {
        *reason = @"a mark has no usable position";
        return nil;
    }
    mark->quads = [quads copy];

    NSColor *color = [annotation color];
    if (!color && ![values objectForKey: PDFAnnotationKeyColor])
        color = [type isEqualToString: @"Highlight"] ? [NSColor yellowColor] : [NSColor blackColor];
    color = [color colorUsingColorSpaceName: NSDeviceRGBColorSpace];
    if (!color) {
        *reason = @"a mark has no color that can be saved";
        return nil;
    }
    mark->color[0] = [color redComponent];
    mark->color[1] = [color greenComponent];
    mark->color[2] = [color blueComponent];
    mark->color[3] = [color alphaComponent];
    for (int i = 0; i < 4; i++) {
        if (!(mark->color[i] >= 0 && mark->color[i] <= 1)) {
            *reason = @"a mark has no color that can be saved";
            return nil;
        }
    }
    return mark;
}

@implementation PDFPage (DarlingWriting)

// Appends the marks added to this page; returns why the page cannot be saved, or nil.
- (NSString *)_darlingAddMarksTo:(NSMutableArray *)marks pageIndex:(NSUInteger)pageIndex
{
    if ([self _darlingIsTurned])
        return @"a page was turned, which cannot be saved so far";
    NSArray *read = _darlingState->read;
    // one whose annotations were never asked for has none added
    if (!read)
        return nil;
    NSArray *current = [self annotations];
    // by identity; a page may have very many
    NSHashTable *known = [NSHashTable hashTableWithOptions: NSPointerFunctionsObjectPointerPersonality];
    for (PDFAnnotation *annotation in current)
        [known addObject: annotation];
    for (PDFAnnotation *annotation in read) {
        if (![known containsObject: annotation])
            return @"an annotation of the file was removed, which cannot be saved so far";
        if (![annotation _darlingIsAsRead])
            return @"an annotation of the file was changed, which cannot be saved so far";
    }
    [known removeAllObjects];
    for (PDFAnnotation *annotation in read)
        [known addObject: annotation];
    for (PDFAnnotation *annotation in current) {
        if ([known containsObject: annotation])
            continue;
        if ([annotation _darlingIsFromFile])
            return @"an annotation was moved or copied from another page or document, which cannot be saved so far";
        NSString *reason = nil;
        DarlingPDFMark *mark = markOfAnnotation(annotation, pageIndex, &reason);
        if (!mark)
            return reason;
        [marks addObject: mark];
    }
    return nil;
}

@end

@implementation PDFDocument (Writing)

// Inside the lock of the reader. The opened bytes when nothing was changed; nil with why.
- (NSData *)_darlingData:(NSString **)reason
{
    if (!_documentRef) {
        *reason = @"a document that was not opened from a file or data cannot be saved so far";
        return nil;
    }
    O2PDFDocument *document = (O2PDFDocument *) _documentRef;
    NSMutableArray *marks = [NSMutableArray array];
    for (NSUInteger i = 0; i < [_pages count]; i++) {
        PDFPage *page = [_pages objectAtIndex: i];
        if ((id) page == [NSNull null])
            continue;
        *reason = [page _darlingAddMarksTo: marks pageIndex: i];
        if (*reason)
            return nil;
    }
    if (_reader->_outlineChanged || [self _darlingOutlineActionChanged]) {
        *reason = @"the table of contents was changed, which cannot be saved so far";
        return nil;
    }
    // what a locked document had cannot be read, so whatever was set on it counts
    if (_attributesLoaded && ([self isLocked] || ![_attributes isEqual: [self _darlingFileAttributes]])) {
        *reason = @"the document's information was changed, which cannot be saved so far";
        return nil;
    }
    // the added marks come last, so a file that is not read to the end would lose them when it is opened again
    const unsigned left = 1u << DarlingPDFLimitDocumentAnnotations | 1u << DarlingPDFLimitValues
        | 1u << DarlingPDFLimitBytes;
    if ([marks count] && (_reader->_limitsLogged & left)) {
        *reason = @"the document has more annotations than are read, so the added ones would be lost";
        return nil;
    }
    return [marks count] ? DarlingPDFWriteMarks(document, marks, reason) : [[document xref] data];
}

- (NSData *)dataRepresentationWithOptions:(NSDictionary *)options
{
    NSString *reason = nil;
    NSData *data = nil;
    for (NSString *key in options) {
        id value = [options objectForKey: key];
        // appending is what is done; an option that is switched off asks for nothing
        if (![key isEqualToString: kPDFDocumentWriteOption_UseAppendMode]
                && !([value isKindOfClass: [NSNumber class]] && ![value boolValue]))
            reason = [NSString stringWithFormat: @"the write option %@ is not supported", key];
    }
    if (!reason) {
        @synchronized (_reader) {
            @try {
                data = [self _darlingData: &reason];
            } @catch (NSException *exception) {
                // what is read on the way may be broken
                reason = [NSString stringWithFormat: @"the file could not be read: %@", exception];
            }
        }
    }
    if (!data)
        NSLog(@"PDFKit: the document was not saved: %@", reason);
    return data;
}

- (NSData *)dataRepresentation
{
    return [self dataRepresentationWithOptions: nil];
}

// A file that exists is replaced by one written beside it (the replacement keeps its permissions); a link keeps
// leading to it. NSDocument
// gives a path where nothing is yet and replaces the original itself.
static BOOL writeFile(NSData *data, NSString *path, NSString **reason)
{
    struct stat info;
    path = [path stringByResolvingSymlinksInPath];
    if (stat([path fileSystemRepresentation], &info) != 0) {
        *reason = @"the file could not be written";
        return [data writeToFile: path atomically: YES];
    }
    // the mode counts too: a guest process may be allowed to write a file that is protected
    if (!S_ISREG(info.st_mode) || !(info.st_mode & 0222) || access([path fileSystemRepresentation], W_OK) != 0) {
        *reason = @"the file may not be written";
        return NO;
    }
    *reason = @"the file could not be written";
    char temporary[4096];
    NSString *pattern = [[path stringByDeletingLastPathComponent] stringByAppendingPathComponent: @".pdfsave.XXXXXX"];
    if (![pattern getFileSystemRepresentation: temporary maxLength: sizeof(temporary)])
        return NO;
    int file = mkstemp(temporary);
    if (file < 0)
        return NO;
    const char *bytes = [data bytes];
    size_t left = [data length];
    while (left > 0) {
        ssize_t wrote = write(file, bytes, left);
        if (wrote < 0 && errno == EINTR)
            continue;
        if (wrote <= 0)
            break;
        bytes += wrote;
        left -= wrote;
    }
    BOOL ok = left == 0 && fsync(file) == 0;
    ok = close(file) == 0 && ok;
    if (ok) {
        NSURL *written = [NSURL fileURLWithPath:
            [[NSFileManager defaultManager] stringWithFileSystemRepresentation: temporary length: strlen(temporary)]];
        ok = [[NSFileManager defaultManager] replaceItemAtURL: [NSURL fileURLWithPath: path] withItemAtURL: written
            backupItemName: nil options: 0 resultingItemURL: NULL error: NULL];
    }
    // gone after a replacement
    unlink(temporary);
    return ok;
}

- (BOOL)writeToURL:(NSURL *)url withOptions:(NSDictionary *)options
{
    if (![url isFileURL]) {
        NSLog(@"PDFKit: the document was not saved: only a file can be written");
        return NO;
    }
    NSData *data = [self dataRepresentationWithOptions: options];
    if (!data)
        return NO;
    NSString *reason = nil;
    if (writeFile(data, [url path], &reason))
        return YES;
    NSLog(@"PDFKit: the document was not saved: %@", reason);
    return NO;
}

- (BOOL)writeToURL:(NSURL *)url
{
    return [self writeToURL: url withOptions: nil];
}

- (BOOL)writeToFile:(NSString *)path withOptions:(NSDictionary *)options
{
    return path != nil && [self writeToURL: [NSURL fileURLWithPath: path] withOptions: options];
}

- (BOOL)writeToFile:(NSString *)path
{
    return [self writeToFile: path withOptions: nil];
}

@end
