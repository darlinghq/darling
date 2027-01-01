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

// The Multilingual Text Engine (32-bit only). The text of an object is a CFAttributedString: each run carries its
// QuickDraw style (family, size, face, color) and the Core Text attributes made from it. Offsets count UTF-16 units.
// The text is laid out with Core Text and drawn into the port of the window (or the port given to TXNDraw()).
//
// The object does not install Carbon event handlers: the program passes events to TXNClick(), TXNKeyDown(),
// TXNIdle() and TXNUpdate(). Movies, pictures, sound, tabs, text services and printing are not there.

#ifndef __LP64__

#include <HIToolbox/MacTextEditor.h>
#include <HIToolbox/Appearance.h>
#include <HIToolbox/ControlDefinitions.h>
#include <HIToolbox/Controls.h>
#include <HIToolbox/HIView.h>
#include <HIToolbox/Scrap.h>
#include <AE/AEDataModel.h>
#include <HIServices/AXValue.h>
#include <Print/PMApplication.h>
#include <dlfcn.h>
#include <pthread.h>
#include "HIViewPrivate.h"
#include "HIObjectInternal.h"
#include "HIToolboxInternal.h"
#include <CarbonCore/MacErrors.h>
#include <CarbonCore/MixedModeCallable.h>
#include <limits.h>
#include <CoreText/CoreText.h>
#include <ATS/ATSUnicode.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum
{
	kObjectMagic = 'TXNo',
	kScrollBarSize = 15,
	kUndoLevels = 32,
	kDefaultMargin = 3
};

// The reference does not say what number a version of MLTE has; this is 1.5 as a NumVersion
static const TXNVersionValue kVersion = 0x01508000;

typedef struct CharStyle
{
	SInt16 family;
	SInt16 face;
	Fixed size;
	RGBColor color;
} CharStyle;

typedef struct Line
{
	CFIndex start, end, next;	// the characters shown are [start, end); the next line starts at next
	CGFloat top, height, ascent, width;
} TextLine;

typedef struct Snapshot
{
	CFAttributedStringRef text;
	CFIndex selStart, selEnd;
	TXNActionKey action;
	CFStringRef actionName;
} Snapshot;

typedef struct History
{
	Snapshot items[kUndoLevels];
	int count;
} History;

struct OpaqueTXNObject
{
	OSType magic;
	struct OpaqueTXNObject* next;
	CFMutableAttributedStringRef text;
	CFAttributedStringRef saved;		// what TXNRevert() brings back; NULL for an empty document
	CFIndex selStart, selEnd, anchor;
	TXNFrameOptions options;
	Rect frame;							// in the coordinates of the port
	SInt32 wrapWidth;					// of the destination rectangle of TXNSetRectBounds(); 0: that of the view
	WindowRef window;
	CGrafPtr port;
	ControlRef hScroll, vScroll;
	CGFloat scrollX, scrollY, goalX;

	CharStyle defaultStyle, typingStyle;
	TXNMacOSPreferredFontDescription* fontDefaults;
	ItemCount fontDefaultCount;
	bool hasTypingStyle;

	Boolean focused, scrollBarsAlways, caretOn;
	UInt32 lastBlink, lastClick;
	CFIndex lastClickOffset;

	Boolean readOnly, noUserIO, wrap, noDragAndDrop, noKeyboardSync, selectionOff;
	UInt32 justification;
	TXNMargins margins;
	long refCon;
	UniChar echo;						// 0: the text is shown as it is
	RGBColor background;

	History undo, redo;
	CFStringRef actionGroupName;
	unsigned actionGroupDepth;
	bool groupHasSnapshot;
	TXNActionNameMapperUPP actionNameMapper;
	void* actionNameData;
	TXNScrollInfoUPP scrollInfo;
	SInt32 scrollInfoRefCon;
	TXNLongRect destination;
	bool hasDestination;
	CFIndex typingAt;					// where typing goes on to join the last undo step, or -1
	ItemCount changeCount;
	ItemCount textActions, styleActions;
	CFMutableDictionaryRef actions;
	TXNCommandEventSupportOptions commandSupport;
	TXNContextualMenuSetupUPP menuSetup;
	void* menuSetupData;
	EventHandlerRef targetHandler;
	HIObjectRef eventTarget, accessible;
	HIViewRef view;
	CGColorRef viewBackground;
	DragRef dropDrag;
	CFIndex dropOffset;
	CFArrayRef spelling;
	CFMutableSetRef ignoredSpelling;
	bool liveSpelling, checkSpelling, publishAccessibility;
	PMPrintSession printSession;
	PMPageFormat pageFormat;
	PMPrintSettings printSettings;

	// The layout
	TextLine* lines;
	CFIndex nLines, lineCapacity;
	CGFloat* xs;						// the caret position of each offset from the left of its paragraph
	CGFloat contentWidth, contentHeight;
	bool layoutValid;
};

typedef struct OpaqueTXNObject Object;

static CharStyle g_defaultStyle;
static bool g_hasDefaultStyle;
static Object* g_objects;

static void redraw(Object* o);
static CFStringRef actionName(TXNActionKey action);
static void recordAction(Object* o, TXNActionKey action, CFStringRef name);
static void deleteTextObjectExtras(Object* o);
static void updateSpelling(Object* o);
bool _HIMLTESpellCheckingAvailable(void);
CFArrayRef _HIMLTECopyMisspelledRanges(CFStringRef text);

#pragma mark Styles

#define kStyleKey CFSTR("DarlingTXNStyle")

static CharStyle builtinStyle(void)
{
	CharStyle style = { 1, 0, 12 << 16, { 0, 0, 0 } };

	return style;
}

static CTFontRef copyFont(const CharStyle* style)
{
	CGFloat size = style->size / 65536.0;
	CTFontRef font = NULL;

	if (size <= 0)
		size = 12;
	if (style->family > 1)
	{
		Str255 name = { 0 };

		GetFontName(style->family, name);
		if (name[0])
		{
			CFStringRef family = CFStringCreateWithPascalString(NULL, name, kCFStringEncodingMacRoman);

			if (family)
			{
				font = CTFontCreateWithName(family, size, NULL);
				CFRelease(family);
			}
		}
	}
	if (!font)
		font = CTFontCreateUIFontForLanguage(style->family == 0 ? kCTFontUIFontSystem : kCTFontUIFontApplication, size, NULL);
	if (!font)
		font = CTFontCreateWithName(CFSTR("Helvetica"), size, NULL);

	CTFontSymbolicTraits traits = 0;

	if (style->face & bold)
		traits |= kCTFontTraitBold;
	if (style->face & italic)
		traits |= kCTFontTraitItalic;
	if (font && traits)
	{
		CTFontRef styled = CTFontCreateCopyWithSymbolicTraits(font, 0, NULL, traits, traits);

		if (styled)
		{
			CFRelease(font);
			font = styled;
		}
	}
	return font;
}

static CGColorRef copyColor(const RGBColor* color)
{
	return CGColorCreateGenericRGB(color->red / 65535.0, color->green / 65535.0, color->blue / 65535.0, 1);
}

static CFDictionaryRef copyAttributes(const CharStyle* style)
{
	CFMutableDictionaryRef attributes = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CTFontRef font = copyFont(style);
	CGColorRef color = copyColor(&style->color);
	CFDataRef data = CFDataCreate(NULL, (const UInt8*) style, sizeof(*style));

	if (font)
	{
		CFDictionarySetValue(attributes, kCTFontAttributeName, font);
		CFRelease(font);
	}
	CFDictionarySetValue(attributes, kCTForegroundColorAttributeName, color);
	CGColorRelease(color);
	CFDictionarySetValue(attributes, kStyleKey, data);
	CFRelease(data);
	if (style->face & underline)
	{
		int32_t single = 1;	// a single line
		CFNumberRef number = CFNumberCreate(NULL, kCFNumberSInt32Type, &single);

		CFDictionarySetValue(attributes, kCTUnderlineStyleAttributeName, number);
		CFRelease(number);
	}
	return attributes;
}

static CFIndex lengthOf(Object* o)
{
	return CFAttributedStringGetLength(o->text);
}

static UniChar charAt(Object* o, CFIndex i)
{
	return CFStringGetCharacterAtIndex(CFAttributedStringGetString(o->text), i);
}

// The style of the character at the offset; range, if given, receives the run it belongs to
static CharStyle styleAt(Object* o, CFIndex offset, CFRange* range)
{
	CharStyle style = o->defaultStyle;
	CFDataRef data = (CFDataRef) CFAttributedStringGetAttribute(o->text, offset, kStyleKey, range);

	if (data && CFDataGetLength(data) == sizeof(style))
		memcpy(&style, CFDataGetBytePtr(data), sizeof(style));
	return style;
}

// What text inserted at the offset looks like
static CharStyle insertionStyle(Object* o, CFIndex offset)
{
	CFIndex length = lengthOf(o);

	if (o->hasTypingStyle)
		return o->typingStyle;
	if (length == 0)
		return o->defaultStyle;
	if (offset > 0)
		offset--;
	return styleAt(o, offset < length ? offset : length - 1, NULL);
}

static void applyStyle(Object* o, CFRange range, const CharStyle* style)
{
	CFDictionaryRef attributes = copyAttributes(style);

	CFAttributedStringSetAttributes(o->text, range, attributes, true);
	CFRelease(attributes);
}

#pragma mark Geometry

static Object* objectOf(TXNObject object)
{
	for (Object* live = g_objects; live; live = live->next)
	{
		if (live == object)
			return live;
	}
	return NULL;
}

static void viewRect(Object* o, Rect* r)
{
	*r = o->frame;
	if (o->vScroll)
		r->right -= kScrollBarSize;
	if (o->hScroll)
		r->bottom -= kScrollBarSize;
}

static CGFloat textWidthAvailable(Object* o)
{
	Rect r;

	viewRect(o, &r);

	CGFloat width = (o->wrap && o->wrapWidth ? o->wrapWidth : r.right - r.left) - o->margins.leftMargin - o->margins.rightMargin;

	// (an object without a frame yet does not wrap)
	return width > 1 ? width : 0x7FFF;
}

static bool isBreak(UniChar c)
{
	return c == '\r' || c == '\n' || c == 0x2028 || c == 0x2029;
}

static CFIndex nextCharacter(Object* o, CFIndex i)
{
	CFRange r = CFStringGetRangeOfComposedCharactersAtIndex(CFAttributedStringGetString(o->text), i);

	if (charAt(o, i) == '\r' && i + 1 < lengthOf(o) && charAt(o, i + 1) == '\n')
		return i + 2;
	return r.location + r.length > i ? r.location + r.length : i + 1;
}

static CFIndex previousCharacter(Object* o, CFIndex i)
{
	if (i <= 0)
		return 0;
	if (i >= 2 && charAt(o, i - 1) == '\n' && charAt(o, i - 2) == '\r')
		return i - 2;
	return CFStringGetRangeOfComposedCharactersAtIndex(CFAttributedStringGetString(o->text), i - 1).location;
}

// The text of a range as it is shown: with the echo character in place of each character in echo mode
static CFAttributedStringRef copyShownText(Object* o, CFRange range)
{
	CFAttributedStringRef part = CFAttributedStringCreateWithSubstring(NULL, o->text, range);

	if (!part || !o->echo)
		return part;

	CFMutableAttributedStringRef masked = CFAttributedStringCreateMutableCopy(NULL, 0, part);
	CFStringRef one = CFStringCreateWithCharacters(NULL, &o->echo, 1);

	for (CFIndex i = 0; i < range.length; i++)
		CFAttributedStringReplaceString(masked, CFRangeMake(i, 1), one);
	CFRelease(one);
	CFRelease(part);
	return masked;
}

static CTLineRef copyLine(Object* o, CFRange range)
{
	CFAttributedStringRef part = copyShownText(o, range);

	if (!part)
		return NULL;

	CTLineRef line = CTLineCreateWithAttributedString(part);

	CFRelease(part);
	return line;
}

// Fills xs[start...end] with the caret positions of a paragraph set on one line
static void measureParagraph(Object* o, CFIndex start, CFIndex end)
{
	CFIndex length = end - start;
	CGFloat* x = o->xs + start;
	CTLineRef line = length ? copyLine(o, CFRangeMake(start, length)) : NULL;

	for (CFIndex i = 0; i <= length; i++)
		x[i] = -1;
	if (line)
	{
		CFArrayRef runs = CTLineGetGlyphRuns(line);

		for (CFIndex r = 0; r < CFArrayGetCount(runs); r++)
		{
			CTRunRef run = (CTRunRef) CFArrayGetValueAtIndex(runs, r);

			for (CFIndex g = 0; g < CTRunGetGlyphCount(run); g++)
			{
				CGPoint position;
				CFIndex index;

				CTRunGetPositions(run, CFRangeMake(g, 1), &position);
				CTRunGetStringIndices(run, CFRangeMake(g, 1), &index);
				if (index >= 0 && index < length && (x[index] < 0 || position.x < x[index]))
					x[index] = position.x;
			}
		}
		x[length] = CTLineGetTypographicBounds(line, NULL, NULL, NULL);
		CFRelease(line);
	}
	else
		x[length] = 0;
	// Offsets without a glyph of their own are where the next one is
	for (CFIndex i = length - 1; i >= 0; i--)
	{
		if (x[i] < 0)
			x[i] = x[i + 1];
	}
}

static void lineMetrics(Object* o, TextLine* line)
{
	CGFloat ascent = 0, descent = 0;
	CFIndex length = lengthOf(o), i = line->start;

	do
	{
		CharStyle style = i < length ? styleAt(o, i, NULL) : insertionStyle(o, i);
		CFRange run = CFRangeMake(i, 1);

		if (i < length)
			styleAt(o, i, &run);

		CTFontRef font = copyFont(&style);

		if (font)
		{
			CGFloat a = CTFontGetAscent(font), d = CTFontGetDescent(font) + CTFontGetLeading(font);

			if (a > ascent)
				ascent = a;
			if (d > descent)
				descent = d;
			CFRelease(font);
		}
		i = run.location + run.length;
	} while (i < line->end);
	line->ascent = (CGFloat) (int) (ascent + 0.999);
	line->height = line->ascent + (CGFloat) (int) (descent + 0.999);
}

static void addLine(Object* o, CFIndex start, CFIndex end, CFIndex next)
{
	if (o->nLines == o->lineCapacity)
	{
		CFIndex capacity = o->lineCapacity ? o->lineCapacity * 2 : 16;
		TextLine* lines = realloc(o->lines, capacity * sizeof(TextLine));

		if (!lines)
			return;
		o->lines = lines;
		o->lineCapacity = capacity;
	}

	TextLine* line = &o->lines[o->nLines++];

	line->start = start;
	line->end = end;
	line->next = next;
	line->width = o->xs[end] - o->xs[start];
	lineMetrics(o, line);
	line->top = o->contentHeight;
	o->contentHeight += line->height;
	if (line->width > o->contentWidth)
		o->contentWidth = line->width;
}

