// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// Text of QuickDraw II. A font of the guest is a header and a Macintosh font whose words are in the guest's byte order
// (Toolbox Reference 2, "Font definition"). It becomes an 'NFNT' resource, and Darling's bitmap fonts measure it and draw it with
// its styles into a map of one bit per pixel. What is left for this file is what the Macintosh does not have: the two kinds of
// fixed width, the text modes and the two colors, which are painted through the pen as regions.

#include "iigs_grafport.h"
#include "iigs_system_font.h"

#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* A family number of our own; the resource of a size has the number 128 * family + size. */
enum { FAMILY = 200, SIZE = 12, FONT_ID = FAMILY * 128 + SIZE, MF_HEADER = IIGS_FONT_MF_HEADER, IIGS_HEADER = 12 };

static uint32_t be16(const uint8_t *bytes)
{
	return (uint32_t)bytes[0] << 8 | bytes[1];
}

static void swap_words(uint8_t *bytes, uint32_t size)
{
	for (uint32_t i = 0; i + 1 < size; i += 2) {
		uint8_t low = bytes[i];
		bytes[i] = bytes[i + 1];
		bytes[i + 1] = low;
	}
}

/* The bytes of the strike: rows of 16-bit words, both numbers from the font */
static uint64_t strike_size(uint32_t words, uint32_t rows)
{
	return (uint64_t)words * 2 * rows;
}

/* Swaps the words of the Macintosh part, either way: everything but the strike. */
static bool swap_font(uint8_t *font, uint32_t size, bool to_guest)
{
	if (size < MF_HEADER)
		return false;
	uint8_t head[MF_HEADER];
	memcpy(head, font, sizeof(head));
	if (!to_guest)
		swap_words(head, sizeof(head));
	uint64_t bytes = strike_size(be16(head + 24), be16(head + 14));
	if (bytes > size - MF_HEADER)
		return false;
	uint32_t strike = (uint32_t)bytes;
	swap_words(font, MF_HEADER);
	swap_words(font + MF_HEADER + strike, size - MF_HEADER - strike);
	return true;
}

/* A resource file for fonts that nothing else sees and that is gone with the process, or -1 */
static ResFileRefNum new_resource_file(void)
{
	char path[] = "/tmp/iigs-font.XXXXXX";
	int file = mkstemp(path);
	if (file < 0)
		return -1;
	close(file);
	FSRef ref;
	ResFileRefNum number = -1;
	if (FSPathMakeRef((const UInt8 *)path, &ref, NULL) == noErr &&
		FSCreateResourceFork(&ref, 0, NULL, 0) == noErr)
		FSOpenResourceFile(&ref, 0, NULL, fsRdWrPerm, &number);
	unlink(path);
	return number;
}

static bool open_resource_file(struct iigs_qd *qd)
{
	if (qd->resource_file == -1)
		qd->resource_file = new_resource_file();
	return qd->resource_file != -1;
}

static uint32_t checksum(const uint8_t *bytes, uint32_t size)
{
	uint32_t sum = 2166136261u;
	for (uint32_t i = 0; i < size; ++i)
		sum = (sum ^ bytes[i]) * 16777619u;
	return sum | 1;
}

bool iigs_font_size(const uint8_t bytes[IIGS_FONT_MF_HEADER], uint32_t head, uint32_t *size)
{
	uint32_t first = iigs_read(bytes + 2, 2), last = iigs_read(bytes + 4, 2);
	if (last < first || last > 255)
		return false;
	/* The strike, the places in it, and the offsets and widths, both with an entry for the missing symbol and one more. */
	uint64_t strike = strike_size(iigs_read(bytes + 24, 2), iigs_read(bytes + 14, 2));
	if (strike >= IIGS_RAM_SIZE)
		return false;
	uint32_t table = 2 * (last - first + 3), end = MF_HEADER + (uint32_t)strike + table;
	uint32_t widths = 16 + 2 * iigs_read(bytes + 16, 2);
	*size = head + (widths > end ? widths : end) + table;
	return true;
}

/* The font of a handle. One that the Memory Manager does not know is taken as the address of a pointer to a font. The font tells its size
 * then (Toolbox Reference 2, "Font record" and "MF part").
 */
