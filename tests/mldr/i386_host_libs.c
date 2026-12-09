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

// An i386 program that calls the wrapped host libraries FreeType, libpng, libjpeg, giflib, libtiff and fontconfig
// (src/native), through the in-process bridge (src/startup/mldr/emu/emu_hostlib32.c). It covers
// structs whose layout differs (FT_FaceRec, FT_GlyphSlotRec, jpeg_compress_struct, GifFileType, FcFontSet), pointers
// into them, callbacks (outline decomposition, png and gif I/O, the TIFF client procedures), a png row array whose
// length only libpng knows, and TIFFGetField. Built against the host's headers, as Darling's own i386 code is
// (tests/ppc-hostlibs/build.sh builds it for ppc):
//
//   mkdir inc; for h in ft2build.h:freetype2/ft2build.h freetype:freetype2/freetype png.h pngconf.h pnglibconf.h \
//       jpeglib.h jconfig.h jmorecfg.h gif_lib.h tiffio.h tiff.h tiffconf.h tiffvers.h fontconfig; do
//     ln -s /usr/include/${h#*:} inc/${h%%:*}; done
//   N=$DESTDIR/usr/libexec/darling/usr/lib/native   # the installed wrappers
//   clang -target i386-apple-macos10.13 -isysroot $SDK -Iinc -Isrc/startup/mldr/elfcalls -o i386_host_libs tests/mldr/i386_host_libs.c \
//     $N/libFreeType.dylib $N/libpng.dylib $N/libjpeg.dylib $N/libgif.dylib $N/libtiff.dylib $N/libfontconfig.dylib
//
// Run it in Darling (it reads LiberationSans-Regular.ttf from the host's /usr/share/fonts/liberation), optionally
// with one of freetype, png, jpeg, gif, tiff or fontconfig to run that part alone.
#include <stdio.h>
#include <time.h>
#include <stdlib.h>
#include <string.h>
#include <setjmp.h>
#include <stdarg.h>
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_OUTLINE_H
#include FT_TRUETYPE_TABLES_H
#include FT_STROKER_H
#include <png.h>
#include <jpeglib.h>
#include <gif_lib.h>
#include <tiffio.h>
#include <fontconfig/fontconfig.h>
#ifdef __i386__
#include <elfcalls.h>

extern struct elf_calls* _elfcalls;
#endif

static int failures;
#define CHECK(c, ...) do { int ok_ = !!(c); printf("%s: ", ok_ ? "ok" : "FAIL"); printf(__VA_ARGS__); printf("\n"); if (!ok_) failures++; } while (0)

static unsigned char* read_file(const char* path, long* size)
{
	FILE* f = fopen(path, "rb");
	if (!f) return NULL;
	fseek(f, 0, SEEK_END); *size = ftell(f); fseek(f, 0, SEEK_SET);
	unsigned char* b = malloc(*size);
	if (fread(b, 1, *size, f) != (size_t)*size) { free(b); b = NULL; }
	fclose(f);
	return b;
}

struct counts { int move, line, conic, cubic; };
static int on_move(const FT_Vector* to, void* u) { (void)to; ((struct counts*)u)->move++; return 0; }
static int on_line(const FT_Vector* to, void* u) { (void)to; ((struct counts*)u)->line++; return 0; }
static int on_conic(const FT_Vector* c, const FT_Vector* to, void* u) { (void)c; (void)to; ((struct counts*)u)->conic++; return 0; }
static int on_cubic(const FT_Vector* a, const FT_Vector* b, const FT_Vector* to, void* u) { (void)a; (void)b; (void)to; ((struct counts*)u)->cubic++; return 0; }

// FT_Generic: client data with a finalizer that FreeType calls as it destroys the object
static int finalizer_calls;
static void* finalized_object;
static int finalizer_data;
static void face_finalizer(void* object)
{
	finalizer_calls++;
	finalized_object = object;
	// the object is still whole while its finalizer runs
	if (((FT_Face)object)->generic.data != &finalizer_data)
		finalizer_calls = -100;
}

