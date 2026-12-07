/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Darling is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Darling.  If not, see <http://www.gnu.org/licenses/>.
 */

// An i386 program that reads a small movie with AVFoundation: the in-process i386 bridge's path through libavformat
// (with the asset's own I/O callbacks), libavcodec and VideoToolbox.
//
// The movie has a 64x64 video track of one colour and an AAC audio track, one second long. The asset must report both
// tracks and the duration, and AVAssetImageGenerator's image of the middle must have the colour.
//
// Make the movie with the host's ffmpeg:
//   ffmpeg -f lavfi -i color=c=0x00ff00:s=64x64:d=1:r=25 -f lavfi -i sine=frequency=440:duration=1 \
//       -c:v libx264 -pix_fmt yuv420p -c:a aac -shortest clip.mp4
// Build (host clang and ld64, Darling's SDK, linking the installed libraries by path; AVFoundation is loaded with
// dlopen and called through objc_msgSend):
//   clang -target i386-apple-macos10.13 -isysroot $SDK -Wall -o avasset32 i386_avasset.c .../libobjc.A.dylib \
//       .../CoreGraphics .../CoreMedia .../Foundation .../CoreFoundation .../libSystem.B.dylib
// Run:
//   darling shell /Volumes/SystemRoot/path/to/avasset32 /Volumes/SystemRoot/path/to/clip.mp4 00ff00
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct objc_object* id;
typedef struct objc_selector* SEL;
typedef struct objc_class* Class;
typedef signed char BOOL;
typedef int64_t CMTimeValue;
typedef int32_t CMTimeScale;
typedef struct { CMTimeValue value; CMTimeScale timescale; uint32_t flags; int64_t epoch; } CMTime;
#ifdef __LP64__
typedef double CGFloat_;
#else
typedef float CGFloat_;
#endif
typedef struct { CGFloat_ x, y, width, height; } RectT; // CGRect
typedef struct CGImage* CGImageRef;
typedef struct CGContext* CGContextRef;
typedef struct CGColorSpace* CGColorSpaceRef;

extern Class objc_getClass(const char*);
extern SEL sel_registerName(const char*);
extern void objc_msgSend(void);
extern void objc_msgSend_stret(void);
extern CMTime CMTimeMake(int64_t value, int32_t timescale);
extern double CMTimeGetSeconds(CMTime time);
extern size_t CGImageGetWidth(CGImageRef);
extern size_t CGImageGetHeight(CGImageRef);
extern void CGImageRelease(CGImageRef);
extern CGColorSpaceRef CGColorSpaceCreateDeviceRGB(void);
extern void CGColorSpaceRelease(CGColorSpaceRef);
extern CGContextRef CGBitmapContextCreate(void*, size_t, size_t, size_t, size_t, CGColorSpaceRef, uint32_t);
extern void CGContextDrawImage(CGContextRef, RectT, CGImageRef);
extern void CGContextRelease(CGContextRef);

#define SEND(type, obj, name, ...) ((type)objc_msgSend)((id)(obj), sel_registerName(name), ##__VA_ARGS__)
#define kCGImageAlphaPremultipliedLast 1u

static int g_failed;

static void expect(int ok, const char* what)
{
	printf("%s: %s\n", ok ? "ok" : "FAIL", what);
	if (!ok)
		g_failed = 1;
}

static id nsstring(const char* s)
{
	return SEND(id (*)(id, SEL, const char*), objc_getClass("NSString"), "stringWithUTF8String:", s);
}

int main(int argc, char** argv)
{
	if (argc != 3) {
		fprintf(stderr, "usage: %s <movie> <rrggbb>\n", argv[0]);
		return 2;
	}
	setvbuf(stdout, NULL, _IONBF, 0);
	if (dlopen("/System/Library/Frameworks/AVFoundation.framework/AVFoundation", RTLD_NOW) == NULL) {
		printf("FAIL: dlopen: %s\n", dlerror());
		return 1;
	}
	const unsigned rgb = (unsigned)strtoul(argv[2], NULL, 16);
	id pool = SEND(id (*)(id, SEL), SEND(id (*)(id, SEL), objc_getClass("NSAutoreleasePool"), "alloc"), "init");

	id url = SEND(id (*)(id, SEL, id), objc_getClass("NSURL"), "fileURLWithPath:", nsstring(argv[1]));
	id asset = SEND(id (*)(id, SEL, id, id), objc_getClass("AVURLAsset"), "URLAssetWithURL:options:", url, (id)NULL);
	expect(asset != NULL, "an asset");
	if (asset == NULL)
		return 1;

	// a struct return the compiler makes through the hidden pointer, which the callee pops on i386
	const CMTime duration = ((CMTime (*)(id, SEL))objc_msgSend_stret)(asset, sel_registerName("duration"));
	const double seconds = CMTimeGetSeconds(duration);
	printf("duration %.3f s\n", seconds);
	expect(seconds > 0.9 && seconds < 1.2, "its duration");

	id video = SEND(id (*)(id, SEL, id), asset, "tracksWithMediaType:", nsstring("vide"));
	id audio = SEND(id (*)(id, SEL, id), asset, "tracksWithMediaType:", nsstring("soun"));
	const unsigned nv = (unsigned)SEND(unsigned long (*)(id, SEL), video, "count");
	const unsigned na = (unsigned)SEND(unsigned long (*)(id, SEL), audio, "count");
	printf("tracks: %u video, %u audio\n", nv, na);
	expect(nv == 1 && na == 1, "a video and an audio track");

	id generator = SEND(id (*)(id, SEL, id), objc_getClass("AVAssetImageGenerator"), "assetImageGeneratorWithAsset:",
		asset);
	expect(generator != NULL, "an image generator");
	CMTime actual;
	id error = NULL;
	CGImageRef image = generator ? SEND(CGImageRef (*)(id, SEL, CMTime, CMTime*, id*), generator,
		"copyCGImageAtTime:actualTime:error:", CMTimeMake(1, 2), &actual, &error) : NULL;
	expect(image != NULL, "an image of the middle");
	if (image != NULL) {
		const size_t w = CGImageGetWidth(image), h = CGImageGetHeight(image);
		uint8_t pixels[64 * 64 * 4];
		memset(pixels, 0, sizeof(pixels));
		CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
		CGContextRef ctx = CGBitmapContextCreate(pixels, 64, 64, 8, 64 * 4, space, kCGImageAlphaPremultipliedLast);
		CGContextDrawImage(ctx, (RectT){ 0, 0, 64, 64 }, image);
		CGContextRelease(ctx);
		CGColorSpaceRelease(space);
		const uint8_t* p = pixels + (32 * 64 + 32) * 4;
		printf("image %zux%zu at %.3f s, centre %02x%02x%02x\n", w, h, CMTimeGetSeconds(actual), p[0], p[1], p[2]);
		int ok = w == 64 && h == 64;
		const uint8_t want[3] = { rgb >> 16, rgb >> 8, rgb };
		for (int c = 0; c < 3; c++)
			ok &= abs((int)p[c] - (int)want[c]) <= 24;
		expect(ok, "its size and colour");
		CGImageRelease(image);
	}
	SEND(void (*)(id, SEL), pool, "drain");
	printf("%s\n", g_failed ? "FAIL" : "PASS");
	return g_failed;
}