static bool find_font(struct iigs_qd *qd, uint32_t handle, uint32_t *address, uint32_t *size)
{
	uint8_t bytes[MF_HEADER];
	if (iigs_guest_block(qd, handle, address, size))
		return true;
	if (!handle || !iigs_guest_read(qd->memory, handle, bytes, 4))
		return false;
	*address = iigs_read(bytes, 4) & 0xffffff;
	if (!*address || !iigs_guest_read(qd->memory, *address, bytes, 2))
		return false;
	uint32_t head = iigs_read(bytes, 2) * 2;
	return iigs_guest_read(qd->memory, *address + head, bytes, sizeof(bytes)) && iigs_font_size(bytes, head, size) &&
		iigs_guest_range(qd->memory, *address, *size, false);
}

/* Makes the font of the current port the font resource. False when the port has none that can be read. */
static bool use_font(struct iigs_qd *qd)
{
	uint8_t bytes[4];
	uint32_t address, size, needed;
	if (!iigs_guest_read(qd->memory, qd->port + PORT_FONT, bytes, 4) ||
		!find_font(qd, iigs_read(bytes, 4), &address, &size) || size < 2)
		return false;
	const uint8_t *font = qd->memory->ram + address;
	uint32_t head = iigs_read(font, 2) * 2;
	if (head > size || size - head < MF_HEADER || !iigs_font_size(font + head, head, &needed) || needed > size ||
		!open_resource_file(qd))
		return false;
	uint32_t check = checksum(font, size);
	if (check == qd->font_check)
		return true;
	Handle copy = NewHandle((Size)(size - head));
	if (!copy)
		return false;
	memcpy(*copy, font + head, size - head);
	if (!swap_font((uint8_t *)*copy, size - head, false)) {
		DisposeHandle(copy);
		return false;
	}
	/* The manual says that the type word is not looked at; Darling would take some values for fonts of several bits. */
	(*copy)[0] = (char)0x90;
	(*copy)[1] = 0;
	if (qd->font_resource) {
		RemoveResource(qd->font_resource);
		DisposeHandle(qd->font_resource);
	}
	qd->font_resource = NULL;
	qd->font_check = 0;
	AddResource(copy, 'NFNT', FONT_ID, (ConstStr255Param)"\p");
	if (ResError() != noErr) {
		DisposeHandle(copy);
		return false;
	}
	qd->font_resource = copy;
	qd->font_check = check;
	return true;
}

struct text_state {
	short old_file;
	CGrafPtr old_port;
	GDHandle old_device;
	GWorldPtr world;
	uint8_t *pixels;
	Rect box;
	uint8_t port[PORT_SIZE];
	Style face;
	unsigned flags;
};

/* Darling's port gets the font that use_font has made, in the style of the guest's port. */
static Style choose_font(struct iigs_qd *qd, const uint8_t *port)
{
	Style face = (Style)(iigs_read(port + PORT_TEXT_FACE, 2) & 0x1f);
	uint32_t address, size;
	TextFont(FAMILY);
	TextSize(SIZE);
	/* A style that the font was designed with is not applied again (Toolbox Reference 2, "Apple IIGS font header fields"). */
	if (find_font(qd, iigs_read(port + PORT_FONT, 4), &address, &size) && size >= IIGS_HEADER)
		face &= (Style)~iigs_read(qd->memory->ram + address + 4, 2);
	TextFace(face);
	TextMode(srcOr);
	return face;
}

short iigs_text_use(struct iigs_qd *qd, struct iigs_draw *draw)
{
	short old_file = CurResFile();
	const ColorSpec *colors = (**qd->bit_colors[draw->world->bits == 2]).ctTable;
	unsigned mask = (1u << draw->world->bits) - 1;
	RGBColor fore = colors[iigs_read(draw->port + PORT_FORE, 2) & mask].rgb, back = colors[iigs_read(draw->port + PORT_BACK, 2) & mask].rgb;
	if (qd->resource_file != -1)
		UseResFile(qd->resource_file);
	if (use_font(qd)) {
		UseResFile(qd->resource_file);
		choose_font(qd, draw->port);
	}
	PenNormal();
	/* The table of the world has a color of its own for each pixel value. */
	RGBForeColor(&fore);
	RGBBackColor(&back);
	return old_file;
}

