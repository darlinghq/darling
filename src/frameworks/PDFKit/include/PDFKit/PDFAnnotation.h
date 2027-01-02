/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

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

#import <PDFKit/PDFKitExport.h>
#import <PDFKit/PDFPage.h>
#include <Foundation/Foundation.h>
#include <CoreGraphics/CoreGraphics.h>

@class NSColor, PDFAction, PDFBorder, PDFDestination, PDFDocumentReader;

typedef NSString * const PDFAnnotationKey;
typedef NSString * const PDFAnnotationSubtype;

PDFKIT_EXPORT PDFAnnotationKey PDFAnnotationKeyBorder;
PDFKIT_EXPORT PDFAnnotationKey PDFAnnotationKeyColor;
PDFKIT_EXPORT PDFAnnotationKey PDFAnnotationKeyDefaultAppearance;
PDFKIT_EXPORT PDFAnnotationKey PDFAnnotationKeyPage;
PDFKIT_EXPORT PDFAnnotationKey PDFAnnotationKeyParent;
PDFKIT_EXPORT PDFAnnotationKey PDFAnnotationKeyPopup;
PDFKIT_EXPORT PDFAnnotationKey PDFAnnotationKeySubtype;

PDFKIT_EXPORT PDFAnnotationSubtype PDFAnnotationSubtypeCircle;
PDFKIT_EXPORT PDFAnnotationSubtype PDFAnnotationSubtypeFreeText;
PDFKIT_EXPORT PDFAnnotationSubtype PDFAnnotationSubtypeHighlight;
PDFKIT_EXPORT PDFAnnotationSubtype PDFAnnotationSubtypeInk;
PDFKIT_EXPORT PDFAnnotationSubtype PDFAnnotationSubtypeLine;
PDFKIT_EXPORT PDFAnnotationSubtype PDFAnnotationSubtypeLink;
PDFKIT_EXPORT PDFAnnotationSubtype PDFAnnotationSubtypePopup;
PDFKIT_EXPORT PDFAnnotationSubtype PDFAnnotationSubtypeSquare;
PDFKIT_EXPORT PDFAnnotationSubtype PDFAnnotationSubtypeStamp;
PDFKIT_EXPORT PDFAnnotationSubtype PDFAnnotationSubtypeStrikeOut;
PDFKIT_EXPORT PDFAnnotationSubtype PDFAnnotationSubtypeText;
PDFKIT_EXPORT PDFAnnotationSubtype PDFAnnotationSubtypeUnderline;
PDFKIT_EXPORT PDFAnnotationSubtype PDFAnnotationSubtypeWidget;
PDFKIT_EXPORT PDFAnnotationKey PDFAnnotationKeyAction API_AVAILABLE(macos(10.13));
PDFKIT_EXPORT PDFAnnotationKey PDFAnnotationKeyAdditionalActions API_AVAILABLE(macos(10.13));
PDFKIT_EXPORT PDFAnnotationKey PDFAnnotationKeyAppearanceDictionary API_AVAILABLE(macos(10.13));
PDFKIT_EXPORT PDFAnnotationKey PDFAnnotationKeyAppearanceState API_AVAILABLE(macos(10.13));
PDFKIT_EXPORT PDFAnnotationKey PDFAnnotationKeyBorderStyle API_AVAILABLE(macos(10.13));
PDFKIT_EXPORT PDFAnnotationKey PDFAnnotationKeyContents API_AVAILABLE(macos(10.13));
PDFKIT_EXPORT PDFAnnotationKey PDFAnnotationKeyDate API_AVAILABLE(macos(10.13));
PDFKIT_EXPORT PDFAnnotationKey PDFAnnotationKeyDestination API_AVAILABLE(macos(10.13));
PDFKIT_EXPORT PDFAnnotationKey PDFAnnotationKeyFlags API_AVAILABLE(macos(10.13));
PDFKIT_EXPORT PDFAnnotationKey PDFAnnotationKeyHighlightingMode API_AVAILABLE(macos(10.13));
PDFKIT_EXPORT PDFAnnotationKey PDFAnnotationKeyIconName API_AVAILABLE(macos(10.13));
PDFKIT_EXPORT PDFAnnotationKey PDFAnnotationKeyInklist API_AVAILABLE(macos(10.13));
PDFKIT_EXPORT PDFAnnotationKey PDFAnnotationKeyInteriorColor API_AVAILABLE(macos(10.13));
PDFKIT_EXPORT PDFAnnotationKey PDFAnnotationKeyLineEndingStyles API_AVAILABLE(macos(10.13));
PDFKIT_EXPORT PDFAnnotationKey PDFAnnotationKeyLinePoints API_AVAILABLE(macos(10.13));
PDFKIT_EXPORT PDFAnnotationKey PDFAnnotationKeyName API_AVAILABLE(macos(10.13));
PDFKIT_EXPORT PDFAnnotationKey PDFAnnotationKeyOpen API_AVAILABLE(macos(10.13));
PDFKIT_EXPORT PDFAnnotationKey PDFAnnotationKeyQuadPoints API_AVAILABLE(macos(10.13));
PDFKIT_EXPORT PDFAnnotationKey PDFAnnotationKeyQuadding API_AVAILABLE(macos(10.13));
PDFKIT_EXPORT PDFAnnotationKey PDFAnnotationKeyRect API_AVAILABLE(macos(10.13));
PDFKIT_EXPORT PDFAnnotationKey PDFAnnotationKeyTextLabel API_AVAILABLE(macos(10.13));
PDFKIT_EXPORT PDFAnnotationKey PDFAnnotationKeyWidgetAppearanceDictionary API_AVAILABLE(macos(10.13));
PDFKIT_EXPORT PDFAnnotationKey PDFAnnotationKeyWidgetBackgroundColor API_AVAILABLE(macos(10.13));
PDFKIT_EXPORT PDFAnnotationKey PDFAnnotationKeyWidgetBorderColor API_AVAILABLE(macos(10.13));
PDFKIT_EXPORT PDFAnnotationKey PDFAnnotationKeyWidgetCaption API_AVAILABLE(macos(10.13));
PDFKIT_EXPORT PDFAnnotationKey PDFAnnotationKeyWidgetDefaultValue API_AVAILABLE(macos(10.13));
PDFKIT_EXPORT PDFAnnotationKey PDFAnnotationKeyWidgetDownCaption API_AVAILABLE(macos(10.13));
PDFKIT_EXPORT PDFAnnotationKey PDFAnnotationKeyWidgetFieldFlags API_AVAILABLE(macos(10.13));
PDFKIT_EXPORT PDFAnnotationKey PDFAnnotationKeyWidgetFieldType API_AVAILABLE(macos(10.13));
PDFKIT_EXPORT PDFAnnotationKey PDFAnnotationKeyWidgetMaxLen API_AVAILABLE(macos(10.13));
PDFKIT_EXPORT PDFAnnotationKey PDFAnnotationKeyWidgetOptions API_AVAILABLE(macos(10.13));
PDFKIT_EXPORT PDFAnnotationKey PDFAnnotationKeyWidgetRolloverCaption API_AVAILABLE(macos(10.13));
PDFKIT_EXPORT PDFAnnotationKey PDFAnnotationKeyWidgetRotation API_AVAILABLE(macos(10.13));
PDFKIT_EXPORT PDFAnnotationKey PDFAnnotationKeyWidgetTextLabelUI API_AVAILABLE(macos(10.13));
PDFKIT_EXPORT PDFAnnotationKey PDFAnnotationKeyWidgetValue API_AVAILABLE(macos(10.13));
PDFKIT_EXPORT PDFAnnotationKey kPDFAnnotationKey_Action API_DEPRECATED("Use PDFAnnotationKey constant instead.", macos(10.12, 10.13));
PDFKIT_EXPORT PDFAnnotationKey kPDFAnnotationKey_AdditionalActions API_DEPRECATED("Use PDFAnnotationKey constant instead.", macos(10.12, 10.13));
PDFKIT_EXPORT PDFAnnotationKey kPDFAnnotationKey_AppearanceDictionary API_DEPRECATED("Use PDFAnnotationKey constant instead.", macos(10.12, 10.13));
PDFKIT_EXPORT PDFAnnotationKey kPDFAnnotationKey_AppearanceState API_DEPRECATED("Use PDFAnnotationKey constant instead.", macos(10.12, 10.13));
PDFKIT_EXPORT PDFAnnotationKey kPDFAnnotationKey_Border API_DEPRECATED("Use PDFAnnotationKey constant instead.", macos(10.12, 10.13));
PDFKIT_EXPORT PDFAnnotationKey kPDFAnnotationKey_BorderStyle API_DEPRECATED("Use PDFAnnotationKey constant instead.", macos(10.12, 10.13));
PDFKIT_EXPORT PDFAnnotationKey kPDFAnnotationKey_Color API_DEPRECATED("Use PDFAnnotationKey constant instead.", macos(10.12, 10.13));
PDFKIT_EXPORT PDFAnnotationKey kPDFAnnotationKey_Contents API_DEPRECATED("Use PDFAnnotationKey constant instead.", macos(10.12, 10.13));
PDFKIT_EXPORT PDFAnnotationKey kPDFAnnotationKey_Date API_DEPRECATED("Use PDFAnnotationKey constant instead.", macos(10.12, 10.13));
PDFKIT_EXPORT PDFAnnotationKey kPDFAnnotationKey_DefaultAppearance API_DEPRECATED("Use PDFAnnotationKey constant instead.", macos(10.12, 10.13));
PDFKIT_EXPORT PDFAnnotationKey kPDFAnnotationKey_Destination API_DEPRECATED("Use PDFAnnotationKey constant instead.", macos(10.12, 10.13));
PDFKIT_EXPORT PDFAnnotationKey kPDFAnnotationKey_Flags API_DEPRECATED("Use PDFAnnotationKey constant instead.", macos(10.12, 10.13));
PDFKIT_EXPORT PDFAnnotationKey kPDFAnnotationKey_HighlightingMode API_DEPRECATED("Use PDFAnnotationKey constant instead.", macos(10.12, 10.13));
PDFKIT_EXPORT PDFAnnotationKey kPDFAnnotationKey_IconName API_DEPRECATED("Use PDFAnnotationKey constant instead.", macos(10.12, 10.13));
PDFKIT_EXPORT PDFAnnotationKey kPDFAnnotationKey_Inklist API_DEPRECATED("Use PDFAnnotationKey constant instead.", macos(10.12, 10.13));
PDFKIT_EXPORT PDFAnnotationKey kPDFAnnotationKey_InteriorColor API_DEPRECATED("Use PDFAnnotationKey constant instead.", macos(10.12, 10.13));
PDFKIT_EXPORT PDFAnnotationKey kPDFAnnotationKey_LineEndingStyles API_DEPRECATED("Use PDFAnnotationKey constant instead.", macos(10.12, 10.13));
PDFKIT_EXPORT PDFAnnotationKey kPDFAnnotationKey_LinePoints API_DEPRECATED("Use PDFAnnotationKey constant instead.", macos(10.12, 10.13));
PDFKIT_EXPORT PDFAnnotationKey kPDFAnnotationKey_Name API_DEPRECATED("Use PDFAnnotationKey constant instead.", macos(10.12, 10.13));
PDFKIT_EXPORT PDFAnnotationKey kPDFAnnotationKey_Open API_DEPRECATED("Use PDFAnnotationKey constant instead.", macos(10.12, 10.13));
PDFKIT_EXPORT PDFAnnotationKey kPDFAnnotationKey_Page API_DEPRECATED("Use PDFAnnotationKey constant instead.", macos(10.12, 10.13));
PDFKIT_EXPORT PDFAnnotationKey kPDFAnnotationKey_Parent API_DEPRECATED("Use PDFAnnotationKey constant instead.", macos(10.12, 10.13));
PDFKIT_EXPORT PDFAnnotationKey kPDFAnnotationKey_Popup API_DEPRECATED("Use PDFAnnotationKey constant instead.", macos(10.12, 10.13));
PDFKIT_EXPORT PDFAnnotationKey kPDFAnnotationKey_QuadPoints API_DEPRECATED("Use PDFAnnotationKey constant instead.", macos(10.12, 10.13));
PDFKIT_EXPORT PDFAnnotationKey kPDFAnnotationKey_Quadding API_DEPRECATED("Use PDFAnnotationKey constant instead.", macos(10.12, 10.13));
PDFKIT_EXPORT PDFAnnotationKey kPDFAnnotationKey_Rect API_DEPRECATED("Use PDFAnnotationKey constant instead.", macos(10.12, 10.13));
PDFKIT_EXPORT PDFAnnotationKey kPDFAnnotationKey_Subtype API_DEPRECATED("Use PDFAnnotationKey constant instead.", macos(10.12, 10.13));
PDFKIT_EXPORT PDFAnnotationKey kPDFAnnotationKey_TextLabel API_DEPRECATED("Use PDFAnnotationKey constant instead.", macos(10.12, 10.13));
PDFKIT_EXPORT PDFAnnotationKey kPDFAnnotationKey_WidgetAppearanceDictionary API_DEPRECATED("Use PDFAnnotationKey constant instead.", macos(10.12, 10.13));
PDFKIT_EXPORT PDFAnnotationKey kPDFAnnotationKey_WidgetDefaultValue API_DEPRECATED("Use PDFAnnotationKey constant instead.", macos(10.12, 10.13));
PDFKIT_EXPORT PDFAnnotationKey kPDFAnnotationKey_WidgetFieldFlags API_DEPRECATED("Use PDFAnnotationKey constant instead.", macos(10.12, 10.13));
PDFKIT_EXPORT PDFAnnotationKey kPDFAnnotationKey_WidgetFieldType API_DEPRECATED("Use PDFAnnotationKey constant instead.", macos(10.12, 10.13));
PDFKIT_EXPORT PDFAnnotationKey kPDFAnnotationKey_WidgetMaxLen API_DEPRECATED("Use PDFAnnotationKey constant instead.", macos(10.12, 10.13));
PDFKIT_EXPORT PDFAnnotationKey kPDFAnnotationKey_WidgetOptions API_DEPRECATED("Use PDFAnnotationKey constant instead.", macos(10.12, 10.13));
PDFKIT_EXPORT PDFAnnotationKey kPDFAnnotationKey_WidgetTextLabelUI API_DEPRECATED("Use PDFAnnotationKey constant instead.", macos(10.12, 10.13));
PDFKIT_EXPORT PDFAnnotationKey kPDFAnnotationKey_WidgetValue API_DEPRECATED("Use PDFAnnotationKey constant instead.", macos(10.12, 10.13));

