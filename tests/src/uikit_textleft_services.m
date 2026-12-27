/* Copyright (C) 2026 Lubos Dolezel
 *
 * Text services of a Mac Catalyst process: features a Mac does not have report
 * themselves so.  Constants and preference values were observed on macOS 27.3. */
#import <UIKit/UIKit.h>
#include <stdio.h>

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)

int main(void)
{
	@autoreleasepool {
		CHECK(!UIWritingToolsCoordinator.isWritingToolsAvailable);
		CHECK(!UIScribbleInteraction.pencilInputExpected);
		CHECK(UIPencilInteraction.preferredTapAction == UIPencilPreferredActionSwitchEraser);
		CHECK(UIPencilInteraction.prefersHoverToolPreview && !UIPencilInteraction.prefersPencilOnlyDrawing);
		CHECK([UIFontSymbolicTrait isEqualToString:@"NSCTFontSymbolicTrait"]);
		CHECK(UIFontWidthCompressed < UIFontWidthCondensed);
		CHECK([UITextContentTypeCellularEID isEqualToString:@"esim-eid"]);

		CHECK(UITextInputMode.activeInputModes.count == 1);
	}
	puts("PASS");
	return 0;
}