void iigs_text_used(short old_file)
{
	const RGBColor black = {0, 0, 0}, white = {0xffff, 0xffff, 0xffff};
	RGBForeColor(&black);
	RGBBackColor(&white);
	UseResFile(old_file);
}

/* A world of one bit per pixel in the coordinates of the port, with the port's font */
static bool begin(struct iigs_qd *qd, struct text_state *state, const Rect *box)
{
	*state = (struct text_state){.box = *box};
	state->old_file = CurResFile();
	if (qd->resource_file != -1)
		UseResFile(qd->resource_file);
	if (!use_font(qd) || !iigs_guest_read(qd->memory, qd->port, state->port, PORT_SIZE)) {
		UseResFile(state->old_file);
		return false;
	}
	UseResFile(qd->resource_file);
	uint32_t row = (uint32_t)(box->right - box->left + 15) / 16 * 2;
	uint32_t rows = (uint32_t)(box->bottom - box->top);
	state->pixels = calloc(rows, row);
	GetGWorld(&state->old_port, &state->old_device);
	if (!state->pixels || NewGWorldFromPtr(&state->world, 1, box, NULL, NULL, 0, (Ptr)state->pixels, (SInt32)row) != noErr) {
		free(state->pixels);
		UseResFile(state->old_file);
		return false;
	}
	SetGWorld(state->world, NULL);
	state->face = choose_font(qd, state->port);
	state->flags = iigs_read(state->port + PORT_FONT_FLAGS, 2);
	return true;
}

static void end(struct text_state *state)
{
	SetGWorld(state->old_port, state->old_device);
	DisposeGWorld(state->world);
	free(state->pixels);
	UseResFile(state->old_file);
}

struct glyph {
	int width;        /* what the pen moves, before the extra widths */
	int left, right;  /* of the image, from the origin */
};

static struct glyph glyph_of(const struct iigs_qd *qd, const struct text_state *state, uint8_t character)
{
	const uint8_t *font = (const uint8_t *)*qd->font_resource;
	int first = (int)be16(font + 2), last = (int)be16(font + 4);
	int index = character - first;
	uint32_t length = (uint32_t)GetHandleSize(qd->font_resource);
	uint32_t locations = MF_HEADER + be16(font + 24) * 2 * be16(font + 14);
	uint32_t offsets = 16 + be16(font + 16) * 2;
	struct glyph glyph = {.width = CharWidth(character)};
	if (index < 0 || index > last - first || be16(font + offsets + 2 * (uint32_t)index) == 0xffff)
		index = last - first + 1;
	if (index < 0 || offsets + 2 * (uint32_t)index + 2 > length || locations + 2 * (uint32_t)index + 4 > length)
		return glyph;
	uint32_t entry = be16(font + offsets + 2 * (uint32_t)index);
	int plain = entry == 0xffff ? 0 : (int)(entry & 0xff);
	int added = glyph.width - plain;
	int image = (int)be16(font + locations + 2 * (uint32_t)index + 2) - (int)be16(font + locations + 2 * (uint32_t)index);
	if (image > 0) {
		glyph.left = (int16_t)be16(font + 8) + (entry == 0xffff ? 0 : (int)(entry >> 8));
		glyph.right = glyph.left + image + added;
	}
	/* Font flags, bits 0 and 1 (Toolbox Reference 2, "Font flags option calls"); a dead character stays one. */
	if (plain && (state->flags & 1))
		glyph.width = (int)be16(font + 6) + added;
	else if (plain && (state->flags & 2))
		glyph.width = CharWidth('0');
	return glyph;
}

struct layout {
	int64_t advance;  /* 16.16 */
	int left, right;
};

static int rounded(int64_t fixed)
{
	return (int)((fixed + 0x8000) >> 16);
}

