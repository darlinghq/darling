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

// The classic TextEdit (32-bit only): a TERec in a handle holds the rectangles, the selection and the table of
// line starts, and its text is a handle of bytes in the script of the port's font. The text is laid out and drawn with
// QuickDraw, in the port the record was made in. A record made by TEStyleNew() has runs of styles: each run has the
// font, face, size and color of its characters; the others have the text style of the record. The edit scrap that
// TECut(), TECopy() and TEPaste() use is private to TextEdit, and TEToScrap() and TEFromScrap() exchange it with the
// scrap of the Scrap Manager.
//
// Not available: calling the hooks of the record (TECustomHook() only keeps them), the
// style scraps of the Scrap Manager (the style handle is built on request by TEGetStyleHandle()), and the text services.
//
// The edit scrap of TextEdit is private to it; TEToScrap() and TEFromScrap() exchange it with the 'TEXT' flavor of
// the current scrap of the Scrap Manager, and TECopy() and TECut() do the first themselves.

#ifndef __LP64__

#include <HIToolbox/TextEdit.h>
#include <HIToolbox/Events.h>
#include <HIToolbox/Scrap.h>
#include <CarbonCore/MacErrors.h>
#include <CarbonCore/MacMemory.h>
#include <CarbonCore/MixedModeCallable.h>
#include <CarbonCore/MacRecordHeap.h>
#include "HIToolboxInternal.h"
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

// QuickDraw calls that the public QuickDraw header of this tree does not declare
void GetPort(GrafPtr* port);
void SetPort(GrafPtr port);
RgnHandle NewRgn(void);
void DisposeRgn(RgnHandle region);
void GetClip(RgnHandle region);
void SetClip(RgnHandle region);
void EraseRect(const Rect* rect);
void TextFont(short font);
void TextSize(short size);

typedef struct Run
{
	int start;
	TextStyle style;
} Run;

typedef struct LineMetrics
{
	int top;	// from the top of the text
	short height;
	short ascent;
} LineMetrics;

enum { kHookSlots = 8 };

typedef struct TEPrivate
{
	TEHandle handle;
	unsigned short changeLength;
	bool styled;
	Run* runs;				// styled records: the runs, from offset 0
	int nRuns;
	LineMetrics* lineMetrics;	// styled records: those of each line, made with the line starts
	int nLineMetrics;
	TextStyle insertStyle;	// the style of what is typed after TESetStyle() with no selection
	bool hasInsertStyle;
	Handle styleHandle;		// styled records: what TEGetStyleHandle() hands out, made again at each call
	bool autoView;
	int anchor;				// where the selection began
	UInt32 featureBits;
	void* hooks[kHookSlots];	// what TECustomHook() installed; kept, not called
} TEPrivate;

static Handle g_scrap;
static TEFindWordUPP g_findWordHook;
static TEDoTextUPP g_doTextHook;
static TERecalcUPP g_recalcHook;

#pragma mark Helpers

static TEPrivate* privateOf(TEHandle h)
{
	return (TEPrivate*) (*h)->hDispatchRec;
}

static int lengthOf(TEHandle h)
{
	return (*h)->teLength;
}

static const char* textOf(TEHandle h)
{
	return *(*h)->hText;
}

static void setTextLength(TEHandle h, int n)
{
	TEPtr t = *h;

	_RecordSetMMHandleSize(t->hText, (size_t) n);
	(*h)->teLength = (short) n;
}

// The port that the record draws into. inPort is the program's field (Inside Macintosh: Text, TextEdit, "The Edit Record"), and names a
// window by the address that the program knows it by.
static GrafPtr portOf(TEHandle h)
{
	return _HIAddressFromProgram((*h)->inPort);
}

typedef struct PortState
{
	GrafPtr port;
	short font, size;
	Style face;
	RGBColor color;
	RgnHandle clip;
} PortState;

// Makes the port of the record the current one for as long as the state is held
static void enter(TEHandle h, PortState* state)
{
	GrafPtr port = portOf(h);

	GetPort(&state->port);
	SetPort(port);
	state->font = GetPortTextFont((CGrafPtr) port);
	state->size = GetPortTextSize((CGrafPtr) port);
	state->face = GetPortTextFace((CGrafPtr) port);
	GetForeColor(&state->color);
	state->clip = NewRgn();
	GetClip(state->clip);
}

static void leave(PortState* state)
{
	TextFont(state->font);
	TextSize(state->size);
	TextFace(state->face);
	RGBForeColor(&state->color);
	SetClip(state->clip);
	DisposeRgn(state->clip);
	SetPort(state->port);
}

// The text is drawn inside the view rectangle and inside the clip region that the port had
// Test: tests/src/hitoolbox_control_port_clip.c
static void clipTo(const PortState* state, const Rect* rect)
{
	RgnHandle region = NewRgn();

	RectRgn(region, rect);
	SectRgn(region, state->clip, region);
	SetClip(region);
	DisposeRgn(region);
}

static TextStyle recordStyle(TEHandle h)
{
	TEPtr t = *h;
	TextStyle style = { t->txFont, t->txFace, t->txSize, { 0, 0, 0 } };

	return style;
}

static void applyStyle(const TextStyle* style)
{
	TextFont(style->tsFont);
	TextFace(style->tsFace);
	TextSize(style->tsSize);
	RGBForeColor(&style->tsColor);
}

// The style of the character at the offset (of the last character for the end of the text)
static TextStyle styleAt(TEHandle h, int offset)
{
	TEPrivate* p = privateOf(h);

	if (!p->styled || p->nRuns == 0)
		return recordStyle(h);
	for (int i = p->nRuns - 1; i >= 0; i--)
	{
		if (p->runs[i].start <= offset)
			return p->runs[i].style;
	}
	return p->runs[0].style;
}

// The end of the style run that has the offset
static int runEnd(TEHandle h, int offset)
{
	TEPrivate* p = privateOf(h);

	if (!p->styled)
		return lengthOf(h);
	for (int i = 0; i < p->nRuns; i++)
	{
		if (p->runs[i].start > offset)
			return p->runs[i].start;
	}
	return lengthOf(h);
}

static bool sameStyle(const TextStyle* a, const TextStyle* b)
{
	return a->tsFont == b->tsFont && a->tsFace == b->tsFace && a->tsSize == b->tsSize && a->tsColor.red == b->tsColor.red &&
		a->tsColor.green == b->tsColor.green && a->tsColor.blue == b->tsColor.blue;
}

// The width of the text between two offsets, in the styles of its runs; the port is the record's
static int widthBetween(TEHandle h, int from, int to)
{
	int width = 0;

	// An offset past the text counts as its end: a program that gives a record other text by storing hText and teLength leaves selStart
	// and selEnd as they were until it calls TESetSelect
	if (to > lengthOf(h))
		to = lengthOf(h);

	while (from < to)
	{
		int end = runEnd(h, from);
		TextStyle style = styleAt(h, from);

		if (end > to)
			end = to;
		applyStyle(&style);
		width += TextWidth(textOf(h), (short) from, (short) (end - from));
		from = end;
	}
	return width;
}

// The height and the ascent of the text of a line
static void lineMetrics(TEHandle h, int from, int to, short* height, short* ascent)
{
	int offset = from;
	short maxAscent = 0, maxDescent = 0;
	bool any = false;

	do
	{
		TextStyle style = styleAt(h, offset);
		FontInfo info;

		applyStyle(&style);
		GetFontInfo(&info);
		if (!any || info.ascent > maxAscent)
			maxAscent = info.ascent;
		if (!any || info.descent + info.leading > maxDescent)
			maxDescent = info.descent + info.leading;
		any = true;
		offset = runEnd(h, offset);
	} while (offset < to && privateOf(h)->styled);
	*ascent = maxAscent;
	*height = maxAscent + maxDescent;
}

// The line that has the offset, from 0. The end of a text that ends with a return is on a line of its own, number nLines.
static int lineOfOffset(TEHandle h, int offset)
{
	TEPtr t = *h;
	int line = 0;

	while (line + 1 < t->nLines && offset >= t->lineStarts[line + 1])
		line++;
	if (line + 1 == t->nLines && lengthOf(h) > 0 && offset >= lengthOf(h) && textOf(h)[lengthOf(h) - 1] == '\r')
		line++;
	return line;
}

