/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// Bitmap fonts of the Font Manager (32-bit only): the 'FONT' and 'NFNT' resources that the resource chain holds. When the family
// and size of a port have such a font, the text of the port is drawn and measured with it (QDText.c); otherwise the outline fonts
// of Core Text are used.
// A font resource is found in the order of Inside Macintosh: Text, "Font Manager": the 'FOND' resource of the family number, whose
// association table names the resource of a size and style; else the resource with the ID 128 * family + size ('NFNT' before 'FONT'),
// which exists for the family numbers 0 to 255. Size 0 is 12 points. Only fonts of one bit per pixel are used.
// The resource is the font record of Inside Macintosh: Text, "Font Resources" (fontType, firstChar, lastChar, widMax, kernMax,
// nDescent, fRectWidth, fRectHeight, owTLoc, ascent, descent, leading, rowWords), then the strike (the bit image of all the glyphs
// side by side, rowWords words wide and fRectHeight rows high), the location table (the strike's bit position of each glyph, one
// more for the end) and the offset and width table (high byte: offset of the image from the origin plus kernMax; low byte: advance;
// all ones: no glyph). The table entries run from firstChar to lastChar, then the missing glyph, then one end entry (which the offset and
// width table of a resource may leave out). Everything is big-endian.
#ifndef __LP64__

#include <CarbonCore/MacMemory.h>
#include <CarbonCore/Resources.h>
#include <CoreServices/FileManager.h>
#include <string.h>
#include "QDPortPrivate.h"

enum {
	kFONT = 'FONT', kNFNT = 'NFNT', kFOND = 'FOND',
	kHeaderSize = 26,           // the font record up to the strike
	kFondHeaderSize = 52,       // the font family record up to the association table
};

static inline int be16(const uint8_t *p) { return (int16_t) ((p[0] << 8) | p[1]); }

// The resource of a size and style of a family, or NULL
static Handle find_resource(short family, short size, Style face, Boolean *styled)
{
	*styled = false;
	Handle fond = GetResource(kFOND, family);
	if (fond && GetHandleSize(fond) == 0)
		LoadResource(fond);
	if (fond && *fond) {
		SInt8 state = HGetState(fond);
		HLock(fond);
		long length = GetHandleSize(fond);
		const uint8_t *d = (const uint8_t *) *fond;
		Handle exact = NULL, plain = NULL;
		if (length >= kFondHeaderSize + 2) {
			long count = (long) be16(d + kFondHeaderSize) + 1;
			for (long i = 0; i < count && kFondHeaderSize + 2 + (i + 1) * 6 <= length && !exact; i++) {
				const uint8_t *e = d + kFondHeaderSize + 2 + i * 6;
				if (be16(e) != size)
					continue;
				short id = (short) be16(e + 4);
				Handle h = GetResource(kNFNT, id);
				if (!h)
					h = GetResource(kFONT, id);
				if (!h)
					continue;
				// the entry of the requested style; the plain entry of the size serves the styles that have none
				if (be16(e + 2) == (int) (face & 0xFF))
					exact = h;
				else if (be16(e + 2) == 0 && !plain)
					plain = h;
			}
		}
		HSetState(fond, state);
		if (exact || plain) {
			*styled = exact != NULL;
			return exact ? exact : plain;
		}
	}
	if (family < 0 || family > 255)
		return NULL;
	short id = (short) (family * 128 + size);
	Handle h = GetResource(kNFNT, id);
	return h ? h : GetResource(kFONT, id);
}

OSStatus _QDBitmapFontGetContainer(short family, short size, Style face, FSSpec *spec)
{
	Boolean styled; // whether the resource has the style does not change which file holds it
	Handle resource = find_resource(family, size, face, &styled);
	if (!resource)
		return resNotFound;
	ResFileRefNum home = HomeResFile(resource);
	if (home == kResFileNotOpened)
		return resNotFound;
	FSRef ref;
	OSStatus status = FSGetForkCBInfo(home, 0, NULL, NULL, NULL, &ref, NULL);
	return status == noErr ? FSGetCatalogInfo(&ref, 0, NULL, NULL, spec, NULL) : status;
}

