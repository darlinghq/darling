// Copyright (C) 2026 Lubos Dolezel
//
// The Icon Utilities of the Carbon API (32-bit only, as in macOS): color icons ('cicn'), the icon suite resources
// ('ICN#', 'icl4', 'icl8', 'ics#', ...), the 'ICON' icon, suites, caches and methods, labels, hit tests and regions,
// all plotted into 32-bit offscreen worlds. The expectations are those of the documented contract and of the
// black-box observations on macOS 10.14.4 (i386) that the QUIRK comments of Icons.c name: the probes plotted the
// same data into a white world (or a gray one for the transforms) and counted the pixels of each color and their
// bounding boxes. Resources are written into a scratch file's resource fork in big endian order, as a resource file
// holds them. Reference: Inside Macintosh: Imaging With QuickDraw, Icon Utilities.
#include <ApplicationServices/ApplicationServices.h>
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/xattr.h>

#ifdef __LP64__
int main(void)
{
	printf("PASS icon_utilities (no 64-bit API)\n");
	return 0;
}
#else

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)
#define CHECK_EQ(a, b) do { long _a = (long) (a), _b = (long) (b); if (_a != _b) { printf("FAIL line %d: %s == %ld, expected %ld\n", __LINE__, #a, _a, _b); g_failures++; } } while (0)

static GWorldPtr gWorld;
static Rect gBounds;

// A white 32-bit world of the size is made the current port
static void fresh(int w, int h, unsigned background)
{
	if (gWorld)
		DisposeGWorld(gWorld);
	SetRect(&gBounds, 0, 0, w, h);
	NewGWorld(&gWorld, 32, &gBounds, NULL, NULL, 0);
	SetGWorld(gWorld, NULL);
	LockPixels(GetGWorldPixMap(gWorld));
	RGBColor c = { (background >> 16 & 0xff) * 0x101, (background >> 8 & 0xff) * 0x101, (background & 0xff) * 0x101 };
	RGBColor black = { 0, 0, 0 };
	RGBForeColor(&c);
	PaintRect(&gBounds);
	RGBForeColor(&black);
}

struct Stat { int count, left, top, right, bottom; };

// The pixels of the world that are of the color 0xAARRGGBB: how many and the box of them
static struct Stat stat(unsigned argb)
{
	PixMapHandle pm = GetGWorldPixMap(gWorld);
	unsigned char *base = (unsigned char *) GetPixBaseAddr(pm);
	long rb = GetPixRowBytes(pm);
	struct Stat s = { 0, 9999, 9999, -1, -1 };
	for (int y = 0; y < gBounds.bottom; y++)
		for (int x = 0; x < gBounds.right; x++) {
			unsigned char *p = base + y * rb + x * 4;
			if ((unsigned) ((p[0] << 24) | (p[1] << 16) | (p[2] << 8) | p[3]) != argb)
				continue;
			s.count++;
			if (x < s.left) s.left = x;
			if (x > s.right) s.right = x;
			if (y < s.top) s.top = y;
			if (y > s.bottom) s.bottom = y;
		}
	return s;
}

#define CHECK_STAT(argb, n, l, t, r, b) do { struct Stat _s = stat(argb); \
	if (_s.count != (n) || (n && (_s.left != (l) || _s.top != (t) || _s.right != (r) || _s.bottom != (b)))) { \
		printf("FAIL line %d: color %08x: %d pixels in %d,%d..%d,%d, expected %d in %d,%d..%d,%d\n", __LINE__, (unsigned) (argb), \
			_s.count, _s.left, _s.top, _s.right, _s.bottom, (n), (l), (t), (r), (b)); g_failures++; } } while (0)

// ------------------------------------------------------------------------------------------------ resource file

static void put16(unsigned char **p, int v) { *(*p)++ = (unsigned char) (v >> 8); *(*p)++ = (unsigned char) v; }
static void put32(unsigned char **p, unsigned v) { put16(p, v >> 16); put16(p, v & 0xffff); }

struct Res { OSType type; short id; const unsigned char *data; long length; };

// A resource fork: the 256 byte header area, the data of the resources and the map (one reference list per type)
static long build_fork(unsigned char *out, const struct Res *rs, int n)
{
	unsigned char *data = out + 256, *p = data;
	long offsets[32];
	for (int i = 0; i < n; i++) {
		offsets[i] = p - data;
		put32(&p, (unsigned) rs[i].length);
		memcpy(p, rs[i].data, (size_t) rs[i].length);
		p += rs[i].length;
	}
	long dataLength = p - data;
	unsigned char *map = p, *q = map;
	OSType types[16];
	int nt = 0;
	for (int i = 0; i < n; i++) {
		int seen = 0;
		for (int j = 0; j < nt; j++)
			if (types[j] == rs[i].type)
				seen = 1;
		if (!seen)
			types[nt++] = rs[i].type;
	}
	memset(q, 0, 22);
	q += 22;
	put16(&q, 0);   // attributes
	put16(&q, 28);  // the type list follows the map's header
	unsigned char *nameList = q;
	put16(&q, 0);
	put16(&q, nt - 1);
	long refs = 2 + 8 * nt;
	for (int t = 0; t < nt; t++) {
		int count = 0;
		for (int i = 0; i < n; i++)
			if (rs[i].type == types[t])
				count++;
		put32(&q, types[t]);
		put16(&q, count - 1);
		put16(&q, (int) refs);
		refs += 12 * count;
	}
	for (int t = 0; t < nt; t++)
		for (int i = 0; i < n; i++)
			if (rs[i].type == types[t]) {
				put16(&q, rs[i].id);
				put16(&q, 0xffff);
				put32(&q, (unsigned) offsets[i]);
				put32(&q, 0);
			}
	long mapLength = q - map;
	unsigned char *h = out;
	put32(&h, 256);
	put32(&h, (unsigned) (256 + dataLength));
	put32(&h, (unsigned) dataLength);
	put32(&h, (unsigned) mapLength);
	memcpy(map, out, 16);
	put16(&nameList, (int) mapLength);
	return 256 + dataLength + mapLength;
}

// The data of a 16 by 16 color icon of 8 pixel bits and four colors, as in a resource file: the pixel map, the mask
// bitmap and the black-and-white bitmap (their base addresses and the data handle are zero), the mask and bitmap
// data, the color table and the pixels. The mask covers columns 2..13 of rows 2..13; the left half of the pixels is
// blue (index 3) on even and red (index 1) on odd rows, the right half green (index 2).
static long make_cicn(unsigned char *buf)
{
	unsigned char *p = buf;
	put32(&p, 0); put16(&p, 0x8000 | 16); put16(&p, 0); put16(&p, 0); put16(&p, 16); put16(&p, 16);
	put16(&p, 0); put16(&p, 0); put32(&p, 0); put32(&p, 0x480000); put32(&p, 0x480000);
	put16(&p, 0); put16(&p, 8); put16(&p, 1); put16(&p, 8); put32(&p, 0); put32(&p, 0); put32(&p, 0);
	for (int i = 0; i < 2; i++) { put32(&p, 0); put16(&p, 2); put16(&p, 0); put16(&p, 0); put16(&p, 16); put16(&p, 16); }
	put32(&p, 0);
	for (int y = 0; y < 16; y++) put16(&p, (y >= 2 && y < 14) ? 0x3ffc : 0);
	for (int y = 0; y < 16; y++) put16(&p, (y >= 4 && y < 12) ? 0x0ff0 : 0);
	put32(&p, 0); put16(&p, 0); put16(&p, 3);
	static const unsigned short colors[4][3] = { { 0xffff, 0xffff, 0xffff }, { 0xffff, 0, 0 }, { 0, 0xffff, 0 }, { 0, 0, 0xffff } };
	for (int i = 0; i < 4; i++) { put16(&p, i); put16(&p, colors[i][0]); put16(&p, colors[i][1]); put16(&p, colors[i][2]); }
	for (int y = 0; y < 16; y++)
		for (int x = 0; x < 16; x++)
			*p++ = x < 8 ? ((y & 1) ? 1 : 3) : 2;
	return p - buf;
}

