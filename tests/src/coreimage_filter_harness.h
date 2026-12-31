// Shared by the coreimage_*_filters tests: filters described by a line of text, rendered through a CIContext
// into memory, and compared with what macOS 26.7.3 gives for the same line. Run with "print" as the argument to
// get the results instead of a comparison ("linear" adds the values in the linear working space).
#import <CoreImage/CoreImage.h>
#import <CoreGraphics/CoreGraphics.h>
#import <Foundation/Foundation.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>

typedef struct {
    const char *spec;
    const char *expected;
    int tolerance; // of 255; 0 means 2
} Case;

static int failures;
static BOOL gLinear;

static NSArray *numbers(NSString *list)
{
    NSMutableArray *result = [NSMutableArray array];
    for (NSString *part in [list componentsSeparatedByString: @","]) {
        [result addObject: [NSNumber numberWithDouble: [part doubleValue]]];
    }
    return result;
}

static double at(NSArray *a, NSUInteger i)
{
    return i < [a count] ? [[a objectAtIndex: i] doubleValue] : 0;
}

// A picture of width x height made in memory: every pixel another colour, some partly transparent.
static CIImage *pattern(int seed, int width, int height)
{
    NSMutableData *data = [NSMutableData dataWithLength: width * height * 4];
    uint8_t *p = [data mutableBytes];
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++, p += 4) {
            int a = seed == 2 ? 255 : (x + y * 3 + seed) % 5 == 0 ? 128 : (x * 7 + y) % 11 == 0 ? 0 : 255;
            p[0] = ((x * 37 + y * 11 + seed * 101) % 256) * a / 255;
            p[1] = ((x * 13 + y * 53 + seed * 59) % 256) * a / 255;
            p[2] = ((x * 71 + y * 29 + seed * 23) % 256) * a / 255;
            p[3] = a;
        }
    }
    CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    CGDataProviderRef provider = CGDataProviderCreateWithCFData((CFDataRef) data);
    CGImageRef image = CGImageCreate(width, height, 8, 32, width * 4, space,
        kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big, provider, NULL, false, kCGRenderingIntentDefault);
    CIImage *result = [CIImage imageWithCGImage: image];
    CGImageRelease(image);
    CGDataProviderRelease(provider);
    CGColorSpaceRelease(space);
    return result;
}

static NSData *cube(int n, int kind)
{
    NSMutableData *data = [NSMutableData dataWithLength: (size_t) n * n * n * 4 * sizeof(float)];
    float *p = [data mutableBytes];
    for (int b = 0; b < n; b++) {
        for (int g = 0; g < n; g++) {
            for (int r = 0; r < n; r++, p += 4) {
                float x = r / (float) (n - 1), y = g / (float) (n - 1), z = b / (float) (n - 1);
                p[0] = kind == 0 ? x : kind == 1 ? 1 - y : x * x;
                p[1] = kind == 0 ? y : kind == 1 ? z * 0.5 : y * z;
                p[2] = kind == 0 ? z : kind == 1 ? x : 1 - z * z;
                p[3] = kind == 2 ? 0.5 : 1;
                if (kind == 2) {
                    p[0] *= 0.5;
                    p[1] *= 0.5;
                    p[2] *= 0.5;
                }
            }
        }
    }
    return data;
}

// Red is twice the column and green twice the row from the bottom, to see where a pixel was taken from.
static CIImage *positions(int width, int height)
{
    NSMutableData *data = [NSMutableData dataWithLength: width * height * 4];
    uint8_t *p = [data mutableBytes];
    for (int y = height - 1; y >= 0; y--) {
        for (int x = 0; x < width; x++, p += 4) {
            p[0] = 2 * x;
            p[1] = 2 * y;
            p[2] = 0;
            p[3] = 255;
        }
    }
    CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    CGDataProviderRef provider = CGDataProviderCreateWithCFData((CFDataRef) data);
    CGImageRef image = CGImageCreate(width, height, 8, 32, width * 4, space,
        kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big, provider, NULL, false, kCGRenderingIntentDefault);
    CIImage *result = [CIImage imageWithCGImage: image];
    CGImageRelease(image);
    CGDataProviderRelease(provider);
    CGColorSpaceRelease(space);
    return result;
}

