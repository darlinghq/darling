// Copyright (C) 2026 Lubos Dolezel
//
// QuickDraw (32-bit only, as in macOS): PackBits and UnpackBits, GetMaskTable, the bit image calls SeedFill and
// CalcMask, CopyPixMap and SetPortBits. The expected bytes and pixels were observed on macOS 10.14.4 (i386); the
// behaviors that the documentation leaves open are marked QUIRK in the QD sources. Reference: Inside Macintosh:
// Imaging With QuickDraw; QuickDraw Reference (Carbon); Macintosh Technical Note 1023 (PackBits).
#include <ApplicationServices/ApplicationServices.h>
#include <stdio.h>
#include <string.h>

#ifdef __LP64__
int main(void)
{
	printf("PASS qd_utilities (no 64-bit API)\n");
	return 0;
}
#else

void PackBits(Ptr *, Ptr *, short);
void UnpackBits(Ptr *, Ptr *, short);
Ptr GetMaskTable(void);
void SeedFill(const void *, void *, short, short, short, short, short, short);
void CalcMask(const void *, void *, short, short, short, short);
void CopyPixMap(PixMapHandle, PixMapHandle);
void SetPortBits(const BitMap *);

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static void check_bytes(int line, const char *what, const unsigned char *got, const unsigned char *want, int n)
{
	if (memcmp(got, want, (size_t) n) != 0) {
		printf("FAIL line %d: %s: got", line, what);
		for (int i = 0; i < n; i++) printf(" %02x", got[i]);
		printf(", expected");
		for (int i = 0; i < n; i++) printf(" %02x", want[i]);
		printf("\n");
		g_failures++;
	}
}

static void pack_case(int line, const unsigned char *in, int n, const unsigned char *want, int wantLen)
{
	unsigned char out[600];
	memset(out, 0xEE, sizeof out);
	Ptr s = (Ptr) in, d = (Ptr) out;
	PackBits(&s, &d, (short) n);
	if (s - (Ptr) in != n || d - (Ptr) out != wantLen) {
		printf("FAIL line %d: PackBits advanced src %ld dst %ld, expected %d and %d\n", line, (long) (s - (Ptr) in), (long) (d - (Ptr) out), n, wantLen);
		g_failures++;
		return;
	}
	check_bytes(line, "PackBits output", out, want, wantLen);
	CHECK(out[wantLen] == 0xEE);
}

static void unpack_case(int line, const unsigned char *in, int dstBytes, const unsigned char *want, long srcAdvance)
{
	unsigned char out[600];
	memset(out, 0xEE, sizeof out);
	Ptr s = (Ptr) in, d = (Ptr) out;
	UnpackBits(&s, &d, (short) dstBytes);
	if (s - (Ptr) in != srcAdvance || d - (Ptr) out != dstBytes) {
		printf("FAIL line %d: UnpackBits advanced src %ld dst %ld, expected %ld and %d\n", line, (long) (s - (Ptr) in), (long) (d - (Ptr) out), srcAdvance, dstBytes);
		g_failures++;
		return;
	}
	check_bytes(line, "UnpackBits output", out, want, dstBytes);
	CHECK(out[dstBytes] == 0xEE);
}

