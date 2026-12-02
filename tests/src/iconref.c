// Copyright (C) 2026 Lubos Dolezel
//
// IconRef (Icon Services): reference counted icon objects found by type, registered from icon families and icon
// files, converted to families, overridden and composed, and drawn into a CGContext (and, on 32-bit, into a
// QuickDraw port). Expectations are the documented contract and the black-box observations on macOS 10.14.4 (i386 and
// x86_64) that the QUIRK comments of the implementation name (probes in vd-upstream/mac-probes/rl1207-host6, ir1.c to
// ir9.c). Icons used here are made from legacy data: a 32 by 32 icon whose left half is black and right half white
// with a full mask ('ICN#' and 'icl8'), and its 16 by 16 sibling ('ics#', 'ics8').
// Reference: Icon Services and Utilities (Icons.h, IconsCore.h names), Imaging With QuickDraw (Icon Utilities).
#include <ApplicationServices/ApplicationServices.h>
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/xattr.h>

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)
#define CHECK_EQ(a, b) do { long _a = (long) (a), _b = (long) (b); if (_a != _b) { printf("FAIL line %d: %s == %ld, expected %ld\n", __LINE__, #a, _a, _b); g_failures++; } } while (0)

enum { kNoDataErr = -2582 };

static unsigned owners(IconRef r)
{
	UInt16 o = 0xffff;
	if (GetIconRefOwners(r, &o) != noErr)
		return 0xffff;
	return o;
}

// ------------------------------------------------------------------------------------------------------ families

static unsigned char *put(unsigned char *p, const char *t, const unsigned char *d, int n)
{
	int s = n + 8;
	memcpy(p, t, 4);
	p[4] = (unsigned char) (s >> 24); p[5] = (unsigned char) (s >> 16); p[6] = (unsigned char) (s >> 8); p[7] = (unsigned char) s;
	if (d) memcpy(p + 8, d, n);
	return p + s;
}

// The family of the legacy icon; salt changes a byte that does not show, so equal salts make equal data
static IconFamilyHandle make_family(int salt)
{
	unsigned char icn[256], icl8[1024], ics[64], ics8[256];
	for (int y = 0; y < 32; y++) for (int x = 0; x < 4; x++) icn[y * 4 + x] = x < 2 ? 0xff : 0;
	memset(icn + 128, 0xff, 128);
	for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) icl8[y * 32 + x] = x < 16 ? 255 : 0;
	for (int y = 0; y < 16; y++) for (int x = 0; x < 2; x++) ics[y * 2 + x] = x < 1 ? 0xff : 0;
	memset(ics + 32, 0xff, 32);
	for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) ics8[y * 16 + x] = x < 8 ? 255 : 0;
	int total = 8 + 8 + 256 + 8 + 1024 + 8 + 64 + 8 + 256;
	IconFamilyHandle h = (IconFamilyHandle) NewHandleClear(total);
	unsigned char *p = (unsigned char *) *h;
	memcpy(p, "icns", 4); p[4] = (unsigned char) (total >> 24); p[5] = (unsigned char) (total >> 16); p[6] = (unsigned char) (total >> 8); p[7] = (unsigned char) total;
	p += 8;
	p = put(p, "ICN#", icn, 256); p = put(p, "icl8", icl8, 1024); p = put(p, "ics#", ics, 64); p = put(p, "ics8", ics8, 256);
	((unsigned char *) *h)[8 + 8 + 5] ^= (unsigned char) salt; // inside the ICN# data, which is the 32-bit rows' left half
	((unsigned char *) *h)[8 + 8 + 128 + 5] ^= 0; // keep the mask
	return h;
}

static IconFamilyHandle empty_family(void)
{
	IconFamilyHandle h = (IconFamilyHandle) NewHandleClear(8);
	memcpy((void *) *h, "icns", 4);
	((unsigned char *) *h)[7] = 8;
	return h;
}

// The elements of a family (types in order of appearance); returns how many
static int elements(IconFamilyHandle h, unsigned types[16], long sizes[16], const unsigned char *at[16])
{
	unsigned char *p = (unsigned char *) *h;
	long total = ((long) p[4] << 24) | (p[5] << 16) | (p[6] << 8) | p[7];
	long off = 8;
	int n = 0;
	while (off + 8 <= total && n < 16) {
		types[n] = ((unsigned) p[off] << 24) | (p[off + 1] << 16) | (p[off + 2] << 8) | p[off + 3];
		long s = ((long) p[off + 4] << 24) | (p[off + 5] << 16) | (p[off + 6] << 8) | p[off + 7];
		sizes[n] = s - 8;
		at[n] = p + off + 8;
		n++;
		off += s;
	}
	return n;
}

static int has_element(IconFamilyHandle h, const char *type)
{
	unsigned t[16]; long s[16]; const unsigned char *a[16];
	int n = elements(h, t, s, a);
	unsigned want = ((unsigned) type[0] << 24) | (type[1] << 16) | (type[2] << 8) | type[3];
	for (int i = 0; i < n; i++) if (t[i] == want) return 1;
	return 0;
}

// Decodes one plane of the run-length coded ARGB icon data
static const unsigned char *unpack(const unsigned char *s, const unsigned char *end, unsigned char *plane, int n)
{
	int at = 0;
	while (at < n && s < end) {
		unsigned char c = *s++;
		if (c < 128) { for (int i = 0; i <= c && at < n && s < end; i++) plane[at++] = *s++; }
		else { int count = c - 125; if (s >= end) break; unsigned char v = *s++; for (int i = 0; i < count && at < n; i++) plane[at++] = v; }
	}
	return s;
}

// The ARGB element 'type' of the family as 4 planes (A, R, G, B) of px * px bytes; 0 when absent or malformed
static int decode_argb(IconFamilyHandle h, const char *type, int px, unsigned char *planes)
{
	unsigned t[16]; long sz[16]; const unsigned char *at[16];
	int n = elements(h, t, sz, at);
	unsigned want = ((unsigned) type[0] << 24) | (type[1] << 16) | (type[2] << 8) | type[3];
	for (int i = 0; i < n; i++) {
		if (t[i] != want) continue;
		if (sz[i] < 4 || memcmp(at[i], "ARGB", 4) != 0) return 0;
		const unsigned char *s = at[i] + 4, *end = at[i] + sz[i];
		for (int c = 0; c < 4; c++) s = unpack(s, end, planes + c * px * px, px * px);
		return 1;
	}
	return 0;
}

