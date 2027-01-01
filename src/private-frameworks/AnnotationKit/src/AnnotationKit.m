/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import "AKInternal.h"

// GUESS: each constant's value is its own name.
NSString *const AKAnnotationChangeObjectKey = @"AKAnnotationChangeObjectKey";
NSString *const AKAnnotationPropertiesChangedNotification = @"AKAnnotationPropertiesChangedNotification";
NSString *const AKAnnotationsAddedOrRemovedNotification = @"AKAnnotationsAddedOrRemovedNotification";
NSString *const AKControllerSuggestedTouchBarItemChanged = @"AKControllerSuggestedTouchBarItemChanged";
NSString *const AKControllerWillTeardownNotification = @"AKControllerWillTeardownNotification";
NSString *const AKSelectionChangedNotification = @"AKSelectionChangedNotification";
NSString *const AKStatisticsDocumentTypeImage = @"AKStatisticsDocumentTypeImage";
NSString *const AKStatisticsDocumentTypePDF = @"AKStatisticsDocumentTypePDF";
NSString *const AKTouchBarItemIdentifierHighlights = @"AKTouchBarItemIdentifierHighlights";
NSString *const AKTouchBarItemIdentifierMain = @"AKTouchBarItemIdentifierMain";

// Stubs: annotations are not implemented. The classes exist so that programs load.

@implementation AKAnnotation
AK_FORWARDS_UNKNOWN_SELECTORS
@end

@implementation AKArrowAnnotation
AK_FORWARDS_UNKNOWN_SELECTORS
@end

@implementation AKArrowShapeAnnotation
AK_FORWARDS_UNKNOWN_SELECTORS
@end

@implementation AKBorderMaskAnnotation
AK_FORWARDS_UNKNOWN_SELECTORS
@end

@implementation AKImageAnnotation
AK_FORWARDS_UNKNOWN_SELECTORS
@end

@implementation AKNoteAnnotation
AK_FORWARDS_UNKNOWN_SELECTORS
@end

@implementation AKRectangularShapeAnnotation
AK_FORWARDS_UNKNOWN_SELECTORS
@end

@implementation AKThoughtBubbleAnnotation
AK_FORWARDS_UNKNOWN_SELECTORS
@end

@implementation AKPageModelController
AK_FORWARDS_UNKNOWN_SELECTORS
@end
