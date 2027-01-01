/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import "AKInternal.h"

// Classes, order, hidden state and tags were recorded on macOS 26.7.3, and which controls have a tool tip and a label.
// All texts are Darling's own wording. Frames were recorded too ({{0,0},{0,0}}), and are deliberately different here,
// because there are no images. What a click does was not recorded: GUESS.

// Highlight has a segmented control instead of buttons.
static const NSUInteger kHighlightType = 12;
static NSString *const kHighlightLabel = @"Mark the selected words";
static const CGFloat kHeight = 24, kArrowWidth = 10;

typedef struct {
	NSUInteger type;
	NSString *tip;         // also the accessibility label
	NSString *title;
	NSInteger tag;
	BOOL dropDown;         // the drop down arrow is shown
	BOOL hidden;           // the whole view is
	BOOL plainControl;     // an NSControl, not an NSButton
	BOOL newEachCall;
} AKButton;

static const AKButton kButtons[] = {
	{ 0, @"Draw a shape by hand", @"Free", 764015 },
	{ 1, @"Draw a line by hand", @"Freehand", 764016 },
	{ 2, @"Add a figure", @"Figure", -1, YES },
	{ 3, @"Add your signature", @"By hand", -1, YES },
	{ 4, @"Add a text box", @"Abc", 764014 },
	{ 5, @"Change how the text looks", @"Aa", -1, YES },
	{ 6, @"Change how the line looks", @"Stroke", -1, YES },
	{ 7, @"Color of the edge", @"Edge", 765101, YES, NO, YES },
	{ 8, @"Color of the inside", @"Inside", 765102, YES, NO, YES },
	{ 13, @"Write with a pen", @"Pen", 764017 },
	{ 15, @"Add a comment", @"Memo", 764060, NO, NO, NO, YES },
	{ 16, @"Mark the selected words", @"Mark", 764050 },
	{ 17, @"Turn to the left", @"Left", 764061 },
	{ 18, @"Turn to the right", @"Right", 764062 },
	{ 19, @"Turn to the left", @"Left", 764063 },
	{ 20, @"Keep only the selected area", @"Trim", 764064 },
	{ 21, @"Describe the picture", @"Describe", 764066, NO, YES },
	{ 22, @"Fill in the form", @"Fill in", 764066 },
	{ 23, nil, @"More", -1, NO, YES },
};

// The target of one controller's controls. Each control keeps it, because a view may outlive the controller that made
// it; it holds the controller weakly.
@interface AKToolbarTarget : NSObject
{
@public
	id _controller;
}
- (void)toolClicked:(id)sender;
@end

@implementation AKToolbarTarget

- (void)dealloc
{
	objc_storeWeak(&_controller, nil);
	[super dealloc];
}

- (void)toolClicked:(id)sender
{
	NSInteger tag = [sender tag];
	// of the segmented control only the first segment marks; the second one opens the menu
	if ([sender isKindOfClass:[NSSegmentedControl class]] && [sender selectedSegment] != 0)
		return;
	NSString *subtype = tag == kAKHighlightTag ? @"/Highlight" : tag == kAKUnderlineTag ? @"/Underline"
		: tag == kAKStrikeOutTag ? @"/StrikeOut" : nil;
	if (subtype != nil) {
		[(AKController *)objc_loadWeak(&_controller) _darlingMarkSelection:subtype];
		return;
	}

	// once per tag; clicks arrive on the main thread
	static NSMutableSet *logged;
	if (logged == nil)
		logged = [[NSMutableSet alloc] init];
	NSNumber *number = [NSNumber numberWithInteger:tag];
	if ([logged containsObject:number])
		return;
	[logged addObject:number];
	NSLog(@"AnnotationKit: toolbar button clicked, tag %ld: the tool is not implemented", (long)tag);
}

@end

static char kTargetKey;

static void connect(id control, AKToolbarTarget *target, NSInteger tag, NSString *label)
{
	[control setTag:tag];
	[control setTarget:target];
	[control setAction:@selector(toolClicked:)];
	[control setAccessibilityLabel:label];
	objc_setAssociatedObject(control, &kTargetKey, target, OBJC_ASSOCIATION_RETAIN);
}