// ------------------------------------------------------------------------------------------------------ CG drawing

static unsigned char *g_px; static int g_w, g_h;
static CGContextRef new_context(int w, int h)
{
	g_w = w; g_h = h; free(g_px); g_px = calloc((size_t) w * h, 4);
	CGColorSpaceRef cs = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
	CGContextRef c = CGBitmapContextCreate(g_px, w, h, 8, w * 4, cs, kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Host);
	CGColorSpaceRelease(cs);
	return c;
}

struct Stat { int opaque, black, white, any; int x0, y0, x1, y1; };
static struct Stat stats(void)
{
	struct Stat s = { 0, 0, 0, 0, 9999, 9999, -1, -1 };
	for (int y = 0; y < g_h; y++) for (int x = 0; x < g_w; x++) {
		unsigned char *p = g_px + (y * g_w + x) * 4; // B G R A
		if (p[3]) { s.any++; if (x < s.x0) s.x0 = x; if (x > s.x1) s.x1 = x; if (y < s.y0) s.y0 = y; if (y > s.y1) s.y1 = y; }
		if (p[3] == 255) s.opaque++;
		if (p[3] == 255 && !p[0] && !p[1] && !p[2]) s.black++;
		if (p[3] == 255 && p[0] == 255 && p[1] == 255 && p[2] == 255) s.white++;
	}
	return s;
}

static OSStatus plot_cg(IconRef r, CGRect rc, int w, int h, SInt16 transform, UInt32 flags, const RGBColor *label)
{
	CGContextRef c = new_context(w, h);
	OSStatus st = PlotIconRefInContext(c, &rc, 0, transform, label, flags, r);
	CGContextRelease(c);
	return st;
}

// ------------------------------------------------------------------------------------------------------ tests

static void test_counts_and_errors(void)
{
	IconRef r = NULL, r2 = NULL;
	CHECK_EQ(GetIconRef(kOnSystemDisk, kSystemIconsCreator, kGenericFolderIcon, &r), noErr);
	CHECK(r != NULL);
	CHECK(IsValidIconRef(r));
	CHECK_EQ(owners(r), 1);
	CHECK_EQ(GetIconRef(kOnSystemDisk, kSystemIconsCreator, kGenericFolderIcon, &r2), noErr);
	CHECK(r2 == r);
	CHECK_EQ(owners(r), 2);
	CHECK_EQ(AcquireIconRef(r), noErr);
	CHECK_EQ(owners(r), 3);
	CHECK_EQ(ReleaseIconRef(r), noErr);
	CHECK_EQ(ReleaseIconRef(r), noErr);
	CHECK_EQ(owners(r), 1);
	// test_quirk_release_keeps_icon_valid: released down to zero and further, the icon stays valid and the count stays 0
	CHECK_EQ(ReleaseIconRef(r), noErr);
	CHECK_EQ(owners(r), 0);
	CHECK_EQ(ReleaseIconRef(r), noErr);
	CHECK_EQ(owners(r), 0);
	CHECK(IsValidIconRef(r));
	CHECK_EQ(AcquireIconRef(NULL), paramErr);
	CHECK_EQ(ReleaseIconRef(NULL), noErr);
	{ UInt16 o = 77; CHECK_EQ(GetIconRefOwners(NULL, &o), noErr); CHECK_EQ(o, 0); }
	CHECK(!IsValidIconRef(NULL));
	// test_quirk_valid_iconref: any non-NULL value is valid
	CHECK(IsValidIconRef((IconRef) (long) 1));
	CHECK(IsValidIconRef((IconRef) (long) 0x1000));
	CHECK_EQ(GetIconRef(kOnSystemDisk, kSystemIconsCreator, kGenericFolderIcon, NULL), paramErr);
	// test_quirk_get_iconref_volume: positive volume numbers are paramErr, other values are accepted
	{ IconRef x = NULL; CHECK_EQ(GetIconRef(1, 'macs', 'fldr', &x), paramErr); CHECK_EQ(GetIconRef(5, 'macs', 'fldr', &x), paramErr); CHECK_EQ(GetIconRef(32767, 'macs', 'fldr', &x), paramErr);
	  CHECK_EQ(GetIconRef(0, 'macs', 'fldr', &x), noErr); CHECK(x != NULL); CHECK_EQ(GetIconRef(-2, 'macs', 'fldr', &x), noErr); CHECK_EQ(GetIconRef(-12345, 'macs', 'fldr', &x), noErr); CHECK(x != NULL); }
	// test_quirk_data_available_always
	CHECK(IsDataAvailableInIconRef('ICN#', r));
	CHECK(IsDataAvailableInIconRef('zzzz', r));
	CHECK(IsDataAvailableInIconRef(0, r));
}

