// CFLAGS: -framework AppKit -framework Quartz
// ImageKit's image view: drawing, conversions, scrollers, archiving and IKImageView2.
// Checks of behaviour that Apple does not document (GUESS) run only in Darling. Prints OK,
// or the failures with a non-zero exit status.
#import <AppKit/AppKit.h>
#import <Quartz/Quartz.h>
#include <math.h>
#include <stdio.h>

static int failures;
static BOOL darling;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL: %d: %s\n", __LINE__, #cond); failures++; } } while (0)
#define GUESS(cond) do { if (darling) CHECK(cond); } while (0)

static BOOL near(CGFloat a, CGFloat b) { return fabs(a - b) < 0.01; }

enum { RED = 4, GREEN = 2, BLUE = 1 };

// 40 x 20 pixels: red lower left, green lower right, blue upper left, white upper right.
static CGImageRef makeImage(void)
{
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGContextRef context = CGBitmapContextCreate(NULL, 40, 20, 8, 160, space,
		(CGBitmapInfo)kCGImageAlphaPremultipliedLast);
	const CGFloat colors[4][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {1, 1, 1}};
	for (int i = 0; i < 4; i++) {
		CGContextSetRGBFillColor(context, colors[i][0], colors[i][1], colors[i][2], 1);
		CGContextFillRect(context, CGRectMake((i & 1) * 20, (i / 2) * 10, 20, 10));
	}
	CGImageRef image = CGBitmapContextCreateImage(context);
	CGContextRelease(context);
	CGColorSpaceRelease(space);
	return image;
}

// The color the view draws where it says the image point is.
static int colorAt(IKImageView *view, CGFloat x, CGFloat y)
{
	NSBitmapImageRep *rep = [view bitmapImageRepForCachingDisplayInRect: [view bounds]];
	[view cacheDisplayInRect: [view bounds] toBitmapImageRep: rep];
	NSPoint p = [view convertImagePointToViewPoint: NSMakePoint(x, y)];
	CGFloat scale = [rep pixelsWide] / [view bounds].size.width;
	NSColor *color = [[rep colorAtX: p.x * scale y: [rep pixelsHigh] - 1 - floor(p.y * scale)]
		colorUsingColorSpaceName: NSDeviceRGBColorSpace];
	return ([color redComponent] > 0.6 ? RED : 0) | ([color greenComponent] > 0.6 ? GREEN : 0)
		| ([color blueComponent] > 0.6 ? BLUE : 0);
}

static void checkColors(IKImageView *view)
{
	CHECK(colorAt(view, 10, 5) == RED);
	CHECK(colorAt(view, 30, 5) == GREEN);
	CHECK(colorAt(view, 10, 15) == BLUE);
	CHECK(colorAt(view, 30, 15) == (RED | GREEN | BLUE));
}

