/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef MARKUPUI_H
#define MARKUPUI_H

#import <Foundation/Foundation.h>
#import <AppKit/AppKit.h>
#import <PDFKit/PDFView.h>
#import <ImageKit/IKImageView2.h>

#ifndef MARKUPUI_EXPORT
#define MARKUPUI_EXPORT __attribute__((visibility("default")))
#endif

/* GUESS: presence-only in Rung 4 probe; true kinds, signatures, and behavior unknown. */
MARKUPUI_EXPORT void *MUCropToolEnabled(void);
MARKUPUI_EXPORT void *MUEncryptPrivateMetadata(void);

MARKUPUI_EXPORT
@interface MUCGPDFAnnotationAdaptor : NSObject
@end

MARKUPUI_EXPORT
@interface MUContentViewController : NSViewController
@end

MARKUPUI_EXPORT
@interface MUImageDownsamplingUtilities : NSObject
@end

MARKUPUI_EXPORT
@interface MUImageReader : NSObject
@end

MARKUPUI_EXPORT
@interface MUImageView : IKImageView2
@end

MARKUPUI_EXPORT
@interface MUPDFViewBase : PDFView
@end

MARKUPUI_EXPORT
@interface MarkupViewController : NSViewController
@end

#endif