static void test_quirk_get_iconref_by_type(void)
{
	IconRef fldr = NULL, docu = NULL, appl = NULL, a = NULL, b = NULL, c = NULL, d = NULL;
	GetIconRef(kOnSystemDisk, 'macs', 'fldr', &fldr);
	GetIconRef(kOnSystemDisk, 'macs', 'docu', &docu);
	GetIconRef(kOnSystemDisk, 'macs', 'APPL', &appl);
	CHECK(fldr != docu && fldr != appl && docu != appl);
	// the creator takes no part
	CHECK_EQ(GetIconRef(kOnSystemDisk, 'abcd', 'fldr', &a), noErr);
	CHECK(a == fldr);
	CHECK_EQ(GetIconRef(kOnSystemDisk, 'Tst7', 'typa', &b), noErr);
	CHECK_EQ(GetIconRef(kOnSystemDisk, 'Tst8', 'typa', &c), noErr);
	CHECK(b == c);
	CHECK(b != docu && b != fldr);
	CHECK_EQ(owners(b), 2);
	CHECK_EQ(GetIconRef(kOnSystemDisk, 'Tst7', 'typb', &d), noErr);
	CHECK(d != b);
	CHECK_EQ(GetIconRef(kOnSystemDisk, 0, 0, &d), noErr);
	CHECK(d != NULL);
	// an icon registered under a creator and type is not what GetIconRef returns for them
	IconFamilyHandle fam = make_family(0x21);
	IconRef reg = NULL, got = NULL;
	CHECK_EQ(RegisterIconRefFromIconFamily('Tst9', 'typq', fam, &reg), noErr);
	CHECK_EQ(GetIconRef(kOnSystemDisk, 'Tst9', 'typq', &got), noErr);
	CHECK(got != NULL && got != reg);
	IconFamilyHandle out = NULL;
	CHECK_EQ(IconRefToIconFamily(reg, 0xFF, &out), noErr);
	CHECK(out && has_element(out, "ic05"));
	// the registration is counted on the icon of the type: it was 1 from the registration, 2 with the get
	CHECK_EQ(owners(got), 2);
	CHECK_EQ(UnregisterIconRef('Tst9', 'typq'), noErr);
	CHECK_EQ(owners(got), 1);
}

static void test_register(void)
{
	IconFamilyHandle fam = make_family(0x31);
	IconRef a = NULL, b = NULL;
	CHECK_EQ(RegisterIconRefFromIconFamily('Tst1', 'rega', fam, &a), noErr);
	CHECK(a != NULL);
	CHECK_EQ(owners(a), 1);
	// equal data is one icon: another family with the same bytes, under another creator and type, gives the same one
	IconFamilyHandle fam2 = make_family(0x31);
	CHECK_EQ(RegisterIconRefFromIconFamily('Tst6', 'regb', fam2, &b), noErr);
	CHECK(b == a);
	CHECK_EQ(owners(a), 2);
	IconFamilyHandle other = make_family(0x32);
	IconRef c = NULL;
	CHECK_EQ(RegisterIconRefFromIconFamily('Tst1', 'regc', other, &c), noErr);
	CHECK(c != a);
	CHECK_EQ(RegisterIconRefFromIconFamily('Tst1', 'regd', NULL, &c), paramErr);
		// test_quirk_unregister_unknown
	CHECK_EQ(UnregisterIconRef('Tst1', 'nope'), noErr);
	CHECK_EQ(UnregisterIconRef('Tst1', 'nope'), noErr);
	// releasing is independent of unregistering: the icon stays usable
	CHECK_EQ(UnregisterIconRef('Tst1', 'rega'), noErr);
	CHECK(IsValidIconRef(a));
	// an empty family is accepted and has no image
	IconRef e = NULL;
	CHECK_EQ(RegisterIconRefFromIconFamily('Tst3', 'regf', empty_family(), &e), noErr);
	CHECK(e != NULL);
	CHECK_EQ(owners(e), 1);
	IconFamilyHandle out = (IconFamilyHandle) 1;
	CHECK_EQ(IconRefToIconFamily(e, 0xFFFFFFFFu, &out), kNoDataErr);
	// a family from a pointer: not counted as owned, equal data is the registered icon
	IconFamilyHandle fam3 = make_family(0x31);
	HLock((Handle) fam3);
	IconRef p = NULL, p2 = NULL;
	CHECK_EQ(GetIconRefFromIconFamilyPtr(*fam3, GetHandleSize((Handle) fam3), &p), noErr);
	CHECK(p == a);
	CHECK_EQ(owners(a), 2);
	IconFamilyHandle fam4 = make_family(0x41);
	HLock((Handle) fam4);
	CHECK_EQ(GetIconRefFromIconFamilyPtr(*fam4, GetHandleSize((Handle) fam4), &p), noErr);
	CHECK_EQ(owners(p), 0); // test_quirk_family_ptr_owners
	CHECK_EQ(GetIconRefFromIconFamilyPtr(*fam4, GetHandleSize((Handle) fam4), &p2), noErr);
	CHECK(p2 == p);
	CHECK_EQ(owners(p), 0);
	CHECK_EQ(AcquireIconRef(p), noErr);
	CHECK_EQ(owners(p), 1);
	CHECK_EQ(GetIconRefFromIconFamilyPtr(*fam4, 4, &p2), paramErr);
	CHECK_EQ(GetIconRefFromIconFamilyPtr(*fam4, GetHandleSize((Handle) fam4) - 10, &p2), paramErr);
	CHECK_EQ(GetIconRefFromIconFamilyPtr(*fam4, GetHandleSize((Handle) fam4), NULL), paramErr);
	// the icon of a registration can be left unasked for
	CHECK_EQ(RegisterIconRefFromIconFamily('Tst1', 'rege', make_family(0x99), NULL), noErr);
}

