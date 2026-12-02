// Copyright (C) 2026 Darling Developers
//
// SCNView holds a scene and its presentation settings, restores them from an archived view, and draws the
// background color only: there is no 3D rendering. The properties and their NSView base are documented in
// https://developer.apple.com/documentation/scenekit/scnview; an unset background is not drawn, a set one
// fills the view.
#import <SceneKit/SceneKit.h>
#import <AppKit/AppKit.h>
#include <math.h>
#include <stdio.h>

static int gFailures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); gFailures++; } } while (0)

// An archived SCNView writes the settings under the keys the decoder reads; the subclass stands in for the
// encoding side that a nib editor provides.
@interface ArchivedSCNView : SCNView
@end

@implementation ArchivedSCNView
- (void)encodeWithCoder:(NSCoder *)coder
{
    [super encodeWithCoder:coder];
    [coder encodeBool:[self allowsCameraControl] forKey:@"allowsCameraControl"];
    [coder encodeBool:[self autoenablesDefaultLighting] forKey:@"autoenablesDefaultLighting"];
    [coder encodeBool:[self loops] forKey:@"loops"];
    [coder encodeBool:[self isPlaying] forKey:@"playing"];
    [coder encodeBool:[self isJitteringEnabled] forKey:@"jitteringEnabled"];
    [coder encodeObject:[self backgroundColor] forKey:@"backgroundColor"];
}
@end

static NSColor *PixelAfterDrawing(SCNView *view)
{
    NSBitmapImageRep *rep = [[[NSBitmapImageRep alloc] initWithBitmapDataPlanes:NULL pixelsWide:8 pixelsHigh:8
                                                                  bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES
                                                                       isPlanar:NO colorSpaceName:NSCalibratedRGBColorSpace
                                                                    bytesPerRow:0 bitsPerPixel:32] autorelease];
    // Start from a known, different pixel value so that drawing nothing is visible.
    unsigned char *bytes = [rep bitmapData];
    for (int i = 0; i < [rep bytesPerRow] * 8; i++)
        bytes[i] = i % 4 == 3 ? 0xff : 0x7f;
    NSGraphicsContext *context = [NSGraphicsContext graphicsContextWithBitmapImageRep:rep];
    [NSGraphicsContext saveGraphicsState];
    [NSGraphicsContext setCurrentContext:context];
    [view drawRect:NSMakeRect(0, 0, 8, 8)];
    [context flushGraphics];
    [NSGraphicsContext restoreGraphicsState];
    return [rep colorAtX:3 y:3];
}

int main(void)
{
    @autoreleasepool {
        SCNView *view = [[[SCNView alloc] initWithFrame:NSMakeRect(0, 0, 8, 8)] autorelease];
        CHECK([view isKindOfClass:[NSView class]]);
        CHECK([view scene] == nil && [view backgroundColor] == nil && [view delegate] == nil);
        CHECK(![view allowsCameraControl] && ![view autoenablesDefaultLighting] && ![view loops]);
        CHECK(![view isPlaying] && ![view isJitteringEnabled] && ![view rendersContinuously]);

        SCNScene *scene = [[[SCNScene alloc] init] autorelease];
        id delegate = [[[NSObject alloc] init] autorelease];
        [view setScene:scene];
        [view setDelegate:delegate];
        [view setAllowsCameraControl:YES];
        [view setAutoenablesDefaultLighting:YES];
        [view setLoops:YES];
        [view setJitteringEnabled:YES];
        CHECK([view scene] == scene && [view delegate] == delegate);
        CHECK([view allowsCameraControl] && [view autoenablesDefaultLighting] && [view loops] && [view isJitteringEnabled]);

        [view play:nil];
        CHECK([view isPlaying]);
        [view pause:nil];
        CHECK(![view isPlaying]);
        [view play:nil];
        [view stop:nil];
        CHECK(![view isPlaying]);

        // No background color: nothing is drawn.
        NSColor *pixel = PixelAfterDrawing(view);
        CGFloat r, g, b, a;
        [pixel getRed:&r green:&g blue:&b alpha:&a];
        CHECK(fabs(r - 0x7f / 255.0) < 0.01);

        // A background color fills the view.
        [view setBackgroundColor:[NSColor colorWithCalibratedRed:1 green:0 blue:0 alpha:1]];
        pixel = PixelAfterDrawing(view);
        [pixel getRed:&r green:&g blue:&b alpha:&a];
        CHECK(fabs(r - 1) < 0.01 && fabs(g) < 0.01 && fabs(b) < 0.01 && fabs(a - 1) < 0.01);

        // The clear color draws nothing over what is behind the view.
        [view setBackgroundColor:[NSColor clearColor]];
        pixel = PixelAfterDrawing(view);
        [pixel getRed:&r green:&g blue:&b alpha:&a];
        CHECK(fabs(r - 0x7f / 255.0) < 0.01);

        // Preparing objects reports that nothing could be prepared, as there is no renderer.
        __block BOOL prepared = YES;
        [view prepareObjects:[NSArray array] withCompletionHandler:^(BOOL success) { prepared = success; }];
        CHECK(!prepared);

        // An archived view restores its settings.
        ArchivedSCNView *source = [[[ArchivedSCNView alloc] initWithFrame:NSMakeRect(1, 2, 30, 40)] autorelease];
        [source setAllowsCameraControl:YES];
        [source setLoops:YES];
        [source setPlaying:YES];
        [source setBackgroundColor:[NSColor colorWithCalibratedRed:0 green:1 blue:0 alpha:1]];
        NSData *archive = [NSKeyedArchiver archivedDataWithRootObject:source];
        SCNView *restored = [NSKeyedUnarchiver unarchiveObjectWithData:archive];
        CHECK(restored != nil && [restored isKindOfClass:[SCNView class]]);
        CHECK(NSEqualRects([restored frame], NSMakeRect(1, 2, 30, 40)));
        CHECK([restored allowsCameraControl] && [restored loops] && [restored isPlaying]);
        CHECK(![restored autoenablesDefaultLighting] && ![restored isJitteringEnabled]);
        [[restored backgroundColor] getRed:&r green:&g blue:&b alpha:&a];
        CHECK(fabs(g - 1) < 0.01 && fabs(r) < 0.01);
    }
    if (gFailures) {
        printf("%d checks failed\n", gFailures);
        return 1;
    }
    printf("OK\n");
    return 0;
}