Boolean QDBitmapFontOpen(short family, short size, Style face, struct QDBitmapFont *f)
{
	if (size <= 0)
		size = 12;
	if (QDOutlineChosenFor(family))
		return false;
	Boolean styled;
	Handle h = find_resource(family, size, face, &styled);
	if (!h)
		return false;
	if (GetHandleSize(h) == 0)
		LoadResource(h);
	long length = GetHandleSize(h);
	if (!*h || length < kHeaderSize)
		return false;
	f->handle = h;
	f->state = HGetState(h);
	HLock(h);
	const uint8_t *d = (const uint8_t *) *h;
	f->fontType = (unsigned short) be16(d);
	f->firstChar = (short) be16(d + 2);
	f->lastChar = (short) be16(d + 4);
	f->widMax = (short) be16(d + 6);
	f->kernMax = (short) be16(d + 8);
	f->fRectHeight = (short) be16(d + 14);
	f->ascent = (short) be16(d + 18);
	f->descent = (short) be16(d + 20);
	f->leading = (short) be16(d + 22);
	f->rowWords = (short) be16(d + 24);
	long glyphs = (long) f->lastChar - f->firstChar + 1;
	long strike = (long) f->rowWords * 2 * f->fRectHeight;
	long locBytes = (glyphs + 2) * 2;   // the location table: a position for each glyph, the missing glyph and the end
	long owBytes = (glyphs + 1) * 2;    // the offset and width table: through the missing glyph (resources end it there)
	long owOffset = 16 + (long) be16(d + 16) * 2;
	if (((f->fontType >> 2) & 3) != 0 || glyphs < 1 || glyphs > 256 || f->firstChar < 0 || f->lastChar > 255 || f->rowWords < 0 ||
			f->fRectHeight < 0 || kHeaderSize + strike + locBytes > length || owOffset < kHeaderSize || owOffset + owBytes > length) {
		HSetState(h, f->state);
		return false;
	}
	f->strike = d + kHeaderSize;
	f->locTable = d + kHeaderSize + strike;
	f->owTable = d + owOffset;
	// The screen's style amounts (Inside Macintosh volume I, "The Font Manager", the font characterization table): bold, outline and
	// extend widen a character by a pixel, shadow by two, and condense narrows it by one. Shadow is the thicker outline.
	f->synth = styled ? 0 : (face & (bold | italic | underline | outline | shadow | condense | extend));
	f->extra = ((f->synth & bold) != 0) + ((f->synth & shadow) ? 2 : (f->synth & outline) != 0) + ((f->synth & extend) != 0)
			- ((f->synth & condense) != 0);
	f->widMax = (short) (f->widMax + f->extra);
	return true;
}

void QDBitmapFontClose(struct QDBitmapFont *f)
{
	HSetState(f->handle, f->state);
}

// How far an italic row is skewed: half a pixel per row from the base line (the italic factor 8, read as sixteenths)
// GUESS QD1 (../GUESS.tsv): the unit of the factor and the rounding of half pixels are our choice
static int slant(const struct QDBitmapFont *f, int row)
{
	int above = f->ascent - 1 - row;
	return above >= 0 ? above / 2 : -((1 - above) / 2);
}

// The border of outline and shadow: the table's shadow factor, 0 for neither
static int thickness(const struct QDBitmapFont *f)
{
	return (f->synth & shadow) ? 2 : (f->synth & outline) ? 1 : 0;
}

