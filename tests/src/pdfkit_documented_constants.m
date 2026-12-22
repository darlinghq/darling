// CFLAGS: -framework Foundation -framework PDFKit
// Copyright (C) 2026 Darling developers
//
// PDFKit string constants: the strings are the ones Apple's library holds.
// Prints OK, or the failures with a non-zero exit status.
#import <Foundation/Foundation.h>
#import <PDFKit/PDFKit.h>
#include <stdio.h>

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
