// CFLAGS: -framework Cocoa -framework PDFKit -lobjc
// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// The annotation controller of a PDFDocument, as recorded on macOS 26.7.3: when it exists, what its methods return and how
// its toolbar views are built. Only public AppKit classes are looked at; frames, images and titles are not
// checked, and of the texts only that they are there.

#import <Cocoa/Cocoa.h>
#import <PDFKit/PDFKit.h>
#import <objc/message.h>

static int failures;
#define CHECK(c, ...) do { if (!(c)) { failures++; printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); } } while (0)

static id get(id o, const char *name) { return ((id (*)(id, SEL))objc_msgSend)(o, sel_registerName(name)); }
static unsigned long number(id o, const char *name) { return ((unsigned long (*)(id, SEL))objc_msgSend)(o, sel_registerName(name)); }
static NSView *button(id controller, unsigned long type, unsigned long style)
{
	return ((id (*)(id, SEL, unsigned long, unsigned long))objc_msgSend)(controller,
		sel_registerName("toolbarButtonItemOfType:style:"), type, style);
}

// Counts the changes reported by key-value observing. Not recorded on macOS.
@interface PageIndexObserver : NSObject
{
@public
	int changes;
}
@end

@implementation PageIndexObserver
- (void)observeValueForKeyPath:(NSString *)path ofObject:(id)object change:(NSDictionary *)change context:(void *)context
{
	changes++;
}
@end

static void runLoop(void) { [[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.3]]; }

static PDFDocument *makeDocument(void)
{
	NSMutableData *data = [NSMutableData data];
	CGDataConsumerRef consumer = CGDataConsumerCreateWithCFData((CFMutableDataRef)data);
	CGRect box = CGRectMake(0, 0, 200, 300);
	CGContextRef c = CGPDFContextCreate(consumer, &box, NULL);
	for (int i = 0; i < 2; i++) {
		CGPDFContextBeginPage(c, NULL);
		CGContextFillRect(c, CGRectMake(20, 20, 50, 50));
		CGPDFContextEndPage(c);
	}
	CGPDFContextClose(c);
	CGContextRelease(c);
	CGDataConsumerRelease(consumer);
	return [[[PDFDocument alloc] initWithData:data] autorelease];
}

typedef struct {
	unsigned long type;
	int hasLabel;
	long tag;
	int dropDown, hidden, plainControl, newEachCall;
} Expected;

static const Expected kButtons[] = {
	{ 0, 1, 764015 }, { 1, 1, 764016 }, { 2, 1, -1, 1 }, { 3, 1, -1, 1 }, { 4, 1, 764014 },
	{ 5, 1, -1, 1 }, { 6, 1, -1, 1 }, { 7, 1, 765101, 1, 0, 1 },
	{ 8, 1, 765102, 1, 0, 1 }, { 13, 1, 764017 }, { 15, 1, 764060, 0, 0, 0, 1 },
	{ 16, 1, 764050 }, { 17, 1, 764061 }, { 18, 1, 764062 },
	{ 19, 1, 764063 }, { 20, 1, 764064 }, { 21, 1, 764066, 0, 1 },
	{ 22, 1, 764066 }, { 23, 0, -1, 0, 1 },
};

static void checkButton(id controller, const Expected *e)
{
	unsigned long t = e->type;
	NSView *view = button(controller, t, 0);
	CHECK(view != nil && [[view subviews] count] == 3, "type %lu: three views", t);
	if ([[view subviews] count] != 3)
		return;
	NSButton *under = [[view subviews] objectAtIndex:0];
	NSControl *control = [[view subviews] objectAtIndex:1];
	NSImageView *arrow = [[view subviews] objectAtIndex:2];
	CHECK([view isHidden] == e->hidden, "type %lu: view hidden %d", t, [view isHidden]);
	CHECK([under isKindOfClass:[NSButton class]] && [under tag] == -1 && [under target] == nil && [under action] == NULL
		&& [under toolTip] == nil && [[under accessibilityLabel] length] == 0, "type %lu: first button", t);
	CHECK([control isKindOfClass:[NSControl class]] && [control isKindOfClass:[NSButton class]] == !e->plainControl,
		"type %lu: class of the control", t);
	CHECK([control tag] == e->tag && [control target] != nil && [control action] != NULL && [control isEnabled],
		"type %lu: tag %ld, target, action", t, (long)[control tag]);
	CHECK(!e->hasLabel ? [control toolTip] == nil && [[control accessibilityLabel] length] == 0
		: [[control toolTip] length] > 0 && [[control accessibilityLabel] isEqual:[control toolTip]], "type %lu: tool tip and label", t);
	CHECK([arrow isKindOfClass:[NSImageView class]] && [arrow isHidden] == !e->dropDown
		&& [[arrow accessibilityLabel] length] > 0, "type %lu: drop down arrow", t);
	CHECK((view == button(controller, t, 0)) == !e->newEachCall, "type %lu: same object", t);
}

