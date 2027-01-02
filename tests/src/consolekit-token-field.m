// CFLAGS: -framework Foundation -framework AppKit -F/System/Library/PrivateFrameworks -framework ConsoleKit -lobjc
// ConsoleKit filter field, drawn as a search field in a frame taller than one, as in Console's toolbar.
// Build against Foundation, AppKit and the private ConsoleKit framework; needs a window server.
#import <AppKit/AppKit.h>
#include <math.h>
#include <stdio.h>

@interface CSKTokenField : NSTokenField
@end

@interface CSKTokenFieldCell : NSTokenFieldCell
@end

@interface WhiteView : NSView
@end

@implementation WhiteView
- (void)drawRect:(NSRect)rect
{
	[[NSColor whiteColor] setFill];
	NSRectFill(rect);
}
@end

static int failures;
#define CHECK(cond, ...) do { int ok_ = (cond); printf("%s: ", ok_ ? "PASS" : "FAIL"); printf(__VA_ARGS__); printf("\n"); failures += !ok_; } while (0)

static NSBitmapImageRep *render(NSView *view)
{
	NSBitmapImageRep *rep = [view bitmapImageRepForCachingDisplayInRect:view.bounds];
	[view cacheDisplayInRect:view.bounds toBitmapImageRep:rep];
	return rep;
}

static CGFloat gray(NSBitmapImageRep *rep, NSInteger x, NSInteger y)
{
	NSColor *c = [[rep colorAtX:x y:y] colorUsingColorSpaceName:NSCalibratedRGBColorSpace];
	return (c.redComponent + c.greenComponent + c.blueComponent) / 3;
}

// The box, in points from the top left, of the pixels that differ between two renderings.
static NSRect changed(NSBitmapImageRep *before, NSBitmapImageRep *after, CGFloat scale)
{
	NSInteger minX = NSIntegerMax, minY = NSIntegerMax, maxX = -1, maxY = -1;
	for (NSInteger y = 0; y < after.pixelsHigh; y++) {
		for (NSInteger x = 0; x < after.pixelsWide; x++) {
			if (fabs(gray(before, x, y) - gray(after, x, y)) <= 0.05)
				continue;
			minX = MIN(minX, x);
			minY = MIN(minY, y);
			maxX = MAX(maxX, x);
			maxY = MAX(maxY, y);
		}
	}
	if (maxX < 0)
		return NSZeroRect;
	return NSMakeRect(minX / scale, minY / scale, (maxX + 1 - minX) / scale, (maxY + 1 - minY) / scale);
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	@autoreleasepool {
		[NSApplication sharedApplication];
		NSRect bounds = NSMakeRect(0, 0, 200, 38);
		NSWindow *window = [[NSWindow alloc] initWithContentRect:bounds styleMask:NSWindowStyleMaskBorderless
			backing:NSBackingStoreBuffered defer:NO];
		WhiteView *content = [[WhiteView alloc] initWithFrame:bounds];
		window.contentView = content;
		CSKTokenField *field = [[CSKTokenField alloc] initWithFrame:bounds];
		CSKTokenFieldCell *cell = [[CSKTokenFieldCell alloc] initTextCell:@""];
		cell.editable = YES;
		cell.selectable = YES;
		cell.bordered = YES;
		cell.font = [NSFont systemFontOfSize:13];
		field.cell = cell;
		[content addSubview:field];

		NSBitmapImageRep *empty = render(content);
		CGFloat scale = empty.pixelsWide / NSWidth(bounds);
		NSInteger dark = 0;
		for (NSInteger x = 0; x < empty.pixelsWide; x++)
			dark += (gray(empty, x, 0) < 0.5) + (gray(empty, x, empty.pixelsHigh - 1) < 0.5);
		for (NSInteger y = 0; y < empty.pixelsHigh; y++)
			dark += (gray(empty, 0, y) < 0.5) + (gray(empty, empty.pixelsWide - 1, y) < 0.5);
		CHECK(dark == 0, "no dark frame line along the edges (%ld dark pixels)", (long)dark);

		NSInteger glass = 0;
		for (NSInteger y = 13 * scale; y < 25 * scale; y++) {
			for (NSInteger x = 3 * scale; x < 18 * scale; x++)
				glass += gray(empty, x, y) < 0.55;
		}
		CHECK(glass > 0, "magnifying glass at the left (%ld pixels)", (long)glass);

		cell.placeholderString = @"Search";
		NSRect ink = changed(empty, render(content), scale);
		CHECK(!NSIsEmptyRect(ink) && NSMinX(ink) >= 18, "placeholder right of the glass (x %g)", NSMinX(ink));
		CHECK(!NSIsEmptyRect(ink) && fabs(NSMidY(ink) - NSMidY(bounds)) <= 2, "placeholder centred (middle %g)", NSMidY(ink));

		cell.placeholderString = nil;
		field.objectValue = @[@"alpha", @"beta"];
		ink = changed(empty, render(content), scale);
		CHECK(!NSIsEmptyRect(ink) && NSMinX(ink) >= 18 && fabs(NSMidY(ink) - NSMidY(bounds)) <= 2,
			"tokens drawn right of the glass and centred (x %g, middle %g)", NSMinX(ink), NSMidY(ink));

		NSRect text = [cell drawingRectForBounds:field.bounds];
		CHECK(NSMinX(text) >= 18 && NSHeight(text) < 22 && fabs(NSMidY(text) - NSMidY(bounds)) <= 2,
			"text rect %s", NSStringFromRect(text).UTF8String);
		CHECK(NSEqualRects(text, [cell titleRectForBounds:field.bounds]), "title rect equals drawing rect");

		CHECK(NSIsEmptyRect(field.focusRingMaskBounds), "no focus ring mask without an editor");

		[field selectText:nil];
		NSView *editing = (NSView *)field.currentEditor;
		while (editing != nil && editing.superview != field)
			editing = editing.superview;
		CHECK(editing != nil && NSEqualRects(editing.frame, text), "editing rect equals drawing rect (%s)",
			NSStringFromRect(editing.frame).UTF8String);

		NSRect ring = field.focusRingMaskBounds;
		CHECK(NSHeight(ring) <= 22 && fabs(NSMidY(ring) - NSMidY(bounds)) <= 1, "focus ring around the bezel %s",
			NSStringFromRect(ring).UTF8String);

		printf("failures=%d\n", failures);
		return failures != 0;
	}
}