/* Goes over the text and, with draw, puts the characters that can touch the box into the world. */
static struct layout lay_out(struct iigs_qd *qd, const struct text_state *state, const uint8_t *text, uint32_t length,
	bool draw)
{
	int64_t extra = (int32_t)iigs_read(state->port + PORT_CHAR_EXTRA, 4);
	int64_t space = (int32_t)iigs_read(state->port + PORT_SPACE_EXTRA, 4);
	int pen_v = (int16_t)iigs_read(state->port + PORT_PEN, 2), pen_h = (int16_t)iigs_read(state->port + PORT_PEN + 2, 2);
	struct glyph glyphs[256];
	bool known[256] = {false};
	struct layout layout = {0};
	for (uint32_t i = 0; i < length; ++i) {
		uint8_t character = text[i];
		if (!known[character]) {
			glyphs[character] = glyph_of(qd, state, character);
			known[character] = true;
		}
		const struct glyph *glyph = &glyphs[character];
		int origin = rounded(layout.advance);
		if (origin + glyph->left < layout.left)
			layout.left = origin + glyph->left;
		if (origin + glyph->right > layout.right)
			layout.right = origin + glyph->right;
		int at = pen_h + origin;
		/* An italic image can lean out of the image's width by half the height of the font. */
		if (draw && at + glyph->left - 128 < state->box.right && at + glyph->right + 128 > state->box.left) {
			MoveTo((short)at, (short)pen_v);
			DrawChar(character);
		}
		layout.advance += (int64_t)glyph->width * 65536;
		if (glyph->width)
			layout.advance += extra;
		if (character == ' ')
			layout.advance += space;
	}
	if (rounded(layout.advance) > layout.right)
		layout.right = rounded(layout.advance);
	return layout;
}

/* The pattern that gives each pixel its color: a pixel value, or with bit 2 of the font flags a word of them, which lies on the words of
 * the image (Toolbox Reference 2, "Font flags option calls"). A word is in memory with its low byte first.
 */
static void color_pattern(struct iigs_draw *draw, unsigned flags, uint32_t color, uint32_t other, bool dim)
{
	unsigned bits = draw->world->bits, mask = (1u << bits) - 1, per_word = 16 / bits;
	uint32_t in_order = (color & 0xff) << 8 | color >> 8, other_order = (other & 0xff) << 8 | other >> 8;
	uint8_t bytes[IIGS_PATTERN_BYTES] = {0};
	for (unsigned x = 0; x < 8; ++x) {
		unsigned place = (x - (unsigned)draw->world->loc.bounds.left) & (per_word - 1);
		unsigned value = flags & 4 ? in_order >> (16 - bits - place * bits) & mask : color & mask;
		unsigned alternate = flags & 4 ? other_order >> (16 - bits - place * bits) & mask : other & mask;
		for (unsigned y = 0; y < 8; ++y) {
			/* Keep the two adjacent 640-mode pixels of a color together. */
			unsigned pixel = dim && ((x / (bits == 2 ? 2 : 1) + y) & 1) ? alternate : value;
			bytes[y * bits + x * bits / 8] |= (uint8_t)(pixel << (8 - bits - (x * bits & 7)));
		}
	}
	iigs_set_pattern(draw->world->fill, bytes, bits, false);
	PenPixPat(draw->world->fill);
}

static void paint_text(struct iigs_draw *draw, const struct text_state *state, const Rect *box, RgnHandle letters, bool dim)
{
	uint32_t mode = iigs_read(state->port + PORT_TEXT_MODE, 2);
	uint32_t fore = iigs_read(state->port + PORT_FORE, 2), back = iigs_read(state->port + PORT_BACK, 2);
	RgnHandle ground = draw->qd->scratch[2];
	RectRgn(ground, box);
	DiffRgn(ground, letters, ground);
	bool inverse = (mode & 0x8000u) != 0;
	short pen = (short)(patCopy + (mode & 3u));
	if (mode & 4) {
		/* Only the foreground is painted; the inverse modes change the two before that. */
		PenMode(pen);
		color_pattern(draw, state->flags, fore, back, dim);
		PaintRgn(inverse ? ground : letters);
		return;
	}
	RectRgn(draw->qd->drawn, box);
	PenMode((short)(pen + (inverse ? 4 : 0)));
	color_pattern(draw, state->flags, fore, back, dim);
	PaintRgn(letters);
	color_pattern(draw, state->flags, back, back, false);
	PaintRgn(ground);
}

static const Rect one_pixel = {0, 0, 1, 1};

