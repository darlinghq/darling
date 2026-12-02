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

// Drawing and conversion of IconRefs (Icon Services). The IconRef objects, their reference counts and the registry
// live in LaunchServices; this layer asks it for the content of an icon (icns data, a standard icon type or two icons
// to compose) and turns that into pixels: it decodes the icns elements (the legacy 1, 4 and 8-bit icons with their
// masks, the 32-bit RLE icons, the ARGB icons and the PNG and JPEG 2000 ones), draws the built-in artwork of standard
// icons, plots into a CGContext, and converts an icon back to an icon family.
//
// Behaviour follows the documented contract and the black-box observations on macOS 10.14.4 that the QUIRK comments
// name (probes: vd-upstream/mac-probes/rl1207-host6/ir*.c).

#include <HIServices/Icons.h>
#include <LaunchServices/IconsCorePriv.h>
#include <CoreServices/CoreServices.h>
#include <CoreGraphics/CoreGraphics.h>
#include <ImageIO/ImageIO.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>

// ------------------------------------------------------------------------------------------------- icns elements

struct Element {
	OSType type;
	const uint8_t *data; // after the 8-byte element header
	uint32_t size;
};

static uint32_t be32(const uint8_t *p)
{
	return ((uint32_t) p[0] << 24) | ((uint32_t) p[1] << 16) | ((uint32_t) p[2] << 8) | p[3];
}

static OSType fcc(const char *s)
{
	return ((OSType) (uint8_t) s[0] << 24) | ((OSType) (uint8_t) s[1] << 16) | ((OSType) (uint8_t) s[2] << 8) | (uint8_t) s[3];
}

// The elements of icns data (header already validated by LaunchServices); returns how many fit in max
static int parseFamily(const uint8_t *d, size_t len, struct Element *out, int max)
{
	int n = 0;
	size_t off = 8;
	while (off + 8 <= len && n < max) {
		uint32_t size = be32(d + off + 4);
		if (size < 8 || off + size > len)
			break;
		out[n].type = fcc((const char *) d + off);
		out[n].data = d + off + 8;
		out[n].size = size - 8;
		n++;
		off += size;
	}
	return n;
}

static const struct Element *findElement(const struct Element *e, int n, const char *type)
{
	OSType t = fcc(type);
	for (int i = 0; i < n; i++)
		if (e[i].type == t)
			return &e[i];
	return NULL;
}

// ------------------------------------------------------------------------------------------------- decoding

// A decoded image: premultiplied BGRA bytes would be needed by CG; keep straight ARGB bytes here
struct Pixels {
	int w, h;
	uint8_t *argb; // w * h * 4: A, R, G, B
};

static void freePixels(struct Pixels *p)
{
	free(p->argb);
	p->argb = NULL;
}

// The standard 8-bit system palette, by index
static void palette8(int i, uint8_t *r, uint8_t *g, uint8_t *b)
{
	if (i < 215) {
		static const uint8_t level[6] = { 0xff, 0xcc, 0x99, 0x66, 0x33, 0x00 };
		*r = level[i / 36];
		*g = level[(i / 6) % 6];
		*b = level[i % 6];
	} else if (i == 255) {
		*r = *g = *b = 0;
	} else {
		static const uint8_t ramp[10] = { 0xee, 0xdd, 0xbb, 0xaa, 0x88, 0x77, 0x55, 0x44, 0x22, 0x11 };
		int k = i - 215, v = ramp[k % 10];
		*r = (k / 10 == 0) ? v : 0;
		*g = (k / 10 == 1) ? v : 0;
		*b = (k / 10 == 2) ? v : 0;
		if (k / 10 == 3)
			*r = *g = *b = v;
	}
}

static void palette4(int i, uint8_t *r, uint8_t *g, uint8_t *b)
{
	static const uint8_t t[16][3] = {
		{ 0xff, 0xff, 0xff }, { 0xfc, 0xf3, 0x05 }, { 0xff, 0x64, 0x02 }, { 0xdd, 0x08, 0x06 }, { 0xf2, 0x08, 0x84 }, { 0x46, 0x00, 0xa5 },
		{ 0x00, 0x00, 0xd4 }, { 0x02, 0xab, 0xea }, { 0x1f, 0xb7, 0x14 }, { 0x00, 0x64, 0x11 }, { 0x56, 0x2c, 0x05 }, { 0x90, 0x71, 0x3a },
		{ 0xc0, 0xc0, 0xc0 }, { 0x80, 0x80, 0x80 }, { 0x40, 0x40, 0x40 }, { 0x00, 0x00, 0x00 }
	};
	*r = t[i & 15][0];
	*g = t[i & 15][1];
	*b = t[i & 15][2];
}

// Decodes the run-length coding of the 32-bit icon colors and of the ARGB icons: one plane of n bytes
static const uint8_t *unpackPlane(const uint8_t *s, const uint8_t *end, uint8_t *plane, int n, int stride)
{
	int at = 0;
	while (at < n && s < end) {
		uint8_t c = *s++;
		if (c < 128) {
			int count = c + 1;
			for (int i = 0; i < count && at < n && s < end; i++)
				plane[(at++) * stride] = *s++;
		} else {
			int count = c - 125;
			if (s >= end)
				break;
			uint8_t v = *s++;
			for (int i = 0; i < count && at < n; i++)
				plane[(at++) * stride] = v;
		}
	}
	return s;
}

static int allocPixels(struct Pixels *p, int w, int h)
{
	p->w = w;
	p->h = h;
	p->argb = (uint8_t *) calloc((size_t) w * h, 4);
	return p->argb != NULL;
}