void QDBitmapFontGlyph(const struct QDBitmapFont *f, unsigned char c, struct QDBitmapGlyph *g)
{
	long index = c >= f->firstChar && c <= f->lastChar ? c - f->firstChar : -1;
	if (index >= 0 && (be16(f->owTable + index * 2) & 0xFFFF) == 0xFFFF)
		index = -1;
	if (index < 0)
		index = (long) f->lastChar - f->firstChar + 1;   // the missing glyph
	int ow = be16(f->owTable + index * 2) & 0xFFFF;
	int left = be16(f->locTable + index * 2) & 0xFFFF, right = be16(f->locTable + index * 2 + 2) & 0xFFFF;
	g->advance = ow == 0xFFFF ? 0 : ow & 0xFF;
	g->offset = ow == 0xFFFF ? 0 : (ow >> 8) + f->kernMax;
	g->strikeLeft = left;
	g->strikeWidth = right > left && right <= f->rowWords * 16 ? right - left : 0;
	g->width = g->strikeWidth;
	if (f->synth && ow != 0xFFFF) {
		g->advance = g->advance + f->extra > 0 ? g->advance + f->extra : 0;
		if (g->width > 0) {
			if (f->synth & bold)
				g->width += 1;
			if (f->synth & italic) {
				g->offset += slant(f, f->fRectHeight - 1);
				g->width += slant(f, 0) - slant(f, f->fRectHeight - 1);
			}
			if (thickness(f))
				g->width += thickness(f) + 1;
		}
	}
}

static Boolean strike_bit(const struct QDBitmapFont *f, const struct QDBitmapGlyph *g, int column, int row)
{
	if (column < 0 || column >= g->strikeWidth || row < 0 || row >= f->fRectHeight)
		return false;
	int bit = g->strikeLeft + column;
	const uint8_t *r = f->strike + ((long) row * f->rowWords + (bit >> 4)) * 2;
	return (((r[0] << 8) | r[1]) >> (15 - (bit & 15))) & 1;
}

// The glyph made bold (each bit repeated one bit to the right) and italic (the rows above the base line skewed right, those below
// left), with column 0 the left edge of the slanted image
static Boolean slanted_bit(const struct QDBitmapFont *f, const struct QDBitmapGlyph *g, int column, int row)
{
	if (row < 0 || row >= f->fRectHeight)
		return false;
	if (f->synth & italic)
		column -= slant(f, row) - slant(f, f->fRectHeight - 1);
	return strike_bit(f, g, column, row) || ((f->synth & bold) && strike_bit(f, g, column - 1, row));
}

// The same, hollow with a border for outline and shadow: the border is one pixel, thickened below and to the right for shadow
// GUESS QD2 (../GUESS.tsv): the place of the hollow glyph and its border within the character is our choice
static Boolean styled_bit(const struct QDBitmapFont *f, const struct QDBitmapGlyph *g, int column, int row)
{
	int reach = thickness(f);
	if (!reach)
		return slanted_bit(f, g, column, row);
	column -= 1;  // the border to the left of the glyph
	if (slanted_bit(f, g, column, row))
		return false;
	for (int dy = -1; dy <= reach; dy++)
		for (int dx = -1; dx <= reach; dx++)
			if (slanted_bit(f, g, column - dx, row - dy))
				return true;
	return false;
}

// row counts from the top of the font rectangle and may lie outside it: a border or an underline reaches beyond the strike
Boolean QDBitmapGlyphBit(const struct QDBitmapFont *f, const struct QDBitmapGlyph *g, int column, int row)
{
	if (styled_bit(f, g, column, row))
		return true;
	// The underline runs below the base line across the character's width, but not through the pixel on either side of a
	// descending part (Inside Macintosh volume I, "QuickDraw", the character styles)
	if ((f->synth & underline) && row == f->ascent + 1 && column + g->offset >= 0 && column + g->offset < g->advance)
		return !styled_bit(f, g, column - 1, row) && !styled_bit(f, g, column + 1, row);
	return false;
}

void QDBitmapFontRows(const struct QDBitmapFont *f, int *top, int *bottom)
{
	*top = -f->ascent - (thickness(f) ? 1 : 0);
	*bottom = f->descent + thickness(f);
	if ((f->synth & underline) && *bottom < 2)
		*bottom = 2;
}

short QDBitmapFontWidth(const struct QDBitmapFont *f, const unsigned char *text, short count)
{
	long width = 0;
	for (short i = 0; i < count; i++) {
		struct QDBitmapGlyph g;
		QDBitmapFontGlyph(f, text[i], &g);
		width += g.advance;
	}
	return (short) width;
}

#endif /* !__LP64__ */