uint16_t iigs_text_draw_shaded(struct iigs_qd *qd, const uint8_t *text, uint32_t length, const Rect *clip, bool dim)
{
	struct iigs_draw draw;
	struct text_state state;
	uint16_t error;
	if (!begin(qd, &state, &one_pixel))
		return 0;
	struct layout layout = lay_out(qd, &state, text, length, false);
	FontInfo info;
	GetFontInfo(&info);
	end(&state);
	int pen_v = (int16_t)iigs_read(state.port + PORT_PEN, 2), pen_h = (int16_t)iigs_read(state.port + PORT_PEN + 2, 2);
	if (iigs_draw_begin(qd, &draw, &error)) {
		/* GUESS: the pen mask does not count for text; the manual describes it for shapes and lines only. */
		draw.masked = false;
		if (clip) {
			RectRgn(qd->scratch[0], clip);
			SectRgn(qd->clip, qd->scratch[0], qd->clip);
			SetClip(qd->clip);
		}
		Rect limits = (**qd->clip).rgnBBox;
		SectRect(&limits, &draw.world->loc.bounds, &limits);
		int left = pen_h + layout.left, right = pen_h + layout.right;
		int top = pen_v - info.ascent, bottom = pen_v + info.descent;
		left = left < limits.left ? limits.left : left;
		right = right > limits.right ? limits.right : right;
		top = top < limits.top ? limits.top : top;
		bottom = bottom > limits.bottom ? limits.bottom : bottom;
		if (left < right && top < bottom) {
			Rect box = {(short)top, (short)left, (short)bottom, (short)right};
			if (begin(qd, &state, &box)) {
				lay_out(qd, &state, text, length, true);
				BitMap map = {(Ptr)state.pixels, (short)((box.right - box.left + 15) / 16 * 2), box};
				/* The row is padded; only the bits inside the bounds count. */
				BitMapToRegion(qd->scratch[1], &map);
				end(&state);
				paint_text(&draw, &state, &box, qd->scratch[1], dim);
			}
		}
		/* PaintRgn does not move the pen, so the end of the call would put the old place back. */
		MoveTo((short)(pen_h + rounded(layout.advance)), (short)pen_v);
		iigs_draw_end(&draw);
		return 0;
	}
	if (!error)
		iigs_put_point(qd->memory, qd->port + PORT_PEN, (Point){(short)pen_v, (short)(pen_h + rounded(layout.advance))});
	return error;
}

uint16_t iigs_text_draw_clipped(struct iigs_qd *qd, const uint8_t *text, uint32_t length, const Rect *clip)
{
	return iigs_text_draw_shaded(qd, text, length, clip, false);
}

uint16_t iigs_text_draw(struct iigs_qd *qd, const uint8_t *text, uint32_t length)
{
	return iigs_text_draw_clipped(qd, text, length, NULL);
}

bool iigs_text_metrics(struct iigs_qd *qd, uint16_t widths[256], uint16_t *ascent, uint16_t *descent)
{
	struct text_state state;
	if (!begin(qd, &state, &one_pixel))
		return false;
	for (unsigned i = 0; i < 256; ++i) {
		int width = glyph_of(qd, &state, (uint8_t)i).width;
		widths[i] = width > 0 ? (uint16_t)width : 1;
	}
	FontInfo info;
	GetFontInfo(&info);
	*ascent = info.ascent > 0 ? (uint16_t)info.ascent : 1;
	int below = info.descent + info.leading;
	*descent = below > 0 ? (uint16_t)below : 0;
	end(&state);
	return true;
}

uint16_t iigs_text_width(struct iigs_qd *qd, const uint8_t *text, uint32_t length, int16_t *width)
{
	struct text_state state;
	*width = 0;
	if (!begin(qd, &state, &one_pixel))
		return 0;
	*width = (int16_t)rounded(lay_out(qd, &state, text, length, false).advance);
	end(&state);
	return 0;
}

