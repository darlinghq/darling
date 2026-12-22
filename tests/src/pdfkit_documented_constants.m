// CFLAGS: -framework Foundation -framework PDFKit
// Copyright (C) 2026 Darling developers
//
// PDFKit string constants: the strings are the ones Apple's library holds.
// Prints OK, or the failures with a non-zero exit status.
#import <Foundation/Foundation.h>
#import <PDFKit/PDFKit.h>
#include <stdio.h>

// The test reads every constant, whatever its availability.
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
#pragma clang diagnostic ignored "-Wunguarded-availability-new"

#define ROW(constant, expected) #constant, &constant, expected

static const struct {
	const char *name;
	NSString *const *constant;
	NSString *expected;
} rows[] = {
	{ROW(PDFAnnotationKeyAction, @"/A")},
	{ROW(PDFAnnotationKeyAdditionalActions, @"/AA")},
	{ROW(PDFAnnotationKeyAppearanceDictionary, @"/AP")},
	{ROW(PDFAnnotationKeyAppearanceState, @"/AS")},
	{ROW(PDFAnnotationKeyBorderStyle, @"/BS")},
	{ROW(PDFAnnotationKeyContents, @"/Contents")},
	{ROW(PDFAnnotationKeyDate, @"/M")},
	{ROW(PDFAnnotationKeyDestination, @"/Dest")},
	{ROW(PDFAnnotationKeyFlags, @"/F")},
	{ROW(PDFAnnotationKeyHighlightingMode, @"/H")},
	{ROW(PDFAnnotationKeyIconName, @"/Name")},
	{ROW(PDFAnnotationKeyInklist, @"/InkList")},
	{ROW(PDFAnnotationKeyInteriorColor, @"/IC")},
	{ROW(PDFAnnotationKeyLineEndingStyles, @"/LE")},
	{ROW(PDFAnnotationKeyLinePoints, @"/L")},
	{ROW(PDFAnnotationKeyName, @"/NM")},
	{ROW(PDFAnnotationKeyOpen, @"/Open")},
	{ROW(PDFAnnotationKeyQuadPoints, @"/QuadPoints")},
	{ROW(PDFAnnotationKeyQuadding, @"/Q")},
	{ROW(PDFAnnotationKeyRect, @"/Rect")},
	{ROW(PDFAnnotationKeyTextLabel, @"/T")},
	{ROW(PDFAnnotationKeyWidgetAppearanceDictionary, @"/MK")},
	{ROW(PDFAnnotationKeyWidgetBackgroundColor, @"/BG")},
	{ROW(PDFAnnotationKeyWidgetBorderColor, @"/BC")},
	{ROW(PDFAnnotationKeyWidgetCaption, @"/CA")},
	{ROW(PDFAnnotationKeyWidgetDefaultValue, @"/DV")},
	{ROW(PDFAnnotationKeyWidgetDownCaption, @"/AC")},
	{ROW(PDFAnnotationKeyWidgetFieldFlags, @"/Ff")},
	{ROW(PDFAnnotationKeyWidgetFieldType, @"/FT")},
	{ROW(PDFAnnotationKeyWidgetMaxLen, @"/MaxLen")},
	{ROW(PDFAnnotationKeyWidgetOptions, @"/Opt")},
	{ROW(PDFAnnotationKeyWidgetRolloverCaption, @"/RC")},
	{ROW(PDFAnnotationKeyWidgetRotation, @"/R")},
	{ROW(PDFAnnotationKeyWidgetTextLabelUI, @"/TU")},
	{ROW(PDFAnnotationKeyWidgetValue, @"/V")},
	{ROW(kPDFAnnotationKey_Action, @"/A")},
	{ROW(kPDFAnnotationKey_AdditionalActions, @"/AA")},
	{ROW(kPDFAnnotationKey_AppearanceDictionary, @"/AP")},
	{ROW(kPDFAnnotationKey_AppearanceState, @"/AS")},
	{ROW(kPDFAnnotationKey_Border, @"/Border")},
	{ROW(kPDFAnnotationKey_BorderStyle, @"/BS")},
	{ROW(kPDFAnnotationKey_Color, @"/C")},
	{ROW(kPDFAnnotationKey_Contents, @"/Contents")},
	{ROW(kPDFAnnotationKey_Date, @"/M")},
	{ROW(kPDFAnnotationKey_DefaultAppearance, @"/DA")},
	{ROW(kPDFAnnotationKey_Destination, @"/Dest")},
	{ROW(kPDFAnnotationKey_Flags, @"/F")},
	{ROW(kPDFAnnotationKey_HighlightingMode, @"/H")},
	{ROW(kPDFAnnotationKey_IconName, @"/Name")},
	{ROW(kPDFAnnotationKey_Inklist, @"/Inklist")},
	{ROW(kPDFAnnotationKey_InteriorColor, @"/IC")},
	{ROW(kPDFAnnotationKey_LineEndingStyles, @"/LE")},
	{ROW(kPDFAnnotationKey_LinePoints, @"/L")},
	{ROW(kPDFAnnotationKey_Name, @"/NM")},
	{ROW(kPDFAnnotationKey_Open, @"/Open")},
	{ROW(kPDFAnnotationKey_Page, @"/P")},
	{ROW(kPDFAnnotationKey_Parent, @"/Parent")},
	{ROW(kPDFAnnotationKey_Popup, @"/Popup")},
	{ROW(kPDFAnnotationKey_QuadPoints, @"/QuadPoints")},
	{ROW(kPDFAnnotationKey_Quadding, @"/Q")},
	{ROW(kPDFAnnotationKey_Rect, @"/Rect")},
	{ROW(kPDFAnnotationKey_Subtype, @"/Subtype")},
	{ROW(kPDFAnnotationKey_TextLabel, @"/T")},
	{ROW(kPDFAnnotationKey_WidgetAppearanceDictionary, @"/MK")},
	{ROW(kPDFAnnotationKey_WidgetDefaultValue, @"/DV")},
	{ROW(kPDFAnnotationKey_WidgetFieldFlags, @"/Ff")},
	{ROW(kPDFAnnotationKey_WidgetFieldType, @"/FT")},
	{ROW(kPDFAnnotationKey_WidgetMaxLen, @"/MaxLen")},
	{ROW(kPDFAnnotationKey_WidgetOptions, @"/Opt")},
	{ROW(kPDFAnnotationKey_WidgetTextLabelUI, @"/TU")},
	{ROW(kPDFAnnotationKey_WidgetValue, @"/V")},
	{ROW(PDFAnnotationHighlightingModeInvert, @"/I")},
	{ROW(PDFAnnotationHighlightingModeNone, @"/N")},
	{ROW(PDFAnnotationHighlightingModeOutline, @"/O")},
	{ROW(PDFAnnotationHighlightingModePush, @"/P")},
	{ROW(PDFAnnotationLineEndingStyleCircle, @"/Circle")},
	{ROW(PDFAnnotationLineEndingStyleClosedArrow, @"/ClosedArrow")},
	{ROW(PDFAnnotationLineEndingStyleDiamond, @"/Diamond")},
	{ROW(PDFAnnotationLineEndingStyleNone, @"/None")},
	{ROW(PDFAnnotationLineEndingStyleOpenArrow, @"/OpenArrow")},
	{ROW(PDFAnnotationLineEndingStyleSquare, @"/Square")},
	{ROW(PDFAnnotationTextIconTypeComment, @"/Comment")},
	{ROW(PDFAnnotationTextIconTypeHelp, @"/Help")},
	{ROW(PDFAnnotationTextIconTypeInsert, @"/Insert")},
	{ROW(PDFAnnotationTextIconTypeKey, @"/Key")},
	{ROW(PDFAnnotationTextIconTypeNewParagraph, @"/NewParagraph")},
	{ROW(PDFAnnotationTextIconTypeNote, @"/Note")},
	{ROW(PDFAnnotationTextIconTypeParagraph, @"/Paragraph")},
	{ROW(PDFAnnotationWidgetSubtypeButton, @"/Btn")},
	{ROW(PDFAnnotationWidgetSubtypeChoice, @"/Ch")},
	{ROW(PDFAnnotationWidgetSubtypeSignature, @"/Sig")},
	{ROW(PDFAnnotationWidgetSubtypeText, @"/Tx")},
	{ROW(PDFAppearanceCharacteristicsKeyBackgroundColor, @"BG")},
	{ROW(PDFAppearanceCharacteristicsKeyBorderColor, @"BC")},
	{ROW(PDFAppearanceCharacteristicsKeyCaption, @"CA")},
	{ROW(PDFAppearanceCharacteristicsKeyDownCaption, @"AC")},
	{ROW(PDFAppearanceCharacteristicsKeyRolloverCaption, @"RC")},
	{ROW(PDFAppearanceCharacteristicsKeyRotation, @"R")},
	{ROW(PDFBorderKeyDashPattern, @"D")},
	{ROW(PDFBorderKeyLineWidth, @"W")},
	{ROW(PDFBorderKeyStyle, @"S")},
	{ROW(PDFDocumentAccessPermissionsOption, @"PDFDocumentAccessPermissionsOption")},
	{ROW(PDFDocumentDidBeginPageWriteNotification, @"PDFDidBeginPageWrite")},
	{ROW(PDFDocumentDidBeginWriteNotification, @"PDFDidBeginDocumentWrite")},
	{ROW(PDFDocumentDidEndPageWriteNotification, @"PDFDidEndPageWrite")},
	{ROW(PDFDocumentDidEndWriteNotification, @"PDFDidEndDocumentWrite")},
	{ROW(PDFDocumentDidFindMatchNotification, @"PDFDidFindMatch")},
	{ROW(PDFDocumentFoundSelectionKey, @"PDFDocumentFoundSelection")},
	{ROW(PDFDocumentOwnerPasswordOption, @"PDFDocumentOwnerPasswordOption")},
	{ROW(PDFDocumentPageIndexKey, @"PDFDocumentPageIndex")},
	{ROW(PDFDocumentProducerAttribute, @"Producer")},
	{ROW(PDFDocumentUserPasswordOption, @"PDFDocumentUserPasswordOption")},
	{ROW(PDFViewAnnotationHitNotification, @"PDFViewAnnotationHit")},
	{ROW(PDFViewAnnotationWillHitNotification, @"PDFViewAnnotationWillHit")},
	{ROW(PDFViewChangedHistoryNotification, @"PDFViewChangedHistory")},
	{ROW(PDFViewCopyPermissionNotification, @"PDFViewCopyPermission")},
	{ROW(PDFViewDisplayBoxChangedNotification, @"PDFViewDisplayBoxChanged")},
	{ROW(PDFViewDisplayModeChangedNotification, @"PDFViewDisplayModeChanged")},
	{ROW(PDFViewPrintPermissionNotification, @"PDFViewPrintPermission")},
	{ROW(PDFViewScaleChangedNotification, @"PDFViewScaleChanged")},
};

int main(void)
{
	int failures = 0;

	@autoreleasepool {
		for (size_t i = 0; i < sizeof(rows) / sizeof(rows[0]); i++) {
			NSString *value = *rows[i].constant;
			if (![value isEqualToString:rows[i].expected]) {
				printf("FAIL: %s is \"%s\", expected \"%s\"\n", rows[i].name, [value UTF8String] ?: "(nil)", [rows[i].expected UTF8String]);
				failures++;
			}
		}
	}
	if (failures == 0) {
		printf("OK\n");
	}
	return failures ? 1 : 0;
}
