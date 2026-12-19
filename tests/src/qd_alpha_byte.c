// Copyright (C) 2026 Lubos Dolezel
//
// QuickDraw (32-bit only, as in macOS): the high byte of a 32-bit pixel (the "alpha" byte of an ARGB world) in CopyBits
// and DrawPicture. The expected values were observed on macOS 10.14.4 (i386); the behavior is marked QUIRK in the QD
// sources. Reference: Inside Macintosh: Imaging With QuickDraw (CopyBits, DrawPicture, the picture opcode DirectBitsRect
// and its pixel map with a cmpCount of 3 or 4).
#include <ApplicationServices/ApplicationServices.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#ifdef __LP64__
int main(void)
{
	printf("PASS qd_alpha_byte (no 64-bit API)\n");
	return 0;
}
#else

static unsigned char *base(GWorldPtr g) { return (unsigned char *) GetPixBaseAddr(GetGWorldPixMap(g)); }
static GWorldPtr mk(int w, int h)
{
	GWorldPtr g; Rect r = {0, 0, (short) h, (short) w};
	if (NewGWorld(&g, 32, &r, NULL, NULL, 0) != noErr) { printf("FAIL: NewGWorld\n"); exit(2); }
	LockPixels(GetGWorldPixMap(g));
	return g;
}

static unsigned char pict[256];
static int plen;
static void b8(unsigned v) { pict[plen++] = (unsigned char) v; }
static void b16(unsigned v) { b8(v >> 8); b8(v); }
static void b32(unsigned long v) { b16(v >> 16); b16(v & 0xffff); }

// A 4 by 2 picture: a DirectBitsRect with packed 32-bit pixels of 3 components (red, green, blue planes) or 4 (alpha first)
static Handle make_picture(int components)
{
	plen = 0;
	b16(0); b16(0); b16(0); b16(2); b16(4);          // size, frame (top left bottom right)
	b16(0x0011); b16(0x02ff);                          // version
	b16(0x0c00); b16(0xfffe); b16(0); b32(0x00480000); b32(0x00480000); b16(0); b16(0); b16(2); b16(4); b32(0);
	b16(0x0001); b16(10); b16(0); b16(0); b16(2); b16(4);   // clip region
	b16(0x009a); b32(0x000000ff);
	b16(0x8000 | (4 * 4)); b16(0); b16(0); b16(2); b16(4);   // rowBytes (pixel map flag), bounds
	b16(0); b16(4); b32(0); b32(0x00480000); b32(0x00480000);  // pmVersion, packType, packSize, hRes, vRes
	b16(16); b16(32); b16(components); b16(8); b32(0); b32(0); b32(0);
	b16(0); b16(0); b16(2); b16(4); b16(0); b16(0); b16(2); b16(4);  // src, dst
	b16(0);                                            // srcCopy
	for (int y = 0; y < 2; y++) {
		b8(components * 4 + 1);                       // byte count of the row
		b8(components * 4 - 1);                       // a literal run
		if (components == 4) for (int x = 0; x < 4; x++) b8(x == 0 ? 0 : x == 1 ? 64 : x == 2 ? 128 : 255);   // alpha
		for (int x = 0; x < 4; x++) b8(10 * (x + 1));       // red
		for (int x = 0; x < 4; x++) b8(50 + y);             // green
		for (int x = 0; x < 4; x++) b8(200 - 10 * x);       // blue
	}
	b16(0x00ff);
	if (plen & 1) b8(0);
	pict[0] = (unsigned char) (plen >> 8); pict[1] = (unsigned char) plen;
	Handle h = NewHandle(plen);
	memcpy(*h, pict, plen);
	return h;
}

static int g_failures;
#define CHECK(cond, ...) do { if (!(cond)) { printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); g_failures++; } } while (0)

int main(void)
{
	setbuf(stdout, NULL);
	GWorldPtr src = mk(4, 2), dst = mk(4, 2);
	CGrafPtr sp; GDHandle sd; GetGWorld(&sp, &sd);
	for (int i = 0; i < 4; i++) {
		unsigned char *p = base(src) + i * 4;
		p[0] = (unsigned char) (i * 80); p[1] = 1; p[2] = 2; p[3] = 3;
	}
	memset(base(dst), 0x55, 32);
	Rect r = {0, 0, 1, 4};
	SetGWorld(dst, NULL);
	CopyBits(GetPortBitMapForCopyBits(src), GetPortBitMapForCopyBits(dst), &r, &r, srcCopy, NULL);
	for (int i = 0; i < 4; i++) {
		unsigned char *p = base(dst) + i * 4;
		CHECK(p[0] == i * 80 && p[1] == 1 && p[2] == 2 && p[3] == 3, "srcCopy 32 to 32 moves the whole pixel: pixel %d is %02x%02x%02x%02x", i, p[0], p[1], p[2], p[3]);
	}
	for (int comps = 3; comps <= 4; comps++) {
		PicHandle pic = (PicHandle) make_picture(comps);
		memset(base(dst), 0x55, 32);
		Rect all = {0, 0, 2, 4};
		BackColor(whiteColor); ForeColor(blackColor);
		DrawPicture(pic, &all);
		CHECK(QDError() == noErr, "DrawPicture with %d components: error %d", comps, QDError());
		for (int x = 0; x < 4; x++) {
			unsigned char *p = base(dst) + x * 4;
			unsigned alpha = comps == 3 ? 255 : (x == 0 ? 0 : x == 1 ? 64 : x == 2 ? 128 : 255);
			CHECK(p[0] == alpha && p[1] == 10 * (x + 1) && p[2] == 50 && p[3] == 200 - 10 * x,
			      "DrawPicture with %d components: pixel %d is %02x%02x%02x%02x, alpha expected %02x", comps, x, p[0], p[1], p[2], p[3], alpha);
		}
		KillPicture(pic);
	}
	SetGWorld(sp, sd);
	printf(g_failures ? "FAIL qd_alpha_byte\n" : "PASS qd_alpha_byte\n");
	return g_failures != 0;
}
#endif