uint16_t iigs_text_bounds(struct iigs_qd *qd, const uint8_t *text, uint32_t length, Rect *bounds)
{
	struct text_state state;
	*bounds = (Rect){0, 0, 0, 0};
	if (!begin(qd, &state, &one_pixel))
		return 0;
	struct layout layout = lay_out(qd, &state, text, length, false);
	FontInfo info;
	GetFontInfo(&info);
	end(&state);
	int pen_v = (int16_t)iigs_read(state.port + PORT_PEN, 2), pen_h = (int16_t)iigs_read(state.port + PORT_PEN + 2, 2);
	*bounds = (Rect){(short)(pen_v - info.ascent), (short)(pen_h + layout.left), (short)(pen_v + info.descent),
		(short)(pen_h + layout.right)};
	return 0;
}

uint16_t iigs_text_info(struct iigs_qd *qd, int16_t values[4])
{
	struct text_state state;
	memset(values, 0, 4 * sizeof(*values));
	if (!begin(qd, &state, &one_pixel))
		return 0;
	FontInfo info;
	GetFontInfo(&info);
	end(&state);
	values[0] = info.ascent;
	values[1] = info.descent;
	values[2] = info.widMax;
	values[3] = info.leading;
	return 0;
}

/* fbrExtent: how far a character, with its background, reaches to either side of the pen at most */
static uint16_t extent_of(int widest, int kern, unsigned width)
{
	int extent = (int)width + kern > widest ? (int)width + kern : widest;
	return (uint16_t)(-kern > extent ? -kern : extent);
}

/* A handle with the 'FOND' of the system font (Inside Macintosh: Text, "The Font Family Resource"): its one font has 12 points, the size
 * that the managers ask for.
 */
static Handle system_family(void)
{
	enum { POINTS = 12, FIRST = 2, WIDEST = 6, ASCENT = 18, DESCENT = 20, METRICS = 8, FONTS = 52, FAMILY_SIZE = 60 };
	Handle family = NewHandleClear(FAMILY_SIZE);
	if (!family)
		return NULL;
	uint8_t *bytes = (uint8_t *)*family;
	/* ascent, descent, leading and the greatest width, in 4096ths of the size */
	const uint8_t from[] = {ASCENT, DESCENT, 0, WIDEST};
	bytes[0] = 0x40; /* the font has no widths of its own in the family */
	memcpy(bytes + 4, iigs_system_nfnt + FIRST, 4);
	for (unsigned i = 0; i < 4; ++i) {
		unsigned value = from[i] ? be16(iigs_system_nfnt + from[i]) * 4096u / POINTS : 0;
		bytes[METRICS + 2 * i] = (uint8_t)(value >> 8);
		bytes[METRICS + 2 * i + 1] = (uint8_t)value;
	}
	bytes[FONTS + 3] = POINTS;
	bytes[FONTS + 7] = POINTS; /* the ID of the 'NFNT' */
	return family;
}

bool iigs_system_font_install(void)
{
	Handle font, family = system_family();
	if (!family || PtrToHand(iigs_system_nfnt, &font, sizeof(iigs_system_nfnt)) != noErr || new_resource_file() == -1)
		return false;
	AddResource(font, 'NFNT', 12, "\p");
	if (ResError() == noErr)
		AddResource(family, 'FOND', 0, "\p");
	return ResError() == noErr;
}

short iigs_system_width(const uint8_t *string)
{
	CGrafPtr old, port = CreateNewPort();
	if (!port)
		return 0;
	GetPort(&old);
	SetPort(port);
	/* A new port has the system font. */
	const short width = StringWidth(string);
	SetPort(old);
	DisposePort(port);
	return width;
}

/* The system font in guest memory. Apple's font is not available, so the widths differ a little.
 * GUESS: those of letters, digits and spaces are as close to the widths of whole words in a picture of an Apple IIgs screen as Darling's own
 * letters allow.
 * Its descent is less than 2 (Toolbox Reference 1, chapter 13, underlined menu items). GUESS: 7 lines above the base line and 1 below, so
 * that it is as high as its size says.
 */
