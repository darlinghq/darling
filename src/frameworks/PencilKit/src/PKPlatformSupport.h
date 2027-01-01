/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* What differs between AppKit and UIKit for the drawing model. */

#import <PencilKit/PKPlatform.h>

/* As in the saved form of a drawing. */
typedef enum { PK_ELEMENT_MOVE, PK_ELEMENT_LINE, PK_ELEMENT_CURVE, PK_ELEMENT_CLOSE } PKElement;

#define PK_HIDDEN __attribute__((visibility("hidden")))

/* The components in sRGB. NO for a color without such components, for example a pattern. */
PK_HIDDEN BOOL PKGetColorComponents(_PKColor *color, CGFloat rgba[4]);
PK_HIDDEN _PKColor *PKColorWithComponents(const CGFloat rgba[4]);
/* What a new ink keeps of its color. */
PK_HIDDEN _PKColor *PKColorForInk(_PKColor *color);

/* Calls block for each element, with its points, unless there are more than limit elements: then it returns NO at once. */
PK_HIDDEN BOOL PKEnumeratePath(_PKBezierPath *path, NSUInteger limit, void (NS_NOESCAPE ^block)(PKElement element, const CGPoint *points));
PK_HIDDEN void PKAppendElement(_PKBezierPath *path, PKElement element, const CGPoint *points);
PK_HIDDEN BOOL PKPathUsesEvenOddRule(_PKBezierPath *path);
PK_HIDDEN void PKPathSetEvenOddRule(_PKBezierPath *path, BOOL evenOdd);
