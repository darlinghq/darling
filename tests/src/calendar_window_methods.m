/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* Regression test for CalendarFoundation, CalendarUI, CalendarUIKit and
 * CalendarUIKitInternal methods reached while building a calendar window.
 */

#import <AppKit/AppKit.h>
#import <CalendarFoundation/CalendarFoundation.h>
#import <CalendarUI/CalendarUI.h>
#import <CalendarUIKit/CalendarUIKit.h>
#import <objc/runtime.h>
#import <dlfcn.h>
#import <stdio.h>

#if __has_feature(objc_arc)
#error "calendar_window_methods.m must be compiled with MRC (-fno-objc-arc)"
#endif

static int failures = 0;

static void expect_cond(BOOL cond, const char *what)
{
	if (!cond) {
		printf("FAIL %s\n", what);
		failures++;
	}
}

static void testCalendarFoundation(void)
{
	NSDate *start = [NSDate dateWithTimeIntervalSince1970:1700000000];
	NSDate *end = [NSDate dateWithTimeIntervalSince1970:1700003600];
	CalDateRange *range = [CalDateRange rangeWithStartDate:start endDate:end];
	expect_cond(range != nil, "CalDateRange rangeWithStartDate:endDate: non-nil");
	expect_cond([[range startDate] isEqualToDate:start], "CalDateRange startDate");
	expect_cond([[range endDate] isEqualToDate:end], "CalDateRange endDate");
	expect_cond([range duration] == 3600.0, "CalDateRange duration");

	NSCalendar *cal = [CalChronometry activeCalendar];
	expect_cond([cal isKindOfClass:[NSCalendar class]], "CalChronometry activeCalendar class");
	CalChronometry *chron = [[CalChronometry alloc] init];
	expect_cond([[chron activeCalendar] isKindOfClass:[NSCalendar class]], "CalChronometry instance activeCalendar");
	[chron release];

	CalMemorySensor *sensor = [[CalMemorySensor alloc] initWithMonitorInterval:60.0];
	expect_cond(sensor != nil, "CalMemorySensor initWithMonitorInterval: non-nil");
	[sensor release];
}

static void testCalendarUI(void)
{
	NSView *container = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, 400, 300)];
	CalUITimeZonePicker *picker = [[CalUITimeZonePicker alloc] initForToolbar];
	expect_cond(picker != nil, "CalUITimeZonePicker initForToolbar non-nil");
	expect_cond([picker isKindOfClass:[NSPopUpButton class]], "CalUITimeZonePicker is NSPopUpButton");

	[container addSubview:picker];
	BOOL threw = NO;
	@try {
		NSLayoutConstraint *c = [NSLayoutConstraint constraintWithItem:picker
			attribute:NSLayoutAttributeLeading relatedBy:NSLayoutRelationEqual
			toItem:container attribute:NSLayoutAttributeLeading multiplier:1.0 constant:0.0];
		expect_cond(c != nil, "NSLayoutConstraint with CalUITimeZonePicker");
		[c setActive:YES];
		expect_cond([c isActive], "NSLayoutConstraint with CalUITimeZonePicker active");
	} @catch (NSException *ex) {
		threw = YES;
		printf("FAIL CalUITimeZonePicker constraint threw: %s\n", [[ex reason] UTF8String]);
	}
	expect_cond(!threw, "CalUITimeZonePicker constraint does not throw");

	NSView *child = [[NSView alloc] initWithFrame:NSZeroRect];
	[container addSubview:child];
	NSArray<NSLayoutConstraint *> *filled = [CalUIAutoLayout fillContainerWithView:child];
	expect_cond([filled count] == 4, "CalUIAutoLayout fillContainerWithView count");
	expect_cond(![child translatesAutoresizingMaskIntoConstraints], "fillContainer disables autoresizing mask");
	for (NSLayoutConstraint *c in filled) {
		expect_cond([c isActive], "fillContainer constraint active");
	}
	expect_cond([[CalUIAutoLayout fillContainerWithView:nil] count] == 0, "fillContainer nil safe");
	NSView *orphan = [[NSView alloc] initWithFrame:NSZeroRect];
	expect_cond([[CalUIAutoLayout fillContainerWithView:orphan] count] == 0, "fillContainer orphan safe");

	NSLayoutConstraint *h = [CalUIAutoLayout setHeight:42.0 forView:child];
	expect_cond(h != nil && [h constant] == 42.0 && [h isActive], "CalUIAutoLayout setHeight active");
	expect_cond([CalUIAutoLayout setHeight:10.0 forView:nil] == nil, "setHeight nil safe");

	NSLayoutConstraint *aligned = [CalUIAutoLayout alignView:child toView:container withAttribute:NSLayoutAttributeCenterX];
	expect_cond(aligned != nil && [aligned isActive], "CalUIAutoLayout alignView active");
	expect_cond([CalUIAutoLayout alignView:nil toView:container withAttribute:NSLayoutAttributeCenterX] == nil, "alignView nil safe");

	NSArray<NSLayoutConstraint *> *span = [CalUIAutoLayout spanWidthOfView:child withView:container];
	expect_cond([span count] == 2, "CalUIAutoLayout spanWidth count");
	for (NSLayoutConstraint *c in span) {
		expect_cond([c isActive], "spanWidth constraint active");
	}
	NSArray<NSLayoutConstraint *> *unrelatedSpan = [CalUIAutoLayout spanWidthOfView:child withView:orphan];
	expect_cond([unrelatedSpan count] == 2, "spanWidth unrelated views does not throw");
	for (NSLayoutConstraint *c in unrelatedSpan) {
		expect_cond(![c isActive], "spanWidth unrelated constraint inactive");
	}

	expect_cond([NSImage calSymbolImageNamed:nil] == nil, "calSymbolImageNamed: nil safe");
	expect_cond([NSImage respondsToSelector:@selector(calSymbolImageNamed:)], "NSImage responds to calSymbolImageNamed:");
	NSImage *sym = [NSImage calSymbolImageNamed:@"calendar"];
	NSImage *direct = [NSImage imageWithSystemSymbolName:@"calendar" accessibilityDescription:nil];
	expect_cond((sym == nil) == (direct == nil), "calSymbolImageNamed: matches imageWithSystemSymbolName:");

	[orphan release];
	[child release];
	[picker release];
	[container release];
}

