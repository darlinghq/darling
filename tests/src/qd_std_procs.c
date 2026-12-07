/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Darling is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Darling.  If not, see <http://www.gnu.org/licenses/>.
 */

// The bottleneck procedures of a port (32-bit only): SetStdCProcs and SetStdProcs fill every field with the standard procedure;
// every drawing call goes through the procedure of its kind in the port's record; ovals, round rectangles and arcs; the picture
// procedures (putPicProc while recording, getPicProc, commentProc and opcodeProc while playing). Which procedure a call goes
// through, how often and with which arguments was observed on Mac OS X 10.14.4 (i386) with counting procedures; the pixels of
// small circles are those of the same system. A procedure of the application is called with a hidden pen too (its call of the
// standard procedure then draws nothing).

#include <ApplicationServices/ApplicationServices.h>
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>

static int failures = 0;

static void expect(const char* what, int ok)
{
	if (!ok) {
		printf("FAIL: %s\n", what);
		failures++;
	}
}

#ifndef __LP64__

// --- counting procedures: each counts, remembers its arguments and calls the standard one
static int cText, cLine, cRect, cRRect, cOval, cArc, cPoly, cRgn, cBits, cComment, cTxMeas, cGetPic, cPutPic, cOpcode;
static int lastVerb, lastA, lastB, lastKind, lastSize, lastCount;
static unsigned lastOpcode;
static int lastVersion;
static long putBytes;

static void mText(short n, const void* t, Point a, Point b) { cText++; lastCount = n; StdText(n, t, a, b); }
static void mLine(Point p) { cLine++; StdLine(p); }
static void mRect(GrafVerb v, const Rect* r) { cRect++; lastVerb = v; StdRect(v, r); }
static void mRRect(GrafVerb v, const Rect* r, short w, short h) { cRRect++; lastVerb = v; lastA = w; lastB = h; StdRRect(v, r, w, h); }
static void mOval(GrafVerb v, const Rect* r) { cOval++; lastVerb = v; StdOval(v, r); }
static void mArc(GrafVerb v, const Rect* r, short s, short a) { cArc++; lastVerb = v; lastA = s; lastB = a; StdArc(v, r, s, a); }
static void mPoly(GrafVerb v, PolyHandle p) { cPoly++; lastVerb = v; StdPoly(v, p); }
static void mRgn(GrafVerb v, RgnHandle r) { cRgn++; lastVerb = v; StdRgn(v, r); }
static void mBits(const BitMap* s, const Rect* sr, const Rect* dr, short m, RgnHandle mask) { cBits++; StdBits(s, sr, dr, m, mask); }
static void mComment(short k, short n, Handle h) { cComment++; lastKind = k; lastSize = n; StdComment(k, n, h); }
static short mTxMeas(short n, const void* t, Point* a, Point* b, struct FontInfo* i) { cTxMeas++; return StdTxMeas(n, t, a, b, i); }
static void mGetPic(void* d, short n) { cGetPic++; StdGetPic(d, n); }
static void mPutPic(const void* d, short n) { cPutPic++; putBytes += n; StdPutPic(d, n); }
static void mOpcode(const Rect* f, const Rect* t, UInt16 o, SInt16 v) { cOpcode++; lastOpcode = o; lastVersion = v; StdOpcode(f, t, o, v); }

static void reset(void)
{
	cText = cLine = cRect = cRRect = cOval = cArc = cPoly = cRgn = cBits = cComment = cTxMeas = cGetPic = cPutPic = cOpcode = 0;
	lastVerb = lastA = lastB = lastKind = lastSize = lastCount = lastVersion = 0;
	lastOpcode = 0;
	putBytes = 0;
}

// The counts of the procedures in the order text, line, rect, rrect, oval, arc, poly, rgn, bits, comment, txmeas.
static int counts(const char* spec)
{
	int have[11] = {cText, cLine, cRect, cRRect, cOval, cArc, cPoly, cRgn, cBits, cComment, cTxMeas};
	int want[11], n = 0;
	for (const char* s = spec; *s && n < 11; s++)
		want[n++] = *s - '0';
	for (int i = 0; i < n; i++)
		if (have[i] != want[i])
			return 0;
	return n == 11;
}

static void checkCalls(const char* call, const char* spec)
{
	char what[96];
	snprintf(what, sizeof(what), "%s goes through the procedures %s", call, spec);
	expect(what, counts(spec));
	reset();
}