static void test_packbits(void)
{
	{ unsigned char a[5] = {1,1,1,1,1}, w[] = {0xfc, 1}; pack_case(__LINE__, a, 5, w, 2); }
	{ unsigned char a[3] = {1,2,3}, w[] = {2, 1, 2, 3}; pack_case(__LINE__, a, 3, w, 4); }
	{ unsigned char a[7] = {1,1,2,3,3,3,4}, w[] = {2, 1, 1, 2, 0xfe, 3, 0, 4}; pack_case(__LINE__, a, 7, w, 8); }
	// QUIRK: a run of two equal bytes stays in a literal record
	{ unsigned char a[2] = {7,7}, w[] = {1, 7, 7}; pack_case(__LINE__, a, 2, w, 3); }
	{ unsigned char a[1] = {9}, w[] = {0, 9}; pack_case(__LINE__, a, 1, w, 2); }
	{ unsigned char a[1] = {9}; pack_case(__LINE__, a, 0, a, 0); }
	{ unsigned char a[8] = {4,4,4,7,7,5,5,5}, w[] = {0xfe, 4, 1, 7, 7, 0xfe, 5}; pack_case(__LINE__, a, 8, w, 7); }
	{ unsigned char a[4] = {1,2,2,2}, w[] = {0, 1, 0xfe, 2}; pack_case(__LINE__, a, 4, w, 4); }
	{ unsigned char a[4] = {2,2,2,1}, w[] = {0xfe, 2, 0, 1}; pack_case(__LINE__, a, 4, w, 4); }
	{ unsigned char a[6] = {9,3,3,1,2,2}, w[] = {5, 9, 3, 3, 1, 2, 2}; pack_case(__LINE__, a, 6, w, 7); }
	// a run longer than 128 is cut into records of at most 128 bytes
	{ unsigned char a[200], w[] = {0x81, 5, 0xb9, 5}; memset(a, 5, sizeof a); pack_case(__LINE__, a, 200, w, 4); }
	{ unsigned char a[129], w[] = {0x81, 7, 0, 7}; memset(a, 7, sizeof a); pack_case(__LINE__, a, 129, w, 4); }
	{ unsigned char a[130], w[] = {0x81, 0, 1, 0, 0}; memset(a, 0, sizeof a); pack_case(__LINE__, a, 130, w, 5); }
	{ unsigned char a[130], w[134]; for (int i = 0; i < 130; i++) a[i] = (unsigned char) i;
	  w[0] = 0x7f; for (int i = 0; i < 128; i++) w[1 + i] = (unsigned char) i; w[129] = 1; w[130] = 128; w[131] = 129; pack_case(__LINE__, a, 130, w, 132); }
	// UnpackBits
	{ unsigned char a[] = {0xFC, 5, 2, 1, 2, 3}, w[] = {5,5,5,5,5,1,2,3}; unpack_case(__LINE__, a, 8, w, 6); }
	{ unsigned char a[] = {0xFC, 5, 0, 9}, w[] = {5,5,5}; unpack_case(__LINE__, a, 3, w, 2); }
	{ unsigned char a[] = {0x02, 1, 2, 3, 0x00, 9}, w[] = {1,2,3,9}; unpack_case(__LINE__, a, 4, w, 6); }
	{ unsigned char a[] = {0x04, 1, 2}, w[] = {1,2}; unpack_case(__LINE__, a, 2, w, 3); }
	// QUIRK: the flag 0x80 is a run of 129 bytes
	{ unsigned char a[] = {0x80, 0x44}, w[129]; memset(w, 0x44, sizeof w); unpack_case(__LINE__, a, 129, w, 2); }
	{ unsigned char a[] = {0x80, 0xFF, 7, 0}, w[] = {0xff, 0xff, 0xff}; unpack_case(__LINE__, a, 3, w, 2); }
	// round trip
	{ unsigned char in[300], packed[700], back[300]; for (int i = 0; i < 300; i++) in[i] = (unsigned char) ((i / 7) % 5 == 0 ? 3 : i * 31);
	  Ptr s = (Ptr) in, d = (Ptr) packed; PackBits(&s, &d, 300); Ptr s2 = (Ptr) packed, d2 = (Ptr) back; UnpackBits(&s2, &d2, 300);
	  CHECK(s2 == d); CHECK(memcmp(in, back, 300) == 0); }
}

static void test_mask_table(void)
{
	static const unsigned char first[96] = {
		0x00,0x00,0x00,0x80,0x00,0xc0,0x00,0xe0,0x00,0xf0,0x00,0xf8,0x00,0xfc,0x00,0xfe,0x00,0xff,0x80,0xff,0xc0,0xff,0xe0,0xff,0xf0,0xff,0xf8,0xff,0xfc,0xff,0xfe,0xff,
		0xff,0xff,0xff,0x7f,0xff,0x3f,0xff,0x1f,0xff,0x0f,0xff,0x07,0xff,0x03,0xff,0x01,0xff,0x00,0x7f,0x00,0x3f,0x00,0x1f,0x00,0x0f,0x00,0x07,0x00,0x03,0x00,0x01,0x00,
		0x00,0x80,0x00,0x40,0x00,0x20,0x00,0x10,0x00,0x08,0x00,0x04,0x00,0x02,0x00,0x01,0x80,0x00,0x40,0x00,0x20,0x00,0x10,0x00,0x08,0x00,0x04,0x00,0x02,0x00,0x01,0x00 };
	Ptr t = GetMaskTable();
	CHECK(t != NULL);
	if (t)
		check_bytes(__LINE__, "mask table", (const unsigned char *) t, first, 96);
}

#define SETB(buf, rb, x, y) ((buf)[(y) * (rb) + (x) / 8] |= (unsigned char) (0x80 >> ((x) % 8)))