// The value a word of a line stands for.
static id value(NSString *text)
{
    NSRange open = [text rangeOfString: @"("];
    NSArray *a = nil;
    NSString *kind = text;
    if (open.location != NSNotFound) {
        kind = [text substringToIndex: open.location];
        a = numbers([text substringWithRange: NSMakeRange(open.location + 1, [text length] - open.location - 2)]);
    }
    if ([kind isEqual: @"nil"]) {
        return nil;
    } else if ([kind isEqual: @"v"]) {
        CGFloat v[64];
        for (NSUInteger i = 0; i < [a count]; i++) {
            v[i] = at(a, i);
        }
        return [CIVector vectorWithValues: v count: [a count]];
    } else if ([kind isEqual: @"c"]) {
        return [CIColor colorWithRed: at(a, 0) green: at(a, 1) blue: at(a, 2) alpha: at(a, 3)];
    } else if ([kind isEqual: @"I"]) {
        return [CIImage imageWithColor: [CIColor colorWithRed: at(a, 0) green: at(a, 1) blue: at(a, 2) alpha: at(a, 3)]];
    } else if ([kind isEqual: @"R"]) { // a rectangle of one colour: r, g, b, a, x, y, width, height
        CIImage *all = [CIImage imageWithColor: [CIColor colorWithRed: at(a, 0) green: at(a, 1) blue: at(a, 2) alpha: at(a, 3)]];
        return [all imageByCroppingToRect: CGRectMake(at(a, 4), at(a, 5), at(a, 6), at(a, 7))];
    } else if ([kind isEqual: @"G"]) { // the pattern: seed, width, height
        BOOL sized = [a count] == 3;
        return pattern((int) at(a, 0), sized ? (int) at(a, 1) : 8, sized ? (int) at(a, 2) : 8);
    } else if ([kind isEqual: @"L"]) { // opaque black, width x height, with a white column: column, width, height
        CIColor *black = [CIColor colorWithRed: 0 green: 0 blue: 0 alpha: 1];
        CIColor *white = [CIColor colorWithRed: 1 green: 1 blue: 1 alpha: 1];
        CIImage *column = [[CIImage imageWithColor: white] imageByCroppingToRect: CGRectMake(at(a, 0), 0, 1, at(a, 2))];
        CIImage *all = [[CIImage imageWithColor: black] imageByCroppingToRect: CGRectMake(0, 0, at(a, 1), at(a, 2))];
        return [column imageByCompositingOverImage: all];
    } else if ([kind isEqual: @"P"]) {
        return positions((int) at(a, 0), (int) at(a, 1));
    } else if ([kind isEqual: @"E"]) {
        return [CIImage emptyImage];
    } else if ([kind isEqual: @"T"]) {
        NSAffineTransform *t = [NSAffineTransform transform];
        NSAffineTransformStruct s = {at(a, 0), at(a, 1), at(a, 2), at(a, 3), at(a, 4), at(a, 5)};
        [t setTransformStruct: s];
        return t;
    } else if ([kind isEqual: @"cube"]) {
        return cube((int) at(a, 0), (int) at(a, 1));
    } else if ([kind isEqual: @"space"]) {
        CGColorSpaceRef space = CGColorSpaceCreateWithName(at(a, 0) == 0 ? kCGColorSpaceSRGB : kCGColorSpaceLinearSRGB);
        return [(id) space autorelease];
    }
    return [NSNumber numberWithDouble: [text doubleValue]];
}

#ifndef kKnownFilters
#define kKnownFilters @""
#endif

static NSString *rectText(CGRect r)
{
    if (CGRectIsInfinite(r)) {
        return @"inf";
    }
    if (CGRectIsNull(r)) {
        return @"null";
    }
    return [NSString stringWithFormat: @"%g,%g,%g,%g", r.origin.x, r.origin.y, r.size.width, r.size.height];
}

static CIContext *context(void)
{
    static CIContext *c;
    if (c == nil) {
        c = [[CIContext contextWithOptions: [NSDictionary dictionaryWithObject: [NSNumber numberWithBool: YES]
            forKey: kCIContextUseSoftwareRenderer]] retain];
    }
    return c;
}