// The end of a line without its terminating return
static int lineTextEnd(TEHandle h, int line)
{
	TEPtr t = *h;

	if (line >= t->nLines)
		return lengthOf(h);

	int end = t->lineStarts[line + 1];

	// (the line starts are those of the text that was laid out last: not past the end of the text the record has now)
	if (end > lengthOf(h))
		end = lengthOf(h);
	if (end > t->lineStarts[line] && textOf(h)[end - 1] == '\r')
		end--;
	return end;
}

static int lineWidth(TEHandle h, int line)
{
	return widthBetween(h, (*h)->lineStarts[line], lineTextEnd(h, line));
}

// The left of a line of text with the alignment of the record
static int lineLeft(TEHandle h, int line)
{
	TEPtr t = *h;

	// (only a centered or right-aligned line needs its width)
	if (t->just == teJustCenter)
		return t->destRect.left + (t->destRect.right - t->destRect.left - lineWidth(h, line)) / 2;
	if (t->just == teJustRight)
		return t->destRect.right - lineWidth(h, line);
	return t->destRect.left;
}

#pragma mark Layout

// The table of line starts: lines end at a return, and where the text no longer fits the width of the destination
// rectangle, after the last space (or at the character that does not fit when the line has none)
static void layoutLines(TEHandle h)
{
	TEPtr t = *h;
	int length = lengthOf(h), width = t->destRect.right - t->destRect.left;
	int capacity = 64, count = 0;
	int* starts = malloc(capacity * sizeof(int));
	PortState state;

	if (!starts)
		return;
	enter(h, &state);
	starts[count++] = 0;

	int start = 0;

	while (start < length)
	{
		int end = start, lastSpace = -1;
		bool ended = false;

		while (end < length)
		{
			char c = textOf(h)[end];

			end++;
			if (c == '\r')
			{
				ended = true;
				break;
			}
			if (t->crOnly >= 0 && widthBetween(h, start, end) > width && end - 1 > start)
			{
				if (c == ' ')
				{
					// a space is part of the line it ends, even when it does not fit
					lastSpace = end - 1;
					continue;
				}
				end = lastSpace > start ? lastSpace + 1 : end - 1;
				ended = true;
				break;
			}
			if (c == ' ')
				lastSpace = end - 1;
		}
		(void) ended;
		if (count + 1 >= capacity)
		{
			capacity *= 2;
			starts = realloc(starts, capacity * sizeof(int));
		}
		starts[count++] = end;
		start = end;
	}
	// The empty line after a return that ends the text is not counted.
	// QUIRK: not in the reference documentation. Evidence: black-box observation on macOS 10.14.4, i386 (tier 2), with and without
	// styles: a letter and a return are one line, and TEGetPoint of the end is a line below it.
	// Test: test_last_return in tests/src/carbon_te_line_heights.c
	if (count == 1 && length > 0)
		starts[count++] = length;

	// (no text, no lines: nLines is 0 and lineStarts[0] is 0)
	int lines = count - 1;

	_RecordSetMMHandleSize((Handle) h, offsetof(TERec, lineStarts) + (lines + 2) * sizeof(short));
	t = *h;
	for (int i = 0; i <= lines; i++)
		t->lineStarts[i] = (short) starts[i];
	t->lineStarts[lines + 1] = (short) length;
	t->nLines = (short) lines;
	free(starts);

	// A record with styles says -1 for the line height and the ascent (observed on Mojave 10.14.4 i386, tier 2,
	// test_style in tests/src/classic_text_edit.c): its lines are as high as their tallest text. A record without
	// styles keeps the line height and the ascent it has: TENew sets them from the font of the port, and after that
	// they are the program's to change (TextEdit Reference, the txFont, txFace and txSize fields of TERec).
	if (privateOf(h)->styled)
	{
		t->lineHeight = -1;
		t->fontAscent = -1;
	}
	leave(&state);
}

// Each line of a record with styles is as high as its tallest text (Inside Macintosh: Text, TextEdit, "The Line Height Table"). The
// port is the record's.
static void measureLines(TEHandle h)
{
	TEPrivate* p = privateOf(h);
	int lines = (*h)->nLines;

	free(p->lineMetrics);
	p->lineMetrics = NULL;
	p->nLineMetrics = 0;
	if (!p->styled || lines <= 0)
		return;

	LineMetrics* all = calloc(lines, sizeof(LineMetrics));
	int top = 0;

	if (!all)
		return;
	for (int i = 0; i < lines; i++)
	{
		all[i].top = top;
		lineMetrics(h, (*h)->lineStarts[i], (*h)->lineStarts[i + 1], &all[i].height, &all[i].ascent);
		top += all[i].height;
	}
	p->lineMetrics = all;
	p->nLineMetrics = lines;
}

// The height and the ascent of a line. The program may set one height or ascent for all lines in the record; -1 stands for those of each
// line. A line past the last one is as high as the end of the text.
static LineMetrics metricsOfLine(TEHandle h, int line)
{
	TEPrivate* p = privateOf(h);
	TEPtr t = *h;
	LineMetrics m = { 0, t->lineHeight, t->fontAscent };

	if (t->lineHeight <= 0 || t->fontAscent <= 0)
	{
		LineMetrics own;

		if (line >= 0 && line < p->nLineMetrics)
			own = p->lineMetrics[line];
		else
		{
			PortState state;

			enter(h, &state);
			lineMetrics(h, lengthOf(h), lengthOf(h), &own.height, &own.ascent);
			leave(&state);
			own.top = 0;
			if (p->nLineMetrics > 0)
			{
				const LineMetrics* last = &p->lineMetrics[p->nLineMetrics - 1];

				own.top = last->top + last->height;
			}
			own.top += (line - p->nLineMetrics) * own.height;
		}
		if (t->lineHeight <= 0)
		{
			m.top = own.top;
			m.height = own.height;
		}
		if (t->fontAscent <= 0)
			m.ascent = own.ascent;
	}
	if (t->lineHeight > 0)
		m.top = line * t->lineHeight;
	m.top += t->destRect.top;
	return m;
}

static int lineTop(TEHandle h, int line)
{
	return metricsOfLine(h, line).top;
}

static void defaultRecalc(TEPtr text, unsigned short changeLength, unsigned short* lineStart,
	unsigned short* firstChar, unsigned short* lastChar)
{
	TEHandle h = ((TEPrivate*) text->hDispatchRec)->handle;

	layoutLines(h);
	if (lineStart)
		*lineStart = 0;
	if (firstChar)
		*firstChar = 0;
	if (lastChar)
		*lastChar = lengthOf(h);
}

TERecalcUPP TEGetRecalcHook(void)
{
	return g_recalcHook ? g_recalcHook : defaultRecalc;
}

void TESetRecalcHook(TERecalcUPP value)
{
	// Putting back the hook that was read before restores the ordinary path
	g_recalcHook = value == defaultRecalc ? NULL : value;
}

static void layout(TEHandle h)
{
	TEPrivate* p = privateOf(h);
	unsigned short lineStart = 0, first = 0, last = lengthOf(h);
	unsigned short changeLength = p->changeLength;

	p->changeLength = 0;
	if (!g_recalcHook)
		layoutLines(h);
	else
		InvokeTERecalcUPP(*h, changeLength, &lineStart, &first, &last, g_recalcHook);

	PortState state;

	enter(h, &state);
	measureLines(h);
	leave(&state);
}

static Point pointOf(TEHandle h, int offset)
{
	TEPtr t = *h;
	int line = lineOfOffset(h, offset);
	PortState state;
	Point p;

	enter(h, &state);
	p.h = (short) (lineLeft(h, line) + widthBetween(h, t->lineStarts[line], offset > lineTextEnd(h, line) ? lineTextEnd(h, line) : offset));
	leave(&state);
	p.v = (short) (lineTop(h, line + 1));
	return p;
}

static void updateSelRect(TEHandle h)
{
	TEPtr t = *h;
	int firstLine = lineOfOffset(h, t->selStart), lastLine = lineOfOffset(h, t->selEnd);
	PortState state;

	enter(h, &state);
	if (firstLine == lastLine)
	{
		int left = lineLeft(h, firstLine);
		int a = left + widthBetween(h, t->lineStarts[firstLine], t->selStart);
		int b = left + widthBetween(h, t->lineStarts[firstLine], t->selEnd > lineTextEnd(h, firstLine) ? lineTextEnd(h, firstLine) : t->selEnd);

		t->selRect = (Rect) { (short) (lineTop(h, firstLine)), (short) a, (short) (lineTop(h, firstLine + 1)), (short) (a == b ? a + 1 : b) };
		if (a == b && t->selStart == t->selEnd)
			t->selRect.right = (short) (a + 1);
	}
	else
	{
		t->selRect = (Rect) { (short) (lineTop(h, firstLine)), t->destRect.left, (short) (lineTop(h, lastLine + 1)), t->destRect.right };
	}
	leave(&state);
	t->selPoint = (Point) { 0, 0 };
}

