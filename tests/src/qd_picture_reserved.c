// Copyright (C) 2026 Lubos Dolezel
//
// DrawPicture passes over the operations of a picture that draw nothing by their data size, as the table of picture opcodes
// gives it (Imaging With QuickDraw, appendix A, "Picture Opcodes"): the reserved opcodes, and the text and highlight state
// ($002E glyphState is what a program of the time of QuickDraw GX writes before its text). The picture made here has one
// operation of each form of data size, and a rectangle painted after each: all of them must be there.
#include <QD/QD.h>
#include <stdio.h>
#include <string.h>

void DrawPicture(PicHandle, const Rect *);
void SetGWorld(CGrafPtr, GDHandle);
void RGBForeColor(const RGBColor *); void RGBBackColor(const RGBColor *);
void EraseRect(const Rect *); void GetCPixel(short, short, RGBColor *);

// The operations: the opcode and the number of bytes of data that follow it here; `head` are the first bytes of the data,
// the length word or long of the forms that have one, and `tail` bytes follow them.
static const struct {
	unsigned short op;
	unsigned char head[4], nhead;
	unsigned short tail;
} ops[] = {
	{0x002E, {0x00, 0x04}, 2, 4},   // glyphState: length word, data
	{0x002D, {0x00, 0x08}, 2, 8},   // lineJustify
	{0x0016, {0}, 0, 2},            // ChExtra
	{0x001C, {0}, 0, 0},            // HiliteMode: no data
	{0x001D, {0}, 0, 6},            // HiliteColor
	{0x0024, {0x00, 0x03}, 2, 3},   // reserved, length word, an odd length: the next opcode is word aligned
	{0x0035, {0}, 0, 8},
	{0x0065, {0}, 0, 12},
	{0x006D, {0}, 0, 4},
	{0x0075, {0x00, 0x0C}, 2, 10},  // reserved polygon: the size counts itself
	{0x0085, {0x00, 0x0A}, 2, 8},   // reserved region
	{0x009C, {0x00, 0x02}, 2, 2},
	{0x00B0, {0}, 0, 0},
	{0x00D0, {0x00, 0x00, 0x00, 0x05}, 4, 5},   // length long
	{0x0100, {0}, 0, 2},            // $0100 to $7FFF: twice the high byte
	{0x0BFF, {0}, 0, 22},
	{0x7F00, {0}, 0, 254},
	{0x8000, {0}, 0, 0},
	{0x8100, {0x00, 0x00, 0x00, 0x04}, 4, 4},
	{0xFFFF, {0x00, 0x00, 0x00, 0x02}, 4, 2},
};
#define COUNT ((int) (sizeof(ops) / sizeof(ops[0])))

static unsigned char picture[1024];
static int length;

static void word(unsigned w) { picture[length++] = (unsigned char) (w >> 8); picture[length++] = (unsigned char) w; }
static void frame_rect(int top, int left, int bottom, int right) { word(top); word(left); word(bottom); word(right); }

int main(void)
{
	int failures = 0;

	word(0);                                    // picSize (set below)
	frame_rect(0, 0, 8, 8 * COUNT);
	word(0x0011); word(0x02FF);                 // version 2
	word(0x0C00); word(0xFFFF); word(0);        // HeaderOp, version -1
	for (int i = 0; i < 10; i++) word(0);
	for (int i = 0; i < COUNT; i++) {
		word(ops[i].op);
		memcpy(picture + length, ops[i].head, ops[i].nhead);
		length += ops[i].nhead;
		memset(picture + length, 0xFF, ops[i].tail);   // data that must not be read as opcodes ($FFFF would be)
		length += ops[i].tail;
		if (length & 1) picture[length++] = 0;
		word(0x0031); frame_rect(0, 8 * i, 8, 8 * i + 8);   // paintRect
	}
	word(0x00FF);
	picture[0] = (unsigned char) (length >> 8);
	picture[1] = (unsigned char) length;

	Rect r; SetRect(&r, 0, 0, 8 * COUNT, 8);
	GWorldPtr g = NULL;
	if (NewGWorld(&g, 32, &r, NULL, NULL, 0) != noErr || !g) {
		printf("FAILED: no offscreen world\n");
		return 1;
	}
	SetGWorld(g, NULL);
	RGBColor white = {0xFFFF, 0xFFFF, 0xFFFF}, black = {0, 0, 0};
	RGBBackColor(&white); RGBForeColor(&black); EraseRect(&r);

	PicHandle pic = (PicHandle) NewHandle(length);
	if (!pic) return 1;
	memcpy(*pic, picture, length);
	DrawPicture(pic, &r);
	if (QDError() != noErr) {
		printf("FAIL: QDError %d\n", QDError());
		failures++;
	}
	for (int i = 0; i < COUNT; i++) {
		RGBColor c;
		GetCPixel((short) (8 * i + 4), 4, &c);
		if (c.red || c.green || c.blue) {
			printf("FAIL: nothing drawn after opcode $%04X\n", ops[i].op);
			failures++;
		}
	}

	DisposeHandle((Handle) pic);
	DisposeGWorld(g);
	printf(failures ? "FAILED: %d\n" : "PASSED\n", failures);
	return failures != 0;
}