// the same for the glyph slot and the size of a face, which hang off it
static int slot_finalizer_calls, size_finalizer_calls;
static void slot_finalizer(void* object) { (void)object; slot_finalizer_calls++; }
static void size_finalizer(void* object) { (void)object; size_finalizer_calls++; }

static void test_freetype(void)
{
	FT_Library lib = NULL;
	CHECK(FT_Init_FreeType(&lib) == 0 && lib != NULL, "FT_Init_FreeType");
	FT_Int a = -1, b = -1, c = -1;
	FT_Library_Version(lib, &a, &b, &c);
	CHECK(a == 2, "FT_Library_Version %d.%d.%d", a, b, c);
	long size = 0;
	unsigned char* font = read_file("/Volumes/SystemRoot/usr/share/fonts/liberation/LiberationSans-Regular.ttf", &size);
	CHECK(font != NULL, "font file read (%ld bytes)", size);
	if (!font) return;
	FT_Face face = NULL;
	CHECK(FT_New_Memory_Face(lib, font, size, 0, &face) == 0 && face != NULL, "FT_New_Memory_Face");
	if (!face) return;
	CHECK(face->num_glyphs > 100 && face->units_per_EM == 2048, "face: %ld glyphs, %d units per em", face->num_glyphs, face->units_per_EM);
	CHECK(face->family_name && strcmp(face->family_name, "Liberation Sans") == 0, "family name %s", face->family_name ? face->family_name : "(null)");
	CHECK(face->num_charmaps > 0 && face->charmaps[0] != NULL && face->charmaps[0]->face == face, "charmaps: %d, back to the face", face->num_charmaps);
	CHECK(FT_Set_Char_Size(face, 0, 32 * 64, 72, 72) == 0, "FT_Set_Char_Size");
	CHECK(face->size && face->size->metrics.y_ppem == 32, "size metrics: %d ppem", face->size ? face->size->metrics.y_ppem : -1);
	const FT_UInt gi = FT_Get_Char_Index(face, 'A');
	CHECK(gi != 0, "FT_Get_Char_Index('A') = %u", gi);
	CHECK(FT_Load_Glyph(face, gi, FT_LOAD_NO_BITMAP) == 0, "FT_Load_Glyph");
	FT_GlyphSlot slot = face->glyph;
	CHECK(slot->format == FT_GLYPH_FORMAT_OUTLINE && slot->outline.n_points > 4, "outline: %d points, %d contours", slot->outline.n_points, slot->outline.n_contours);
	// the contour ends: 'A' has an outer contour and the hole of its counter, whose last points are the last of the outline
	CHECK(slot->outline.n_contours == 2 && slot->outline.contours != NULL && slot->outline.contours[0] > 0 &&
		slot->outline.contours[0] < slot->outline.contours[1] && slot->outline.contours[1] == slot->outline.n_points - 1,
		"outline contour ends: %d, %d", slot->outline.n_contours > 0 ? slot->outline.contours[0] : -1,
		slot->outline.n_contours > 1 ? slot->outline.contours[1] : -1);
	CHECK(slot->advance.x > 15 * 64 && slot->advance.x < 30 * 64, "advance %ld", slot->advance.x);
	const FT_Pos x0 = slot->outline.points[0].x;
	FT_Outline_Translate(&slot->outline, 64, 0);
	CHECK(slot->outline.points[0].x == x0 + 64, "FT_Outline_Translate through a pointer into the glyph slot: %ld -> %ld", x0, slot->outline.points[0].x);
	FT_Outline_Translate(&slot->outline, -64, 0);
	struct counts n = { 0, 0, 0, 0 };
	FT_Outline_Funcs funcs = { on_move, on_line, on_conic, on_cubic, 0, 0 };
	CHECK(FT_Outline_Decompose(&slot->outline, &funcs, &n) == 0 && n.move == 2 && n.line > 0, "FT_Outline_Decompose callbacks: %d moves, %d lines, %d conics", n.move, n.line, n.conic);
	FT_BBox cb;
	FT_Outline_Get_CBox(&slot->outline, &cb);
	CHECK(FT_Outline_Check(&slot->outline) == 0 && cb.xMax > cb.xMin, "FT_Outline_Get_CBox %ld..%ld", cb.xMin, cb.xMax);
	const int rerr = FT_Render_Glyph(slot, FT_RENDER_MODE_NORMAL);
	CHECK(rerr == 0 && slot->format == FT_GLYPH_FORMAT_BITMAP, "FT_Render_Glyph: error %d, format %08x", rerr, (unsigned)slot->format);
	if (rerr) return;
	long ink = 0;
	for (unsigned y = 0; y < slot->bitmap.rows; y++)
		for (unsigned x = 0; x < slot->bitmap.width; x++)
			ink += slot->bitmap.buffer[y * slot->bitmap.pitch + x];
	CHECK(slot->bitmap.width > 15 && slot->bitmap.rows > 15 && ink > 10000, "bitmap %ux%u, ink %ld", slot->bitmap.width, slot->bitmap.rows, ink);
	FT_Vector k = { 0, 0 };
	CHECK(FT_Get_Kerning(face, FT_Get_Char_Index(face, 'A'), FT_Get_Char_Index(face, 'V'), FT_KERNING_UNSCALED, &k) == 0, "FT_Get_Kerning A-V: %ld", k.x);
	TT_OS2* os2 = FT_Get_Sfnt_Table(face, FT_SFNT_OS2);
	CHECK(os2 && os2->usWeightClass == 400, "OS/2 table weight %d", os2 ? os2->usWeightClass : -1);
	const char* ps = FT_Get_Postscript_Name(face);
	CHECK(ps && strcmp(ps, "LiberationSans") == 0, "PostScript name %s", ps ? ps : "(null)");
	FT_Stroker stroker = NULL;
	CHECK(FT_Stroker_New(lib, &stroker) == 0, "FT_Stroker_New");
	FT_Stroker_Set(stroker, 64, FT_STROKER_LINECAP_ROUND, FT_STROKER_LINEJOIN_ROUND, 0);
	FT_Vector p0 = { 0, 0 }, p1 = { 640, 0 }, p2 = { 640, 640 };
	FT_Stroker_BeginSubPath(stroker, &p0, 1);
	FT_Stroker_LineTo(stroker, &p1);
	FT_Stroker_ConicTo(stroker, &p2, &p0);
	FT_Stroker_EndSubPath(stroker);
	FT_UInt np = 0, nc = 0;
	CHECK(FT_Stroker_GetCounts(stroker, &np, &nc) == 0 && np > 0, "FT_Stroker_GetCounts %u points %u contours", np, nc);
	FT_Outline out;
	CHECK(FT_Outline_New(lib, np, nc, &out) == 0 && out.n_points == (short)np, "FT_Outline_New: %d points", out.n_points);
	out.n_points = 0; out.n_contours = 0;
	FT_Stroker_Export(stroker, &out);
	CHECK(out.n_points == (short)np && out.points[np - 1].x != 0x7fffffff, "FT_Stroker_Export: %d points", out.n_points);
	FT_Outline_Done(lib, &out);
	FT_Stroker_Done(stroker);
#ifdef __i386__
	{
		// a lookup of a character takes the face, with the glyph slot and the outline it leads to: it must not
		// convert the whole of them on every call (500000 calls took more than two seconds when it did)
		struct timespec t0, t1;
		clock_gettime(CLOCK_MONOTONIC, &t0);
		FT_UInt found = 0;
		for (int i = 0; i < 500000; i++)
			found += FT_Get_Char_Index(face, 'A' + i % 26) != 0;
		clock_gettime(CLOCK_MONOTONIC, &t1);
		const double ms = (t1.tv_sec - t0.tv_sec) * 1000.0 + (t1.tv_nsec - t0.tv_nsec) / 1e6;
		CHECK(found == 500000 && ms < 2000, "500000 FT_Get_Char_Index calls: %.0f ms (budget 2000)", ms);
	}
#endif
	face->generic.data = &finalizer_data;
	face->generic.finalizer = face_finalizer;
	face->glyph->generic.data = &finalizer_data;
	face->glyph->generic.finalizer = slot_finalizer;
	face->size->generic.data = &finalizer_data;
	face->size->generic.finalizer = size_finalizer;
	FT_Face done = face;
	CHECK(FT_Done_Face(face) == 0, "FT_Done_Face");
	CHECK(slot_finalizer_calls == 1 && size_finalizer_calls == 1,
		"FT_Generic finalizers of the glyph slot and the size called once (%d, %d calls)", slot_finalizer_calls,
		size_finalizer_calls);
	CHECK(finalizer_calls == 1 && finalized_object == done, "FT_Generic finalizer called once with the face (%d calls)",
		finalizer_calls);
	CHECK(FT_Done_FreeType(lib) == 0, "FT_Done_FreeType");
	free(font);
}