#pragma mark Drawing

// What highlights the part of [from, to] that is on a line; false when there is nothing. The record's port is current.
static bool hiliteRect(TEHandle h, int line, int from, int to, Rect* r)
{
	TEPtr t = *h;
	int ls = t->lineStarts[line], le = lineTextEnd(h, line);
	int a = from > ls ? from : ls, b = to < le ? to : le;
	int left = lineLeft(h, line);

	if (b < a)
		return false;
	r->top = (short) lineTop(h, line);
	r->bottom = (short) lineTop(h, line + 1);
	r->left = (short) (left + widthBetween(h, ls, a));
	r->right = (short) (left + widthBetween(h, ls, b));
	if (line != lineOfOffset(h, to) && to > le)
		r->right += 4;
	return r->right > r->left;
}

static void invertRange(TEHandle h, int from, int to)
{
	int lastLine = lineOfOffset(h, to);

	for (int line = lineOfOffset(h, from); line <= lastLine; line++)
	{
		Rect r;

		if (hiliteRect(h, line, from, to, &r))
			InvertRect(&r);
	}
}

static void drawSelection(TEHandle h)
{
	TEPtr t = *h;

	if (t->selStart != t->selEnd)
	{
		if (t->active)
			invertRange(h, t->selStart, t->selEnd);
		else if (privateOf(h)->featureBits & (1u << teFOutlineHilite))
		{
			// An inactive selection is outlined only for a program that asks for it (Inside Macintosh: Text, chapter 2, TEFeatureFlag)
			// QUIRK: teFOutlineHilite is off in a new record, which the documentation does not say. Evidence: black-box observation on
			// Mac OS X 10.14.4, i386 (tier 2). With the feature set the outline appears there only when the text is drawn again, and
			// here with TEDeactivate already.
			// Test: test_inactive_selection in tests/src/classic_text_edit.c
			Rect r = t->selRect;

			FrameRect(&r);
		}
	}
	else if (t->active && t->caretState)
	{
		Rect r = t->selRect;

		r.right = r.left + 1;
		InvertRect(&r);
	}
}

// Draws the lines that touch the rectangle: when it is the whole view, the text without erasing
static void drawLines(TEHandle h, const PortState* state, const Rect* area, bool erase)
{
	TEPtr t = *h;
	Rect clip;
	RGBColor portColor;

	// A record without styles draws in the foreground color of its port; one with styles, in the colors of its runs
	GetForeColor(&portColor);
	SectRect(area, &t->viewRect, &clip);
	if (EmptyRect(&clip))
		return;
	clipTo(state, &clip);
	if (erase)
		EraseRect(&clip);
	for (int line = 0; line < t->nLines; line++)
	{
		LineMetrics metrics = metricsOfLine(h, line);
		int top = metrics.top;

		if (top + metrics.height <= clip.top || top >= clip.bottom)
			continue;

		int ls = t->lineStarts[line], le = lineTextEnd(h, line), x = lineLeft(h, line);
		int offset = ls;

		if (le <= ls)
			continue;
		while (offset < le)
		{
			int end = runEnd(h, offset);
			TextStyle style = styleAt(h, offset);

			if (!privateOf(h)->styled || privateOf(h)->nRuns == 0)
				style.tsColor = portColor;
			if (end > le)
				end = le;
			applyStyle(&style);
			MoveTo((short) x, (short) (top + metrics.ascent));
			DrawText(textOf(h), (short) offset, (short) (end - offset));
			x += TextWidth(textOf(h), (short) offset, (short) (end - offset));
			offset = end;
		}
	}
	RGBForeColor(&portColor);
}

static void redrawText(TEHandle h, const Rect* area, bool erase)
{
	TEPtr t = *h;
	PortState state;

	enter(h, &state);
	drawLines(h, &state, area, erase);
	{
		Rect clip;

		SectRect(area, &t->viewRect, &clip);
		if (!EmptyRect(&clip))
		{
			clipTo(&state, &clip);
			drawSelection(h);
		}
	}
	QDFlushPortBuffer((CGrafPtr) portOf(h), NULL);
	leave(&state);
}

static SInt16 findOffset(Point pt, TEHandle hTE);

static void defaultDoText(TEPtr text, unsigned short firstChar, unsigned short lastChar, short selector,
	GrafPtr* port, short* charPosition)
{
	TEHandle h = ((TEPrivate*) text->hDispatchRec)->handle;
	PortState state;

	switch (selector)
	{
		case teFind:
			if (charPosition)
				*charPosition = findOffset(text->selPoint, h);
			break;
		case teDraw:
			redrawText(h, &text->viewRect, true);
			break;
		case teHighlight:
		case teCaret:
			enter(h, &state);
			clipTo(&state, &text->viewRect);
			drawSelection(h);
			leave(&state);
			break;
	}
}

TEDoTextUPP TEGetDoTextHook(void)
{
	return g_doTextHook ? g_doTextHook : defaultDoText;
}

void TESetDoTextHook(TEDoTextUPP value)
{
	g_doTextHook = value == defaultDoText ? NULL : value;
}

static void redraw(TEHandle h, const Rect* area, bool erase)
{
	if (!g_doTextHook)
	{
		redrawText(h, area, erase);
		return;
	}
	GrafPtr port = (*h)->inPort;
	short position = 0;

	InvokeTEDoTextUPP(*h, 0, lengthOf(h), teDraw, &port, &position, g_doTextHook);
}

// Only the selection: it is inverted (or its outline drawn, see drawSelection) over the text that is drawn already
static void redrawSelection(TEHandle h)
{
	TEPtr t = *h;

	if (g_doTextHook)
	{
		GrafPtr port = t->inPort;
		short position = t->selStart;

		InvokeTEDoTextUPP(t, t->selStart, t->selEnd, t->selStart == t->selEnd ? teCaret : teHighlight,
			&port, &position, g_doTextHook);
		return;
	}
	PortState state;

	enter(h, &state);
	clipTo(&state, &t->viewRect);
	drawSelection(h);
	QDFlushPortBuffer((CGrafPtr) portOf(h), NULL);
	leave(&state);
}

void TEUpdate(const Rect* rUpdate, TEHandle hTE)
{
	if (!hTE || !rUpdate)
		return;
	redraw(hTE, rUpdate, true);
}

#pragma mark Creating and disposing of records

static TEHandle newRecord(const Rect* destRect, const Rect* viewRect, bool styled)
{
	if (!destRect || !viewRect)
		return NULL;

	// the record and its text are what a program dereferences: they are made in the heap of the records (MacRecordHeap.h)
	TEHandle h = (TEHandle) _RecordNewMMHandle(offsetof(TERec, lineStarts) + 2 * sizeof(short));
	TEPrivate* p = h ? calloc(1, sizeof(TEPrivate)) : NULL;
	GrafPtr port;

	if (!h || !p)
	{
		free(p);
		if (h)
			_RecordDisposeMMHandle((Handle) h);
		return NULL;
	}

	TEPtr t = *h;

	GetPort(&port);
	t->destRect = *destRect;
	t->viewRect = *viewRect;
	t->inPort = _HIAddressForProgram(port);
	t->hText = _RecordNewMMHandle(0);
	p->handle = h;
	t->hDispatchRec = (long) p;
	t->clikStuff = 0;
	t->crOnly = 0;
	t->just = teJustLeft;
	t->txFont = GetPortTextFont((CGrafPtr) port);
	t->txFace = GetPortTextFace((CGrafPtr) port);
	t->txMode = GetPortTextMode((CGrafPtr) port);
	t->txSize = GetPortTextSize((CGrafPtr) port);
	t->selRect = (Rect) { 0, 0, 0, 0 };
	t->caretTime = TickCount();
	p->styled = styled;
	if (styled)
	{
		p->runs = calloc(1, sizeof(Run));
		p->nRuns = 1;
		p->runs[0].start = 0;
		p->runs[0].style = recordStyle(h);
	}
	layout(h);
	t = *h;
	t->nLines = 0;
	t->lineStarts[0] = 0;
	if (!styled)
	{
		PortState state;
		short height, ascent;

		enter(h, &state);
		lineMetrics(h, 0, 0, &height, &ascent);
		leave(&state);
		t->lineHeight = height;
		t->fontAscent = ascent;
	}
	return h;
}