static NSString *pixelText(CIImage *image, CGPoint point, BOOL linear)
{
    CGRect bounds = CGRectMake(point.x, point.y, 1, 1);
    if (linear) {
        float f[4] = {0};
        CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceLinearSRGB);
        [context() render: image toBitmap: f rowBytes: 16 bounds: bounds format: kCIFormatRGBAf colorSpace: space];
        CGColorSpaceRelease(space);
        return [NSString stringWithFormat: @"%.5f %.5f %.5f %.5f", f[0], f[1], f[2], f[3]];
    }
    uint8_t p[4] = {0};
    CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    [context() render: image toBitmap: p rowBytes: 4 bounds: bounds format: kCIFormatRGBA8 colorSpace: space];
    CGColorSpaceRelease(space);
    return [NSString stringWithFormat: @"%d %d %d %d", p[0], p[1], p[2], p[3]];
}

// Canonical text of an attribute value. The descriptions and documentation links of macOS are left out.
static NSString *text(id object)
{
    if ([object isKindOfClass: [NSDictionary class]]) {
        NSMutableString *s = [NSMutableString stringWithString: @"{"];
        for (NSString *key in [[object allKeys] sortedArrayUsingSelector: @selector(compare:)]) {
            if ([key isEqual: @"CIAttributeDescription"] || [key isEqual: @"CIAttributeReferenceDocumentation"]) {
                continue;
            }
            NSString *shorter = [key hasPrefix: @"CIAttribute"] ? [key substringFromIndex: 11] : key;
            [s appendFormat: @"%@=%@;", shorter, text([object objectForKey: key])];
        }
        [s appendString: @"}"];
        return s;
    }
    if ([object isKindOfClass: [NSArray class]]) {
        NSMutableArray *parts = [NSMutableArray array];
        for (id one in [object sortedArrayUsingSelector: @selector(compare:)]) {
            [parts addObject: [one hasPrefix: @"CICategory"] ? [one substringFromIndex: 10] : text(one)];
        }
        return [NSString stringWithFormat: @"[%@]", [parts componentsJoinedByString: @","]];
    }
    // The infinite rectangle is made of the largest numbers of the word size.
    if ([object isKindOfClass: [CIVector class]] && [object count] == 4
        && CGRectEqualToRect([object CGRectValue], CGRectInfinite)) {
        return @"v(infinite)";
    }
    if ([object isKindOfClass: [CIVector class]]) {
        NSMutableString *s = [NSMutableString stringWithString: @"v("];
        for (size_t i = 0; i < [object count]; i++) {
            [s appendFormat: @"%g,", (double) [object valueAtIndex: i]];
        }
        return [s stringByAppendingString: @")"];
    }
    if ([object isKindOfClass: [CIColor class]]) {
        return [NSString stringWithFormat: @"c(%g,%g,%g,%g)", (double) [object red], (double) [object green],
            (double) [object blue], (double) [object alpha]];
    }
    if ([object isKindOfClass: [NSNumber class]]) {
        return [NSString stringWithFormat: @"%.6g", [object doubleValue]];
    }
    if ([object isKindOfClass: [NSData class]]) {
        return [NSString stringWithFormat: @"data(%lu)", (unsigned long) [object length]];
    }
    if ([object isKindOfClass: [NSAffineTransform class]]) {
        NSAffineTransformStruct s = [object transformStruct];
        return [NSString stringWithFormat: @"T(%g,%g,%g,%g,%g,%g)", (double) s.m11, (double) s.m12, (double) s.m21,
            (double) s.m22, (double) s.tX, (double) s.tY];
    }
    if ([object isKindOfClass: [NSString class]]) {
        return [object hasPrefix: @"CIAttributeType"] ? [object substringFromIndex: 15] : object;
    }
    if ([object isKindOfClass: [NSValue class]]) {
        return @"value";
    }
    CFTypeID type = CFGetTypeID((CFTypeRef) object);
    return type == CGColorSpaceGetTypeID() ? @"colorspace" : NSStringFromClass([object class]);
}