enum { W = 80, H = 60 };
static GWorldPtr world, source;
static unsigned char pixels[H][W];

static int ink(void)
{
	PixMapHandle pm = GetGWorldPixMap(world);
	LockPixels(pm);
	unsigned char* base = (unsigned char*) GetPixBaseAddr(pm);
	long rb = GetPixRowBytes(pm);
	int n = 0;
	for (int y = 0; y < H; y++)
		for (int x = 0; x < W; x++) {
			pixels[y][x] = base[y * rb + x * 4 + 1] != 255;
			n += pixels[y][x];
		}
	UnlockPixels(pm);
	return n;
}

static void clearWorld(void)
{
	SetPort((GrafPtr) world);
	while (GetPortPenVisibility(world) < 0)
		ShowPen();
	PenNormal();
	Rect all = {0, 0, H, W};
	RGBColor white = {0xFFFF, 0xFFFF, 0xFFFF}, black = {0, 0, 0};
	RGBForeColor(&white);
	PaintRect(&all);
	RGBForeColor(&black);
	RGBBackColor(&white);
	ClipRect(&all);
	Pattern whitePat = {{0, 0, 0, 0, 0, 0, 0, 0}};
	BackPat(&whitePat);
}

static const unsigned char ab[] = {2, 'a', 'b'};
static const unsigned char hello[] = {5, 'H', 'e', 'l', 'l', 'o'};

static void testFields(void)
{
	CQDProcs c;
	memset(&c, 0xAB, sizeof(c));
	SetStdCProcs(&c);
	expect("SetStdCProcs: textProc is StdText", c.textProc == StdText);
	expect("SetStdCProcs: lineProc is StdLine", c.lineProc == StdLine);
	expect("SetStdCProcs: rectProc is StdRect", c.rectProc == StdRect);
	expect("SetStdCProcs: rRectProc is StdRRect", c.rRectProc == StdRRect);
	expect("SetStdCProcs: ovalProc is StdOval", c.ovalProc == StdOval);
	expect("SetStdCProcs: arcProc is StdArc", c.arcProc == StdArc);
	expect("SetStdCProcs: polyProc is StdPoly", c.polyProc == StdPoly);
	expect("SetStdCProcs: rgnProc is StdRgn", c.rgnProc == StdRgn);
	expect("SetStdCProcs: bitsProc is StdBits", c.bitsProc == StdBits);
	expect("SetStdCProcs: commentProc is StdComment", c.commentProc == StdComment);
	expect("SetStdCProcs: txMeasProc is StdTxMeas", c.txMeasProc == StdTxMeas);
	expect("SetStdCProcs: getPicProc is StdGetPic", c.getPicProc == StdGetPic);
	expect("SetStdCProcs: putPicProc is StdPutPic", c.putPicProc == StdPutPic);
	expect("SetStdCProcs: opcodeProc is StdOpcode", c.opcodeProc == StdOpcode);
	expect("SetStdCProcs: the reserved fields are NULL", !c.newProc1 && !c.newProc2 && !c.newProc3 && !c.newProc4 && !c.newProc5 && !c.newProc6);
	expect("the record is twenty pointers", sizeof(CQDProcs) == 20 * sizeof(void*));
	QDProcs q;
	memset(&q, 0xAB, sizeof(q));
	SetStdProcs(&q);
	expect("SetStdProcs fills the thirteen procedures of a classic port record", q.textProc == StdText && q.lineProc == StdLine
		&& q.rectProc == StdRect && q.rRectProc == StdRRect && q.ovalProc == StdOval && q.arcProc == StdArc && q.polyProc == StdPoly
		&& q.rgnProc == StdRgn && q.bitsProc == StdBits && q.commentProc == StdComment && q.txMeasProc == StdTxMeas
		&& q.getPicProc == StdGetPic && q.putPicProc == StdPutPic);
	expect("SetStdProcs: the record has thirteen pointers", sizeof(QDProcs) == 13 * sizeof(void*));
}

static CQDProcs procs;