// 1, 4 or 8 bits per pixel of data, with an optional 1-bit mask (the second half of an ICN#-style element) or 8-bit mask
static int decodeIndexed(const struct Element *img, int bits, int w, int h, const struct Element *mask1, const struct Element *mask8, struct Pixels *out)
{
	size_t dataBytes = (size_t) w * h * bits / 8;
	if (img->size < dataBytes || !allocPixels(out, w, h))
		return 0;
	size_t maskRow = ((size_t) w + 7) / 8;
	for (int y = 0; y < h; y++) {
		for (int x = 0; x < w; x++) {
			uint8_t r, g, b;
			size_t idx = (size_t) y * w + x;
			if (bits == 8) {
				palette8(img->data[idx], &r, &g, &b);
			} else if (bits == 4) {
				palette4((img->data[idx / 2] >> ((idx & 1) ? 0 : 4)) & 15, &r, &g, &b);
			} else {
				int on = (img->data[y * maskRow + x / 8] >> (7 - x % 8)) & 1;
				r = g = b = on ? 0 : 0xff;
			}
			int a = 255;
			if (mask8 && mask8->size >= (size_t) w * h)
				a = mask8->data[idx];
			else if (mask1 && mask1->size >= (size_t) maskRow * h)
				a = ((mask1->data[y * maskRow + x / 8] >> (7 - x % 8)) & 1) ? 255 : 0;
			uint8_t *p = out->argb + idx * 4;
			p[0] = (uint8_t) a;
			p[1] = r;
			p[2] = g;
			p[3] = b;
		}
	}
	return 1;
}

// 32-bit RGB planes (run-length coded) and an 8-bit mask
static int decodeRGB32(const struct Element *img, int w, int h, const struct Element *mask8, struct Pixels *out)
{
	if (!allocPixels(out, w, h))
		return 0;
	const uint8_t *s = img->data, *end = img->data + img->size;
	if (img->size >= 4 && w >= 128 && memcmp(s, "\0\0\0\0", 4) == 0)
		s += 4;
	int n = w * h;
	for (int c = 1; c <= 3; c++)
		s = unpackPlane(s, end, out->argb + c, n, 4);
	for (int i = 0; i < n; i++)
		out->argb[i * 4] = (mask8 && mask8->size >= (size_t) n) ? mask8->data[i] : 255;
	return 1;
}

static int decodeARGB(const struct Element *img, int w, int h, struct Pixels *out)
{
	if (img->size < 4 || memcmp(img->data, "ARGB", 4) != 0 || !allocPixels(out, w, h))
		return 0;
	const uint8_t *s = img->data + 4, *end = img->data + img->size;
	for (int c = 0; c < 4; c++)
		s = unpackPlane(s, end, out->argb + c, w * h, 4);
	return 1;
}

static CGImageRef imageOfPixels(const struct Pixels *p)
{
	// premultiplied, alpha first
	size_t n = (size_t) p->w * p->h;
	uint8_t *buf = (uint8_t *) malloc(n * 4);
	if (!buf)
		return NULL;
	for (size_t i = 0; i < n; i++) {
		const uint8_t *s = p->argb + i * 4;
		uint8_t *d = buf + i * 4;
		d[0] = s[0];
		d[1] = (uint8_t) ((s[1] * s[0] + 127) / 255);
		d[2] = (uint8_t) ((s[2] * s[0] + 127) / 255);
		d[3] = (uint8_t) ((s[3] * s[0] + 127) / 255);
	}
	CFDataRef data = CFDataCreateWithBytesNoCopy(NULL, buf, (CFIndex) (n * 4), kCFAllocatorMalloc);
	CGDataProviderRef prov = CGDataProviderCreateWithCFData(data);
	CGColorSpaceRef cs = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
	CGImageRef img = CGImageCreate((size_t) p->w, (size_t) p->h, 8, 32, (size_t) p->w * 4, cs, kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Big, prov, NULL, false, kCGRenderingIntentDefault);
	CGColorSpaceRelease(cs);
	CGDataProviderRelease(prov);
	CFRelease(data);
	return img;
}

// A candidate image of a family: element types and their size in pixels
struct Candidate {
	int px;
	int quality; // higher is preferred among equal sizes
	const char *dataType, *maskType, *mask8Type;
	int bits; // 1, 4, 8, 32 (RLE RGB), 33 (ARGB), 34 (PNG or JPEG 2000)
	OSType elementType;
};

static const struct Candidate kCandidates[] = {
	{ 16, 5, "icp4", NULL, NULL, 34 }, { 32, 5, "icp5", NULL, NULL, 34 }, { 64, 5, "icp6", NULL, NULL, 34 }, { 128, 5, "ic07", NULL, NULL, 34 },
	{ 256, 5, "ic08", NULL, NULL, 34 }, { 512, 5, "ic09", NULL, NULL, 34 }, { 1024, 5, "ic10", NULL, NULL, 34 }, { 32, 5, "ic11", NULL, NULL, 34 },
	{ 64, 5, "ic12", NULL, NULL, 34 }, { 256, 5, "ic13", NULL, NULL, 34 }, { 512, 5, "ic14", NULL, NULL, 34 },
	{ 16, 4, "ic04", NULL, NULL, 33 }, { 32, 4, "ic05", NULL, NULL, 33 },
	{ 16, 3, "is32", NULL, "s8mk", 32 }, { 32, 3, "il32", NULL, "l8mk", 32 }, { 48, 3, "ih32", NULL, "h8mk", 32 }, { 128, 3, "it32", NULL, "t8mk", 32 },
	{ 16, 2, "ics8", "ics#", NULL, 8 }, { 32, 2, "icl8", "ICN#", NULL, 8 }, { 48, 2, "ich8", "ich#", NULL, 8 }, { 12, 2, "icm8", "icm#", NULL, 8 },
	{ 16, 1, "ics4", "ics#", NULL, 4 }, { 32, 1, "icl4", "ICN#", NULL, 4 }, { 48, 1, "ich4", "ich#", NULL, 4 }, { 12, 1, "icm4", "icm#", NULL, 4 },
	{ 16, 0, "ics#", "ics#", NULL, 1 }, { 32, 0, "ICN#", "ICN#", NULL, 1 }, { 48, 0, "ich#", "ich#", NULL, 1 }, { 12, 0, "icm#", "icm#", NULL, 1 },
};