/* The filters that are tested, to pick their names out of the lists of macOS, which are far longer. */
static NSString *picked(NSArray *names)
{
    NSArray *known = [kKnownFilters componentsSeparatedByString: @" "];
    NSMutableArray *some = [NSMutableArray array];
    for (NSString *name in names) {
        if ([known containsObject: [name substringFromIndex: 2]]) {
            [some addObject: [name substringFromIndex: 2]];
        }
    }
    return [some componentsJoinedByString: @","];
}

/* "method <name> key=value..." applies a method of CIImage to the image and gives the result as a filter's;
   "categories <name>,..." the filters that are in all of them. */
static NSString *method(NSArray *words, BOOL linear)
{
    NSString *name = [words objectAtIndex: 1];
    NSMutableDictionary *values = [NSMutableDictionary dictionary];
    NSMutableDictionary *parameters = [NSMutableDictionary dictionary];
    NSString *points = @"0,0/3,4/6,1/5,7";
    for (NSUInteger i = 2; i < [words count]; i++) {
        NSString *word = [words objectAtIndex: i];
        NSRange equals = [word rangeOfString: @"="];
        if (equals.location == NSNotFound) {
            continue;
        }
        NSString *key = [word substringToIndex: equals.location];
        NSString *rest = [word substringFromIndex: equals.location + 1];
        if ([key isEqual: @"at"]) {
            points = rest;
        } else if ([key hasPrefix: @"input"]) {
            id v = value(rest);
            if (v != nil) {
                [parameters setObject: v forKey: key];
            }
        } else {
            id v = [key isEqual: @"Filter"] ? rest : value(rest);
            if (v != nil) {
                [values setObject: v forKey: key];
            }
        }
    }
    CIImage *image = [values objectForKey: @"Image"], *output = nil;
    CGRect rect = [[values objectForKey: @"Rect"] CGRectValue];
    NSString *filter = [values objectForKey: @"Filter"];
    if ([name isEqual: @"apply"]) {
        output = [image imageByApplyingFilter: filter];
    } else if ([name isEqual: @"applyParameters"]) {
        output = [image imageByApplyingFilter: filter withInputParameters: parameters];
    } else if ([name isEqual: @"blur"]) {
        output = [image imageByApplyingGaussianBlurWithSigma: [[values objectForKey: @"Sigma"] doubleValue]];
    } else if ([name isEqual: @"clamp"]) {
        output = [image imageByClampingToExtent];
    } else if ([name isEqual: @"premultiply"]) {
        output = [image imageByPremultiplyingAlpha];
    } else if ([name isEqual: @"unpremultiply"]) {
        output = [image imageByUnpremultiplyingAlpha];
    } else if ([name isEqual: @"alphaOne"]) {
        output = [image imageBySettingAlphaOneInExtent: rect];
    }
    if (output == nil) {
        return @"nil";
    }
    NSMutableString *result = [NSMutableString stringWithString: rectText([output extent])];
    for (NSString *point in [points componentsSeparatedByString: @"/"]) {
        NSArray *a = numbers(point);
        [result appendFormat: @" | %@", pixelText(output, CGPointMake(at(a, 0), at(a, 1)), linear)];
    }
    return result;
}

/* "builtin <class method> property=value..." gives the class of the filter of CIFilterBuiltins, and each property
   after it was set, read back as the input parameter. */
static NSString *builtin(NSArray *words)
{
    CIFilter *filter = [[CIFilter class] performSelector: NSSelectorFromString([words objectAtIndex: 1])];
    if (filter == nil) {
        return @"no filter";
    }
    NSMutableString *result = [NSMutableString stringWithString: NSStringFromClass([filter class])];
    for (NSUInteger i = 2; i < [words count]; i++) {
        NSArray *pair = [[words objectAtIndex: i] componentsSeparatedByString: @"="];
        NSString *property = [pair objectAtIndex: 0];
        [filter setValue: value([pair objectAtIndex: 1]) forKey: property];
        NSString *key = [@"input" stringByAppendingString: [[property substringToIndex: 1] uppercaseString]];
        key = [key stringByAppendingString: [property substringFromIndex: 1]];
        if ([property isEqual: @"inputImage"]) {
            key = property;
        }
        [result appendFormat: @" %@", text([filter valueForKey: key])];
    }
    return result;
}

