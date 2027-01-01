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

#import <AppKit/AppKit.h>
#import <ApplicationServices/ApplicationServices.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/xattr.h>

static int failures;

static void report(const char *what, BOOL ok)
{
	printf("%s %s\n", ok ? "PASS" : "FAIL", what);
	failures += !ok;
}

static void put16(uint8_t *p, unsigned value)
{
	p[0] = (uint8_t) value;
	p[1] = (uint8_t) (value >> 8);
}

static void put32(uint8_t *p, uint32_t value)
{
	p[0] = (uint8_t) (value >> 24);
	p[1] = (uint8_t) (value >> 16);
	p[2] = (uint8_t) (value >> 8);
	p[3] = (uint8_t) value;
}

static NSMutableData *iconFile(void)
{
	uint8_t header[26] = {0};
	put16(header + 4, 1);
	return [NSMutableData dataWithBytes: header length: sizeof(header)];
}

// A 16-by-16 image for the large slot and an 8-by-8 image for the small slot.
static size_t image(uint8_t *p, unsigned side, BOOL color, uint8_t fill)
{
	unsigned size = side * side / 2;
	put16(p, color ? 0x8000 : 0);
	put16(p + 2, size);
	put16(p + 4, side);
	put16(p + 6, side);
	memset(p + 8, fill, size);
	memset(p + 8 + size, 0xff, size);
	// A clear upper-left quarter exposes the background.
	for (unsigned y = 0; y < side / 2; y++)
		memset(p + 8 + size + y * side / 2, 0, side / 4);
	return 8 + 2 * size;
}

static void addIcon(NSMutableData *data, const char *name, unsigned type, unsigned aux, BOOL color, uint8_t fill)
{
	uint8_t record[86 + 8 + 256 + 8 + 64] = {0};
	size_t nameLength = strlen(name);
	record[66] = (uint8_t) nameLength;
	memcpy(record + 67, name, nameLength);
	put16(record + 82, type);
	put16(record + 84, aux);
	size_t size = 86;
	size += image(record + size, 16, color, fill);
	size += image(record + size, 8, color, fill);
	put16(record, (unsigned) size);
	[data appendBytes: record length: size];
}

static void terminate(NSMutableData *data)
{
	const uint8_t end[2] = {0, 0};
	[data appendBytes: end length: sizeof(end)];
}

static NSString *file(NSString *directory, NSString *name, NSData *data, const char *type, const char *creator)
{
	NSString *path = [directory stringByAppendingPathComponent: name];
	if (![data writeToFile: path atomically: NO]) {
		report("write file fixture", NO);
		return nil;
	}
	if (type) {
		uint8_t info[32] = {0};
		memcpy(info, type, 4);
		memcpy(info + 4, creator, 4);
		if (setxattr([path fileSystemRepresentation], "com.apple.FinderInfo", info, sizeof(info), 0, 0) != 0) {
			report("write Finder information", NO);
			return nil;
		}
	}
	return path;
}

static void companion(NSString *path, uint16_t type, uint32_t aux, BOOL damaged)
{
	if (!path)
		return;
	uint8_t bytes[46] = {0};
	put32(bytes, 0x00051607);
	put32(bytes + 4, 0x00020000);
	bytes[25] = 1;
	put32(bytes + 26, 11);
	put32(bytes + 30, damaged ? 49 : 38);
	put32(bytes + 34, 8);
	bytes[39] = 0xc3;
	bytes[40] = (uint8_t) (type >> 8);
	bytes[41] = (uint8_t) type;
	put32(bytes + 42, aux);
	NSString *name = [@"._" stringByAppendingString: [path lastPathComponent]];
	file([path stringByDeletingLastPathComponent], name, [NSData dataWithBytes: bytes length: sizeof(bytes)], NULL, NULL);
}