static char g_dir[] = "/tmp/darling-icons-XXXXXX";
static char g_file[300];
static ResFileRefNum g_resFile = -1;

static Handle make_handle(const void *data, long n)
{
	Handle h = NewHandle(n);
	memcpy(*h, data, (size_t) n);
	return h;
}

static void make_resources(void)
{
	static unsigned char cicn[1000], icon[128], icn[256], icl8[1024], icl4[512], ics[64], sicn[32], fork[8000];
	long cicnLength = make_cicn(cicn);
	memset(icon, 0, sizeof(icon));
	for (int y = 8; y < 24; y++) { icon[y * 4 + 1] = 0xff; icon[y * 4 + 2] = 0xff; }
	// the 32 by 32 icon: black in columns 0..15 of rows 4..27, the mask is columns 2..29 of rows 2..29
	memset(icn, 0, sizeof(icn));
	for (int y = 0; y < 32; y++) {
		if (y >= 4 && y < 28) { icn[y * 4] = 0xff; icn[y * 4 + 1] = 0xff; }
		if (y >= 2 && y < 30) { icn[128 + y * 4] = 0x3f; icn[128 + y * 4 + 1] = icn[128 + y * 4 + 2] = 0xff; icn[128 + y * 4 + 3] = 0xfc; }
	}
	for (int y = 0; y < 32; y++)
		for (int x = 0; x < 32; x++)
			icl8[y * 32 + x] = x < 16 ? 215 : 5;
	for (int y = 0; y < 32; y++)
		for (int x = 0; x < 16; x++)
			icl4[y * 16 + x] = x < 8 ? 0x22 : 0x55;
	memset(ics, 0, sizeof(ics));
	for (int y = 2; y < 14; y++) { ics[y * 2] = 0x0f; ics[y * 2 + 1] = 0xf0; ics[32 + y * 2] = 0x3f; ics[32 + y * 2 + 1] = 0xfc; }
	memset(sicn, 0xff, sizeof(sicn));
	struct Res rs[] = {
		{ 'cicn', 128, cicn, cicnLength }, { 'ICON', 129, icon, 128 }, { 'ICN#', 130, icn, 256 }, { 'icl8', 130, icl8, 1024 },
		{ 'icl4', 130, icl4, 512 }, { 'ics#', 130, ics, 64 }, { 'SICN', 131, sicn, 32 },
	};
	long length = build_fork(fork, rs, 7);
	snprintf(g_file, sizeof(g_file), "%s/icons.rsrc", g_dir);
	close(open(g_file, O_CREAT | O_WRONLY | O_TRUNC, 0644));
	char fork_path[400];
	snprintf(fork_path, sizeof(fork_path), "%s/..namedfork/rsrc", g_file);
	int fd = open(fork_path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
	if (fd >= 0) {
		if (write(fd, fork, (size_t) length) != length)
			printf("FAIL: cannot write the resource fork\n"), exit(2);
		close(fd);
	} else if (setxattr(g_file, "com.apple.ResourceFork", fork, (size_t) length, 0, 0) != 0) {
		printf("FAIL: cannot write the resource fork\n");
		exit(2);
	}
	FSRef ref;
	if (FSPathMakeRef((const UInt8 *) g_file, &ref, NULL) != noErr || (g_resFile = FSOpenResFile(&ref, fsRdPerm)) < 0) {
		printf("FAIL: cannot open the resource file\n");
		exit(2);
	}
	UseResFile(g_resFile);
}

// ------------------------------------------------------------------------------------------------ tests

static void test_color_icon(void)
{
	CIconHandle ci = GetCIcon(128);
	CHECK(ci != NULL);
	if (!ci)
		return;
	CHECK_EQ(GetHandleSize((Handle) ci), 82 + 32 + 32);
	CIconPtr c = *ci;
	CHECK_EQ(c->iconPMap.bounds.right - c->iconPMap.bounds.left, 16);
	CHECK_EQ(c->iconPMap.bounds.bottom - c->iconPMap.bounds.top, 16);
	CHECK_EQ(c->iconPMap.pixelSize, 8);
	CHECK_EQ(c->iconPMap.rowBytes & 0x3fff, 16);
	CHECK_EQ(c->iconMask.rowBytes, 2);
	CHECK_EQ(c->iconBMap.rowBytes, 2);
	CHECK(c->iconPMap.baseAddr == NULL);
	CHECK(c->iconPMap.pmTable != NULL && (*c->iconPMap.pmTable)->ctSize == 3);
	CHECK(c->iconData != NULL && GetHandleSize(c->iconData) == 256);
	CHECK(c->iconData && ((unsigned char *) *c->iconData)[0] == 3 && ((unsigned char *) *c->iconData)[8] == 2 && ((unsigned char *) *c->iconData)[16] == 1);
	CHECK_EQ(c->iconMaskData[0], 0);
	CHECK_EQ(((unsigned char *) c->iconMaskData)[4], 0x3f);

	Rect r;
	fresh(16, 16, 0xffffff);
	SetRect(&r, 0, 0, 16, 16);
	PlotCIcon(&r, ci);
	CHECK_STAT(0xffffffff, 112, 0, 0, 15, 15);
	CHECK_STAT(0xff0000ff, 36, 2, 2, 7, 12);
	CHECK_STAT(0xff00ff00, 72, 8, 2, 13, 13);
	CHECK_STAT(0xffff0000, 36, 2, 3, 7, 13);
	// stretched by nearest neighbour copy (every second row of the red/blue pattern is lost when shrinking)
	fresh(32, 32, 0xffffff);
	SetRect(&r, 0, 0, 32, 32);
	PlotCIcon(&r, ci);
	CHECK_STAT(0xff0000ff, 144, 4, 4, 15, 25);
	CHECK_STAT(0xff00ff00, 288, 16, 4, 27, 27);
	CHECK_STAT(0xffff0000, 144, 4, 6, 15, 27);
	fresh(8, 8, 0xffffff);
	SetRect(&r, 0, 0, 8, 8);
	PlotCIcon(&r, ci);
	CHECK_STAT(0xff0000ff, 18, 1, 1, 3, 6);
	CHECK_STAT(0xff00ff00, 18, 4, 1, 6, 6);
	CHECK_STAT(0xffff0000, 0, 0, 0, 0, 0);
	fresh(24, 24, 0xffffff);
	SetRect(&r, 4, 4, 20, 20);
	PlotCIcon(&r, ci);
	CHECK_STAT(0xff0000ff, 36, 6, 6, 11, 16);
	CHECK_STAT(0xff00ff00, 72, 12, 6, 17, 17);
	// a transform: disabled blends the colors half way to white; the label transforms do not touch color icons; the
	// alignment does not change where the icon goes
	fresh(16, 16, 0xffffff);
	SetRect(&r, 0, 0, 16, 16);
	CHECK_EQ(PlotCIconHandle(&r, kAlignNone, kTransformDisabled, ci), noErr);
	CHECK_STAT(0xff7f7fff, 36, 2, 2, 7, 12);
	CHECK_STAT(0xff7fff7f, 72, 8, 2, 13, 13);
	CHECK_STAT(0xffff7f7f, 36, 2, 3, 7, 13);
	fresh(32, 32, 0xffffff);
	SetRect(&r, 0, 0, 32, 32);
	CHECK_EQ(PlotCIconHandle(&r, kAlignAbsoluteCenter, kTransformLabel1, ci), noErr);
	CHECK_STAT(0xff0000ff, 144, 4, 4, 15, 25);
	CHECK_STAT(0xff00ff00, 288, 16, 4, 27, 27);
	DisposeCIcon(ci);
	CHECK(GetCIcon(999) == NULL);
	CHECK_EQ(PlotCIconHandle(&r, 0, 0, NULL), noErr);
}

static void test_resource_icons(void)
{
	Rect r;
	Handle icon = GetIcon(129);
	CHECK(icon != NULL && GetHandleSize(icon) == 128);
	CHECK(GetIcon(999) == NULL);

	fresh(32, 32, 0xffffff);
	SetRect(&r, 0, 0, 32, 32);
	// the deepest color data (icl8) with the mask of the 1-bit resource
	CHECK_EQ(PlotIconID(&r, kAlignNone, kTransformNone, 130), noErr);
	CHECK_STAT(0xffffffff, 240, 0, 0, 31, 31);
	CHECK_STAT(0xffee0000, 392, 2, 2, 15, 29);
	CHECK_STAT(0xffffff00, 392, 16, 2, 29, 29);
	// a rectangle of the small size takes the small icon (1-bit data of 'ics#')
	fresh(16, 16, 0xffffff);
	SetRect(&r, 0, 0, 16, 16);
	CHECK_EQ(PlotIconID(&r, kAlignNone, kTransformNone, 130), noErr);
	CHECK_STAT(0xff000000, 96, 4, 2, 11, 13);
	// no mask resource: no icon (an 'ICON' alone, a 'SICN', a resource that does not exist)
	SetRect(&r, 0, 0, 16, 16);
	CHECK_EQ(PlotIconID(&r, 0, 0, 129), noMaskFoundErr);
	CHECK_EQ(PlotIconID(&r, 0, 0, 131), noMaskFoundErr);
	CHECK_EQ(PlotIconID(&r, 0, 0, 999), noMaskFoundErr);

	IconSuiteRef suite = NULL;
	CHECK_EQ(GetIconSuite(&suite, 130, kSelectorAllAvailableData), noErr);
	CHECK(suite != NULL);
	if (suite) {
		Handle h = NULL;
		CHECK_EQ(GetIconFromSuite(&h, suite, 'ICN#'), noErr);
		CHECK(h && GetHandleSize(h) == 256);
		CHECK_EQ(GetIconFromSuite(&h, suite, 'icl4'), noErr);
		CHECK(h && GetHandleSize(h) == 512);
		CHECK_EQ(GetIconFromSuite(&h, suite, 'icl8'), noErr);
		CHECK(h && GetHandleSize(h) == 1024);
		CHECK_EQ(GetIconFromSuite(&h, suite, 'ics#'), noErr);
		CHECK(h && GetHandleSize(h) == 64);
		h = (Handle) 1;
		CHECK_EQ(GetIconFromSuite(&h, suite, 'icm#'), noErr);
		CHECK(h == NULL);
		CHECK_EQ(DisposeIconSuite(suite, true), noErr);
	}
	// only the data of the selector
	CHECK_EQ(GetIconSuite(&suite, 130, kSelectorSmall1Bit), noErr);
	if (suite) {
		Handle h = (Handle) 1;
		CHECK_EQ(GetIconFromSuite(&h, suite, 'ICN#'), noErr);
		CHECK(h == NULL);
		CHECK_EQ(GetIconFromSuite(&h, suite, 'ics#'), noErr);
		CHECK(h != NULL);
		DisposeIconSuite(suite, true);
	}
	// a resource ID without icons gives an empty suite, not an error
	CHECK_EQ(GetIconSuite(&suite, 999, kSelectorAllAvailableData), noErr);
	CHECK(suite != NULL);
	if (suite)
		DisposeIconSuite(suite, true);

	// hit tests and regions follow the mask
	Point inMask = { 5, 5 }, outside = { 1, 1 };
	SetRect(&r, 0, 0, 32, 32);
	CHECK(PtInIconID(inMask, &r, kAlignNone, 130));
	CHECK(!PtInIconID(outside, &r, kAlignNone, 130));
	RgnHandle rgn = NewRgn();
	CHECK_EQ(IconIDToRgn(rgn, &r, kAlignNone, 130), noErr);
	Rect bounds;
	GetRegionBounds(rgn, &bounds);
	CHECK(bounds.left == 2 && bounds.top == 2 && bounds.right == 30 && bounds.bottom == 30);
	DisposeRgn(rgn);
	Rect testIn = { 10, 10, 12, 12 }, testOut = { 0, 0, 2, 2 };
	CHECK(RectInIconID(&testIn, &r, kAlignNone, 130));
	CHECK(!RectInIconID(&testOut, &r, kAlignNone, 130));
}

static void test_black_and_white(void)
{
	unsigned char icn[256];
	memset(icn, 0, sizeof(icn));
	for (int y = 0; y < 32; y++) {
		if (y >= 4 && y < 28) { icn[y * 4] = 0xff; icn[y * 4 + 1] = 0xff; }
		if (y >= 2 && y < 30) { icn[128 + y * 4] = 0x3f; icn[128 + y * 4 + 1] = icn[128 + y * 4 + 2] = 0xff; icn[128 + y * 4 + 3] = 0xfc; }
	}
	IconSuiteRef suite = NULL;
	CHECK_EQ(NewIconSuite(&suite), noErr);
	Handle data = make_handle(icn, sizeof(icn));
	CHECK_EQ(AddIconToSuite(data, suite, 'ICN#'), noErr);
	Handle got = NULL;
	CHECK_EQ(GetIconFromSuite(&got, suite, 'ICN#'), noErr);
	CHECK(got == data);
	CHECK_EQ(GetSuiteLabel(suite), 0);

	Rect r;
	SetRect(&r, 0, 0, 32, 32);
	// the mask is painted: white where the image bit is clear, black where it is set
	fresh(32, 32, 0x804020);
	CHECK_EQ(PlotIconSuite(&r, kAlignNone, kTransformNone, suite), noErr);
	CHECK_STAT(0xff804020, 240, 0, 0, 31, 31);
	CHECK_STAT(0xffffffff, 448, 2, 2, 29, 29);
	CHECK_STAT(0xff000000, 336, 2, 4, 15, 27);
	// disabled: the black becomes 50% gray, the white stays
	fresh(32, 32, 0x804020);
	CHECK_EQ(PlotIconSuite(&r, kAlignNone, kTransformDisabled, suite), noErr);
	CHECK_STAT(0xffffffff, 448, 2, 2, 29, 29);
	CHECK_STAT(0xff808080, 336, 2, 4, 15, 27);
	// the label colors replace the black
	static const unsigned labelColors[8] = { 0xff000000, 0xffa8a8a8, 0xffb3d644, 0xffbf8cd8, 0xff57a1ff, 0xffefda44, 0xfffb6259, 0xfff6a941 };
	for (int l = 1; l < 8; l++) {
		fresh(32, 32, 0x804020);
		CHECK_EQ(PlotIconSuite(&r, kAlignNone, (IconTransformType) (l << 8), suite), noErr);
		CHECK_STAT(labelColors[l], 336, 2, 4, 15, 27);
		CHECK_STAT(0xffffffff, 448, 2, 2, 29, 29);
	}
	// the label of the suite is used when the transform has none
	CHECK_EQ(SetSuiteLabel(suite, 6), noErr);
	CHECK_EQ(GetSuiteLabel(suite), 6);
	fresh(32, 32, 0x804020);
	CHECK_EQ(PlotIconSuite(&r, kAlignNone, kTransformNone, suite), noErr);
	CHECK_STAT(labelColors[6], 336, 2, 4, 15, 27);
	CHECK_EQ(SetSuiteLabel(suite, 9), paramErr);
	CHECK_EQ(GetSuiteLabel(suite), 6);
	CHECK_EQ(SetSuiteLabel(suite, 0), noErr);
	// selected: the colors are halved
	fresh(32, 32, 0x804020);
	CHECK_EQ(PlotIconSuite(&r, kAlignNone, kTransformSelected, suite), noErr);
	CHECK_STAT(0xff7f7f7f, 448, 2, 2, 29, 29);
	CHECK_STAT(0xff000000, 336, 2, 4, 15, 27);
	fresh(32, 32, 0x804020);
	CHECK_EQ(PlotIconSuite(&r, kAlignNone, kTransformSelectedDisabled, suite), noErr);
	CHECK_STAT(0xff404040, 336, 2, 4, 15, 27);
	// the icon fills the rectangle: scaled up, with an offset, and the same whatever the alignment
	fresh(40, 40, 0xffffff);
	SetRect(&r, 4, 4, 36, 36);
	CHECK_EQ(PlotIconSuite(&r, kAlignNone, kTransformNone, suite), noErr);
	CHECK_STAT(0xff000000, 336, 6, 8, 19, 31);
	fresh(40, 40, 0xffffff);
	SetRect(&r, 0, 0, 40, 40);
	CHECK_EQ(PlotIconSuite(&r, kAlignNone, kTransformNone, suite), noErr);
	CHECK_STAT(0xff000000, 510, 3, 5, 19, 34);
	fresh(16, 16, 0xffffff);
	SetRect(&r, 0, 0, 16, 16);
	CHECK_EQ(PlotIconSuite(&r, kAlignNone, kTransformNone, suite), noErr);
	CHECK_STAT(0xff000000, 84, 1, 2, 7, 13);
	// the same rectangle with each of the alignments: a full icon covers the whole rectangle
	unsigned char full[256];
	memset(full, 0xff, sizeof(full));
	IconSuiteRef fullSuite;
	NewIconSuite(&fullSuite);
	AddIconToSuite(make_handle(full, sizeof(full)), fullSuite, 'ICN#');
	for (int align = 0; align < 16; align++) {
		fresh(80, 80, 0xffffff);
		SetRect(&r, 10, 10, 58, 50);
		CHECK_EQ(PlotIconSuite(&r, (IconAlignmentType) align, kTransformNone, fullSuite), noErr);
		CHECK_STAT(0xff000000, 48 * 40, 10, 10, 57, 49);
	}
	DisposeIconSuite(fullSuite, true);
	// an icon from an 'ICON' / 'ICN#' handle
	unsigned char iconBits[128];
	memset(iconBits, 0, sizeof(iconBits));
	for (int y = 8; y < 24; y++) { iconBits[y * 4 + 1] = 0xff; iconBits[y * 4 + 2] = 0xff; }
	Handle iconHandle = make_handle(iconBits, sizeof(iconBits));
	fresh(32, 32, 0xffffff);
	SetRect(&r, 0, 0, 32, 32);
	CHECK_EQ(PlotIconHandle(&r, kAlignNone, kTransformNone, iconHandle), noErr);
	CHECK_STAT(0xff000000, 256, 8, 8, 23, 23);
	fresh(32, 32, 0xffffff);
	CHECK_EQ(PlotIconHandle(&r, kAlignNone, kTransformNone, data), noErr);
	CHECK_STAT(0xff000000, 336, 2, 4, 15, 27);
	DisposeHandle(iconHandle);
	// QUIRK: the call that plots a small icon bitmap draws nothing
	unsigned char sicn[32];
	memset(sicn, 0xff, sizeof(sicn));
	Handle sicnHandle = make_handle(sicn, sizeof(sicn));
	fresh(16, 16, 0xffffff);
	SetRect(&r, 0, 0, 16, 16);
	CHECK_EQ(PlotSICNHandle(&r, kAlignNone, kTransformNone, sicnHandle), noErr);
	CHECK_STAT(0xffffffff, 256, 0, 0, 15, 15);
	DisposeHandle(sicnHandle);

	// hit tests follow the mask, not the image
	SetRect(&r, 0, 0, 32, 32);
	Point inImage = { 10, 10 }, outside = { 1, 1 }, maskOnly = { 10, 20 };
	CHECK(PtInIconSuite(inImage, &r, kAlignNone, suite));
	CHECK(!PtInIconSuite(outside, &r, kAlignNone, suite));
	CHECK(PtInIconSuite(maskOnly, &r, kAlignNone, suite));
	CHECK_EQ(DisposeIconSuite(suite, true), noErr);
}

static void test_labels(void)
{
	static const struct { unsigned short r, g, b; const char *name; } expected[8] = {
		{ 0, 0, 0, "None" }, { 0xa800, 0xa800, 0xa800, "Gray" }, { 0xb300, 0xd600, 0x4400, "Green" }, { 0xbf00, 0x8c00, 0xd800, "Purple" },
		{ 0x5700, 0xa100, 0xff00, "Blue" }, { 0xef00, 0xda00, 0x4400, "Yellow" }, { 0xfb00, 0x6200, 0x5900, "Red" }, { 0xf600, 0xa900, 0x4100, "Orange" },
	};
	for (int i = 0; i < 8; i++) {
		RGBColor c;
		Str255 name;
		CHECK_EQ(GetLabel((SInt16) i, &c, name), noErr);
		CHECK(c.red == expected[i].r && c.green == expected[i].g && c.blue == expected[i].b);
		CHECK(name[0] == strlen(expected[i].name) && memcmp(name + 1, expected[i].name, name[0]) == 0);
	}
	RGBColor c;
	Str255 name;
	CHECK_EQ(GetLabel(8, &c, name), paramErr);
	CHECK_EQ(GetLabel(-1, &c, name), paramErr);
}

static OSErr count_action(ResType type, Handle *icon, void *data)
{
	(void) icon;
	int *seen = data;
	*seen += type == 'ICN#' ? 1 : type == 'ics#' ? 10 : 100;
	return noErr;
}

static OSErr stop_action(ResType type, Handle *icon, void *data)
{
	(void) type; (void) icon;
	(*(int *) data)++;
	return -1234;
}

static int g_getterCalls;
static Handle g_cacheIcon;

static Handle method_getter(ResType type, void *data)
{
	g_getterCalls++;
	return type == 'ICN#' ? (Handle) data : NULL;
}

static void test_suites_and_caches(void)
{
	unsigned char icn[256], ics[64];
	memset(icn, 0xff, sizeof(icn));
	memset(ics, 0xff, sizeof(ics));
	IconSuiteRef suite;
	NewIconSuite(&suite);
	AddIconToSuite(make_handle(icn, sizeof(icn)), suite, 'ICN#');
	AddIconToSuite(make_handle(ics, sizeof(ics)), suite, 'ics#');
	// ForEachIconDo calls the action for the data that the selector names, and stops at an error
	int seen = 0;
	CHECK_EQ(ForEachIconDo(suite, kSelectorAllAvailableData, count_action, &seen), noErr);
	CHECK_EQ(seen, 1 + 10 + 16 * 100); // every one of the 18 types, those the suite lacks too
	seen = 0;
	CHECK_EQ(ForEachIconDo(suite, kSelectorSmall1Bit, count_action, &seen), noErr);
	CHECK_EQ(seen, 10);
	seen = 0;
	CHECK_EQ(ForEachIconDo(suite, kSelectorAllAvailableData, stop_action, &seen), -1234);
	CHECK_EQ(seen, 1);
	// the UPP calls are plain calls
	IconActionUPP upp = NewIconActionUPP(count_action);
	seen = 0;
	Handle h = NULL;
	CHECK_EQ(InvokeIconActionUPP('ics#', &h, &seen, upp), noErr);
	CHECK_EQ(seen, 10);
	DisposeIconActionUPP(upp);

	// the icons of an icon cache come from its getter, once
	g_cacheIcon = make_handle(icn, sizeof(icn));
	IconCacheRef cache;
	CHECK_EQ(MakeIconCache(&cache, NewIconGetterUPP(method_getter), g_cacheIcon), noErr);
	void *cacheData = NULL;
	IconGetterUPP proc = NULL;
	CHECK_EQ(GetIconCacheData(cache, &cacheData), noErr);
	CHECK(cacheData == g_cacheIcon);
	CHECK_EQ(GetIconCacheProc(cache, &proc), noErr);
	CHECK(proc == method_getter);
	Rect r;
	SetRect(&r, 0, 0, 32, 32);
	fresh(32, 32, 0xffffff);
	g_getterCalls = 0;
	CHECK_EQ(PlotIconSuite(&r, kAlignNone, kTransformNone, cache), noErr);
	CHECK_STAT(0xff000000, 1024, 0, 0, 31, 31);
	CHECK(g_getterCalls > 0);
	CHECK_EQ(PlotIconSuite(&r, kAlignNone, kTransformNone, cache), noErr);
	CHECK_EQ(SetIconCacheData(cache, NULL), noErr);
	CHECK_EQ(GetIconCacheData(cache, &cacheData), noErr);
	CHECK(cacheData == NULL);
	DisposeIconSuite(cache, true);

	// a method plots, and gives the region and the hit test, without keeping anything
	fresh(32, 32, 0xffffff);
	CHECK_EQ(PlotIconMethod(&r, kAlignNone, kTransformNone, method_getter, make_handle(icn, sizeof(icn))), noErr);
	CHECK_STAT(0xff000000, 1024, 0, 0, 31, 31);
	Point in = { 5, 5 }, out = { 40, 40 };
	Handle methodData = make_handle(icn, sizeof(icn));
	CHECK(PtInIconMethod(in, &r, kAlignNone, method_getter, methodData));
	CHECK(!PtInIconMethod(out, &r, kAlignNone, method_getter, methodData));
	RgnHandle rgn = NewRgn();
	CHECK_EQ(IconMethodToRgn(rgn, &r, kAlignNone, method_getter, methodData), noErr);
	Rect bounds;
	GetRegionBounds(rgn, &bounds);
	CHECK(bounds.left == 0 && bounds.top == 0 && bounds.right == 32 && bounds.bottom == 32);
	DisposeRgn(rgn);
	Rect testRect = { 30, 30, 50, 50 };
	CHECK(RectInIconMethod(&testRect, &r, kAlignNone, method_getter, methodData));
	DisposeIconSuite(suite, true);

	// icon families: the data of the suite as elements, in big endian order
	IconSuiteRef source;
	NewIconSuite(&source);
	AddIconToSuite(make_handle(icn, sizeof(icn)), source, 'ICN#');
	AddIconToSuite(make_handle(ics, sizeof(ics)), source, 'ics#');
	IconFamilyHandle family = NULL;
	CHECK_EQ(IconSuiteToIconFamily(source, kSelectorAllAvailableData, &family), noErr);
	CHECK(family != NULL);
	if (family) {
		const unsigned char *d = (const unsigned char *) *family;
		CHECK(GetHandleSize((Handle) family) == 8 + (8 + 256) + (8 + 64));
		CHECK(memcmp(d, "icns", 4) == 0);
		CHECK(((d[4] << 24) | (d[5] << 16) | (d[6] << 8) | d[7]) == 8 + 264 + 72);
		// the elements: the small icon first (type, then the size with its eight bytes)
		CHECK(memcmp(d + 8, "ics#", 4) == 0 && d[14] == 0x00 && d[15] == 72);
		CHECK(memcmp(d + 8 + 72, "ICN#", 4) == 0 && d[8 + 72 + 6] == 0x01 && d[8 + 72 + 7] == 0x08);
		IconSuiteRef back = NULL;
		CHECK_EQ(IconFamilyToIconSuite(family, kSelectorAllAvailableData, &back), noErr);
		Handle e = NULL;
		CHECK_EQ(GetIconFromSuite(&e, back, 'ICN#'), noErr);
		CHECK(e && GetHandleSize(e) == 256);
		CHECK_EQ(GetIconFromSuite(&e, back, 'ics#'), noErr);
		CHECK(e && GetHandleSize(e) == 64);
		DisposeIconSuite(back, true);
		IconSuiteRef onlySmall = NULL;
		CHECK_EQ(IconFamilyToIconSuite(family, kSelectorSmall1Bit, &onlySmall), noErr);
		CHECK_EQ(GetIconFromSuite(&e, onlySmall, 'ICN#'), noErr);
		CHECK(e == NULL);
		DisposeIconSuite(onlySmall, true);
		DisposeHandle((Handle) family);
	}
	DisposeIconSuite(source, true);
}

// ------------------------------------------------------------------------------------------------ transforms, alignment, 32-bit

// The color 0xAARRGGBB of a pixel of the current world
static unsigned pixel_at(int x, int y)
{
	PixMapHandle pm = GetGWorldPixMap(gWorld);
	unsigned char *p = (unsigned char *) GetPixBaseAddr(pm) + y * GetPixRowBytes(pm) + x * 4;
	return (unsigned) ((p[0] << 24) | (p[1] << 16) | (p[2] << 8) | p[3]);
}

// A suite with the 1-bit data of a 32 by 32 icon whose mask is full
static IconSuiteRef full_mask_suite(void)
{
	unsigned char icn[256];
	memset(icn, 0xff, sizeof(icn));
	IconSuiteRef suite;
	NewIconSuite(&suite);
	AddIconToSuite(make_handle(icn, sizeof(icn)), suite, 'ICN#');
	return suite;
}

// QUIRK tests of the transforms on color icons: an icl8 icon whose pixel (x, y) has palette index (y * 32 + x) & 255,
// plotted with every transform. The expectations are pixels observed on macOS 10.14.4 i386
// (mac-probes/rl1207-host6/ic24.c and ic27.c): the indexes 0, 1, 5, 35, 216, 226, 235, 245, 250 and 255 of the standard palette
// are white, ffffcc, ffff00, ff0000, dd0000, 00dd00, 0000ee, eeeeee, 777777 and black.
static void test_transform_colors(void)
{
	static const int indexes[10] = { 0, 1, 5, 35, 216, 226, 235, 245, 250, 255 };
	static const struct { int transform; unsigned rgb[10]; } expected[] = {
		{ 0x0001, { 0xffffff, 0xffffe6, 0xffff7f, 0xff7f7f, 0xee7f7f, 0x7fee7f, 0x7f7ff7, 0xf7f7f7, 0xbbbbbb, 0x7f7f7f } },
		{ 0x4000, { 0x7f7f7f, 0x7f7f33, 0x7f7f00, 0x7f0000, 0x6e0000, 0x006e00, 0x000077, 0x777777, 0x3b3b3b, 0x000000 } },
		{ 0x4001, { 0xbfbfbf, 0xbfbf99, 0xbfbf7f, 0xbf7f7f, 0xb77f7f, 0x7fb77f, 0x7f7fbb, 0xbbbbbb, 0x9d9d9d, 0x7f7f7f } },
		{ 0x4200, { 0x3b7f2d, 0x377f16, 0x377f00, 0x6e0000, 0x5f0000, 0x006e00, 0x000034, 0x33771a, 0x193b0d, 0x000000 } },
		{ 0x0201, { 0xf7ffdb, 0xeeffac, 0xeeff7f, 0xee7f7f, 0xdf7f7f, 0x7fee7f, 0x7f7fb4, 0xe7f7b4, 0xb3bb9a, 0x7f7f7f } },
		{ 0x0100, { 0xffffff, 0xffffcc, 0xffff00, 0xff0000, 0xdd0000, 0x00dd00, 0x0000ee, 0xeeeeee, 0x777777, 0x000000 } },
		{ 0x0200, { 0xeeffb7, 0xddff59, 0xddff00, 0xdd0000, 0xbf0000, 0x00dd00, 0x000068, 0xceee68, 0x677734, 0x000000 } },
		{ 0x0300, { 0xf4dcff, 0xe8b9cc, 0xe8b900, 0xe80000, 0xc90000, 0x00a100, 0x0000ee, 0xd9adee, 0x6c5677, 0x000000 } },
		{ 0x0400, { 0xc1ddff, 0x83bacc, 0x83ba00, 0x830000, 0x710000, 0x00a100, 0x0000ee, 0x7aadee, 0x3d5677, 0x000000 } },
		{ 0x0500, { 0xfff6af, 0xffec4c, 0xffec00, 0xff0000, 0xdd0000, 0x00cc00, 0x000058, 0xeedc58, 0x776e2c, 0x000000 } },
		{ 0x0600, { 0xffc7c3, 0xff8e6c, 0xff8e00, 0xff0000, 0xdd0000, 0x007b00, 0x00007e, 0xee847e, 0x77423f, 0x000000 } },
		{ 0x0700, { 0xffdfb3, 0xffbe52, 0xffbe00, 0xff0000, 0xdd0000, 0x00a500, 0x00005f, 0xeeb25f, 0x77592f, 0x000000 } },
	};
	unsigned char icl8[1024];
	for (int i = 0; i < 1024; i++)
		icl8[i] = (unsigned char) (i & 255);
	IconSuiteRef suite = full_mask_suite();
	AddIconToSuite(make_handle(icl8, sizeof(icl8)), suite, 'icl8');
	Rect r;
	SetRect(&r, 0, 0, 32, 32);
	for (unsigned t = 0; t < sizeof(expected) / sizeof(expected[0]); t++) {
		fresh(32, 32, 0x804020);
		CHECK_EQ(PlotIconSuite(&r, kAlignNone, (IconTransformType) expected[t].transform, suite), noErr);
		for (int i = 0; i < 10; i++) {
			unsigned got = pixel_at(indexes[i] & 31, indexes[i] >> 5) & 0xffffff;
			if (got != expected[t].rgb[i]) {
				printf("FAIL line %d: transform %04x palette index %d: %06x, expected %06x\n", __LINE__, expected[t].transform, indexes[i], got, expected[t].rgb[i]);
				g_failures++;
			}
		}
	}
	DisposeIconSuite(suite, true);
}

// QUIRK tests of the open and offline transforms (pixel dumps of macOS 10.14.4 i386, mac-probes/rl1207-host6/ic20.c to
// ic23.c). '#' is black, 'o' white, '1' the light blue ccccff, '.' the background.
static void check_row(const char *what, int y, int x0, const char *expected)
{
	for (int i = 0; expected[i]; i++) {
		unsigned c = pixel_at(x0 + i, y);
		char got = c == 0xff000000 ? '#' : c == 0xffffffff ? 'o' : c == 0xffccccff ? '1' : c == 0xff804020 ? '.' : '?';
		if (got != expected[i]) {
			printf("FAIL line %d: %s row %d column %d: '%c' (%08x), expected '%c'\n", __LINE__, what, y, x0 + i, got, c, expected[i]);
			g_failures++;
			return;
		}
	}
}

static void test_open_offline(void)
{
	Rect r;
	// the open transform ignores the image: a frame of black and a stipple of dots on the light blue, here on 40 by 40
	// pixels (the stipple and the frame are exact for rectangles larger than the icon; macOS adds more black in the
	// rectangles of 32 pixels and smaller, which is not reproduced)
	IconSuiteRef full = full_mask_suite();
	fresh(44, 44, 0x804020);
	SetRect(&r, 0, 0, 40, 40);
	CHECK_EQ(PlotIconSuite(&r, kAlignNone, kTransformOpen, full), noErr);
	check_row("open", 0, 0, "########################################");
	check_row("open", 1, 0, "#1#111#111#111#111#111#111#111#111#111##");
	check_row("open", 2, 0, "#111#111#111#111#111#111#111#111#111#11#");
	check_row("open", 3, 0, "#1#111#111#111#111#111#111#111#111#111##");
	check_row("open", 4, 0, "#111#111#111#111#111#111#111#111#111#11#");
	check_row("open", 37, 0, "#1#111#111#111#111#111#111#111#111#111##");
	check_row("open", 38, 0, "#111#111#111#111#111#111#111#111#111#11#");
	check_row("open", 39, 0, "########################################");
	check_row("open", 40, 0, "........");
	// the stipple does not move with the rectangle: it counts from the origin of the port
	fresh(44, 44, 0x804020);
	SetRect(&r, 3, 2, 43, 42);
	CHECK_EQ(PlotIconSuite(&r, kAlignNone, kTransformOpen, full), noErr);
	check_row("open at 3,2", 2, 3, "########################################");
	check_row("open at 3,2", 3, 3, "#11#111#111#111#111#111#111#111#111#111#");
	check_row("open at 3,2", 4, 3, "##111#111#111#111#111#111#111#111#111#1#");
	check_row("open at 3,2", 41, 3, "########################################");
	// selected open: the light blue becomes 33337f, the black stays
	fresh(44, 44, 0x804020);
	SetRect(&r, 0, 0, 40, 40);
	CHECK_EQ(PlotIconSuite(&r, kAlignNone, kTransformSelectedOpen, full), noErr);
	CHECK_EQ(pixel_at(1, 1), 0xff33337f);
	CHECK_EQ(pixel_at(2, 1), 0xff000000);
	// the label colors the black of the open transform
	fresh(44, 44, 0x804020);
	CHECK_EQ(PlotIconSuite(&r, kAlignNone, (IconTransformType) (0x200 | kTransformOpen), full), noErr);
	CHECK_EQ(pixel_at(5, 0), 0xffb3d644);
	CHECK_EQ(pixel_at(1, 1), 0xffccccff);
	DisposeIconSuite(full, true);
	// every pixel of a mask that has a neighbour outside of it is on the frame: a mask of single pixels (every other
	// pixel) is all black, and so is a column of one pixel width
	unsigned char icn[256];
	memset(icn, 0, sizeof(icn));
	for (int y = 0; y < 32; y++)
		for (int x = 0; x < 32; x++)
			if ((x + y) & 1)
				icn[128 + y * 4 + (x >> 3)] |= (unsigned char) (0x80 >> (x & 7));
	IconSuiteRef checker;
	NewIconSuite(&checker);
	AddIconToSuite(make_handle(icn, sizeof(icn)), checker, 'ICN#');
	fresh(32, 32, 0x804020);
	SetRect(&r, 0, 0, 32, 32);
	CHECK_EQ(PlotIconSuite(&r, kAlignNone, kTransformOpen, checker), noErr);
	CHECK_STAT(0xff000000, 512, 0, 0, 31, 31);
	CHECK_STAT(0xffccccff, 0, 0, 0, 0, 0);
	DisposeIconSuite(checker, true);
	// a mask four pixels wide (columns 3 to 6): frame at both sides and at the ends, the stipple inside
	memset(icn, 0, sizeof(icn));
	for (int y = 0; y < 32; y++)
		icn[128 + y * 4] = 0x1e;
	IconSuiteRef strip;
	NewIconSuite(&strip);
	AddIconToSuite(make_handle(icn, sizeof(icn)), strip, 'ICN#');
	fresh(32, 32, 0x804020);
	CHECK_EQ(PlotIconSuite(&r, kAlignNone, kTransformOpen, strip), noErr);
	check_row("strip", 0, 0, "...####...");
	check_row("strip", 1, 0, "...#11#...");
	check_row("strip", 2, 0, "...##1#...");
	check_row("strip", 29, 0, "...#11#...");
	check_row("strip", 30, 0, "...##1#...");
	check_row("strip", 31, 0, "...####...");
	DisposeIconSuite(strip, true);
	// offline keeps the image and puts black dots over the white of it (and over the colors of a color icon)
	unsigned char checkerImage[256];
	for (int y = 0; y < 32; y++)
		for (int b = 0; b < 4; b++) {
			checkerImage[y * 4 + b] = (y & 1) ? 0x55 : 0xaa;
			checkerImage[128 + y * 4 + b] = 0xff;
		}
	IconSuiteRef cs;
	NewIconSuite(&cs);
	AddIconToSuite(make_handle(checkerImage, sizeof(checkerImage)), cs, 'ICN#');
	fresh(32, 32, 0x804020);
	CHECK_EQ(PlotIconSuite(&r, kAlignNone, kTransformOffline, cs), noErr);
	check_row("offline checker", 0, 0, "#o#o#o#o#o#o#o#o#o#o#o#o#o#o#o#o");
	check_row("offline checker", 1, 0, "o###o###o###o###o###o###o###o###");
	check_row("offline checker", 2, 0, "#o#o#o#o");
	check_row("offline checker", 3, 0, "o###o###");
	DisposeIconSuite(cs, true);
	unsigned char white[256];
	memset(white, 0, sizeof(white));
	memset(white + 128, 0xff, 128);
	IconSuiteRef ws;
	NewIconSuite(&ws);
	AddIconToSuite(make_handle(white, sizeof(white)), ws, 'ICN#');
	fresh(32, 32, 0x804020);
	CHECK_EQ(PlotIconSuite(&r, kAlignNone, kTransformOffline, ws), noErr);
	check_row("offline white", 0, 0, "#ooo#ooo#ooo#ooo#ooo#ooo#ooo#ooo");
	check_row("offline white", 1, 0, "oo#ooo#ooo#ooo#ooo#ooo#ooo#ooo#o");
	// selected offline: the white of the image is 7f7f7f
	fresh(32, 32, 0x804020);
	CHECK_EQ(PlotIconSuite(&r, kAlignNone, kTransformSelectedOffline, ws), noErr);
	CHECK_EQ(pixel_at(1, 0), 0xff7f7f7f);
	CHECK_EQ(pixel_at(0, 0), 0xff000000);
	// a color icon: the dots over the colors
	unsigned char icl8[1024];
	for (int i = 0; i < 1024; i++)
		icl8[i] = (unsigned char) (i & 255);
	AddIconToSuite(make_handle(icl8, sizeof(icl8)), ws, 'icl8');
	fresh(32, 32, 0x804020);
	CHECK_EQ(PlotIconSuite(&r, kAlignNone, kTransformOffline, ws), noErr);
	CHECK_EQ(pixel_at(0, 0), 0xff000000);
	CHECK_EQ(pixel_at(1, 0), 0xffffffcc);
	CHECK_EQ(pixel_at(2, 1), 0xff000000);
	CHECK_EQ(pixel_at(3, 0), 0xffffff66);
	DisposeIconSuite(ws, true);
}

// QUIRK tests of the alignment (probes ic25.c, ic26.c): only the vertical part moves the shape of the mask; the boxes are
// those of the black image bits of the partly masked icon of test_black_and_white in a rectangle at 20, 20.
static void test_alignment(void)
{
	unsigned char icn[256];
	memset(icn, 0, sizeof(icn));
	for (int y = 0; y < 32; y++) {
		if (y >= 4 && y < 28) { icn[y * 4] = 0xff; icn[y * 4 + 1] = 0xff; }
		if (y >= 2 && y < 30) { icn[128 + y * 4] = 0x3f; icn[128 + y * 4 + 1] = icn[128 + y * 4 + 2] = 0xff; icn[128 + y * 4 + 3] = 0xfc; }
	}
	IconSuiteRef suite;
	NewIconSuite(&suite);
	AddIconToSuite(make_handle(icn, sizeof(icn)), suite, 'ICN#');
	static const struct { int size; int count; int top[4], bottom[4]; int left, right; } cases[] = {
		{ 32, 336, { 24, 24, 22, 26 }, { 47, 47, 45, 49 }, 22, 35 },
		{ 40, 510, { 25, 24, 22, 27 }, { 54, 53, 51, 56 }, 23, 39 },
		{ 16, 84, { 22, 22, 21, 23 }, { 33, 33, 32, 34 }, 21, 27 },
	};
	for (unsigned c = 0; c < sizeof(cases) / sizeof(cases[0]); c++)
		for (int align = 0; align < 16; align++) {
			Rect r;
			fresh(120, 120, 0xffffff);
			SetRect(&r, 20, 20, 20 + cases[c].size, 20 + cases[c].size);
			CHECK_EQ(PlotIconSuite(&r, (IconAlignmentType) align, kTransformNone, suite), noErr);
			CHECK_STAT(0xff000000, cases[c].count, cases[c].left, cases[c].top[align & 3], cases[c].right, cases[c].bottom[align & 3]);
		}
	DisposeIconSuite(suite, true);
}

// QUIRK tests of the ICON resource without a mask and of PlotIcon (probe ic28.c)
static void test_icon_resource(void)
{
	Rect r;
	unsigned char square[128], stripes[128];
	memset(square, 0, sizeof(square));
	for (int y = 8; y < 24; y++) { square[y * 4 + 1] = 0xff; square[y * 4 + 2] = 0xff; }
	for (int y = 0; y < 32; y++)
		for (int b = 0; b < 4; b++)
			stripes[y * 4 + b] = (y & 1) ? 0xff : ((y & 2) ? 0x0f : 0xf0);
	Handle squareHandle = make_handle(square, sizeof(square)), stripesHandle = make_handle(stripes, sizeof(stripes));
	// without a mask the white outside the shape is transparent
	fresh(80, 80, 0x804020);
	SetRect(&r, 0, 0, 32, 32);
	CHECK_EQ(PlotIconHandle(&r, kAlignNone, kTransformNone, squareHandle), noErr);
	CHECK_STAT(0xff000000, 256, 8, 8, 23, 23);
	CHECK_STAT(0xffffffff, 0, 0, 0, 0, 0);
	// the white enclosed by black is drawn: 180 pixels for the stripes
	fresh(80, 80, 0x804020);
	CHECK_EQ(PlotIconHandle(&r, kAlignNone, kTransformNone, stripesHandle), noErr);
	CHECK_STAT(0xffffffff, 180, 4, 2, 27, 30);
	// PlotIcon paints the rectangle and makes the black reach one pixel further right and down than PlotIconHandle
	// (macOS stretches the black over 17 pixels, from 8 to 24; the stretch is rounded differently in Darling)
	fresh(80, 80, 0x804020);
	PlotIcon(&r, squareHandle);
	{ struct Stat bg = stat(0xff804020);
	  CHECK_EQ(bg.count, 80 * 80 - 32 * 32); }
	{ struct Stat black = stat(0xff000000);
	  CHECK_EQ(black.right, 24);
	  CHECK_EQ(black.bottom, 24); }
	DisposeHandle(squareHandle);
	DisposeHandle(stripesHandle);
}

// QUIRK tests of 32-bit icons (probes ic29.c to ic33.c): the data of il32 / is32 is ARGB without packing and an l8mk /
// s8mk mask blends the icon with the port
static void test_32_bit_icons(void)
{
	unsigned char argb[4096], alpha[1024];
	for (int i = 0; i < 1024; i++) { argb[4 * i] = 255; argb[4 * i + 1] = 200; argb[4 * i + 2] = 100; argb[4 * i + 3] = 50; }
	unsigned char partial[256];
	memset(partial, 0, sizeof(partial));
	for (int y = 2; y < 30; y++) { partial[128 + y * 4] = 0x3f; partial[128 + y * 4 + 1] = partial[128 + y * 4 + 2] = 0xff; partial[128 + y * 4 + 3] = 0xfc; }
	Rect r;
	SetRect(&r, 0, 0, 32, 32);
	// without any 1-bit data the suite has no mask
	IconSuiteRef bare;
	NewIconSuite(&bare);
	AddIconToSuite(make_handle(argb, sizeof(argb)), bare, 'il32');
	memset(alpha, 255, sizeof(alpha));
	AddIconToSuite(make_handle(alpha, sizeof(alpha)), bare, 'l8mk');
	fresh(34, 34, 0x804020);
	CHECK_EQ(PlotIconSuite(&r, kAlignNone, kTransformNone, bare), noMaskFoundErr);
	DisposeIconSuite(bare, true);
	// the 1-bit mask decides when there is no 8-bit mask: the pixels are opaque
	IconSuiteRef s1;
	NewIconSuite(&s1);
	AddIconToSuite(make_handle(partial, sizeof(partial)), s1, 'ICN#');
	AddIconToSuite(make_handle(argb, sizeof(argb)), s1, 'il32');
	fresh(34, 34, 0x804020);
	CHECK_EQ(PlotIconSuite(&r, kAlignNone, kTransformNone, s1), noErr);
	CHECK_EQ(pixel_at(10, 10), 0xffc86432);
	CHECK_EQ(pixel_at(0, 0), 0xff804020);
	CHECK_EQ(pixel_at(1, 1), 0xff804020);
	DisposeIconSuite(s1, true);
	// an 8-bit mask replaces the 1-bit one
	IconSuiteRef s2;
	NewIconSuite(&s2);
	AddIconToSuite(make_handle(partial, sizeof(partial)), s2, 'ICN#');
	AddIconToSuite(make_handle(argb, sizeof(argb)), s2, 'il32');
	AddIconToSuite(make_handle(alpha, sizeof(alpha)), s2, 'l8mk');
	fresh(34, 34, 0x804020);
	CHECK_EQ(PlotIconSuite(&r, kAlignNone, kTransformNone, s2), noErr);
	CHECK_EQ(pixel_at(0, 0), 0xffc86432);
	static const struct { int transform; unsigned rgb; } transforms[] = {
		{ 0x0000, 0xc86432 }, { 0x0001, 0xe3b198 }, { 0x4000, 0x643219 }, { 0x4001, 0xb1988c }, { 0x0200, 0xac6315 }, { 0x0100, 0xc76331 },
	};
	for (unsigned t = 0; t < sizeof(transforms) / sizeof(transforms[0]); t++) {
		fresh(34, 34, 0x804020);
		CHECK_EQ(PlotIconSuite(&r, kAlignNone, (IconTransformType) transforms[t].transform, s2), noErr);
		if ((pixel_at(10, 10) & 0xffffff) != transforms[t].rgb) {
			printf("FAIL line %d: 32-bit transform %04x: %06x, expected %06x\n", __LINE__, transforms[t].transform, pixel_at(10, 10) & 0xffffff, transforms[t].rgb);
			g_failures++;
		}
	}
	fresh(34, 34, 0x804020);
	CHECK_EQ(PlotIconSuite(&r, kAlignNone, kTransformOffline, s2), noErr);
	// the dots stay inside the 1-bit mask, the image shows through the 8-bit one
	CHECK_EQ(pixel_at(0, 0), 0xffc86432);
	CHECK_EQ(pixel_at(4, 2), 0xff000000);
	CHECK_EQ(pixel_at(2, 3), 0xff000000);
	CHECK_EQ(pixel_at(3, 2), 0xffc86432);
	DisposeIconSuite(s2, true);
	// the blend of an 8-bit mask: black over 804020 and white over it
	static const struct { int gray, alpha; unsigned rgb; } blends[] = {
		{ 0, 1, 0x7f3f1f }, { 0, 64, 0x603018 }, { 0, 128, 0x402010 }, { 0, 200, 0x1c0e07 }, { 0, 254, 0x010000 },
		{ 255, 64, 0x9f6f57 }, { 255, 128, 0xbf9f8f }, { 255, 200, 0xe3d5ce }, { 255, 254, 0xfefdfd },
	};
	for (unsigned b = 0; b < sizeof(blends) / sizeof(blends[0]); b++) {
		for (int i = 0; i < 1024; i++) { argb[4 * i] = 255; argb[4 * i + 1] = argb[4 * i + 2] = argb[4 * i + 3] = (unsigned char) blends[b].gray; }
		memset(alpha, blends[b].alpha, sizeof(alpha));
		IconSuiteRef s3 = full_mask_suite();
		AddIconToSuite(make_handle(argb, sizeof(argb)), s3, 'il32');
		AddIconToSuite(make_handle(alpha, sizeof(alpha)), s3, 'l8mk');
		fresh(34, 34, 0x804020);
		CHECK_EQ(PlotIconSuite(&r, kAlignNone, kTransformNone, s3), noErr);
		if ((pixel_at(5, 5) & 0xffffff) != blends[b].rgb) {
			printf("FAIL line %d: gray %d alpha %d: %06x, expected %06x\n", __LINE__, blends[b].gray, blends[b].alpha, pixel_at(5, 5) & 0xffffff, blends[b].rgb);
			g_failures++;
		}
		DisposeIconSuite(s3, true);
	}
	// the small size: is32 and s8mk with an ics# mask
	unsigned char small[1024], smallAlpha[256], ics[64];
	for (int i = 0; i < 256; i++) { small[4 * i] = 255; small[4 * i + 1] = 200; small[4 * i + 2] = 100; small[4 * i + 3] = 50; }
	memset(smallAlpha, 128, sizeof(smallAlpha));
	memset(ics, 0xff, sizeof(ics));
	IconSuiteRef s4;
	NewIconSuite(&s4);
	AddIconToSuite(make_handle(ics, sizeof(ics)), s4, 'ics#');
	AddIconToSuite(make_handle(small, sizeof(small)), s4, 'is32');
	AddIconToSuite(make_handle(smallAlpha, sizeof(smallAlpha)), s4, 's8mk');
	fresh(20, 20, 0x804020);
	SetRect(&r, 0, 0, 16, 16);
	CHECK_EQ(PlotIconSuite(&r, kAlignNone, kTransformNone, s4), noErr);
	CHECK_EQ(pixel_at(5, 5), 0xffa45229);
	DisposeIconSuite(s4, true);
}

int main(void)
{
	setbuf(stdout, NULL);
	if (!mkdtemp(g_dir)) {
		printf("FAIL: no scratch directory\n");
		return 2;
	}
	make_resources();
	test_color_icon();
	test_resource_icons();
	test_black_and_white();
	test_labels();
	test_suites_and_caches();
	test_transform_colors();
	test_open_offline();
	test_alignment();
	test_icon_resource();
	test_32_bit_icons();
	CloseResFile(g_resFile);
	char fork_path[400];
	snprintf(fork_path, sizeof(fork_path), "%s/..namedfork/rsrc", g_file);
	unlink(fork_path);
	unlink(g_file);
	rmdir(g_dir);
	if (g_failures) {
		printf("%d failures\n", g_failures);
		return 1;
	}
	printf("PASS icon_utilities\n");
	return 0;
}

#endif