struct membuf { unsigned char* data; size_t size, pos; };
static void png_write_cb(png_structp png, png_bytep data, png_size_t len)
{
	struct membuf* m = png_get_io_ptr(png);
	m->data = realloc(m->data, m->size + len);
	memcpy(m->data + m->size, data, len);
	m->size += len;
}
static void png_flush_cb(png_structp png) { (void)png; }
static void png_read_cb(png_structp png, png_bytep data, png_size_t len)
{
	struct membuf* m = png_get_io_ptr(png);
	if (m->pos + len > m->size) png_error(png, "short read");
	memcpy(data, m->data + m->pos, len);
	m->pos += len;
}

static void test_png(void)
{
	enum { W = 16, H = 8 };
	struct membuf m = { NULL, 0, 0 };
	png_structp w = png_create_write_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
	png_infop wi = png_create_info_struct(w);
	CHECK(w && wi, "png_create_write_struct");
	if (setjmp(png_jmpbuf(w))) { CHECK(0, "png write error"); return; }
	png_set_write_fn(w, &m, png_write_cb, png_flush_cb);
	png_set_IHDR(w, wi, W, H, 8, PNG_COLOR_TYPE_RGBA, PNG_INTERLACE_NONE, PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);
	png_set_compression_level(w, 9);
	png_write_info(w, wi);
	unsigned char rows[H][W * 4];
	png_bytep rowp[H];
	for (int y = 0; y < H; y++) {
		for (int x = 0; x < W * 4; x++) rows[y][x] = (unsigned char)(y * 31 + x * 7);
		rowp[y] = rows[y];
	}
	png_write_image(w, rowp);
	png_write_end(w, wi);
	png_destroy_write_struct(&w, &wi);
	CHECK(m.size > 8 && memcmp(m.data, "\x89PNG", 4) == 0, "png written through callbacks: %zu bytes", m.size);

	png_structp r = png_create_read_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
	png_infop ri = png_create_info_struct(r);
	if (setjmp(png_jmpbuf(r))) { CHECK(0, "png read error"); return; }
	png_set_read_fn(r, &m, png_read_cb);
	png_read_png(r, ri, PNG_TRANSFORM_IDENTITY, NULL);
	CHECK(png_get_image_width(r, ri) == W && png_get_image_height(r, ri) == H && png_get_channels(r, ri) == 4, "png read: %ux%u, %u channels", png_get_image_width(r, ri), png_get_image_height(r, ri), png_get_channels(r, ri));
	png_bytepp got = png_get_rows(r, ri);
	int same = got != NULL;
	for (int y = 0; same && y < H; y++) same = memcmp(got[y], rows[y], W * 4) == 0;
	CHECK(same, "png_get_rows: the pixels come back");
	png_destroy_read_struct(&r, &ri, NULL);
	free(m.data);
}