static void installStackBlockProvider(CUIKUndoManager *u, int value)
{
	int captured = value;
	id (^blk)(void) = ^id { return @(captured); };
	[u setEditingManagerProvider:blk];
}

static void testCalendarUIKit(void)
{
	CUIKUndoManager *u1 = [CUIKUndoManager systemUndoManager];
	CUIKUndoManager *u2 = [CUIKUndoManager systemUndoManager];
	expect_cond(u1 != nil && u1 == u2, "CUIKUndoManager systemUndoManager singleton");
	[u1 setDisableUndoForOrganizerScheduling:YES];
	expect_cond([u1 disableUndoForOrganizerScheduling] == YES, "disableUndoForOrganizerScheduling YES");
	[u1 setDisableUndoForOrganizerScheduling:NO];
	expect_cond([u1 disableUndoForOrganizerScheduling] == NO, "disableUndoForOrganizerScheduling NO");

	NSObject *delegate = [[NSObject alloc] init];
	[u1 setDecisionDelegate:delegate];
	[u1 setCommitDelegate:delegate];
	expect_cond([u1 decisionDelegate] == delegate, "decisionDelegate stored");
	expect_cond([u1 commitDelegate] == delegate, "commitDelegate stored");
	[u1 setEditingManagerProvider:delegate];
	expect_cond([u1 editingManagerProvider] == delegate, "editingManagerProvider object stored");
	installStackBlockProvider(u1, 7);
	id (^savedBlk)(void) = [u1 editingManagerProvider];
	expect_cond(savedBlk != nil && [savedBlk() isEqual:@7], "editingManagerProvider stack block copied and callable");
	[u1 setEditingManagerProvider:nil];
	expect_cond([u1 editingManagerProvider] == nil, "editingManagerProvider cleared");
	[u1 setDecisionDelegate:nil];
	[u1 setCommitDelegate:nil];

	CUIKEditingManager *mgr = [[CUIKEditingManager alloc] initWithEventStore:delegate];
	expect_cond(mgr != nil && [mgr eventStore] == delegate, "CUIKEditingManager initWithEventStore:");
	CUIKUndoableEditor *ue = [[CUIKUndoableEditor alloc] initWithEditingManager:mgr];
	expect_cond(ue != nil && [ue editingManager] == mgr, "CUIKUndoableEditor initWithEditingManager:");
	CUIKCompositeEditor *ce = [[CUIKCompositeEditor alloc] initWithEditors:[NSArray arrayWithObject:ue]];
	expect_cond(ce != nil && [[ce editors] count] == 1 && [[ce editors] objectAtIndex:0] == ue, "CUIKCompositeEditor initWithEditors:");

	[ce release];
	[ue release];
	[mgr release];
	[delegate release];
}