// Sample the image as NSWorkspace clients draw it, and through Icon Services.
static void draw(NSString *path, uint8_t pixels[32 * 32 * 4], BOOL iconServices)
{
	if (!path)
		return;
	CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
	CGContextRef context = CGBitmapContextCreate(pixels, 32, 32, 8, 32 * 4, space, kCGImageAlphaPremultipliedLast);
	if (iconServices) {
		FSRef ref;
		IconRef icon = NULL;
		if (FSPathMakeRef((const UInt8 *) [path fileSystemRepresentation], &ref, NULL) == noErr &&
				GetIconRefFromFileInfo(&ref, 0, NULL, 0, NULL, kIconServicesNormalUsageFlag, &icon, NULL) == noErr) {
			CGRect bounds = CGRectMake(0, 0, 32, 32);
			PlotIconRefInContext(context, &bounds, kAlignNone, kTransformNone, NULL, kPlotIconRefNormalFlags, icon);
			ReleaseIconRef(icon);
		}
	} else {
		NSImage *icon = [[NSWorkspace sharedWorkspace] iconForFile: path];
		[NSGraphicsContext saveGraphicsState];
		[NSGraphicsContext setCurrentContext: [NSGraphicsContext graphicsContextWithGraphicsPort: context flipped: NO]];
		[icon drawInRect: NSMakeRect(0, 0, 32, 32) fromRect: NSZeroRect operation: NSCompositeSourceOver fraction: 1];
		[NSGraphicsContext restoreGraphicsState];
	}
	CGContextRelease(context);
	CGColorSpaceRelease(space);
}

static BOOL colorAt(const uint8_t *pixels, unsigned x, unsigned y, const uint8_t expected[3])
{
	const uint8_t *p = pixels + (y * 32 + x) * 4;
	return p[3] == 255 && abs(p[0] - expected[0]) < 20 &&
		abs(p[1] - expected[1]) < 20 && abs(p[2] - expected[2]) < 20;
}

static BOOL showsIcon(NSString *path, const uint8_t left[3], const uint8_t right[3])
{
	for (int direct = 0; direct < 2; direct++) {
		uint8_t pixels[32 * 32 * 4] = {0};
		draw(path, pixels, direct != 0);
		if (pixels[(4 * 32 + 4) * 4 + 3] != 0 ||
				!colorAt(pixels, 20, 20, left) || !colorAt(pixels, 21, 20, right))
			return NO;
	}
	return YES;
}