static void checkHighlight(id controller)
{
	NSView *view = button(controller, 12, 0);
	CHECK([[view subviews] count] == 1, "highlight: one view");
	NSSegmentedControl *s = [[view subviews] lastObject];
	CHECK([s isKindOfClass:[NSSegmentedControl class]], "highlight: segmented control");
	if (![s isKindOfClass:[NSSegmentedControl class]])
		return;
	CHECK([s segmentCount] == 2 && [s trackingMode] == NSSegmentSwitchTrackingMomentary, "highlight: two momentary segments");
	CHECK([s menuForSegment:0] == nil && [s menuForSegment:1] != nil, "highlight: menu on the second segment");
	CHECK([s widthForSegment:0] == 31 && [s widthForSegment:1] == 17, "highlight: widths");
	CHECK([s tag] == 764050 && [s target] != nil && [s action] != NULL && [s isEnabled], "highlight: tag, target, action");
	CHECK([[s accessibilityLabel] length] > 0 && [s toolTip] == nil, "highlight: label");
	CHECK([[s subviews] count] == 1, "highlight: one view inside the control");
	CHECK(view != button(controller, 12, 0), "highlight: a new view each time");
}

int main(void)
{
	@autoreleasepool {
		[NSApplication sharedApplication];
		Class viewClass = [PDFView class];
		SEL enable = sel_registerName("EnableAnnotationKit"), ak = sel_registerName("akController");
		if (![viewClass respondsToSelector:enable] || ![PDFDocument instancesRespondToSelector:ak]) {
			printf("FAIL: PDFKit has no annotation controller\n");
			return 1;
		}
		NSWindow *window = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 400, 500)
			styleMask:NSTitledWindowMask backing:NSBackingStoreBuffered defer:NO];
		PDFView *view = [[[PDFView alloc] initWithFrame:NSMakeRect(0, 0, 400, 500)] autorelease];
		[[window contentView] addSubview:view];
		[window orderFrontRegardless];

		PDFDocument *early = makeDocument();
		[view setDocument:early];
		runLoop();
		CHECK(get(early, "akController") == nil, "no controller before EnableAnnotationKit");
		[view setDocument:nil];

		((void (*)(id, SEL))objc_msgSend)(viewClass, enable);
		// the recording on macOS made its view after this call
		[view removeFromSuperview];
		view = [[[PDFView alloc] initWithFrame:NSMakeRect(0, 0, 400, 500)] autorelease];
		[[window contentView] addSubview:view];
		PDFDocument *document = makeDocument();
		CHECK(get(document, "akController") == nil, "no controller without a view");
		[view setDocument:document];
		runLoop();
		id controller = get(document, "akController");
		CHECK(controller != nil && [controller isKindOfClass:NSClassFromString(@"AKController")], "an AKController");
		if (controller == nil) {
			printf("FAIL: %d checks\n", failures);
			return 1;
		}

		id model = get(controller, "modelController");
		CHECK([model isKindOfClass:NSClassFromString(@"AKModelController")], "an AKModelController");
		CHECK(model == get(controller, "modelController"), "the same model controller");
		NSArray *pages = get(model, "pageModelControllers");
		CHECK([pages isKindOfClass:[NSArray class]] && [pages count] == 2, "one page model per page");
		for (id page in pages)
			CHECK([page isKindOfClass:NSClassFromString(@"AKPageModelController")], "an AKPageModelController");

		CHECK(number(controller, "currentPageIndex") == 0, "first page");
		PageIndexObserver *observer = [[[PageIndexObserver alloc] init] autorelease];
		[controller addObserver:observer forKeyPath:@"currentPageIndex" options:0 context:NULL];
		[view goToPage:[document pageAtIndex:1]];
		runLoop();
		CHECK(number(controller, "currentPageIndex") == 1, "follows the view to the second page");
		CHECK(observer->changes > 0, "the change of currentPageIndex is observable");
		[controller removeObserver:observer forKeyPath:@"currentPageIndex"];

		for (size_t i = 0; i < sizeof(kButtons) / sizeof(kButtons[0]); i++)
			checkButton(controller, &kButtons[i]);
		checkHighlight(controller);
		for (unsigned long style = 1; style < 4; style++)
			CHECK([[button(controller, 0, style) subviews] count] == 3, "style %lu", style);
		for (unsigned long type = 9; type < 41; type++) {
			if (type == 9 || type == 10 || type == 11 || type == 14 || type >= 24)
				CHECK(button(controller, type, 0) == nil, "type %lu: nil", type);
		}

		// Darling's own: the headroom is accepted, with no effect, and not forwarded to the stub.
		CHECK([controller respondsToSelector:sel_registerName("setAvailableHeadroom:")], "setAvailableHeadroom:");
		((void (*)(id, SEL, CGFloat))objc_msgSend)(controller, sel_registerName("setAvailableHeadroom:"), 2.0);

		[view setDocument:nil];
		// recorded: there is still one; not compared with the first
		CHECK([get(document, "akController") isKindOfClass:NSClassFromString(@"AKController")],
			"still a controller after the view gave the document up");
		[window release];
	}
	if (failures) {
		printf("FAIL: %d checks\n", failures);
		return 1;
	}
	printf("PASS: annotationkit_controller\n");
	return 0;
}