static void test_jpeg(void)
{
	enum { W = 32, H = 16 };
	struct jpeg_compress_struct cc;
	struct jpeg_error_mgr jerr;
	cc.err = jpeg_std_error(&jerr);
	jpeg_create_compress(&cc);
	unsigned char* out = NULL;
	unsigned long outsize = 0;
	jpeg_mem_dest(&cc, &out, &outsize);
	cc.image_width = W; cc.image_height = H; cc.input_components = 1; cc.in_color_space = JCS_GRAYSCALE;
	jpeg_set_defaults(&cc);
	jpeg_set_quality(&cc, 95, TRUE);
	jpeg_start_compress(&cc, TRUE);
	unsigned char img[H][W];
	for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) img[y][x] = (unsigned char)(x * 8);
	while (cc.next_scanline < cc.image_height) {
		JSAMPROW row = img[cc.next_scanline];
		jpeg_write_scanlines(&cc, &row, 1);
	}
	jpeg_finish_compress(&cc);
	jpeg_destroy_compress(&cc);
	CHECK(out != NULL && outsize > 100 && out[0] == 0xff && out[1] == 0xd8, "jpeg compressed to memory: %lu bytes", outsize);
	if (!out) return;

	struct jpeg_decompress_struct dc;
	dc.err = jpeg_std_error(&jerr);
	jpeg_create_decompress(&dc);
	jpeg_mem_src(&dc, out, outsize);
	CHECK(jpeg_read_header(&dc, TRUE) == JPEG_HEADER_OK && dc.image_width == W && dc.image_height == H, "jpeg header: %ux%u", dc.image_width, dc.image_height);
	jpeg_start_decompress(&dc);
	int maxdiff = 0;
	unsigned char line[W];
	while (dc.output_scanline < dc.output_height) {
		JSAMPROW row = line;
		const unsigned y = dc.output_scanline;
		jpeg_read_scanlines(&dc, &row, 1);
		for (int x = 0; x < W; x++) { int d = abs(line[x] - img[y][x]); if (d > maxdiff) maxdiff = d; }
	}
	jpeg_finish_decompress(&dc);
	jpeg_destroy_decompress(&dc);
	CHECK(maxdiff < 16, "jpeg decoded: largest difference %d", maxdiff);
	// out came from the host's malloc, and the caller releases it with free(): Darwin's free() hands a block no zone
	// owns to the host (one it does not take aborts the program).
	free(out);
	CHECK(1, "the guest freed the buffer jpeg_mem_dest allocated");

