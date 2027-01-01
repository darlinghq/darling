/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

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

// Thumbnails of images and PDF pages, from QLThumbnailImageCreate and from QLThumbnailGenerator: their size and
// contents, and the errors of files that have none. The expected values were observed on
// macOS 26.7.3, except where another version is named.

#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import <ImageIO/ImageIO.h>
#import <QuickLook/QuickLook.h>
#import <QuickLookThumbnailing/QuickLookThumbnailing.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#include <stdio.h>
#include <unistd.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int failures, checks;
static NSString *folder;

#define CHECK(cond) do { checks++; if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while (0)

typedef QLThumbnailGenerationRequestRepresentationTypes Types;
enum { Icon = QLThumbnailGenerationRequestRepresentationTypeIcon, Low = QLThumbnailGenerationRequestRepresentationTypeLowQualityThumbnail,
    Best = QLThumbnailGenerationRequestRepresentationTypeThumbnail };

static NSURL *file(NSString *name)
{
    return [NSURL fileURLWithPath:[folder stringByAppendingPathComponent:name]];
}

// A red image with a blue quarter at the top left, or only the blue quarter.
static NSMutableData *imageData(UTType *type, size_t width, size_t height, BOOL isClear, NSDictionary *properties)
{
    CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    CGContextRef context = CGBitmapContextCreate(NULL, width, height, 8, width * 4, space, kCGImageAlphaPremultipliedLast);
    CGContextClearRect(context, CGRectMake(0, 0, width, height));
    CGContextSetRGBFillColor(context, 1, 0, 0, 1);
    if (!isClear)
        CGContextFillRect(context, CGRectMake(0, 0, width, height));
    CGContextSetRGBFillColor(context, 0, 0, 1, 1);
    CGContextFillRect(context, CGRectMake(0, height / 2, width / 2, height - height / 2));
    CGImageRef image = CGBitmapContextCreateImage(context);
    NSMutableData *data = [NSMutableData data];
    CGImageDestinationRef destination = CGImageDestinationCreateWithData((CFMutableDataRef)data, (CFStringRef)type.identifier, 1, NULL);
    CGImageDestinationAddImage(destination, image, (CFDictionaryRef)properties);
    CHECK(CGImageDestinationFinalize(destination));
    CFRelease(destination);
    CGImageRelease(image);
    CGContextRelease(context);
    CGColorSpaceRelease(space);
    return data;
}

// A JPEG that says that its right side is the top.
static NSData *turnedImageData(void)
{
    static const unsigned char exif[] = { 0xff, 0xe1, 0, 34, 'E', 'x', 'i', 'f', 0, 0, 'M', 'M', 0, 42, 0, 0, 0, 8, 0, 1, 1, 0x12, 0, 3, 0, 0, 0, 1, 0, 6, 0, 0,
        0, 0, 0, 0 };
    NSMutableData *data = imageData(UTTypeJPEG, 400, 200, NO, @{(id)kCGImagePropertyOrientation: @6});
    CGImageSourceRef source = CGImageSourceCreateWithData((CFDataRef)data, NULL);
    NSDictionary *properties = [(NSDictionary *)CGImageSourceCopyPropertiesAtIndex(source, 0, NULL) autorelease];
    CFRelease(source);
    if ([[properties objectForKey:(id)kCGImagePropertyOrientation] intValue] == 6)
        return data;
    // The writer has left it out.
    const unsigned char *bytes = [data bytes];
    NSUInteger at = bytes[3] == 0xe0 ? 4 + bytes[4] * 256 + bytes[5] : 2; // after a JFIF header
    [data replaceBytesInRange:NSMakeRange(at, 0) withBytes:exif length:sizeof exif];
    return data;
}

// A page with a blue quarter at the top left, and a second page that is all red.
static NSData *pageData(int x, int y, int width, int height, int turned)
{
    NSMutableString *text = [NSMutableString stringWithString:@"%PDF-1.4\n"];
    NSString *first = [NSString stringWithFormat:@"0 0 1 rg %d %d %d %d re f", x, y + height / 2, width / 2, height / 2], *second = @"1 0 0 rg 0 0 999 999 re f";
    NSArray *objects = @[
        @"<</Type/Catalog/Pages 2 0 R>>", @"<</Type/Pages/Kids[3 0 R 5 0 R]/Count 2>>",
        [NSString stringWithFormat:@"<</Type/Page/Parent 2 0 R/MediaBox[%d %d %d %d]/Rotate %d/Contents 4 0 R/Resources<<>>>>", x, y, x + width, y + height, turned],
        [NSString stringWithFormat:@"<</Length %d>>stream\n%@\nendstream", (int)first.length, first],
        @"<</Type/Page/Parent 2 0 R/MediaBox[0 0 100 100]/Contents 6 0 R/Resources<<>>>>",
        [NSString stringWithFormat:@"<</Length %d>>stream\n%@\nendstream", (int)second.length, second],
    ];
    NSMutableString *table = [NSMutableString stringWithString:@"xref\n0 7\n0000000000 65535 f \n"];
    int number = 0;
    for (NSString *object in objects) {
        [table appendFormat:@"%010d 00000 n \n", (int)text.length];
        [text appendFormat:@"%d 0 obj\n%@\nendobj\n", ++number, object];
    }
    int start = (int)text.length;
    [text appendFormat:@"%@trailer\n<</Size 7/Root 1 0 R>>\nstartxref\n%d\n%%%%EOF\n", table, start];
    return [text dataUsingEncoding:NSASCIIStringEncoding];
}