uint16_t iigs_system_font(struct iigs_qd *qd, uint32_t *handle)
{
	const uint32_t size = sizeof(iigs_system_nfnt);
	uint32_t address, block;
	uint16_t error = iigs_mm_allocate(qd->mm, size + IIGS_HEADER, qd->owner, 0, 0, handle);
	if (!error && iigs_guest_block(qd, *handle, &address, &block)) {
		uint8_t *bytes = qd->memory->ram + address;
		memcpy(bytes + IIGS_HEADER, iigs_system_nfnt, size);
		static const uint16_t head[IIGS_HEADER / 2] = {IIGS_HEADER / 2, IIGS_SYSTEM_FAMILY, 0, IIGS_SYSTEM_SIZE, 0x0101, 0};
		for (unsigned i = 0; i < IIGS_HEADER / 2; ++i)
			iigs_write(bytes + 2 * i, 2, head[i]);
		iigs_write(bytes + 10, 2, extent_of((int16_t)be16(iigs_system_nfnt + 6), (int16_t)be16(iigs_system_nfnt + 8), be16(iigs_system_nfnt + 12)));
		swap_font(bytes + IIGS_HEADER, size, true);
	}
	return error;
}

void iigs_system_font_dispose(struct iigs_qd *qd)
{
	struct iigs_mm_block block;
	/* The program may have disposed of it, and the handle may be another block's now. */
	if (iigs_mm_info(qd->mm, qd->rom_font, &block) && block.size == sizeof(iigs_system_nfnt) + IIGS_HEADER)
		iigs_mm_dispose(qd->mm, qd->rom_font);
	qd->rom_font = 0;
}

/* The images of the characters of one of Darling's fonts, next to each other in one map */
struct strike {
	uint8_t *bits;
	uint32_t row, used;                     /* bytes of a row, pixels taken */
	int ascent, descent, leading, widest, kern, rect;
	uint16_t at[258];
	uint8_t width[257], left[257];
};

enum { FIRST = 0x20, LAST = 0xff, COUNT = LAST - FIRST + 1 };

static bool draw_strike(struct strike *strike, short family, short size)
{
	/* Each character is drawn alone, with room on both sides for what sticks out of its width. */
	int room = size * 2 + 8, height;
	Rect box = {0, 0, 1, 1};
	CGrafPtr old_port;
	GDHandle old_device;
	GWorldPtr world = NULL;
	FontInfo info;
	bool done = false;
	short lefts[COUNT + 1], rights[COUNT + 1];
	uint8_t *all = NULL;
	GetGWorld(&old_port, &old_device);
	if (NewGWorld(&world, 1, &box, NULL, NULL, 0) != noErr)
		return false;
	SetGWorld(world, NULL);
	TextFont(family);
	TextSize(size);
	TextFace(normal);
	TextMode(srcOr);
	GetFontInfo(&info);
	strike->ascent = info.ascent;
	strike->descent = info.descent;
	strike->leading = info.leading;
	height = info.ascent + info.descent;
	SetGWorld(old_port, old_device);
	DisposeGWorld(world);
	world = NULL;
	uint32_t row = (uint32_t)((3 * room + 31) / 32 * 4);
	if (height <= 0 || height > 1024 || !(all = calloc(COUNT + 1, row * (uint32_t)height)))
		return false;
	strike->widest = strike->kern = strike->rect = 0;
	uint32_t total = 0;
	for (int i = 0; i <= COUNT; ++i) {
		uint8_t *map = all + (uint32_t)i * row * (uint32_t)height;
		SetRect(&box, (short)-room, (short)-info.ascent, (short)(2 * room), info.descent);
		if (NewGWorldFromPtr(&world, 1, &box, NULL, NULL, 0, (Ptr)map, (SInt32)row) != noErr)
			goto out;
		SetGWorld(world, NULL);
		TextFont(family);
		TextSize(size);
		TextMode(srcOr);
		int width = i < COUNT ? CharWidth((CharParameter)(FIRST + i)) : size / 2 + 1;
		if (i < COUNT) {
			MoveTo(0, 0);
			DrawChar((CharParameter)(FIRST + i));
		} else {
			Rect frame = {(short)(-info.ascent * 3 / 4), 0, 0, (short)(width > 2 ? width - 1 : 1)};
			FrameRect(&frame);
		}
		SetGWorld(old_port, old_device);
		DisposeGWorld(world);
		int left = 3 * room, right = 0;
		for (int x = 0; x < 3 * room; ++x)
			for (int y = 0; y < height; ++y)
				if (map[(uint32_t)y * row + (uint32_t)x / 8] >> (7 - x % 8) & 1) {
					left = x < left ? x : left;
					right = x + 1;
				}
		if (right <= left)
			left = right = room;
		width = width < 0 ? 0 : width > 254 ? 254 : width;
		strike->width[i] = (uint8_t)width;
		lefts[i] = (short)left;
		rights[i] = (short)right;
		strike->widest = width > strike->widest ? width : strike->widest;
		strike->kern = left - room < strike->kern ? left - room : strike->kern;
		total += (uint32_t)(right - left);
	}
	if (total > 0xfff0)
		goto out;
	strike->row = (total + 15) / 16 * 2;
	if (!(strike->bits = calloc((size_t)height, strike->row)))
		goto out;
	for (int i = 0; i <= COUNT; ++i) {
		const uint8_t *map = all + (uint32_t)i * row * (uint32_t)height;
		strike->at[i] = (uint16_t)strike->used;
		strike->left[i] = (uint8_t)(rights[i] > lefts[i] ? lefts[i] - room - strike->kern : 0);
		int extent = strike->left[i] + rights[i] - lefts[i];
		strike->rect = extent > strike->rect ? extent : strike->rect;
		for (int x = lefts[i]; x < rights[i]; ++x, ++strike->used)
			for (int y = 0; y < height; ++y)
				if (map[(uint32_t)y * row + (uint32_t)x / 8] >> (7 - x % 8) & 1)
					strike->bits[(uint32_t)y * strike->row + strike->used / 8] |= (uint8_t)(0x80 >> strike->used % 8);
	}
	strike->at[COUNT + 1] = (uint16_t)strike->used;
	done = true;
out:
	free(all);
	return done;
}