static void check_rows(int line, const char *what, const unsigned char *b, int rowBytes, int h, const char *const *rows)
{
	for (int y = 0; y < h; y++)
		for (int x = 0; x < rowBytes * 8; x++) {
			char c = (b[y * rowBytes + x / 8] >> (7 - x % 8)) & 1 ? '#' : '.';
			if (c != rows[y][x]) {
				printf("FAIL line %d: %s: pixel %d,%d is %c, expected %c\n", line, what, x, y, c, rows[y][x]);
				g_failures++;
				return;
			}
		}
}

static void draw_outline(unsigned char *img, int rb)
{
	memset(img, 0, (size_t) rb * 8);
	for (int x = 3; x <= 9; x++) { SETB(img, rb, x, 1); SETB(img, rb, x, 6); }
	for (int y = 1; y <= 6; y++) { SETB(img, rb, 3, y); SETB(img, rb, 9, y); }
}

static void test_seed_fill_calc_mask(void)
{
	unsigned char src[16], dst[16];
	draw_outline(src, 2);
	{ static const char *const w[8] = { "................", "................", "....#####.......", "....#####.......", "....#####.......", "....#####.......", "................", "................" };
	  memset(dst, 0xAA, sizeof dst); SeedFill(src, dst, 2, 2, 8, 1, 5, 3); check_rows(__LINE__, "SeedFill inside", dst, 2, 8, w); }
	{ static const char *const w[8] = { "################", "###.......######", "###.......######", "###.......######", "###.......######", "###.......######", "###.......######", "################" };
	  memset(dst, 0xAA, sizeof dst); SeedFill(src, dst, 2, 2, 8, 1, 0, 0); check_rows(__LINE__, "SeedFill outside", dst, 2, 8, w); }
	{ memset(dst, 0xAA, sizeof dst); SeedFill(src, dst, 2, 2, 8, 1, 3, 1); unsigned char zero[16] = {0}; check_bytes(__LINE__, "SeedFill on a set pixel", dst, zero, 16); }
	{ // rows beyond the height are not written
	  static const char *const w[8] = { "................", "................", "....#####.......", "....#####.......", "....#####.......", "#.#.#.#.#.#.#.#.", "#.#.#.#.#.#.#.#.", "#.#.#.#.#.#.#.#." };
	  memset(dst, 0xAA, sizeof dst); SeedFill(src, dst, 2, 2, 5, 1, 5, 3); check_rows(__LINE__, "SeedFill height 5", dst, 2, 8, w); }
	{ // the destination is cleared over its whole row
	  unsigned char d4[32]; static const char *const w[8] = { "................................", "................................", "....#####.......................", "....#####.......................", "....#####.......................", "....#####.......................", "................................", "................................" };
	  memset(d4, 0xAA, sizeof d4); SeedFill(src, d4, 2, 4, 8, 1, 5, 3); check_rows(__LINE__, "SeedFill dstRow 4", d4, 4, 8, w); }
	// a diagonal gap does not leak: the fill is four-connected
	unsigned char gap[16];
	memcpy(gap, src, 16); gap[6 * 2 + 1] &= (unsigned char) ~0x40; SETB(gap, 2, 10, 7);
	{ static const char *const w[8] = { "................", "................", "....#####.......", "....#####.......", "....#####.......", "....#####.......", "................", "................" };
	  memset(dst, 0xAA, sizeof dst); SeedFill(gap, dst, 2, 2, 8, 1, 5, 3); check_rows(__LINE__, "SeedFill diagonal gap", dst, 2, 8, w); }
	{ static const char *const w[8] = { "................", "...#######......", "...#######......", "...#######......", "...#######......", "...#######......", "...#######......", "................" };
	  memset(dst, 0xAA, sizeof dst); CalcMask(src, dst, 2, 2, 8, 1); check_rows(__LINE__, "CalcMask closed", dst, 2, 8, w); }
	{ static const char *const w[8] = { "................", "...#######......", "...#######......", "...#######......", "...#######......", "...#######......", "...######.......", "..........#....." };
	  memset(dst, 0xAA, sizeof dst); CalcMask(gap, dst, 2, 2, 8, 1); check_rows(__LINE__, "CalcMask diagonal gap", dst, 2, 8, w); }
	{ unsigned char c[16]; memset(c, 0, 16); for (int x = 3; x <= 9; x++) { SETB(c, 2, x, 1); SETB(c, 2, x, 6); } for (int y = 1; y <= 6; y++) SETB(c, 2, 3, y);
	  static const char *const w[8] = { "................", "...#######......", "...#............", "...#............", "...#............", "...#............", "...#######......", "................" };
	  memset(dst, 0xAA, sizeof dst); CalcMask(c, dst, 2, 2, 8, 1); check_rows(__LINE__, "CalcMask open shape", dst, 2, 8, w); }
	{ unsigned char d4[32]; static const char *const w[8] = { "................................", "...#######......................", "...#######......................", "...#######......................", "...#######......................", "...#######......................", "...#######......................", "................................" };
	  memset(d4, 0xAA, sizeof d4); CalcMask(src, d4, 2, 4, 8, 1); check_rows(__LINE__, "CalcMask dstRow 4", d4, 4, 8, w); }
}

