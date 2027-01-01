/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef _ANNOTATIONKIT_ANNOTATIONKIT_H_
#define _ANNOTATIONKIT_ANNOTATIONKIT_H_

#import <AppKit/AppKit.h>

#define ANNOTATIONKIT_EXPORT __attribute__((visibility("default")))

// The names are public only as symbols; see PROVENANCE.md. Every string value is a GUESS.
ANNOTATIONKIT_EXPORT extern NSString *const AKAnnotationChangeObjectKey;
ANNOTATIONKIT_EXPORT extern NSString *const AKAnnotationPropertiesChangedNotification;
ANNOTATIONKIT_EXPORT extern NSString *const AKAnnotationsAddedOrRemovedNotification;
ANNOTATIONKIT_EXPORT extern NSString *const AKControllerSuggestedTouchBarItemChanged;
ANNOTATIONKIT_EXPORT extern NSString *const AKControllerWillTeardownNotification;
ANNOTATIONKIT_EXPORT extern NSString *const AKSelectionChangedNotification;
ANNOTATIONKIT_EXPORT extern NSString *const AKStatisticsDocumentTypeImage;
ANNOTATIONKIT_EXPORT extern NSString *const AKStatisticsDocumentTypePDF;
ANNOTATIONKIT_EXPORT extern NSString *const AKTouchBarItemIdentifierHighlights;
ANNOTATIONKIT_EXPORT extern NSString *const AKTouchBarItemIdentifierMain;

ANNOTATIONKIT_EXPORT @interface AKAnnotation : NSObject
@end
ANNOTATIONKIT_EXPORT @interface AKArrowAnnotation : NSObject
@end
ANNOTATIONKIT_EXPORT @interface AKArrowShapeAnnotation : NSObject
@end
ANNOTATIONKIT_EXPORT @interface AKBorderMaskAnnotation : NSObject
@end
ANNOTATIONKIT_EXPORT @interface AKImageAnnotation : NSObject
@end
ANNOTATIONKIT_EXPORT @interface AKNoteAnnotation : NSObject
@end
ANNOTATIONKIT_EXPORT @interface AKRectangularShapeAnnotation : NSObject
@end
ANNOTATIONKIT_EXPORT @interface AKThoughtBubbleAnnotation : NSObject
@end

ANNOTATIONKIT_EXPORT @interface AKPageModelController : NSObject
@end

// One per document. Its page models are kept in step with the document's pages by PDFKit.
@interface AKModelController : NSObject
{
	NSArray *_pageModelControllers;
}
- (NSArray *)pageModelControllers;
@end

ANNOTATIONKIT_EXPORT @interface AKController : NSObject
{
	AKModelController *_modelController;
	NSUInteger _currentPageIndex;
	NSMutableDictionary *_toolbarViews;
	id _toolbarTarget;
	id _pdfView; // weak
}
- (AKModelController *)modelController;
- (NSUInteger)currentPageIndex;
- (void)setAuthor:(NSString *)author;
- (void)setAvailableHeadroom:(CGFloat)headroom;
- (void)beginLogging:(id)log documentType:(NSString *)documentType;
@end

#endif