static void test_icon_ref_to_icon_family(void)
{
	IconFamilyHandle fam = make_family(0x51);
	IconRef r = NULL;
	CHECK_EQ(RegisterIconRefFromIconFamily('Tst5', 'typs', fam, &r), noErr);
	IconFamilyHandle out = NULL;
	unsigned t[16]; long s[16]; const unsigned char *at[16];
	// the large selectors give the 32 by 32 ARGB element only
	CHECK_EQ(IconRefToIconFamily(r, 0xFF, &out), noErr);
	CHECK(out != NULL);
	CHECK_EQ(elements(out, t, s, at), 1);
	CHECK(has_element(out, "ic05"));
	{
		unsigned char planes[4 * 32 * 32];
		memset(planes, 0x7e, sizeof planes);
		CHECK(decode_argb(out, "ic05", 32, planes));
		int opaque = 0, black = 0, white = 0;
		for (int i = 0; i < 32 * 32; i++) {
			if (planes[i] == 255) opaque++;
			if (planes[i] == 255 && !planes[1024 + i] && !planes[2048 + i] && !planes[3072 + i]) black++;
			if (planes[i] == 255 && planes[1024 + i] == 255 && planes[2048 + i] == 255 && planes[3072 + i] == 255) white++;
		}
		CHECK_EQ(opaque, 1024); CHECK_EQ(black, 512); CHECK_EQ(white, 512);
		CHECK_EQ(planes[16 * 32 + 3] == 255 && planes[1024 + 16 * 32 + 3] == 0, 1); // left black
		CHECK_EQ(planes[1024 + 16 * 32 + 28], 255); // right white
	}
	DisposeHandle((Handle) out);
	out = NULL;
	CHECK_EQ(IconRefToIconFamily(r, 0x100, &out), noErr); // small 1-bit
	CHECK_EQ(elements(out, t, s, at), 1);
	CHECK(has_element(out, "ic04"));
	out = NULL;
	CHECK_EQ(IconRefToIconFamily(r, 0x00FFFFFF, &out), noErr);
	CHECK(has_element(out, "ic05") && has_element(out, "ic04") && !has_element(out, "ic11"));
	out = NULL;
	CHECK_EQ(IconRefToIconFamily(r, 0xFFFFFFFFu, &out), noErr);
	CHECK(has_element(out, "ic05") && has_element(out, "ic04") && has_element(out, "ic11"));
	// the selectors the icon has no data for, and none at all
	out = (IconFamilyHandle) 1;
	CHECK_EQ(IconRefToIconFamily(r, 0x08000000, &out), kNoDataErr); // huge 32-bit
	CHECK_EQ(IconRefToIconFamily(r, 0x08, &out), kNoDataErr); // large 32-bit
	CHECK_EQ(IconRefToIconFamily(r, 0, &out), kNoDataErr);
	out = (IconFamilyHandle) 1;
	CHECK_EQ(IconRefToIconFamily(NULL, 0xFFFFFFFFu, &out), paramErr);
	CHECK(out == (IconFamilyHandle) 1);
	CHECK_EQ(IconRefToIconFamily(r, 0xFFFFFFFFu, NULL), paramErr);
	// a standard icon gives the large set of sizes
	IconRef fldr = NULL;
	GetIconRef(kOnSystemDisk, 'macs', 'fldr', &fldr);
	out = NULL;
	CHECK_EQ(IconRefToIconFamily(fldr, 0xFFFFFFFFu, &out), noErr);
	CHECK(has_element(out, "ic04") && has_element(out, "ic05") && has_element(out, "ic07") && has_element(out, "ic10") && has_element(out, "ic14"));
}

static void test_plot_in_context(void)
{
	IconFamilyHandle fam = make_family(0x61);
	IconRef r = NULL;
	CHECK_EQ(RegisterIconRefFromIconFamily('Tst1', 'plta', fam, &r), noErr);
	struct Stat s;
	CHECK_EQ(plot_cg(r, CGRectMake(0, 0, 32, 32), 64, 64, 0, 0, NULL), noErr);
	s = stats();
	CHECK_EQ(s.opaque, 1024); CHECK_EQ(s.black, 512); CHECK_EQ(s.white, 512);
	CHECK_EQ(s.x0, 0); CHECK_EQ(s.x1, 31); CHECK_EQ(s.y0, 32); CHECK_EQ(s.y1, 63); // the plane is y up
	{ unsigned char *p = g_px + ((63 - 16) * 64 + 4) * 4; CHECK(p[0] == 0 && p[3] == 255); p = g_px + ((63 - 16) * 64 + 28) * 4; CHECK(p[0] == 255 && p[3] == 255); }
	// 16 pixels come from the small image
	plot_cg(r, CGRectMake(0, 0, 16, 16), 64, 64, 0, 0, NULL);
	s = stats();
	CHECK_EQ(s.opaque, 256); CHECK_EQ(s.black, 128); CHECK_EQ(s.white, 128);
	plot_cg(r, CGRectMake(8, 8, 32, 32), 64, 64, 0, 0, NULL);
	s = stats();
	CHECK_EQ(s.x0, 8); CHECK_EQ(s.y0, 64 - 40); CHECK_EQ(s.x1, 39); CHECK_EQ(s.black, 512);
	// scaled up: still the whole rectangle
	plot_cg(r, CGRectMake(0, 0, 64, 64), 64, 64, 0, 0, NULL);
	s = stats();
	CHECK_EQ(s.any, 4096); CHECK(s.black > 1900 && s.white > 1900);
	// transforms: disabled has no black left, selected no white
	plot_cg(r, CGRectMake(0, 0, 32, 32), 64, 64, kTransformDisabled, 0, NULL);
	s = stats();
	CHECK_EQ(s.black, 0); CHECK_EQ(s.white, 512); CHECK_EQ(s.opaque, 1024);
	plot_cg(r, CGRectMake(0, 0, 32, 32), 64, 64, kTransformSelected, 0, NULL);
	s = stats();
	CHECK_EQ(s.white, 0); CHECK_EQ(s.black, 512);
	// test_quirk_plot_ignores_flags: the label color and the flags leave the pixels as they are
	{ RGBColor red = { 0xffff, 0, 0 };
	  plot_cg(r, CGRectMake(0, 0, 32, 32), 64, 64, 0, 0, &red); s = stats(); CHECK_EQ(s.black, 512); CHECK_EQ(s.white, 512);
	  plot_cg(r, CGRectMake(0, 0, 32, 32), 64, 64, 0, 2, NULL); s = stats(); CHECK_EQ(s.black, 512); CHECK_EQ(s.white, 512);
	  plot_cg(r, CGRectMake(0, 0, 32, 32), 64, 64, 0, 4, NULL); s = stats(); CHECK_EQ(s.black, 512); CHECK_EQ(s.white, 512);
	  CHECK_EQ(plot_cg(r, CGRectMake(0, 0, 32, 32), 64, 64, 0, 0x1000, NULL), noErr); }
	// test_quirk_plot_null_context and errors
	{ CGRect rc = CGRectMake(0, 0, 32, 32); CHECK_EQ(PlotIconRefInContext(NULL, &rc, 0, 0, NULL, 0, r), noErr); }
	CHECK_EQ(plot_cg(r, CGRectMake(0, 0, 0, 0), 64, 64, 0, 0, NULL), kNoDataErr);
	// no image in the icon
	IconRef e = NULL;
	RegisterIconRefFromIconFamily('Tst1', 'pltb', empty_family(), &e);
	CHECK_EQ(plot_cg(e, CGRectMake(0, 0, 32, 32), 64, 64, 0, 0, NULL), kNoDataErr);
	CHECK_EQ(stats().any, 0);
	// a NULL icon draws the icon of an unknown kind; a standard icon draws its artwork
	CHECK_EQ(plot_cg(NULL, CGRectMake(0, 0, 32, 32), 64, 64, 0, 0, NULL), noErr);
	CHECK(stats().any > 100);
	IconRef fldr = NULL;
	GetIconRef(kOnSystemDisk, 'macs', 'fldr', &fldr);
	CHECK_EQ(plot_cg(fldr, CGRectMake(0, 0, 64, 64), 64, 64, 0, 0, NULL), noErr);
	CHECK(stats().any > 500);
	CHECK(!IsIconRefMaskEmpty(r));
	CHECK(!IsIconRefMaskEmpty(fldr));
	CHECK(!IsIconRefMaskEmpty(NULL));
	CHECK(!IsIconRefMaskEmpty(e));
	// hit tests on the full mask
	{ CGRect rc = CGRectMake(10, 10, 32, 32); CGPoint in = CGPointMake(20, 20), out = CGPointMake(5, 5);
	  CHECK(IconRefContainsCGPoint(&in, &rc, 0, 0, r)); CHECK(!IconRefContainsCGPoint(&out, &rc, 0, 0, r));
	  CGRect t1 = CGRectMake(0, 0, 4, 4), t2 = CGRectMake(15, 15, 4, 4), t3 = CGRectMake(38, 38, 8, 8), t4 = CGRectMake(40, 0, 2, 2);
	  CHECK(!IconRefIntersectsCGRect(&t1, &rc, 0, 0, r)); CHECK(IconRefIntersectsCGRect(&t2, &rc, 0, 0, r));
	  CHECK(IconRefIntersectsCGRect(&t3, &rc, 0, 0, r)); CHECK(!IconRefIntersectsCGRect(&t4, &rc, 0, 0, r)); }
}

