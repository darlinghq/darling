/*
This file is part of Darling.

Made by Lê Đình Quốc Hưng @bobbyshop-vui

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

// The snap command: renders a window two independent ways and compares them.
//  1. The view way: -[NSView cacheDisplayInRect:toBitmapImageRep:] on the window's frame view. It runs the drawing code
//     of the views and does not involve the window system or the compositor.
//  2. The compositor way: CGWindowListCreateImage for the window number, when the process has that function.
// Comparing them tells whether a blank window is blank because nothing is drawn, or because what is drawn does not reach the screen.
#import "uidebug.h"
#import <CoreGraphics/CoreGraphics.h>
#import <ImageIO/ImageIO.h>
#import <QuartzCore/QuartzCore.h>
#import <dlfcn.h>

// Statistics of one rendered image (pixels are RGBA, 8 bits per channel).
typedef struct {
    size_t width, height;
    size_t distinct;        // number of distinct pixel values, counted up to a cap
    BOOL distinctCapped;
    double dominantShare;   // share of the most common pixel value
    uint32_t dominant;
    double transparentShare; // share of pixels with alpha 0
    double mean[4];
} UIDImageStats;

// Draws an image into a fresh RGBA buffer so that images of any format can be compared; the caller frees the buffer; Example (#bybylang): ctx = bitmapContext(w, h); ctx.draw(image); return ctx.data
static uint8_t *UIDRender(CGImageRef image, size_t *width, size_t *height) {
    size_t w = CGImageGetWidth(image), h = CGImageGetHeight(image);
    if (w == 0 || h == 0) return NULL;
    // Allocates a zeroed buffer; Example (#bybylang): var buf = newSeq[uint8](size)
    uint8_t *pixels = calloc(w * h, 4);
    if (!pixels) return NULL;
    CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
    CGContextRef context = CGBitmapContextCreate(pixels, w, h, 8, w * 4, space, (CGBitmapInfo) kCGImageAlphaPremultipliedLast);
    CGColorSpaceRelease(space);
    if (!context) {
        // Releases the buffer pixels; Example (#bybylang): dealloc(pixels)
        free(pixels);
        return NULL;
    }
    CGContextSetBlendMode(context, kCGBlendModeCopy);
    CGContextDrawImage(context, CGRectMake(0, 0, w, h), image);
    CGContextRelease(context);
    *width = w;
    *height = h;
    return pixels;
}

// Counts distinct pixel values with a small open-addressing table (capped) and accumulates means; Example (#bybylang): for px in pixels: seen[hash(px)] += 1; sum += px
static void UIDAnalyze(const uint8_t *pixels, size_t width, size_t height, UIDImageStats *stats) {
    enum { kSlots = 1 << 16, kCap = kSlots / 2 };
    // Allocates a zeroed buffer; Example (#bybylang): var buf = newSeq[uint8](size)
    uint32_t *keys = calloc(kSlots, sizeof(uint32_t));
    // Allocates a zeroed buffer; Example (#bybylang): var buf = newSeq[uint8](size)
    uint32_t *counts = calloc(kSlots, sizeof(uint32_t));
    // Allocates a zeroed buffer; Example (#bybylang): var buf = newSeq[uint8](size)
    unsigned char *used = calloc(kSlots, 1);
    // Zeroes stats before it is used; Example (#bybylang): zeroMem(stats)
    memset(stats, 0, sizeof(*stats));
    stats->width = width;
    stats->height = height;
    size_t total = width * height, transparent = 0;
    double sum[4] = {0, 0, 0, 0};
    uint32_t bestCount = 0;
    // Loops i over the items; Example (#bybylang): for i in 0 ..< n
    for (size_t i = 0; i < total; i++) {
        const uint8_t *p = pixels + i * 4;
        uint32_t key = (uint32_t) p[0] | ((uint32_t) p[1] << 8) | ((uint32_t) p[2] << 16) | ((uint32_t) p[3] << 24);
        // Loops c over the items; Example (#bybylang): for c in 0 ..< n
        for (int c = 0; c < 4; c++) sum[c] += p[c];
        if (p[3] == 0) transparent++;
        if (!keys || !counts || !used) continue;
        uint32_t slot = (key * 2654435761u) >> 16;
        // Loops probe over the items; Example (#bybylang): for probe in 0 ..< n
        for (int probe = 0; probe < kSlots; probe++, slot = (slot + 1) & (kSlots - 1)) {
            if (!used[slot]) {
                if (stats->distinct >= kCap) { stats->distinctCapped = YES; break; }
                used[slot] = 1;
                keys[slot] = key;
                stats->distinct++;
            }
            if (keys[slot] == key) {
                counts[slot]++;
                if (counts[slot] > bestCount) { bestCount = counts[slot]; stats->dominant = key; }
                break;
            }
        }
    }
    // Releases the buffer keys; Example (#bybylang): dealloc(keys)
    free(keys);
    // Releases the buffer counts; Example (#bybylang): dealloc(counts)
    free(counts);
    // Releases the buffer used; Example (#bybylang): dealloc(used)
    free(used);
    stats->dominantShare = total ? (double) bestCount / (double) total : 0;
    stats->transparentShare = total ? (double) transparent / (double) total : 0;
    // Loops c over the items; Example (#bybylang): for c in 0 ..< n
    for (int c = 0; c < 4; c++) stats->mean[c] = total ? sum[c] / (double) total : 0;
}

// A uniform image (one colour, or nearly all one colour) draws nothing that a person would call content; Example (#bybylang): stats.dominantShare > 0.99
static BOOL UIDLooksBlank(const UIDImageStats *s) {
    return s->width == 0 || (!s->distinctCapped && s->distinct <= 1) || s->dominantShare >= 0.9995;
}

// Text form of the image statistics; Example (#bybylang): $stats
static NSString *UIDStatsText(const UIDImageStats *s) {
    return [NSString stringWithFormat: @"%zux%zu, %@%zu distinct colours, dominant %02x%02x%02x%02x covers %.2f%%, transparent %.2f%%, "
            @"mean rgba=(%.1f,%.1f,%.1f,%.1f)%@", s->width, s->height, s->distinctCapped ? @">=" : @"", s->distinct,
            s->dominant & 0xff, (s->dominant >> 8) & 0xff, (s->dominant >> 16) & 0xff, (s->dominant >> 24) & 0xff,
            s->dominantShare * 100, s->transparentShare * 100, s->mean[0], s->mean[1], s->mean[2], s->mean[3],
            UIDLooksBlank(s) ? @"  => BLANK" : @"  => has content"];
}

// Image statistics as a dictionary; Example (#bybylang): %{"distinct": s.distinct, "mean": s.mean}
static NSDictionary *UIDStatsModel(const UIDImageStats *s) {
    return @{@"width": @(s->width), @"height": @(s->height), @"distinctColors": @(s->distinct), @"distinctCapped": @(s->distinctCapped),
             @"dominantShare": UIDNumber(s->dominantShare), @"dominantRGBA": [NSString stringWithFormat: @"%08x", s->dominant],
             @"transparentShare": UIDNumber(s->transparentShare), @"blank": @(UIDLooksBlank(s))};
}

// Writes a CGImage as PNG with ImageIO; Example (#bybylang): dest = createDestination(path, "public.png"); dest.add(image); dest.finalize()
static BOOL UIDWritePNG(CGImageRef image, NSString *path) {
    NSURL *url = [NSURL fileURLWithPath: path];
    CGImageDestinationRef destination = CGImageDestinationCreateWithURL((CFURLRef) url, CFSTR("public.png"), 1, NULL);
    if (!destination) return NO;
    CGImageDestinationAddImage(destination, image, NULL);
    BOOL ok = CGImageDestinationFinalize(destination);
    CFRelease(destination);
    return ok;
}

// The window's picture produced by drawing its views into a bitmap. Returns a retained CGImage, or NULL with *err set; Example (#bybylang): view.cacheDisplay(bounds, bitmap)
static CGImageRef UIDViewImage(NSWindow *window, BOOL contentOnly, NSString **err) {
    NSView *view = contentOnly ? [window contentView] : ([[window contentView] superview] ?: [window contentView]);
    if (view == nil) {
        if (err) *err = @"the window has no content view";
        return NULL;
    }
    NSRect bounds = [view bounds];
    if (bounds.size.width < 1 || bounds.size.height < 1) {
        if (err) *err = [NSString stringWithFormat: @"the view to render has an empty size %@", NSStringFromRect(bounds)];
        return NULL;
    }
    NSBitmapImageRep *rep = [view bitmapImageRepForCachingDisplayInRect: bounds];
    if (rep == nil) {
        if (err) *err = @"-bitmapImageRepForCachingDisplayInRect: returned nil";
        return NULL;
    }
    [view cacheDisplayInRect: bounds toBitmapImageRep: rep];
    CGImageRef image = [rep CGImage];
    if (image == NULL) {
        if (err) *err = @"the rendered NSBitmapImageRep has no CGImage";
        return NULL;
    }
    return CGImageRetain(image);
}

// Number of layers in a tree and how many of them hold contents; Example (#bybylang): total += 1; if layer.contents != nil: withContents += 1
static void UIDCountLayers(CALayer *layer, NSUInteger *total, NSUInteger *withContents, int depth) {
    if (depth > 256) return;
    (*total)++;
    if ([layer contents] != nil) (*withContents)++;
    for (CALayer *sub in [[[layer sublayers] copy] autorelease]) UIDCountLayers(sub, total, withContents, depth + 1);
}

// The window's picture produced by rendering the layer tree of its content view with -[CALayer renderInContext:], in points.
// Returns a retained CGImage or NULL with *why set; also reports how many layers exist and hold contents; Example (#bybylang): layer.render(ctx)
static CGImageRef UIDLayerImage(NSWindow *window, NSUInteger *total, NSUInteger *withContents, NSString **why) {
    NSView *content = [window contentView];
    CALayer *layer = [content layer] ?: [[content superview] layer];
    if (layer == nil) {
        if (why) *why = @"the content view is not layer-backed";
        return NULL;
    }
    UIDCountLayers(layer, total, withContents, 0);
    CGRect bounds = [layer bounds];
    size_t w = (size_t) ceil(bounds.size.width), h = (size_t) ceil(bounds.size.height);
    if (w == 0 || h == 0) {
        if (why) *why = @"the root layer has an empty size";
        return NULL;
    }
    CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
    CGContextRef context = CGBitmapContextCreate(NULL, w, h, 8, w * 4, space, (CGBitmapInfo) kCGImageAlphaPremultipliedLast);
    CGColorSpaceRelease(space);
    if (!context) {
        if (why) *why = @"cannot create a bitmap context";
        return NULL;
    }
    [layer renderInContext: context];
    CGImageRef image = CGBitmapContextCreateImage(context);
    CGContextRelease(context);
    if (!image && why) *why = @"the layer render produced no image";
    return image;
}

typedef CGImageRef (*UIDWindowListCreateImage)(CGRect, uint32_t, uint32_t, uint32_t);

// The window's picture as the window system composes it. Returns a retained CGImage, or NULL with *why set; Example (#bybylang): windowListCreateImage(window.windowNumber)
static CGImageRef UIDCompositorImage(NSWindow *window, NSString **why) {
    UIDWindowListCreateImage create = (UIDWindowListCreateImage) dlsym(RTLD_DEFAULT, "CGWindowListCreateImage");
    if (create == NULL) {
        if (why) *why = @"CGWindowListCreateImage is not available in this process";
        return NULL;
    }
    if ([window windowNumber] <= 0) {
        if (why) *why = @"the window has no window number (it is not on screen)";
        return NULL;
    }
    // kCGWindowListOptionIncludingWindow = 1<<3 and kCGWindowImageBoundsIgnoreFraming = 1<<0 in the public CGWindow.h.
    CGImageRef image = create(CGRectNull, 1u << 3, (uint32_t) [window windowNumber], 1u << 0);
    if (image == NULL && why) *why = @"CGWindowListCreateImage returned NULL";
    return image;
}

// The snap command: writes the window picture to a PNG and compares sources; Example (#bybylang): writePNG(viewImage(w), path)
NSString *UIDCmdSnap(UIDArgs *args, NSString **err) {
    if (!UIDRequireApp(err)) return nil;
    if ([args->positional count] != 2) {
        if (err) *err = @"usage: snap <window> <file.png> [--content] [--no-compositor]";
        return nil;
    }
    NSWindow *window = UIDWindowArg([args->positional objectAtIndex: 0], err);
    if (window == nil) return nil;
    NSString *path = [args->positional objectAtIndex: 1];
    NSString *viewError = nil;
    CGImageRef viewImage = UIDViewImage(window, [args->flags containsObject: @"content"], &viewError);
    if (viewImage == NULL) {
        if (err) *err = [NSString stringWithFormat: @"cannot render the views of window %@: %@", [args->positional objectAtIndex: 0], viewError];
        return nil;
    }
    if (!UIDWritePNG(viewImage, path)) {
        CGImageRelease(viewImage);
        if (err) *err = [NSString stringWithFormat: @"cannot write PNG to %@", path];
        return nil;
    }
    size_t vw = 0, vh = 0;
    uint8_t *viewPixels = UIDRender(viewImage, &vw, &vh);
    UIDImageStats viewStats;
    if (viewPixels) UIDAnalyze(viewPixels, vw, vh, &viewStats);
    // Zeroes viewStats before it is used; Example (#bybylang): zeroMem(viewStats)
    else memset(&viewStats, 0, sizeof(viewStats));
    CGImageRelease(viewImage);

    // Third picture: the layer tree rendered directly.
    NSUInteger layerTotal = 0, layerWithContents = 0;
    NSString *layerWhy = nil, *layerPath = nil;
    size_t lw = 0, lh = 0;
    uint8_t *layerPixels = NULL;
    UIDImageStats layerStats;
    // Zeroes layerStats before it is used; Example (#bybylang): zeroMem(layerStats)
    memset(&layerStats, 0, sizeof(layerStats));
    CGImageRef layerImage = UIDLayerImage(window, &layerTotal, &layerWithContents, &layerWhy);
    if (layerImage) {
        NSString *base = [path hasSuffix: @".png"] ? [path substringToIndex: [path length] - 4] : path;
        layerPath = [base stringByAppendingString: @".layers.png"];
        if (!UIDWritePNG(layerImage, layerPath)) layerPath = nil;
        layerPixels = UIDRender(layerImage, &lw, &lh);
        if (layerPixels) UIDAnalyze(layerPixels, lw, lh, &layerStats);
        CGImageRelease(layerImage);
    }

    NSString *compositorPath = nil, *compositorWhy = nil;
    uint8_t *compPixels = NULL;
    size_t cw = 0, ch = 0;
    UIDImageStats compStats;
    // Zeroes compStats before it is used; Example (#bybylang): zeroMem(compStats)
    memset(&compStats, 0, sizeof(compStats));
    if (![args->flags containsObject: @"no-compositor"]) {
        CGImageRef compImage = UIDCompositorImage(window, &compositorWhy);
        if (compImage) {
            NSString *base = [path hasSuffix: @".png"] ? [path substringToIndex: [path length] - 4] : path;
            compositorPath = [base stringByAppendingString: @".compositor.png"];
            if (!UIDWritePNG(compImage, compositorPath)) {
                compositorWhy = [NSString stringWithFormat: @"cannot write PNG to %@", compositorPath];
                compositorPath = nil;
            }
            compPixels = UIDRender(compImage, &cw, &ch);
            if (compPixels) UIDAnalyze(compPixels, cw, ch, &compStats);
            else compositorWhy = compositorWhy ?: @"the compositor image could not be decoded";
            CGImageRelease(compImage);
        }
    } else {
        compositorWhy = @"skipped by --no-compositor";
    }

    // Verdict from the two images.
    NSString *verdict;
    NSMutableDictionary *diff = [NSMutableDictionary dictionary];
    BOOL viewBlank = viewPixels == NULL || UIDLooksBlank(&viewStats);
    if (compPixels == NULL) {
        verdict = viewBlank ? @"the views drew nothing visible (blank render); no compositor image to compare"
                            : @"the views draw visible content; no compositor image to compare";
    } else {
        BOOL compBlank = UIDLooksBlank(&compStats);
        if (!viewBlank && compBlank) verdict = @"views draw content but the compositor image is blank: the content is lost between drawing and the screen";
        else if (viewBlank && !compBlank) verdict = @"the compositor image has content but the view render is blank: what is on screen does not come from these views' drawing";
        else if (viewBlank && compBlank) verdict = @"both images are blank: the views draw nothing visible";
        else verdict = @"both images have content";
        if (vw == cw && vh == ch) {
            size_t different = 0;
            double sumDelta = 0;
            // Loops i over the items; Example (#bybylang): for i in 0 ..< n
            for (size_t i = 0; i < vw * vh; i++) {
                int maxDelta = 0;
                // Loops c over the items; Example (#bybylang): for c in 0 ..< n
                for (int c = 0; c < 4; c++) {
                    int d = abs((int) viewPixels[i * 4 + c] - (int) compPixels[i * 4 + c]);
                    if (d > maxDelta) maxDelta = d;
                }
                sumDelta += maxDelta;
                if (maxDelta > 8) different++;
            }
            double share = (double) different / (double) (vw * vh);
            [diff setObject: UIDNumber(share) forKey: @"differentShare"];
            [diff setObject: UIDNumber(sumDelta / (double) (vw * vh)) forKey: @"meanMaxChannelDelta"];
            if (!viewBlank && !compBlank) verdict = [verdict stringByAppendingFormat: @"; %.2f%% of pixels differ by more than 8/255", share * 100];
        } else {
            [diff setObject: @"sizes differ, pixel comparison skipped" forKey: @"note"];
            verdict = [verdict stringByAppendingFormat: @"; sizes differ (%zux%zu vs %zux%zu), pixels not compared", vw, vh, cw, ch];
        }
    }
    BOOL layerBlank = layerPixels == NULL || UIDLooksBlank(&layerStats);
    NSString *layerVerdict = nil;
    if (layerPixels && viewBlank && !layerBlank) {
        layerVerdict = @"the layer tree renders with content but the view render is blank: layer-backed content is not part of the view render (-cacheDisplayInRect:)";
    } else if (layerPixels && layerBlank && layerWithContents > 0) {
        layerVerdict = [NSString stringWithFormat: @"%lu layer(s) hold contents but the layer render is blank: the contents do not reach the layer render (layer geometry, opacity or the contents themselves)", (unsigned long) layerWithContents];
    } else if (layerPixels && layerBlank) {
        layerVerdict = @"the layer tree has no layer with contents: nothing was drawn into any layer";
    }
    if (args->json) {
        NSMutableDictionary *model = [NSMutableDictionary dictionary];
        if (layerPixels) {
            [model setObject: UIDStatsModel(&layerStats) forKey: @"layerStats"];
            [model setObject: @{@"layers": @(layerTotal), @"layersWithContents": @(layerWithContents)} forKey: @"layerCounts"];
        }
        if (layerPath) [model setObject: layerPath forKey: @"layerPNG"];
        if (layerWhy) [model setObject: layerWhy forKey: @"layerRenderUnavailable"];
        if (layerVerdict) [model setObject: layerVerdict forKey: @"layerVerdict"];
        [model setObject: path forKey: @"viewPNG"];
        if (viewPixels) [model setObject: UIDStatsModel(&viewStats) forKey: @"viewStats"];
        if (compositorPath) [model setObject: compositorPath forKey: @"compositorPNG"];
        if (compPixels) [model setObject: UIDStatsModel(&compStats) forKey: @"compositorStats"];
        if (compositorWhy) [model setObject: compositorWhy forKey: @"compositorUnavailable"];
        [model setObject: diff forKey: @"comparison"];
        [model setObject: verdict forKey: @"verdict"];
        // Releases the buffer viewPixels; Example (#bybylang): dealloc(viewPixels)
        free(viewPixels);
        // Releases the buffer compPixels; Example (#bybylang): dealloc(compPixels)
        free(compPixels);
        // Releases the buffer layerPixels; Example (#bybylang): dealloc(layerPixels)
        free(layerPixels);
        return UIDJSON(model, err);
    }
    NSMutableString *out = [NSMutableString string];
    [out appendFormat: @"window[%@] \"%@\"\n", [args->positional objectAtIndex: 0], [window title]];
    [out appendFormat: @"view render  : %@  (%@)\n", path, viewPixels ? UIDStatsText(&viewStats) : @"could not be analysed"];
    if (compPixels) [out appendFormat: @"compositor   : %@  (%@)\n", compositorPath ?: @"(not saved)", UIDStatsText(&compStats)];
    else [out appendFormat: @"compositor   : unavailable: %@\n", compositorWhy];
    if (layerPixels) [out appendFormat: @"layer render : %@  (%@; %lu layer(s), %lu with contents)\n", layerPath ?: @"(not saved)", UIDStatsText(&layerStats),
                          (unsigned long) layerTotal, (unsigned long) layerWithContents];
    else [out appendFormat: @"layer render : unavailable: %@\n", layerWhy];
    [out appendFormat: @"verdict      : %@\n", verdict];
    if (layerVerdict) [out appendFormat: @"layers       : %@\n", layerVerdict];
    // Releases the buffer viewPixels; Example (#bybylang): dealloc(viewPixels)
    free(viewPixels);
    // Releases the buffer compPixels; Example (#bybylang): dealloc(compPixels)
    free(compPixels);
    // Releases the buffer layerPixels; Example (#bybylang): dealloc(layerPixels)
    free(layerPixels);
    return out;
}