static void testRouting(void)
{
	SetStdCProcs(&procs);
	procs.textProc = mText; procs.lineProc = mLine; procs.rectProc = mRect; procs.rRectProc = mRRect; procs.ovalProc = mOval;
	procs.arcProc = mArc; procs.polyProc = mPoly; procs.rgnProc = mRgn; procs.bitsProc = mBits; procs.commentProc = mComment;
	procs.txMeasProc = mTxMeas; procs.getPicProc = mGetPic; procs.putPicProc = mPutPic; procs.opcodeProc = mOpcode;
	clearWorld();
	Rect r = {5, 5, 30, 50};
	Pattern solid = {{0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF}};
	RgnHandle rgn = NewRgn();
	RectRgn(rgn, &r);
	PolyHandle poly = OpenPoly();
	MoveTo(5, 5);
	LineTo(35, 10);
	LineTo(20, 25);
	LineTo(5, 5);
	ClosePoly();
	SetPortGrafProcs(world, &procs);
	reset();
	MoveTo(1, 1); LineTo(20, 20);                         checkCalls("LineTo", "01000000000");
	Line(3, 3);                                           checkCalls("Line", "01000000000");
	FrameRect(&r);                                        expect("FrameRect verb", lastVerb == kQDGrafVerbFrame); checkCalls("FrameRect", "00100000000");
	PaintRect(&r);                                        expect("PaintRect verb", lastVerb == kQDGrafVerbPaint); checkCalls("PaintRect", "00100000000");
	EraseRect(&r);                                        expect("EraseRect verb", lastVerb == kQDGrafVerbErase); checkCalls("EraseRect", "00100000000");
	InvertRect(&r);                                       expect("InvertRect verb", lastVerb == kQDGrafVerbInvert); checkCalls("InvertRect", "00100000000");
	FillRect(&r, &solid);                                 expect("FillRect verb", lastVerb == kQDGrafVerbFill); checkCalls("FillRect", "00100000000");
	FrameRoundRect(&r, 8, 6);                             expect("FrameRoundRect arguments", lastVerb == kQDGrafVerbFrame && lastA == 8 && lastB == 6); checkCalls("FrameRoundRect", "00010000000");
	PaintRoundRect(&r, 8, 6);                             checkCalls("PaintRoundRect", "00010000000");
	FillRoundRect(&r, 8, 6, &solid);                      expect("FillRoundRect verb", lastVerb == kQDGrafVerbFill); checkCalls("FillRoundRect", "00010000000");
	FrameOval(&r);                                        checkCalls("FrameOval", "00001000000");
	PaintOval(&r);                                        checkCalls("PaintOval", "00001000000");
	EraseOval(&r);                                        expect("EraseOval verb", lastVerb == kQDGrafVerbErase); checkCalls("EraseOval", "00001000000");
	InvertOval(&r);                                       checkCalls("InvertOval", "00001000000");
	FillOval(&r, &solid);                                 expect("FillOval verb", lastVerb == kQDGrafVerbFill); checkCalls("FillOval", "00001000000");
	FrameArc(&r, 10, 80);                                 expect("FrameArc arguments", lastVerb == kQDGrafVerbFrame && lastA == 10 && lastB == 80); checkCalls("FrameArc", "00000100000");
	PaintArc(&r, 10, 80);                                 checkCalls("PaintArc", "00000100000");
	FillArc(&r, 10, 80, &solid);                          checkCalls("FillArc", "00000100000");
	FramePoly(poly);                                      checkCalls("FramePoly", "00000010000");
	FillPoly(poly, &solid);                               checkCalls("FillPoly", "00000010000");
	FrameRgn(rgn);                                        checkCalls("FrameRgn", "00000001000");
	FillRgn(rgn, &solid);                                 checkCalls("FillRgn", "00000001000");
	MoveTo(5, 40); DrawString(ab);                        expect("DrawString byte count", lastCount == 2); checkCalls("DrawString", "10000000001");
	DrawChar('x');                                        checkCalls("DrawChar", "10000000001");
	{ char t[] = "hello"; DrawText(t, 1, 3);              expect("DrawText byte count", lastCount == 3); checkCalls("DrawText", "10000000001"); }
	(void) StringWidth(ab);                               checkCalls("StringWidth", "00000000001");
	(void) CharWidth('a');                                checkCalls("CharWidth", "00000000001");
	{ char t[] = "hello"; (void) TextWidth(t, 0, 5);      checkCalls("TextWidth", "00000000001"); }
	{ FontInfo fi; GetFontInfo(&fi);                      checkCalls("GetFontInfo", "00000000001"); }
	CopyBits(GetPortBitMapForCopyBits(source), GetPortBitMapForCopyBits(world), &r, &r, srcCopy, NULL);
	                                                      checkCalls("CopyBits", "00000000100");
	{ RgnHandle up = NewRgn(); ScrollRect(&r, 3, 3, up);  expect("ScrollRect erases the uncovered part", lastVerb == kQDGrafVerbErase); checkCalls("ScrollRect", "00000001100"); DisposeRgn(up); }
	{ PixPatHandle pp = NewPixPat(); RGBColor g = {0, 0xFFFF, 0}; MakeRGBPat(pp, &g);
	  FillCRect(&r, pp);                                  checkCalls("FillCRect", "00100000000");
	  FillCRgn(rgn, pp);                                  checkCalls("FillCRgn", "00000001000"); DisposePixPat(pp); }
	// a copy into another map does not go through the procedure of the port
	{ GrafPtr saved; GetPort(&saved); SetPort((GrafPtr) source);
	  CopyBits(GetPortBitMapForCopyBits(world), GetPortBitMapForCopyBits(source), &r, &r, srcCopy, NULL);
	  SetPort(saved); checkCalls("CopyBits into another port", "00000000000"); }
	// with a hidden pen the procedures are called all the same
	HidePen();
	FrameRect(&r);                                        checkCalls("FrameRect with a hidden pen", "00100000000");
	PaintRoundRect(&r, 8, 6);                             checkCalls("PaintRoundRect with a hidden pen", "00010000000");
	CopyBits(GetPortBitMapForCopyBits(source), GetPortBitMapForCopyBits(world), &r, &r, srcCopy, NULL);
	                                                      checkCalls("CopyBits with a hidden pen", "00000000100");
	DrawString(ab);                                       checkCalls("DrawString with a hidden pen", "10000000001");
	MoveTo(1, 1); LineTo(9, 9);                           checkCalls("LineTo with a hidden pen", "01000000000");
	ShowPen();
	SetPortGrafProcs(world, NULL);
	DisposeRgn(rgn);
	KillPoly(poly);
	expect("a port without procedures calls none", (FrameOval(&r), cOval == 0));
}

