/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

// The icons of files of the classic Mac OS, from their own resources (bundle resources and custom icons), for Icon
// Services and NSWorkspace. All icons are made up here. With a directory argument the files are left in it.

#import <AppKit/AppKit.h>
#import <ApplicationServices/ApplicationServices.h>
#include <stdio.h>
#include <string.h>
#include <sys/xattr.h>
#include <unistd.h>

static int failures;

static void report(const char* what, BOOL ok)
{
	printf("%s %s\n", ok ? "PASS" : "FAIL", what);
	failures += !ok;
}

static void add(ResType type, ResID resourceID, const void* bytes, size_t size)
{
	Handle handle = NewHandle(size);
	memcpy(*handle, bytes, size);
	AddResource(handle, type, resourceID, "\p");
}

static void put16(uint8_t* p, unsigned value)
{
	p[0] = value >> 8;
	p[1] = value;
}

// A bundle of the signature with one file reference of the type (resource 128, local ID 7) and one icon (local ID 7,
// resource 200)
static void addBundle(const char* signature, const char* type, unsigned listedReferences)
{
	uint8_t bundle[28] = {0};
	memcpy(bundle, signature, 4);
	put16(bundle + 6, 1); // two types
	memcpy(bundle + 8, "ICN#", 4);
	put16(bundle + 14, 7);
	put16(bundle + 16, 200);
	memcpy(bundle + 18, "FREF", 4);
	put16(bundle + 22, listedReferences - 1);
	put16(bundle + 24, 3);
	put16(bundle + 26, 128);
	add('BNDL', 128, bundle, sizeof(bundle));

	uint8_t reference[7] = {0};
	memcpy(reference, type, 4);
	put16(reference + 4, 7);
	add('FREF', 128, reference, sizeof(reference));
}

// An image of 32 by 32 bits, the upper half black, with a mask that shows all of it
static void addBitmap(ResID resourceID, size_t size)
{
	uint8_t icon[256];
	memset(icon, 0, sizeof(icon));
	memset(icon, 0xff, 64);
	memset(icon + 128, 0xff, 128);
	add('ICN#', resourceID, icon, size);
}

// A file with the Finder information and, if wanted, a resource fork that the block fills
static NSString* file(NSString* directory, NSString* name, const char* type, const char* creator, BOOL custom,
	void (^fill)(void))
{
	NSString* path = [directory stringByAppendingPathComponent: name];
	[[NSFileManager defaultManager] removeItemAtPath: path error: NULL];
	[[NSData data] writeToFile: path atomically: NO];

	uint8_t info[32] = {0};
	memcpy(info, type, 4);
	memcpy(info + 4, creator, 4);
	info[8] = custom ? 0x04 : 0;
	setxattr([path fileSystemRepresentation], "com.apple.FinderInfo", info, sizeof(info), 0, 0);

	if (fill) {
		FSRef ref;
		HFSUniStr255 fork;
		FSPathMakeRef((const UInt8*) [path fileSystemRepresentation], &ref, NULL);
		FSGetResourceForkName(&fork);
		FSCreateResourceFork(&ref, fork.length, fork.unicode, 0);
		ResFileRefNum refNum = FSOpenResFile(&ref, fsRdWrPerm);
		if (refNum == kResFileNotOpened) {
			printf("FAIL %s: resource fork %d\n", [name UTF8String], ResError());
			failures++;
		} else {
			fill();
			CloseResFile(refNum);
		}
	}
	return path;
}

// The pixel of an image drawn at 32 by 32, x and y from the top left
static void pixelOf(NSImage* image, int x, int y, uint8_t rgba[4])
{
	uint8_t pixels[32 * 32 * 4];
	memset(pixels, 0, sizeof(pixels));
	CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
	CGContextRef context = CGBitmapContextCreate(pixels, 32, 32, 8, 32 * 4, space, kCGImageAlphaPremultipliedLast);
	[NSGraphicsContext saveGraphicsState];
	[NSGraphicsContext setCurrentContext: [NSGraphicsContext graphicsContextWithGraphicsPort: context flipped: NO]];
	[image drawInRect: NSMakeRect(0, 0, 32, 32) fromRect: NSZeroRect operation: NSCompositeSourceOver fraction: 1];
	[NSGraphicsContext restoreGraphicsState];
	memcpy(rgba, pixels + (y * 32 + x) * 4, 4);
	CGContextRelease(context);
	CGColorSpaceRelease(space);
}