#ifdef __i386__
	// a library that wants to release such a buffer with the host's own free looks it up in the host C library by
	// name; the bridge must give that lookup a callable function (it used to refuse it and abort the program)
	unsigned char* out2 = NULL;
	unsigned long out2size = 0;
	jpeg_create_compress(&cc);
	jpeg_mem_dest(&cc, &out2, &out2size);
	cc.image_width = W; cc.image_height = H; cc.input_components = 1; cc.in_color_space = JCS_GRAYSCALE;
	jpeg_set_defaults(&cc);
	jpeg_start_compress(&cc, TRUE);
	while (cc.next_scanline < cc.image_height) {
		JSAMPROW row = img[cc.next_scanline];
		jpeg_write_scanlines(&cc, &row, 1);
	}
	jpeg_finish_compress(&cc);
	jpeg_destroy_compress(&cc);
	CHECK(out2 != NULL && out2size > 100, "jpeg compressed to memory again: %lu bytes", out2size);
	void (*host_free)(void*) = ELFCALLS_SIGN(ELFCALL(_elfcalls, dlsym_fatal)(NULL, "free"));
	if (out2) host_free(out2);
	CHECK(host_free != NULL, "the guest freed the buffer through the host's free");
#endif
}

#ifdef __i386__
// the host's allocator functions, looked up by name as a library does: a block comes back zeroed or with its contents
// kept, and is released again
static void test_host_allocator(void)
{
	void* (*host_malloc)(size_t) = ELFCALLS_SIGN(ELFCALL(_elfcalls, dlsym_fatal)(NULL, "malloc"));
	void* (*host_calloc)(size_t, size_t) = ELFCALLS_SIGN(ELFCALL(_elfcalls, dlsym_fatal)(NULL, "calloc"));
	void* (*host_realloc)(void*, size_t) = ELFCALLS_SIGN(ELFCALL(_elfcalls, dlsym_fatal)(NULL, "realloc"));
	void (*host_free)(void*) = ELFCALLS_SIGN(ELFCALL(_elfcalls, dlsym_fatal)(NULL, "free"));
	unsigned char* a = host_malloc(16);
	CHECK(a != NULL, "host malloc");
	if (!a) return;
	memset(a, 0x5a, 16);
	unsigned char* b = host_realloc(a, 4096);
	CHECK(b != NULL && b[0] == 0x5a && b[15] == 0x5a, "host realloc keeps the contents");
	unsigned char* c = host_calloc(8, 8);
	int zero = c != NULL;
	for (int i = 0; zero && i < 64; i++) zero = c[i] == 0;
	CHECK(zero, "host calloc zeroes the block");
	host_free(b);
	host_free(c);
	host_free(NULL);
	CHECK(1, "host free released the blocks");
}
#endif