static void layout(Object* o)
{
	if (o->layoutValid)
		return;

	CFIndex length = lengthOf(o), start = 0;
	CGFloat width = textWidthAvailable(o);
	CGFloat* xs = realloc(o->xs, (length + 1) * sizeof(CGFloat));

	if (!xs)
		return;
	o->xs = xs;
	o->nLines = 0;
	o->contentWidth = o->contentHeight = 0;
	for (;;)
	{
		CFIndex end = start, next;

		while (end < length && !isBreak(charAt(o, end)))
			end++;
		next = end < length ? nextCharacter(o, end) : end;
		measureParagraph(o, start, end);
		for (CFIndex i = end + 1; i < next; i++)
			o->xs[i] = o->xs[end];

		CFIndex lineStart = start;

		while (o->wrap && lineStart < end)
		{
			CFIndex i = lineStart, breakAt = lineStart;

			while (i < end)
			{
				CFIndex after = nextCharacter(o, i);
				UniChar c = charAt(o, i);
				bool space = c == ' ' || c == '\t';

				// (spaces at the end of a line may hang past it)
				if (!space && i > lineStart && o->xs[after] - o->xs[lineStart] > width)
					break;
				if (space)
					breakAt = after;
				i = after;
			}
			if (i >= end)
				break;
			if (breakAt > lineStart)
				i = breakAt;
			addLine(o, lineStart, i, i);
			lineStart = i;
		}
		addLine(o, lineStart, end, next);
		if (end >= length)
			break;
		start = next;
	}
	o->layoutValid = true;
}

static CFIndex lineOfOffset(Object* o, CFIndex offset)
{
	CFIndex low = 0, high = o->nLines - 1;

	while (low < high)
	{
		CFIndex middle = (low + high + 1) / 2;

		if (o->lines[middle].start <= offset)
			low = middle;
		else
			high = middle - 1;
	}
	return low;
}

// The left edge of a line in the coordinates of the port
static CGFloat lineLeft(Object* o, const TextLine* line)
{
	Rect r;
	CGFloat room = textWidthAvailable(o) - line->width, shift = 0;

	viewRect(o, &r);
	if (room > 0 && o->justification == kTXNFlushRight)
		shift = room;
	else if (room > 0 && o->justification == kTXNCenter)
		shift = (CGFloat) (int) (room / 2);
	return r.left + o->margins.leftMargin + shift - o->scrollX;
}

static CGFloat lineTop(Object* o, const TextLine* line)
{
	Rect r;

	viewRect(o, &r);
	return r.top + o->margins.topMargin + line->top - o->scrollY;
}

static CGPoint caretPoint(Object* o, CFIndex offset, CFIndex* lineIndex)
{
	layout(o);
	if (!o->layoutValid)
		return CGPointZero;

	CFIndex n = lineOfOffset(o, offset);
	const TextLine* line = &o->lines[n];

	if (lineIndex)
		*lineIndex = n;
	if (offset > line->end)
		offset = line->end;
	return CGPointMake(lineLeft(o, line) + o->xs[offset] - o->xs[line->start], lineTop(o, line));
}

// The offset of the caret position of a line nearest to x
static CFIndex offsetInLine(Object* o, CFIndex n, CGFloat x)
{
	const TextLine* line = &o->lines[n];
	CGFloat left = lineLeft(o, line);
	CFIndex i = line->start;

	while (i < line->end)
	{
		CFIndex after = nextCharacter(o, i);

		if (x < left + (o->xs[i] + o->xs[after]) / 2 - o->xs[line->start])
			break;
		i = after;
	}
	// The end of a wrapped line is the start of the next one, which would put the caret there
	if (i == line->end && line->next == line->end && n + 1 < o->nLines && i > line->start)
		i = previousCharacter(o, i);
	return i;
}

static CFIndex offsetAt(Object* o, CGFloat x, CGFloat y)
{
	layout(o);
	if (!o->layoutValid)
		return 0;

	CFIndex n = 0;

	while (n + 1 < o->nLines && y >= lineTop(o, &o->lines[n + 1]))
		n++;
	return offsetInLine(o, n, x);
}

#pragma mark Scrolling and drawing

static CGFloat scrollableWidth(Object* o)
{
	if (o->wrap && o->wrapWidth)
		return o->wrapWidth;
	return o->contentWidth + o->margins.leftMargin + o->margins.rightMargin + 1;
}

static void clampScroll(Object* o)
{
	Rect r;

	layout(o);
	viewRect(o, &r);

	CGFloat maxY = o->contentHeight + o->margins.topMargin + o->margins.bottomMargin - (r.bottom - r.top);
	CGFloat maxX = o->wrap && !o->wrapWidth ? 0 : scrollableWidth(o) - (r.right - r.left);

	if (o->scrollY > maxY)
		o->scrollY = maxY;
	if (o->scrollY < 0)
		o->scrollY = 0;
	if (o->scrollX > maxX)
		o->scrollX = maxX;
	if (o->scrollX < 0)
		o->scrollX = 0;
}

static void notifyScrollInfo(Object* o)
{
	if (!o->scrollInfo)
		return;
	Rect view;
	viewRect(o, &view);
	SInt32 x = o->scrollX, y = o->scrollY;
	CGFloat width = o->wrap && !o->wrapWidth ? 0 : scrollableWidth(o) - (view.right - view.left);
	CGFloat height = o->contentHeight + o->margins.topMargin + o->margins.bottomMargin - (view.bottom - view.top);
	TXNScrollInfoUPP callback = o->scrollInfo;
	SInt32 refCon = o->scrollInfoRefCon;

	InvokeTXNScrollInfoUPP(x, fmax(0, width), kTXNHorizontal, refCon, callback);
	InvokeTXNScrollInfoUPP(y, fmax(0, height), kTXNVertical, refCon, callback);
}

static void updateScrollBar(Object* o, ControlRef bar, CGFloat content, CGFloat view, CGFloat value)
{
	if (!bar)
		return;

	SInt32 maximum = content > view ? (SInt32) (content - view) : 0;

	SetControl32BitMaximum(bar, maximum);
	SetControlViewSize(bar, (SInt32) view);
	SetControl32BitValue(bar, (SInt32) value);
	HiliteControl(bar, maximum > 0 && (o->focused || o->scrollBarsAlways) ? 0 : 255);
}

static void syncScrollBars(Object* o)
{
	Rect r;

	clampScroll(o);
	viewRect(o, &r);
	updateScrollBar(o, o->vScroll, o->contentHeight + o->margins.topMargin + o->margins.bottomMargin, r.bottom - r.top, o->scrollY);
	updateScrollBar(o, o->hScroll, scrollableWidth(o), r.right - r.left, o->scrollX);
}

static void drawText(Object* o, CGContextRef context, const HIRect* clip, TXNDrawItems items)
{
	layout(o);
	Rect view;
	viewRect(o, &view);
	CGContextSaveGState(context);
	CGRect area = CGRectMake(view.left, view.top, view.right - view.left, view.bottom - view.top);

	CGContextClipToRect(context, area);
	if (clip)
		CGContextClipToRect(context, *clip);
	if (o->viewBackground)
		CGContextSetFillColorWithColor(context, o->viewBackground);
	else
		CGContextSetRGBFillColor(context, o->background.red / 65535.0, o->background.green / 65535.0, o->background.blue / 65535.0, 1);
	CGContextFillRect(context, area);

	bool showSelection = (items & kTXNDrawItemTextAndSelectionMask) && !o->selectionOff && o->selStart != o->selEnd &&
		(o->focused || !(o->options & kTXNDontDrawSelectionWhenInactiveMask));

	for (CFIndex n = 0; o->layoutValid && n < o->nLines; n++)
	{
		const TextLine* line = &o->lines[n];
		CGFloat top = lineTop(o, line), left = lineLeft(o, line);

		if (top + line->height < view.top || top > view.bottom)
			continue;
		if (showSelection && o->selStart < line->next && o->selEnd > line->start)
		{
			CFIndex a = o->selStart > line->start ? o->selStart : line->start;
			CFIndex b = o->selEnd < line->end ? o->selEnd : line->end;
			CGFloat x0 = left + o->xs[a > line->end ? line->end : a] - o->xs[line->start];
			CGFloat x1 = o->selEnd > line->end ? view.right : left + o->xs[b] - o->xs[line->start];

			if (o->focused)
				CGContextSetRGBFillColor(context, 0.7, 0.84, 1, 1);
			else
				CGContextSetRGBFillColor(context, 0.82, 0.82, 0.82, 1);
			CGContextFillRect(context, CGRectMake(x0, top, x1 - x0, line->height));
		}
		if (o->liveSpelling && o->spelling)
		{
			CGContextSetRGBFillColor(context, 0.8, 0, 0, 1);
			for (CFIndex i = 0; i < CFArrayGetCount(o->spelling); i++)
			{
				CFRange range;
				if (!AXValueGetValue(CFArrayGetValueAtIndex(o->spelling, i), kAXValueCFRangeType, &range))
					continue;
				CFIndex start = range.location > line->start ? range.location : line->start;
				CFIndex end = range.location + range.length < line->end ? range.location + range.length : line->end;
				if (start < end)
				{
					CGFloat x = left + o->xs[start] - o->xs[line->start];
					CGContextFillRect(context, CGRectMake(x, top + line->ascent + 1, o->xs[end] - o->xs[start], 1));
				}
			}
		}
		if (line->end > line->start)
		{
			CTLineRef shown = copyLine(o, CFRangeMake(line->start, line->end - line->start));

			if (shown)
			{
				CGContextSetTextMatrix(context, CGAffineTransformMakeScale(1, -1));
				CGContextSetTextPosition(context, left, top + line->ascent);
				CTLineDraw(shown, context);
				CFRelease(shown);
			}
		}
	}
	if ((items & kTXNDrawItemTextAndSelectionMask) && o->focused && o->caretOn && !o->selectionOff && !o->readOnly && o->selStart == o->selEnd && o->layoutValid)
	{
		CFIndex n;
		CGPoint p = caretPoint(o, o->selStart, &n);

		CGContextSetRGBFillColor(context, 0, 0, 0, 1);
		CGContextFillRect(context, CGRectMake(p.x, p.y, 1, o->lines[n].height));
	}
	if (o->dropDrag && o->layoutValid)
	{
		CFIndex line;
		CGPoint point = caretPoint(o, o->dropOffset, &line);
		CGContextSetRGBFillColor(context, 0.15, 0.4, 0.8, 1);
		CGContextFillRect(context, CGRectMake(point.x, point.y, 2, o->lines[line].height));
	}
	CGContextRestoreGState(context);
}

static OSStatus drawInPort(Object* o, CGrafPtr port, const HIRect* clip, TXNDrawItems items)
{
	if (items & (kTXNDrawItemTextMask | kTXNDrawItemTextAndSelectionMask))
	{
		if (!port)
			return paramErr;
		CGContextRef context = NULL;
		OSStatus status = QDBeginCGContext(port, &context);
		if (status != noErr)
			return status;
		Rect bounds;
		GetPortBounds(port, &bounds);
		CGContextSaveGState(context);
		CGContextTranslateCTM(context, 0, bounds.bottom - bounds.top);
		CGContextScaleCTM(context, 1, -1);
		drawText(o, context, clip, items);
		CGContextRestoreGState(context);
		QDEndCGContext(port, &context);
	}
	if (items & kTXNDrawItemScrollbarsMask)
	{
		if (o->vScroll)
			Draw1Control(o->vScroll);
		if (o->hScroll)
			Draw1Control(o->hScroll);
	}
	return noErr;
}

static void redraw(Object* o)
{
	if (o->checkSpelling)
		updateSpelling(o);
	if (o->view)
	{
		HIViewSetNeedsDisplay(o->view, true);
		return;
	}
	if (!o->port || (o->window && !IsWindowVisible(o->window)))
		return;
	syncScrollBars(o);
	drawInPort(o, o->port, NULL, kTXNDrawItemAllMask);
}

static void scrollToOffset(Object* o, CFIndex offset)
{
	Rect r;
	CFIndex n;
	CGPoint p;

	layout(o);
	if (!o->layoutValid)
		return;
	viewRect(o, &r);
	p = caretPoint(o, offset, &n);

	CGFloat height = o->lines[n].height;

	if (p.y + height > r.bottom)
		o->scrollY += p.y + height - r.bottom;
	p = caretPoint(o, offset, &n);
	if (p.y < r.top)
		o->scrollY -= r.top - p.y;
	if (!o->wrap || o->wrapWidth)
	{
		if (p.x + 1 > r.right)
			o->scrollX += p.x + 1 - r.right;
		p = caretPoint(o, offset, &n);
		if (p.x < r.left)
			o->scrollX -= r.left - p.x;
	}
	clampScroll(o);
}

static void placeScrollBars(Object* o)
{
	Rect r;

	viewRect(o, &r);

	short corner = (o->options & kTXNDrawGrowIconMask) && !(o->vScroll && o->hScroll) ? kScrollBarSize : 0;

	if (o->vScroll)
	{
		MoveControl(o->vScroll, r.right, o->frame.top);
		SizeControl(o->vScroll, kScrollBarSize, r.bottom - o->frame.top - (o->hScroll ? 0 : corner));
	}
	if (o->hScroll)
	{
		MoveControl(o->hScroll, o->frame.left, r.bottom);
		SizeControl(o->hScroll, r.right - o->frame.left - (o->vScroll ? 0 : corner), kScrollBarSize);
	}
}

static void createScrollBars(Object* o)
{
	Rect empty = { 0, 0, kScrollBarSize, kScrollBarSize };

	if (!o->window)
		return;
	if ((o->options & kTXNWantVScrollBarMask) && !o->vScroll)
		o->vScroll = NewControl(o->window, &empty, (ConstStr255Param) "", true, 0, 0, 0, kControlScrollBarProc, (SInt32) o);
	if ((o->options & kTXNWantHScrollBarMask) && !o->hScroll)
		o->hScroll = NewControl(o->window, &empty, (ConstStr255Param) "", true, 0, 0, 0, kControlScrollBarProc, (SInt32) o);
	placeScrollBars(o);
}

static void disposeScrollBars(Object* o)
{
	if (o->vScroll)
		DisposeControl(o->vScroll);
	if (o->hScroll)
		DisposeControl(o->hScroll);
	o->vScroll = o->hScroll = NULL;
}

static void setFrame(Object* o, const Rect* frame)
{
	o->frame = *frame;
	o->layoutValid = false;
	placeScrollBars(o);
	redraw(o);
}

#pragma mark Changing the text

static void freeSnapshot(Snapshot* s)
{
	CFRelease(s->text);
	if (s->actionName)
		CFRelease(s->actionName);
}

static void clearHistory(History* history)
{
	for (int i = 0; i < history->count; i++)
		freeSnapshot(&history->items[i]);
	history->count = 0;
}

static bool pushSnapshot(Object* o, History* history, TXNActionKey action, CFStringRef name)
{
	Snapshot s = { CFAttributedStringCreateCopy(NULL, o->text), o->selStart, o->selEnd, action, NULL };

	if (!s.text)
		return false;
	if (name)
		s.actionName = CFRetain(name);
	if (history->count == kUndoLevels)
	{
		freeSnapshot(&history->items[0]);
		memmove(history->items, history->items + 1, (kUndoLevels - 1) * sizeof(Snapshot));
		history->count--;
	}
	history->items[history->count++] = s;
	return true;
}