static NSView *highlightView(AKToolbarTarget *target)
{
	const CGFloat mainWidth = 31, menuWidth = 17, width = mainWidth + menuWidth + 4;
	NSView *view = [[[NSView alloc] initWithFrame:NSMakeRect(0, 0, width, kHeight)] autorelease];
	NSSegmentedControl *control = [[[NSSegmentedControl alloc] initWithFrame:[view bounds]] autorelease];
	NSMenu *menu = [[[NSMenu alloc] initWithTitle:@""] autorelease];
	const struct { NSString *title; NSInteger tag; } commands[] = {
		{ kHighlightLabel, kAKHighlightTag },
		{ @"Underline the selected words", kAKUnderlineTag },
		{ @"Cross out the selected words", kAKStrikeOutTag },
	};
	for (size_t i = 0; i < sizeof(commands) / sizeof(commands[0]); i++) {
		NSMenuItem *item = [menu addItemWithTitle:commands[i].title action:@selector(toolClicked:) keyEquivalent:@""];
		[item setTarget:target];
		[item setTag:commands[i].tag];
	}

	[control setSegmentCount:2];
	[control setTrackingMode:NSSegmentSwitchTrackingMomentary];
	[control setWidth:mainWidth forSegment:0];
	[control setWidth:menuWidth forSegment:1];
	[control setLabel:@"H" forSegment:0];
	[control setLabel:@"v" forSegment:1];
	[control setMenu:menu forSegment:1];
	connect(control, target, kAKHighlightTag, kHighlightLabel);
	// Recorded: the control has one plain view in it. Its purpose is unknown; empty, it takes no clicks.
	[control addSubview:[[[NSView alloc] initWithFrame:NSZeroRect] autorelease]];
	[view addSubview:control];
	return view;
}

static NSView *buttonView(const AKButton *spec, AKToolbarTarget *target)
{
	const CGFloat width = 8 * [spec->title length] + 20;
	const NSRect mainFrame = NSMakeRect(0, 0, width, kHeight);
	NSView *view = [[[NSView alloc] initWithFrame:NSMakeRect(0, 0, width + kArrowWidth, kHeight)] autorelease];
	[view setHidden:spec->hidden];

	// A first button without target or action lies under the one that works. Its job is unknown.
	// GUESS: it is transparent.
	NSButton *under = [[[NSButton alloc] initWithFrame:mainFrame] autorelease];
	[under setTitle:@""];
	[under setTransparent:YES];
	[under setTag:-1];
	[under setAccessibilityLabel:@""];
	[view addSubview:under];

	NSControl *control;
	if (spec->plainControl) {
		control = [[[NSControl alloc] initWithFrame:mainFrame] autorelease];
		// GUESS: what draws and tracks the plain control; its cell was not recorded.
		NSButtonCell *cell = [[[NSButtonCell alloc] initTextCell:spec->title] autorelease];
		[cell setButtonType:NSMomentaryPushInButton];
		[cell setBezelStyle:NSRoundedBezelStyle];
		[control setCell:cell];
	} else {
		NSButton *button = [[[NSButton alloc] initWithFrame:mainFrame] autorelease];
		[button setButtonType:NSMomentaryPushInButton];
		[button setBezelStyle:NSRoundedBezelStyle];
		[button setTitle:spec->title];
		control = button;
	}
	[control setToolTip:spec->tip];
	connect(control, target, spec->tag, spec->tip ?: @"");
	[view addSubview:control];

	NSImageView *arrow = [[[NSImageView alloc] initWithFrame:NSMakeRect(width, 0, kArrowWidth, kHeight)] autorelease];
	[arrow setHidden:!spec->dropDown];
	[arrow setAccessibilityLabel:@"More choices"];
	[view addSubview:arrow];
	return view;
}

@implementation AKController (Toolbar)

// Recorded: styles 0 to 3 build the same views for types 0 to 12; styles 1 to 3 were not recorded for the others.
// GUESS: the others do not differ either, and each style has its own view.
- (NSView *)toolbarButtonItemOfType:(NSUInteger)type style:(NSUInteger)style
{
	AKToolbarTarget *target = _toolbarTarget;
	if (target == nil) {
		_toolbarTarget = target = [[AKToolbarTarget alloc] init];
		objc_storeWeak(&target->_controller, self);
	}
	if (type == kHighlightType)
		return highlightView(target);

	const AKButton *spec = NULL;
	for (size_t i = 0; i < sizeof(kButtons) / sizeof(kButtons[0]) && spec == NULL; i++) {
		if (kButtons[i].type == type)
			spec = &kButtons[i];
	}
	if (spec == NULL)
		return nil;
	if (spec->newEachCall)
		return buttonView(spec, target);

	NSString *key = [NSString stringWithFormat:@"%lu.%lu", (unsigned long)type, (unsigned long)style];
	NSView *view = [_toolbarViews objectForKey:key];
	if (view == nil) {
		view = buttonView(spec, target);
		[_toolbarViews setObject:view forKey:key];
	}
	return view;
}

@end