// The image of a family for a target size: the smallest that is big enough (the largest when none is), best quality
// first. *nativePx is the pixel size of the element that was used. NULL when the family has no usable image.
static CGImageRef familyImage(const uint8_t *fam, size_t len, int wantPx, int *nativePx)
{
	struct Element el[64];
	int n = parseFamily(fam, len, el, 64);
	const struct Candidate *best = NULL;
	for (size_t i = 0; i < sizeof(kCandidates) / sizeof(kCandidates[0]); i++) {
		const struct Candidate *c = &kCandidates[i];
		const struct Element *e = findElement(el, n, c->dataType);
		if (!e)
			continue;
		if (c->bits == 1 && e->size < (size_t) c->px * c->px / 8)
			continue;
		if (!best) {
			best = c;
			continue;
		}
		int bigEnough = c->px >= wantPx, bestBig = best->px >= wantPx;
		int better;
		if (bigEnough != bestBig)
			better = bigEnough;
		else if (c->px != best->px)
			better = bigEnough ? c->px < best->px : c->px > best->px;
		else
			better = c->quality > best->quality;
		if (better)
			best = c;
	}
	// PNG/JPEG 2000 icons have a size of their own, found when decoding
	if (!best)
		return NULL;
	const struct Element *img = findElement(el, n, best->dataType);
	struct Pixels px = { 0, 0, NULL };
	CGImageRef out = NULL;
	if (best->bits == 34) {
		CFDataRef d = CFDataCreate(NULL, img->data, (CFIndex) img->size);
		CGImageSourceRef src = d ? CGImageSourceCreateWithData(d, NULL) : NULL;
		if (src && CGImageSourceGetCount(src) > 0)
			out = CGImageSourceCreateImageAtIndex(src, 0, NULL);
		if (src)
			CFRelease(src);
		if (d)
			CFRelease(d);
		if (out && nativePx)
			*nativePx = (int) CGImageGetWidth(out);
		return out;
	}
	int ok;
	const struct Element *m1 = best->maskType ? findElement(el, n, best->maskType) : NULL;
	// 1-bit icons hold the image and then the mask in the one element; the other depths take the mask from the 1-bit one
	if (best->bits == 1)
		ok = 0;
	else
		ok = 0;
	(void) ok;
	if (best->bits == 1) {
		size_t half = (size_t) best->px * best->px / 8;
		struct Element image = { img->type, img->data, (uint32_t) half };
		struct Element mask = { img->type, img->data + half, img->size >= 2 * half ? (uint32_t) half : 0 };
		ok = decodeIndexed(&image, 1, best->px, best->px, mask.size ? &mask : NULL, NULL, &px);
	} else if (best->bits == 4 || best->bits == 8) {
		struct Element mask = { 0, NULL, 0 };
		if (m1 && m1->size >= (size_t) best->px * best->px / 8 * 2) {
			size_t half = (size_t) best->px * best->px / 8;
			mask.data = m1->data + half;
			mask.size = (uint32_t) half;
		}
		ok = decodeIndexed(img, best->bits, best->px, best->px, mask.size ? &mask : NULL, NULL, &px);
	} else if (best->bits == 32) {
		const struct Element *m8 = best->mask8Type ? findElement(el, n, best->mask8Type) : NULL;
		ok = decodeRGB32(img, best->px, best->px, m8, &px);
	} else {
		ok = decodeARGB(img, best->px, best->px, &px);
	}
	if (ok) {
		out = imageOfPixels(&px);
		if (nativePx)
			*nativePx = best->px;
	}
	freePixels(&px);
	return out;
}

// Whether the family has any image of the size class: px is 32, 16 or 48 (legacy) ; only32 asks for 32-bit-capable elements
static int familyHas(const uint8_t *fam, size_t len, int px, int only32)
{
	struct Element el[64];
	int n = parseFamily(fam, len, el, 64);
	for (size_t i = 0; i < sizeof(kCandidates) / sizeof(kCandidates[0]); i++) {
		const struct Candidate *c = &kCandidates[i];
		if (c->px != px || !findElement(el, n, c->dataType))
			continue;
		if (only32 && c->bits < 32)
			continue;
		return 1;
	}
	return 0;
}

// ------------------------------------------------------------------------------------------------- standard artwork

enum Artwork { kArtDocument, kArtFolder, kArtApplication, kArtDisk, kArtTrash };