// Called before a change the user can undo
static void willChange(Object* o, TXNActionKey action)
{
	if (!o->groupHasSnapshot)
	{
		bool saved = pushSnapshot(o, &o->undo, action, o->actionGroupName);
		o->groupHasSnapshot = saved && o->actionGroupDepth != 0;
	}
	clearHistory(&o->redo);
	o->typingAt = -1;
}

static void didChange(Object* o)
{
	o->layoutValid = false;
	o->changeCount++;
	o->checkSpelling = o->liveSpelling;
	if (o->publishAccessibility)
		AXNotificationHIObjectNotify(CFSTR("AXValueChanged"), o->view ? (HIObjectRef) o->view : o->accessible, 0);
}

static void setSelection(Object* o, CFIndex start, CFIndex end)
{
	o->selStart = o->anchor = start;
	o->selEnd = end;
	o->hasTypingStyle = false;
	o->typingAt = -1;
	o->goalX = -1;
	o->caretOn = true;
	if (o->publishAccessibility)
		AXNotificationHIObjectNotify(CFSTR("AXSelectedTextChanged"), o->view ? (HIObjectRef) o->view : o->accessible, 0);
}

static void setWholeText(Object* o, CFAttributedStringRef text)
{
	CFAttributedStringReplaceAttributedString(o->text, CFRangeMake(0, lengthOf(o)), text);
}

// Replaces a range with a string in the given style
static void replaceText(Object* o, CFIndex start, CFIndex end, CFStringRef string, const CharStyle* style)
{
	CharStyle chosen = style ? *style : insertionStyle(o, start);
	CFIndex length = CFStringGetLength(string);

	CFAttributedStringReplaceString(o->text, CFRangeMake(start, end - start), string);
	if (length)
		applyStyle(o, CFRangeMake(start, length), &chosen);
	didChange(o);
}

// The string without line breaks, for an object of a single line
static CFStringRef copyFiltered(Object* o, CFStringRef string)
{
	if (!(o->options & kTXNSingleLineOnlyMask))
		return CFStringCreateCopy(NULL, string);

	CFMutableStringRef filtered = CFStringCreateMutableCopy(NULL, 0, string);

	for (CFIndex i = CFStringGetLength(filtered) - 1; i >= 0; i--)
	{
		if (isBreak(CFStringGetCharacterAtIndex(filtered, i)))
			CFStringDelete(filtered, CFRangeMake(i, 1));
	}
	return filtered;
}

// A change by the user at the selection
static void editSelection(Object* o, CFStringRef string, TXNActionKey action)
{
	CFStringRef filtered = copyFiltered(o, string);
	CharStyle style = insertionStyle(o, o->selStart);
	bool typing = action == kTXNTypingAction;
	if (!filtered)
		return;
	recordAction(o, action, NULL);
	CFIndex length = CFStringGetLength(filtered);

	if (!typing || o->typingAt != o->selStart || o->selStart != o->selEnd)
		willChange(o, action);
	else
		clearHistory(&o->redo);
	replaceText(o, o->selStart, o->selEnd, filtered, &style);

	CFIndex caret = o->selStart + length;

	setSelection(o, caret, caret);
	if (typing)
		o->typingAt = caret;
	CFRelease(filtered);
	scrollToOffset(o, caret);
	redraw(o);
}

static CFStringRef copyDecoded(const void* bytes, ByteCount size, TXNDataType type)
{
	if (type == kTXNUnicodeTextData)
		return CFStringCreateWithCharacters(NULL, bytes, size / sizeof(UniChar));
	return CFStringCreateWithBytes(NULL, bytes, size, kCFStringEncodingMacRoman, false);
}

// The bytes of a range of the text in the given type
static CFDataRef copyEncoded(Object* o, CFRange range, TXNDataType type)
{
	CFStringRef string = CFStringCreateWithSubstring(NULL, CFAttributedStringGetString(o->text), range);
	CFDataRef data = NULL;

	if (type == kTXNUnicodeTextData)
	{
		UniChar* characters = malloc(range.length * sizeof(UniChar) + 1);

		if (characters)
		{
			CFStringGetCharacters(string, CFRangeMake(0, range.length), characters);
			data = CFDataCreate(NULL, (const UInt8*) characters, range.length * sizeof(UniChar));
			free(characters);
		}
	}
	else if (type == kTXNTextData)
		data = CFStringCreateExternalRepresentation(NULL, string, kCFStringEncodingMacRoman, '?');
	CFRelease(string);
	return data;
}

// The range that two offsets of a call name
static OSStatus rangeOf(Object* o, TXNOffset start, TXNOffset end, CFRange* range)
{
	TXNOffset length = lengthOf(o);

	if (start == kTXNUseCurrentSelection || end == kTXNUseCurrentSelection)
	{
		*range = CFRangeMake(o->selStart, o->selEnd - o->selStart);
		return noErr;
	}
	if (start > length)
		start = length;
	if (end > length)
		end = length;
	if (start > end)
		return paramErr;
	*range = CFRangeMake(start, end - start);
	return noErr;
}

#pragma mark Lifecycle

OSStatus TXNInitTextension(const TXNMacOSPreferredFontDescription iDefaultFonts[], ItemCount iCountDefaultFonts, TXNInitOptions iUsageFlags)
{
	g_defaultStyle = builtinStyle();
	g_hasDefaultStyle = true;
	if (iDefaultFonts && iCountDefaultFonts > 0)
	{
		const TXNMacOSPreferredFontDescription* font = &iDefaultFonts[0];

		if (font->fontID > 0 && font->fontID <= 0x7FFF)
			g_defaultStyle.family = (SInt16) font->fontID;
		if (font->pointSize > 0)
			g_defaultStyle.size = font->pointSize;
		g_defaultStyle.face = font->fontStyle;
	}
	return noErr;
}

void TXNTerminateTextension(void)
{
	g_hasDefaultStyle = false;
}

TXNVersionValue TXNVersionInformation(TXNFeatureBits* oFeatureFlags)
{
	// The text is Unicode; the object does not take Carbon events by itself
	if (oFeatureFlags)
		*oFeatureFlags = kTXNWillDefaultToATSUIMask;
	return kVersion;
}

static Object* newObject(TXNFrameOptions options)
{
	Object* o = calloc(1, sizeof(Object));

	if (!o)
		return NULL;
	o->text = CFAttributedStringCreateMutable(NULL, 0);
	if (!o->text)
	{
		free(o);
		return NULL;
	}
	o->actions = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	if (!o->actions)
	{
		CFRelease(o->text);
		free(o);
		return NULL;
	}
	o->magic = kObjectMagic;
	o->next = g_objects;
	g_objects = o;
	o->options = options;
	o->defaultStyle = g_hasDefaultStyle ? g_defaultStyle : builtinStyle();
	o->readOnly = (options & kTXNReadOnlyMask) != 0;
	o->selectionOff = (options & kTXNNoSelectionMask) != 0;
	o->noKeyboardSync = (options & kTXNNoKeyboardSyncMask) != 0;
	o->noDragAndDrop = (options & kTXNDisableDragAndDropMask) != 0;
	// The reference does not state the default: lines wrap unless there is a way to scroll to their ends
	o->wrap = (options & kTXNAlwaysWrapAtViewEdgeMask) || !(options & (kTXNWantHScrollBarMask | kTXNSingleLineOnlyMask));
	o->margins.topMargin = o->margins.leftMargin = o->margins.bottomMargin = o->margins.rightMargin = kDefaultMargin;
	o->background.red = o->background.green = o->background.blue = 0xFFFF;
	o->typingAt = -1;
	o->goalX = -1;
	o->lastClickOffset = -1;
	o->caretOn = true;
	return o;
}

static void attach(Object* o, WindowRef window)
{
	disposeScrollBars(o);
	o->window = window;
	o->port = window ? GetWindowPort(window) : NULL;
	createScrollBars(o);
}

// The contents of a file of plain or Unicode text
static OSStatus loadFile(Object* o, const FSSpec* spec, TXNFileType type)
{
	FSRef ref;
	UInt8 path[1024];
	OSStatus status = FSpMakeFSRef(spec, &ref);

	if (status == noErr)
		status = FSRefMakePath(&ref, path, sizeof(path));
	if (status != noErr)
		return status;

	FILE* file = fopen((const char*) path, "rb");
	CFMutableDataRef data = CFDataCreateMutable(NULL, 0);
	char buffer[4096];
	size_t n;

	if (!file)
	{
		CFRelease(data);
		return fnfErr;
	}
	while ((n = fread(buffer, 1, sizeof(buffer), file)) > 0)
		CFDataAppendBytes(data, (const UInt8*) buffer, n);
	status = ferror(file) ? ioErr : noErr;
	fclose(file);
	if (status == noErr)
	{
		CFStringRef string = CFStringCreateWithBytes(NULL, CFDataGetBytePtr(data), CFDataGetLength(data),
			type == kTXNUnicodeTextFile ? kCFStringEncodingUTF16 : kCFStringEncodingMacRoman, type == kTXNUnicodeTextFile);

		if (string)
		{
			replaceText(o, 0, lengthOf(o), string, &o->defaultStyle);
			CFRelease(string);
		}
		else
			status = paramErr;
	}
	CFRelease(data);
	return status;
}

OSStatus TXNNewObject(const FSSpec* iFileSpec, WindowRef iWindow, const Rect* iFrame, TXNFrameOptions iFrameOptions,
	TXNFrameType iFrameType, TXNFileType iFileType, TXNPermanentTextEncodingType iPermanentEncoding, TXNObject* oTXNObject,
	TXNFrameID* oTXNFrameID, TXNObjectRefcon iRefCon)
{
	if (!oTXNObject)
		return paramErr;
	*oTXNObject = NULL;
	if (iFileSpec && iFileType != kTXNTextFile && iFileType != kTXNUnicodeTextFile)
		return paramErr;

	Object* o = newObject(iFrameOptions);

	if (!o)
		return memFullErr;
	o->refCon = (long) iRefCon;
	if (iFrame)
		o->frame = *iFrame;
	else if (iWindow)
		GetWindowPortBounds(iWindow, &o->frame);
	if (iFileSpec)
	{
		OSStatus status = loadFile(o, iFileSpec, iFileType);

		if (status != noErr)
		{
			TXNDeleteObject(o);
			return status;
		}
		o->saved = CFAttributedStringCreateCopy(NULL, o->text);
		o->changeCount = 0;
	}
	attach(o, iWindow);
	*oTXNObject = o;
	if (oTXNFrameID)
		*oTXNFrameID = 1;
	if (iWindow && (iFrameOptions & kTXNShowWindowMask))
		ShowWindow(iWindow);
	redraw(o);
	return noErr;
}

static Rect rectOfHIRect(const HIRect* r)
{
	Rect out = { (short) r->origin.y, (short) r->origin.x, (short) (r->origin.y + r->size.height), (short) (r->origin.x + r->size.width) };

	return out;
}

OSStatus TXNCreateObject(const HIRect* iFrameRect, TXNFrameOptions iFrameOptions, TXNObject* oTXNObject)
{
	if (!iFrameRect || !oTXNObject)
		return paramErr;
	*oTXNObject = newObject(iFrameOptions);
	if (!*oTXNObject)
		return memFullErr;
	(*oTXNObject)->frame = rectOfHIRect(iFrameRect);
	return noErr;
}

void TXNDeleteObject(TXNObject iTXNObject)
{
	Object* o = objectOf(iTXNObject);

	if (!o)
		return;
	Object** link = &g_objects;
	while (*link != o)
		link = &(*link)->next;
	*link = o->next;
	deleteTextObjectExtras(o);
	disposeScrollBars(o);
	clearHistory(&o->undo);
	clearHistory(&o->redo);
	if (o->saved)
		CFRelease(o->saved);
	if (o->actionGroupName)
		CFRelease(o->actionGroupName);
	CFRelease(o->text);
	free(o->lines);
	free(o->xs);
	free(o->fontDefaults);
	o->magic = 0;
	free(o);
}

OSStatus TXNAttachObjectToWindowRef(TXNObject iTXNObject, WindowRef iWindowRef)
{
	Object* o = objectOf(iTXNObject);

	if (!o || !iWindowRef)
		return paramErr;
	attach(o, iWindowRef);
	redraw(o);
	return noErr;
}

OSStatus TXNAttachObjectToWindow(TXNObject iTXNObject, GWorldPtr iWindow, Boolean iIsActualWindow)
{
	Object* o = objectOf(iTXNObject);

	if (!o || !iWindow)
		return paramErr;
	if (iIsActualWindow)
		return TXNAttachObjectToWindowRef(o, GetWindowFromPort((CGrafPtr) iWindow));
	attach(o, NULL);
	o->port = (CGrafPtr) iWindow;
	redraw(o);
	return noErr;
}

Boolean TXNIsObjectAttachedToWindow(TXNObject iTXNObject)
{
	Object* o = objectOf(iTXNObject);

	return o && o->window;
}

WindowRef TXNGetWindowRef(TXNObject iTXNObject)
{
	Object* o = objectOf(iTXNObject);

	return o ? o->window : NULL;
}

void TXNSetFrameBounds(TXNObject iTXNObject, SInt32 iTop, SInt32 iLeft, SInt32 iBottom, SInt32 iRight, TXNFrameID iTXNFrameID)
{
	Object* o = objectOf(iTXNObject);
	Rect frame = { (short) iTop, (short) iLeft, (short) iBottom, (short) iRight };

	if (o)
		setFrame(o, &frame);
}

void TXNResizeFrame(TXNObject iTXNObject, UInt32 iWidth, UInt32 iHeight, TXNFrameID iTXNFrameID)
{
	Object* o = objectOf(iTXNObject);

	if (!o)
		return;

	Rect frame = o->frame;

	frame.right = (short) (frame.left + iWidth);
	frame.bottom = (short) (frame.top + iHeight);
	o->wrapWidth = 0; // the call resizes the destination rectangle as well
	o->hasDestination = false;
	setFrame(o, &frame);
}

void TXNGetViewRect(TXNObject iTXNObject, Rect* oViewRect)
{
	Object* o = objectOf(iTXNObject);

	if (o && oViewRect)
		viewRect(o, oViewRect);
}

void TXNSetViewRect(TXNObject iTXNObject, const Rect* iViewRect)
{
	Object* o = objectOf(iTXNObject);

	if (!o || !iViewRect)
		return;

	Rect frame = *iViewRect;

	if (o->vScroll)
		frame.right += kScrollBarSize;
	if (o->hScroll)
		frame.bottom += kScrollBarSize;
	setFrame(o, &frame);
}

// There is no separate destination rectangle here: only its width is kept, as the width that lines wrap at (when the object
// wraps) until the next call gives another (an inference) or TXNResizeFrame() resizes it; its position and height are ignored.
// The scroll bars are moved whatever iUpdate says; it decides about the drawing.
void TXNSetRectBounds(TXNObject iTXNObject, const Rect* iViewRect, const TXNLongRect* iDestinationRect, Boolean iUpdate)
{
	Object* o = objectOf(iTXNObject);

	if (!o)
		return;
	if (iViewRect)
		o->frame = *iViewRect; // (the scroll bars are inside it, Multilingual Text Engine Reference)
	if (iDestinationRect)
	{
		SInt64 width = (SInt64) iDestinationRect->right - iDestinationRect->left;
		o->destination = *iDestinationRect;
		o->hasDestination = true;
		o->wrapWidth = width > INT32_MAX ? INT32_MAX : width > 0 ? width : 0;
	}
	o->layoutValid = false;
	placeScrollBars(o);
	if (iUpdate)
		redraw(o);
}