typedef NSString * const PDFAnnotationHighlightingMode;
typedef NSString * const PDFAnnotationLineEndingStyle;
typedef NSString * const PDFAnnotationTextIconType;
typedef NSString * const PDFAnnotationWidgetSubtype;

PDFKIT_EXPORT PDFAnnotationHighlightingMode PDFAnnotationHighlightingModeInvert API_AVAILABLE(macos(10.13));
PDFKIT_EXPORT PDFAnnotationHighlightingMode PDFAnnotationHighlightingModeNone API_AVAILABLE(macos(10.13));
PDFKIT_EXPORT PDFAnnotationHighlightingMode PDFAnnotationHighlightingModeOutline API_AVAILABLE(macos(10.13));
PDFKIT_EXPORT PDFAnnotationHighlightingMode PDFAnnotationHighlightingModePush API_AVAILABLE(macos(10.13));
PDFKIT_EXPORT PDFAnnotationLineEndingStyle PDFAnnotationLineEndingStyleCircle API_AVAILABLE(macos(10.13));
PDFKIT_EXPORT PDFAnnotationLineEndingStyle PDFAnnotationLineEndingStyleClosedArrow API_AVAILABLE(macos(10.13));
PDFKIT_EXPORT PDFAnnotationLineEndingStyle PDFAnnotationLineEndingStyleDiamond API_AVAILABLE(macos(10.13));
PDFKIT_EXPORT PDFAnnotationLineEndingStyle PDFAnnotationLineEndingStyleNone API_AVAILABLE(macos(10.13));
PDFKIT_EXPORT PDFAnnotationLineEndingStyle PDFAnnotationLineEndingStyleOpenArrow API_AVAILABLE(macos(10.13));
PDFKIT_EXPORT PDFAnnotationLineEndingStyle PDFAnnotationLineEndingStyleSquare API_AVAILABLE(macos(10.13));
PDFKIT_EXPORT PDFAnnotationTextIconType PDFAnnotationTextIconTypeComment API_AVAILABLE(macos(10.13));
PDFKIT_EXPORT PDFAnnotationTextIconType PDFAnnotationTextIconTypeHelp API_AVAILABLE(macos(10.13));
PDFKIT_EXPORT PDFAnnotationTextIconType PDFAnnotationTextIconTypeInsert API_AVAILABLE(macos(10.13));
PDFKIT_EXPORT PDFAnnotationTextIconType PDFAnnotationTextIconTypeKey API_AVAILABLE(macos(10.13));
PDFKIT_EXPORT PDFAnnotationTextIconType PDFAnnotationTextIconTypeNewParagraph API_AVAILABLE(macos(10.13));
PDFKIT_EXPORT PDFAnnotationTextIconType PDFAnnotationTextIconTypeNote API_AVAILABLE(macos(10.13));
PDFKIT_EXPORT PDFAnnotationTextIconType PDFAnnotationTextIconTypeParagraph API_AVAILABLE(macos(10.13));
PDFKIT_EXPORT PDFAnnotationWidgetSubtype PDFAnnotationWidgetSubtypeButton API_AVAILABLE(macos(10.13));
PDFKIT_EXPORT PDFAnnotationWidgetSubtype PDFAnnotationWidgetSubtypeChoice API_AVAILABLE(macos(10.13));
PDFKIT_EXPORT PDFAnnotationWidgetSubtype PDFAnnotationWidgetSubtypeSignature API_AVAILABLE(macos(10.13));
PDFKIT_EXPORT PDFAnnotationWidgetSubtype PDFAnnotationWidgetSubtypeText API_AVAILABLE(macos(10.13));