void TEInit(void)
{
}

TEHandle TENew(const Rect* destRect, const Rect* viewRect)
{
	return newRecord(destRect, viewRect, false);
}

TEHandle TEStyleNew(const Rect* destRect, const Rect* viewRect)
{
	return newRecord(destRect, viewRect, true);
}

static void disposeStyleHandle(TEPrivate* p)
{
	TEStyleHandle style = (TEStyleHandle) p->styleHandle;

	if (style && (*style)->styleTab)
		_RecordDisposeMMHandle((Handle) (*style)->styleTab);
	if (style && (*style)->lhTab)
		_RecordDisposeMMHandle((*style)->lhTab);
	_RecordDisposeMMHandle(p->styleHandle);
	p->styleHandle = NULL;
}

void TEDispose(TEHandle hTE)
{
	if (!hTE)
		return;

	TEPrivate* p = privateOf(hTE);

	if (p)
	{
		if (p->styleHandle)
			disposeStyleHandle(p);
		free(p->runs);
		free(p->lineMetrics);
		free(p);
	}
	if ((*hTE)->hText)
		_RecordDisposeMMHandle((*hTE)->hText);
	_RecordDisposeMMHandle((Handle) hTE);
}

#pragma mark Text

static void clampSelection(TEHandle h)
{
	TEPtr t = *h;
	int length = lengthOf(h);

	if (t->selStart < 0)
		t->selStart = 0;
	if (t->selEnd > length)
		t->selEnd = (short) length;
	if (t->selStart > t->selEnd)
		t->selStart = t->selEnd;
}

// Keeps the runs of a record with styles in step with the text: `count` characters at `offset` are gone, or were
// inserted (count < 0)
static void shiftRuns(TEHandle h, int offset, int count)
{
	TEPrivate* p = privateOf(h);

	if (!p->styled || count == 0)
		return;
	if (count < 0)
	{
		// inserted: the runs after the offset move, the inserted text has the style it was inserted into
		for (int i = 0; i < p->nRuns; i++)
		{
			if (p->runs[i].start > offset)
				p->runs[i].start -= count;
		}
		return;
	}
	for (int i = 0; i < p->nRuns; i++)
	{
		if (p->runs[i].start >= offset + count)
			p->runs[i].start -= count;
		else if (p->runs[i].start > offset)
			p->runs[i].start = offset;
	}
	// Runs that began at the same place: the last one stays; empty runs at the end go
	int out = 0;

	for (int i = 0; i < p->nRuns; i++)
	{
		if (out > 0 && p->runs[out - 1].start == p->runs[i].start)
			p->runs[out - 1] = p->runs[i];
		else
			p->runs[out++] = p->runs[i];
	}
	p->nRuns = out;
}

// Replaces the characters between the offsets with text
static void replaceRange(TEHandle h, int from, int to, const char* text, int length)
{
	TEPtr t = *h;
	int oldLength = lengthOf(h);

	if (from < 0)
		from = 0;
	if (to > oldLength)
		to = oldLength;
	if (to < from)
		to = from;
	if (oldLength - (to - from) + length > 32000)
		return;
	if (to > from)
	{
		memmove(*t->hText + from, *t->hText + to, oldLength - to);
		setTextLength(h, oldLength - (to - from));
		shiftRuns(h, from, to - from);
	}
	if (length > 0)
	{
		int now = lengthOf(h);

		setTextLength(h, now + length);
		t = *h;
		memmove(*t->hText + from + length, *t->hText + from, now - from);
		memcpy(*t->hText + from, text, length);
		shiftRuns(h, from, -length);
	}
	t = *h;
	t->selStart = t->selEnd = (short) (from + length);
	privateOf(h)->anchor = from + length;
	privateOf(h)->changeLength = (unsigned short) (lengthOf(h) - oldLength);
}

void TESetText(const void* text, SInt32 length, TEHandle hTE)
{
	if (!hTE || length < 0 || (length > 0 && !text))
		return;

	TEPrivate* p = privateOf(hTE);

	if (p->styled)
	{
		TextStyle first = styleAt(hTE, 0);

		p->nRuns = 1;
		p->runs[0].start = 0;
		p->runs[0].style = first;
	}
	setTextLength(hTE, 0);
	(*hTE)->selStart = (*hTE)->selEnd = 0;
	if (length > 0)
		replaceRange(hTE, 0, 0, text, (int) length);
	layout(hTE);
	updateSelRect(hTE);
}

CharsHandle TEGetText(TEHandle hTE)
{
	return hTE ? (*hTE)->hText : NULL;
}

void TECalText(TEHandle hTE)
{
	if (!hTE)
		return;
	layout(hTE);
	updateSelRect(hTE);
}

// Where the selection is to be seen: the view is scrolled to it, for a record that was told to
static void selView(TEHandle h);

static void changed(TEHandle h)
{
	layout(h);
	updateSelRect(h);
	(*h)->caretState = (*h)->active ? 255 : 0;
	if (privateOf(h)->autoView)
		selView(h);
	redraw(h, &(*h)->viewRect, true);
}

void TEInsert(const void* text, SInt32 length, TEHandle hTE)
{
	if (!hTE || length < 0 || (length > 0 && !text))
		return;
	replaceRange(hTE, (*hTE)->selStart, (*hTE)->selEnd, text, (int) length);
	changed(hTE);
}

void TEDelete(TEHandle hTE)
{
	if (!hTE)
		return;
	replaceRange(hTE, (*hTE)->selStart, (*hTE)->selEnd, NULL, 0);
	changed(hTE);
}

void TEKey(CharParameter key, TEHandle hTE)
{
	if (!hTE)
		return;

	TEPtr t = *hTE;
	int from = t->selStart, to = t->selEnd;
	char c = (char) key;

	switch ((unsigned char) key)
	{
		case 8:		// backspace
			if (from == to && from > 0)
				from--;
			replaceRange(hTE, from, to, NULL, 0);
			break;
		case 127:	// forward delete
			if (from == to && to < lengthOf(hTE))
				to++;
			replaceRange(hTE, from, to, NULL, 0);
			break;
		case 0x1C:	// left
		case 0x1D:	// right
		{
			int at = (unsigned char) key == 0x1C ? (from != to ? from : (from > 0 ? from - 1 : 0)) : (from != to ? to : (to < lengthOf(hTE) ? to + 1 : to));

			t->selStart = t->selEnd = (short) at;
			privateOf(hTE)->anchor = at;
			break;
		}
		case 0x1E:	// up
		case 0x1F:	// down
		{
			int line = lineOfOffset(hTE, (unsigned char) key == 0x1E ? from : to);
			int target = (unsigned char) key == 0x1E ? line - 1 : line + 1;
			int at;

			if (target < 0)
				at = 0;
			else if (target >= t->nLines)
				at = lengthOf(hTE);
			else
			{
				Point where = pointOf(hTE, (unsigned char) key == 0x1E ? from : to);

				where.v = (short) (lineTop(hTE, target) + 1);
				at = TEGetOffset(where, hTE);
			}
			t->selStart = t->selEnd = (short) at;
			privateOf(hTE)->anchor = at;
			break;
		}
		default:
			replaceRange(hTE, from, to, &c, 1);
			break;
	}
	changed(hTE);
}

#pragma mark Selection

void TESetSelect(SInt32 selStart, SInt32 selEnd, TEHandle hTE)
{
	if (!hTE)
		return;

	TEPtr t = *hTE;
	int length = lengthOf(hTE);

	// QUIRK: a selection that is given backwards is swapped (not made an insertion point). Not documented.
	// Evidence: black-box observation on Mojave 10.14.4 i386 (tier 2: 8, 2 gave 2, 8). Test: test_selection_and_keys
	// in tests/src/classic_text_edit.c
	if (selEnd < selStart)
	{
		SInt32 swap = selStart;

		selStart = selEnd;
		selEnd = swap;
	}
	if (selStart > length)
		selStart = length;
	if (selEnd > length)
		selEnd = length;
	if (selStart < 0)
		selStart = 0;
	if (selEnd < 0)
		selEnd = 0;
	if (t->active)
		redrawSelection(hTE);	// the old one goes
	t->selStart = (short) selStart;
	t->selEnd = (short) selEnd;
	privateOf(hTE)->anchor = (int) selStart;
	updateSelRect(hTE);
	t->caretState = t->active && selStart == selEnd ? 255 : 0;
	if (t->active)
		redrawSelection(hTE);
}