// a 2x2 GIF with a four-color palette: pixels 0 1 / 1 0
static const unsigned char gif_bytes[] = {
	0x47, 0x49, 0x46, 0x38, 0x37, 0x61, 0x02, 0x00, 0x02, 0x00, 0x81, 0x00, 0x00, 0xff, 0x00, 0x00, 0x00, 0x00,
	0xff, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x2c, 0x00, 0x00, 0x00, 0x00, 0x02, 0x00, 0x02, 0x00, 0x00, 0x08,
	0x07, 0x00, 0x01, 0x04, 0x08, 0x00, 0x20, 0x20, 0x00, 0x3b,
};
static int gif_read_cb(GifFileType* gif, GifByteType* buf, int len)
{
	struct membuf* m = gif->UserData;
	if (m->pos + len > m->size) len = (int)(m->size - m->pos);
	memcpy(buf, m->data + m->pos, len);
	m->pos += len;
	return len;
}

static void test_gif(void)
{
	struct membuf m = { (unsigned char*)gif_bytes, sizeof(gif_bytes), 0 };
	int err = 0;
	GifFileType* gif = DGifOpen(&m, gif_read_cb, &err);
	CHECK(gif != NULL && gif->SWidth == 2 && gif->SHeight == 2, "DGifOpen through a read callback: %dx%d", gif ? gif->SWidth : -1, gif ? gif->SHeight : -1);
	if (!gif) return;
	const int rc = DGifSlurp(gif);
	CHECK(rc == GIF_OK && gif->ImageCount == 1 && gif->SavedImages[0].ImageDesc.Width == 2, "DGifSlurp: %d images", gif->ImageCount);
	CHECK(gif->SColorMap && gif->SColorMap->ColorCount == 4 && gif->SColorMap->Colors[0].Red == 0xff, "color map");
	if (rc == GIF_OK && gif->ImageCount == 1) {
		const GifByteType* px = gif->SavedImages[0].RasterBits;
		CHECK(px[0] == 0 && px[1] == 1 && px[2] == 1 && px[3] == 0, "pixels %d %d %d %d", px[0], px[1], px[2], px[3]);
	}
	CHECK(DGifCloseFile(gif, &err) == GIF_OK, "DGifCloseFile");
}