#pragma mark Data and selection

// A change by the program: it is not one the user can undo, and what was there to undo no longer fits
static void programReplace(Object* o, CFRange range, CFStringRef string, bool current)
{
	CFStringRef filtered = copyFiltered(o, string);
	CFIndex length = CFStringGetLength(filtered), end = range.location + range.length;
	CFIndex start = o->selStart, stop = o->selEnd;

	replaceText(o, range.location, end, filtered, NULL);
	CFRelease(filtered);
	clearHistory(&o->undo);
	clearHistory(&o->redo);
	if (current || (start >= range.location && stop <= end))
		start = stop = range.location + length;
	else
	{
		if (start >= end)
			start += length - range.length;
		else if (start > range.location)
			start = range.location;
		if (stop >= end)
			stop += length - range.length;
		else if (stop > range.location)
			stop = range.location + length;
	}
	setSelection(o, start, stop);
	redraw(o);
}

OSStatus TXNSetData(TXNObject iTXNObject, TXNDataType iDataType, const void* iDataPtr, ByteCount iDataSize,
	TXNOffset iStartOffset, TXNOffset iEndOffset)
{
	Object* o = objectOf(iTXNObject);
	CFRange range;

	if (!o || (!iDataPtr && iDataSize) || (iDataType != kTXNTextData && iDataType != kTXNUnicodeTextData))
		return paramErr;

	OSStatus status = rangeOf(o, iStartOffset, iEndOffset, &range);

	if (status != noErr)
		return status;

	CFStringRef string = iDataSize ? copyDecoded(iDataPtr, iDataSize, iDataType) : CFSTR("");

	if (!string)
		return paramErr;
	programReplace(o, range, string, iStartOffset == kTXNUseCurrentSelection || iEndOffset == kTXNUseCurrentSelection);
	CFRelease(string);
	return noErr;
}

OSStatus TXNGetDataEncoded(TXNObject iTXNObject, TXNOffset iStartOffset, TXNOffset iEndOffset, Handle* oDataHandle, TXNDataType iEncoding)
{
	Object* o = objectOf(iTXNObject);
	CFRange range;

	if (!o || !oDataHandle || (iEncoding != kTXNTextData && iEncoding != kTXNUnicodeTextData))
		return paramErr;
	*oDataHandle = NULL;

	OSStatus status = rangeOf(o, iStartOffset, iEndOffset, &range);

	if (status != noErr)
		return status;

	CFDataRef data = copyEncoded(o, range, iEncoding);

	if (!data)
		return memFullErr;

	Handle handle = NewHandle(CFDataGetLength(data));

	if (handle)
		memcpy(*handle, CFDataGetBytePtr(data), CFDataGetLength(data));
	CFRelease(data);
	*oDataHandle = handle;
	return handle ? noErr : memFullErr;
}

OSStatus TXNGetData(TXNObject iTXNObject, TXNOffset iStartOffset, TXNOffset iEndOffset, Handle* oDataHandle)
{
	return TXNGetDataEncoded(iTXNObject, iStartOffset, iEndOffset, oDataHandle, kTXNUnicodeTextData);
}

ByteCount TXNDataSize(TXNObject iTXNObject)
{
	Object* o = objectOf(iTXNObject);

	return o ? lengthOf(o) * sizeof(UniChar) : 0;
}

OSStatus TXNSetSelection(TXNObject iTXNObject, TXNOffset iStartOffset, TXNOffset iEndOffset)
{
	Object* o = objectOf(iTXNObject);
	CFRange range;

	if (!o)
		return paramErr;

	OSStatus status = rangeOf(o, iStartOffset, iEndOffset, &range);

	if (status != noErr)
		return status;
	setSelection(o, range.location, range.location + range.length);
	redraw(o);
	return noErr;
}

void TXNGetSelection(TXNObject iTXNObject, TXNOffset* oStartOffset, TXNOffset* oEndOffset)
{
	Object* o = objectOf(iTXNObject);

	if (oStartOffset)
		*oStartOffset = o ? o->selStart : 0;
	if (oEndOffset)
		*oEndOffset = o ? o->selEnd : 0;
}

void TXNSelectAll(TXNObject iTXNObject)
{
	Object* o = objectOf(iTXNObject);

	if (!o)
		return;
	setSelection(o, 0, lengthOf(o));
	redraw(o);
}

Boolean TXNIsSelectionEmpty(TXNObject iTXNObject)
{
	Object* o = objectOf(iTXNObject);

	return !o || o->selStart == o->selEnd;
}

void TXNShowSelection(TXNObject iTXNObject, Boolean iShowEnd)
{
	Object* o = objectOf(iTXNObject);

	if (!o)
		return;
	scrollToOffset(o, iShowEnd ? o->selEnd : o->selStart);
	redraw(o);
}

// The points are the top of the caret, in the coordinates of the port
OSStatus TXNOffsetToPoint(TXNObject iTXNObject, TXNOffset iOffset, Point* oPoint)
{
	Object* o = objectOf(iTXNObject);

	if (!o || !oPoint || iOffset > (TXNOffset) lengthOf(o))
		return paramErr;

	CGPoint p = caretPoint(o, iOffset, NULL);

	oPoint->h = (short) (p.x + 0.5);
	oPoint->v = (short) (p.y + 0.5);
	return noErr;
}

OSStatus TXNPointToOffset(TXNObject iTXNObject, Point iPoint, TXNOffset* oOffset)
{
	Object* o = objectOf(iTXNObject);

	if (!o || !oOffset)
		return paramErr;
	*oOffset = offsetAt(o, iPoint.h, iPoint.v);
	return noErr;
}

#pragma mark Events and drawing

static void moveCaret(Object* o, CFIndex to, bool extend)
{
	CFIndex anchor = extend ? o->anchor : to;
	CGFloat goal = o->goalX;

	setSelection(o, anchor < to ? anchor : to, anchor < to ? to : anchor);
	o->anchor = anchor;
	o->goalX = goal;
	scrollToOffset(o, to);
	redraw(o);
}

static void arrowKey(Object* o, UniChar key, bool extend)
{
	CFIndex length = lengthOf(o);
	CFIndex caret = o->selStart == o->selEnd || o->anchor == o->selStart ? o->selEnd : o->selStart;
	bool collapse = !extend && o->selStart != o->selEnd;
	CFIndex n, to = caret;
	CGPoint p;

	layout(o);
	if (!o->layoutValid)
		return;
	if (key == 0x1C)		// left
		to = collapse ? o->selStart : previousCharacter(o, caret);
	else if (key == 0x1D)	// right
		to = collapse ? o->selEnd : caret < length ? nextCharacter(o, caret) : length;
	else					// up and down keep to the column where they began
	{
		p = caretPoint(o, caret, &n);
		if (o->goalX < 0)
			o->goalX = p.x;
		if (key == 0x1E)
			to = n > 0 ? offsetInLine(o, n - 1, o->goalX) : 0;
		else
			to = n + 1 < o->nLines ? offsetInLine(o, n + 1, o->goalX) : length;
	}
	if (key == 0x1C || key == 0x1D)
		o->goalX = -1;
	moveCaret(o, to, extend);
}

void TXNKeyDown(TXNObject iTXNObject, const EventRecord* iEvent)
{
	Object* o = objectOf(iTXNObject);

	if (!o || !iEvent || o->noUserIO || (iEvent->modifiers & cmdKey))
		return;

	UInt8 byte = iEvent->message & charCodeMask;
	bool extend = (iEvent->modifiers & shiftKey) != 0;

	switch (byte)
	{
		case 0x1C: case 0x1D: case 0x1E: case 0x1F:
			arrowKey(o, byte, extend);
			return;
		case 0x01:	// home
			o->scrollY = 0;
			redraw(o);
			return;
		case 0x04:	// end
			layout(o);
			o->scrollY = o->contentHeight;
			redraw(o);
			return;
		case 0x0B:	// page up
		case 0x0C:	// page down
		{
			Rect r;

			viewRect(o, &r);
			o->scrollY += byte == 0x0B ? r.top - r.bottom : r.bottom - r.top;
			redraw(o);
			return;
		}
	}
	if (o->readOnly)
		return;
	if (byte == 0x08 || byte == 0x7F)
	{
		if (o->selStart == o->selEnd)
		{
			if (byte == 0x08 && o->selStart > 0)
				o->selStart = previousCharacter(o, o->selStart);
			else if (byte == 0x7F && o->selEnd < lengthOf(o))
				o->selEnd = nextCharacter(o, o->selEnd);
			else
				return;
		}
		editSelection(o, CFSTR(""), kTXNClearAction);
		return;
	}
	if (byte == 0x03)	// the enter key
		byte = '\r';
	if (byte < 0x20 && byte != '\r' && byte != '\t')
		return;
	if ((o->options & kTXNSingleLineOnlyMask) && byte == '\r')
		return;

	CFStringRef string = CFStringCreateWithBytes(NULL, &byte, 1, kCFStringEncodingMacRoman, false);

	if (string)
	{
		editSelection(o, string, kTXNTypingAction);
		CFRelease(string);
	}
}

static void scrollBarAction(ControlRef control, ControlPartCode part)
{
	Object* o = objectOf((TXNObject) GetControlReference(control));

	if (!o)
		return;

	Rect r;

	viewRect(o, &r);

	bool vertical = control == o->vScroll;
	CGFloat page = vertical ? r.bottom - r.top : r.right - r.left;
	CGFloat step = 16, delta = 0;

	switch (part)
	{
		case kControlUpButtonPart: delta = -step; break;
		case kControlDownButtonPart: delta = step; break;
		case kControlPageUpPart: delta = -page; break;
		case kControlPageDownPart: delta = page; break;
		default: return;
	}
	if (vertical)
		o->scrollY += delta;
	else
		o->scrollX += delta;
	redraw(o);
	notifyScrollInfo(o);
}

static Boolean clickScrollBar(Object* o, Point where)
{
	ControlRef control = NULL;
	ControlPartCode part = o->window ? FindControl(where, o->window, &control) : 0;

	if (!part || !control || (control != o->vScroll && control != o->hScroll))
		return false;
	if (part == kControlIndicatorPart)
	{
		TrackControl(control, where, NULL);
		if (control == o->vScroll)
			o->scrollY = GetControl32BitValue(control);
		else
			o->scrollX = GetControl32BitValue(control);
		redraw(o);
	}
	else
	{
		ControlActionUPP action = NewControlActionUPP(scrollBarAction);

		TrackControl(control, where, action);
		DisposeControlActionUPP(action);
	}
	return true;
}

static void selectWord(Object* o, CFIndex at)
{
	CFCharacterSetRef letters = CFCharacterSetGetPredefined(kCFCharacterSetAlphaNumeric);
	CFIndex length = lengthOf(o), start = at, end = at;

	while (start > 0 && CFCharacterSetIsCharacterMember(letters, charAt(o, start - 1)))
		start--;
	while (end < length && CFCharacterSetIsCharacterMember(letters, charAt(o, end)))
		end++;
	setSelection(o, start, end);
}

void TXNClick(TXNObject iTXNObject, const EventRecord* iEvent)
{
	Object* o = objectOf(iTXNObject);

	if (!o || !iEvent || !o->port || o->noUserIO)
		return;

	GrafPtr saved = NULL;
	Point where = iEvent->where;

	GetPort(&saved);
	SetPort((GrafPtr) o->port);
	GlobalToLocal(&where);
	if (!clickScrollBar(o, where) && !o->selectionOff)
	{
		CFIndex at = offsetAt(o, where.h, where.v);
		bool doubled = at == o->lastClickOffset && iEvent->when - o->lastClick <= GetDblTime();

		o->lastClick = iEvent->when;
		o->lastClickOffset = at;
		if (doubled)
		{
			selectWord(o, at);
			redraw(o);
		}
		else
		{
			moveCaret(o, at, (iEvent->modifiers & shiftKey) != 0);
			while (StillDown())
			{
				Point mouse;

				GetMouse(&mouse);

				CFIndex to = offsetAt(o, mouse.h, mouse.v);
				CFIndex caret = o->anchor == o->selStart ? o->selEnd : o->selStart;

				if (to != caret)
					moveCaret(o, to, true);
			}
		}
	}
	SetPort(saved);
}

void TXNAdjustCursor(TXNObject iTXNObject, RgnHandle ioCursorRgn)
{
	Object* o = objectOf(iTXNObject);

	if (!o || !o->port)
		return;

	GrafPtr saved = NULL;
	Point mouse;
	Rect view;

	GetPort(&saved);
	SetPort((GrafPtr) o->port);
	GetMouse(&mouse);
	viewRect(o, &view);
	if (PtInRect(mouse, &view))
	{
		SetThemeCursor(o->readOnly && o->selectionOff ? kThemeArrowCursor : kThemeIBeamCursor);
		if (ioCursorRgn)
		{
			Point topLeft = { view.top, view.left }, bottomRight = { view.bottom, view.right };

			LocalToGlobal(&topLeft);
			LocalToGlobal(&bottomRight);
			SetRectRgn(ioCursorRgn, topLeft.h, topLeft.v, bottomRight.h, bottomRight.v);
		}
	}
	SetPort(saved);
}

void TXNFocus(TXNObject iTXNObject, Boolean iBecomingFocused)
{
	Object* o = objectOf(iTXNObject);

	if (!o)
		return;
	o->focused = iBecomingFocused;
	o->caretOn = true;
	o->lastBlink = TickCount();
	redraw(o);
}

OSStatus TXNActivate(TXNObject iTXNObject, TXNFrameID iTXNFrameID, TXNScrollBarState iActiveState)
{
	Object* o = objectOf(iTXNObject);

	if (!o)
		return paramErr;
	o->scrollBarsAlways = iActiveState == kScrollBarsAlwaysActive;
	redraw(o);
	return noErr;
}

void TXNIdle(TXNObject iTXNObject)
{
	Object* o = objectOf(iTXNObject);

	if (!o || !o->focused || o->readOnly || o->selStart != o->selEnd)
		return;

	UInt32 now = TickCount();

	if (now - o->lastBlink >= GetCaretTime())
	{
		o->lastBlink = now;
		o->caretOn = !o->caretOn;
		redraw(o);
	}
}

UInt32 TXNGetSleepTicks(TXNObject iTXNObject)
{
	Object* o = objectOf(iTXNObject);

	return o && o->focused ? GetCaretTime() : 0x7FFFFFFF;
}

void TXNDraw(TXNObject iTXNObject, GWorldPtr iDrawPort)
{
	Object* o = objectOf(iTXNObject);

	if (!o)
		return;
	syncScrollBars(o);
	drawInPort(o, iDrawPort ? (CGrafPtr) iDrawPort : o->port, NULL, kTXNDrawItemAllMask);
}