// The same through Icon Services
static void iconPixelOf(NSString* path, int x, int y, uint8_t rgba[4])
{
	uint8_t pixels[32 * 32 * 4];
	memset(pixels, 0, sizeof(pixels));
	FSRef ref;
	IconRef icon = NULL;
	SInt16 label;
	FSPathMakeRef((const UInt8*) [path fileSystemRepresentation], &ref, NULL);
	if (GetIconRefFromFileInfo(&ref, 0, NULL, 0, NULL, kIconServicesNormalUsageFlag, &icon, &label) == noErr) {
		CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
		CGContextRef context = CGBitmapContextCreate(pixels, 32, 32, 8, 32 * 4, space, kCGImageAlphaPremultipliedLast);
		CGRect rect = CGRectMake(0, 0, 32, 32);
		PlotIconRefInContext(context, &rect, kAlignNone, kTransformNone, NULL, kPlotIconRefNormalFlags, icon);
		CGContextRelease(context);
		CGColorSpaceRelease(space);
		ReleaseIconRef(icon);
	}
	memcpy(rgba, pixels + (y * 32 + x) * 4, 4);
}

static BOOL black(const uint8_t* p)
{
	return p[3] == 255 && p[0] < 40 && p[1] < 40 && p[2] < 40;
}

static BOOL white(const uint8_t* p)
{
	return p[3] == 255 && p[0] > 215 && p[1] > 215 && p[2] > 215;
}

// Whether both ways show the made-up bitmap: black above, white below
static BOOL showsBitmap(NSString* path)
{
	uint8_t a[4], b[4], c[4], d[4];
	NSImage* image = [[NSWorkspace sharedWorkspace] iconForFile: path];
	pixelOf(image, 2, 2, a);
	pixelOf(image, 2, 30, b);
	iconPixelOf(path, 2, 2, c);
	iconPixelOf(path, 2, 30, d);
	return black(a) && white(b) && black(c) && white(d);
}

int main(int argc, char** argv)
{
	@autoreleasepool {
		char temporary[] = "/tmp/classic-icon.XXXXXX";
		NSString* directory = argc > 1 ? [NSString stringWithUTF8String: argv[1]] :
			[NSString stringWithUTF8String: mkdtemp(temporary)];
		[NSApplication sharedApplication];

		NSString* application = file(directory, @"Application", "APPL", "dltc", NO, ^{
			addBundle("dltc", "APPL", 1);
			addBitmap(200, 256);
		});
		report("an application shows the icon of its bundle", showsBitmap(application));

		NSString* accessory = file(directory, @"Accessory", "dfil", "dlta", NO, ^{
			addBundle("dlta", "dfil", 1);
			addBitmap(200, 256);
		});
		report("a desk accessory shows the icon of its bundle", showsBitmap(accessory));

		NSString* unmasked = file(directory, @"No mask", "APPL", "dltm", NO, ^{
			addBundle("dltm", "APPL", 1);
			addBitmap(200, 128);
		});
		report("an icon without a mask is opaque", showsBitmap(unmasked));

		NSString* custom = file(directory, @"Custom", "TEXT", "dltx", YES, ^{
			addBitmap(-16455, 256);
		});
		report("a custom icon of the classic kind is shown", showsBitmap(custom));

		NSString* color = file(directory, @"Color", "APPL", "dlto", NO, ^{
			addBundle("dlto", "APPL", 1);
			addBitmap(200, 256);
			uint8_t pixels[1024];
			memset(pixels, 216, sizeof(pixels));
			add('icl8', 200, pixels, sizeof(pixels));
		});
		uint8_t red[4];
		pixelOf([[NSWorkspace sharedWorkspace] iconForFile: color], 16, 16, red);
		report("the 8-bit icon is used", red[3] == 255 && red[0] > 150 && red[1] < 60 && red[2] < 60);

		// None of these has an icon, and none may crash
		NSString* plain = file(directory, @"Plain", "APPL", "dltp", NO, nil);
		report("an application without resources has no icon of its own", !showsBitmap(plain));
		NSString* foreign = file(directory, @"Foreign bundle", "APPL", "dltf", NO, ^{
			addBundle("else", "APPL", 1);
			addBitmap(200, 256);
		});
		report("a bundle of another signature is not used", !showsBitmap(foreign));
		NSString* overrun = file(directory, @"Long list", "APPL", "dltl", NO, ^{
			addBundle("dltl", "APPL", 60000);
			addBitmap(200, 256);
		});
		report("a bundle with a list beyond its end is not used", !showsBitmap(overrun));
		NSString* truncated = file(directory, @"Short bundle", "APPL", "dlts", NO, ^{
			add('BNDL', 128, "dlts\0\0\0\x05", 8);
			addBitmap(200, 256);
		});
		report("a bundle that ends after its counts is not used", !showsBitmap(truncated));
		NSString* small = file(directory, @"Short icon", "APPL", "dlti", NO, ^{
			addBundle("dlti", "APPL", 1);
			addBitmap(200, 100);
		});
		report("an icon that is too short is not used", !showsBitmap(small));
		NSString* missing = file(directory, @"Missing icon", "APPL", "dltg", NO, ^{
			addBundle("dltg", "APPL", 1);
		});
		report("a bundle that names a missing icon is not used", !showsBitmap(missing));

		if (argc <= 1)
			[[NSFileManager defaultManager] removeItemAtPath: directory error: NULL];
		printf(failures ? "FAIL: %d\n" : "PASS: all\n", failures);
		return failures != 0;
	}
}