#ifdef HAVE_CALENDAR_UIKIT_INTERNAL
static void testCalendarUIKitInternal(void)
{
	void *lib = dlopen("/System/Library/PrivateFrameworks/CalendarUIKitInternal.framework/Versions/A/CalendarUIKitInternal", RTLD_NOW);
	expect_cond(lib != NULL, "dlopen CalendarUIKitInternal");
	if (!lib) return;

	expect_cond(dlsym(lib, "OBJC_CLASS_$_CUIKIPendingReminderTracker") != NULL, "exported CUIKIPendingReminderTracker symbol");
	expect_cond(dlsym(lib, "OBJC_CLASS_$_CUIKIReminderEditor") != NULL, "exported CUIKIReminderEditor symbol");
	Class trackerCls = NSClassFromString(@"CUIKIPendingReminderTracker");
	Class editorCls = NSClassFromString(@"CUIKIReminderEditor");
	expect_cond(trackerCls != Nil, "CUIKIPendingReminderTracker class");
	expect_cond(editorCls != Nil, "CUIKIReminderEditor class");
	if (!trackerCls || !editorCls) return;

	SEL trackerSel = @selector(initWithEventStore:);
	SEL editorSel = @selector(initWithEventStore:undoManager:alertDisplayer:pendingReminderTracker:);
	expect_cond(class_getInstanceMethod(trackerCls, trackerSel) != NULL, "CUIKIPendingReminderTracker implements initWithEventStore:");
	expect_cond(class_getInstanceMethod(editorCls, editorSel) != NULL, "CUIKIReminderEditor implements initWithEventStore:...");

	NSObject *store = [[NSObject alloc] init];
	NSObject *undo = [[NSObject alloc] init];
	NSObject *alert = [[NSObject alloc] init];
	id tracker = [[trackerCls alloc] performSelector:trackerSel withObject:store];
	expect_cond(tracker != nil, "CUIKIPendingReminderTracker initWithEventStore: non-nil");
	expect_cond([tracker performSelector:@selector(eventStore)] == store, "CUIKIPendingReminderTracker eventStore stored");
	expect_cond([tracker performSelector:NSSelectorFromString(@"anUnknownTrackerSelector")] == nil, "CUIKIPendingReminderTracker forwards unknown selector");

	id (*initEditor)(id, SEL, id, id, id, id) = (id (*)(id, SEL, id, id, id, id))[editorCls instanceMethodForSelector:editorSel];
	expect_cond(initEditor != NULL, "CUIKIReminderEditor initializer IMP");
	if (initEditor) {
		id editor = initEditor([editorCls alloc], editorSel, store, undo, alert, tracker);
		expect_cond(editor != nil, "CUIKIReminderEditor init non-nil");
		expect_cond([editor performSelector:@selector(eventStore)] == store, "CUIKIReminderEditor eventStore stored");
		expect_cond([editor performSelector:@selector(undoManager)] == undo, "CUIKIReminderEditor undoManager stored");
		expect_cond([editor performSelector:@selector(alertDisplayer)] == alert, "CUIKIReminderEditor alertDisplayer stored");
		expect_cond([editor performSelector:@selector(pendingReminderTracker)] == tracker, "CUIKIReminderEditor pendingReminderTracker stored");
		expect_cond([editor performSelector:NSSelectorFromString(@"anUnknownEditorSelector")] == nil, "CUIKIReminderEditor forwards unknown selector");
		[editor release];
	}

	[tracker release];
	[alert release];
	[undo release];
	[store release];
}
#endif

int main(void)
{
	@autoreleasepool {
		testCalendarFoundation();
		testCalendarUI();
		testCalendarUIKit();
#ifdef HAVE_CALENDAR_UIKIT_INTERNAL
		testCalendarUIKitInternal();
#endif
	}
	if (failures == 0) {
		printf("PASS calendar window methods\n");
	}
	return failures == 0 ? 0 : 1;
}