static enum Artwork artworkOf(OSType type)
{
	static const char *const disks[] = { "hdsk", "flpy", "cddr", "rmov", "idsk", "udsk", "ramd", "srvr", "root", "worm", "pcmc", "gnet", "isrv", "afps", "ftps", "htps", NULL };
	static const char *const apps[] = { "APPL", "APPC", "APPD", "sdev", "thng", "FNDR", NULL };
	static const char *const trash[] = { "trsh", "ftrh", NULL };
	static const char *const folders[] = { "fldr", "dbox", "mntd", "ofld", "ownd", "prvf", "shfl", "ufld", "wfld", "appr", "amnu", "apps", "asup", "prof", "cmnu", "ctrD", "ctrl",
		"docs", "extD", "extn", "favs", "font", "issf", "pubf", "ppdf", "prnt", "rapp", "rdoc", "rsrv", "shdD", "shdf", "spki", "strD", "strt", "macD", "macs", "fvoc", "desk",
		"papp", "psys", "nfld", NULL };
	for (int i = 0; disks[i]; i++)
		if (type == fcc(disks[i]))
			return kArtDisk;
	for (int i = 0; apps[i]; i++)
		if (type == fcc(apps[i]))
			return kArtApplication;
	for (int i = 0; trash[i]; i++)
		if (type == fcc(trash[i]))
			return kArtTrash;
	for (int i = 0; folders[i]; i++)
		if (type == fcc(folders[i]))
			return kArtFolder;
	if (type == 0xC4686C70 || type == 0x616578C4 || type == 0x617374C4 || type == 0x736476C4 || type == 0x696E74C4 || type == 0xC46E6574 || type == 0xC46C6F63 || type == 0x6D6F72C4
		|| type == 0x707266C4 || type == 0xC4707264 || type == 0xC4736372 || type == 0xC46C6962 || type == 0x736372C4 || type == 0xC4746578 || type == 0x757372C4 || type == 0x757469C4)
		return kArtFolder;
	return kArtDocument;
}

static void roundedRect(CGContextRef c, CGRect r, CGFloat radius)
{
	CGContextBeginPath(c);
	CGContextMoveToPoint(c, r.origin.x + radius, r.origin.y);
	CGContextAddArcToPoint(c, r.origin.x + r.size.width, r.origin.y, r.origin.x + r.size.width, r.origin.y + r.size.height, radius);
	CGContextAddArcToPoint(c, r.origin.x + r.size.width, r.origin.y + r.size.height, r.origin.x, r.origin.y + r.size.height, radius);
	CGContextAddArcToPoint(c, r.origin.x, r.origin.y + r.size.height, r.origin.x, r.origin.y, radius);
	CGContextAddArcToPoint(c, r.origin.x, r.origin.y, r.origin.x + r.size.width, r.origin.y, radius);
	CGContextClosePath(c);
}

// Draws the built-in artwork of a standard icon type into the unit square (0,0)-(1,1) of the context
static void drawStandard(CGContextRef c, OSType type)
{
	CGContextSaveGState(c);
	CGContextSetLineWidth(c, 0.02);
	switch (artworkOf(type)) {
	case kArtFolder:
		CGContextSetRGBFillColor(c, 0.45, 0.65, 0.90, 1);
		roundedRect(c, CGRectMake(0.06, 0.62, 0.40, 0.22), 0.04);
		CGContextFillPath(c);
		CGContextSetRGBFillColor(c, 0.35, 0.58, 0.88, 1);
		roundedRect(c, CGRectMake(0.04, 0.16, 0.92, 0.62), 0.05);
		CGContextFillPath(c);
		CGContextSetRGBStrokeColor(c, 0.20, 0.38, 0.65, 1);
		roundedRect(c, CGRectMake(0.04, 0.16, 0.92, 0.62), 0.05);
		CGContextStrokePath(c);
		break;
	case kArtApplication:
		CGContextSetRGBFillColor(c, 0.85, 0.87, 0.92, 1);
		roundedRect(c, CGRectMake(0.08, 0.08, 0.84, 0.84), 0.16);
		CGContextFillPath(c);
		CGContextSetRGBFillColor(c, 0.25, 0.45, 0.85, 1);
		roundedRect(c, CGRectMake(0.24, 0.24, 0.52, 0.52), 0.08);
		CGContextFillPath(c);
		CGContextSetRGBStrokeColor(c, 0.45, 0.48, 0.55, 1);
		roundedRect(c, CGRectMake(0.08, 0.08, 0.84, 0.84), 0.16);
		CGContextStrokePath(c);
		break;
	case kArtDisk:
		CGContextSetRGBFillColor(c, 0.80, 0.82, 0.85, 1);
		roundedRect(c, CGRectMake(0.04, 0.22, 0.92, 0.56), 0.06);
		CGContextFillPath(c);
		CGContextSetRGBFillColor(c, 0.30, 0.78, 0.35, 1);
		CGContextFillEllipseInRect(c, CGRectMake(0.78, 0.32, 0.08, 0.08));
		CGContextSetRGBStrokeColor(c, 0.40, 0.42, 0.46, 1);
		roundedRect(c, CGRectMake(0.04, 0.22, 0.92, 0.56), 0.06);
		CGContextStrokePath(c);
		break;
	case kArtTrash:
		CGContextSetRGBFillColor(c, 0.75, 0.78, 0.82, 1);
		roundedRect(c, CGRectMake(0.22, 0.08, 0.56, 0.66), 0.06);
		CGContextFillPath(c);
		CGContextSetRGBFillColor(c, 0.60, 0.63, 0.68, 1);
		CGContextFillRect(c, CGRectMake(0.16, 0.74, 0.68, 0.08));
		CGContextSetRGBStrokeColor(c, 0.40, 0.42, 0.46, 1);
		roundedRect(c, CGRectMake(0.22, 0.08, 0.56, 0.66), 0.06);
		CGContextStrokePath(c);
		break;
	default:
		CGContextSetRGBFillColor(c, 1, 1, 1, 1);
		CGContextBeginPath(c);
		CGContextMoveToPoint(c, 0.16, 0.04);
		CGContextAddLineToPoint(c, 0.84, 0.04);
		CGContextAddLineToPoint(c, 0.84, 0.70);
		CGContextAddLineToPoint(c, 0.64, 0.96);
		CGContextAddLineToPoint(c, 0.16, 0.96);
		CGContextClosePath(c);
		CGContextFillPath(c);
		CGContextSetRGBStrokeColor(c, 0.45, 0.47, 0.52, 1);
		CGContextBeginPath(c);
		CGContextMoveToPoint(c, 0.16, 0.04);
		CGContextAddLineToPoint(c, 0.84, 0.04);
		CGContextAddLineToPoint(c, 0.84, 0.70);
		CGContextAddLineToPoint(c, 0.64, 0.96);
		CGContextAddLineToPoint(c, 0.16, 0.96);
		CGContextClosePath(c);
		CGContextStrokePath(c);
		CGContextSetRGBFillColor(c, 0.80, 0.82, 0.86, 1);
		CGContextBeginPath(c);
		CGContextMoveToPoint(c, 0.64, 0.96);
		CGContextAddLineToPoint(c, 0.64, 0.70);
		CGContextAddLineToPoint(c, 0.84, 0.70);
		CGContextClosePath(c);
		CGContextFillPath(c);
		break;
	}
	CGContextRestoreGState(c);
}