static void testPictures(void)
{
	clearWorld();
	SetPortGrafProcs(world, &procs);
	Rect frame = {0, 0, H, W}, r = {5, 5, 30, 50};
	Pattern solid = {{0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF}};
	reset();
	PicHandle pic = OpenPicture(&frame);
	expect("OpenPicture writes the header through the putPicProc", pic != NULL && cPutPic > 0 && putBytes > 0);
	reset();
	FrameRect(&r);
	PaintOval(&r);
	FillRoundRect(&r, 8, 6, &solid);
	FrameArc(&r, 10, 80);
	Handle data = NewHandle(4);
	PicComment(100, 4, data);
	expect("PicComment goes through the comment procedure", cComment == 1 && lastKind == 100 && lastSize == 4);
	expect("recorded drawing is written through the putPicProc", cPutPic > 0 && putBytes > 0);
	reset();
	ClosePicture();
	expect("ClosePicture writes the end through the putPicProc", cPutPic >= 1 && putBytes == 2);
	reset();
	DrawPicture(pic, &frame);
	expect("DrawPicture reads through the getPicProc", cGetPic > 0);
	expect("DrawPicture: the header goes to the opcode procedure", cOpcode == 1 && lastOpcode == 0x0C00 && lastVersion == 0x02FF);
	expect("DrawPicture: the comment goes to the comment procedure", cComment == 1 && lastKind == 100 && lastSize == 4);
	expect("DrawPicture: the shapes go through their procedures", cRect == 1 && cOval == 1 && cRRect == 1 && cArc == 1);
	// without procedures the same picture draws the same shapes
	SetPortGrafProcs(world, NULL);
	SetPort((GrafPtr) world);
	clearWorld();
	DrawPicture(pic, &frame);
	int played = ink();
	clearWorld();
	FrameRect(&r); PaintOval(&r); FillRoundRect(&r, 8, 6, &solid); FrameArc(&r, 10, 80);
	expect("playing a picture draws what was recorded", played > 0 && played == ink());
	DisposeHandle(data);
	KillPicture(pic);
	reset();
}

// The pixels of ovals: row widths of circles, as observed on Mac OS X 10.14.4.
static void rowWidths(int size, int* out)
{
	clearWorld();
	Rect r = {2, 3, 2 + size, 3 + size};
	PaintOval(&r);
	ink();
	for (int y = 0; y < size; y++) {
		int n = 0;
		for (int x = 0; x < W; x++)
			n += pixels[2 + y][x];
		out[y] = n;
	}
}

