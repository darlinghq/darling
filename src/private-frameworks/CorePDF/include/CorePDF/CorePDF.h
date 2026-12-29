/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef DARLING_COREPDF_H
#define DARLING_COREPDF_H

#include <CoreGraphics/CoreGraphics.h>

CF_EXTERN_C_BEGIN

// A private framework of macOS: the names are what programs import, the signatures were
// found by calling them (see PROVENANCE.md).

typedef const void *CGPDFLayoutRef;
typedef struct CGPDFNode *CGPDFNodeRef;
typedef const void *CGPDFSelectionRef;

// The layout belongs to the page. Character indices count the line breaks of the page's text.
CG_EXTERN CGPDFLayoutRef CGPDFPageGetLayout(CGPDFPageRef page);
CG_EXTERN void CGPDFPageRemoveLayout(CGPDFPageRef page);
CG_EXTERN CGPDFNodeRef CGPDFLayoutGetRootNode(CGPDFLayoutRef layout);
CG_EXTERN CGRect CGPDFLayoutGetCharacterBounds(CGPDFLayoutRef layout, CFIndex index);

CG_EXTERN CGPDFNodeRef CGPDFNodeRetain(CGPDFNodeRef node);
CG_EXTERN void CGPDFNodeRelease(CGPDFNodeRef node);
CG_EXTERN CFIndex CGPDFNodeGetType(CGPDFNodeRef node);
CG_EXTERN CFIndex CGPDFNodeGetChildCount(CGPDFNodeRef node);
CG_EXTERN CGPDFNodeRef CGPDFNodeGetChild(CGPDFNodeRef node, CFIndex index);
CG_EXTERN CGRect CGPDFNodeGetBounds(CGPDFNodeRef node);
CG_EXTERN CGFloat CGPDFNodeGetRotation(CGPDFNodeRef node);
CG_EXTERN CFIndex CGPDFNodeGetZ(CGPDFNodeRef node);
CG_EXTERN CFRange CGPDFNodeGetTextRange(CGPDFNodeRef node);

// Selection indices do not count line breaks. There is one range for each selected line.
CG_EXTERN CGPDFSelectionRef CGPDFSelectionCreateInRect(CGPDFPageRef page, CGRect rect);
CG_EXTERN void CGPDFSelectionRelease(CGPDFSelectionRef selection);
CG_EXTERN CFIndex CGPDFSelectionGetNumberOfTextRanges(CGPDFSelectionRef selection);
CG_EXTERN CFRange CGPDFSelectionGetTextRange(CGPDFSelectionRef selection, CFIndex index);

CF_EXTERN_C_END

#endif
