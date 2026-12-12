/* SPDX-License-Identifier: GPL-3.0-only */

#include <CoreFoundation/CFRuntime.h>
#include <CoreSVG/CGSVGDocument.h>
#include <CoreSVG/DarlingSVGSupport.h>

#include "SVGRenderer.h"

#include <limits.h>
#include <math.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdlib.h>

struct CGSVGDocument {
    CFRuntimeBase base;
    DarlingSVGRenderer *renderer;
    CGSize canvas;
    bool contains_wide_gamut;
    pthread_mutex_t render_lock;
};

static CFTypeID document_type;

static void destroy_document(CFTypeRef object)
{
    CGSVGDocumentRef document = (CGSVGDocumentRef)object;
    if (document->renderer) {
        svg_renderer_destroy(document->renderer);
        pthread_mutex_destroy(&document->render_lock);
    }
}

static void register_document_type(void)
{
    static const CFRuntimeClass type = {
        .className = "CGSVGDocument",
        .finalize = destroy_document
    };
    document_type = _CFRuntimeRegisterClass(&type);
}

CGSVGDocumentRef CGSVGDocumentCreateFromData(CFDataRef data, CFDictionaryRef options)
{
    (void)options;
    if (!data) {
        return NULL;
    }
    CFIndex length = CFDataGetLength(data);
    if (length <= 0 || length > INT_MAX) {
        return NULL;
    }

    DarlingSVGRenderer *renderer = svg_renderer_create(CFDataGetBytePtr(data), (uint32_t)length);
    if (!renderer) {
        return NULL;
    }
    DarlingSVGDimensions dimensions;
    svg_renderer_dimensions(renderer, &dimensions);

    static pthread_once_t type_once = PTHREAD_ONCE_INIT;
    pthread_once(&type_once, register_document_type);
    CGSVGDocumentRef document = (CGSVGDocumentRef)_CFRuntimeCreateInstance(NULL, document_type,
        sizeof(*document) - sizeof(CFRuntimeBase), NULL);
    if (!document) {
        svg_renderer_destroy(renderer);
        return NULL;
    }
    document->renderer = NULL;
    if (pthread_mutex_init(&document->render_lock, NULL) != 0) {
        CFRelease(document);
        svg_renderer_destroy(renderer);
        return NULL;
    }
    document->renderer = renderer;
    document->canvas = CGSizeMake(dimensions.width, dimensions.height);
    document->contains_wide_gamut = svg_renderer_contains_wide_gamut(renderer);
    return document;
}

CGSVGDocumentRef CGSVGDocumentCreateFromDataProvider(CGDataProviderRef provider, CFDictionaryRef options)
{
    if (!provider) {
        return NULL;
    }
    CFDataRef data = CGDataProviderCopyData(provider);
    if (!data) {
        return NULL;
    }
    CGSVGDocumentRef document = CGSVGDocumentCreateFromData(data, options);
    CFRelease(data);
    return document;
}

CGSVGDocumentRef CGSVGDocumentRetain(CGSVGDocumentRef document)
{
    return document ? (CGSVGDocumentRef)CFRetain(document) : NULL;
}

void CGSVGDocumentRelease(CGSVGDocumentRef document)
{
    if (document) {
        CFRelease(document);
    }
}

CGSize CGSVGDocumentGetCanvasSize(CGSVGDocumentRef document)
{
    return document ? document->canvas : CGSizeZero;
}

bool CGSVGDocumentContainsWideGamutContent(CGSVGDocumentRef document)
{
    return document && document->contains_wide_gamut;
}

CGRect DarlingSVGDocumentGetLayerBounds(CGSVGDocumentRef document, const char *fragment)
{
    if (!document || !fragment || fragment[0] != '#' || fragment[1] == '\0') {
        return CGRectNull;
    }
    pthread_mutex_lock(&document->render_lock);
    CGRect bounds = svg_renderer_layer_bounds(document->renderer, fragment);
    pthread_mutex_unlock(&document->render_lock);
    return bounds;
}

void CGContextDrawSVGDocument(CGContextRef context, CGSVGDocumentRef document)
{
    if (!context || !document || document->canvas.width <= 0 || document->canvas.height <= 0) {
        return;
    }

    CGSize canvas = document->canvas;
    CGAffineTransform transform = CGContextGetUserSpaceToDeviceSpaceTransform(context);
    double width = ceil(hypot(transform.a, transform.b) * canvas.width);
    double height = ceil(hypot(transform.c, transform.d) * canvas.height);
    /* Cairo's raster surface is bounded by the signed fixed-point coordinates
     * used by Pixman. Check the dimensions before narrowing to an integer. */
    if (!(width > 0 && width < 32768 && height > 0 && height < 32768) ||
        width * height > INT_MAX / 4) {
        return;
    }

    pthread_mutex_lock(&document->render_lock);
    CGImageRef image = svg_renderer_image(document->renderer, canvas, (uint32_t)width, (uint32_t)height);
    pthread_mutex_unlock(&document->render_lock);
    if (image) {
        CGContextDrawImage(context, CGRectMake(0, 0, canvas.width, canvas.height), image);
        CGImageRelease(image);
    }
}
