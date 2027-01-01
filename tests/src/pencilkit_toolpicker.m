/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* The tool picker of the Mac Catalyst PencilKit. It passes with the framework of macOS 26.7.3 too. */

#import <PencilKit/PencilKit.h>
#import <UIKit/UIKit.h>
#include <math.h>
#include <stdio.h>

static int failures;

static void expect(BOOL condition, const char *what)
{
	printf("%s: %s\n", condition ? "ok" : "FAIL", what);
	failures += !condition;
}

@interface Watcher : NSObject <PKToolPickerObserver>
@property (nonatomic) int tools, rulers;
@end

@implementation Watcher
- (void)toolPickerSelectedToolDidChange:(PKToolPicker *)toolPicker
{
	++_tools;
}
- (void)toolPickerIsRulerActiveDidChange:(PKToolPicker *)toolPicker
{
	++_rulers;
}
@end

int main(void)
{
	@autoreleasepool {
		PKToolPicker *picker = [[PKToolPicker alloc] init];
		Watcher *watcher = [[Watcher alloc] init];
		PKInkingTool *tool = (PKInkingTool *)picker.selectedTool;
		expect([tool isKindOfClass:[PKInkingTool class]] && [tool.inkType isEqual:PKInkTypePen], "the first tool is a pen");
		expect(fabs(tool.width - [PKInkingTool defaultWidthForInkType:PKInkTypePen]) < 0.001, "of the default width");
		expect(!picker.isRulerActive && !picker.isVisible && picker.showsDrawingPolicyControls, "no ruler, not visible, with policy controls");
		[picker addObserver:watcher];
		picker.selectedTool = [[PKInkingTool alloc] initWithInkType:PKInkTypeMarker color:[UIColor blueColor] width:20];
		picker.selectedTool = picker.selectedTool;
		expect(watcher.tools == 1, "an observer hears of a tool once");
		picker.selectedTool = [[PKEraserTool alloc] initWithEraserType:PKEraserTypeVector];
		picker.selectedTool = [[PKLassoTool alloc] init];
		expect(watcher.tools == 3 && [picker.selectedTool isKindOfClass:[PKLassoTool class]], "an eraser and a lasso");
		picker.rulerActive = YES;
		picker.rulerActive = YES;
		expect(watcher.rulers == 1 && picker.isRulerActive, "an observer hears of the ruler once");
		[picker removeObserver:watcher];
		picker.rulerActive = NO;
		expect(watcher.rulers == 1, "a removed observer hears nothing");

		UIView *view = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 100, 100)];
		[picker setVisible:YES forFirstResponder:view];
		expect(!picker.isVisible, "not visible for a view that is not the first responder");
		expect(CGRectIsNull([picker frameObscuredInView:view]), "nothing is obscured");

		id interaction = [[NSClassFromString(@"PKScribbleInteraction") alloc] init];
		expect([interaction conformsToProtocol:@protocol(UIInteraction)], "PKScribbleInteraction is an interaction");
		[view addInteraction:interaction];
		expect([interaction view] == view, "it knows its view");
	}
	printf(failures ? "FAIL: %d checks\n" : "PASS: pencilkit_toolpicker\n", failures);
	return failures != 0;
}