// ------------------------------------------------------------------------------------------------- rendering

// The icon (after overrides) drawn into the rectangle of a context: standard artwork, family data, or two icons composed
static void drawIconInto(CGContextRef c, CGRect r, IconRef icon, int depth, int *drewImage)
{
	CFDataRef family = NULL;
	OSType standard = 0;
	IconRef bg = NULL, fg = NULL;
	if (depth > 8)
		return;
	_LSIconRefCopyContent(icon, &family, &standard, &bg, &fg);
	if (bg && fg) {
		drawIconInto(c, r, bg, depth + 1, drewImage);
		drawIconInto(c, r, fg, depth + 1, drewImage);
	} else if (family) {
		CGAffineTransform t = CGContextGetCTM(c);
		CGFloat scale = sqrt(fabs(t.a * t.d - t.b * t.c));
		int wantPx = (int) (fmax(r.size.width, r.size.height) * (scale > 0 ? scale : 1) + 0.5);
		CGImageRef img = familyImage(CFDataGetBytePtr(family), (size_t) CFDataGetLength(family), wantPx, NULL);
		if (img) {
			CGContextSetInterpolationQuality(c, kCGInterpolationHigh);
			CGContextDrawImage(c, r, img);
			CGImageRelease(img);
			if (drewImage)
				*drewImage = 1;
		}
		CFRelease(family);
	} else {
		CGContextSaveGState(c);
		CGContextTranslateCTM(c, r.origin.x, r.origin.y);
		CGContextScaleCTM(c, r.size.width, r.size.height);
		drawStandard(c, standard);
		CGContextRestoreGState(c);
		if (drewImage)
			*drewImage = 1;
	}
}

// The color change of the transforms, on premultiplied pixels (blue, green, red, alpha bytes at the offsets given)
static void transformPixels(uint8_t *p, size_t n, int transform, int aOff, int rOff)
{
	int kind = transform & 0xff, selected = transform & 0x4000;
	for (size_t i = 0; i < n; i++, p += 4) {
		int a = p[aOff];
		if (!a)
			continue;
		for (int k = 0; k < 3; k++) {
			uint8_t *ch = p + rOff + k;
			int v = *ch;
			if (kind == kTransformDisabled || kind == kTransformOffline)
				v = (v + a) / 2; // a lighter version: halfway to white
			else if (kind == kTransformOpen)
				v = v * 3 / 4; // darker
			if (selected) {
				static const int tint[3] = { 170, 200, 245 };
				v = v * tint[k] / 255; // the highlight color multiplied in
			}
			*ch = (uint8_t) v;
		}
	}
}

// Renders the icon into a w by h bitmap of premultiplied ARGB bytes (alpha first), as the transform asks. Returns 0
// when the icon has no image to draw.
int _HIIconRefRender(IconRef icon, int w, int h, SInt16 transform, uint8_t *argbPremultiplied)
{
	CGColorSpaceRef cs = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
	memset(argbPremultiplied, 0, (size_t) w * h * 4);
	CGContextRef c = CGBitmapContextCreate(argbPremultiplied, (size_t) w, (size_t) h, 8, (size_t) w * 4, cs, kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Big);
	CGColorSpaceRelease(cs);
	if (!c)
		return 0;
	int drew = 0;
	drawIconInto(c, CGRectMake(0, 0, w, h), icon, 0, &drew);
	CGContextRelease(c);
	if (drew && (transform & (0xff | 0x4000)))
		transformPixels(argbPremultiplied, (size_t) w * h, transform, 0, 1);
	return drew;
}

// The alpha of the icon's mask at a rectangle's pixels: 0 when the icon has no image
static uint8_t *renderAlpha(IconRef icon, int w, int h, int *has)
{
	uint8_t *buf = (uint8_t *) malloc((size_t) w * h * 4);
	if (!buf)
		return NULL;
	*has = _HIIconRefRender(icon, w, h, 0, buf);
	return buf;
}

static int pixelSize(CGRect r, int *w, int *h)
{
	CGRect s = CGRectStandardize(r);
	*w = (int) (s.size.width + 0.5);
	*h = (int) (s.size.height + 0.5);
	return *w > 0 && *h > 0 && *w <= 4096 && *h <= 4096;
}

