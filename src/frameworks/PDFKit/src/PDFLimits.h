// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Darling Developers
// Says that a limit of PDFKit is reached, once for each limit and document.

#import <Foundation/Foundation.h>

typedef enum {
    DarlingPDFLimitText,
    DarlingPDFLimitOutlineItems,
    DarlingPDFLimitPageAnnotations,
    DarlingPDFLimitDocumentAnnotations,
    DarlingPDFLimitValues,
    DarlingPDFLimitBytes,
    DarlingPDFLimitKeywords,
} DarlingPDFLimit;

// How many entries of a page's /Annots are read. A page that would have more after a save is not saved: what was added
// stands behind the others and would be gone when the file is opened again. GUESS: far more than a real page has.
enum { DarlingPDFMaximumAnnotationsOfPage = 100000 };

// `logged` is the document's own, zero at first.
static inline void DarlingPDFNoteLimit(unsigned *logged, DarlingPDFLimit limit)
{
    static const char *const what[] = {"text", "outline items", "annotations on a page",
        "annotations", "annotation values", "annotation bytes", "keywords"};
    if (*logged & (1u << limit))
        return;
    *logged |= 1u << limit;
    NSLog(@"PDFKit: the limit for %s is reached, the rest is left out", what[limit]);
}