void TXNUpdate(TXNObject iTXNObject)
{
	Object* o = objectOf(iTXNObject);

	if (!o || !o->window)
		return;
	BeginUpdate(o->window);
	redraw(o);
	EndUpdate(o->window);
}

void TXNForceUpdate(TXNObject iTXNObject)
{
	Object* o = objectOf(iTXNObject);

	if (o && o->window)
		InvalWindowRect(o->window, &o->frame);
}

// The frame follows the right and bottom of its window
static void followWindow(Object* o, const Rect* before)
{
	Rect after, frame = o->frame;

	GetWindowPortBounds(o->window, &after);
	frame.right += (after.right - after.left) - (before->right - before->left);
	frame.bottom += (after.bottom - after.top) - (before->bottom - before->top);
	setFrame(o, &frame);
	InvalWindowRect(o->window, &after);
}

void TXNZoomWindow(TXNObject iTXNObject, SInt16 iPart)
{
	Object* o = objectOf(iTXNObject);
	Rect before;

	if (!o || !o->window)
		return;
	GetWindowPortBounds(o->window, &before);
	ZoomWindow(o->window, iPart, false);
	followWindow(o, &before);
}

void TXNGrowWindow(TXNObject iTXNObject, const EventRecord* iEvent)
{
	Object* o = objectOf(iTXNObject);
	Rect before, limits = { 64, 64, 0x7FFF, 0x7FFF };

	if (!o || !o->window || !iEvent)
		return;
	GetWindowPortBounds(o->window, &before);

	long size = GrowWindow(o->window, iEvent->where, &limits);

	if (!size)
		return;
	SizeWindow(o->window, (short) (size & 0xFFFF), (short) (size >> 16), true);
	followWindow(o, &before);
}

#pragma mark Editing

static OSStatus putScrap(Object* o)
{
	CFRange range = CFRangeMake(o->selStart, o->selEnd - o->selStart);
	ScrapRef scrap;
	OSStatus status = ClearCurrentScrap();

	if (status == noErr)
		status = GetCurrentScrap(&scrap);

	const TXNDataType types[] = { kTXNUnicodeTextData, kTXNTextData };
	const ScrapFlavorType flavors[] = { kScrapFlavorTypeUnicode, kScrapFlavorTypeText };

	for (int i = 0; i < 2 && status == noErr; i++)
	{
		CFDataRef data = copyEncoded(o, range, types[i]);

		if (!data)
			return memFullErr;
		status = PutScrapFlavor(scrap, flavors[i], 0, CFDataGetLength(data), CFDataGetBytePtr(data));
		CFRelease(data);
	}
	return status;
}

OSStatus TXNCopy(TXNObject iTXNObject)
{
	Object* o = objectOf(iTXNObject);

	if (!o)
		return paramErr;
	// A password is not to be read back
	if (o->selStart == o->selEnd || o->echo)
		return noErr;
	return putScrap(o);
}

OSStatus TXNCut(TXNObject iTXNObject)
{
	Object* o = objectOf(iTXNObject);

	if (!o)
		return paramErr;
	if (o->selStart == o->selEnd)
		return noErr;

	OSStatus status = TXNCopy(o);

	if (status == noErr)
		editSelection(o, CFSTR(""), kTXNCutAction);
	return status;
}

OSStatus TXNClear(TXNObject iTXNObject)
{
	Object* o = objectOf(iTXNObject);

	if (!o)
		return paramErr;
	if (o->selStart != o->selEnd)
		editSelection(o, CFSTR(""), kTXNClearAction);
	return noErr;
}

OSStatus TXNPaste(TXNObject iTXNObject)
{
	Object* o = objectOf(iTXNObject);
	ScrapRef scrap;

	if (!o)
		return paramErr;

	OSStatus status = GetCurrentScrap(&scrap);
	TXNDataType type = kTXNUnicodeTextData;
	Size size = 0;

	if (status != noErr)
		return status;
	status = GetScrapFlavorSize(scrap, kScrapFlavorTypeUnicode, &size);
	if (status != noErr)
	{
		type = kTXNTextData;
		status = GetScrapFlavorSize(scrap, kScrapFlavorTypeText, &size);
	}
	if (status != noErr)
		return status;

	void* bytes = malloc(size ? size : 1);

	if (!bytes)
		return memFullErr;
	status = GetScrapFlavorData(scrap, type == kTXNUnicodeTextData ? kScrapFlavorTypeUnicode : kScrapFlavorTypeText, &size, bytes);
	if (status == noErr)
	{
		CFStringRef string = copyDecoded(bytes, size, type);

		if (string)
		{
			editSelection(o, string, kTXNPasteAction);
			CFRelease(string);
		}
	}
	free(bytes);
	return status;
}

Boolean TXNIsScrapPastable(void)
{
	ScrapRef scrap;
	Size size;

	return GetCurrentScrap(&scrap) == noErr && (GetScrapFlavorSize(scrap, kScrapFlavorTypeUnicode, &size) == noErr ||
		GetScrapFlavorSize(scrap, kScrapFlavorTypeText, &size) == noErr);
}

// The scrap of MLTE is the scrap of the Scrap Manager, so there is nothing to convert
OSStatus TXNConvertToPublicScrap(void)
{
	return noErr;
}

OSStatus TXNConvertFromPublicScrap(void)
{
	return noErr;
}

static Boolean canRestore(const History* history, TXNActionKey* action)
{
	if (!history->count)
		return false;
	if (action)
		*action = history->items[history->count - 1].action;
	return true;
}

static void restore(Object* o, History* from, History* to)
{
	if (!from->count)
		return;

	Snapshot s = from->items[--from->count];
	recordAction(o, s.action, s.actionName);
	pushSnapshot(o, to, s.action, s.actionName);
	setWholeText(o, s.text);
	didChange(o);
	setSelection(o, s.selStart, s.selEnd);
	freeSnapshot(&s);
	scrollToOffset(o, o->selEnd);
	redraw(o);
}

Boolean TXNCanUndo(TXNObject iTXNObject, TXNActionKey* oTXNActionKey)
{
	Object* o = objectOf(iTXNObject);

	return o && canRestore(&o->undo, oTXNActionKey);
}

Boolean TXNCanRedo(TXNObject iTXNObject, TXNActionKey* oTXNActionKey)
{
	Object* o = objectOf(iTXNObject);

	return o && canRestore(&o->redo, oTXNActionKey);
}

void TXNUndo(TXNObject iTXNObject)
{
	Object* o = objectOf(iTXNObject);

	if (o)
		restore(o, &o->undo, &o->redo);
}

void TXNRedo(TXNObject iTXNObject)
{
	Object* o = objectOf(iTXNObject);

	if (o)
		restore(o, &o->redo, &o->undo);
}

OSStatus TXNClearUndo(TXNObject iTXNObject)
{
	Object* o = objectOf(iTXNObject);

	if (!o)
		return paramErr;
	clearHistory(&o->undo);
	clearHistory(&o->redo);
	o->typingAt = -1;
	o->groupHasSnapshot = false;
	return noErr;
}

ItemCount TXNGetChangeCount(TXNObject iTXNObject)
{
	Object* o = objectOf(iTXNObject);

	return o ? o->changeCount : 0;
}

#pragma mark Attributes

static OSStatus setControl(Object* o, TXNControlTag tag, TXNControlData data)
{
	switch (tag)
	{
		case kTXNWordWrapStateTag:
			o->wrap = data.uValue == kTXNAutoWrap;
			break;
		case kTXNJustificationTag:
			o->justification = data.uValue;
			break;
		case kTXNIOPrivilegesTag:
			o->readOnly = data.uValue == kTXNReadOnly;
			break;
		case kTXNNoUserIOTag:
			o->noUserIO = data.uValue != 0;
			break;
		case kTXNMarginsTag:
			if (!data.marginsPtr)
				return paramErr;
			o->margins = *data.marginsPtr;
			break;
		case kTXNDisableDragAndDropTag:
			o->noDragAndDrop = data.uValue != 0;
			break;
		case kTXNKeyboardSyncStateTag:
			o->noKeyboardSync = data.uValue != 0;
			break;
		case kTXNSelectionStateTag:
			o->selectionOff = data.uValue == 0;
			break;
		case kTXNRefConTag:
			o->refCon = data.sValue;
			break;
		default:
			return paramErr;
	}
	o->layoutValid = false;
	return noErr;
}

OSStatus TXNSetTXNObjectControls(TXNObject iTXNObject, Boolean iClearAll, ItemCount iControlCount,
	const TXNControlTag iControlTags[], const TXNControlData iControlData[])
{
	Object* o = objectOf(iTXNObject);
	OSStatus status = noErr;

	if (!o || (!iClearAll && iControlCount && (!iControlTags || !iControlData)))
		return paramErr;
	if (iClearAll)
	{
		o->wrap = true;
		o->justification = kTXNFlushDefault;
		o->readOnly = o->noUserIO = o->noDragAndDrop = o->noKeyboardSync = o->selectionOff = false;
		o->margins.topMargin = o->margins.leftMargin = o->margins.bottomMargin = o->margins.rightMargin = kDefaultMargin;
		o->layoutValid = false;
	}
	else
	{
		for (ItemCount i = 0; i < iControlCount && status == noErr; i++)
			status = setControl(o, iControlTags[i], iControlData[i]);
	}
	redraw(o);
	return status;
}

OSStatus TXNGetTXNObjectControls(TXNObject iTXNObject, ItemCount iControlCount, const TXNControlTag iControlTags[],
	TXNControlData oControlData[])
{
	Object* o = objectOf(iTXNObject);

	if (!o || (iControlCount && (!iControlTags || !oControlData)))
		return paramErr;
	for (ItemCount i = 0; i < iControlCount; i++)
	{
		TXNControlData* data = &oControlData[i];

		switch (iControlTags[i])
		{
			case kTXNWordWrapStateTag: data->uValue = o->wrap ? kTXNAutoWrap : kTXNNoAutoWrap; break;
			case kTXNJustificationTag: data->uValue = o->justification; break;
			case kTXNIOPrivilegesTag: data->uValue = o->readOnly ? kTXNReadOnly : kTXNReadWrite; break;
			case kTXNNoUserIOTag: data->uValue = o->noUserIO; break;
			case kTXNMarginsTag:
				if (!data->marginsPtr)
					return paramErr;
				*data->marginsPtr = o->margins;
				break;
			case kTXNDisableDragAndDropTag: data->uValue = o->noDragAndDrop; break;
			case kTXNKeyboardSyncStateTag: data->uValue = o->noKeyboardSync; break;
			case kTXNSelectionStateTag: data->uValue = !o->selectionOff; break;
			case kTXNRefConTag: data->sValue = o->refCon; break;
			default: return paramErr;
		}
	}
	return noErr;
}

// Changes one style by one attribute of TXNSetTypeAttributes()
static OSStatus changeStyle(CharStyle* style, const TXNTypeAttributes* attribute)
{
	switch (attribute->tag)
	{
		case kTXNQDFontNameAttribute:
		{
			short family = 0;

			if (!attribute->data.dataPtr)
				return paramErr;
			GetFNum(attribute->data.dataPtr, &family);
			style->family = family;
			break;
		}
		case kTXNQDFontFamilyIDAttribute:
			style->family = (SInt16) attribute->data.dataValue;
			break;
		case kTXNQDFontSizeAttribute:
			// whole points in two bytes, or a Fixed in four
			style->size = attribute->size == sizeof(SInt16) ? (Fixed) (attribute->data.dataValue << 16) : (Fixed) attribute->data.dataValue;
			break;
		case kTXNQDFontStyleAttribute:
			style->face = (Style) attribute->data.dataValue;
			break;
		case kTXNQDFontColorAttribute:
			if (!attribute->data.dataPtr)
				return paramErr;
			style->color = *(const RGBColor*) attribute->data.dataPtr;
			break;
		default:
			return paramErr;
	}
	return noErr;
}

OSStatus TXNSetTypeAttributes(TXNObject iTXNObject, ItemCount iAttrCount, const TXNTypeAttributes iAttributes[],
	TXNOffset iStartOffset, TXNOffset iEndOffset)
{
	Object* o = objectOf(iTXNObject);
	CFRange range;

	if (!o || !iAttributes || !iAttrCount)
		return paramErr;

	OSStatus status = rangeOf(o, iStartOffset, iEndOffset, &range);

	if (status != noErr)
		return status;

	CharStyle probe = builtinStyle();

	for (ItemCount i = 0; i < iAttrCount; i++)
	{
		status = changeStyle(&probe, &iAttributes[i]);
		if (status != noErr)
			return status;
	}
	if (range.length == 0)
	{
		// the style of what is typed next
		CharStyle style = insertionStyle(o, range.location);

		for (ItemCount i = 0; i < iAttrCount; i++)
			changeStyle(&style, &iAttributes[i]);
		if (lengthOf(o) == 0)
			o->defaultStyle = style;
		o->typingStyle = style;
		o->hasTypingStyle = true;
	}
	else
	{
		TXNTypeRunAttributes tag = iAttributes[0].tag;

		TXNActionKey action = tag == kTXNQDFontColorAttribute ? kTXNChangeFontColorAction :
			tag == kTXNQDFontSizeAttribute ? kTXNChangeFontSizeAction :
			tag == kTXNQDFontStyleAttribute ? kTXNChangeStyleAction : kTXNChangeFontAction;
		willChange(o, action);
		recordAction(o, action, NULL);
		for (CFIndex i = range.location; i < range.location + range.length;)
		{
			CFRange run;
			CharStyle style = styleAt(o, i, &run);
			CFIndex end = run.location + run.length;

			if (end > range.location + range.length)
				end = range.location + range.length;
			for (ItemCount a = 0; a < iAttrCount; a++)
				changeStyle(&style, &iAttributes[a]);
			applyStyle(o, CFRangeMake(i, end - i), &style);
			i = end;
		}
		didChange(o);
	}
	o->layoutValid = false;
	redraw(o);
	return noErr;
}

OSStatus TXNGetContinuousTypeAttributes(TXNObject iTXNObject, TXNContinuousFlags* oContinuousFlags, ItemCount iCount,
	TXNTypeAttributes ioTypeAttributes[])
{
	Object* o = objectOf(iTXNObject);

	if (!o || !oContinuousFlags || (iCount && !ioTypeAttributes))
		return paramErr;

	CharStyle first = o->selStart < o->selEnd ? styleAt(o, o->selStart, NULL) : insertionStyle(o, o->selStart);
	TXNContinuousFlags flags = kTXNFontContinuousMask | kTXNSizeContinuousMask | kTXNStyleContinuousMask | kTXNColorContinuousMask;

	for (CFIndex i = o->selStart; i < o->selEnd;)
	{
		CFRange run;
		CharStyle style = styleAt(o, i, &run);

		if (style.family != first.family)
			flags &= ~kTXNFontContinuousMask;
		if (style.size != first.size)
			flags &= ~kTXNSizeContinuousMask;
		if (style.face != first.face)
			flags &= ~kTXNStyleContinuousMask;
		if (memcmp(&style.color, &first.color, sizeof(RGBColor)))
			flags &= ~kTXNColorContinuousMask;
		i = run.location + run.length;
	}
	*oContinuousFlags = flags;
	for (ItemCount i = 0; i < iCount; i++)
	{
		TXNTypeAttributes* a = &ioTypeAttributes[i];

		if (a->tag == kTXNQDFontNameAttribute && (flags & kTXNFontContinuousMask) && a->data.dataPtr)
			GetFontName(first.family, a->data.dataPtr);
		else if (a->tag == kTXNQDFontFamilyIDAttribute && (flags & kTXNFontContinuousMask))
			a->data.dataValue = (UInt32) first.family;
		else if (a->tag == kTXNQDFontSizeAttribute && (flags & kTXNSizeContinuousMask))
			a->data.dataValue = a->size == sizeof(SInt16) ? (UInt32) (first.size >> 16) : (UInt32) first.size;
		else if (a->tag == kTXNQDFontStyleAttribute && (flags & kTXNStyleContinuousMask))
			a->data.dataValue = first.face;
		else if (a->tag == kTXNQDFontColorAttribute && (flags & kTXNColorContinuousMask) && a->data.dataPtr)
			*(RGBColor*) a->data.dataPtr = first.color;
	}
	return noErr;
}

