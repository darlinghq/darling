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

#import <PDFKit/PDFAnnotation.h>
#import <darling-stub-forwarding.h>

// The strings are the ones Apple's library holds, read with dlsym.
// Test: tests/src/pdfkit_documented_constants.m
PDFAnnotationKey PDFAnnotationKeyAction = @"/A";
PDFAnnotationKey PDFAnnotationKeyAdditionalActions = @"/AA";
PDFAnnotationKey PDFAnnotationKeyAppearanceDictionary = @"/AP";
PDFAnnotationKey PDFAnnotationKeyAppearanceState = @"/AS";
PDFAnnotationKey PDFAnnotationKeyBorderStyle = @"/BS";
PDFAnnotationKey PDFAnnotationKeyContents = @"/Contents";
PDFAnnotationKey PDFAnnotationKeyDate = @"/M";
PDFAnnotationKey PDFAnnotationKeyDestination = @"/Dest";
PDFAnnotationKey PDFAnnotationKeyFlags = @"/F";
PDFAnnotationKey PDFAnnotationKeyHighlightingMode = @"/H";
PDFAnnotationKey PDFAnnotationKeyIconName = @"/Name";
PDFAnnotationKey PDFAnnotationKeyInklist = @"/InkList";
PDFAnnotationKey PDFAnnotationKeyInteriorColor = @"/IC";
PDFAnnotationKey PDFAnnotationKeyLineEndingStyles = @"/LE";
PDFAnnotationKey PDFAnnotationKeyLinePoints = @"/L";
PDFAnnotationKey PDFAnnotationKeyName = @"/NM";
PDFAnnotationKey PDFAnnotationKeyOpen = @"/Open";
PDFAnnotationKey PDFAnnotationKeyQuadPoints = @"/QuadPoints";
PDFAnnotationKey PDFAnnotationKeyQuadding = @"/Q";
PDFAnnotationKey PDFAnnotationKeyRect = @"/Rect";
PDFAnnotationKey PDFAnnotationKeyTextLabel = @"/T";
PDFAnnotationKey PDFAnnotationKeyWidgetAppearanceDictionary = @"/MK";
PDFAnnotationKey PDFAnnotationKeyWidgetBackgroundColor = @"/BG";
PDFAnnotationKey PDFAnnotationKeyWidgetBorderColor = @"/BC";
PDFAnnotationKey PDFAnnotationKeyWidgetCaption = @"/CA";
PDFAnnotationKey PDFAnnotationKeyWidgetDefaultValue = @"/DV";
PDFAnnotationKey PDFAnnotationKeyWidgetDownCaption = @"/AC";
PDFAnnotationKey PDFAnnotationKeyWidgetFieldFlags = @"/Ff";
PDFAnnotationKey PDFAnnotationKeyWidgetFieldType = @"/FT";
PDFAnnotationKey PDFAnnotationKeyWidgetMaxLen = @"/MaxLen";
PDFAnnotationKey PDFAnnotationKeyWidgetOptions = @"/Opt";
PDFAnnotationKey PDFAnnotationKeyWidgetRolloverCaption = @"/RC";
PDFAnnotationKey PDFAnnotationKeyWidgetRotation = @"/R";
PDFAnnotationKey PDFAnnotationKeyWidgetTextLabelUI = @"/TU";
PDFAnnotationKey PDFAnnotationKeyWidgetValue = @"/V";
PDFAnnotationKey kPDFAnnotationKey_Action = @"/A";
PDFAnnotationKey kPDFAnnotationKey_AdditionalActions = @"/AA";
PDFAnnotationKey kPDFAnnotationKey_AppearanceDictionary = @"/AP";
PDFAnnotationKey kPDFAnnotationKey_AppearanceState = @"/AS";
PDFAnnotationKey kPDFAnnotationKey_Border = @"/Border";
PDFAnnotationKey kPDFAnnotationKey_BorderStyle = @"/BS";
PDFAnnotationKey kPDFAnnotationKey_Color = @"/C";
PDFAnnotationKey kPDFAnnotationKey_Contents = @"/Contents";
PDFAnnotationKey kPDFAnnotationKey_Date = @"/M";
PDFAnnotationKey kPDFAnnotationKey_DefaultAppearance = @"/DA";
PDFAnnotationKey kPDFAnnotationKey_Destination = @"/Dest";
PDFAnnotationKey kPDFAnnotationKey_Flags = @"/F";
PDFAnnotationKey kPDFAnnotationKey_HighlightingMode = @"/H";
PDFAnnotationKey kPDFAnnotationKey_IconName = @"/Name";
PDFAnnotationKey kPDFAnnotationKey_Inklist = @"/Inklist";
PDFAnnotationKey kPDFAnnotationKey_InteriorColor = @"/IC";
PDFAnnotationKey kPDFAnnotationKey_LineEndingStyles = @"/LE";
PDFAnnotationKey kPDFAnnotationKey_LinePoints = @"/L";
PDFAnnotationKey kPDFAnnotationKey_Name = @"/NM";
PDFAnnotationKey kPDFAnnotationKey_Open = @"/Open";
PDFAnnotationKey kPDFAnnotationKey_Page = @"/P";
PDFAnnotationKey kPDFAnnotationKey_Parent = @"/Parent";
PDFAnnotationKey kPDFAnnotationKey_Popup = @"/Popup";
PDFAnnotationKey kPDFAnnotationKey_QuadPoints = @"/QuadPoints";
PDFAnnotationKey kPDFAnnotationKey_Quadding = @"/Q";
PDFAnnotationKey kPDFAnnotationKey_Rect = @"/Rect";
PDFAnnotationKey kPDFAnnotationKey_Subtype = @"/Subtype";
PDFAnnotationKey kPDFAnnotationKey_TextLabel = @"/T";
PDFAnnotationKey kPDFAnnotationKey_WidgetAppearanceDictionary = @"/MK";
PDFAnnotationKey kPDFAnnotationKey_WidgetDefaultValue = @"/DV";
PDFAnnotationKey kPDFAnnotationKey_WidgetFieldFlags = @"/Ff";
PDFAnnotationKey kPDFAnnotationKey_WidgetFieldType = @"/FT";
PDFAnnotationKey kPDFAnnotationKey_WidgetMaxLen = @"/MaxLen";
PDFAnnotationKey kPDFAnnotationKey_WidgetOptions = @"/Opt";
PDFAnnotationKey kPDFAnnotationKey_WidgetTextLabelUI = @"/TU";
PDFAnnotationKey kPDFAnnotationKey_WidgetValue = @"/V";
PDFAnnotationHighlightingMode PDFAnnotationHighlightingModeInvert = @"/I";
PDFAnnotationHighlightingMode PDFAnnotationHighlightingModeNone = @"/N";
PDFAnnotationHighlightingMode PDFAnnotationHighlightingModeOutline = @"/O";
PDFAnnotationHighlightingMode PDFAnnotationHighlightingModePush = @"/P";
PDFAnnotationLineEndingStyle PDFAnnotationLineEndingStyleCircle = @"/Circle";
PDFAnnotationLineEndingStyle PDFAnnotationLineEndingStyleClosedArrow = @"/ClosedArrow";
PDFAnnotationLineEndingStyle PDFAnnotationLineEndingStyleDiamond = @"/Diamond";
PDFAnnotationLineEndingStyle PDFAnnotationLineEndingStyleNone = @"/None";
PDFAnnotationLineEndingStyle PDFAnnotationLineEndingStyleOpenArrow = @"/OpenArrow";
PDFAnnotationLineEndingStyle PDFAnnotationLineEndingStyleSquare = @"/Square";
PDFAnnotationTextIconType PDFAnnotationTextIconTypeComment = @"/Comment";
PDFAnnotationTextIconType PDFAnnotationTextIconTypeHelp = @"/Help";
PDFAnnotationTextIconType PDFAnnotationTextIconTypeInsert = @"/Insert";
PDFAnnotationTextIconType PDFAnnotationTextIconTypeKey = @"/Key";
PDFAnnotationTextIconType PDFAnnotationTextIconTypeNewParagraph = @"/NewParagraph";
PDFAnnotationTextIconType PDFAnnotationTextIconTypeNote = @"/Note";
PDFAnnotationTextIconType PDFAnnotationTextIconTypeParagraph = @"/Paragraph";
PDFAnnotationWidgetSubtype PDFAnnotationWidgetSubtypeButton = @"/Btn";
PDFAnnotationWidgetSubtype PDFAnnotationWidgetSubtypeChoice = @"/Ch";
PDFAnnotationWidgetSubtype PDFAnnotationWidgetSubtypeSignature = @"/Sig";
PDFAnnotationWidgetSubtype PDFAnnotationWidgetSubtypeText = @"/Tx";