static void test_quirk_icon_variant(void)
{
	IconFamilyHandle fam = make_family(0x71);
	IconRef r = NULL;
	RegisterIconRefFromIconFamily('Tst1', 'vara', fam, &r);
	SInt16 tr = 77;
	CHECK(GetIconRefVariant(r, 'open', &tr) == r);
	CHECK_EQ(tr, kTransformOpen);
	CHECK(GetIconRefVariant(r, 'tst1', &tr) == r);
	CHECK_EQ(tr, kTransformNone);
	CHECK(GetIconRefVariant(r, 0, NULL) == r);
}

static void test_override_and_composite(void)
{
	IconRef a = NULL, b = NULL, c = NULL;
	RegisterIconRefFromIconFamily('Tst1', 'ovaa', make_family(0x11), &a);
	RegisterIconRefFromIconFamily('Tst1', 'ovbb', make_family(0x22), &b);
	CHECK_EQ(owners(a), 1); CHECK_EQ(owners(b), 1);
	CHECK_EQ(OverrideIconRef(a, b), noErr);
	CHECK_EQ(owners(b), 2);
	CHECK_EQ(RemoveIconRefOverride(a), noErr);
	CHECK_EQ(RemoveIconRefOverride(a), noErr);
	CHECK_EQ(OverrideIconRef(a, a), noErr);
	CHECK_EQ(OverrideIconRef(NULL, b), paramErr);
	CHECK_EQ(RemoveIconRefOverride(NULL), paramErr);
	// the override is what the icon shows: overriding a standard icon with the black and white one
	{ IconRef appl = NULL; GetIconRef(kOnSystemDisk, 'macs', 'APPL', &appl);
	  CHECK_EQ(OverrideIconRef(appl, a), noErr);
	  plot_cg(appl, CGRectMake(0, 0, 32, 32), 64, 64, 0, 0, NULL);
	  struct Stat s = stats();
	  CHECK_EQ(s.black, 512); CHECK_EQ(s.white, 512);
	  CHECK_EQ(RemoveIconRefOverride(appl), noErr); }
	// test_quirk_unimplemented_calls
	CHECK_EQ(UpdateIconRef(a), unimpErr);
	CHECK_EQ(UpdateIconRef(NULL), unimpErr);
	{ Boolean en = 5; CHECK_EQ(GetCustomIconsEnabled(kOnSystemDisk, &en), unimpErr); CHECK_EQ(en, 5); CHECK_EQ(SetCustomIconsEnabled(kOnSystemDisk, false), unimpErr); }
	// composite
	CHECK_EQ(CompositeIconRef(a, b, &c), noErr);
	CHECK(c != NULL && c != a && c != b);
	CHECK_EQ(owners(c), 1);
	{ IconRef c2 = NULL; CHECK_EQ(CompositeIconRef(a, b, &c2), noErr); CHECK(c2 == c); }
	{ IconRef bg = NULL, fg = NULL; CHECK_EQ(IsIconRefComposite(c, &bg, &fg), noErr); CHECK(bg == a); CHECK(fg == b); }
	{ IconRef bg = NULL, fg = NULL; CHECK_EQ(IsIconRefComposite(a, &bg, &fg), paramErr); CHECK(bg == NULL && fg == NULL); }
	CHECK_EQ(CompositeIconRef(NULL, b, &c), paramErr);
	CHECK_EQ(CompositeIconRef(a, NULL, &c), paramErr);
	CHECK_EQ(CompositeIconRef(a, b, NULL), paramErr);
	plot_cg(c, CGRectMake(0, 0, 32, 32), 64, 64, 0, 0, NULL);
	CHECK(stats().opaque == 1024);
}

