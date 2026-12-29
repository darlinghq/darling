// CGDisplayList is not documented; the expectations were observed on macOS 26. The functions
// are loaded by name.
#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>

typedef const void *Ref;
// macOS takes more arguments than the rectangle; zeros do for them.
static Ref (*Create)(CGRect, void *, void *, void *, void *);
static CGContextRef (*ContextCreate)(Ref, void *, void *);
static void (*DrawInContext)(Ref, CGContextRef, void *, void *);
static void (*Release)(Ref);
static void (*SetBoundingBox)(Ref, CGRect);

static int failures;
#define CHECK(condition) \
    do { \
        if (!(condition)) { \
            fprintf(stderr, "line %d: %s\n", __LINE__, #condition); \
            failures++; \
        } \
    } while (0)

static unsigned char pixels[100 * 100 * 4];

static CGContextRef bitmap(void) {
    memset(pixels, 0, sizeof(pixels));
    CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
    CGContextRef context = CGBitmapContextCreate(pixels, 100, 100, 8, 400, space,
        (CGBitmapInfo)kCGImageAlphaPremultipliedLast);
    CGColorSpaceRelease(space);
    return context;
}

static BOOL painted(int x, int y) {
    return pixels[(99 - y) * 400 + x * 4 + 3] != 0;
}

static int paintedCount(void) {
    int count = 0;
    for (int i = 3; i < (int)sizeof(pixels); i += 4)
        count += pixels[i] != 0;
    return count;
}

static void play(Ref list) {
    CGContextRef target = bitmap();
    DrawInContext(list, target, NULL, NULL);
    CGContextRelease(target);
}

int main(void) {
#define LOAD(variable, name) \
    do { \
        variable = dlsym(RTLD_DEFAULT, name); \
        if (variable == NULL) { \
            fprintf(stderr, "missing %s\n", name); \
            return 1; \
        } \
    } while (0)
    LOAD(Create, "CGDisplayListCreateWithRect");
    LOAD(ContextCreate, "CGDisplayListContextCreate");
    LOAD(DrawInContext, "CGDisplayListDrawInContext");
    LOAD(Release, "CGDisplayListRelease");
    LOAD(SetBoundingBox, "CGDisplayListSetBoundingBox");

    Ref list = Create(CGRectMake(20, 20, 30, 30), NULL, NULL, NULL, NULL);
    CHECK(list != NULL);
    CGContextRef context = ContextCreate(list, NULL, NULL);
    CHECK(context != NULL);
    CHECK(CGRectEqualToRect(CGContextGetClipBoundingBox(context), CGRectMake(20, 20, 30, 30)));
    CGContextSetRGBFillColor(context, 1, 0, 0, 1);
    CGContextFillRect(context, CGRectMake(0, 0, 30, 30));
    play(list);
    CHECK(paintedCount() == 100 && painted(20, 20) && painted(29, 29));

    // Drawing after a playback shows in the next one, and so does a second context.
    CGContextFillRect(context, CGRectMake(40, 40, 20, 20));
    CGContextRelease(context);
    play(list);
    CHECK(paintedCount() == 200 && painted(49, 49) && !painted(50, 50));
    context = ContextCreate(list, NULL, NULL);
    CGContextSetRGBFillColor(context, 0, 1, 0, 1);
    CGContextFillRect(context, CGRectMake(20, 40, 10, 10));
    CGContextRelease(context);
    play(list);
    CHECK(paintedCount() == 300);

    // A new context starts afresh, whatever an earlier one was left with.
    Ref other = Create(CGRectMake(0, 0, 40, 40), NULL, NULL, NULL, NULL);
    CGContextRef first = ContextCreate(other, NULL, NULL);
    CGAffineTransform initial = CGContextGetCTM(first);
    CGContextSetRGBFillColor(first, 1, 0, 0, 1);
    CGContextSaveGState(first);
    CGContextTranslateCTM(first, 10, 0);
    CGContextClipToRect(first, CGRectMake(0, 0, 5, 5));
    CGContextRef second = ContextCreate(other, NULL, NULL);
    CHECK(second != first);
    CHECK(CGAffineTransformEqualToTransform(CGContextGetCTM(second), initial));
    CHECK(CGRectEqualToRect(CGContextGetClipBoundingBox(second), CGRectMake(0, 0, 40, 40)));
    CGContextFillRect(second, CGRectMake(20, 20, 10, 10));
    CGContextFillRect(first, CGRectMake(0, 0, 5, 5));
    CGContextRelease(first);
    CGContextRelease(second);
    CGContextRef both = bitmap();
    DrawInContext(other, both, NULL, NULL);
    CHECK(paintedCount() == 125);
    CHECK(pixels[(99 - 25) * 400 + 25 * 4] == 0); // the default colour, black
    CHECK(pixels[(99 - 2) * 400 + 12 * 4] == 255); // the first context is still red and moved
    CGContextRelease(both);
    Release(other);

    // The target's transform and clip apply, and its state stays.
    CGContextRef target = bitmap();
    CGContextTranslateCTM(target, -20, -20);
    CGContextClipToRect(target, CGRectMake(20, 20, 5, 100));
    DrawInContext(list, target, NULL, NULL);
    CHECK(paintedCount() == 100 && painted(0, 0) && !painted(5, 0));
    CHECK(CGContextGetCTM(target).tx == -20);
    CGContextRelease(target);

    // What a box touches is drawn whole.
    SetBoundingBox(list, CGRectMake(20, 20, 1, 1));
    play(list);
    CHECK(painted(20, 20) && painted(29, 29));

    CFRetain(list);
    Release(list);
    Release(list);
    Release(NULL);
    CHECK(ContextCreate(NULL, NULL, NULL) == NULL);
    play(NULL);
    CHECK(paintedCount() == 0);
    printf("coregraphics_display_list: %d failures\n", failures);
    return failures != 0;
}