PDFKIT_EXPORT NSNotificationName const PDFAnnotationPropertiesChangedNotification;

// An annotation of a page. Its values are kept by the keys of the PDF specification.
// https://developer.apple.com/documentation/pdfkit/pdfannotation
@interface PDFAnnotation : NSObject
{
@private
    struct DarlingPDFAnnotationState *_darlingState; // see PDFAnnotation.m
}
- (instancetype)initWithBounds:(NSRect)bounds forType:(PDFAnnotationSubtype)annotationType
                withProperties:(NSDictionary *)properties;
- (instancetype)initWithDictionary:(NSDictionary *)dictionary forPage:(PDFPage *)page
    API_DEPRECATED("Use initWithBounds:forType:withProperties:.", macos(10.12, 10.13));
@property (nonatomic, readonly) PDFPage *page;
// The subtype without its slash, such as "Link".
@property (nonatomic, readonly) NSString *type;
// In page space.
@property (nonatomic) NSRect bounds;
@property (nonatomic, copy) NSString *contents;
@property (nonatomic, copy) NSColor *color;
@property (nonatomic, retain) PDFBorder *border;
// Four points to a quadrilateral, relative to the origin of the bounds.
@property (nonatomic, copy) NSArray<NSValue *> *quadrilateralPoints;
@property (nonatomic, copy) NSString *userName;
@property (nonatomic, copy) NSDate *modificationDate;
@property (nonatomic, retain) PDFAnnotation *popup;
@property (nonatomic, getter=isHighlighted) BOOL highlighted;
@property (nonatomic) BOOL shouldDisplay;
@property (nonatomic) BOOL shouldPrint;
@property (nonatomic, readonly) BOOL hasAppearanceStream;
@property (nonatomic, retain) PDFAction *action;
@property (nonatomic, retain) PDFDestination *destination;
@property (nonatomic, copy) NSURL *URL;
@property (nonatomic, readonly) NSDictionary *annotationKeyValues;
- (id)valueForAnnotationKey:(PDFAnnotationKey)key;
// NO for a value that the key cannot hold.
- (BOOL)setValue:(id)value forAnnotationKey:(PDFAnnotationKey)key;
- (BOOL)setBoolean:(BOOL)value forAnnotationKey:(PDFAnnotationKey)key;
- (void)removeValueForAnnotationKey:(PDFAnnotationKey)key;
@end

@interface PDFAnnotation (Drawing)
// In page space relative to the origin of the box. -[PDFPage drawWithBox:toContext:] calls this for
// each annotation it displays; a subclass may override it.
- (void)drawWithBox:(PDFDisplayBox)box inContext:(CGContextRef)context;
@end