void TEActivate(TEHandle hTE)
{
	if (!hTE)
		return;
	(*hTE)->active = 1;
	redrawSelection(hTE);
}

void TEDeactivate(TEHandle hTE)
{
	if (!hTE)
		return;
	if ((*hTE)->active)
	{
		if ((*hTE)->selStart == (*hTE)->selEnd && (*hTE)->caretState)
			redrawSelection(hTE);	// the caret goes
		else if ((*hTE)->selStart != (*hTE)->selEnd)
			redrawSelection(hTE);	// the inverted selection goes
	}
	(*hTE)->active = 0;
	(*hTE)->caretState = 0;
	if ((*hTE)->selStart != (*hTE)->selEnd)
		redrawSelection(hTE);		// its outline is drawn if the program wants one
}

void TEIdle(TEHandle hTE)
{
	if (!hTE)
		return;

	TEPtr t = *hTE;
	UInt32 now = TickCount();

	if (!t->active || t->selStart != t->selEnd)
		return;
	if (t->caretState == 0 || now - (UInt32) t->caretTime >= GetCaretTime())
	{
		bool wasOn = t->caretState != 0;

		t->caretTime = (long) now;
		if (wasOn)
			redrawSelection(hTE);	// the caret goes
		(*hTE)->caretState = wasOn ? 0 : 255;
		if (!wasOn)
			redrawSelection(hTE);
	}
}

#pragma mark Geometry and clicks

static SInt16 findOffset(Point pt, TEHandle hTE)
{
	if (!hTE)
		return 0;

	TEPtr t = *hTE;
	int line;

	if (lengthOf(hTE) == 0 || t->nLines == 0)
		return 0;
	if (pt.v < t->destRect.top)
		return 0;
	line = 0;
	while (line < t->nLines && pt.v >= lineTop(hTE, line + 1))
		line++;
	if (line >= t->nLines)
		return (SInt16) lengthOf(hTE);

	int ls = t->lineStarts[line], le = lineTextEnd(hTE, line);
	int left, previous;
	PortState state;

	enter(hTE, &state);
	left = lineLeft(hTE, line);
	previous = left;
	for (int offset = ls; offset < le; offset++)
	{
		int next = left + widthBetween(hTE, ls, offset + 1);

		if (pt.h < (previous + next) / 2 || pt.h < previous)
		{
			leave(&state);
			return (SInt16) offset;
		}
		previous = next;
	}
	leave(&state);
	return (SInt16) le;
}

SInt16 TEGetOffset(Point pt, TEHandle hTE)
{
	if (!hTE || !g_doTextHook)
		return findOffset(pt, hTE);

	TEPtr text = *hTE;
	Point oldPoint = text->selPoint;
	GrafPtr port = text->inPort;
	short position = 0;

	text->selPoint = pt;
	InvokeTEDoTextUPP(text, 0, lengthOf(hTE), teFind, &port, &position, g_doTextHook);
	(*hTE)->selPoint = oldPoint;
	return position;
}

// QUIRK: the point of the start of a line is one point to the right of the left of the line. Not documented.
// Evidence: black-box observation on Mojave 10.14.4 i386 (tier 2: offsets 0 and 12, the starts of two lines
// of a text, gave 11 for the left 10). Test: test_geometry in tests/src/classic_text_edit.c
Point TEGetPoint(SInt16 offset, TEHandle hTE)
{
	Point p = { 0, 0 };

	if (!hTE)
		return p;
	if (offset < 0)
		offset = 0;
	if (offset > lengthOf(hTE))
		offset = (SInt16) lengthOf(hTE);
	if ((*hTE)->nLines == 0)
		return (Point) { (short) lineTop(hTE, 1), (short) ((*hTE)->destRect.left + 1) };
	p = pointOf(hTE, offset);
	if (offset == (*hTE)->lineStarts[lineOfOffset(hTE, offset)])
		p.h++;
	return p;
}

// The height of the lines from one line number to the other, both included, numbered from 1.
// QUIRK: the two numbers may be given in either order, and each is brought into the lines the record has (0 counts as the
// first line, a number past the end as the last; a record without text has one line). Not documented. Evidence: black-box
// observation on macOS 10.14.4 i386 (tier 2). Test: tests/src/carbon_te_get_height.c
SInt32 TEGetHeight(SInt32 endLine, SInt32 startLine, TEHandle hTE)
{
	if (!hTE)
		return 0;

	SInt32 lines = MAX((*hTE)->nLines, 1);
	SInt32 first = MIN(MAX(MIN(startLine, endLine), 1), lines);
	SInt32 last = MIN(MAX(MAX(startLine, endLine), 1), lines);

	return lineTop(hTE, last) - lineTop(hTE, first - 1);
}

// The area of the selection within the view rectangle, in the port's coordinates; empty for a caret. An inactive record
// gives the same area (an inference), although only its outline is drawn.
OSErr TEGetHiliteRgn(RgnHandle region, TEHandle hTE)
{
	if (!region || !hTE)
		return paramErr;
	SetEmptyRgn(region);

	int from = (*hTE)->selStart, to = (*hTE)->selEnd;
	if (from == to)
		return noErr;

	RgnHandle piece = NewRgn();
	if (!piece)
		return memFullErr;

	PortState state;

	enter(hTE, &state);
	for (int line = lineOfOffset(hTE, from); line <= lineOfOffset(hTE, to); line++)
	{
		Rect r;

		if (hiliteRect(hTE, line, from, to, &r) && SectRect(&r, &(*hTE)->viewRect, &r))
		{
			RectRgn(piece, &r);
			UnionRgn(region, piece, region);
		}
	}
	leave(&state);
	DisposeRgn(piece);
	return noErr;
}

static bool isWordChar(char c)
{
	return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (unsigned char) c >= 128 || c == '_';
}

static void defaultFindWord(unsigned short currentPos, short caller, TEPtr text, TEHandle handle,
	unsigned short* wordStart, unsigned short* wordEnd)
{
	const char* bytes = textOf(handle);
	unsigned short first = currentPos, last = currentPos;

	while (first > 0 && isWordChar(bytes[first - 1]))
		first--;
	while (last < lengthOf(handle) && isWordChar(bytes[last]))
		last++;
	*wordStart = first;
	*wordEnd = last;
}

TEFindWordUPP TEGetFindWordHook(void)
{
	return g_findWordHook ? g_findWordHook : defaultFindWord;
}

void TESetFindWordHook(TEFindWordUPP value)
{
	g_findWordHook = value == defaultFindWord ? NULL : value;
}

void TEClick(Point pt, Boolean fExtend, TEHandle hTE)
{
	if (!hTE)
		return;

	TEPtr t = *hTE;
	TEPrivate* p = privateOf(hTE);
	int offset = TEGetOffset(pt, hTE);
	UInt32 now = TickCount();
	bool doubleClick = !fExtend && t->clickLoc == offset && now - (UInt32) t->clickTime <= GetDblTime();
	int from, to;

	t->clickTime = (long) now;
	t->clickLoc = (short) offset;
	if (fExtend)
	{
		// The selection grows to the click, at the end that is nearer to it
		int nearStart = offset - t->selStart < 0 ? t->selStart - offset : offset - t->selStart;
		int nearEnd = offset - t->selEnd < 0 ? t->selEnd - offset : offset - t->selEnd;

		if (nearStart < nearEnd)
		{
			from = offset;
			to = t->selEnd;
			p->anchor = t->selEnd;
		}
		else
		{
			from = t->selStart;
			to = offset;
			p->anchor = t->selStart;
		}
	}
	else
	{
		p->anchor = offset;
		from = to = offset;
		if (doubleClick)
		{
			unsigned short first = offset, last = offset;

			InvokeTEFindWordUPP(offset, teWordSelect, t, hTE, &first, &last, TEGetFindWordHook());
			t = *hTE;
			if (first <= last && last <= lengthOf(hTE))
			{
				from = first;
				to = last;
			}
		}
	}
	redrawSelection(hTE);
	t->selStart = (short) from;
	t->selEnd = (short) to;
	t->caretState = from == to ? 255 : 0;
	t->selPoint = pt;
	updateSelRect(hTE);
	t->selPoint = pt;
	redrawSelection(hTE);

	// The button is held: the selection follows the mouse
	while (StillDown())
	{
		Point mouse;
		int at, newStart, newEnd;

		// the program's routine: a CFM program's is a transition vector and a 68k program's a 68k address
		if (t->clickLoop && !InvokeTEClickLoopUPP(t, t->clickLoop))
			break;
		GetMouse(&mouse);
		at = TEGetOffset(mouse, hTE);
		newStart = p->anchor < at ? p->anchor : at;
		newEnd = p->anchor < at ? at : p->anchor;
		if (newStart != t->selStart || newEnd != t->selEnd)
		{
			redrawSelection(hTE);
			t->selStart = (short) newStart;
			t->selEnd = (short) newEnd;
			t->caretState = newStart == newEnd ? 255 : 0;
			updateSelRect(hTE);
			redrawSelection(hTE);
		}
	}
}