// a 2x2 8-bit RGB TIFF, uncompressed, little-endian, made by hand
static unsigned char tiff_bytes[256];
static size_t tiff_size;
static void put16(unsigned char* p, unsigned v) { p[0] = v; p[1] = v >> 8; }
static void put32(unsigned char* p, unsigned v) { p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24; }
static void make_tiff(void)
{
	unsigned char* t = tiff_bytes;
	memcpy(t, "II*\0", 4); put32(t + 4, 8);
	static const unsigned short tags[][4] = {
		{ 256, 3, 1, 2 }, { 257, 3, 1, 2 }, { 258, 3, 3, 0 }, { 259, 3, 1, 1 }, { 262, 3, 1, 2 },
		{ 273, 4, 1, 0 }, { 277, 3, 1, 3 }, { 278, 3, 1, 2 }, { 279, 4, 1, 12 }, { 305, 2, 5, 0 }, { 318, 5, 2, 0 },
	};
	const unsigned n = sizeof(tags) / sizeof(tags[0]);
	unsigned char* d = t + 8; put16(d, n); d += 2;
	const unsigned extra = 8 + 2 + n * 12 + 4, bps_at = extra, sw_at = extra + 6, data_at = extra + 12, wp_at = data_at + 12;
	for (unsigned i = 0; i < n; i++, d += 12) {
		put16(d, tags[i][0]); put16(d + 2, tags[i][1]); put32(d + 4, tags[i][2]);
		unsigned v = tags[i][3];
		if (tags[i][0] == 258) v = bps_at; else if (tags[i][0] == 273) v = data_at; else if (tags[i][0] == 305) v = sw_at; else if (tags[i][0] == 318) v = wp_at;
		if (tags[i][1] == 3 && tags[i][2] == 1) put16(d + 8, v); else put32(d + 8, v);
	}
	put32(d, 0);
	put16(t + bps_at, 8); put16(t + bps_at + 2, 8); put16(t + bps_at + 4, 8);
	memcpy(t + sw_at, "test", 5);
	static const unsigned char px[12] = { 255,0,0, 0,255,0, 0,0,255, 255,255,255 };
	memcpy(t + data_at, px, 12);
	// the white point: two rationals (3127/10000 and 3290/10000)
	put32(t + wp_at, 3127); put32(t + wp_at + 4, 10000); put32(t + wp_at + 8, 3290); put32(t + wp_at + 12, 10000);
	tiff_size = wp_at + 16;
}
static struct membuf g_tiff;
static tmsize_t tiff_read(thandle_t h, void* buf, tmsize_t n) { struct membuf* m = h; if (m->pos + n > m->size) n = m->size - m->pos; memcpy(buf, m->data + m->pos, n); m->pos += n; return n; }
static tmsize_t tiff_write(thandle_t h, void* buf, tmsize_t n) { (void)h; (void)buf; (void)n; return -1; }
static toff_t tiff_seek(thandle_t h, toff_t off, int whence) { struct membuf* m = h; m->pos = whence == SEEK_SET ? off : whence == SEEK_CUR ? m->pos + off : m->size + off; return m->pos; }
static int tiff_close(thandle_t h) { (void)h; return 0; }
static toff_t tiff_size_cb(thandle_t h) { return ((struct membuf*)h)->size; }
static int tiff_map(thandle_t h, void** base, toff_t* size) { (void)h; (void)base; (void)size; return 0; }
static void tiff_unmap(thandle_t h, void* base, toff_t size) { (void)h; (void)base; (void)size; }
static int warnings;
static void tiff_warn(const char* module, const char* fmt, va_list ap)
{
	char msg[256];
	vsnprintf(msg, sizeof(msg), fmt, ap);
	(void)module;
	warnings += msg[0] != 0;
}