OSStatus PlotIconRefInContext(CGContextRef inContext, const CGRect *inRect, SInt16 inAlign, SInt16 inTransform, const RGBColor *inLabelColor, UInt32 inFlags, IconRef inIconRef)
{
	// QUIRK: the alignment, the label color and the flags (no image, no mask) do not change what is drawn: the icon is
	// stretched over the whole rectangle and unknown values are accepted. Evidence: black-box observation on macOS
	// 10.14.4, i386 and x86_64 (tier 2), probe ir6.c (alignments of a 64 by 32 rectangle that Mojave places
	// differently are not reproduced; the label color and flags left the pixels unchanged).
	// Test: iconref (test_quirk_plot_ignores_flags).
	(void) inAlign;
	(void) inLabelColor;
	(void) inFlags;
	// QUIRK: a NULL context is accepted and draws nothing. Evidence: black-box observation on macOS 10.14.4 (tier 2),
	// probe ir6.c (P NULL ctx). Test: iconref (test_quirk_plot_null_context).
	if (!inContext)
		return noErr;
	if (!inRect)
		return paramErr;
	CGRect rect = CGRectStandardize(*inRect);
	int w, h;
	// QUIRK: an empty rectangle is rejected with the "no icon data available" error. Evidence: black-box observation
	// on macOS 10.14.4 (tier 2), probe ir6.c (P empty rect). Test: iconref (test_plot_in_context).
	if (!pixelSize(rect, &w, &h))
		return noIconDataAvailableErr;
	CGAffineTransform t = CGContextGetCTM(inContext);
	CGFloat scale = sqrt(fabs(t.a * t.d - t.b * t.c));
	int dw = (int) (w * (scale > 0 ? scale : 1) + 0.5), dh = (int) (h * (scale > 0 ? scale : 1) + 0.5);
	if (dw < 1) dw = 1;
	if (dh < 1) dh = 1;
	if (dw > 4096) dw = 4096;
	if (dh > 4096) dh = 4096;
	uint8_t *buf = (uint8_t *) malloc((size_t) dw * dh * 4);
	if (!buf)
		return memFullErr;
	int drew = _HIIconRefRender(inIconRef, dw, dh, inTransform, buf);
	if (!drew) {
		free(buf);
		return noIconDataAvailableErr;
	}
	CFDataRef data = CFDataCreateWithBytesNoCopy(NULL, buf, (CFIndex) ((size_t) dw * dh * 4), kCFAllocatorMalloc);
	CGDataProviderRef prov = CGDataProviderCreateWithCFData(data);
	CGColorSpaceRef cs = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
	CGImageRef img = CGImageCreate((size_t) dw, (size_t) dh, 8, 32, (size_t) dw * 4, cs, kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Big, prov, NULL, false, kCGRenderingIntentDefault);
	CGColorSpaceRelease(cs);
	CGDataProviderRelease(prov);
	CFRelease(data);
	if (!img)
		return memFullErr;
	CGContextSaveGState(inContext);
	CGContextSetInterpolationQuality(inContext, kCGInterpolationHigh);
	CGContextDrawImage(inContext, rect, img);
	CGContextRestoreGState(inContext);
	CGImageRelease(img);
	return noErr;
}

Boolean IsIconRefMaskEmpty(IconRef iconRef)
{
	if (!iconRef)
		return false;
	int has;
	uint8_t *buf = renderAlpha(iconRef, 32, 32, &has);
	if (!buf)
		return false;
	Boolean empty = false;
	if (has) {
		empty = true;
		for (int i = 0; i < 32 * 32; i++)
			if (buf[i * 4]) {
				empty = false;
				break;
			}
	}
	free(buf);
	return empty;
}

IconRef GetIconRefVariant(IconRef inIconRef, OSType inVariant, SInt16 *outTransform)
{
	// QUIRK: the variant 'open' asks for the open transform and any other variant for no transform; the icon itself is
	// always returned. Evidence: black-box observation on macOS 10.14.4 (tier 2), probe ir6.c (V rows).
	// Test: iconref (test_quirk_icon_variant).
	if (!inIconRef)
		return NULL;
	if (outTransform)
		*outTransform = (inVariant == fcc("open")) ? kTransformOpen : kTransformNone;
	return inIconRef;
}

static Boolean cgHit(const CGRect *iconRect, IconRef icon, CGRect test, int isPoint)
{
	CGRect r = CGRectStandardize(*iconRect);
	int w, h;
	if (!pixelSize(r, &w, &h))
		return false;
	int has;
	uint8_t *buf = renderAlpha(icon, w, h, &has);
	if (!buf)
		return false;
	Boolean hit = false;
	if (has) {
		CGRect clip = isPoint ? CGRectMake(test.origin.x, test.origin.y, 1e-3, 1e-3) : test;
		for (int y = 0; y < h && !hit; y++) {
			// rows run from the top of the rectangle; y grows upward in the plane
			CGFloat py = r.origin.y + (h - 1 - y);
			for (int x = 0; x < w; x++) {
				if (buf[(y * w + x) * 4] < 128)
					continue;
				CGRect px = CGRectMake(r.origin.x + x, py, 1, 1);
				if (isPoint ? CGRectContainsPoint(px, clip.origin) : CGRectIntersectsRect(px, clip)) {
					hit = true;
					break;
				}
			}
		}
	}
	free(buf);
	return hit;
}

Boolean IconRefContainsCGPoint(const CGPoint *testPt, const CGRect *iconRect, SInt16 align, UInt32 usage, IconRef iconRef)
{
	(void) align;
	(void) usage;
	if (!testPt || !iconRect)
		return false;
	return cgHit(iconRect, iconRef, CGRectMake(testPt->x, testPt->y, 0, 0), 1);
}

