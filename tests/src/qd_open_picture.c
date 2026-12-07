// Copyright (C) 2026 Lubos Dolezel
//
// QuickDraw (32-bit only, as in macOS): OpenPicture and KillPicture, and what a picture records. The expected bytes of
// the pictures were observed on macOS 10.14.4 (i386). QUIRK (see QD sources): CopyMask and CopyDeepMask draw but are
// not recorded into a picture; the picture stays empty. Reference: Inside Macintosh: Imaging With QuickDraw
// ("Pictures").
#include <ApplicationServices/ApplicationServices.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef __LP64__
int main(void)
{
	printf("PASS qd_open_picture (no 64-bit API)\n");
	return 0;
}
#else

void CopyMask(const BitMap *, const BitMap *, const BitMap *, const Rect *, const Rect *, const Rect *);
void CopyDeepMask(const BitMap *, const BitMap *, const BitMap *, const Rect *, const Rect *, const Rect *, short, RgnHandle);
PicHandle OpenPicture_(const Rect *) __asm("_OpenPicture");
void KillPicture_(PicHandle) __asm("_KillPicture");

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static void check_picture(int line, const char *what, PicHandle p, const unsigned char *want, long n)
{
	long size = p ? GetHandleSize((Handle) p) : -1;
	if (size != n || memcmp(*(char **) p, want, (size_t) n) != 0) {
		printf("FAIL line %d: %s: size %ld (expected %ld)", line, what, size, n);
		for (long i = 0; p && i < size && i < 200; i++) printf(" %02x", (unsigned char) (*(char **) p)[i]);
		printf("\n");
		g_failures++;
	}
}

static unsigned char *base(GWorldPtr g) { return (unsigned char *) GetPixBaseAddr(GetGWorldPixMap(g)); }
static long rb(GWorldPtr g) { return GetPixRowBytes(GetGWorldPixMap(g)); }
static GWorldPtr mk(int w, int h)
{
	GWorldPtr g; Rect r = {0, 0, (short) h, (short) w};
	if (NewGWorld(&g, 32, &r, NULL, NULL, 0) != noErr) { printf("FAIL: NewGWorld\n"); exit(2); }
	LockPixels(GetGWorldPixMap(g));
	return g;
}

int main(void)
{
	setbuf(stdout, NULL);
	GWorldPtr src = mk(4, 4), dst = mk(4, 4);
	for (int y = 0; y < 4; y++)
		for (int x = 0; x < 4; x++) {
			unsigned char *p = base(src) + y * rb(src) + x * 4;
			p[0] = 255; p[1] = (unsigned char) (10 + x * 40); p[2] = (unsigned char) (20 + y * 40); p[3] = 200;
		}
	CGrafPtr sp; GDHandle sd; GetGWorld(&sp, &sd);
	SetGWorld(dst, NULL);
	Rect all = {0, 0, 4, 4};
	unsigned char mbits[8] = {0xA0, 0, 0x50, 0, 0xF0, 0, 0x00, 0};
	BitMap mask; mask.baseAddr = (Ptr) mbits; mask.rowBytes = 2; mask.bounds = all;
	const BitMap *sb = GetPortBitMapForCopyBits(src), *db = GetPortBitMapForCopyBits(dst);
	PicHandle p0 = OpenPicture_(&all);
	CHECK(p0 != NULL);
	ClosePicture();
	// the picture has the frame that was given, a size that is its handle's size, and the extended version 2 header
	{ long size = GetHandleSize((Handle) p0); const unsigned char *b = (const unsigned char *) *(char **) p0;
	  CHECK(size >= 40 && size < 100);
	  CHECK(((b[0] << 8) | b[1]) == (int) size);
	  CHECK(b[2] == 0 && b[3] == 0 && b[4] == 0 && b[5] == 0 && b[6] == 0 && b[7] == 4 && b[8] == 0 && b[9] == 4);
	  CHECK(b[10] == 0 && b[11] == 0x11 && b[12] == 2 && b[13] == 0xff && b[14] == 0x0c && b[15] == 0 && b[16] == 0xff && b[17] == 0xfe);
	  CHECK(b[18] == 0 && b[19] == 0 && b[20] == 0 && b[21] == 0x48 && b[22] == 0 && b[23] == 0 && b[24] == 0 && b[25] == 0x48);
	  CHECK(b[size - 2] == 0 && b[size - 1] == 0xff); }
	PicHandle p1 = OpenPicture_(&all);
	CopyMask(sb, &mask, db, &all, &all, &all);
	CopyDeepMask(sb, &mask, db, &all, &all, &all, srcCopy, NULL);
	ClosePicture();
	check_picture(__LINE__, "CopyMask and CopyDeepMask recording", p1, (const unsigned char *) *(char **) p0, GetHandleSize((Handle) p0));
	memset(base(dst), 0, 4 * rb(dst));
	DrawPicture(p1, &all);
	{ int any = 0; for (int y = 0; y < 4; y++) for (int x = 0; x < 4; x++) any |= base(dst)[y * rb(dst) + x * 4 + 1]; CHECK(!any); }
	PicHandle p2 = OpenPicture_(&all);
	FrameRect(&all);
	ClosePicture();
	CHECK(GetHandleSize((Handle) p2) > GetHandleSize((Handle) p0));
	KillPicture_(p0); KillPicture_(p1); KillPicture_(p2); KillPicture_(NULL);
	SetGWorld(sp, sd);
	if (g_failures) { printf("FAIL qd_open_picture: %d failure(s)\n", g_failures); return 1; }
	printf("PASS qd_open_picture\n");
	return 0;
}
#endif