#pragma mark Scrolling

void TEScroll(SInt16 dh, SInt16 dv, TEHandle hTE)
{
	if (!hTE)
		return;

	TEPtr t = *hTE;

	OffsetRect(&t->destRect, dh, dv);
	OffsetRect(&t->selRect, dh, dv);
	redraw(hTE, &t->viewRect, true);
}

void TEPinScroll(SInt16 dh, SInt16 dv, TEHandle hTE)
{
	if (!hTE)
		return;

	TEPtr t = *hTE;
	int textBottom = lineTop(hTE, t->nLines);

	// The text stays at least partly in the view
	if (dv < 0 && textBottom + dv < t->viewRect.bottom)
		dv = (short) (t->viewRect.bottom - textBottom < 0 ? t->viewRect.bottom - textBottom : 0);
	if (dv > 0 && t->destRect.top + dv > t->viewRect.top)
		dv = (short) (t->viewRect.top - t->destRect.top > 0 ? t->viewRect.top - t->destRect.top : 0);
	if (dh || dv)
		TEScroll(dh, dv, hTE);
}

static void selView(TEHandle h)
{
	TEPtr t = *h;
	int line = lineOfOffset(h, t->selEnd);
	int top = lineTop(h, line), bottom = lineTop(h, line + 1);
	int dv = 0;

	if (top < t->viewRect.top)
		dv = t->viewRect.top - top;
	else if (bottom > t->viewRect.bottom)
		dv = t->viewRect.bottom - bottom;
	if (dv)
	{
		OffsetRect(&t->destRect, 0, dv);
		updateSelRect(h);
	}
}

void TESelView(TEHandle hTE)
{
	if (!hTE)
		return;
	selView(hTE);
	redraw(hTE, &(*hTE)->viewRect, true);
}

void TEAutoView(Boolean fAuto, TEHandle hTE)
{
	if (hTE)
		privateOf(hTE)->autoView = fAuto;
}

void TESetAlignment(SInt16 just, TEHandle hTE)
{
	if (!hTE)
		return;
	(*hTE)->just = just;
	// nothing is drawn: the program invalidates the view rectangle (Inside Macintosh: Text, chapter 2, TESetAlignment), and may
	// call this before TECalText has seen the new text
	updateSelRect(hTE);
}

void TESetWordBreak(WordBreakUPP wBrkProc, TEHandle hTE)
{
	if (hTE)
		(*hTE)->wordBreak = wBrkProc;
}

void TESetClickLoop(TEClickLoopUPP clikProc, TEHandle hTE)
{
	if (hTE)
		(*hTE)->clickLoop = clikProc;
}

SInt16 TEFeatureFlag(SInt16 feature, SInt16 action, TEHandle hTE)
{
	if (!hTE || feature < 0 || feature > 31)
		return false;

	TEPrivate* p = privateOf(hTE);
	Boolean old = (p->featureBits >> feature) & 1;

	if (action == teBitSet)
		p->featureBits |= 1u << feature;
	else if (action == teBitClear)
		p->featureBits &= ~(1u << feature);
	if (feature == teFAutoScroll && action != teBitTest)
		p->autoView = action == teBitSet;
	return old;
}

#pragma mark Scrap

// QUIRK: copying an empty selection empties the scrap. Not documented. Evidence: black-box observation on Mojave
// 10.14.4 i386 (tier 2: the scrap length after a copy of 5 characters and then of an empty selection was 5, then 0).
// Test: test_scrap in tests/src/classic_text_edit.c
static void putScrap(const char* text, int length)
{
	if (g_scrap)
		DisposeHandle(g_scrap);
	g_scrap = NewHandle(length);
	if (g_scrap && length > 0)
		memcpy(*g_scrap, text, length);
}

// QUIRK: TECopy() and TECut() put the text on the clipboard of the Scrap Manager as well as in the edit scrap.
// Not documented. Evidence: black-box observation on Mojave 10.14.4 i386 (tier 2: after a copy the clipboard had
// the text, without TEToScrap() being called). Test: test_scrap in tests/src/classic_text_edit.c
void TECopy(TEHandle hTE)
{
	if (!hTE)
		return;
	putScrap(textOf(hTE) + (*hTE)->selStart, (*hTE)->selEnd - (*hTE)->selStart);
	TEToScrap();
}

void TECut(TEHandle hTE)
{
	if (!hTE)
		return;
	TECopy(hTE);
	if ((*hTE)->selStart != (*hTE)->selEnd)
		TEDelete(hTE);
}

void TEPaste(TEHandle hTE)
{
	if (!hTE || !g_scrap || GetHandleSize(g_scrap) == 0)
		return;

	Size n = GetHandleSize(g_scrap);
	char* copy = malloc(n);

	if (!copy)
		return;
	memcpy(copy, *g_scrap, n);
	TEInsert(copy, n, hTE);
	free(copy);
}

Handle TEScrapHandle(void)
{
	return g_scrap;
}

Handle TEGetScrapHandle(void)
{
	return TEScrapHandle();
}

void TESetScrapHandle(Handle value)
{
	g_scrap = value;
}

SInt32 TEGetScrapLength(void)
{
	return g_scrap ? GetHandleSize(g_scrap) : 0;
}

void TESetScrapLength(SInt32 length)
{
	if (g_scrap && length >= 0)
		SetHandleSize(g_scrap, length);
}

// The text of the clipboard becomes the edit scrap
OSErr TEFromScrap(void)
{
	ScrapRef scrap = NULL;
	Size size = 0;
	OSStatus status = GetCurrentScrap(&scrap);

	if (status != noErr)
		return (OSErr) status;
	if (GetScrapFlavorSize(scrap, 'TEXT', &size) != noErr)
		return noErr;

	char* data = malloc(size ? size : 1);

	if (!data)
		return memFullErr;
	Size capacity = size;
	status = GetScrapFlavorData(scrap, 'TEXT', &size, data);
	if (status == noErr && size > capacity)
		status = noTypeErr;
	if (status == noErr)
		putScrap(data, size);
	free(data);
	return (OSErr) status;
}

// The edit scrap becomes the text of the clipboard
OSErr TEToScrap(void)
{
	ScrapRef scrap = NULL;
	OSStatus status = ClearCurrentScrap();

	if (status != noErr)
		return (OSErr) status;
	if (!g_scrap || GetHandleSize(g_scrap) == 0)
		return noErr;
	status = GetCurrentScrap(&scrap);
	if (status != noErr)
		return (OSErr) status;
	return (OSErr) PutScrapFlavor(scrap, 'TEXT', kScrapFlavorMaskNone, GetHandleSize(g_scrap), *g_scrap);
}

#pragma mark Styles

static void splitRunAt(TEPrivate* p, int offset)
{
	int i;

	for (i = 0; i < p->nRuns && p->runs[i].start <= offset; i++)
		;
	if (p->runs[i - 1].start == offset)
		return;
	p->runs = realloc(p->runs, (p->nRuns + 1) * sizeof(Run));
	memmove(p->runs + i + 1, p->runs + i, (p->nRuns - i) * sizeof(Run));
	p->runs[i] = p->runs[i - 1];
	p->runs[i].start = offset;
	p->nRuns++;
}