// The size of an image and a letter for the middle of each quarter from the top left on: r, b, w, - (clear) or ?.
static NSString *look(CGImageRef image)
{
    if (!image)
        return @"none";
    size_t width = CGImageGetWidth(image), height = CGImageGetHeight(image);
    NSMutableData *data = [NSMutableData dataWithLength:width * height * 4];
    CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    CGContextRef context = CGBitmapContextCreate([data mutableBytes], width, height, 8, width * 4, space, kCGImageAlphaPremultipliedLast);
    CGContextDrawImage(context, CGRectMake(0, 0, width, height), image);
    CGContextRelease(context);
    CGColorSpaceRelease(space);
    NSMutableString *result = [NSMutableString stringWithFormat:@"%dx%d ", (int)width, (int)height];
    for (int i = 0; i < 4; i++) {
        const unsigned char *p = (const unsigned char *)[data bytes] + (height * (i / 2 * 2 + 1) / 4 * width + width * (i % 2 * 2 + 1) / 4) * 4;
        BOOL red = p[0] > 230, green = p[1] > 230, blue = p[2] > 230;
        [result appendString:p[3] < 25 ? @"-" : red && green && blue ? @"w" : red && p[2] < 25 ? @"r" : blue && p[0] < 25 ? @"b" : @"?"];
    }
    return result;
}

static NSString *created(NSString *name, double width, double height, NSDictionary *options)
{
    CGImageRef image = QLThumbnailImageCreate(NULL, (CFURLRef)file(name), CGSizeMake(width, height), (CFDictionaryRef)options);
    NSString *result = look(image);
    CGImageRelease(image);
    return result;
}

#define CHECK_LOOK(value, expected) do { NSString *v_ = (value); checks++; if (![v_ isEqualToString:(expected)]) { \
    printf("FAIL line %d: %s is %s\n", __LINE__, #value, v_.UTF8String); failures++; } } while (0)

static NSString *describe(QLThumbnailRepresentation *thumbnail, NSError *error)
{
    NSString *domain = !error ? @"" : [error.domain isEqualToString:QLThumbnailErrorDomain] ? @"QL" : [error.domain isEqualToString:NSCocoaErrorDomain] ? @"Cocoa" :
        [error.domain isEqualToString:NSPOSIXErrorDomain] ? @"POSIX" : @"other";
    return error ? [NSString stringWithFormat:@"%@ %d%@", domain, (int)error.code, thumbnail ? @" and a thumbnail" : @""] : thumbnail ? look(thumbnail.CGImage) : @"nothing";
}

static QLThumbnailGenerationRequest *request(NSString *name, double size, double scale, Types types)
{
    return [[[QLThumbnailGenerationRequest alloc] initWithFileAtURL:file(name) size:CGSizeMake(size, size) scale:scale representationTypes:types] autorelease];
}

static NSString *best(QLThumbnailGenerationRequest *request, CGRect *contentRect)
{
    __block NSString *result = nil;
    __block CGRect rect = CGRectZero;
    dispatch_semaphore_t done = dispatch_semaphore_create(0);
    [[QLThumbnailGenerator sharedGenerator] generateBestRepresentationForRequest:request completionHandler:^(QLThumbnailRepresentation *thumbnail, NSError *error) {
        result = [describe(thumbnail, error) retain];
        rect = thumbnail ? thumbnail.contentRect : CGRectZero;
        CHECK(!thumbnail || thumbnail.type == QLThumbnailRepresentationTypeThumbnail);
        CHECK(![NSThread isMainThread]);
        dispatch_semaphore_signal(done);
    }];
    if (dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 15 * NSEC_PER_SEC)))
        return @"no answer";
    if (contentRect)
        *contentRect = rect;
    return [result autorelease];
}