OSStatus TXNSetBackground(TXNObject iTXNObject, const TXNBackground* iBackgroundInfo)
{
	Object* o = objectOf(iTXNObject);

	if (!o || !iBackgroundInfo || iBackgroundInfo->bgType != kTXNBackgroundTypeRGB)
		return paramErr;
	CGColorRef viewColor = o->view ? copyColor(&iBackgroundInfo->bg.color) : NULL;
	if (o->view && !viewColor)
		return memFullErr;
	if (viewColor)
	{
		if (o->viewBackground)
			CGColorRelease(o->viewBackground);
		o->viewBackground = viewColor;
	}
	o->background = iBackgroundInfo->bg.color;
	redraw(o);
	return noErr;
}

OSStatus TXNEchoMode(TXNObject iTXNObject, UniChar iEchoCharacter, TextEncoding iEncoding, Boolean iOn)
{
	Object* o = objectOf(iTXNObject);

	if (!o)
		return paramErr;
	o->echo = iOn ? (iEchoCharacter ? iEchoCharacter : 0x2022) : 0;
	o->layoutValid = false;
	redraw(o);
	return noErr;
}

#pragma mark Search, files and lines

static bool isWordCharacter(Object* o, CFIndex i)
{
	return i >= 0 && i < lengthOf(o) &&
		CFCharacterSetIsCharacterMember(CFCharacterSetGetPredefined(kCFCharacterSetAlphaNumeric), charAt(o, i));
}

// The program's own matcher, given the text of the range in the type it asked for
static OSStatus findWithProc(Object* o, const TXNMatchTextRecord* match, TXNDataType type, TXNMatchOptions options,
	CFRange range, TXNFindUPP proc, SRefCon refCon, TXNOffset* oStart, TXNOffset* oEnd)
{
	CFDataRef data = copyEncoded(o, range, type);

	if (!data)
		return paramErr;

	Boolean found = false;
	TextEncoding encoding = type == kTXNUnicodeTextData ? kTextEncodingUnicodeDefault : kTextEncodingMacRoman;
	OSStatus status = InvokeTXNFindUPP(match, type, options, CFDataGetBytePtr(data), encoding,
		range.location, CFDataGetLength(data), oStart, oEnd, &found, (URefCon) refCon, proc);

	CFRelease(data);
	if (status == noErr && !found)
		status = kTXNNoMatchErr;
	return status;
}

OSStatus TXNFind(TXNObject iTXNObject, const TXNMatchTextRecord* iMatchTextDataPtr, TXNDataType iDataType,
	TXNMatchOptions iMatchOptions, TXNOffset iStartSearchOffset, TXNOffset iEndSearchOffset, TXNFindUPP iFindProc,
	SRefCon iRefCon, TXNOffset* oStartMatchOffset, TXNOffset* oEndMatchOffset)
{
	Object* o = objectOf(iTXNObject);
	CFRange range;

	if (!o || !oStartMatchOffset || !oEndMatchOffset || (iDataType != kTXNTextData && iDataType != kTXNUnicodeTextData))
		return paramErr;
	*oStartMatchOffset = *oEndMatchOffset = kTXNUseCurrentSelection;

	OSStatus status = rangeOf(o, iStartSearchOffset, iEndSearchOffset, &range);

	if (status != noErr)
		return status;
	if (iFindProc)
		return findWithProc(o, iMatchTextDataPtr, iDataType, iMatchOptions, range, iFindProc, iRefCon, oStartMatchOffset, oEndMatchOffset);
	if (!iMatchTextDataPtr || !iMatchTextDataPtr->iTextPtr || iMatchTextDataPtr->iTextToMatchLength <= 0)
		return paramErr;

	// The length is in bytes, as those of the other data of MLTE are
	CFStringRef wanted = iDataType == kTXNUnicodeTextData
		? copyDecoded(iMatchTextDataPtr->iTextPtr, iMatchTextDataPtr->iTextToMatchLength, iDataType)
		: CFStringCreateWithBytes(NULL, iMatchTextDataPtr->iTextPtr, iMatchTextDataPtr->iTextToMatchLength,
			iMatchTextDataPtr->iTextEncoding & 0xFFFF, false);

	if (!wanted)
		return paramErr;

	CFStringRef string = CFAttributedStringGetString(o->text);
	CFOptionFlags compare = (iMatchOptions & kTXNIgnoreCaseMask) ? kCFCompareCaseInsensitive : 0;
	CFRange found;

	status = kTXNNoMatchErr;
	while (range.length > 0 && CFStringFindWithOptions(string, wanted, range, compare, &found))
	{
		if (!(iMatchOptions & kTXNEntireWordMask) ||
			(!isWordCharacter(o, found.location - 1) && !isWordCharacter(o, found.location + found.length)))
		{
			*oStartMatchOffset = found.location;
			*oEndMatchOffset = found.location + found.length;
			status = noErr;
			break;
		}
		range.length -= found.location + 1 - range.location;
		range.location = found.location + 1;
	}
	CFRelease(wanted);
	return status;
}

// Only the data fork is written: styles are not saved
OSStatus TXNSave(TXNObject iTXNObject, TXNFileType iType, OSType iResType, TXNPermanentTextEncodingType iPermanentEncoding,
	const FSSpec* iFileSpecification, SInt16 iDataReference, SInt16 iResourceReference)
{
	Object* o = objectOf(iTXNObject);

	if (!o || (iType != kTXNTextFile && iType != kTXNUnicodeTextFile))
		return paramErr;

	CFDataRef data = copyEncoded(o, CFRangeMake(0, lengthOf(o)), iType == kTXNUnicodeTextFile ? kTXNUnicodeTextData : kTXNTextData);

	if (!data)
		return memFullErr;

	const UniChar mark = 0xFEFF;
	long count = sizeof(mark);
	OSStatus status = SetFPos(iDataReference, fsFromStart, 0);

	if (status == noErr && iType == kTXNUnicodeTextFile)
		status = FSWrite(iDataReference, &count, &mark);
	count = CFDataGetLength(data);
	if (status == noErr && count)
		status = FSWrite(iDataReference, &count, CFDataGetBytePtr(data));
	if (status == noErr)
		status = SetEOF(iDataReference, CFDataGetLength(data) + (iType == kTXNUnicodeTextFile ? sizeof(mark) : 0));
	CFRelease(data);
	if (status == noErr)
	{
		if (o->saved)
			CFRelease(o->saved);
		o->saved = CFAttributedStringCreateCopy(NULL, o->text);
	}
	return status;
}

OSStatus TXNRevert(TXNObject iTXNObject)
{
	Object* o = objectOf(iTXNObject);

	if (!o)
		return paramErr;
	if (o->saved)
		setWholeText(o, o->saved);
	else
		CFAttributedStringReplaceString(o->text, CFRangeMake(0, lengthOf(o)), CFSTR(""));
	didChange(o);
	clearHistory(&o->undo);
	clearHistory(&o->redo);
	setSelection(o, 0, 0);
	o->scrollX = o->scrollY = 0;
	redraw(o);
	return noErr;
}

// Reads from where the file is positioned
OSStatus TXNSetDataFromFile(TXNObject iTXNObject, SInt16 iFileRefNum, OSType iFileType, ByteCount iFileLength,
	TXNOffset iStartOffset, TXNOffset iEndOffset)
{
	Object* o = objectOf(iTXNObject);
	CFRange range;

	if (!o || (iFileType != kTXNTextFile && iFileType != kTXNUnicodeTextFile))
		return paramErr;

	OSStatus status = rangeOf(o, iStartOffset, iEndOffset, &range);

	if (status != noErr)
		return status;

	CFMutableDataRef data = CFDataCreateMutable(NULL, 0);
	ByteCount left = iFileLength;

	while (left > 0 && status == noErr)
	{
		UInt8 buffer[4096];
		long count = left < sizeof(buffer) ? left : sizeof(buffer);

		status = FSRead(iFileRefNum, &count, buffer);
		CFDataAppendBytes(data, buffer, count);
		left -= count;
		if (!count)
			break;
	}
	if (status == eofErr)
		status = noErr;
	if (status == noErr)
	{
		CFStringRef string = CFStringCreateWithBytes(NULL, CFDataGetBytePtr(data), CFDataGetLength(data),
			iFileType == kTXNUnicodeTextFile ? kCFStringEncodingUTF16 : kCFStringEncodingMacRoman, iFileType == kTXNUnicodeTextFile);

		if (string)
		{
			programReplace(o, range, string, false);
			CFRelease(string);
		}
		else
			status = paramErr;
	}
	CFRelease(data);
	return status;
}

OSStatus TXNGetLineCount(TXNObject iTXNObject, ItemCount* oLineTotal)
{
	Object* o = objectOf(iTXNObject);

	if (!o || !oLineTotal)
		return paramErr;
	layout(o);
	*oLineTotal = o->nLines;
	return noErr;
}

// Lines are numbered from 0
OSStatus TXNGetLineMetrics(TXNObject iTXNObject, unsigned long iLineNumber, Fixed* oLineWidth, Fixed* oLineHeight)
{
	Object* o = objectOf(iTXNObject);

	if (!o || !oLineWidth || !oLineHeight)
		return paramErr;
	layout(o);
	if (iLineNumber >= (unsigned long) o->nLines)
		return paramErr;
	*oLineWidth = (Fixed) (o->lines[iLineNumber].width * 65536);
	*oLineHeight = (Fixed) (o->lines[iLineNumber].height * 65536);
	return noErr;
}

// The text is laid out by Core Text: with the application font (of the size of iStyle, whose other attributes are
// not used), flush as the options say and in the fore color of the port. Rotated and vertical text is not there.
// ioBox becomes the rectangle of the text, empty text leaves it alone and an empty rectangle is paramErr (observed
// on macOS 10.14.4).
OSStatus TXNDrawCFStringTextBox(CFStringRef iText, Rect* ioBox, ATSUStyle iStyle, const TXNTextBoxOptionsData* iOptions)
{
	if (!iText || !ioBox || ioBox->right <= ioBox->left || ioBox->bottom <= ioBox->top)
		return paramErr;

	const TXNTextBoxOptions tags = iOptions ? iOptions->optionTags : 0;
	if (tags & (kTXNRotateTextMask | kTXNUseVerticalTextMask))
		return unimpErr;
	if (CFStringGetLength(iText) == 0)
		return noErr;

	Fixed size = 0;
	if (iStyle)
		ATSUGetAttribute(iStyle, kATSUSizeTag, sizeof(size), &size, NULL);
	CTFontRef font = CTFontCreateUIFontForLanguage(kCTFontUIFontApplication, FixedToFloat(size), NULL);
	if (!font)
		return memFullErr;

	CTTextAlignment alignment = kCTTextAlignmentLeft;
	Fract flushness = (tags & kTXNSetFlushnessMask) ? iOptions->flushness : 0;
	if ((tags & kTXNSetJustificationMask) && iOptions->justification != 0)
		alignment = kCTTextAlignmentJustified;
	else if (flushness >= 0x30000000)
		alignment = kCTTextAlignmentRight;
	else if (flushness > 0)
		alignment = kCTTextAlignmentCenter;

	const CTParagraphStyleSetting setting = { kCTParagraphStyleSpecifierAlignment, sizeof(alignment), &alignment };
	CTParagraphStyleRef paragraph = CTParagraphStyleCreate(&setting, 1);
	const void* keys[] = { kCTFontAttributeName, kCTParagraphStyleAttributeName, kCTForegroundColorFromContextAttributeName };
	const void* values[] = { font, paragraph, kCFBooleanTrue };
	CFDictionaryRef attributes = CFDictionaryCreate(NULL, keys, values, 3, &kCFTypeDictionaryKeyCallBacks,
		&kCFTypeDictionaryValueCallBacks);
	CFAttributedStringRef string = CFAttributedStringCreate(NULL, iText, attributes);
	CTFramesetterRef framesetter = string ? CTFramesetterCreateWithAttributedString(string) : NULL;
	CFRelease(attributes);
	CFRelease(paragraph);
	CFRelease(font);
	if (!framesetter)
	{
		if (string)
			CFRelease(string);
		return memFullErr;
	}

	const CGFloat boxWidth = ioBox->right - ioBox->left;
	CGSize used = CTFramesetterSuggestFrameSizeWithConstraints(framesetter, CFRangeMake(0, 0), NULL,
		CGSizeMake((tags & kTXNDontWrapTextMask) ? CGFLOAT_MAX : boxWidth, CGFLOAT_MAX), NULL);
	const short width = (short) ceil(used.width), height = (short) ceil(used.height);

	short left = ioBox->left;
	if (alignment == kCTTextAlignmentCenter)
		left += (short) ((boxWidth - width) / 2);
	else if (alignment == kCTTextAlignmentRight)
		left = ioBox->right - width;

	OSStatus status = noErr;
	if (!(tags & kTXNDontDrawTextMask))
	{
		CGContextRef context = NULL;
		GrafPtr port = NULL;
		GetPort(&port);
		if (tags & kTXNUseCGContextRefMask)
			context = (CGContextRef) iOptions->options;
		else if (port && QDBeginCGContext(port, &context) != noErr)
			context = NULL;

		if (!context)
			status = paramErr;
		else
		{
			// The y axis of a port's context points up, from the bottom of the port
			Rect bounds = { 0, 0, 0, 0 };
			if (port)
				GetPortBounds(port, &bounds);
			const CGFloat bottom = (bounds.bottom - bounds.top) - ioBox->top;
			CGMutablePathRef path = CGPathCreateMutable();
			CGPathAddRect(path, NULL, CGRectMake(left, bottom - height,
				alignment == kCTTextAlignmentLeft && !(tags & kTXNDontWrapTextMask) ? boxWidth : width + 1, height));
			CTFrameRef frame = CTFramesetterCreateFrame(framesetter, CFRangeMake(0, 0), path, NULL);
			CGContextSaveGState(context);
			if (!(tags & kTXNUseCGContextRefMask))
			{
				RGBColor fore;
				GetForeColor(&fore);
				CGContextSetRGBFillColor(context, fore.red / 65535.0, fore.green / 65535.0, fore.blue / 65535.0, 1);
			}
			CGContextSetTextMatrix(context, CGAffineTransformIdentity);
			if (frame)
			{
				CTFrameDraw(frame, context);
				CFRelease(frame);
			}
			CGContextRestoreGState(context);
			CGPathRelease(path);
			if (!(tags & kTXNUseCGContextRefMask))
				QDEndCGContext(port, &context);
		}
	}

	if (status == noErr && !(tags & kTXNDontUpdateBoxRectMask))
	{
		ioBox->left = left;
		ioBox->right = left + width;
		ioBox->bottom = ioBox->top + height;
	}

	CFRelease(framesetter);
	CFRelease(string);
	return status;
}

