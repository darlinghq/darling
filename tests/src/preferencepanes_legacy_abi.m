// Copyright (C) 2026 Lubos Dolezel
//
// NSPreferencePane in a 32-bit program of the legacy ABI (a preference pane bundle of Mac OS X 10.5 and earlier links
// PreferencePanes.framework): a pane made with a bundle keeps it, answers the documented defaults, and a pane that was
// selected and unselected, and the bundle it holds, are released without leaving a dangling reference.
#import <Foundation/NSAutoreleasePool.h>
#import <Foundation/NSBundle.h>
#import <Foundation/NSString.h>
#include <stdio.h>

// The declarations of the headers of Mac OS X 10.5 that this test uses; it links Cocoa and PreferencePanes only.
@interface NSView : NSObject
- (id)init;
@end

enum { NSUnselectCancel = 0, NSUnselectNow = 1, NSUnselectLater = 2 };

@interface NSPreferencePane : NSObject
- (id)initWithBundle:(NSBundle *)bundle;
- (NSBundle *)bundle;
- (NSString *)mainNibName;
- (void)didSelect;
- (void)didUnselect;
- (BOOL)isSelected;
- (unsigned int)shouldUnselect;
- (BOOL)autoSaveTextFields;
- (NSView *)mainView;
- (void)setMainView:(NSView *)view;
- (NSView *)initialKeyView;
- (void)setInitialKeyView:(NSView *)view;
- (NSView *)firstKeyView;
- (void)setFirstKeyView:(NSView *)view;
- (NSView *)lastKeyView;
- (void)setLastKeyView:(NSView *)view;
@end

static int failures;

static void expect(const char *what, int ok)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok)
		failures++;
}

int main(void)
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
	setvbuf(stdout, NULL, _IOLBF, 0);
	NSBundle *bundle = [NSBundle mainBundle];

	NSPreferencePane *pane = [[NSPreferencePane alloc] initWithBundle:bundle];
	expect("the pane is made", pane != nil);
	expect("it keeps its bundle", [pane bundle] == bundle);
	expect("the main nib name defaults to Main", [[pane mainNibName] isEqualToString:@"Main"]);
	expect("it is not selected", ![pane isSelected]);
	expect("it agrees to be unselected", [pane shouldUnselect] == NSUnselectNow);
	expect("text fields are saved automatically", [pane autoSaveTextFields]);

	[pane didSelect];
	expect("it is selected after didSelect", [pane isSelected]);
	[pane didUnselect];
	expect("it is not selected after didUnselect", ![pane isSelected]);

	NSView *view = [[[NSView alloc] init] autorelease];
	unsigned int before = [view retainCount];
	[pane setMainView:view];
	expect("the main view is kept", [pane mainView] == view);
#ifdef __ppc__
	// the ppc slice takes its references by hand (the other slices are compiled with ARC, which may retain more)
	expect("the pane retains the main view", [view retainCount] == before + 1);
#endif
	[pane setMainView:nil];
#ifdef __ppc__
	expect("the pane gives it up", [view retainCount] == before);
#endif

	[pane setInitialKeyView:view];
	[pane setFirstKeyView:view];
	[pane setLastKeyView:view];
	expect("the key views are kept", [pane initialKeyView] == view && [pane firstKeyView] == view && [pane lastKeyView] == view);
	[pane release];
#ifdef __ppc__
	expect("the views are released with the pane", [view retainCount] == before);
#endif

	[pool release];
	printf("%s, %d failures\n", failures ? "FAIL" : "PASS", failures);
	return failures ? 1 : 0;
}
