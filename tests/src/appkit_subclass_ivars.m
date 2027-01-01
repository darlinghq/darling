// Subclasses of AppKit classes with instance variables of their own, filled with a pattern, then shown in a window:
// drawing, layout, events-free actions and closing must not change the pattern. On the legacy (i386) ABI a
// subclass's instance variables sit at offsets built from the superclass's instance size.
#import <Cocoa/Cocoa.h>
#import <objc/runtime.h>
#include <stdio.h>

static int failures;
#define CHECK(cond, ...) do { if (!(cond)) { failures++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

#define WORDS 32
#define PATTERN(i) (0x5a5a0000u + (i))
#define GUARDED(cls, super) \
	@interface cls : super { @public unsigned int guard[WORDS]; } @end \
	@implementation cls @end
#define FILL(o) do { for (int i_ = 0; i_ < WORDS; i_++) (o)->guard[i_] = PATTERN(i_); } while (0)
#define INTACT(o) do { for (int i_ = 0; i_ < WORDS; i_++) \
		CHECK((o)->guard[i_] == PATTERN(i_), "%s: subclass word %d changed", class_getName([(o) class]), i_); } while (0)

@interface GuardView : NSView { @public unsigned int guard[WORDS]; int drawn; } @end
@implementation GuardView
- (void)drawRect:(NSRect)rect
{
	drawn++;
	[[NSColor redColor] set];
	NSRectFill(rect);
}
@end

GUARDED(GuardWindow, NSWindow)
GUARDED(GuardWindowController, NSWindowController)
GUARDED(GuardDocument, NSDocument)
GUARDED(GuardButton, NSButton)
GUARDED(GuardButtonCell, NSButtonCell)
GUARDED(GuardTextField, NSTextField)
GUARDED(GuardSlider, NSSlider)
GUARDED(GuardTableView, NSTableView)
GUARDED(GuardScrollView, NSScrollView)
GUARDED(GuardMenu, NSMenu)
GUARDED(GuardFormatter, NSNumberFormatter)

static void spin(void)
{
	for (int i = 0; i < 20; i++)
		[[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.02]];
}

int main(void)
{
	@autoreleasepool {
		[NSApplication sharedApplication];
		GuardWindow *window = [[GuardWindow alloc] initWithContentRect:NSMakeRect(20, 20, 400, 300)
				styleMask:NSTitledWindowMask | NSClosableWindowMask | NSResizableWindowMask
				backing:NSBackingStoreBuffered defer:NO];
		FILL(window);
		GuardWindowController *controller = [[GuardWindowController alloc] initWithWindow:window];
		FILL(controller);
		GuardDocument *document = [[GuardDocument alloc] init];
		FILL(document);
		[document addWindowController:controller];

		GuardView *view = [[GuardView alloc] initWithFrame:NSMakeRect(0, 0, 400, 300)];
		FILL(view);
		[[window contentView] addSubview:view];
		GuardButton *button = [[GuardButton alloc] initWithFrame:NSMakeRect(10, 10, 100, 30)];
		FILL(button);
		GuardButtonCell *cell = [[GuardButtonCell alloc] initTextCell:@"go"];
		FILL(cell);
		[button setCell:cell];
		GuardTextField *field = [[GuardTextField alloc] initWithFrame:NSMakeRect(10, 50, 100, 22)];
		FILL(field);
		GuardFormatter *formatter = [[GuardFormatter alloc] init];
		FILL(formatter);
		[field setFormatter:formatter];
		[field setIntValue:42];
		GuardSlider *slider = [[GuardSlider alloc] initWithFrame:NSMakeRect(10, 80, 100, 22)];
		FILL(slider);
		[slider setMaxValue:10];
		[slider setDoubleValue:5];
		GuardScrollView *scroll = [[GuardScrollView alloc] initWithFrame:NSMakeRect(130, 10, 250, 200)];
		FILL(scroll);
		GuardTableView *table = [[GuardTableView alloc] initWithFrame:NSMakeRect(0, 0, 250, 200)];
		FILL(table);
		NSTableColumn *column = [[NSTableColumn alloc] initWithIdentifier:@"c"];
		[table addTableColumn:column];
		[scroll setDocumentView:table];
		for (NSView *sub in @[ button, field, slider, scroll ])
			[view addSubview:sub];
		GuardMenu *menu = [[GuardMenu alloc] initWithTitle:@"m"];
		FILL(menu);
		[menu addItemWithTitle:@"item" action:NULL keyEquivalent:@""];
		[view setMenu:menu];

		[window setTitle:@"subclass ivars"];
		[controller showWindow:nil];
		[window makeKeyAndOrderFront:nil];
		spin();
		[window setContentSize:NSMakeSize(440, 320)];
		[window display];
		spin();
		CHECK(view->drawn > 0, "view not drawn");
		CHECK([field intValue] == 42 && [slider doubleValue] == 5, "control values");

		INTACT(window); INTACT(controller); INTACT(document); INTACT(view); INTACT(button); INTACT(cell);
		INTACT(field); INTACT(formatter); INTACT(slider); INTACT(scroll); INTACT(table); INTACT(menu);
		[window close];
		spin();
		INTACT(window); INTACT(controller); INTACT(view);
		printf("%d failures\n", failures);
		return failures != 0;
	}
}