static void test_copy_pixmap(void)
{
	static unsigned char buf[64];
	PixMapHandle a = NewPixMap(), b = NewPixMap();
	PixMap *m = *a;
	m->baseAddr = (Ptr) buf; m->rowBytes = (short) (8 | 0x8000); SetRect(&m->bounds, 1, 2, 7, 9); m->pmVersion = 3;
	m->hRes = 0x480000; m->vRes = 0x500000; m->pixelType = 0; m->pixelSize = 8; m->cmpCount = 1; m->cmpSize = 8;
	CTabHandle ct = GetCTable(8);
	m->pmTable = ct;
	void *ext = (*b)->pmExt;
	CopyPixMap(a, b);
	PixMap *n = *b;
	CHECK(n->baseAddr == (Ptr) buf);
	CHECK((n->rowBytes & 0xffff) == 0x8008);
	CHECK(n->bounds.top == 2 && n->bounds.left == 1 && n->bounds.bottom == 9 && n->bounds.right == 7);
	CHECK(n->pmVersion == 3 && n->hRes == 0x480000 && n->vRes == 0x500000 && n->pixelSize == 8 && n->cmpSize == 8);
	CHECK(n->pmExt == ext);
	// the color table is a copy: another handle with the same contents
	CHECK(n->pmTable != NULL && n->pmTable != m->pmTable);
	if (n->pmTable) {
		CHECK(GetHandleSize((Handle) n->pmTable) == GetHandleSize((Handle) m->pmTable));
		CHECK(memcmp(*n->pmTable, *m->pmTable, (size_t) GetHandleSize((Handle) m->pmTable)) == 0);
	}
	// no color table in the source: none in the destination
	{ PixMapHandle c = NewPixMap(), d = NewPixMap(); DisposeCTable((*c)->pmTable); (*c)->pmTable = NULL; CopyPixMap(c, d); CHECK((*d)->pmTable == NULL); }
	CopyPixMap(NULL, b);
	CHECK((*b)->pixelSize == 8);
}

static void test_set_port_bits(void)
{
	GWorldPtr g;
	Rect r = {0, 0, 4, 4};
	CHECK(NewGWorld(&g, 32, &r, NULL, NULL, 0) == noErr);
	LockPixels(GetGWorldPixMap(g));
	CGrafPtr savedPort; GDHandle savedDev; GetGWorld(&savedPort, &savedDev);
	SetGWorld(g, NULL);
	unsigned char bits[8] = {0};
	BitMap bm; bm.baseAddr = (Ptr) bits; bm.rowBytes = 2; SetRect(&bm.bounds, 10, 20, 14, 24);
	SetPortBits(&bm);
	Rect pb; GetPortBounds(g, &pb);
	CHECK(pb.top == 0 && pb.left == 0 && pb.bottom == 4 && pb.right == 4);
	CHECK(GetPixBaseAddr(GetPortPixMap(g)) != (Ptr) bits);
	CHECK(GetPixDepth(GetPortPixMap(g)) == 32);
	RGBColor red = {0xffff, 0, 0};
	RGBForeColor(&red);
	PaintRect(&r);
	unsigned char zero[8] = {0};
	check_bytes(__LINE__, "bit map after drawing", bits, zero, 8);
	unsigned char *p = (unsigned char *) GetPixBaseAddr(GetGWorldPixMap(g));
	CHECK(p[0] == 0xff && p[1] == 0xff && p[2] == 0 && p[3] == 0);
	SetPortBits(NULL);
	SetGWorld(savedPort, savedDev);
	DisposeGWorld(g);
}

int main(void)
{
	setbuf(stdout, NULL);
	test_packbits();
	test_mask_table();
	test_seed_fill_calc_mask();
	test_copy_pixmap();
	test_set_port_bits();
	if (g_failures) { printf("FAIL qd_utilities: %d failure(s)\n", g_failures); return 1; }
	printf("PASS qd_utilities\n");
	return 0;
}
#endif