static void testOvals(void)
{
	static const int c8[] = {4, 6, 8, 8, 8, 8, 6, 4};
	static const int c9[] = {5, 7, 9, 9, 9, 9, 9, 7, 5};
	static const int c10[] = {4, 8, 8, 10, 10, 10, 10, 8, 8, 4};
	static const int c12[] = {4, 8, 10, 10, 12, 12, 12, 12, 10, 10, 8, 4};
	static const int c13[] = {5, 9, 11, 11, 13, 13, 13, 13, 13, 11, 11, 9, 5};
	static const int c14[] = {6, 8, 10, 12, 14, 14, 14, 14, 14, 14, 12, 10, 8, 6};
	const struct { int size; const int* widths; } circles[] = {{8, c8}, {9, c9}, {10, c10}, {12, c12}, {13, c13}, {14, c14}};
	for (size_t i = 0; i < sizeof(circles) / sizeof(circles[0]); i++) {
		int got[16];
		char what[64];
		rowWidths(circles[i].size, got);
		snprintf(what, sizeof(what), "the oval of a %d by %d rectangle has the pixels of Mac OS X", circles[i].size, circles[i].size);
		expect(what, memcmp(got, circles[i].widths, sizeof(int) * (size_t) circles[i].size) == 0);
	}
	// a round rectangle with no corners is the rectangle, one with corners as large as the rectangle is the oval
	Rect r = {4, 4, 44, 44};
	clearWorld(); PaintRect(&r); int rect = ink();
	clearWorld(); PaintRoundRect(&r, 0, 0); expect("a round rectangle with ovalWidth 0 is the rectangle", ink() == rect);
	clearWorld(); PaintOval(&r); int oval = ink();
	clearWorld(); PaintRoundRect(&r, 100, 100); expect("a round rectangle with larger corners is the oval", ink() == oval);
	clearWorld(); PaintRoundRect(&r, 16, 10); int round = ink();
	expect("a round rectangle is between the oval and the rectangle", round > oval && round < rect);
	expect("the corner of a round rectangle is empty and its middle is full", !pixels[4][4] && pixels[24][24] && pixels[4][24]);
	// the arcs of a circle in quarters cover the oval, once
	clearWorld(); PaintArc(&r, 0, 360); expect("an arc of 360 degrees is the oval", ink() == oval);
	int sum = 0;
	for (int start = 0; start < 360; start += 90) {
		clearWorld(); PaintArc(&r, (short) start, 90); sum += ink();
	}
	expect("four quarter arcs cover the oval without overlap", sum == oval);
	clearWorld(); PaintArc(&r, 0, 90);
	int quarter = ink(), top = 0, right = 0;
	for (int y = 0; y < H; y++)
		for (int x = 0; x < W; x++)
			if (pixels[y][x]) {
				top += y < 24;
				right += x >= 24;
			}
	expect("the arc from 0 degrees by 90 is the top right quarter", quarter > 0 && top == quarter && right == quarter);
	clearWorld(); PaintArc(&r, 0, -90); int back = ink();
	clearWorld(); PaintArc(&r, 270, 90);
	expect("a negative arc angle runs counterclockwise", back == ink() && back > 0);
	clearWorld(); FrameArc(&r, 0, 90); int frame = ink();
	expect("FrameArc draws the outline of the arc only", frame > 0 && frame < 90);
	clearWorld(); FrameOval(&r); int ring = ink();
	expect("FrameOval draws a ring", ring > 0 && ring < 200);
	clearWorld(); PenSize(3, 3); FrameOval(&r); expect("a thicker pen draws a thicker ring", ink() > ring);
	// 1 by 1 and empty rectangles
	Rect one = {10, 10, 11, 11}, empty = {10, 10, 10, 20};
	clearWorld(); PaintOval(&one); expect("the oval of a 1 by 1 rectangle is one pixel", ink() == 1);
	clearWorld(); PaintOval(&empty); expect("an empty rectangle has no oval", ink() == 0);
}