static void test_type_info_and_files(void)
{
	IconRef fldr = NULL, t = NULL;
	GetIconRef(kOnSystemDisk, 'macs', 'fldr', &fldr);
	CHECK_EQ(GetIconRefFromTypeInfo(0, 'fldr', NULL, NULL, 0, &t), noErr);
	CHECK(t == fldr);
	IconRef txt = NULL, TXT = NULL, txt2 = NULL, none = NULL;
	CFStringRef e1 = CFSTR("txt"), e2 = CFSTR("TXT");
	CHECK_EQ(GetIconRefFromTypeInfo(0, 0, e1, NULL, 0, &txt), noErr);
	CHECK_EQ(GetIconRefFromTypeInfo(0, 0, e2, NULL, 0, &TXT), noErr);
	CHECK_EQ(GetIconRefFromTypeInfo(0, 0, e1, NULL, 0, &txt2), noErr);
	CHECK(txt && TXT && txt2 == txt && TXT != txt);
	CHECK_EQ(GetIconRefFromTypeInfo(0, 0, NULL, NULL, 0, &none), noErr);
	CHECK(none != NULL && none != fldr);
	CHECK_EQ(GetIconRefFromTypeInfo(0, 0, NULL, NULL, 0, NULL), paramErr);

	char dir[64] = "/tmp/iconref.XXXXXX";
	CHECK(mkdtemp(dir) != NULL);
	char path[160];
	sprintf(path, "%s/f.icns", dir);
	{ IconFamilyHandle f = make_family(0x44); int fd = open(path, O_CREAT | O_WRONLY, 0644); write(fd, *f, (size_t) GetHandleSize((Handle) f)); close(fd); }
	FSRef ref;
	CHECK_EQ(FSPathMakeRef((const UInt8 *) path, &ref, NULL), noErr);
	{ IconFamilyHandle fh = NULL; CHECK_EQ(ReadIconFromFSRef(&ref, &fh), noErr);
	  unsigned ty[16]; long sz[16]; const unsigned char *at[16];
	  CHECK(fh != NULL);
	  CHECK_EQ(GetHandleSize((Handle) fh), 1640); CHECK_EQ(elements(fh, ty, sz, at), 4); CHECK(has_element(fh, "ICN#") && has_element(fh, "icl8") && has_element(fh, "ics#") && has_element(fh, "ics8")); }
	IconRef r1 = NULL, r2 = NULL, r3 = NULL;
	CHECK_EQ(RegisterIconRefFromFSRef('Tst2', 'fsra', &ref, &r1), noErr);
	CHECK_EQ(owners(r1), 1);
	CHECK_EQ(RegisterIconRefFromFSRef('Tst2', 'fsrb', &ref, &r2), noErr);
	CHECK(r1 == r2);
	CHECK_EQ(owners(r1), 2);
	// the icon of a file is the file's, not the one of equal data in a family
	CHECK_EQ(RegisterIconRefFromIconFamily('Tst2', 'fsrc', make_family(0x44), &r3), noErr);
	CHECK(r3 != r1);
	plot_cg(r1, CGRectMake(0, 0, 32, 32), 64, 64, 0, 0, NULL);
	CHECK_EQ(stats().black, 512);
	// file info: a folder has an icon of its own that is not the one of the type, files share one per extension
	FSRef dref, tref, tref2;
	CHECK_EQ(FSPathMakeRef((const UInt8 *) dir, &dref, NULL), noErr);
	sprintf(path, "%s/plain.txt", dir); close(open(path, O_CREAT | O_WRONLY, 0644)); FSPathMakeRef((const UInt8 *) path, &tref, NULL);
	sprintf(path, "%s/plain2.txt", dir); close(open(path, O_CREAT | O_WRONLY, 0644)); FSPathMakeRef((const UInt8 *) path, &tref2, NULL);
	{ IconRef d = NULL, f1 = NULL, f2 = NULL, f3 = NULL; SInt16 label = 99;
	  CHECK_EQ(GetIconRefFromFileInfo(&dref, 0, NULL, 0, NULL, 0, &d, &label), noErr); CHECK_EQ(label, 0); CHECK(d != NULL && d != fldr);
	  CHECK_EQ(GetIconRefFromFileInfo(&tref, 0, NULL, 0, NULL, 0, &f1, &label), noErr);
	  CHECK_EQ(GetIconRefFromFileInfo(&tref, 0, NULL, 0, NULL, 0, &f2, NULL), noErr);
	  CHECK_EQ(GetIconRefFromFileInfo(&tref2, 0, NULL, 0, NULL, 0, &f3, NULL), noErr);
	  CHECK(f1 && f1 == f2 && f1 == f3 && f1 != d);
	  CHECK_EQ(owners(f1), 3);
	  // test_quirk_file_info_null_ref
	  IconRef n = NULL; CHECK_EQ(GetIconRefFromFileInfo(NULL, 0, NULL, 0, NULL, 0, &n, &label), noErr); }
	// test_quirk_register_non_icon_file, and a folder cannot be read
	{ IconFamilyHandle fh = NULL; CHECK_EQ(ReadIconFromFSRef(&tref, &fh), noErr); CHECK(fh != NULL);
	  CHECK_EQ(ReadIconFromFSRef(&dref, &fh), ioErr);
	  IconRef x = NULL; CHECK_EQ(RegisterIconRefFromFSRef('Tst2', 'fsrd', &tref, &x), noErr); CHECK(x != NULL); }
	{ char cmd[160]; sprintf(cmd, "rm -rf %s", dir); system(cmd); }
}

#ifdef __LP64__

int main(void)
{
	test_counts_and_errors();
	test_quirk_get_iconref_by_type();
	test_register();
	test_icon_ref_to_icon_family();
	test_plot_in_context();
	test_quirk_icon_variant();
	test_override_and_composite();
	test_type_info_and_files();
	if (g_failures) { printf("FAIL iconref (%d failures)\n", g_failures); return 1; }
	printf("PASS iconref\n");
	return 0;
}

#else

// ------------------------------------------------------------------------------------------------------ 32-bit