static void testView(CGImageRef image)
{
	IKImageView *view = [[IKImageView alloc] initWithFrame: NSMakeRect(0, 0, 200, 100)];
	CHECK([view isKindOfClass: [NSView class]]);
	GUESS([view autoresizes] && ![view hasHorizontalScroller] && ![view hasVerticalScroller]);
	[view setAutoresizes: NO];
	[view setImage: image imageProperties: [NSDictionary dictionaryWithObject: @"v" forKey: @"k"]];
	CHECK(NSEqualSizes([view imageSize], NSMakeSize(40, 20)));
	CHECK([[[view imageProperties] objectForKey: @"k"] isEqual: @"v"]);
	CHECK([view image] != NULL);

	for (CGFloat zoom = 1; zoom <= 2; zoom++) {
		[view setImageZoomFactor: zoom centerPoint: NSMakePoint(20, 10)];
		CHECK(near([view zoomFactor], zoom));
		NSPoint a = [view convertImagePointToViewPoint: NSMakePoint(0, 0)];
		NSPoint b = [view convertImagePointToViewPoint: NSMakePoint(10, 5)];
		CHECK(near(b.x - a.x, 10 * zoom) && near(b.y - a.y, 5 * zoom));
		GUESS(near(a.x, 100 - 20 * zoom) && near(a.y, 50 - 10 * zoom));
		NSPoint back = [view convertViewPointToImagePoint: b];
		CHECK(near(back.x, 10) && near(back.y, 5));
		NSRect r = [view convertImageRectToViewRect: NSMakeRect(0, 0, 40, 20)];
		CHECK(near(r.size.width, 40 * zoom) && near(r.size.height, 20 * zoom));
		r = [view convertViewRectToImageRect: r];
		CHECK(near(r.size.width, 40) && near(r.size.height, 20));
		checkColors(view);
	}

	// Radians are a guess. Left is counter-clockwise: the red quarter moves to the lower right.
	[view setImageZoomFactor: 2 centerPoint: NSMakePoint(20, 10)];
	[view rotateImageLeft: nil];
	GUESS(near([view rotationAngle], M_PI_2));
	NSPoint red = [view convertImagePointToViewPoint: NSMakePoint(10, 5)];
	GUESS(near(red.x, 110) && near(red.y, 30));
	checkColors(view);
	[view rotateImageRight: nil];
	CHECK(near([view rotationAngle], 0));

	[view zoomImageToActualSize: nil];
	CHECK(near([view zoomFactor], 1));
	[view zoomIn: nil];
	CHECK([view zoomFactor] > 1);
	[view zoomOut: nil];
	GUESS(near([view zoomFactor], 1));
	[view zoomImageToFit: nil];
	GUESS(near([view zoomFactor], 5));
	[view setAutoresizes: YES];
	[view setFrameSize: NSMakeSize(120, 100)];
	GUESS(near([view zoomFactor], 3));
	[view setFrameSize: NSMakeSize(200, 100)];
	[view setAutoresizes: NO];

	[view setHasHorizontalScroller: YES];
	[view setHasVerticalScroller: YES];
	[view setAutohidesScrollers: YES];
	CHECK([view hasHorizontalScroller] && [view hasVerticalScroller] && [view autohidesScrollers]);
	[view setImageZoomFactor: 20 centerPoint: NSMakePoint(20, 10)];
	[view scrollToPoint: NSMakePoint(0, 0)];
	NSPoint corner = [view convertImagePointToViewPoint: NSMakePoint(0, 0)];
	// The horizontal scroller takes the bottom of the view, if it takes any room.
	GUESS(near(corner.x, 0) && corner.y >= 0 && corner.y < 30);
	[view scrollToRect: NSMakeRect(30, 10, 10, 10)];
	GUESS([view convertImagePointToViewPoint: NSMakePoint(0, 0)].x < -100);
	[view zoomImageToRect: NSMakeRect(0, 0, 10, 10)];
	GUESS([view zoomFactor] > 5);

	[view setImageZoomFactor: 3 centerPoint: NSMakePoint(20, 10)];
	[view setBackgroundColor: [NSColor redColor]];
	NSData *data = [NSKeyedArchiver archivedDataWithRootObject: view];
	IKImageView *copy = [NSKeyedUnarchiver unarchiveObjectWithData: data];
	CHECK([copy isKindOfClass: [IKImageView class]]);
	GUESS(near([copy zoomFactor], 3) && [copy hasHorizontalScroller] && ![copy autoresizes]);
	GUESS([[copy subviews] count] == 1 && [[view subviews] count] == 1);
	[view release];
}

// IKImageView2 and its ivar are private on macOS, where this part cannot be compiled.
#if __has_include(<ImageKit/IKImageViewAPI.h>)
@interface Subclass : IKImageView2
- (NSScrollView *)scroller;
@end
@implementation Subclass
- (NSScrollView *)scroller { return _scrollView; }
@end

static void testView2(CGImageRef image)
{
	Subclass *view = [[Subclass alloc] initWithFrame: NSMakeRect(0, 0, 200, 100)];
	CHECK([view isKindOfClass: [NSView class]]);
	CHECK([[view scroller] isKindOfClass: [IKImageView2ScrollView class]]);
	CHECK([[view scroller] superview] == view);
	[view setAutoresizes: NO];
	[view setImage: image imageProperties: nil];
	checkColors((IKImageView *)view);
	// A message the class does not know is logged and answered with zero.
	CHECK([view performSelector: NSSelectorFromString(@"notAMethodOfThisClass")] == nil);
	[view release];
}
#endif

int main(void)
{
	@autoreleasepool {
		darling = [[NSFileManager defaultManager] fileExistsAtPath: @"/Volumes/SystemRoot"];
		[NSApplication sharedApplication];
		CGImageRef image = makeImage();
		testView(image);
#if __has_include(<ImageKit/IKImageViewAPI.h>)
		testView2(image);
#endif
		CGImageRelease(image);
		if (!failures)
			printf("OK\n");
	}
	return failures != 0;
}