/* A font of Darling's in the form that programs of the guest read: header, words, strike, places of the images, offsets and widths */
uint16_t iigs_make_font(struct iigs_qd *qd, uint16_t family, uint8_t size, uint16_t owner, uint32_t *handle)
{
	struct strike strike = {0};
	uint32_t address, block;
	if (!draw_strike(&strike, (short)family, size)) {
		free(strike.bits);
		return 0x1b0c;
	}
	uint32_t height = (uint32_t)(strike.ascent + strike.descent), bits = strike.row * height, tables = 2 * (COUNT + 2);
	uint32_t length = IIGS_HEADER + MF_HEADER + bits + 2 * tables;
	uint16_t error = iigs_mm_allocate(qd->mm, length, owner, 0, 0, handle);
	if (!error && iigs_guest_block(qd, *handle, &address, &block)) {
		uint8_t *bytes = qd->memory->ram + address;
		const uint16_t head[(IIGS_HEADER + MF_HEADER) / 2] = {IIGS_HEADER / 2, family, 0, size, 0x0101, extent_of(strike.widest, strike.kern, (unsigned)strike.rect),
			0x9000, FIRST, LAST, (uint16_t)strike.widest, (uint16_t)strike.kern, (uint16_t)-strike.descent, (uint16_t)strike.rect,
			(uint16_t)height, (uint16_t)((MF_HEADER - 16 + bits + tables) / 2), (uint16_t)strike.ascent, (uint16_t)strike.descent,
			(uint16_t)strike.leading, (uint16_t)(strike.row / 2)};
		for (unsigned i = 0; i < sizeof(head) / sizeof(*head); ++i)
			iigs_write(bytes + 2 * i, 2, head[i]);
		memcpy(bytes + IIGS_HEADER + MF_HEADER, strike.bits, bits);
		uint8_t *place = bytes + IIGS_HEADER + MF_HEADER + bits, *widths = place + tables;
		for (unsigned i = 0; i < COUNT + 2; ++i) {
			iigs_write(place + 2 * i, 2, strike.at[i]);
			iigs_write(widths + 2 * i, 2, i <= COUNT ? (uint32_t)strike.left[i] << 8 | strike.width[i] : 0xffff);
		}
	}
	free(strike.bits);
	return error;
}

void iigs_text_close(struct iigs_qd *qd)
{
	if (qd->resource_file != -1)
		CloseResFile(qd->resource_file);
	qd->resource_file = -1;
	qd->font_resource = NULL;
	qd->font_check = 0;
}