/* One line: a filter name, then key=value words; "at=x,y/x,y" names the pixels to look at. The result is the
   extent and the pixels. "attributes Name" gives the input keys and the attributes. */
static NSString *run(const char *line, BOOL linear)
{
    NSArray *words = [[NSString stringWithUTF8String: line] componentsSeparatedByString: @" "];
    NSString *name = [words objectAtIndex: 0];
    if ([name isEqual: @"builtin"]) {
        return builtin(words);
    }
    if ([name isEqual: @"method"]) {
        return method(words, linear);
    }
    if ([name isEqual: @"category"]) {
        return picked([CIFilter filterNamesInCategory:
            [words count] > 1 ? [@"CICategory" stringByAppendingString: [words objectAtIndex: 1]] : nil]);
    }
    if ([name isEqual: @"categories"]) {
        NSMutableArray *categories = [NSMutableArray array];
        for (NSString *one in [words count] > 1 ? [[words objectAtIndex: 1] componentsSeparatedByString: @","] : nil) {
            [categories addObject: [@"CICategory" stringByAppendingString: one]];
        }
        return picked([CIFilter filterNamesInCategories: categories]);
    }
    if ([name isEqual: @"attributes"]) {
        CIFilter *filter = [CIFilter filterWithName: [words objectAtIndex: 1]];
        if (filter == nil) {
            return @"no filter";
        }
        NSMutableString *defaults = [NSMutableString string];
        for (NSString *key in [filter inputKeys]) {
            id v = [filter valueForKey: key];
            [defaults appendFormat: @"%@=%@;", [key substringFromIndex: 5], v ? text(v) : @"nil"];
        }
        return [NSString stringWithFormat: @"%@ %@", defaults, text([filter attributes])];
    }
    CIFilter *filter = [CIFilter filterWithName: name];
    if (filter == nil) {
        return @"no filter";
    }
    NSString *points = @"0,0/3,4/6,1/5,7";
    for (NSUInteger i = 1; i < [words count]; i++) {
        NSString *word = [words objectAtIndex: i];
        if ([word length] == 0) {
            continue;
        }
        NSRange equals = [word rangeOfString: @"="];
        NSString *key = [word substringToIndex: equals.location];
        NSString *rest = [word substringFromIndex: equals.location + 1];
        if ([key isEqual: @"at"]) {
            points = rest;
        } else {
            [filter setValue: value(rest) forKey: [@"input" stringByAppendingString: key]];
        }
    }
    CIImage *output = [filter outputImage];
    if (output == nil) {
        return @"nil";
    }
    NSMutableString *result = [NSMutableString stringWithString: rectText([output extent])];
    for (NSString *point in [points componentsSeparatedByString: @"/"]) {
        NSArray *a = numbers(point);
        [result appendFormat: @" | %@", pixelText(output, CGPointMake(at(a, 0), at(a, 1)), linear)];
    }
    return result;
}

static BOOL matches(NSString *got, const char *expected, int tolerance)
{
    NSArray *a = [got componentsSeparatedByString: @" | "];
    NSArray *b = [[NSString stringWithUTF8String: expected] componentsSeparatedByString: @" | "];
    if ([a count] != [b count] || ![[a objectAtIndex: 0] isEqual: [b objectAtIndex: 0]]) {
        return NO;
    }
    for (NSUInteger i = 1; i < [a count]; i++) {
        int x[4], y[4];
        if (sscanf([[a objectAtIndex: i] UTF8String], "%d %d %d %d", x, x + 1, x + 2, x + 3) != 4
            || sscanf([[b objectAtIndex: i] UTF8String], "%d %d %d %d", y, y + 1, y + 2, y + 3) != 4) {
            return NO;
        }
        for (int k = 0; k < 4; k++) {
            if (abs(x[k] - y[k]) > tolerance) {
                return NO;
            }
        }
    }
    return YES;
}

// The largest difference of any component, for the report.
static int deviation(NSString *got, const char *expected)
{
    int worst = 0;
    while (worst < 256 && !matches(got, expected, worst)) {
        worst++;
    }
    return worst;
}

static double seconds(void)
{
    struct timeval t;
    gettimeofday(&t, NULL);
    return t.tv_sec + t.tv_usec / 1e6;
}