static void changeStyle(TextStyle* style, short mode, const TextStyle* by)
{
	if (mode & doFont)
		style->tsFont = by->tsFont;
	if (mode & doFace)
	{
		if (mode & doToggle)
			style->tsFace ^= by->tsFace;
		else
			style->tsFace = by->tsFace;
	}
	if (mode & doSize)
	{
		if (mode & addSize)
			style->tsSize += by->tsSize;
		else
			style->tsSize = by->tsSize;
	}
	if (mode & doColor)
		style->tsColor = by->tsColor;
}

// The style of the selection changes; with none, the style of what is typed next
void TESetStyle(short mode, const TextStyle* newStyle, Boolean fRedraw, TEHandle hTE)
{
	if (!hTE || !newStyle)
		return;

	TEPrivate* p = privateOf(hTE);
	TEPtr t = *hTE;

	if (!p->styled)
		return;
	if (t->selStart == t->selEnd)
	{
		if (!p->hasInsertStyle)
			p->insertStyle = styleAt(hTE, t->selStart > 0 ? t->selStart - 1 : 0);
		changeStyle(&p->insertStyle, mode, newStyle);
		p->hasInsertStyle = true;
		return;
	}
	splitRunAt(p, t->selStart);
	if (t->selEnd < lengthOf(hTE))
		splitRunAt(p, t->selEnd);
	for (int i = 0; i < p->nRuns; i++)
	{
		if (p->runs[i].start >= t->selStart && p->runs[i].start < t->selEnd)
			changeStyle(&p->runs[i].style, mode, newStyle);
	}
	// Neighbours with the same style are one run
	int out = 0;

	for (int i = 0; i < p->nRuns; i++)
	{
		if (out > 0 && sameStyle(&p->runs[out - 1].style, &p->runs[i].style))
			continue;
		p->runs[out++] = p->runs[i];
	}
	p->nRuns = out;
	layout(hTE);
	updateSelRect(hTE);
	if (fRedraw)
		redraw(hTE, &(*hTE)->viewRect, true);
}

void TEReplaceStyle(short mode, const TextStyle* oldStyle, const TextStyle* newStyle, Boolean fRedraw, TEHandle hTE)
{
	if (!hTE || !oldStyle || !newStyle || !privateOf(hTE)->styled)
		return;

	TEPrivate* p = privateOf(hTE);

	for (int i = 0; i < p->nRuns; i++)
	{
		if (((mode & doFont) ? p->runs[i].style.tsFont == oldStyle->tsFont : true) && ((mode & doSize) ? p->runs[i].style.tsSize == oldStyle->tsSize : true) &&
			((mode & doFace) ? p->runs[i].style.tsFace == oldStyle->tsFace : true))
			changeStyle(&p->runs[i].style, mode & ~(doToggle | addSize), newStyle);
	}
	layout(hTE);
	updateSelRect(hTE);
	if (fRedraw)
		redraw(hTE, &(*hTE)->viewRect, true);
}

void TEGetStyle(short offset, TextStyle* theStyle, short* lineHeight, short* fontAscent, TEHandle hTE)
{
	if (!hTE || !theStyle)
		return;

	PortState state;
	short height, ascent;

	*theStyle = styleAt(hTE, offset);
	enter(hTE, &state);
	applyStyle(theStyle);
	{
		FontInfo info;

		GetFontInfo(&info);
		height = info.ascent + info.descent + info.leading;
		ascent = info.ascent;
	}
	leave(&state);
	if (lineHeight)
		*lineHeight = height;
	if (fontAscent)
		*fontAscent = ascent;
}

// The style record of a styled record: the runs (the start of each and the index of its style in the table) with a last one at the end
// of the text, and the table of the different styles with the number of runs that use each. A record made by TENew() has none.
TEStyleHandle TEGetStyleHandle(TEHandle hTE)
{
	if (!hTE || !privateOf(hTE)->styled)
		return NULL;

	TEPrivate* p = privateOf(hTE);
	int nRuns = p->nRuns, nStyles = 0;
	int* index = calloc(nRuns + 1, sizeof(int));
	STElement* table = calloc(nRuns + 1, sizeof(STElement));
	PortState state;

	if (!index || !table)
	{
		free(index);
		free(table);
		return NULL;
	}
	enter(hTE, &state);
	for (int i = 0; i < nRuns; i++)
	{
		int found = -1;

		for (int j = 0; j < nStyles && found < 0; j++)
		{
			if (table[j].stFont == p->runs[i].style.tsFont && table[j].stFace == p->runs[i].style.tsFace &&
				table[j].stSize == p->runs[i].style.tsSize && table[j].stColor.red == p->runs[i].style.tsColor.red &&
				table[j].stColor.green == p->runs[i].style.tsColor.green && table[j].stColor.blue == p->runs[i].style.tsColor.blue)
				found = j;
		}
		if (found < 0)
		{
			FontInfo info;

			applyStyle(&p->runs[i].style);
			GetFontInfo(&info);
			found = nStyles++;
			table[found].stCount = 0;
			table[found].stHeight = info.ascent + info.descent + info.leading;
			table[found].stAscent = info.ascent;
			table[found].stFont = p->runs[i].style.tsFont;
			table[found].stFace = p->runs[i].style.tsFace;
			table[found].stSize = p->runs[i].style.tsSize;
			table[found].stColor = p->runs[i].style.tsColor;
		}
		table[found].stCount++;
		index[i] = found;
	}
	leave(&state);

	if (p->styleHandle)
		disposeStyleHandle(p);

	size_t size = offsetof(TEStyleRec, runs) + (nRuns + 1) * sizeof(StyleRun);
	TEStyleHandle style = (TEStyleHandle) _RecordNewMMHandle(size);
	STHandle styleTab = (STHandle) _RecordNewMMHandle(nStyles * sizeof(STElement));
	Handle lhTab = _RecordNewMMHandle(0);

	if (!style || !styleTab || !lhTab)
	{
		if (style)
			_RecordDisposeMMHandle((Handle) style);
		if (styleTab)
			_RecordDisposeMMHandle((Handle) styleTab);
		if (lhTab)
			_RecordDisposeMMHandle(lhTab);
		free(index);
		free(table);
		return NULL;
	}
	memcpy(*styleTab, table, nStyles * sizeof(STElement));
	TEStylePtr rec = *style;

	memset(rec, 0, size);
	rec->nRuns = (short) nRuns;
	rec->nStyles = (short) nStyles;
	rec->styleTab = styleTab;
	rec->lhTab = lhTab;
	for (int i = 0; i < nRuns; i++)
	{
		rec->runs[i].startChar = (short) p->runs[i].start;
		rec->runs[i].styleIndex = (short) index[i];
	}
	rec->runs[nRuns].startChar = (short) lengthOf(hTE);
	rec->runs[nRuns].styleIndex = 0;
	p->styleHandle = (Handle) style;
	free(index);
	free(table);
	return style;
}

// Gives the characters between two offsets the style, as the runs
static void applyStyleRange(TEHandle h, int from, int to, const TextStyle* style)
{
	TEPrivate* p = privateOf(h);

	if (from >= to || p->nRuns == 0)
		return;
	splitRunAt(p, from);
	if (to < lengthOf(h))
		splitRunAt(p, to);
	for (int i = 0; i < p->nRuns; i++)
	{
		if (p->runs[i].start >= from && p->runs[i].start < to)
			p->runs[i].style = *style;
	}
	int out = 0;

	for (int i = 0; i < p->nRuns; i++)
	{
		if (out > 0 && sameStyle(&p->runs[out - 1].style, &p->runs[i].style))
			continue;
		p->runs[out++] = p->runs[i];
	}
	p->nRuns = out;
}

// Inserts text in place of the selection with the styles of a style scrap: its elements give the style from their start character, which
// counts from the start of the inserted text, up to the start of the next one. Without a scrap the text has the style it is inserted into.
void TEStyleInsert(const void* text, SInt32 length, StScrpHandle hST, TEHandle hTE)
{
	if (!hTE || length < 0 || (length > 0 && !text))
		return;

	TEPrivate* p = privateOf(hTE);
	int from = (*hTE)->selStart;

	replaceRange(hTE, from, (*hTE)->selEnd, text, (int) length);
	if (p->styled && hST && *hST)
	{
		StScrpRec* scrap = *hST;
		int count = scrap->scrpNStyles;

		for (int i = 0; i < count && i < 1601; i++)
		{
			ScrpSTElement* e = &scrap->scrpStyleTab[i];
			int start = (int) e->scrpStartChar;
			int end = i + 1 < count ? (int) scrap->scrpStyleTab[i + 1].scrpStartChar : (int) length;
			TextStyle style = { e->scrpFont, e->scrpFace, e->scrpSize, e->scrpColor };

			if (start < 0)
				start = 0;
			if (end > length)
				end = (int) length;
			applyStyleRange(hTE, from + start, from + end, &style);
		}
	}
	changed(hTE);
}

