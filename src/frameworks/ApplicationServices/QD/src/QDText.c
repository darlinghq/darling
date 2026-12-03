/*
 * Copyright (C) 2026 fr4nck
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// QuickDraw text (32-bit only): DrawText, DrawString, DrawChar, TextWidth, StringWidth, CharWidth and GetFontInfo, drawn with Core Text through a Quartz context over the port's pixels (QDBridge.c).
// The text of the current port's font family (txFont), size (txSize, 0: 12 points) and style (bold and italic of
// txFace) is drawn from the pen location, on the baseline, in the foreground color, and the pen moves by the text's
// width. Transfer modes: srcCopy and patCopy fill the text's box with the background color first; the other modes
// draw over what is there (srcOr). The clip rectangle of the port applies; non-rectangular clip regions clip to their
// bounding box. The bytes are Mac OS Roman. The family numbers are those of the Font Manager (QDFonts.c): 0 is the
// system font, 1 and numbers that are no family the application font.
// Reference: Inside Macintosh: Text, chapter 3 (QuickDraw Text).
#ifndef __LP64__

#include <CoreGraphics/CoreGraphics.h>
#include <CoreText/CoreText.h>
#include <string.h>
#include "QDPortPrivate.h"

enum { kQDSystemFont = 0, kQDApplFont = 1 };
enum { kQDBold = 1, kQDItalic = 2 };
enum { kQDSrcCopy = 0, kQDPatCopy = 8 };

extern bool _QDFamilyName(short familyID, Str255 name);

static struct QDPort *text_port(void)
{
	struct QDPort *p = PORT_FROM(gCurrentPort);
	return p && QDPortIsLive(p) ? p : NULL;
}

static CTFontRef create_font(const struct QDPort *p)
{
	CGFloat size = p->txSize > 0 ? p->txSize : 12;
	CTFontRef font = NULL;
	// the family number names a family of the Font Manager; 0 is the system font, 1 and numbers that are no family the
	// application font
	if (p->txFont == kQDSystemFont) {
		font = CTFontCreateUIFontForLanguage(kCTFontUIFontSystem, size, NULL);
	} else if (p->txFont != kQDApplFont) {
		Str255 name;
		CFStringRef family = _QDFamilyName(p->txFont, name) ? CFStringCreateWithPascalString(NULL, name, kCFStringEncodingMacRoman) : NULL;
		if (family) {
			font = CTFontCreateWithName(family, size, NULL);
			CFRelease(family);
		}
	}
	if (!font)
		font = CTFontCreateUIFontForLanguage(kCTFontUIFontApplication, size, NULL);
	if (!font)
		font = CTFontCreateWithName(CFSTR("Helvetica"), size, NULL);
	CTFontSymbolicTraits traits = 0;
	if (p->txFace & kQDBold) traits |= kCTFontBoldTrait;
	if (p->txFace & kQDItalic) traits |= kCTFontItalicTrait;
	if (font && traits) {
		CTFontRef styled = CTFontCreateCopyWithSymbolicTraits(font, 0, NULL, traits, traits);
		if (styled) { CFRelease(font); font = styled; }
	}
	return font;
}

static CTLineRef create_line(const struct QDPort *p, const void *text, short firstByte, short byteCount, CGColorRef color)
{
	CFStringRef string = CFStringCreateWithBytes(NULL, (const UInt8 *) text + firstByte, byteCount, kCFStringEncodingMacRoman, false);
	if (!string)
		return NULL;
	CTFontRef font = create_font(p);
	CFTypeRef keys[2] = { kCTFontAttributeName, kCTForegroundColorAttributeName };
	CFTypeRef values[2] = { font, color };
	CFDictionaryRef attributes = CFDictionaryCreate(NULL, keys, values, color ? 2 : 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CFAttributedStringRef attributed = CFAttributedStringCreate(NULL, string, attributes);
	CTLineRef line = attributed ? CTLineCreateWithAttributedString(attributed) : NULL;
	if (attributed) CFRelease(attributed);
	CFRelease(attributes);
	if (font) CFRelease(font);
	CFRelease(string);
	return line;
}

short TextWidth(const void *text, short firstByte, short byteCount)
{
	struct QDPort *p = text_port();
	if (!p || !text || byteCount <= 0)
		return 0;
	CTLineRef line = create_line(p, text, firstByte, byteCount, NULL);
	if (!line)
		return 0;
	double width = CTLineGetTypographicBounds(line, NULL, NULL, NULL);
	CFRelease(line);
	return (short) (width + 0.5);
}

short StringWidth(ConstStr255Param s) { return s ? TextWidth(s, 1, s[0]) : 0; }
short CharWidth(CharParameter ch) { unsigned char c = (unsigned char) ch; return TextWidth(&c, 0, 1); }

void GetFontInfo(FontInfo *info)
{
	struct QDPort *p = text_port();
	if (!info)
		return;
	memset(info, 0, sizeof(*info));
	if (!p)
		return;
	CTFontRef font = create_font(p);
	if (!font)
		return;
	CGRect box = CTFontGetBoundingBox(font);
	info->ascent = (short) (CTFontGetAscent(font) + 0.5);
	info->descent = (short) (CTFontGetDescent(font) + 0.5);
	info->leading = (short) (CTFontGetLeading(font) + 0.5);
	info->widMax = (short) (box.size.width + 0.5);
	CFRelease(font);
}

// The metrics of the current port's font and size: ascent, descent, leading and the widest character, in Fixed points. The
// width table handle of the record is NULL (there is no width table).
void FontMetrics(FMetricRecPtr theMetrics)
{
	struct QDPort *p = text_port();
	if (!theMetrics)
		return;
	memset(theMetrics, 0, sizeof(*theMetrics));
	if (!p)
		return;
	CTFontRef font = create_font(p);
	if (!font)
		return;
	CGRect box = CTFontGetBoundingBox(font);
	theMetrics->ascent = (Fixed) (CTFontGetAscent(font) * 65536.0 + 0.5);
	theMetrics->descent = (Fixed) (CTFontGetDescent(font) * 65536.0 + 0.5);
	theMetrics->leading = (Fixed) (CTFontGetLeading(font) * 65536.0 + 0.5);
	theMetrics->widMax = (Fixed) (box.size.width * 65536.0 + 0.5);
	CFRelease(font);
}

void DrawText(const void *text, short firstByte, short byteCount)
{
	struct QDPort *p = text_port();
	if (!p || !text || byteCount <= 0)
		return;
	if (QDStdDrawingHidden(p))
		return;
	CGContextRef ctx = NULL;
	if (QDBeginCGContext((CGrafPtr) gCurrentPort, &ctx) != noErr || !ctx)
		return;
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGFloat fg[4] = { p->fgColor.red / 65535.0, p->fgColor.green / 65535.0, p->fgColor.blue / 65535.0, 1 };
	CGColorRef color = CGColorCreate(space, fg);
	CTLineRef line = create_line(p, text, firstByte, byteCount, color);
	if (line) {
		CGFloat ascent, descent;
		double width = CTLineGetTypographicBounds(line, &ascent, &descent, NULL);
		short height = (short) (p->portRect.bottom - p->portRect.top);
		// The context's origin is the bottom left of the port: flip to QuickDraw's y down, from portRect's top left.
		CGContextSaveGState(ctx);
		CGContextTranslateCTM(ctx, -p->portRect.left, height + p->portRect.top);
		CGContextScaleCTM(ctx, 1, -1);
		Rect clip = p->clipRect;
		if (p->clipRgn || p->clipIsRect)
			CGContextClipToRect(ctx, CGRectMake(clip.left, clip.top, clip.right - clip.left, clip.bottom - clip.top));
		if (p->txMode == kQDSrcCopy || p->txMode == kQDPatCopy) {
			CGContextSetRGBFillColor(ctx, p->bkColor.red / 65535.0, p->bkColor.green / 65535.0, p->bkColor.blue / 65535.0, 1);
			CGContextFillRect(ctx, CGRectMake(p->penLoc.h, p->penLoc.v - ascent, width, ascent + descent));
		}
		CGContextSetRGBFillColor(ctx, fg[0], fg[1], fg[2], 1);   // the glyphs are filled with the foreground color
		CGContextSetTextMatrix(ctx, CGAffineTransformMakeScale(1, -1));
		CGContextSetTextPosition(ctx, p->penLoc.h, p->penLoc.v);
		CTLineDraw(line, ctx);
		CGContextRestoreGState(ctx);
		p->penLoc.h = (short) (p->penLoc.h + (short) (width + 0.5));
		CFRelease(line);
	}
	CGColorRelease(color);
	CGColorSpaceRelease(space);
	QDEndCGContext((CGrafPtr) gCurrentPort, &ctx);
}

void DrawString(ConstStr255Param s) { if (s) DrawText(s, 1, s[0]); }
void DrawChar(CharParameter ch) { unsigned char c = (unsigned char) ch; DrawText(&c, 0, 1); }

#endif /* !__LP64__ */