Boolean IconRefIntersectsCGRect(const CGRect *testRect, const CGRect *iconRect, SInt16 align, UInt32 usage, IconRef iconRef)
{
	(void) align;
	(void) usage;
	if (!testRect || !iconRect)
		return false;
	return cgHit(iconRect, iconRef, CGRectStandardize(*testRect), 0);
}

Boolean CGPointInIconRef(const CGPoint *testPt, const CGRect *iconRect, SInt16 align, UInt32 usage, IconRef iconRef)
{
	return IconRefContainsCGPoint(testPt, iconRect, align, usage, iconRef);
}

Boolean CGRectInIconRef(const CGRect *testRect, const CGRect *iconRect, SInt16 align, UInt32 usage, IconRef iconRef)
{
	return IconRefIntersectsCGRect(testRect, iconRect, align, usage, iconRef);
}

// ------------------------------------------------------------------------------------------------- conversion to a family

struct Out {
	uint8_t *data;
	size_t len, cap;
};

static int outAppend(struct Out *o, const void *p, size_t n)
{
	if (o->len + n > o->cap) {
		size_t cap = o->cap ? o->cap : 4096;
		while (cap < o->len + n)
			cap *= 2;
		uint8_t *d = (uint8_t *) realloc(o->data, cap);
		if (!d)
			return 0;
		o->data = d;
		o->cap = cap;
	}
	memcpy(o->data + o->len, p, n);
	o->len += n;
	return 1;
}

static void put32(uint8_t *p, uint32_t v)
{
	p[0] = (uint8_t) (v >> 24);
	p[1] = (uint8_t) (v >> 16);
	p[2] = (uint8_t) (v >> 8);
	p[3] = (uint8_t) v;
}

static int outElement(struct Out *o, const char *type, const uint8_t *payload, size_t n)
{
	uint8_t hdr[8];
	memcpy(hdr, type, 4);
	put32(hdr + 4, (uint32_t) (n + 8));
	return outAppend(o, hdr, 8) && outAppend(o, payload, n);
}

// One plane in the run-length coding of the ARGB icons
static int packPlane(struct Out *o, const uint8_t *src, int n, int stride)
{
	int i = 0;
	while (i < n) {
		int run = 1;
		while (i + run < n && run < 130 && src[(i + run) * stride] == src[i * stride])
			run++;
		if (run >= 3) {
			uint8_t hdr[2] = { (uint8_t) (run + 125), src[i * stride] };
			if (!outAppend(o, hdr, 2))
				return 0;
			i += run;
		} else {
			int lit = 0;
			while (i + lit < n && lit < 128) {
				int r2 = 1;
				while (i + lit + r2 < n && r2 < 3 && src[(i + lit + r2) * stride] == src[(i + lit) * stride])
					r2++;
				if (r2 >= 3)
					break;
				lit++;
			}
			if (lit == 0)
				lit = 1;
			uint8_t hdr = (uint8_t) (lit - 1);
			if (!outAppend(o, &hdr, 1))
				return 0;
			for (int k = 0; k < lit; k++)
				if (!outAppend(o, src + (i + k) * stride, 1))
					return 0;
			i += lit;
		}
	}
	return 1;
}

static CFDataRef pngOfRender(const uint8_t *premult, int px)
{
	CFDataRef data = CFDataCreate(NULL, premult, (CFIndex) ((size_t) px * px * 4));
	CGDataProviderRef prov = CGDataProviderCreateWithCFData(data);
	CGColorSpaceRef cs = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
	CGImageRef img = CGImageCreate((size_t) px, (size_t) px, 8, 32, (size_t) px * 4, cs, kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Big, prov, NULL, false, kCGRenderingIntentDefault);
	CGColorSpaceRelease(cs);
	CGDataProviderRelease(prov);
	CFRelease(data);
	if (!img)
		return NULL;
	CFMutableDataRef out = CFDataCreateMutable(NULL, 0);
	CGImageDestinationRef dest = CGImageDestinationCreateWithData(out, CFSTR("public.png"), 1, NULL);
	if (dest) {
		CGImageDestinationAddImage(dest, img, NULL);
		if (!CGImageDestinationFinalize(dest)) {
			CFRelease(out);
			out = NULL;
		}
		CFRelease(dest);
	}
	CGImageRelease(img);
	return out;
}

static int emitARGB(struct Out *o, const char *type, IconRef icon, int px)
{
	uint8_t *buf = (uint8_t *) malloc((size_t) px * px * 4);
	if (!buf)
		return 0;
	if (!_HIIconRefRender(icon, px, px, 0, buf)) {
		free(buf);
		return 0;
	}
	// straight alpha, as the icns ARGB planes hold
	int n = px * px;
	for (int i = 0; i < n; i++) {
		uint8_t *p = buf + i * 4;
		if (p[0] && p[0] < 255)
			for (int k = 1; k < 4; k++) {
				int v = (p[k] * 255 + p[0] / 2) / p[0];
				p[k] = (uint8_t) (v > 255 ? 255 : v);
			}
	}
	struct Out body = { NULL, 0, 0 };
	int ok = outAppend(&body, "ARGB", 4);
	for (int c = 0; c < 4 && ok; c++)
		ok = packPlane(&body, buf + c, n, 4);
	if (ok)
		ok = outElement(o, type, body.data, body.len);
	free(body.data);
	free(buf);
	return ok;
}

static int emitPNG(struct Out *o, const char *type, IconRef icon, int px)
{
	uint8_t *buf = (uint8_t *) malloc((size_t) px * px * 4);
	if (!buf)
		return 0;
	int ok = 0;
	if (_HIIconRefRender(icon, px, px, 0, buf)) {
		CFDataRef png = pngOfRender(buf, px);
		if (png) {
			ok = outElement(o, type, CFDataGetBytePtr(png), (size_t) CFDataGetLength(png));
			CFRelease(png);
		}
	}
	free(buf);
	return ok;
}