// Renders 1000 x 1000 pixels through the filter of the line.
static void timeLine(const char *line)
{
    NSArray *words = [[NSString stringWithUTF8String: line] componentsSeparatedByString: @" "];
    CIFilter *filter = [CIFilter filterWithName: [words objectAtIndex: 0]];
    for (NSUInteger i = 1; i < [words count]; i++) {
        NSString *word = [words objectAtIndex: i];
        if ([word length] == 0) {
            continue;
        }
        NSRange equals = [word rangeOfString: @"="];
        NSString *key = [word substringToIndex: equals.location];
        NSString *rest = [word substringFromIndex: equals.location + 1];
        if (![key isEqual: @"at"]) {
            id v = [rest hasPrefix: @"G"] ? (id) pattern([key hasPrefix: @"Image"] ? 0 : 2, 1000, 1000) : value(rest);
            [filter setValue: v forKey: [@"input" stringByAppendingString: key]];
        }
    }
    static uint8_t *bitmap;
    if (bitmap == NULL) {
        bitmap = malloc(1000 * 1000 * 4);
    }
    CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    double start = seconds();
    CIImage *output = [filter outputImage];
    CGRect bounds = [output extent];
    if (CGRectIsInfinite(bounds) || bounds.size.width < 100) {
        bounds = CGRectMake(0, 0, 1000, 1000);
    }
    bounds.size = CGSizeMake(fmin(bounds.size.width, 1000), fmin(bounds.size.height, 1000));
    [context() render: output toBitmap: bitmap rowBytes: 4000 bounds: bounds format: kCIFormatRGBA8 colorSpace: space];
    printf("time %.3f s %s\n", seconds() - start, line);
    CGColorSpaceRelease(space);
}

/* "print": the results of the lines (of the cases, or of the lines of a file), "linear": the same with linear
   floats, "time": how long each takes on 1000 x 1000 pixels. */
static int harness(int argc, char **argv, const Case *cases, size_t count)
{
    NSAutoreleasePool *pool = [NSAutoreleasePool new];
    const char *mode = argc > 1 ? argv[1] : "test";
    if (argc > 2) {
        NSString *file = [NSString stringWithContentsOfFile: [NSString stringWithUTF8String: argv[2]]
            encoding: NSUTF8StringEncoding error: NULL];
        for (NSString *line in [file componentsSeparatedByString: @"\n"]) {
            if ([line length] > 0 && ![line hasPrefix: @"#"]) {
                printf("%s => %s\n", [line UTF8String], [run([line UTF8String], !strcmp(mode, "linear")) UTF8String]);
            }
        }
        return 0;
    }
    int worst = 0;
    for (size_t i = 0; i < count; i++) {
        NSAutoreleasePool *each = [NSAutoreleasePool new];
        if (!strcmp(mode, "time")) {
            if (strncmp(cases[i].spec, "attributes ", 11) && strstr(cases[i].spec, "Image=")
                && (i == 0 || strncmp(cases[i - 1].spec, cases[i].spec, strcspn(cases[i].spec, " ") + 1))) {
                timeLine(cases[i].spec);
            }
        } else if (!strcmp(mode, "print")) {
            printf("%s => %s\n", cases[i].spec, [run(cases[i].spec, NO) UTF8String]);
        } else {
            NSString *got = run(cases[i].spec, NO);
            BOOL attributes = !strncmp(cases[i].spec, "attributes ", 11);
            int tolerance = cases[i].tolerance ? cases[i].tolerance : 2;
            BOOL ok = [got isEqual: [NSString stringWithUTF8String: cases[i].expected]];
            if (!ok && !attributes) {
                ok = matches(got, cases[i].expected, tolerance);
                if (ok && deviation(got, cases[i].expected) > worst) {
                    worst = deviation(got, cases[i].expected);
                }
            }
            if (!ok) {
                printf("FAIL %s\n  got      %s\n  expected %s\n", cases[i].spec, [got UTF8String], cases[i].expected);
                failures++;
            }
        }
        [each drain];
    }
    if (!strcmp(mode, "test")) {
        printf("%lu cases, largest difference %d of 255, %d failures\n", (unsigned long) count, worst, failures);
    }
    [pool drain];
    return failures != 0;
}