// The documentation gives no string values for these annotation keys and subtypes. The values are
// the ISO 32000-1 annotation dictionary key names (Border, C, DA, P, Parent, Popup, Subtype) and
// Table 169 annotation subtype names with a leading slash: Highlight, StrikeOut, and Underline
// follow what macOS 26.7.3 and 10.14.4 report, and the remaining subtypes from
// PDFAnnotationUtilities.h (Text, Link, FreeText, Line, Square, Circle, Ink, Stamp, Popup, Widget)
// follow the same ISO 32000-1 Table 169 naming pattern.
// Test: tests/src/pdfkit_constants.m
PDFAnnotationKey PDFAnnotationKeyBorder = @"/Border";
PDFAnnotationKey PDFAnnotationKeyColor = @"/C";
PDFAnnotationKey PDFAnnotationKeyDefaultAppearance = @"/DA";
PDFAnnotationKey PDFAnnotationKeyPage = @"/P";
PDFAnnotationKey PDFAnnotationKeyParent = @"/Parent";
PDFAnnotationKey PDFAnnotationKeyPopup = @"/Popup";
PDFAnnotationKey PDFAnnotationKeySubtype = @"/Subtype";

PDFAnnotationSubtype PDFAnnotationSubtypeCircle = @"/Circle";
PDFAnnotationSubtype PDFAnnotationSubtypeFreeText = @"/FreeText";
PDFAnnotationSubtype PDFAnnotationSubtypeHighlight = @"/Highlight";
PDFAnnotationSubtype PDFAnnotationSubtypeInk = @"/Ink";
PDFAnnotationSubtype PDFAnnotationSubtypeLine = @"/Line";
PDFAnnotationSubtype PDFAnnotationSubtypeLink = @"/Link";
PDFAnnotationSubtype PDFAnnotationSubtypePopup = @"/Popup";
PDFAnnotationSubtype PDFAnnotationSubtypeSquare = @"/Square";
PDFAnnotationSubtype PDFAnnotationSubtypeStamp = @"/Stamp";
PDFAnnotationSubtype PDFAnnotationSubtypeStrikeOut = @"/StrikeOut";
PDFAnnotationSubtype PDFAnnotationSubtypeText = @"/Text";
PDFAnnotationSubtype PDFAnnotationSubtypeUnderline = @"/Underline";
PDFAnnotationSubtype PDFAnnotationSubtypeWidget = @"/Widget";

// Apple PDFKit reports a doubled "Notification" suffix for this exported string (black-box dlsym).
// Test: tests/src/pdfkit_preview_constants.m
NSNotificationName const PDFAnnotationPropertiesChangedNotification = @"PDFAnnotationPropertiesChangedNotificationNotification";

@implementation PDFAnnotation

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

@end