TXNFindUPP NewTXNFindUPP(TXNFindProcPtr userRoutine)
{
	return userRoutine;
}

TXNActionNameMapperUPP NewTXNActionNameMapperUPP(TXNActionNameMapperProcPtr userRoutine)
{
	return userRoutine;
}

TXNContextualMenuSetupUPP NewTXNContextualMenuSetupUPP(TXNContextualMenuSetupProcPtr userRoutine)
{
	return userRoutine;
}

TXNScrollInfoUPP NewTXNScrollInfoUPP(TXNScrollInfoProcPtr userRoutine)
{
	return userRoutine;
}

TXNActionKeyMapperUPP NewTXNActionKeyMapperUPP(TXNActionKeyMapperProcPtr userRoutine)
{
	return userRoutine;
}

void DisposeTXNFindUPP(TXNFindUPP userUPP)
{
}

void DisposeTXNActionNameMapperUPP(TXNActionNameMapperUPP userUPP)
{
}

void DisposeTXNContextualMenuSetupUPP(TXNContextualMenuSetupUPP userUPP)
{
}

void DisposeTXNScrollInfoUPP(TXNScrollInfoUPP userUPP)
{
}

void DisposeTXNActionKeyMapperUPP(TXNActionKeyMapperUPP userUPP)
{
}

OSStatus InvokeTXNFindUPP(const TXNMatchTextRecord* matchData, TXNDataType iDataType, TXNMatchOptions iMatchOptions,
	const void* iSearchTextPtr, TextEncoding encoding, TXNOffset absStartOffset, ByteCount searchTextLength,
	TXNOffset* oStartMatch, TXNOffset* oEndMatch, Boolean* ofound, UInt32 refCon, TXNFindUPP userUPP)
{
	if (!userUPP)
		return paramErr;
	return _MixedModeCallableProc(userUPP)(matchData, iDataType, iMatchOptions, iSearchTextPtr, encoding,
		absStartOffset, searchTextLength, oStartMatch, oEndMatch, ofound, refCon);
}

CFStringRef InvokeTXNActionNameMapperUPP(CFStringRef actionName, UInt32 commandID, void* inUserData,
	TXNActionNameMapperUPP userUPP)
{
	return userUPP ? _MixedModeCallableProc(userUPP)(actionName, commandID, inUserData) : NULL;
}

CFStringRef InvokeTXNActionKeyMapperUPP(TXNActionKey actionKey, UInt32 commandID, TXNActionKeyMapperUPP userUPP)
{
	return userUPP ? _MixedModeCallableProc(userUPP)(actionKey, commandID) : NULL;
}

void InvokeTXNContextualMenuSetupUPP(MenuRef iContextualMenu, TXNObject object, void* inUserData,
	TXNContextualMenuSetupUPP userUPP)
{
	if (userUPP)
		_MixedModeCallableProc(userUPP)(iContextualMenu, object, inUserData);
}

void InvokeTXNScrollInfoUPP(SInt32 iValue, SInt32 iMaximumValue, TXNScrollBarOrientation iScrollBarOrientation,
	SInt32 iRefCon, TXNScrollInfoUPP userUPP)
{
	if (userUPP)
		_MixedModeCallableProc(userUPP)(iValue, iMaximumValue, iScrollBarOrientation, iRefCon);
}

OSStatus TXNDrawObject(TXNObject iTXNObject, const HIRect* iClipRect, TXNDrawItems iDrawItems)
{
	Object* o = objectOf(iTXNObject);

	if (!o)
		return paramErr;
	CGrafPtr port = o->port;
	if (!port)
		GetPort(&port);
	syncScrollBars(o);
	return drawInPort(o, port, iClipRect, iDrawItems);
}

OSStatus TXNBeginActionGroup(TXNObject iTXNObject, CFStringRef iActionGroupName)
{
	Object* o = objectOf(iTXNObject);

	if (!o || (iActionGroupName && CFGetTypeID(iActionGroupName) != CFStringGetTypeID()) || o->actionGroupDepth == UINT_MAX)
		return paramErr;
	if (!o->actionGroupDepth)
	{
		o->actionGroupName = iActionGroupName ? CFStringCreateCopy(NULL, iActionGroupName) : NULL;
		if (iActionGroupName && !o->actionGroupName)
			return memFullErr;
		o->typingAt = -1;
	}
	o->actionGroupDepth++;
	return noErr;
}

OSStatus TXNEndActionGroup(TXNObject iTXNObject)
{
	Object* o = objectOf(iTXNObject);

	if (!o || !o->actionGroupDepth)
		return paramErr;
	if (--o->actionGroupDepth == 0)
	{
		if (o->actionGroupName)
			CFRelease(o->actionGroupName);
		o->actionGroupName = NULL;
		o->groupHasSnapshot = false;
		o->typingAt = -1;
	}
	return noErr;
}

static CFStringRef actionName(TXNActionKey action)
{
	switch (action)
	{
		case kTXNTypingAction: return CFSTR("Typing");
		case kTXNCutAction: return CFSTR("Cut");
		case kTXNPasteAction: return CFSTR("Paste");
		case kTXNClearAction: return CFSTR("Clear");
		case kTXNChangeFontAction: return CFSTR("Change Font");
		case kTXNChangeFontColorAction: return CFSTR("Change Color");
		case kTXNChangeFontSizeAction: return CFSTR("Change Size");
		case kTXNChangeStyleAction: return CFSTR("Change Style");
		case kTXNAlignLeftAction: return CFSTR("Align Left");
		case kTXNAlignCenterAction: return CFSTR("Align Center");
		case kTXNAlignRightAction: return CFSTR("Align Right");
		case kTXNDropAction: return CFSTR("Drop");
		case kTXNMoveAction: return CFSTR("Move");
		case kTXNFontFeatureAction: return CFSTR("Font Feature");
		case kTXNFontVariationAction: return CFSTR("Font Variation");
		default: return CFSTR("");
	}
}

static Boolean canRestoreAction(Object* o, const History* history, UInt32 command, CFStringRef* outName)
{
	if (outName)
		*outName = NULL;
	if (!history || !history->count)
		return false;
	if (outName)
	{
		const Snapshot* snapshot = &history->items[history->count - 1];
		// Retained: the application's mapper can clear the undo history
		CFStringRef name = CFRetain(snapshot->actionName ? snapshot->actionName : actionName(snapshot->action));
		CFStringRef mapped = InvokeTXNActionNameMapperUPP(name, command, o->actionNameData, o->actionNameMapper);

		*outName = CFRetain(mapped ? mapped : name);
		CFRelease(name);
	}
	return true;
}

Boolean TXNCanUndoAction(TXNObject iTXNObject, CFStringRef* oActionName)
{
	Object* o = objectOf(iTXNObject);
	return canRestoreAction(o, o ? &o->undo : NULL, 'undo', oActionName);
}

Boolean TXNCanRedoAction(TXNObject iTXNObject, CFStringRef* oActionName)
{
	Object* o = objectOf(iTXNObject);
	return canRestoreAction(o, o ? &o->redo : NULL, 'redo', oActionName);
}

OSStatus TXNSetActionNameMapper(TXNObject iTXNObject, TXNActionNameMapperUPP iStringForKeyProc, const void* iUserData)
{
	Object* o = objectOf(iTXNObject);

	if (!o)
		return paramErr;
	o->actionNameMapper = iStringForKeyProc;
	o->actionNameData = (void*) iUserData;
	return noErr;
}

OSStatus TXNCountRunsInRange(TXNObject iTXNObject, TXNOffset iStartOffset, TXNOffset iEndOffset, ItemCount* oRunCount)
{
	Object* o = objectOf(iTXNObject);
	CFRange range;

	if (!o || !oRunCount)
		return paramErr;
	OSStatus status = rangeOf(o, iStartOffset, iEndOffset, &range);
	if (status != noErr)
		return status;

	*oRunCount = 0;
	for (CFIndex offset = range.location; offset < range.location + range.length;)
	{
		CFRange run;
		styleAt(o, offset, &run);
		offset = run.location + run.length;
		(*oRunCount)++;
	}
	return noErr;
}

static OSStatus getRunAttribute(const CharStyle* style, TXNTypeAttributes* attribute)
{
	switch (attribute->tag)
	{
		case kTXNQDFontNameAttribute:
			if (attribute->size < sizeof(Str255) || !attribute->data.dataPtr)
				return paramErr;
			GetFontName(style->family, attribute->data.dataPtr);
			break;
		case kTXNQDFontFamilyIDAttribute:
			attribute->data.dataValue = style->family;
			break;
		case kTXNQDFontStyleAttribute:
			attribute->data.dataValue = style->face;
			break;
		case kTXNQDFontSizeAttribute:
			if (attribute->size != sizeof(SInt16) && attribute->size != sizeof(Fixed))
				return paramErr;
			attribute->data.dataValue = attribute->size == sizeof(SInt16) ? style->size >> 16 : style->size;
			break;
		case kTXNQDFontColorAttribute:
			if (attribute->size < sizeof(style->color) || !attribute->data.dataPtr)
				return paramErr;
			memcpy(attribute->data.dataPtr, &style->color, sizeof(style->color));
			break;
		default:
			return unimpErr;
	}
	return noErr;
}

OSStatus TXNGetIndexedRunInfoFromRange(TXNObject iTXNObject, ItemCount iIndex, TXNOffset iStartOffset,
	TXNOffset iEndOffset, TXNOffset* oRunStartOffset, TXNOffset* oRunEndOffset, TXNDataType* oRunDataType,
	ItemCount iTypeAttributeCount, TXNTypeAttributes* ioTypeAttributes)
{
	Object* o = objectOf(iTXNObject);
	CFRange range;

	if (!o || (iTypeAttributeCount && !ioTypeAttributes))
		return paramErr;
	OSStatus status = rangeOf(o, iStartOffset, iEndOffset, &range);
	if (status != noErr)
		return status;

	// GUESS: index from zero and clip the reported run to the requested range.
	CFIndex end = range.location + range.length;
	for (CFIndex offset = range.location; offset < end;)
	{
		CFRange run;
		CharStyle style = styleAt(o, offset, &run);
		CFIndex next = run.location + run.length;

		if (iIndex-- == 0)
		{
			for (ItemCount i = 0; i < iTypeAttributeCount; i++)
			{
				status = getRunAttribute(&style, &ioTypeAttributes[i]);
				if (status != noErr)
					return status;
			}
			if (oRunStartOffset)
				*oRunStartOffset = offset;
			if (oRunEndOffset)
				*oRunEndOffset = next < end ? next : end;
			if (oRunDataType)
				*oRunDataType = kTXNUnicodeTextData;
			return noErr;
		}
		offset = next;
	}
	return paramErr;
}

OSStatus TXNFlattenObjectToCFDataRef(TXNObject iTXNObject, TXNDataType iTXNDataType, CFDataRef* oDataRef)
{
	Object* o = objectOf(iTXNObject);

	if (!o || !oDataRef)
		return paramErr;
	*oDataRef = NULL;
	if (iTXNDataType != kTXNTextData && iTXNDataType != kTXNUnicodeTextData)
		return unimpErr; // The text engine handles plain and Unicode text.
	*oDataRef = copyEncoded(o, CFRangeMake(0, lengthOf(o)), iTXNDataType);
	return *oDataRef ? noErr : memFullErr;
}

OSStatus TXNDrawUnicodeTextBox(const UniChar iText[], UniCharCount iLen, Rect* ioBox, ATSUStyle iStyle,
	const TXNTextBoxOptionsData* iOptions)
{
	if ((!iText && iLen) || iLen > LONG_MAX)
		return paramErr;
	CFStringRef string = iLen ? CFStringCreateWithCharacters(NULL, iText, iLen) : CFRetain(CFSTR(""));
	if (!string)
		return memFullErr;
	OSStatus status = TXNDrawCFStringTextBox(string, ioBox, iStyle, iOptions);
	CFRelease(string);
	return status;
}

static bool fitsQDRect(const HIRect* rect)
{
	return isfinite(rect->origin.x) && isfinite(rect->origin.y) && isfinite(rect->size.width) &&
		isfinite(rect->size.height) && rect->origin.x >= INT16_MIN && rect->origin.y >= INT16_MIN &&
		rect->size.width >= 0 && rect->size.height >= 0 &&
		rect->origin.x + rect->size.width <= INT16_MAX && rect->origin.y + rect->size.height <= INT16_MAX;
}

void TXNSetHIRectBounds(TXNObject iTXNObject, const HIRect* iViewRect, const HIRect* iDestinationRect, Boolean iUpdate)
{
	if ((iViewRect && !fitsQDRect(iViewRect)) || (iDestinationRect && !fitsQDRect(iDestinationRect)))
		return;
	Rect view = iViewRect ? rectOfHIRect(iViewRect) : (Rect) { 0 };
	Rect dest = iDestinationRect ? rectOfHIRect(iDestinationRect) : (Rect) { 0 };
	TXNLongRect destination = { dest.top, dest.left, dest.bottom, dest.right };

	TXNSetRectBounds(iTXNObject, iViewRect ? &view : NULL, iDestinationRect ? &destination : NULL, iUpdate);
}

static TXNLongRect textBounds(Object* o, Rect view)
{
	layout(o);
	SInt32 left = view.left + o->margins.leftMargin;
	SInt32 top = view.top + o->margins.topMargin;

	return (TXNLongRect) { top, left, top + ceil(o->contentHeight), left + ceil(o->contentWidth) };
}

OSStatus TXNGetRectBounds(TXNObject iTXNObject, Rect* oViewRect, TXNLongRect* oDestinationRect, TXNLongRect* oTextRect)
{
	Object* o = objectOf(iTXNObject);

	if (!o)
		return paramErr;
	Rect view;
	viewRect(o, &view);
	if (oViewRect)
		*oViewRect = view;
	if (oDestinationRect)
		*oDestinationRect = o->hasDestination ? o->destination :
			(TXNLongRect) { view.top, view.left, view.bottom, view.right };
	if (oTextRect)
		*oTextRect = textBounds(o, view);
	return noErr;
}