// Whether the icon can supply an image of the size class (legacy data covers the 1, 4 and 8-bit classes of the 32 and
// 16 pixel sizes; the 32-bit classes need data of 32 bits; artwork and composites supply everything)
static int iconHas(IconRef icon, int px, int need32, int *scalable)
{
	CFDataRef family = NULL;
	OSType standard = 0;
	IconRef bg = NULL, fg = NULL;
	_LSIconRefCopyContent(icon, &family, &standard, &bg, &fg);
	int has = 1;
	*scalable = 1;
	if (family) {
		const uint8_t *d = CFDataGetBytePtr(family);
		size_t len = (size_t) CFDataGetLength(family);
		has = familyHas(d, len, px, need32);
		struct Element el[64];
		int n = parseFamily(d, len, el, 64);
		*scalable = 0;
		for (int i = 0; i < n; i++)
			if (el[i].type == fcc("ic07") || el[i].type == fcc("ic08") || el[i].type == fcc("ic09") || el[i].type == fcc("ic10") || el[i].type == fcc("ic13") || el[i].type == fcc("ic14"))
				*scalable = 1;
		CFRelease(family);
	}
	return has;
}

OSErr IconRefToIconFamily(IconRef theIconRef, IconSelectorValue whichIcons, IconFamilyHandle *iconFamily)
{
	if (!theIconRef || !iconFamily)
		return paramErr;
	int scalable = 0;
	// The selector bits: 0-2 large legacy, 3-4 large 32-bit and mask, 8-10 small legacy, 11-12 small 32-bit, 16-18 mini
	// legacy, 24-26 huge legacy, 27-28 huge 32-bit. The legacy bits of the sizes that the icon has are served from the
	// image of that size.
	// QUIRK: the family holds ARGB data only, whatever the icon was made of: 'ic05' for the large selectors, 'ic04' for
	// the small and mini ones, and 'ic11' (32 pixels, PNG) when any of the huge selectors is also asked for; selectors
	// the icon has no data for (the 32-bit ones of a legacy-only icon, huge ones) give noIconDataAvailableErr when
	// nothing at all is left. Standard icons (and icons with large PNG elements) also yield 'ic07' to 'ic14'. Not
	// documented. Evidence: black-box observation on macOS 10.14.4 (tier 2), probes ir1.c (F7..F12), ir3.c (S rows).
	// Test: iconref (test_icon_ref_to_icon_family).
	int wantLarge = 0, wantSmall = 0, wantHuge = (whichIcons & 0xFF000000u) != 0;
	int s;
	if (whichIcons & 0x07u) wantLarge = iconHas(theIconRef, 32, 0, &s);
	if (!wantLarge && (whichIcons & 0x18u)) wantLarge = iconHas(theIconRef, 32, 1, &s);
	if (whichIcons & (0x0700u | 0x070000u)) wantSmall = iconHas(theIconRef, 16, 0, &s);
	if (!wantSmall && (whichIcons & 0x1800u)) wantSmall = iconHas(theIconRef, 16, 1, &s);
	iconHas(theIconRef, 32, 0, &scalable);
	struct Out o = { NULL, 0, 0 };
	uint8_t hdr[8] = { 'i', 'c', 'n', 's', 0, 0, 0, 8 };
	int ok = outAppend(&o, hdr, 8);
	int count = 0;
	if (ok && wantLarge) { ok = emitARGB(&o, "ic05", theIconRef, 32); count += ok; }
	if (ok && wantSmall) { ok = emitARGB(&o, "ic04", theIconRef, 16); count += ok; }
	if (ok && wantHuge && count) {
		ok = emitPNG(&o, "ic11", theIconRef, 32);
		if (ok && scalable) {
			static const struct { const char *t; int px; } big[] = { { "ic12", 64 }, { "ic07", 128 }, { "ic13", 256 }, { "ic08", 256 }, { "ic14", 512 }, { "ic09", 512 }, { "ic10", 1024 } };
			for (size_t i = 0; ok && i < sizeof(big) / sizeof(big[0]); i++)
				ok = emitPNG(&o, big[i].t, theIconRef, big[i].px);
		}
	}
	if (!ok) {
		free(o.data);
		return memFullErr;
	}
	if (!count) {
		free(o.data);
		return noIconDataAvailableErr;
	}
	put32(o.data + 4, (uint32_t) o.len);
	IconFamilyHandle h = (IconFamilyHandle) NewHandle((Size) o.len);
	if (!h) {
		free(o.data);
		return memFullErr;
	}
	memcpy(*h, o.data, o.len);
	free(o.data);
	*iconFamily = h;
	return noErr;
}

#ifndef __LP64__
// 32-bit only

OSErr GetIconSizesFromIconRef(IconSelectorValue iconSelectorInput, IconSelectorValue *iconSelectorOutputPtr, IconServicesUsageFlags iconServicesUsageFlags, IconRef theIconRef)
{
	// QUIRK: the answer is the selectors asked for that exist as icon kinds, whatever the icon holds (and also for
	// NULL). Evidence: black-box observation on macOS 10.14.4 i386 (tier 2), probe ir7.c (Z rows).
	// Test: iconref (test_quirk_icon_sizes).
	(void) iconServicesUsageFlags;
	(void) theIconRef;
	if (!iconSelectorOutputPtr)
		return paramErr;
	*iconSelectorOutputPtr = iconSelectorInput & 0x1f071f1fu;
	return noErr;
}

#endif