static GWorldPtr gw; static Rect gb;
static void fresh(int w, int h)
{
	if (gw) DisposeGWorld(gw);
	SetRect(&gb, 0, 0, w, h);
	NewGWorld(&gw, 32, &gb, NULL, NULL, 0);
	SetGWorld(gw, NULL);
	LockPixels(GetGWorldPixMap(gw));
	RGBColor c = { 0x8080, 0x8080, 0x8080 }, bl = { 0, 0, 0 }, wh = { 0xffff, 0xffff, 0xffff };
	RGBForeColor(&c); PaintRect(&gb); RGBForeColor(&bl); RGBBackColor(&wh);
}
struct QStat { int black, white, other; int x0, y0, x1, y1; };
static struct QStat qstats(void)
{
	PixMapHandle pm = GetGWorldPixMap(gw); unsigned char *b = (unsigned char *) GetPixBaseAddr(pm); long rb = GetPixRowBytes(pm);
	struct QStat s = { 0, 0, 0, 9999, 9999, -1, -1 };
	for (int y = 0; y < gb.bottom; y++) for (int x = 0; x < gb.right; x++) {
		unsigned char *p = b + y * rb + x * 4; unsigned v = (p[1] << 16) | (p[2] << 8) | p[3];
		if (v == 0x808080) continue;
		if (v == 0) s.black++; else if (v == 0xffffff) s.white++; else s.other++;
		if (x < s.x0) s.x0 = x; if (x > s.x1) s.x1 = x; if (y < s.y0) s.y0 = y; if (y > s.y1) s.y1 = y;
	}
	return s;
}

static void test_plot_icon_ref(void)
{
	IconRef r = NULL;
	RegisterIconRefFromIconFamily('Tst1', 'qdpa', make_family(0x81), &r);
	fresh(64, 64);
	Rect rc = { 0, 0, 32, 32 };
	CHECK_EQ(PlotIconRef(&rc, 0, 0, 0, r), noErr);
	struct QStat s = qstats();
	CHECK_EQ(s.black, 512); CHECK_EQ(s.white, 512); CHECK_EQ(s.other, 0); CHECK_EQ(s.x0, 0); CHECK_EQ(s.y0, 0); CHECK_EQ(s.x1, 31); CHECK_EQ(s.y1, 31);
	fresh(64, 64); SetRect(&rc, 8, 8, 40, 40);
	PlotIconRef(&rc, 0, 0, 0, r);
	s = qstats(); CHECK_EQ(s.black, 512); CHECK_EQ(s.x0, 8); CHECK_EQ(s.y1, 39);
	fresh(64, 64); SetRect(&rc, 0, 0, 16, 16);
	PlotIconRef(&rc, 0, 0, 0, r);
	s = qstats(); CHECK_EQ(s.black, 128); CHECK_EQ(s.white, 128);
	fresh(64, 64); SetRect(&rc, 0, 0, 32, 16);
	PlotIconRef(&rc, 0, 0, 0, r);
	s = qstats(); CHECK_EQ(s.black, 256); CHECK_EQ(s.white, 256); CHECK_EQ(s.y1, 15);
	fresh(64, 64); SetRect(&rc, 0, 0, 32, 32);
	PlotIconRef(&rc, 0, ttDisabled, 0, r);
	s = qstats(); CHECK_EQ(s.black, 0); CHECK_EQ(s.white, 512);
	fresh(64, 64);
	PlotIconRef(&rc, 0, ttSelected, 0, r);
	s = qstats(); CHECK_EQ(s.white, 0); CHECK_EQ(s.black, 512);
	// an empty rectangle
	{ Rect empty = { 10, 10, 10, 10 }; CHECK_EQ(PlotIconRef(&empty, 0, 0, 0, r), paramErr); }
	// a NULL icon draws the icon of an unknown kind
	fresh(64, 64); SetRect(&rc, 0, 0, 32, 32);
	CHECK_EQ(PlotIconRef(&rc, 0, 0, 0, NULL), noErr);
	s = qstats(); CHECK(s.black + s.white + s.other > 100);
	// hit tests
	{ Rect ir = { 10, 10, 42, 42 }; Point in = { 20, 20 }, out = { 5, 5 };
	  CHECK(PtInIconRef(&in, &ir, 0, 0, r)); CHECK(!PtInIconRef(&out, &ir, 0, 0, r));
	  Rect t1 = { 0, 0, 4, 4 }, t2 = { 15, 15, 19, 19 }, t3 = { 38, 38, 46, 46 }, t4 = { 0, 40, 2, 42 };
	  CHECK(!RectInIconRef(&t1, &ir, 0, 0, r)); CHECK(RectInIconRef(&t2, &ir, 0, 0, r)); CHECK(RectInIconRef(&t3, &ir, 0, 0, r)); CHECK(!RectInIconRef(&t4, &ir, 0, 0, r));
	  RgnHandle rg = NewRgn(); CHECK_EQ(IconRefToRgn(rg, &ir, 0, 0, r), noErr); DisposeRgn(rg); }
	// test_quirk_icon_sizes
	{ UInt32 out = 77;
	  CHECK_EQ(GetIconSizesFromIconRef(0xFFFFFFFFu, &out, 0, r), noErr); CHECK_EQ(out, 0x1f071f1f);
	  CHECK_EQ(GetIconSizesFromIconRef(0x1, &out, 0, r), noErr); CHECK_EQ(out, 1);
	  CHECK_EQ(GetIconSizesFromIconRef(0x0F0F0F0Fu, &out, 0, NULL), noErr); CHECK_EQ(out, 0x0f070f0f); }
}

// A resource fork holding one resource, as a resource file keeps it
static void put16(unsigned char **p, int v) { *(*p)++ = (unsigned char) (v >> 8); *(*p)++ = (unsigned char) v; }
static void put32(unsigned char **p, unsigned v) { put16(p, v >> 16); put16(p, v & 0xffff); }
static long build_fork(unsigned char *out, OSType type, short id, const unsigned char *data, long length)
{
	unsigned char *d = out + 256, *p = d;
	put32(&p, (unsigned) length); memcpy(p, data, (size_t) length); p += length;
	long dataLength = p - d;
	unsigned char *map = p, *q = map;
	memset(q, 0, 22); q += 22; put16(&q, 0); put16(&q, 28);
	unsigned char *nameList = q; put16(&q, 0); put16(&q, 0);
	put32(&q, type); put16(&q, 0); put16(&q, 10);
	put16(&q, id); put16(&q, 0xffff); put32(&q, 0); put32(&q, 0);
	long mapLength = q - map;
	unsigned char *h = out; put32(&h, 256); put32(&h, (unsigned) (256 + dataLength)); put32(&h, (unsigned) dataLength); put32(&h, (unsigned) mapLength);
	memcpy(map, out, 16); put16(&nameList, (int) mapLength);
	return 256 + dataLength + mapLength;
}