int main(int argc, char **argv)
{
	@autoreleasepool {
		[NSApplication sharedApplication];
		NSString *base = argc > 1 ? [NSString stringWithUTF8String: argv[1]] : NSTemporaryDirectory();
		NSString *template = [base stringByAppendingPathComponent: @"iigs-icon.XXXXXX"];
		char *temporary = strdup([template fileSystemRepresentation]);
		if (!temporary || !mkdtemp(temporary)) {
			free(temporary);
			report("create fixture directory", NO);
			return 1;
		}
		NSString *volume = [NSString stringWithUTF8String: temporary];
		free(temporary);
		NSString *icons = [volume stringByAppendingPathComponent: @"iCoNs"];
		NSString *documents = [volume stringByAppendingPathComponent: @"Documents"];
		NSFileManager *manager = [NSFileManager defaultManager];
		if (![manager createDirectoryAtPath: icons withIntermediateDirectories: NO attributes: nil error: NULL] ||
				![manager createDirectoryAtPath: documents withIntermediateDirectories: NO attributes: nil error: NULL]) {
			report("create Icons and Documents", NO);
		}

		NSMutableData *first = iconFile();
		addIcon(first, "*", 0, 0, NO, 0x3c);
		addIcon(first, "Gray*", 6, 0, NO, 0x33);
		addIcon(first, "*.gs", 0xb3, 0, YES, 0x55);
		addIcon(first, "*.gs", 0xb3, 0, NO, 0);
		terminate(first);
		file(icons, @"Finder.Icons,CA0000", first, NULL, NULL);

		NSMutableData *second = iconFile();
		addIcon(second, "*.gs", 0xb3, 0, NO, 0);
		addIcon(second, "Doc*Mid*.txt", 4, 0x1234, YES, 0xaa);
		const uint8_t damaged[2] = {0xff, 0xff};
		[second appendBytes: damaged length: sizeof(damaged)];
		addIcon(second, "After.txt", 4, 0x1234, NO, 0);
		terminate(second);
		companion(file(icons, @"Alpha.Icons,040000", second, NULL, NULL), 0xca, 0, NO);

		NSMutableData *third = iconFile();
		addIcon(third, "Doc*Mid*.txt", 4, 0x1234, NO, 0);
		terminate(third);
		file(icons, @"beta.Icons", third, "CA  ", "pdos");

		static const uint8_t violet[] = {128, 0, 128}, lime[] = {128, 255, 0};
		static const uint8_t black[] = {0, 0, 0}, white[] = {255, 255, 255}, gray[] = {128, 128, 128};
		const char text[4] = {'p', 4, 0x12, 0x34};
		const char otherType[4] = {'p', 6, 0x12, 0x34};
		const char otherAux[4] = {'p', 4, 0x34, 0x12};
		NSData *empty = [NSData data];

		NSString *program = file(documents, @".GS", empty, "PS16", "pdos");
		report("leading wildcard, suffixed Finder.Icons priority, mixed color and mask", showsIcon(program, violet, violet));
		NSString *document = file(documents, @"docmIDdemo.TXT", empty, text, "pdos");
		report("the sidecar-typed icon file supplies a specific match before damage", showsIcon(document, lime, lime));
		report("a different type uses the sharp black and white fallback",
			showsIcon(file(documents, @"DocMidOther.txt", empty, otherType, "pdos"), black, white));
		report("a different auxiliary type uses the fallback",
			showsIcon(file(documents, @"DocMidAux.txt", empty, otherAux, "pdos"), black, white));
		report("a different name uses the fallback",
			showsIcon(file(documents, @"DocOther.txt", empty, text, "pdos"), black, white));
		report("a record after damage is skipped",
			showsIcon(file(documents, @"After.txt", empty, text, "pdos"), black, white));

		report("alternating black and white dots are a gray area",
			showsIcon(file(documents, @"Gray.bin,060000", empty, NULL, NULL), gray, gray));

		NSString *suffixed = file(documents, @"DocSuffixMid.TXT,0412aB", empty, NULL, NULL);
		companion(suffixed, 4, 0x1234, NO);
		report("the sidecar supplies type and auxiliary type and the suffix leaves the visible name",
			showsIcon(suffixed, lime, lime));
		NSString *sidecarOnly = file(documents, @"DOCsideMID.txt", empty, NULL, NULL);
		companion(sidecarOnly, 4, 0x1234, NO);
		report("the sidecar identifies a file without a suffix or Finder information", showsIcon(sidecarOnly, lime, lime));
		NSString *suffixOnly = file(documents, @"SuFfIx.GS,b3aBcD", empty, NULL, NULL);
		report("a mixed-case suffix identifies the file and leaves its visible name", showsIcon(suffixOnly, violet, violet));
		NSString *override = file(documents, @"DocOverrideMid.txt,b30000", empty, "PSYS", "pdos");
		companion(override, 4, 0x1234, NO);
		report("the sidecar overrides the suffix and Finder information", showsIcon(override, lime, lime));
		NSString *damagedCompanion = file(documents, @"DocDamagedMid.txt,041234", empty, "PSYS", "pdos");
		companion(damagedCompanion, 0xb3, 0, YES);
		report("an out-of-bounds companion leaves the suffix ahead of Finder information",
			showsIcon(damagedCompanion, lime, lime));
		NSString *onlyDamaged = file(documents, @"Damaged.txt", empty, NULL, NULL);
		companion(onlyDamaged, 4, 0x1234, YES);
		report("a damaged companion alone supplies no type", onlyDamaged && !showsIcon(onlyDamaged, black, white));
		NSString *onlyText = file(documents, @"TextOnly.txt", empty, NULL, NULL);
		report("a text extension alone supplies no type", onlyText && !showsIcon(onlyText, black, white));
		NSString *shortSuffix = file(documents, @"NAME,B3000", empty, NULL, NULL);
		report("five digits supply no type", shortSuffix && !showsIcon(shortSuffix, black, white));
		NSString *emptyName = file(documents, @",B30000", empty, NULL, NULL);
		report("a suffix without a name supplies no type", emptyName && !showsIcon(emptyName, black, white));

		NSString *foreign = file(documents, @"Foreign.gs", empty, "PS16", "else");
		NSString *plain = file(documents, @"Plain.gs", empty, "    ", "else");
		uint8_t a[32 * 32 * 4] = {0}, b[32 * 32 * 4] = {0};
		draw(foreign, a, NO);
		draw(plain, b, NO);
		report("an unrelated creator keeps the normal icon", foreign && plain && a[(16 * 32 + 16) * 4 + 3] != 0 &&
			memcmp(a, b, sizeof(a)) == 0 && !showsIcon(foreign, violet, violet) && !showsIcon(foreign, black, white));

		if (argc == 1)
			[manager removeItemAtPath: volume error: NULL];
	}
	return failures != 0;
}
