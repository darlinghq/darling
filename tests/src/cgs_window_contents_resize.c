// Copyright (C) 2026 Lubos Dolezel
//
// What a program has drawn into a window stays at the window's top left when the window is made smaller or larger (CGSSetWindowShape):
// a window that loses a row keeps its top rows. Needs a window system. The window server calls are looked up at run time.
#include <ApplicationServices/ApplicationServices.h>
#include <dlfcn.h>
#include <stdio.h>
#include <unistd.h>

typedef unsigned (*MainConnection)(void);
typedef CGError (*NewRegion)(const CGRect*, CFTypeRef*);
typedef CGError (*NewWindow)(unsigned, int, float, float, CFTypeRef, unsigned*);
typedef CGError (*OrderWindow)(unsigned, unsigned, int, unsigned);
typedef CGError (*SetShape)(unsigned, unsigned, float, float, CFTypeRef);
typedef CGError (*DrawImage)(unsigned, unsigned, CGImageRef, CGPoint);
typedef CGImageRef (*CopyContents)(unsigned, unsigned);

static int failures;

static CGImageRef solid(int width, int height, float red, float green)
{
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGContextRef context = CGBitmapContextCreate(NULL, width, height, 8, 0, space,
		kCGBitmapByteOrder32Little | kCGImageAlphaPremultipliedFirst);
	CGContextSetRGBFillColor(context, red, green, 0, 1);
	CGContextFillRect(context, CGRectMake(0, 0, width, height));
	CGImageRef image = CGBitmapContextCreateImage(context);
	CGContextRelease(context);
	CGColorSpaceRelease(space);
	return image;
}

// The pixel (red, green) at a row counted from the top
static void check_row(CGImageRef image, int row, int red, int green, const char* what)
{
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	int width = CGImageGetWidth(image), height = CGImageGetHeight(image);
	CGContextRef context = CGBitmapContextCreate(NULL, width, height, 8, width * 4, space,
		kCGBitmapByteOrder32Little | kCGImageAlphaPremultipliedFirst);
	CGContextDrawImage(context, CGRectMake(0, 0, width, height), image);
	const unsigned char* pixel = (const unsigned char*) CGBitmapContextGetData(context) + row * width * 4 + 40;
	int ok = (pixel[2] > 128) == red && (pixel[1] > 128) == green;

	printf("%s %s: row %d is %02x%02x%02x\n", ok ? "ok" : "FAIL", what, row, pixel[2], pixel[1], pixel[0]);
	failures += !ok;
	CGContextRelease(context);
	CGColorSpaceRelease(space);
}

int main(void)
{
	MainConnection mainConnection = dlsym(RTLD_DEFAULT, "CGSMainConnectionID");
	NewRegion newRegion = dlsym(RTLD_DEFAULT, "CGSNewRegionWithRect");
	NewWindow newWindow = dlsym(RTLD_DEFAULT, "CGSNewWindow");
	OrderWindow orderWindow = dlsym(RTLD_DEFAULT, "CGSOrderWindow");
	SetShape setShape = dlsym(RTLD_DEFAULT, "CGSSetWindowShape");
	DrawImage drawImage = dlsym(RTLD_DEFAULT, "_CGSWindowDrawImage");
	CopyContents copyContents = dlsym(RTLD_DEFAULT, "_CGSWindowCopyContents");

	if (!mainConnection || !newRegion || !newWindow || !orderWindow || !setShape || !drawImage || !copyContents) {
		printf("FAIL: missing window server symbols\n");
		return 1;
	}
	unsigned connection = mainConnection(), window = 0;
	CGRect frame = CGRectMake(50, 50, 120, 100);
	CFTypeRef region = NULL;

	newRegion(&frame, &region);
	if (newWindow(connection, 2, 50, 50, region, &window) != kCGErrorSuccess) {
		printf("SKIP: no window system\n");
		return 77;
	}
	orderWindow(connection, window, 1, 0);
	drawImage(connection, window, solid(120, 20, 1, 0), CGPointMake(0, 0));
	drawImage(connection, window, solid(120, 80, 0, 1), CGPointMake(0, 20));

	const int heights[] = { 99, 60, 100 };
	for (int i = 0; i < 3; i++) {
		CGRect next = CGRectMake(50, 50, 120, heights[i]);
		CFTypeRef shape = NULL;

		newRegion(&next, &shape);
		setShape(connection, window, 0, 0, shape);
		// drawing elsewhere brings the contents to the window's size
		drawImage(connection, window, solid(4, 4, 0, 1), CGPointMake(100, 40));

		CGImageRef contents = copyContents(connection, window);
		if (!contents) {
			printf("SKIP: this window system keeps no contents to read\n");
			return 77;
		}
		printf("height %d, contents %zu\n", heights[i], CGImageGetHeight(contents));
		check_row(contents, 5, 1, 0, "top strip");
		check_row(contents, 30, 0, 1, "below it");
		CGImageRelease(contents);
	}
	printf("%d failures\n", failures);
	return failures != 0;
}