static void test_icon_files(void)
{
	char dir[64] = "/tmp/iconref.XXXXXX";
	CHECK(mkdtemp(dir) != NULL);
	FSRef dref, nref;
	FSSpec spec, none, miss;
	CHECK_EQ(FSPathMakeRef((const UInt8 *) dir, &dref, NULL), noErr);
	UniChar nm[] = { 'n', '.', 'i', 'c', 'n', 's' };
	CHECK_EQ(FSCreateFileUnicode(&dref, 6, nm, 0, NULL, &nref, &spec), noErr);
	IconFamilyHandle f = make_family(0x44);
	CHECK_EQ(WriteIconFile(f, &spec), noErr);
	{ char path[160]; struct stat sb; sprintf(path, "%s/n.icns", dir); CHECK_EQ(stat(path, &sb), 0); CHECK_EQ((long) sb.st_size, GetHandleSize((Handle) f)); }
	{ IconFamilyHandle r = NULL; CHECK_EQ(ReadIconFile(&spec, &r), noErr); CHECK(r != NULL); CHECK_EQ(GetHandleSize((Handle) r), GetHandleSize((Handle) f)); CHECK(memcmp(*r, *f, (size_t) GetHandleSize((Handle) f)) == 0); }
	// a file that does not exist is created
	none = spec; none.name[0] = 4; memcpy(none.name + 1, "nope", 4);
	CHECK_EQ(WriteIconFile(f, &none), noErr);
	{ char path[160]; struct stat sb; sprintf(path, "%s/nope", dir); CHECK_EQ(stat(path, &sb), 0); }
	// test_quirk_write_invalid_family
	{ Handle h = NewHandle(0); CHECK_EQ(WriteIconFile((IconFamilyHandle) h, &spec), kNoDataErr); }
	IconRef a = NULL, b = NULL;
	CHECK_EQ(RegisterIconRefFromIconFile('Tst3', 'fila', &spec, &a), noErr);
	CHECK_EQ(owners(a), 1);
	CHECK_EQ(RegisterIconRefFromIconFile('Tst3', 'filb', &spec, &b), noErr);
	CHECK(a == b); CHECK_EQ(owners(a), 2);
	miss = spec; miss.name[0] = 3; memcpy(miss.name + 1, "zzz", 3);
	CHECK_EQ(RegisterIconRefFromIconFile('Tst3', 'filc', &miss, &b), paramErr);
	{ IconRef x = NULL; SInt16 label = 9; CHECK_EQ(GetIconRefFromFile(&spec, &x, &label), noErr); CHECK(x != NULL); CHECK_EQ(label, 0); }
	// icns resources
	{ char path[160]; unsigned char fork[16384]; IconFamilyHandle rf = make_family(0x77);
	  long n = build_fork(fork, 'icns', 128, (const unsigned char *) *rf, GetHandleSize((Handle) rf));
	  sprintf(path, "%s/res.rsrc", dir); close(open(path, O_CREAT | O_WRONLY, 0644));
	  CHECK_EQ(setxattr(path, "com.apple.ResourceFork", fork, (size_t) n, 0, 0), 0);
	  FSRef rr; FSSpec rsp; CHECK_EQ(FSPathMakeRef((const UInt8 *) path, &rr, NULL), noErr); CHECK_EQ(FSGetCatalogInfo(&rr, kFSCatInfoNone, NULL, NULL, &rsp, NULL), noErr);
	  IconRef x = NULL, y = NULL, z = NULL;
	  CHECK_EQ(RegisterIconRefFromResource('Tst3', 'resa', &rsp, 128, &x), noErr);
	  CHECK(x != NULL); CHECK_EQ(owners(x), 1);
	  CHECK_EQ(RegisterIconRefFromResource('Tst3', 'resb', &rsp, 128, &y), noErr);
	  CHECK(x == y);
	  // test_register_from_resource: a missing resource, or a file without resources, is not an error
	  CHECK_EQ(RegisterIconRefFromResource('Tst3', 'resc', &rsp, 129, &z), noErr);
	  CHECK(z != NULL && z != x);
	  CHECK_EQ(RegisterIconRefFromResource('Tst3', 'resd', &spec, 128, &z), noErr);
	  IconRef t = NULL; GetIconRef(kOnSystemDisk, 'macs', 'ftrh', &t);
	  CHECK_EQ(OverrideIconRefFromResource(t, &rsp, 128), noErr);
	  CHECK_EQ(OverrideIconRefFromResource(t, &rsp, 129), noErr);
	  CHECK_EQ(RemoveIconRefOverride(t), noErr); }
	// test_quirk_unimplemented_calls
	CHECK_EQ(FlushIconRefs('Tst1', 'ovaa'), unimpErr);
	CHECK_EQ(FlushIconRefs(0, 0), unimpErr);
	CHECK_EQ(FlushIconRefsByVolume(kOnSystemDisk), unimpErr);
	{ char cmd[160]; sprintf(cmd, "rm -rf %s", dir); system(cmd); }
}

int main(void)
{
	test_counts_and_errors();
	test_quirk_get_iconref_by_type();
	test_register();
	test_icon_ref_to_icon_family();
	test_plot_in_context();
	test_quirk_icon_variant();
	test_override_and_composite();
	test_type_info_and_files();
	test_plot_icon_ref();
	test_icon_files();
	if (g_failures) { printf("FAIL iconref (%d failures)\n", g_failures); return 1; }
	printf("PASS iconref\n");
	return 0;
}

#endif