// Whether the selection has one style, and which of font, face, size and color are the same in all of it
Boolean TEContinuousStyle(short* mode, TextStyle* aStyle, TEHandle hTE)
{
	if (!hTE || !mode || !aStyle)
		return false;

	TEPtr t = *hTE;
	TextStyle first = styleAt(hTE, t->selStart);
	short same = doAll;

	for (int offset = t->selStart; offset < t->selEnd; offset = runEnd(hTE, offset))
	{
		TextStyle other = styleAt(hTE, offset);

		if (other.tsFont != first.tsFont)
			same &= ~doFont;
		if (other.tsFace != first.tsFace)
			same &= ~doFace;
		if (other.tsSize != first.tsSize)
			same &= ~doSize;
		if (other.tsColor.red != first.tsColor.red || other.tsColor.green != first.tsColor.green || other.tsColor.blue != first.tsColor.blue)
			same &= ~doColor;
	}
	short wanted = *mode;

	*aStyle = first;
	*mode &= same;
	return *mode == wanted;
}

SInt32 TENumStyles(SInt32 rangeStart, SInt32 rangeEnd, TEHandle hTE)
{
	if (!hTE)
		return 0;

	TEPrivate* p = privateOf(hTE);
	SInt32 n = 0;

	if (!p->styled)
		return 1;
	for (int i = 0; i < p->nRuns; i++)
	{
		int end = i + 1 < p->nRuns ? p->runs[i + 1].start : lengthOf(hTE);

		if (end > rangeStart && p->runs[i].start < rangeEnd)
			n++;
	}
	return n;
}


// Pastes the edit scrap into the selection. The edit scrap of this TextEdit holds no styles, so the text takes the style it is inserted into.
void TEStylePaste(TEHandle hTE)
{
	TEPaste(hTE);
}

// The styles of the selection as a style scrap whose start characters count from the start of the selection; the caller owns the handle.
// A record made by TENew() has no styles to give.
StScrpHandle TEGetStyleScrapHandle(TEHandle hTE)
{
	if (!hTE || !privateOf(hTE)->styled)
		return NULL;

	TEPtr t = *hTE;
	int from = t->selStart, to = t->selEnd, n = 0;

	for (int offset = from; offset < to; offset = runEnd(hTE, offset))
		n++;
	if (n == 0)
		n = 1;
	if (n > 1601)
		n = 1601;

	StScrpHandle scrap = (StScrpHandle) _RecordNewMMHandle(sizeof(short) + n * sizeof(ScrpSTElement));

	if (!scrap)
		return NULL;
	memset(*scrap, 0, sizeof(short) + n * sizeof(ScrpSTElement));
	(*scrap)->scrpNStyles = (short) n;

	PortState state;

	enter(hTE, &state);
	for (int i = 0, offset = from; i < n; i++, offset = runEnd(hTE, offset))
	{
		TextStyle style = styleAt(hTE, offset);
		FontInfo info;
		ScrpSTElement* e = &(*scrap)->scrpStyleTab[i];

		applyStyle(&style);
		GetFontInfo(&info);
		e->scrpStartChar = offset - from;
		e->scrpHeight = info.ascent + info.descent + info.leading;
		e->scrpAscent = info.ascent;
		e->scrpFont = style.tsFont;
		e->scrpFace = style.tsFace;
		e->scrpSize = style.tsSize;
		e->scrpColor = style.tsColor;
	}
	leave(&state);
	return scrap;
}

// Gives the characters from rangeStart to rangeEnd the styles of a style scrap, whose start characters count from rangeStart
void TEUseStyleScrap(SInt32 rangeStart, SInt32 rangeEnd, StScrpHandle newStyles, Boolean fRedraw, TEHandle hTE)
{
	if (!hTE || !newStyles || !*newStyles || !privateOf(hTE)->styled)
		return;
	if (rangeStart < 0)
		rangeStart = 0;
	if (rangeEnd > lengthOf(hTE))
		rangeEnd = lengthOf(hTE);

	StScrpRec* scrap = *newStyles;
	int count = scrap->scrpNStyles;

	for (int i = 0; i < count && i < 1601; i++)
	{
		ScrpSTElement* e = &scrap->scrpStyleTab[i];
		SInt32 start = rangeStart + (e->scrpStartChar < 0 ? 0 : e->scrpStartChar);
		SInt32 end = i + 1 < count ? rangeStart + scrap->scrpStyleTab[i + 1].scrpStartChar : rangeEnd;
		TextStyle style = { e->scrpFont, e->scrpFace, e->scrpSize, e->scrpColor };

		if (end > rangeEnd)
			end = rangeEnd;
		applyStyleRange(hTE, (int) start, (int) end, &style);
	}
	layout(hTE);
	updateSelRect(hTE);
	if (fRedraw)
		redraw(hTE, &(*hTE)->viewRect, true);
}

// The runs of a style record take the place of the runs of the record; the text is not redrawn
void TESetStyleHandle(TEStyleHandle theHandle, TEHandle hTE)
{
	if (!hTE || !theHandle || !*theHandle || !privateOf(hTE)->styled)
		return;

	TEPrivate* p = privateOf(hTE);
	TEStylePtr rec = *theHandle;
	int n = rec->nRuns;
	STHandle table = rec->styleTab;
	Run* runs;

	if (n < 1 || n > 8000 || !table)
		return;
	runs = calloc(n, sizeof(Run));
	if (!runs)
		return;
	for (int i = 0; i < n; i++)
	{
		int index = rec->runs[i].styleIndex;

		if (index < 0 || index >= rec->nStyles)
			index = 0;
		runs[i].start = rec->runs[i].startChar;
		runs[i].style.tsFont = (*table)[index].stFont;
		runs[i].style.tsFace = (*table)[index].stFace;
		runs[i].style.tsSize = (*table)[index].stSize;
		runs[i].style.tsColor = (*table)[index].stColor;
	}
	free(p->runs);
	p->runs = runs;
	p->nRuns = n;
	layout(hTE);
	updateSelRect(hTE);
}

// Replaces one of the routines of TextEdit: the routine at *addr goes in, and *addr gets the one that was there. The hooks of this
// TextEdit are kept for the application to read back and are not called, so the first call gives back NULL, the default.
void TECustomHook(short which, void** addr, TEHandle hTE)
{
	int slot = which >= 6 ? which - 2 : which;

	if (!hTE || !addr || which < 0 || which > 9 || which == 4 || which == 5)
		return;

	TEPrivate* p = privateOf(hTE);
	void* old = p->hooks[slot];

	p->hooks[slot] = *addr;
	*addr = old;
}

#pragma mark Boxes of text

// Draws the text in the box, justified, with the font of the port and no record.
// QUIRK: the box is erased first, all of it, in the background color of the port. The Text volume of Inside Macintosh only says that the
// text is drawn. Evidence: black-box observation on Mac OS X 10.14.4 i386 (tier 2): one character in a box that was painted before
// leaves nothing of the paint in the box, and all of it outside, whatever the justification.
// Test: tests/src/carbon_te_text_box_erases.c
void TETextBox(const void* text, SInt32 length, const Rect* box, SInt16 just)
{
	if (!text || !box || length < 0)
		return;

	GrafPtr port;
	Rect rect = *box;
	TEHandle h;

	GetPort(&port);
	h = TENew(&rect, &rect);
	if (!h)
		return;
	(*h)->just = just == teForceLeft ? teJustLeft : just;
	TESetText(text, length, h);
	(*h)->selStart = (*h)->selEnd = 0;

	PortState state;

	enter(h, &state);
	EraseRect(&rect);
	drawLines(h, &state, &rect, false);
	QDFlushPortBuffer((CGrafPtr) port, NULL);
	leave(&state);
	TEDispose(h);
}

#endif