static void test_tiff(void)
{
	make_tiff();
	g_tiff = (struct membuf){ tiff_bytes, tiff_size, 0 };
	TIFFSetWarningHandler(tiff_warn);
	TIFF* tif = TIFFClientOpen("mem", "r", &g_tiff, tiff_read, tiff_write, tiff_seek, tiff_close, tiff_size_cb, tiff_map, tiff_unmap);
	CHECK(tif != NULL, "TIFFClientOpen through callbacks");
	if (!tif) return;
	uint32_t w = 0, h = 0;
	uint16_t bps = 0, spp = 0;
	char* sw = NULL;
	CHECK(TIFFGetField(tif, TIFFTAG_IMAGEWIDTH, &w) && TIFFGetField(tif, TIFFTAG_IMAGELENGTH, &h) && w == 2 && h == 2, "TIFFGetField size %ux%u", w, h);
	CHECK(TIFFGetField(tif, TIFFTAG_BITSPERSAMPLE, &bps) && TIFFGetFieldDefaulted(tif, TIFFTAG_SAMPLESPERPIXEL, &spp) && bps == 8 && spp == 3, "TIFFGetField %u bits, %u samples", bps, spp);
	CHECK(TIFFGetField(tif, TIFFTAG_SOFTWARE, &sw) && sw && strcmp(sw, "test") == 0, "TIFFGetField string %s", sw ? sw : "(null)");
	float* white = NULL;
	CHECK(TIFFGetField(tif, TIFFTAG_WHITEPOINT, &white) && white && white[0] > 0.3126f && white[0] < 0.3128f && white[1] > 0.3289f && white[1] < 0.3291f,
		"TIFFGetField array of floats %g %g", white ? white[0] : -1.f, white ? white[1] : -1.f);
	uint32_t raster[4];
	CHECK(TIFFReadRGBAImageOriented(tif, w, h, raster, ORIENTATION_TOPLEFT, 0) == 1 && raster[0] == 0xff0000ffu && raster[3] == 0xffffffffu, "TIFFReadRGBAImageOriented %08x %08x", raster[0], raster[3]);
	TIFFClose(tif);
	printf("(%d libtiff warnings)\n", warnings);
}

static void test_fontconfig(void)
{
	FcPattern* p = FcPatternCreate();
	CHECK(p != NULL && FcPatternAddString(p, FC_FAMILY, (const FcChar8*)"Liberation Sans") && FcPatternAddInteger(p, FC_WEIGHT, 80), "FcPatternCreate and add");
	FcChar8* s = NULL;
	int weight = 0;
	CHECK(FcPatternGetString(p, FC_FAMILY, 0, &s) == FcResultMatch && s && strcmp((char*)s, "Liberation Sans") == 0, "FcPatternGetString %s", s ? (char*)s : "(null)");
	CHECK(FcPatternGetInteger(p, FC_WEIGHT, 0, &weight) == FcResultMatch && weight == 80, "FcPatternGetInteger %d", weight);
	FcChar8* name = FcNameUnparse(p);
	CHECK(name && strstr((char*)name, "Liberation Sans"), "FcNameUnparse %s", name ? (char*)name : "(null)");
	FcStrFree(name);
	FcCharSet* cs = FcCharSetCreate();
	FcCharSetAddChar(cs, 'A');
	FcPatternAddCharSet(p, FC_CHARSET, cs);
	FcCharSet* got = NULL;
	CHECK(FcPatternGetCharSet(p, FC_CHARSET, 0, &got) == FcResultMatch && got && FcCharSetIsSubset(cs, got), "FcPatternGetCharSet");
	FcCharSetDestroy(cs);
	FcFontSet* set = FcFontSetCreate();
	FcFontSetAdd(set, FcPatternDuplicate(p));
	FcFontSetAdd(set, FcPatternDuplicate(p));
	CHECK(set->nfont == 2 && set->fonts[1] != NULL, "FcFontSet: %d fonts", set->nfont);
	FcChar8* s2 = NULL;
	CHECK(FcPatternGetString(set->fonts[1], FC_FAMILY, 0, &s2) == FcResultMatch && s2 && strcmp((char*)s2, "Liberation Sans") == 0, "a pattern of the font set");
	FcFontSetDestroy(set);
	FcPatternDestroy(p);
}

int main(int argc, char** argv)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	const char* only = argc > 1 ? argv[1] : NULL;
	if (!only || !strcmp(only, "freetype")) test_freetype();
	if (!only || !strcmp(only, "png")) test_png();
	if (!only || !strcmp(only, "jpeg")) test_jpeg();
#ifdef __i386__
	if (!only || !strcmp(only, "allocator")) test_host_allocator();
#endif
	if (!only || !strcmp(only, "gif")) test_gif();
	if (!only || !strcmp(only, "tiff")) test_tiff();
	if (!only || !strcmp(only, "fontconfig")) test_fontconfig();
	printf("%s (%d failures)\n", failures ? "FAIL" : "PASS", failures);
	return failures != 0;
}
