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

// WebKit's functions for Carbon applications. The 32-bit slices only (i386, ppc), as on macOS.
// Language rules as in HIWebView.m (GCC compiles the ppc slice).

#if !__LP64__

#import <AppKit/AppKit.h>
#import <WebKit/CarbonUtils.h>
#include <pthread.h>

// A Carbon application has no autorelease pool of its own around its event handling. Each run of
// the main run loop (nested runs too, such as a modal dialog's) gets a pool on entry, which is
// emptied each time that run is about to sleep and released when it exits, so that a nested run
// never empties a pool that the code below it still uses. A base pool takes what is autoreleased
// outside any run. Main thread only.
#define WKR_CARBON_POOL_DEPTH 64
static NSAutoreleasePool *carbonPools[WKR_CARBON_POOL_DEPTH];
static unsigned carbonPoolDepth;     // runs with a pool
static unsigned carbonUnpooledRuns;  // runs deeper than WKR_CARBON_POOL_DEPTH

static void runLoopEntered(CFRunLoopObserverRef observer, CFRunLoopActivity activity, void *info)
{
    (void)observer;
    (void)activity;
    (void)info;
    if (carbonPoolDepth < WKR_CARBON_POOL_DEPTH) {
        carbonPools[carbonPoolDepth++] = [[NSAutoreleasePool alloc] init];
    } else {
        carbonUnpooledRuns++;
    }
}

static void runLoopSleepsOrExits(CFRunLoopObserverRef observer, CFRunLoopActivity activity, void *info)
{
    (void)observer;
    (void)info;
    if (carbonUnpooledRuns > 0) {
        if (activity == kCFRunLoopExit) {
            carbonUnpooledRuns--;
        }
        return;
    }
    if (carbonPoolDepth == 0) {
        // a run that was entered before WebInitForCarbon(): it gets its pool now
        if (activity == kCFRunLoopBeforeWaiting) {
            carbonPools[carbonPoolDepth++] = [[NSAutoreleasePool alloc] init];
        }
        return;
    }
    [carbonPools[--carbonPoolDepth] release];
    carbonPools[carbonPoolDepth] = nil;
    if (activity == kCFRunLoopBeforeWaiting) {
        carbonPools[carbonPoolDepth++] = [[NSAutoreleasePool alloc] init];
    }
}

static void initForCarbon(void)
{
    CFRunLoopObserverRef observer;

    [[NSAutoreleasePool alloc] init];  // the base pool, never released
    NSApplicationLoad();
    // first on entry, last before sleeping and on exit, around the other observers that autorelease
    observer = CFRunLoopObserverCreate(NULL, kCFRunLoopEntry, true, -0x7FFFFFFF, runLoopEntered, NULL);
    if (observer != NULL) {
        CFRunLoopAddObserver(CFRunLoopGetMain(), observer, kCFRunLoopCommonModes);
        CFRelease(observer);
    }
    observer = CFRunLoopObserverCreate(NULL, kCFRunLoopBeforeWaiting | kCFRunLoopExit, true, 0x7FFFFFFF,
                                       runLoopSleepsOrExits, NULL);
    if (observer != NULL) {
        CFRunLoopAddObserver(CFRunLoopGetMain(), observer, kCFRunLoopCommonModes);
        CFRelease(observer);
    }
}

void WebInitForCarbon(void)
{
    static pthread_once_t once = PTHREAD_ONCE_INIT;
    pthread_once(&once, initForCarbon);
}

CGImageRef WebConvertNSImageToCGImageRef(NSImage *inImage)
{
    NSSize size;
    size_t width, height;
    CGColorSpaceRef colorSpace;
    CGContextRef context;
    CGImageRef image = NULL;
    NSAutoreleasePool *pool;

    if (inImage == nil) {
        return NULL;
    }
    size = [inImage size];
    width = (size_t)ceil(size.width);
    height = (size_t)ceil(size.height);
    if (width == 0 || height == 0) {
        return NULL;
    }
    colorSpace = CGColorSpaceCreateDeviceRGB();
    context = CGBitmapContextCreate(NULL, width, height, 8, width * 4, colorSpace,
                                    kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Host);
    CGColorSpaceRelease(colorSpace);
    if (context == NULL) {
        return NULL;
    }
    pool = [[NSAutoreleasePool alloc] init];
    [NSGraphicsContext saveGraphicsState];
    [NSGraphicsContext setCurrentContext:[NSGraphicsContext graphicsContextWithGraphicsPort:context flipped:NO]];
    [inImage drawInRect:NSMakeRect(0, 0, (CGFloat)width, (CGFloat)height)
               fromRect:NSZeroRect
              operation:NSCompositeCopy
               fraction:1.0];
    [NSGraphicsContext restoreGraphicsState];
    [pool release];
    image = CGBitmapContextCreateImage(context);
    CGContextRelease(context);
    return image;
}

#endif // !__LP64__
