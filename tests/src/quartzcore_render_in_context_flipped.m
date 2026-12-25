// Copyright (C) 2026 Lubos Dolezel
//
// -[CALayer renderInContext:] of layer trees with geometryFlipped layers: which way up the contents of a layer come
// out. The expected results are those of macOS 26.7.3.

#import <QuartzCore/QuartzCore.h>
#include <stdio.h>
#include <string.h>

enum { WIDTH = 20, HEIGHT = 40 };

static int failures;

// The top half of the image is red, the bottom half blue.
static CGImageRef halves(void)
{
    CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
    CGContextRef context = CGBitmapContextCreate(NULL, 10, 10, 8, 40, space, kCGImageAlphaPremultipliedLast);
    CGContextSetRGBFillColor(context, 1, 0, 0, 1);
    CGContextFillRect(context, CGRectMake(0, 5, 10, 5));
    CGContextSetRGBFillColor(context, 0, 0, 1, 1);
    CGContextFillRect(context, CGRectMake(0, 0, 10, 5));
    CGImageRef image = CGBitmapContextCreateImage(context);
    CGContextRelease(context);
    CGColorSpaceRelease(space);
    return image;
}

// Renders the root and checks the colors of the pixel rows (0 at the top) around y = top and y = top + 5.
static void expect(CALayer *root, int top, char upper, char lower, const char *what)
{
    static unsigned char pixels[HEIGHT * WIDTH * 4];
    memset(pixels, 0, sizeof(pixels));
    CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
    CGContextRef context =
        CGBitmapContextCreate(pixels, WIDTH, HEIGHT, 8, WIDTH * 4, space, kCGImageAlphaPremultipliedLast);
    [root renderInContext: context];
    CGContextRelease(context);
    CGColorSpaceRelease(space);

    char got[2];
    for (int i = 0; i < 2; i++) {
        unsigned char *p = pixels + ((top + 2 + 5 * i) * WIDTH + 4) * 4;
        got[i] = p[0] > 128 ? 'R' : p[2] > 128 ? 'B' : '-';
    }
    if (got[0] != upper || got[1] != lower) {
        printf("FAIL: %s: %c%c, expected %c%c\n", what, got[0], got[1], upper, lower);
        failures++;
    }
}

static CALayer *layer(CGRect frame, BOOL flipped)
{
    CALayer *layer = [CALayer layer];
    layer.frame = frame;
    layer.geometryFlipped = flipped;
    return layer;
}

int main(void)
{
    @autoreleasepool {
        CGImageRef image = halves();
        CGRect full = CGRectMake(0, 0, WIDTH, HEIGHT), small = CGRectMake(0, 0, 10, 10);
        for (int rootFlipped = 0; rootFlipped < 2; rootFlipped++) {
            // The image comes out upside down exactly when the receiver is flipped: the receiver's flip does not move
            // its sublayers in the output, and a sublayer's or an intermediate layer's flip leaves the image as it is.
            char upper = rootFlipped ? 'B' : 'R', lower = rootFlipped ? 'R' : 'B';

            CALayer *root = layer(small, rootFlipped);
            root.contents = (id) image;
            expect(root, 30, upper, lower, "receiver's contents");

            for (int flipped = 0; flipped < 2; flipped++) {
                root = layer(full, rootFlipped);
                CALayer *child = layer(small, flipped);
                child.contents = (id) image;
                [root addSublayer: child];
                expect(root, 30, upper, lower, "sublayer's contents");
            }

            // A flipped layer between the two moves the grandchild to the top.
            for (int flipped = 0; flipped < 2; flipped++) {
                root = layer(full, rootFlipped);
                CALayer *middle = layer(full, YES);
                CALayer *grandchild = layer(small, flipped);
                grandchild.contents = (id) image;
                [root addSublayer: middle];
                [middle addSublayer: grandchild];
                expect(root, 0, upper, lower, "sublayer of a flipped sublayer");
            }
        }
        CGImageRelease(image);
    }
    printf("%d failures\n", failures);
    return failures != 0;
}