// The calls for the types from the low-quality thumbnail on, which come in order.
static NSString *all(QLThumbnailGenerationRequest *request, int count)
{
    NSMutableString *result = [[[NSMutableString alloc] init] autorelease];
    dispatch_semaphore_t done = dispatch_semaphore_create(0);
    [[QLThumbnailGenerator sharedGenerator] generateRepresentationsForRequest:request updateHandler:^(QLThumbnailRepresentation *thumbnail, QLThumbnailRepresentationType type, NSError *error) {
        @synchronized (result) {
            [result appendFormat:@"[%d %@]", (int)type, type == QLThumbnailRepresentationTypeIcon ? @"icon" : describe(thumbnail, error)];
        }
        dispatch_semaphore_signal(done);
    }];
    for (int i = 0; i < count; i++)
        if (dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 15 * NSEC_PER_SEC)))
            return @"no answer";
    if (!dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 300 * NSEC_PER_MSEC)))
        return @"one call too many";
    return result;
}

static NSString *saved(NSString *name, NSString *copy, UTType *type)
{
    __block NSString *result = nil;
    dispatch_semaphore_t done = dispatch_semaphore_create(0);
    [[QLThumbnailGenerator sharedGenerator] saveBestRepresentationForRequest:request(name, 100, 1, Best) toFileAtURL:file(copy) asContentType:type completionHandler:^(NSError *error) {
        CGImageSourceRef source = CGImageSourceCreateWithURL((CFURLRef)file(copy), NULL);
        CGImageRef image = source ? CGImageSourceCreateImageAtIndex(source, 0, NULL) : NULL;
        result = [[NSString alloc] initWithFormat:@"%@, %@", describe(nil, error), look(image)];
        if (source)
            CHECK([(NSString *)CGImageSourceGetType(source) isEqualToString:type.identifier]);
        CGImageRelease(image);
        if (source)
            CFRelease(source);
        dispatch_semaphore_signal(done);
    }];
    return dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 15 * NSEC_PER_SEC)) ? @"no answer" : [result autorelease];
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    @autoreleasepool {
        folder = [NSTemporaryDirectory() stringByAppendingPathComponent:[[NSUUID UUID] UUIDString]];
        [[NSFileManager defaultManager] createDirectoryAtPath:[folder stringByAppendingPathComponent:@"folder"] withIntermediateDirectories:YES attributes:nil error:NULL];
        NSData *wide = imageData(UTTypePNG, 400, 200, NO, nil), *nothing = [NSMutableData dataWithLength:500];
        NSDictionary *files = @{
            @"wide.png": wide, @"no extension": wide, @"wide.zip": wide, @"tall.png": imageData(UTTypePNG, 90, 301, NO, nil), @"small.png": imageData(UTTypePNG, 20, 10, NO, nil),
            @"clear.png": imageData(UTTypePNG, 200, 200, YES, nil), @"turned.jpg": turnedImageData(), @"page.pdf": pageData(0, 0, 300, 600, 0),
            @"small.pdf": pageData(50, 70, 60, 30, 0), @"turned.pdf": pageData(0, 0, 300, 600, 90), @"odd.pdf": pageData(0, 0, 300, 600, 45), @"broken.png": nothing, @"broken.pdf": nothing,
            @"data.bin": nothing, @"empty.png": [NSData data],
        };
        for (NSString *name in files)
            CHECK([files[name] writeToURL:file(name) atomically:YES]);

        // An image fits into the size, and only becomes smaller. A page also becomes larger.
        CHECK_LOOK(created(@"wide.png", 100, 100, nil), @"100x50 brrr");
        CHECK_LOOK(created(@"wide.png", 100, 30, nil), @"60x30 brrr");
        CHECK_LOOK(created(@"wide.png", 33, 100, nil), @"33x17 brrr");
        CHECK_LOOK(created(@"wide.png", 50.5, 50.5, nil), @"51x25 brrr");
        CHECK_LOOK(created(@"wide.png", 1000, 1000, nil), @"400x200 brrr");
        CHECK_LOOK(created(@"tall.png", 100, 100, nil), @"30x100 brrr");
        CHECK_LOOK(created(@"small.png", 100, 100, nil), @"20x10 brrr");
        CHECK_LOOK(created(@"clear.png", 100, 100, nil), @"100x100 b---");
        CHECK_LOOK(created(@"turned.jpg", 100, 100, nil), @"50x100 rbrr");
        CHECK_LOOK(created(@"page.pdf", 100, 100, nil), @"50x100 bwww");
        CHECK_LOOK(created(@"page.pdf", 1000, 1000, nil), @"500x1000 bwww");
        CHECK_LOOK(created(@"small.pdf", 100, 100, nil), @"100x50 bwww");
        CHECK_LOOK(created(@"turned.pdf", 100, 100, nil), @"100x50 wbww");

        // The scale multiplies the size, not a small image.
        NSString *scale = (NSString *)kQLThumbnailOptionScaleFactorKey, *icon = (NSString *)kQLThumbnailOptionIconModeKey;
        CHECK_LOOK(created(@"wide.png", 100, 100, @{scale: @2}), @"200x100 brrr");
        CHECK_LOOK(created(@"wide.png", 100, 100, @{scale: @1.5}), @"150x75 brrr");
        CHECK_LOOK(created(@"small.png", 100, 100, @{scale: @2}), @"20x10 brrr");
        CHECK_LOOK(created(@"page.pdf", 100, 100, @{scale: @2}), @"100x200 bwww");
        CHECK_LOOK(created(@"wide.png", 100, 100, @{icon: @YES}), @"100x100 ----");
        CHECK_LOOK(created(@"clear.png", 100, 100, @{icon: @YES, scale: @2}), @"200x200 bwww");
        CHECK_LOOK(created(@"wide.png", 100, 100, @{icon: @NO}), @"100x50 brrr");

        // What has no thumbnail. The type is that of the name.
        for (NSString *name in @[@"no extension", @"wide.zip", @"broken.png", @"broken.pdf", @"empty.png", @"data.bin", @"folder", @"missing.png"])
            CHECK_LOOK(created(name, 100, 100, nil), @"none");
        CHECK_LOOK(created(@"wide.png", 0, 0, nil), @"none");
        CHECK_LOOK(created(@"wide.png", 0, 50, nil), @"none");
        CHECK_LOOK(created(@"wide.png", -5, 50, nil), @"none");
        CHECK_LOOK(created(@"wide.png", 100, 100, @{scale: @0}), @"none");
        CHECK(QLThumbnailImageCreate(NULL, (CFURLRef)[NSURL URLWithString:@"http://localhost:1/a.png"], CGSizeMake(9, 9), NULL) == NULL);

        // The generator makes the same images.
        CGRect rect;
        CHECK_LOOK(best(request(@"wide.png", 100, 1, Best), &rect), @"100x50 brrr");
        CHECK(CGRectEqualToRect(rect, CGRectZero));
        CHECK_LOOK(best(request(@"wide.png", 100, 2, Low | Best), NULL), @"200x100 brrr");
        CHECK_LOOK(best(request(@"tall.png", 100, 1, Low), NULL), @"30x100 brrr");
        CHECK_LOOK(best(request(@"tall.png", 100, 1, Icon | Low | Best), NULL), @"30x100 brrr");
        CHECK_LOOK(best(request(@"page.pdf", 100, 1, Best), NULL), @"50x100 bwww");
        QLThumbnailGenerationRequest *asIcon = request(@"wide.png", 100, 2, Best);
        asIcon.iconMode = YES;
        CHECK_LOOK(best(asIcon, &rect), @"200x200 ----");
        CHECK(CGRectEqualToRect(rect, CGRectMake(12, 56, 176, 88)));
        asIcon = request(@"small.png", 100, 2, Best);
        asIcon.iconMode = YES;
        best(asIcon, &rect);
        CHECK(CGRectEqualToRect(rect, CGRectMake(12, 56, 176, 88)));
        asIcon = request(@"page.pdf", 100, 2, Best);
        asIcon.iconMode = YES;
        best(asIcon, &rect);
        CHECK(CGRectEqualToRect(rect, CGRectMake(56, 12, 88, 176)));
        QLThumbnailGenerationRequest *typed = request(@"no extension", 100, 1, Best);
        typed.contentType = UTTypePNG;
        CHECK_LOOK(best(typed, NULL), @"100x50 brrr");

        // Errors.
        for (NSString *name in @[@"no extension", @"broken.png", @"broken.pdf", @"empty.png", @"data.bin", @"folder"])
            CHECK_LOOK(best(request(name, 100, 1, Best), NULL), @"QL 0");
        CHECK_LOOK(best(request(@"missing.png", 100, 1, Best), NULL), @"Cocoa 4");
        CHECK_LOOK(best(request(@"wide.png", 0, 1, Best), NULL), @"QL 0");
        CHECK_LOOK(best(request(@"wide.png", 100, 0, Best), NULL), @"QL 0");
        CHECK_LOOK(best(request(@"wide.png", 100, 1, 0), NULL), @"nothing");

        // One call for each type. A low-quality thumbnail is only missed without the real one.
        CHECK_LOOK(all(request(@"tall.png", 100, 1, Best), 1), @"[2 30x100 brrr]");
        CHECK_LOOK(all(request(@"tall.png", 100, 1, Icon | Low | Best), 2), @"[0 icon][2 30x100 brrr]");
        CHECK_LOOK(all(request(@"data.bin", 100, 1, Icon | Low | Best), 3), @"[0 icon][1 QL 2][2 QL 0]");
        CHECK_LOOK(all(request(@"data.bin", 100, 1, Icon | Best), 2), @"[0 icon][2 QL 0]");
        CHECK_LOOK(all(request(@"missing.png", 100, 1, Icon | Low | Best), 2), @"[0 icon][2 Cocoa 4]");
        CHECK_LOOK(all(request(@"tall.png", 100, 1, 0), 0), @"");
        CHECK_LOOK(all(request(@"missing.png", 100, 1, Low), 1), @"[1 Cocoa 4]");
        // A page that is turned by half a right angle does no harm.
        created(@"odd.pdf", 100, 100, nil);
        // A change of a request that is under way does no harm: macOS may use the new values, Darling has the old ones.
        BOOL darling = [QLThumbnailGenerationRequest instancesRespondToSelector:NSSelectorFromString(@"_darlingStart")];
        for (int i = 0; i < 20; i++) {
            __block NSString *result = nil;
            dispatch_semaphore_t done = dispatch_semaphore_create(0);
            QLThumbnailGenerationRequest *changed = request(@"tall.png", 100, 1, Best);
            [[QLThumbnailGenerator sharedGenerator] generateBestRepresentationForRequest:changed completionHandler:^(QLThumbnailRepresentation *thumbnail, NSError *error) {
                result = [describe(thumbnail, error) retain];
                dispatch_semaphore_signal(done);
            }];
            changed.iconMode = YES;
            changed.contentType = UTTypePDF;
            dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 15 * NSEC_PER_SEC));
            CHECK(darling ? [result isEqualToString:@"30x100 brrr"] : result != nil);
        }
        // Only a cancel after the start counts, and only if the thumbnail is not made yet. Each start is one of its own.
        // (Observed on macOS 15.8.3.)
        QLThumbnailGenerationRequest *early = request(@"page.pdf", 90, 1, Best);
        [[QLThumbnailGenerator sharedGenerator] cancelRequest:early];
        CHECK_LOOK(best(early, NULL), @"45x90 bwww");
        int cancelled = 0;
        for (int i = 0; i < 10; i++) {
            __block NSString *first = nil;
            dispatch_semaphore_t done = dispatch_semaphore_create(0);
            QLThumbnailGenerationRequest *twice = request(@"page.pdf", 700 + i, 2, Best);
            NSString *look = [NSString stringWithFormat:@"%dx%d bwww", 700 + i, 1400 + 2 * i];
            [[QLThumbnailGenerator sharedGenerator] generateBestRepresentationForRequest:twice completionHandler:^(QLThumbnailRepresentation *thumbnail, NSError *error) {
                first = [describe(thumbnail, error) retain];
                dispatch_semaphore_signal(done);
            }];
            [[QLThumbnailGenerator sharedGenerator] cancelRequest:twice];
            CHECK_LOOK(best(twice, NULL), look);
            dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 15 * NSEC_PER_SEC));
            cancelled += [first isEqualToString:@"QL 5"];
            CHECK([first isEqualToString:@"QL 5"] || [first isEqualToString:look]);
        }
        CHECK(cancelled > 0);

        CHECK_LOOK(saved(@"tall.png", @"copy.png", UTTypePNG), @"nothing, 30x100 brrr");
        CHECK_LOOK(saved(@"tall.png", @"copy.jpg", UTTypeJPEG), @"nothing, 30x100 brrr");
        CHECK_LOOK(saved(@"data.bin", @"none.png", UTTypePNG), @"QL 0, none");
        CHECK_LOOK(saved(@"missing.png", @"none.png", UTTypePNG), @"Cocoa 4, none");
        CHECK_LOOK(saved(@"tall.png", @"missing/copy.png", UTTypePNG), @"POSIX 2, none");
        BOOL raised = NO;
        @try {
            saved(@"tall.png", @"copy.txt", UTTypePlainText);
        } @catch (NSException *exception) {
            raised = YES;
        }
        CHECK(raised);
        [[NSFileManager defaultManager] removeItemAtPath:folder error:NULL];
    }
    printf("%s: %d of %d checks\n", failures ? "FAILED" : "PASS", checks - failures, checks);
    return failures ? 1 : 0;
}
