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

// The text layout calls of QuickDraw (32-bit only): justified drawing and measuring (DrawJustified, MeasureJustified,
// PixelToChar, CharToPixel, VisibleLength), truncation (TruncText, TruncString) and line breaking (StyledLineBreak). They
// measure with TextWidth and draw with DrawText, in the font, size and style of the current port, so a port's measuring and
// text procedures see every call. The text is Mac OS Roman, one byte per character, drawn left to right.
// Reference: Inside Macintosh: Text, chapter 3 (QuickDraw Text: "The slop Parameter", DrawJustified, MeasureJustified,
// VisibleLength, PixelToChar, CharToPixel) and chapter 5 (Text Utilities: TruncString, TruncText, StyledLineBreak, "Finding Line
// Breaks"). The scaling factors (numer and denom) are not applied, as DrawText does not apply them.
#ifndef __LP64__

#include <QD/QD.h>
#include <CarbonCore/TextUtils.h>
#include <string.h>

enum { kEllipsis = 0xC9 };   // the truncation indicator of the Roman script system, Mac OS Roman's ellipsis

static bool isWhite(unsigned char c)
{
	return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

// The width of len bytes of text from start, in the current port
static long width(const unsigned char* text, long start, long len)
{
	if (len <= 0)
		return 0;
	if (start > 0x7FFF || len > 0x7FFF)
		return TextWidth(text + start, 0, (short) (len > 0x7FFF ? 0x7FFF : len));
	return TextWidth(text, (short) start, (short) len);
}

#pragma mark Justification

// How the slop is spread over the text: the Roman script system widens or narrows the spaces; text without spaces has the
// slop spread between its characters (GUESS: Inside Macintosh says that the slop is distributed as the script system wants,
// and for Roman text over the spaces).
struct Slop
{
	long units;     // the places that take a share: spaces, or the gaps between characters
	bool bySpace;
	Fixed slop;
};

static struct Slop slopOf(const unsigned char* text, long len, Fixed slop)
{
	struct Slop s = { 0, true, slop };

	for (long i = 0; i < len; i++)
		if (text[i] == ' ')
			s.units++;
	if (s.units == 0)
	{
		s.bySpace = false;
		s.units = len > 1 ? len - 1 : 0;
	}
	return s;
}

// The shares of the slop that lie before byte offset, in Fixed
static Fixed slopBefore(const struct Slop* s, const unsigned char* text, long offset)
{
	long n = 0;

	if (s->units == 0 || s->slop == 0)
		return 0;
	if (s->bySpace)
	{
		for (long i = 0; i < offset; i++)
			if (text[i] == ' ')
				n++;
	}
	else
		n = offset < s->units ? offset : s->units;
	return (Fixed) ((long long) s->slop * n / s->units);
}

// The position (Fixed) of byte offset in justified text
static Fixed positionOf(const unsigned char* text, const struct Slop* s, long offset)
{
	return (Fixed) (width(text, 0, offset) << 16) + slopBefore(s, text, offset);
}

static short roundFixed(Fixed f)
{
	return (short) ((f + 0x8000) >> 16);
}

void DrawJustified(Ptr textPtr, long textLength, Fixed slop, JustStyleCode styleRunPosition, Point numer, Point denom)
{
	(void) styleRunPosition;
	(void) numer;
	(void) denom;
	if (!textPtr || textLength <= 0)
		return;

	const unsigned char* text = (const unsigned char*) textPtr;
	struct Slop s = slopOf(text, textLength, slop);
	Point start;

	if (slop == 0 || s.units == 0)
	{
		DrawText(text, 0, (short) (textLength > 0x7FFF ? 0x7FFF : textLength));
		return;
	}
	GetPen(&start);
	// Each piece that ends at a place taking a share of the slop is drawn where the slop before it puts it
	for (long from = 0; from < textLength;)
	{
		long to = from + 1;

		if (s.bySpace)
			while (to < textLength && text[to - 1] != ' ')
				to++;
		MoveTo((short) (start.h + roundFixed(positionOf(text, &s, from))), start.v);
		DrawText(text, (short) from, (short) (to - from));
		from = to;
	}
	MoveTo((short) (start.h + roundFixed(positionOf(text, &s, textLength))), start.v);
}

void MeasureJustified(Ptr textPtr, long textLength, Fixed slop, Ptr charLocs, JustStyleCode styleRunPosition, Point numer,
	Point denom)
{
	(void) styleRunPosition;
	(void) numer;
	(void) denom;
	if (!textPtr || !charLocs || textLength < 0)
		return;

	const unsigned char* text = (const unsigned char*) textPtr;
	struct Slop s = slopOf(text, textLength, slop);
	short* locs = (short*) charLocs;

	// One entry for each byte offset, and one for the end
	for (long i = 0; i <= textLength; i++)
		locs[i] = roundFixed(positionOf(text, &s, i));
}

long VisibleLength(Ptr textPtr, long textLength)
{
	const unsigned char* text = (const unsigned char*) textPtr;

	if (!text || textLength <= 0)
		return 0;
	while (textLength > 0 && isWhite(text[textLength - 1]))
		textLength--;
	return textLength;
}

short CharToPixel(Ptr textBuf, long textLength, Fixed slop, long offset, short direction, JustStyleCode styleRunPosition,
	Point numer, Point denom)
{
	(void) direction;
	(void) styleRunPosition;
	(void) numer;
	(void) denom;
	if (!textBuf || textLength <= 0)
		return 0;
	if (offset < 0)
		offset = 0;
	if (offset > textLength)
		offset = textLength;

	const unsigned char* text = (const unsigned char*) textBuf;
	struct Slop s = slopOf(text, textLength, slop);

	return roundFixed(positionOf(text, &s, offset));
}

short PixelToChar(Ptr textBuf, long textLength, Fixed slop, Fixed pixelWidth, Boolean* leadingEdge, Fixed* widthRemaining,
	JustStyleCode styleRunPosition, Point numer, Point denom)
{
	(void) styleRunPosition;
	(void) numer;
	(void) denom;

	const unsigned char* text = (const unsigned char*) textBuf;
	Boolean leading = false;
	Fixed remaining = -1;
	long result = 0;

	if (!text || textLength <= 0)
	{
		// No glyphs: the point is past the end of nothing
		leading = pixelWidth >= 0;
		remaining = pixelWidth > 0 ? pixelWidth : -1;
	}
	else if (pixelWidth < 0)
		leading = false;   // before the first glyph: its offset, on the trailing side
	else
	{
		struct Slop s = slopOf(text, textLength, slop);
		Fixed total = positionOf(text, &s, textLength);

		if (pixelWidth >= total)
		{
			// After the last glyph: the offset after it, and how far beyond the text the point is
			result = textLength;
			leading = true;
			remaining = pixelWidth - total;
		}
		else
		{
			// The glyph under the point: the last offset whose position is not beyond the point (positions grow with
			// the offset, so a binary search finds it)
			long low = 0, high = textLength;

			while (high - low > 1)
			{
				long mid = (low + high) / 2;

				if (positionOf(text, &s, mid) <= pixelWidth)
					low = mid;
				else
					high = mid;
			}

			Fixed left = positionOf(text, &s, low), right = positionOf(text, &s, low + 1);

			// The left half of a glyph of left-to-right text is its leading edge
			if (pixelWidth - left < right - pixelWidth)
			{
				result = low;
				leading = true;
			}
			else
			{
				result = low + 1;
				leading = false;
			}
		}
	}
	if (leadingEdge)
		*leadingEdge = leading;
	if (widthRemaining)
		*widthRemaining = remaining;
	return (short) result;
}

#pragma mark The older names

// The calls of the Script Manager that the ones above replace (Inside Macintosh: Text, chapter 3), for unscaled text in one style
// run: the slop and the pixel positions are whole pixels.

short Pixel2Char(Ptr textBuf, short textLen, short slop, short pixelWidth, Boolean* leftSide)
{
	Point one = { 1, 1 };

	return PixelToChar(textBuf, textLen, (Fixed) ((long) slop << 16), (Fixed) ((long) pixelWidth << 16), leftSide, NULL,
		onlyStyleRun, one, one);
}

short Char2Pixel(Ptr textBuf, short textLen, short slop, short offset, SInt8 direction)
{
	Point one = { 1, 1 };

	return CharToPixel(textBuf, textLen, (Fixed) ((long) slop << 16), offset, direction, onlyStyleRun, one, one);
}

void DrawJust(Ptr textPtr, short textLength, short slop)
{
	Point one = { 1, 1 };

	DrawJustified(textPtr, textLength, (Fixed) ((long) slop << 16), onlyStyleRun, one, one);
}

void MeasureJust(Ptr textPtr, short textLength, short slop, Ptr charLocs)
{
	Point one = { 1, 1 };

	MeasureJustified(textPtr, textLength, (Fixed) ((long) slop << 16), charLocs, onlyStyleRun, one, one);
}

// The offsets of the range to highlight: one pair for text drawn left to right, the other two empty
void HiliteText(Ptr textPtr, short textLength, short firstOffset, short secondOffset, OffsetTable offsets)
{
	(void) textPtr;
	if (!offsets)
		return;

	short first = firstOffset < secondOffset ? firstOffset : secondOffset;
	short second = firstOffset < secondOffset ? secondOffset : firstOffset;

	if (first < 0)
		first = 0;
	if (second > textLength)
		second = textLength;
	memset(offsets, 0, sizeof(OffsetTable));
	offsets[0].offFirst = first;
	offsets[0].offSecond = second < first ? first : second;
}

// The share of the justification slop of a line that this style run takes: the runs' values are added and each run takes its
// value's part of the slop. For Roman text the value is the width of the run's spaces, without those that end the line.
// GUESS: a run without spaces takes the width of one space per gap between its characters, as this file spreads the
// slop of such text.
Fixed PortionLine(Ptr textPtr, long textLen, JustStyleCode styleRunPosition, Point numer, Point denom)
{
	(void) numer;
	(void) denom;
	if (!textPtr || textLen <= 0)
		return 0;

	const unsigned char* text = (const unsigned char*) textPtr;
	unsigned char space = ' ';

	if (styleRunPosition == onlyStyleRun || styleRunPosition == rightStyleRun)
		textLen = VisibleLength(textPtr, textLen);

	struct Slop s = slopOf(text, textLen, 0);

	return (Fixed) ((long long) s.units * TextWidth(&space, 0, 1) << 16);
}

#pragma mark Truncation

// The text that fits width with the ellipsis: kept bytes from the start and from the end, the ellipsis between them
static long truncatedWidth(const unsigned char* text, long len, long keep, bool middle)
{
	unsigned char ellipsis = kEllipsis;
	long head = middle ? (keep + 1) / 2 : keep, tail = keep - head;

	return width(text, 0, head) + TextWidth(&ellipsis, 0, 1) + width(text, len - tail, tail);
}

static short truncateText(short maxWidth, unsigned char* text, long* length, TruncCode truncWhere)
{
	long len = *length;
	bool middle = (truncWhere & truncMiddle) != 0;

	if (len <= 0 || width(text, 0, len) <= maxWidth)
		return smNotTruncated;

	// The most bytes that fit with the ellipsis (the width grows with the bytes kept)
	long low = -1, high = len - 1;

	while (low < high)
	{
		long mid = (low + high + 1) / 2;

		if (truncatedWidth(text, len, mid, middle) <= maxWidth)
			low = mid;
		else
			high = mid - 1;
	}
	if (low < 0)
		return smTruncErr;   // not even the ellipsis fits

	long head = middle ? (low + 1) / 2 : low, tail = low - head;

	// A truncation at the end does not leave white space before the ellipsis
	if (!middle)
		while (head > 0 && isWhite(text[head - 1]))
			head--;
	memmove(text + head + 1, text + len - tail, (size_t) tail);
	text[head] = kEllipsis;
	*length = head + 1 + tail;
	return smTruncated;
}

short TruncText(short width, Ptr textPtr, short* length, TruncCode truncWhere)
{
	if (!textPtr || !length)
		return smTruncErr;

	long len = *length;
	short result = truncateText(width, (unsigned char*) textPtr, &len, truncWhere);

	*length = (short) len;
	return result;
}

short TruncString(short width, Str255 theString, TruncCode truncWhere)
{
	if (!theString)
		return smTruncErr;

	long len = theString[0];
	short result = truncateText(width, theString + 1, &len, truncWhere);

	theString[0] = (unsigned char) len;
	return result;
}

#pragma mark Line breaks

// Where a line may break: after white space that ends a word (the white space stays with the line it ends, Inside Macintosh:
// Text, "Finding Line Breaks"), or after a carriage return, which ends its line wherever it is (GUESS)
static bool breakAfter(const unsigned char* text, long textLen, long offset)
{
	if (offset <= 0)
		return false;
	if (offset >= textLen)
		return true;
	return isWhite(text[offset - 1]) && !isWhite(text[offset]);
}

StyledLineBreakCode StyledLineBreak(Ptr textPtr, long textLen, long textStart, long textEnd, long flags, Fixed* textWidth,
	long* textOffset)
{
	(void) flags;
	if (!textPtr || !textWidth || !textOffset || textStart < 0 || textEnd > textLen || textStart > textEnd)
		return smBreakOverflow;

	const unsigned char* text = (const unsigned char*) textPtr;
	bool firstRun = *textOffset != 0;
	long available = *textWidth >> 16;   // only the integer part of the width is used
	bool lastRun = textEnd == textLen;

	// A carriage return in the run ends the line after it
	for (long i = textStart; i < textEnd; i++)
		if (text[i] == '\r')
		{
			long w = width(text, textStart, i + 1 - textStart);

			if (w <= available)
			{
				*textWidth -= (Fixed) (w << 16);
				*textOffset = i + 1;
				return smBreakWord;
			}
			break;
		}

	// The run fits (the trailing white space of the last run counts as stripped)
	long visibleEnd = lastRun ? textStart + VisibleLength((Ptr) (text + textStart), textEnd - textStart) : textEnd;
	long runWidth = width(text, textStart, textEnd - textStart);

	if (width(text, textStart, visibleEnd - textStart) <= available)
	{
		*textWidth -= (Fixed) (runWidth << 16);
		*textOffset = textEnd;
		return smBreakOverflow;
	}

	// The longest part of the run that fits
	long low = textStart, high = textEnd;

	while (low < high)
	{
		long mid = (low + high + 1) / 2;

		if (width(text, textStart, mid - textStart) <= available)
			low = mid;
		else
			high = mid - 1;
	}

	// White space after the part that fits stays on the line too
	long fit = low;

	while (fit < textEnd && isWhite(text[fit]) && text[fit] != '\r')
		fit++;

	// The last word boundary at or before it; word boundaries may lie in earlier style runs of the script run
	for (long b = fit; b > 0; b--)
		if (breakAfter(text, textLen, b))
		{
			*textOffset = b;
			return smBreakWord;
		}

	// One word is wider than the line: in the first style run of the line it is broken between characters (at least one
	// character goes on the line); a word that starts in a later run goes to the next line
	if (firstRun || textStart == 0)
	{
		*textOffset = low > textStart ? low : textStart + (textEnd > textStart ? 1 : 0);
		return smBreakChar;
	}
	*textOffset = 0;
	return smBreakWord;
}

#endif /* !__LP64__ */