OSStatus TXNGetHIRect(TXNObject iTXNObject, TXNRectKey iTXNRectKey, HIRect* oRectangle)
{
	Object* o = objectOf(iTXNObject);
	Rect view;
	TXNLongRect bounds;

	if (!o || !oRectangle)
		return paramErr;
	viewRect(o, &view);
	switch (iTXNRectKey)
	{
		case kTXNViewRectKey:
			bounds = (TXNLongRect) { view.top, view.left, view.bottom, view.right };
			break;
		case kTXNDestinationRectKey:
			TXNGetRectBounds(o, NULL, &bounds, NULL);
			break;
		case kTXNTextRectKey:
			bounds = textBounds(o, view);
			break;
		case kTXNVerticalScrollBarRectKey:
		case kTXNHorizontalScrollBarRectKey:
		{
			ControlRef bar = iTXNRectKey == kTXNVerticalScrollBarRectKey ? o->vScroll : o->hScroll;
			*oRectangle = CGRectZero;
			return bar ? HIViewGetFrame(bar, oRectangle) : noErr;
		}
		default:
			return paramErr;
	}
	*oRectangle = CGRectMake(bounds.left, bounds.top, (CGFloat) bounds.right - bounds.left,
		(CGFloat) bounds.bottom - bounds.top);
	return noErr;
}

void TXNRecalcTextLayout(TXNObject iTXNObject)
{
	Object* o = objectOf(iTXNObject);
	if (o)
	{
		o->layoutValid = false;
		layout(o);
	}
}

OSStatus TXNScroll(TXNObject iTXNObject, TXNScrollUnit iVerticalScrollUnit, TXNScrollUnit iHorizontalScrollUnit,
	SInt32* ioVerticalDelta, SInt32* ioHorizontalDelta)
{
	Object* o = objectOf(iTXNObject);

	if (!o || iVerticalScrollUnit > kTXNScrollUnitsInViewRects || iHorizontalScrollUnit > kTXNScrollUnitsInViewRects)
		return paramErr;
	if (ioHorizontalDelta && *ioHorizontalDelta && iHorizontalScrollUnit == kTXNScrollUnitsInLines)
		return paramErr;
	layout(o);
	if (!o->layoutValid)
		return memFullErr;
	Rect view;
	viewRect(o, &view);

	CGFloat oldX = o->scrollX, oldY = o->scrollY;
	if (ioHorizontalDelta)
		o->scrollX += (CGFloat) *ioHorizontalDelta * (iHorizontalScrollUnit == kTXNScrollUnitsInViewRects ?
			view.right - view.left : 1);
	if (ioVerticalDelta)
	{
		if (iVerticalScrollUnit == kTXNScrollUnitsInLines && *ioVerticalDelta && o->nLines)
		{
			CFIndex line = 0;
			while (line + 1 < o->nLines && o->lines[line + 1].top <= oldY)
				line++;
			SInt64 target = (SInt64) line + *ioVerticalDelta;
			o->scrollY = target < 0 ? 0 : target >= o->nLines ? o->contentHeight : o->lines[target].top;
		}
		else
			o->scrollY += (CGFloat) *ioVerticalDelta * (iVerticalScrollUnit == kTXNScrollUnitsInViewRects ?
				view.bottom - view.top : 1);
	}
	clampScroll(o);
	// GUESS: the result reports the actual distance in pixels after clipping.
	if (ioVerticalDelta)
		*ioVerticalDelta = o->scrollY - oldY;
	if (ioHorizontalDelta)
		*ioHorizontalDelta = o->scrollX - oldX;
	redraw(o);
	notifyScrollInfo(o);
	return noErr;
}

void TXNRegisterScrollInfoProc(TXNObject iTXNObject, TXNScrollInfoUPP iTXNScrollInfoUPP, SInt32 iRefCon)
{
	Object* o = objectOf(iTXNObject);

	if (o)
	{
		o->scrollInfo = iTXNScrollInfoUPP;
		o->scrollInfoRefCon = iRefCon;
		clampScroll(o);
		notifyScrollInfo(o);
	}
}

OSStatus TXNSetScrollbarState(TXNObject iTXNObject, TXNScrollBarState iActiveState)
{
	return TXNActivate(iTXNObject, 1, iActiveState);
}

OSStatus TXNHIPointToOffset(TXNObject iTXNObject, const HIPoint* iHIPoint, TXNOffset* oOffset)
{
	Object* o = objectOf(iTXNObject);

	if (!o || !iHIPoint || !oOffset)
		return paramErr;
	*oOffset = offsetAt(o, iHIPoint->x, iHIPoint->y);
	return noErr;
}

OSStatus TXNOffsetToHIPoint(TXNObject iTXNObject, TXNOffset iOffset, HIPoint* oHIPoint)
{
	Object* o = objectOf(iTXNObject);

	if (!o || !oHIPoint || iOffset > (TXNOffset) lengthOf(o))
		return paramErr;
	*oHIPoint = caretPoint(o, iOffset, NULL);
	return o->layoutValid ? noErr : memFullErr;
}

OSStatus TXNIsObjectAttachedToSpecificWindow(TXNObject iTXNObject, WindowRef iWindow, Boolean* oAttached)
{
	Object* o = objectOf(iTXNObject);

	if (!o || !iWindow || !oAttached)
		return paramErr;
	*oAttached = o->window == iWindow;
	return noErr;
}

OSStatus TXNSetFontDefaults(TXNObject iTXNObject, ItemCount iCount, const TXNMacOSPreferredFontDescription iFontDefaults[])
{
	Object* o = objectOf(iTXNObject);
	if (!o || (iCount && !iFontDefaults) || iCount > SIZE_MAX / sizeof(*iFontDefaults))
		return paramErr;
	TXNMacOSPreferredFontDescription* copy = NULL;
	CharStyle style = g_hasDefaultStyle ? g_defaultStyle : builtinStyle();
	if (iCount)
	{
		copy = malloc(iCount * sizeof(*copy));
		if (!copy)
			return memFullErr;
		memcpy(copy, iFontDefaults, iCount * sizeof(*copy));
		const TXNMacOSPreferredFontDescription* font = &copy[0];
		if (font->fontID <= INT16_MAX)
			style.family = font->fontID;
		if (font->pointSize > 0)
			style.size = font->pointSize;
		style.face = font->fontStyle;
	}
	free(o->fontDefaults);
	o->fontDefaults = copy;
	o->fontDefaultCount = iCount;
	o->defaultStyle = style;
	o->layoutValid = false;
	redraw(o);
	return noErr;
}

OSStatus TXNGetFontDefaults(TXNObject iTXNObject, ItemCount* ioCount, TXNMacOSPreferredFontDescription oFontDefaults[])
{
	Object* o = objectOf(iTXNObject);
	if (!o || !ioCount)
		return paramErr;

	ItemCount capacity = *ioCount;
	// GUESS: report the required count and leave an undersized buffer alone.
	*ioCount = o->fontDefaultCount;
	if (!oFontDefaults)
		return noErr;
	if (capacity < o->fontDefaultCount)
		return paramErr;
	if (o->fontDefaultCount)
		memcpy(oFontDefaults, o->fontDefaults, o->fontDefaultCount * sizeof(*oFontDefaults));
	return noErr;
}

struct OpaqueTXNFontMenuObject {
	MenuRef menu;
	MenuID id;
};

OSStatus TXNNewFontMenuObject(MenuRef iFontMenuHandle, SInt16 iMenuID, SInt16 iStartHierMenuID,
	TXNFontMenuObject* oTXNFontMenuObject)
{
	if (!oTXNFontMenuObject)
		return paramErr;
	*oTXNFontMenuObject = NULL;
	if (!iFontMenuHandle)
		return paramErr;

	TXNFontMenuObject object = calloc(1, sizeof(*object));
	if (!object)
		return memFullErr;
	OSStatus status = RetainMenu(iFontMenuHandle);
	if (status == noErr)
	{
		status = CreateStandardFontMenu(iFontMenuHandle, CountMenuItems(iFontMenuHandle), iStartHierMenuID, 0, NULL);
		if (status != noErr)
			ReleaseMenu(iFontMenuHandle);
	}
	if (status != noErr)
	{
		free(object);
		return status;
	}
	object->menu = iFontMenuHandle;
	object->id = iMenuID;
	*oTXNFontMenuObject = object;
	return noErr;
}

OSStatus TXNGetFontMenuHandle(TXNFontMenuObject iFontMenuObject, MenuRef* oFontMenuHandle)
{
	if (!iFontMenuObject || !oFontMenuHandle)
		return paramErr;
	*oFontMenuHandle = iFontMenuObject->menu;
	return noErr;
}

OSStatus TXNDisposeFontMenuObject(TXNFontMenuObject iFontMenuObject)
{
	if (!iFontMenuObject)
		return paramErr;
	OSStatus status = ReleaseMenu(iFontMenuObject->menu);
	free(iFontMenuObject);
	return status;
}

OSStatus TXNDoFontMenuSelection(TXNObject iTXNObject, TXNFontMenuObject iTXNFontMenuObject, SInt16 iMenuID, SInt16 iMenuItem)
{
	if (!objectOf(iTXNObject) || !iTXNFontMenuObject || iMenuItem <= 0)
		return paramErr;
	MenuRef menu = iMenuID == iTXNFontMenuObject->id ? iTXNFontMenuObject->menu : GetMenuHandle(iMenuID);
	if (!menu)
		return paramErr;
	SInt16 font = 0, style = 0;
	OSStatus status = GetFontFamilyFromMenuSelection(menu, iMenuItem, &font, &style);
	if (status != noErr)
		return status;

	const TXNTypeAttributes attributes[] = {
		{ .tag = kTXNQDFontFamilyIDAttribute, .size = sizeof(font), .data.dataValue = font },
		{ .tag = kTXNQDFontStyleAttribute, .size = sizeof(Style), .data.dataValue = style },
	};
	return TXNSetTypeAttributes(iTXNObject, sizeof(attributes) / sizeof(*attributes), attributes,
		kTXNUseCurrentSelection, kTXNUseCurrentSelection);
}

OSStatus TXNPrepareFontMenu(TXNObject iTXNObject, TXNFontMenuObject iTXNFontMenuObject)
{
	if (!objectOf(iTXNObject) || !iTXNFontMenuObject)
		return paramErr;
	ItemCount hierMenus;
	return UpdateStandardFontMenu(iTXNFontMenuObject->menu, &hierMenus);
}

OSStatus TXNCopyTypeIdentifiersForRange(TXNObject iTXNObject, TXNOffset iStartOffset, TXNOffset iEndOffset,
	CFArrayRef* oTypeIdentifiersForRange)
{
	Object* o = objectOf(iTXNObject);
	CFRange range;
	if (!o || !oTypeIdentifiersForRange)
		return paramErr;
	*oTypeIdentifiersForRange = NULL;
	OSStatus status = rangeOf(o, iStartOffset, iEndOffset, &range);
	if (status != noErr)
		return status;
	const void* type = CFSTR("public.plain-text");
	*oTypeIdentifiersForRange = CFArrayCreate(NULL, &type, range.length ? 1 : 0, &kCFTypeArrayCallBacks);
	return *oTypeIdentifiersForRange ? noErr : memFullErr;
}

static bool isFileURL(CFURLRef url)
{
	if (!url || CFGetTypeID(url) != CFURLGetTypeID())
		return false;
	CFStringRef scheme = CFURLCopyScheme(url);
	bool file = scheme && CFEqual(scheme, CFSTR("file"));
	if (scheme)
		CFRelease(scheme);
	return file;
}

OSStatus TXNWriteRangeToCFURL(TXNObject iTXNObject, TXNOffset iStartOffset, TXNOffset iEndOffset,
	CFDictionaryRef iDataOptions, CFDictionaryRef iDocumentAttributes, CFURLRef iFileURL)
{
	Object* o = objectOf(iTXNObject);
	CFRange range;
	if (!o || !isFileURL(iFileURL) ||
		(iDataOptions && CFGetTypeID(iDataOptions) != CFDictionaryGetTypeID()) ||
		(iDocumentAttributes && CFGetTypeID(iDocumentAttributes) != CFDictionaryGetTypeID()))
		return paramErr;
	if ((iDataOptions && CFDictionaryGetCount(iDataOptions)) ||
		(iDocumentAttributes && CFDictionaryGetCount(iDocumentAttributes)))
		return unimpErr; // Text output currently has no document attributes.
	OSStatus status = rangeOf(o, iStartOffset, iEndOffset, &range);
	if (status != noErr)
		return status;

	CFStringRef string = CFStringCreateWithSubstring(NULL, CFAttributedStringGetString(o->text), range);
	if (!string)
		return memFullErr;
	// GUESS: write unadorned Unicode text as UTF-8 when there is no format request.
	CFDataRef bytes = CFStringCreateExternalRepresentation(NULL, string, kCFStringEncodingUTF8, 0);
	CFRelease(string);
	if (!bytes)
		return memFullErr;

	SInt32 error = 0;
	Boolean written = CFURLWriteDataAndPropertiesToResource(iFileURL, bytes, NULL, &error);
	CFRelease(bytes);
	return written ? noErr : error ? error : ioErr;
}

OSStatus TXNReadFromCFURL(TXNObject iTXNObject, TXNOffset iStartOffset, TXNOffset iEndOffset,
	CFDictionaryRef iDataOptions, CFURLRef iFileURL, CFDictionaryRef* oDocumentAttributes)
{
	Object* o = objectOf(iTXNObject);
	CFRange range;
	if (oDocumentAttributes)
		*oDocumentAttributes = NULL;
	if (!o || !isFileURL(iFileURL) || (iDataOptions && CFGetTypeID(iDataOptions) != CFDictionaryGetTypeID()))
		return paramErr;
	if (iDataOptions && CFDictionaryGetCount(iDataOptions))
		return unimpErr;
	OSStatus status = rangeOf(o, iStartOffset, iEndOffset, &range);
	if (status != noErr)
		return status;

	SInt32 error = 0;
	CFDataRef bytes = NULL;
	if (!CFURLCreateDataAndPropertiesFromResource(NULL, iFileURL, &bytes, NULL, NULL, &error))
		return error ? error : ioErr;
	if (!bytes)
		return ioErr;

	const UInt8* raw = CFDataGetBytePtr(bytes);
	CFIndex length = CFDataGetLength(bytes);
	if (length >= 5 && memcmp(raw, "{\\rtf", 5) == 0)
	{
		CFRelease(bytes);
		return unimpErr; // Rich text needs a document importer.
	}
	CFStringEncoding encoding = kCFStringEncodingUTF8;
	if (length >= 2 && ((raw[0] == 0xFE && raw[1] == 0xFF) || (raw[0] == 0xFF && raw[1] == 0xFE)))
		encoding = kCFStringEncodingUnicode;
	CFStringRef string = CFStringCreateFromExternalRepresentation(NULL, bytes, encoding);
	if (!string && encoding == kCFStringEncodingUTF8)
		string = CFStringCreateFromExternalRepresentation(NULL, bytes, kCFStringEncodingMacRoman);
	CFRelease(bytes);
	if (!string)
		return paramErr;
	programReplace(o, range, string, iStartOffset == kTXNUseCurrentSelection || iEndOffset == kTXNUseCurrentSelection);
	CFRelease(string);
	return noErr;
}

OSStatus TXNSetDataFromCFURLRef(TXNObject iTXNObject, CFURLRef iURL, TXNOffset iStartOffset, TXNOffset iEndOffset)
{
	return TXNReadFromCFURL(iTXNObject, iStartOffset, iEndOffset, NULL, iURL, NULL);
}

#include "MacTextEditorExtras.inc"
#endif // !__LP64__
