/* SPDX-License-Identifier: GPL-3.0-only */

#pragma once

#include <CoreFoundation/CoreFoundation.h>
#include <CoreGraphics/CoreGraphics.h>
#include <stdbool.h>

__BEGIN_DECLS

typedef struct CGSVGDocument *CGSVGDocumentRef;

CGSVGDocumentRef CGSVGDocumentCreateFromData(CFDataRef data, CFDictionaryRef options);
CGSVGDocumentRef CGSVGDocumentCreateFromDataProvider(CGDataProviderRef provider, CFDictionaryRef options);
CGSVGDocumentRef CGSVGDocumentRetain(CGSVGDocumentRef document);
void CGSVGDocumentRelease(CGSVGDocumentRef document);
CGSize CGSVGDocumentGetCanvasSize(CGSVGDocumentRef document);
bool CGSVGDocumentContainsWideGamutContent(CGSVGDocumentRef document);
void CGContextDrawSVGDocument(CGContextRef context, CGSVGDocumentRef document);

__END_DECLS
