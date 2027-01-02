// CFLAGS: -Isrc/frameworks/Quartz/ImageKit/include -fno-objc-arc -framework Foundation -framework AppKit -framework Quartz -framework ImageIO -F/System/Library/Frameworks/Quartz.framework/Versions/A/Frameworks -framework ImageKit -lobjc
// ImageKit's image view: drawing, conversions, scrollers, archiving and IKImageView2.
// Checks of behaviour that Apple does not document (GUESS) run only in Darling. On macOS 26.7.3
// the IKImageView2 part does not build, and of the others only four checks in testView fail
// (zoom about a point, and the scroller flags read back). Rectangle conversions give bounding
// boxes, so sizes are checked at quarter turns only. Prints OK, or the failures with a
// non-zero exit status.
#import <AppKit/AppKit.h>
#import <Quartz/Quartz.h>
#include <math.h>
#include <stdio.h>
#include <unistd.h>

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

// Darling only: on a hosted Mac the pixels of an IKImageView could not be read back.
static void checkColors(IKImageView *view)
{
	GUESS(colorAt(view, 10, 5) == RED);
	GUESS(colorAt(view, 30, 5) == GREEN);
	GUESS(colorAt(view, 10, 15) == BLUE);
	GUESS(colorAt(view, 30, 15) == (RED | GREEN | BLUE));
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

static NSString *writeImage(CGImageRef image)
{
	NSString *path = [NSTemporaryDirectory() stringByAppendingPathComponent:
		[NSString stringWithFormat: @"imagekit-%d.png", getpid()]];
	NSBitmapImageRep *rep = [[NSBitmapImageRep alloc] initWithCGImage: image];
	CHECK([[rep representationUsingType: NSPNGFileType properties: [NSDictionary dictionary]]
		writeToFile: path atomically: YES]);
	[rep release];
	return path;
}

static BOOL isAt(IKImageView *view, NSPoint image, NSPoint expected)
{
	NSPoint p = [view convertImagePointToViewPoint: image];
	return fabs(p.x - expected.x) < 1 && fabs(p.y - expected.y) < 1;
}

// A TIFF of the given images, all with one EXIF orientation.
static NSURL *writeTIFF(NSArray *images, int orientation)
{
	NSURL *url = [NSURL fileURLWithPath: [NSTemporaryDirectory() stringByAppendingPathComponent:
		[NSString stringWithFormat: @"imagekit-%d-%d.tiff", getpid(), orientation]]];
	CGImageDestinationRef destination = CGImageDestinationCreateWithURL((CFURLRef)url,
		CFSTR("public.tiff"), [images count], NULL);
	NSDictionary *properties = [NSDictionary dictionaryWithObject:
		[NSNumber numberWithInt: orientation] forKey: (id)kCGImagePropertyOrientation];
	for (id image in images)
		CGImageDestinationAddImage(destination, (CGImageRef)image, (CFDictionaryRef)properties);
	CHECK(destination != NULL && CGImageDestinationFinalize(destination));
	if (destination)
		CFRelease(destination);
	return url;
}

// A picture with an EXIF orientation is shown turned, image points stay those of the stored
// pixels. The positions are those measured with IKImageView on macOS 26.7.3.
static void testOrientation(CGImageRef image)
{
	// Where the image points (0, 0), (40, 0) and (0, 20) are seen from the middle of the view.
	static const signed char seen[8][6] = {
		{-20, -10, 20, -10, -20, 10}, {20, -10, -20, -10, 20, 10},
		{20, 10, -20, 10, 20, -10}, {-20, 10, 20, 10, -20, -10},
		{10, 20, 10, -20, -10, 20}, {-10, 20, -10, -20, 10, 20},
		{-10, -20, -10, 20, 10, -20}, {10, -20, 10, 20, -10, -20}
	};
	for (int o = 1; o <= 8; o++) {
		int before = failures;
		BOOL turned = o >= 5;
		NSSize shown = turned ? NSMakeSize(20, 40) : NSMakeSize(40, 20);
		// In a window and with the run loop turned once: IKImageView on macOS places the picture then.
		NSWindow *window = [[NSWindow alloc] initWithContentRect: NSMakeRect(100, 100, 200, 200)
			styleMask: NSWindowStyleMaskBorderless backing: NSBackingStoreBuffered defer: NO];
		IKImageView *view = [[IKImageView alloc] initWithFrame: NSMakeRect(0, 0, 200, 200)];
		[window setContentView: view];
		[window orderFrontRegardless];
		[view setAutoresizes: NO];
		NSURL *url = writeTIFF([NSArray arrayWithObject: (id)image], o);
		[view setImageWithURL: url];
		[[NSFileManager defaultManager] removeItemAtURL: url error: NULL];
		CHECK(NSEqualSizes([view imageSize], shown));
		CHECK(near([view rotationAngle], 0));
		CHECK([view image] != NULL && CGImageGetWidth([view image]) == 40);
		[[NSRunLoop currentRunLoop] runUntilDate: [NSDate dateWithTimeIntervalSinceNow: 0.5]];
		CHECK(near([view zoomFactor], 1));
		const signed char *s = seen[o - 1];
		CHECK(isAt(view, NSMakePoint(0, 0), NSMakePoint(100 + s[0], 100 + s[1])));
		CHECK(isAt(view, NSMakePoint(40, 0), NSMakePoint(100 + s[2], 100 + s[3])));
		CHECK(isAt(view, NSMakePoint(0, 20), NSMakePoint(100 + s[4], 100 + s[5])));
		NSPoint back = [view convertViewPointToImagePoint:
			[view convertImagePointToViewPoint: NSMakePoint(10, 5)]];
		CHECK(near(back.x, 10) && near(back.y, 5));
		checkColors(view);
		[view setFrameSize: NSMakeSize(200, 100)];
		[view zoomImageToFit: nil];
		GUESS(near([view zoomFactor], turned ? 2.5 : 5));
		// The same for an image given with its properties.
		[view setImage: image imageProperties: [NSDictionary dictionaryWithObject:
			[NSNumber numberWithInt: o] forKey: (id)kCGImagePropertyOrientation]];
		CHECK(NSEqualSizes([view imageSize], shown));
		[window orderOut: nil];
		[view release];
		[window release];
		if (failures != before)
			printf("FAIL: orientation %d\n", o);
	}
}

@interface Observer : NSObject {
@public
	int count;
}
@end
@implementation Observer
- (void)observeValueForKeyPath:(NSString *)path ofObject:(id)object change:(NSDictionary *)change
	context:(void *)context { count++; }
- (void)loaded:(NSNotification *)notification { count++; }
@end

// Where an image point is, as seen by an observer of the zoom factor while it is told.
@interface Converter : NSObject {
@public
	NSPoint seen;
	int count;
}
@end
@implementation Converter
- (void)observeValueForKeyPath:(NSString *)path ofObject:(id)object change:(NSDictionary *)change
	context:(void *)context
{
	seen = [(IKImageView *)object convertImagePointToViewPoint: NSMakePoint(12, 8)];
	count++;
}
@end

@interface OwnDrawing : IKImageView
@end
@implementation OwnDrawing
- (void)drawRect:(NSRect)rect
{
	[[NSColor colorWithDeviceRed: 1 green: 0 blue: 1 alpha: 1] set];
	NSRectFill([self bounds]);
}
@end

// Zoom and rotation of an image that is scrolled, about a point away from the middle.
static void testScrolled(CGImageRef image)
{
	IKImageView *view = [[IKImageView alloc] initWithFrame: NSMakeRect(0, 0, 200, 100)];
	[view setAutoresizes: NO];
	[view setImage: image imageProperties: nil];
	[view setImageZoomFactor: 20 centerPoint: NSMakePoint(20, 10)];
	[view scrollToPoint: NSMakePoint(5, 5)];
	GUESS(isAt(view, NSMakePoint(5, 5), NSMakePoint(0, 0)));

	NSPoint keep = NSMakePoint(8, 7);
	NSPoint where = [view convertImagePointToViewPoint: keep];
	[view setImageZoomFactor: 30 centerPoint: keep];
	GUESS(isAt(view, keep, where));
	[view setRotationAngle: M_PI_2 centerPoint: keep];
	GUESS(isAt(view, keep, where));
	// Without a point the middle of the view stays.
	NSPoint middle = [view convertViewPointToImagePoint: NSMakePoint(100, 50)];
	[view setZoomFactor: 25];
	GUESS(isAt(view, middle, NSMakePoint(100, 50)));
	[view release];
}

static void testDetails(CGImageRef image)
{
	IKImageView *view = [[IKImageView alloc] initWithFrame: NSMakeRect(0, 0, 200, 100)];
	Observer *observer = [[Observer alloc] init];
	[view setAutoresizes: NO];
	[view setImage: image imageProperties: nil];
	[view setImageZoomFactor: 2 centerPoint: NSMakePoint(20, 10)];

	[view flipImageHorizontal: nil];
	GUESS(isAt(view, NSMakePoint(10, 5), NSMakePoint(120, 40)));
	checkColors(view);
	[view flipImageHorizontal: nil];
	[view flipImageVertical: nil];
	GUESS(isAt(view, NSMakePoint(10, 5), NSMakePoint(80, 60)));
	checkColors(view);
	[view flipImageVertical: nil];

	[view addObserver: observer forKeyPath: @"zoomFactor" options: 0 context: NULL];
	[view setImageZoomFactor: 3 centerPoint: NSMakePoint(20, 10)];
	GUESS(observer->count == 1);
	[view zoomImageToFit: nil];
	GUESS(observer->count == 2);
	[view zoomImageToRect: NSMakeRect(0, 0, 10, 10)];
	GUESS(observer->count == 3);
	[view removeObserver: observer forKeyPath: @"zoomFactor"];

	[view setZoomFactor: 2];
	[view setZoomFactor: 0];
	[view setZoomFactor: -1];
	[view setZoomFactor: NAN];
	[view setZoomFactor: INFINITY];
	GUESS(near([view zoomFactor], 2));
	[view setZoomFactor: 1e9];
	GUESS(near([view zoomFactor], 100));

	NSString *path = writeImage(image);
	[view setImage: NULL imageProperties: nil];
	[view setImageWithURL: [NSURL fileURLWithPath: path]];
	CHECK(NSEqualSizes([view imageSize], NSMakeSize(40, 20)));
	[[NSFileManager defaultManager] removeItemAtPath: path error: NULL];
	[view setImageWithURL: [NSURL fileURLWithPath: path]];
	GUESS(NSEqualSizes([view imageSize], NSMakeSize(40, 20)));

	NSView *own = [[NSView alloc] initWithFrame: NSMakeRect(5, 5, 10, 10)];
	[view addSubview: own];
	IKImageView *copy = [NSKeyedUnarchiver unarchiveObjectWithData:
		[NSKeyedArchiver archivedDataWithRootObject: view]];
	GUESS([[copy subviews] count] == 2 && NSEqualRects([[[copy subviews] lastObject] frame], [own frame]));
	GUESS([[view subviews] count] == 2 && [[view subviews] lastObject] == own);
	[own release];

	[view setAutoresizes: YES];
	[view setFrameSize: NSMakeSize(100.5, 50.25)];
	[view setImage: image imageProperties: nil];
	NSRect shown = [view convertImageRectToViewRect: NSMakeRect(0, 0, 40, 20)];
	GUESS(near(shown.size.width, 100.5) && shown.size.width <= 100.501 && shown.size.height <= 50.251);
	[view release];
	[observer release];

	OwnDrawing *drawing = [[OwnDrawing alloc] initWithFrame: NSMakeRect(0, 0, 200, 100)];
	[drawing setAutoresizes: NO];
	[drawing setImage: image imageProperties: nil];
	NSBitmapImageRep *cached = [drawing bitmapImageRepForCachingDisplayInRect: [drawing bounds]];
	[drawing cacheDisplayInRect: [drawing bounds] toBitmapImageRep: cached];
	NSColor *corner = [[cached colorAtX: 2 y: 2] colorUsingColorSpaceName: NSDeviceRGBColorSpace];
	GUESS([corner redComponent] > 0.6 && [corner greenComponent] < 0.4 && [corner blueComponent] > 0.6);
	checkColors(drawing);
	[drawing release];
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

// A subclass whose setter calls the longer method.
@interface Zooming : IKImageView2
{
@public
	int calls;
}
@end
@implementation Zooming
- (void)setZoomFactor:(CGFloat)zoomFactor
{
	if (++calls > 3)
		return;
	[self setZoomFactor: zoomFactor centeredAtImagePoint: [self convertPointToImage: NSMakePoint(100, 50)]
		animate: NO stickyFit: NO];
}
- (void)setStickyZoomToFit:(BOOL)flag
{
	if (++calls > 3)
		return;
	[self setZoomFactor: 1 centeredAtImagePoint: NSZeroPoint animate: NO stickyFit: flag];
}
@end

// A file with two pictures of different sizes and colours: the one asked for is drawn.
static void testIndex(CGImageRef image)
{
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGContextRef context = CGBitmapContextCreate(NULL, 60, 30, 8, 240, space,
		(CGBitmapInfo)kCGImageAlphaPremultipliedLast);
	CGContextSetRGBFillColor(context, 1, 0, 1, 1);
	CGContextFillRect(context, CGRectMake(0, 0, 60, 30));
	CGImageRef second = CGBitmapContextCreateImage(context);
	CGContextRelease(context);
	CGColorSpaceRelease(space);
	NSURL *url = writeTIFF([NSArray arrayWithObjects: (id)image, (id)second, nil], 1);
	CGImageRelease(second);

	IKImageView2 *view = [[IKImageView2 alloc] initWithFrame: NSMakeRect(0, 0, 200, 100)];
	[view setImageURL: url imageAtIndex: 1 withDisplayProperties: nil];
	CHECK(NSEqualSizes([view imageSize], NSMakeSize(60, 30)));
	CHECK(colorAt((IKImageView *)view, 15, 7) == (RED | BLUE));
	CHECK(colorAt((IKImageView *)view, 45, 22) == (RED | BLUE));
	[view setImageURL: url imageAtIndex: 0 withDisplayProperties: nil];
	CHECK(NSEqualSizes([view imageSize], NSMakeSize(40, 20)));
	checkColors((IKImageView *)view);
	[view setImageURL: url imageAtIndex: 2 withDisplayProperties: nil];
	CHECK(NSEqualSizes([view imageSize], NSMakeSize(40, 20)));
	[[NSFileManager defaultManager] removeItemAtURL: url error: NULL];
	[view release];
}

static void testPreview(CGImageRef image)
{
	CHECK(kIKInitialZoomFactor != nil && kIKInitialCenter != nil && kIKZoomToFitOnStart != nil);
	CHECK(kIKKeepZoomToFitSticky != nil && kIKGeometryChanged != nil);
	CHECK(IKImageCompletedInitialLoadingNotification != nil);

	IKImageView2 *view = [[IKImageView2 alloc] initWithFrame: NSMakeRect(0, 0, 200, 100)];
	Observer *observer = [[Observer alloc] init];
	[[NSNotificationCenter defaultCenter] addObserver: observer selector: @selector(loaded:)
		name: IKImageCompletedInitialLoadingNotification object: view];
	NSString *path = writeImage(image);
	NSURL *url = [NSURL fileURLWithPath: path];
	[view setImageURL: url imageAtIndex: 1 withDisplayProperties: nil];
	[view setImageURL: [NSURL fileURLWithPath: [path stringByAppendingString: @".none"]]
		imageAtIndex: 0 withDisplayProperties: nil];
	CHECK([view image] == NULL && observer->count == 0);
	CHECK(NSEqualRects([view imageRectInView], NSZeroRect));

	NSNumber *yes = [NSNumber numberWithBool: YES], *no = [NSNumber numberWithBool: NO];
	NSNumber *two = [NSNumber numberWithInt: 2], *twenty = [NSNumber numberWithInt: 20];
	NSDictionary *fit = [NSDictionary dictionaryWithObjectsAndKeys: yes, kIKZoomToFitOnStart,
		yes, kIKKeepZoomToFitSticky, two, kIKInitialZoomFactor, nil];
	// Without autoresizing only the properties make the view fit.
	[view setAutoresizes: NO];
	[view setImageURL: url imageAtIndex: 0 withDisplayProperties: fit];
	CHECK(NSEqualSizes([view imageSize], NSMakeSize(40, 20)) && observer->count == 1);
	CHECK(near([view zoomFactor], 5) && [view stickyZoomToFit]);
	checkColors((IKImageView *)view);
	[view setFrameSize: NSMakeSize(120, 100)];
	CHECK(near([view zoomFactor], 3));
	[view setFrameSize: NSMakeSize(200, 100)];

	NSDictionary *once = [NSDictionary dictionaryWithObjectsAndKeys: yes, kIKZoomToFitOnStart,
		no, kIKKeepZoomToFitSticky, nil];
	[view setImageURL: url imageAtIndex: 0 withDisplayProperties: once];
	CHECK(near([view zoomFactor], 5) && ![view stickyZoomToFit]);
	[view setFrameSize: NSMakeSize(120, 100)];
	CHECK(near([view zoomFactor], 5));
	[view setFrameSize: NSMakeSize(200, 100)];

	// Stickiness counts only with the fit.
	NSDictionary *zoomed = [NSDictionary dictionaryWithObjectsAndKeys: no, kIKZoomToFitOnStart,
		yes, kIKKeepZoomToFitSticky, twenty, kIKInitialZoomFactor,
		[NSValue valueWithPoint: NSMakePoint(10, 5)], kIKInitialCenter, nil];
	[view setImageURL: url imageAtIndex: 0 withDisplayProperties: zoomed];
	CHECK(observer->count == 3 && near([view zoomFactor], 20) && ![view stickyZoomToFit]);
	CHECK(isAt((IKImageView *)view, NSMakePoint(10, 5), NSMakePoint(100, 50)));

	IKImageView2 *unsized = [[IKImageView2 alloc] initWithFrame: NSZeroRect];
	[unsized setImageURL: url imageAtIndex: 0 withDisplayProperties: once];
	[unsized setFrameSize: NSMakeSize(200, 100)];
	CHECK(near([unsized zoomFactor], 5));
	[unsized release];

	// The fit alone, with no word on stickiness.
	IKImageView2 *manual = [[IKImageView2 alloc] initWithFrame: NSMakeRect(0, 0, 200, 100)];
	[manual setAutoresizes: NO];
	[manual setImageURL: url imageAtIndex: 0 withDisplayProperties:
		[NSDictionary dictionaryWithObjectsAndKeys: yes, kIKZoomToFitOnStart, two, kIKInitialZoomFactor, nil]];
	CHECK(near([manual zoomFactor], 5));
	[manual release];

	Zooming *zooming = [[Zooming alloc] initWithFrame: NSMakeRect(0, 0, 200, 100)];
	[zooming setImageURL: url imageAtIndex: 0 withDisplayProperties: zoomed];
	CHECK(zooming->calls == 0 && near([zooming zoomFactor], 20));
	[zooming setZoomFactor: 10];
	CHECK(zooming->calls == 1 && near([zooming zoomFactor], 10));
	[zooming setStickyZoomToFit: YES];
	CHECK(zooming->calls == 2 && near([zooming zoomFactor], 5) && [zooming stickyZoomToFit]);
	// A center far outside the picture means there is none.
	[zooming setImageURL: url imageAtIndex: 0 withDisplayProperties:
		[NSDictionary dictionaryWithObjectsAndKeys: twenty, kIKInitialZoomFactor, no, kIKKeepZoomToFitSticky, nil]];
	CHECK(zooming->calls == 2 && near([zooming zoomFactor], 20));
	NSPoint unasked = [zooming convertPointToImage: NSMakePoint(100, 50)];
	[zooming setImageURL: url imageAtIndex: 0 withDisplayProperties:
		[NSDictionary dictionaryWithObjectsAndKeys: twenty, kIKInitialZoomFactor, no, kIKKeepZoomToFitSticky,
			[NSValue valueWithPoint: NSMakePoint(0x1p63, 0x1p63)], kIKInitialCenter, nil]];
	CHECK(isAt((IKImageView *)zooming, unasked, NSMakePoint(100, 50)));
	[zooming release];

	// No stickiness alone: a picture set in an autoresizing view would fit again otherwise.
	IKImageView2 *loose = [[IKImageView2 alloc] initWithFrame: NSMakeRect(0, 0, 200, 100)];
	[loose setImageURL: url imageAtIndex: 0 withDisplayProperties: nil];
	CHECK([loose stickyZoomToFit]);
	[loose setImageURL: url imageAtIndex: 0 withDisplayProperties:
		[NSDictionary dictionaryWithObject: no forKey: kIKKeepZoomToFitSticky]];
	CHECK(![loose stickyZoomToFit]);
	[loose release];

	// The smallest zoom is larger than the fit: the middle of the picture shows, not a corner.
	IKImageView2 *large = [[IKImageView2 alloc] initWithFrame: NSMakeRect(0, 0, 200, 100)];
	[large setAutoresizes: NO];
	[large setMinZoomFactor: 10];
	[large setImageURL: url imageAtIndex: 0 withDisplayProperties:
		[NSDictionary dictionaryWithObject: [NSNumber numberWithBool: YES] forKey: kIKZoomToFitOnStart]];
	CHECK(near([large zoomFactor], 10) && isAt((IKImageView *)large, NSMakePoint(20, 10), NSMakePoint(100, 50)));
	// The next picture too, when the last one was zoomed in further.
	[large setZoomFactor: 20 centeredAtImagePoint: NSMakePoint(20, 10) animate: NO stickyFit: NO];
	[large setImageURL: url imageAtIndex: 0 withDisplayProperties:
		[NSDictionary dictionaryWithObject: [NSNumber numberWithBool: YES] forKey: kIKZoomToFitOnStart]];
	CHECK(isAt((IKImageView *)large, NSMakePoint(20, 10), NSMakePoint(100, 50)) && near([large zoomFactor], 10));
	[large release];

	NSURL *turned = writeTIFF([NSArray arrayWithObject: (id)image], 6);
	IKImageView2 *tall = [[IKImageView2 alloc] initWithFrame: NSMakeRect(0, 0, 200, 100)];
	[tall setImageURL: turned imageAtIndex: 0 withDisplayProperties: nil];
	CHECK(near([tall zoomFactor], 2.5) && NSEqualRects([tall imageRectInView], NSMakeRect(75, 0, 50, 100)));
	// The centre counts stored pixels: (30, 10) would be outside the picture as it is shown.
	[tall setImageURL: turned imageAtIndex: 0 withDisplayProperties: [NSDictionary dictionaryWithObjectsAndKeys:
		twenty, kIKInitialZoomFactor, [NSValue valueWithPoint: NSMakePoint(30, 10)], kIKInitialCenter, nil]];
	CHECK(isAt((IKImageView *)tall, NSMakePoint(30, 10), NSMakePoint(100, 50)));
	[[NSFileManager defaultManager] removeItemAtURL: turned error: NULL];
	[tall release];

	CHECK(near([view zoomToFitScaleFactor], 5) && near([view zoomFactor], 20));
	NSRect shown = [view convertImageRectToViewRect: NSMakeRect(0, 0, 40, 20)];
	CHECK(NSEqualRects([view imageRectInView], shown));
	CHECK(NSEqualPoints([view convertPointToImage: NSMakePoint(100, 50)],
		[view convertViewPointToImagePoint: NSMakePoint(100, 50)]));
	CHECK([view scrollView] != nil && [[view scrollView] superview] == view);

	CHECK([view minZoomFactor] > 0 && near([view maxZoomFactor], 100));
	// The limits hold for the zoom, not for what would fit: a minimum taken from that can go down again.
	[view setMaxZoomFactor: 3];
	CHECK(near([view zoomFactor], 3) && near([view zoomToFitScaleFactor], 5));
	[view setZoomFactor: 10];
	CHECK(near([view zoomFactor], 3));
	[view setMinZoomFactor: 2];
	[view setZoomFactor: 0.1];
	CHECK(near([view minZoomFactor], 2) && near([view zoomFactor], 2));
	[view setMinZoomFactor: NAN];
	CHECK(near([view minZoomFactor], 2));
	[view setMinZoomFactor: 0];
	[view setMaxZoomFactor: -1];
	CHECK([view minZoomFactor] < 0.01 && near([view maxZoomFactor], 100));

	[view setZoomFactor: 4 centeredAtImagePoint: NSMakePoint(20, 10) animate: YES stickyFit: NO];
	CHECK(near([view zoomFactor], 4) && ![view isAnimatingTransform]);
	[view setAutoresizes: NO];
	[view setZoomFactor: 4 centeredAtImagePoint: NSZeroPoint animate: NO stickyFit: YES];
	CHECK(near([view zoomFactor], 5) && [view stickyZoomToFit]);
	// A fitted picture is fitted again under new limits.
	[view setMaxZoomFactor: 3];
	CHECK(near([view zoomFactor], 3));
	[view setMaxZoomFactor: 0];
	CHECK(near([view zoomFactor], 5));
	[view setZoomFactor: 20 centeredAtImagePoint: NSMakePoint(12, 8) animate: NO stickyFit: NO];
	NSPoint middle = [view convertViewPointToImagePoint: NSMakePoint(100, 50)];
	CHECK(near(middle.x, 12) && near(middle.y, 8));
	// An observer of the zoom factor converts with the picture already centred.
	Converter *converter = [[Converter alloc] init];
	[view setZoomFactor: 20 centeredAtImagePoint: NSMakePoint(30, 12) animate: NO stickyFit: NO];
	[view addObserver: converter forKeyPath: @"zoomFactor" options: 0 context: NULL];
	[view setZoomFactor: 30 centeredAtImagePoint: NSMakePoint(12, 8) animate: NO stickyFit: NO];
	CHECK(converter->count == 1 && near(converter->seen.x, 100) && near(converter->seen.y, 50));
	[view setImageURL: url imageAtIndex: 0 withDisplayProperties: [NSDictionary dictionaryWithObjectsAndKeys:
		two, kIKInitialZoomFactor, no, kIKKeepZoomToFitSticky, nil]];
	converter->count = 0;
	[view setImageURL: url imageAtIndex: 0 withDisplayProperties: [NSDictionary dictionaryWithObjectsAndKeys:
		twenty, kIKInitialZoomFactor, [NSValue valueWithPoint: NSMakePoint(12, 8)], kIKInitialCenter, nil]];
	CHECK(converter->count > 0 && near(converter->seen.x, 100) && near(converter->seen.y, 50));
	[view removeObserver: converter forKeyPath: @"zoomFactor"];
	[converter release];
	[view setZoomFactor: 20 centeredAtImagePoint: NSMakePoint(12, 8) animate: NO stickyFit: NO];
	[view setStickyZoomToFit: YES];
	[view setFrameSize: NSMakeSize(120, 100)];
	CHECK(near([view zoomFactor], 3));
	[view setStickyZoomToFit: NO];
	[view setFrameSize: NSMakeSize(200, 100)];
	CHECK(near([view zoomFactor], 3));

	[[NSFileManager defaultManager] removeItemAtPath: path error: NULL];

	[view setLoadsSynchronously: YES];
	CHECK([view loadsSynchronously]);
	[[NSNotificationCenter defaultCenter] removeObserver: observer];
	[observer release];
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
		testScrolled(image);
		testDetails(image);
		testOrientation(image);
#if __has_include(<ImageKit/IKImageViewAPI.h>)
		testView2(image);
		testPreview(image);
		testIndex(image);
#else
		printf("SKIP: IKImageView2, built without Darling's ImageKit headers\n");
#endif
		CGImageRelease(image);
		if (!failures)
			printf("OK\n");
		else
			printf("%d failures\n", failures);
	}
	return failures != 0;
}