// With a hidden pen no verb of an oval, round rectangle or arc draws, with the pen visible every one does.
static void testHiddenShapes(void)
{
	Rect r = {5, 5, 35, 55};
	Pattern solid = {{0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF}};
	for (int shape = 0; shape < 3; shape++)
		for (int verb = 0; verb < 5; verb++)
			for (int hidden = 0; hidden <= 1; hidden++) {
				clearWorld();
				Rect all = {0, 0, H, W};
				if (verb == kQDGrafVerbErase)
					PaintRect(&all);
				int before = ink();
				if (hidden)
					HidePen();
				switch (shape) {
					case 0: switch (verb) { case 0: FrameOval(&r); break; case 1: PaintOval(&r); break; case 2: EraseOval(&r); break; case 3: InvertOval(&r); break; default: FillOval(&r, &solid); } break;
					case 1: switch (verb) { case 0: FrameRoundRect(&r, 8, 8); break; case 1: PaintRoundRect(&r, 8, 8); break; case 2: EraseRoundRect(&r, 8, 8); break; case 3: InvertRoundRect(&r, 8, 8); break; default: FillRoundRect(&r, 8, 8, &solid); } break;
					default: switch (verb) { case 0: FrameArc(&r, 0, 90); break; case 1: PaintArc(&r, 0, 90); break; case 2: EraseArc(&r, 0, 90); break; case 3: InvertArc(&r, 0, 90); break; default: FillArc(&r, 0, 90, &solid); }
				}
				if (hidden)
					ShowPen();
				int after = ink();
				char what[96];
				snprintf(what, sizeof(what), "shape %d verb %d %s", shape, verb, hidden ? "draws nothing with a hidden pen" : "draws with a visible pen");
				expect(what, hidden ? after == before : after != before);
			}
}

// A region that is defined collects the outline of an oval.
static void testRegionDefinition(void)
{
	clearWorld();
	Rect r = {5, 5, 25, 25};
	RgnHandle rgn = NewRgn();
	OpenRgn();
	FrameOval(&r);
	CloseRgn(rgn);
	expect("FrameOval inside OpenRgn adds the oval to the region", PtInRgn((Point){15, 15}, rgn) && !PtInRgn((Point){5, 5}, rgn)
		&& PtInRgn((Point){5, 15}, rgn));
	expect("and draws nothing", ink() == 0);
	DisposeRgn(rgn);
}

// the width of text drawn with the standard procedures: the pen moves by what the measuring procedure says, also when hidden
static void testText(void)
{
	clearWorld();
	TextFont(1);
	TextSize(12);
	short width = StringWidth(hello);
	Point pen;
	MoveTo(10, 30);
	HidePen();
	DrawString(hello);
	GetPen(&pen);
	ShowPen();
	expect("quirk_hidden_pen_text_moves_the_pen: a hidden pen moves with text (as on Mac OS X 10.14.4) and nothing is drawn", pen.h == 10 + width && ink() == 0);
	MoveTo(10, 30);
	DrawString(hello);
	GetPen(&pen);
	expect("DrawString moves the pen by StringWidth", pen.h == 10 + width && pen.v == 30 && ink() > 0);
	expect("TextWidth and StringWidth agree", TextWidth(hello + 1, 0, 5) == width);
	// a measuring procedure of the application decides the advance
	CQDProcs mine;
	SetStdCProcs(&mine);
	mine.txMeasProc = mTxMeas;
	SetPortGrafProcs(world, &mine);
	reset();
	MoveTo(10, 30);
	DrawString(hello);
	GetPen(&pen);
	SetPortGrafProcs(world, NULL);
	expect("DrawString measures through the txMeasProc once", cTxMeas == 1);
	expect("and the pen moves by that width", pen.h == 10 + width);
	reset();
}

#endif

int main(void)
{
#ifdef __LP64__
	printf("PASS (QuickDraw is 32-bit only)\n");
	return 0;
#else
	Rect bounds = {0, 0, H, W};
	expect("NewGWorld", NewGWorld(&world, 32, &bounds, NULL, NULL, 0) == noErr);
	expect("NewGWorld (source)", NewGWorld(&source, 32, &bounds, NULL, NULL, 0) == noErr);
	if (!world || !source)
		return 1;
	SetPort((GrafPtr) source);
	RGBColor brown = {0x8000, 0x4000, 0x2000};
	RGBForeColor(&brown);
	PaintRect(&bounds);
	SetPort((GrafPtr) world);
	testFields();
	testRouting();
	testPictures();
	testOvals();
	testHiddenShapes();
	testRegionDefinition();
	testText();
	DisposeGWorld(world);
	DisposeGWorld(source);
	if (failures == 0)
		printf("PASS\n");
	return failures ? 1 : 0;
#endif
}
