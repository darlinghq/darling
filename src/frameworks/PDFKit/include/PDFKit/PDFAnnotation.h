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
#include <Foundation/Foundation.h>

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

@interface PDFAnnotation : NSObject

@end
