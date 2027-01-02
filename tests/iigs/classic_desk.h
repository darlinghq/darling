// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The classic screen of Darling's managers over the guest's screen memory, as a launcher sets it up, for the tests of the managers
#ifndef IIGS_CLASSIC_DESK_H
#define IIGS_CLASSIC_DESK_H

#include "iigs_managers.h"
#include "iigs_os.h"
#include "tool_call.h"

extern OSStatus _HIClassicScreenBegin(SInt16 width, SInt16 height, SInt16 scale, const char *title, const Pattern *desk, Boolean events);
extern OSStatus _HIClassicScreenSetMode(SInt16 width, SInt16 height, SInt16 across, SInt16 down);
extern CGError _CGSDisplaySetFramebufferMemory(CGDirectDisplayID display, void *memory, size_t size);
extern void _HIClassicSetControlLook(SInt32 look);
extern void _HIDialogsSetClassicProgram(Boolean classic);
extern void _HIMenuSetClassicAppleMenu(Boolean classic);

static struct iigs_qd qd;
static struct iigs_managers managers;
static int desk_width;
static uint64_t desk_ticks;

static uint64_t count_ticks(void *context)
{
	(void)context;
	return desk_ticks;
}

static uint16_t desk_window(void *context, struct iigs_desk_window_request *request)
{
	return iigs_managers_desk_window(context, request);
}

static uint16_t desk_menu(void *context, uint16_t menu, const struct iigs_desk_menu_entry *entries, size_t count)
{
	return iigs_managers_desk_menu(context, menu, entries, count);
}

/* QuickDraw's main device is the classic screen's only if that begins before anything makes a graphics world. */
static void open_screen(struct iigs_memory *memory, bool mode640)
{
	const short depth = mode640 ? 2 : 4;
	const char *system = "/System/Library/Frameworks/Carbon.framework/Versions/A/Resources/ClassicSystem.rsrc";
	FSRef ref;
	ResFileRefNum file;
	desk_width = mode640 ? 640 : 320;
	_HIClassicSetControlLook(1); /* the classic one: scroll bars have arrows */
	_HIDialogsSetClassicProgram(true);
	_HIMenuSetClassicAppleMenu(true);
	CHECK(FSPathMakeRef((const UInt8 *)system, &ref, NULL) == noErr && FSOpenResourceFile(&ref, 0, NULL, fsRdPerm, &file) == noErr);
	/* The pixels of 640 mode are half as wide as the others, as the launcher has them. */
	CHECK(_HIClassicScreenBegin(320, IIGS_SCREEN_ROWS, 2, "Apple IIGS", NULL, false) == noErr);
	CHECK(_HIClassicScreenSetMode((SInt16)desk_width, IIGS_SCREEN_ROWS, mode640 ? 1 : 2, 2) == noErr);
	CHECK(_CGSDisplaySetFramebufferMemory(CGMainDisplayID(), memory->ram + IIGS_SCREEN, IIGS_SCREEN_BYTES) == kCGErrorSuccess);
	CHECK(SetDepth(GetMainDevice(), depth, 0, 0) == noErr);
	/* A pixel value of 640 mode has another color in every other column; the managers get the one between them. */
	static const uint16_t between[4] = {0x000, 0x808, 0x8f0, 0xfff};
	ColorSpec colors[16];
	for (int i = 0; i < 1 << depth; ++i) {
		unsigned color = mode640 ? between[i] : iigs_standard_colors[0][i];
		colors[i].value = (short)i;
		colors[i].rgb = (RGBColor){(unsigned short)((color >> 8 & 15) * 0x1111), (unsigned short)((color >> 4 & 15) * 0x1111),
			(unsigned short)((color & 15) * 0x1111)};
	}
	SetEntries(0, (short)((1 << depth) - 1), colors);
}

/* The tool sets up to QuickDraw II are started, the managers are there. */
static void open_desk(bool mode640)
{
	start_machine();
	open_screen(m.memory, mode640);
	CHECK(dispatch.tools = iigs_tools_create((struct iigs_tools_host){
		.context = &managers, .ticks = count_ticks, .desk_window = desk_window, .desk_menu = desk_menu,
	}, NULL));
	CHECK(iigs_qd_create(&qd, m.memory, m.mm) && iigs_qd_register(&qd, &dispatch));
	iigs_managers_create(&managers, &qd);
	CHECK(iigs_managers_register(&managers, &dispatch));
	TOOL(0x0204, 0x1000, mode640 ? 0x80 : 0, 0, m.id);
	CHECK(!tool_error);
}

static void close_desk(void)
{
	TOOL(0x0304);
	CHECK(!tool_error);
	iigs_managers_destroy(&managers);
	iigs_qd_destroy(&qd);
	iigs_tools_destroy(dispatch.tools);
	dispatch.tools = NULL;
	destroy(&m);
}

/* A pixel value of the screen */
static inline unsigned pixel_of(int x, int y)
{
	unsigned bits = desk_width == 640 ? 2 : 4, per = 8 / bits;
	uint8_t byte = m.memory->ram[IIGS_SCREEN + (unsigned)y * IIGS_SCREEN_ROW + (unsigned)x / per];
	return byte >> (8 - bits - bits * ((unsigned)x % per)) & ((1u << bits) - 1);
}

/* The rectangle of what is not white in a rectangle of the screen; empty when all of it is */
static inline Rect ink_bounds(Rect rect)
{
	const unsigned white = desk_width == 640 ? 3 : 15;
	Rect box = {rect.bottom, rect.right, rect.top, rect.left};
	bool any = false;
	for (short v = rect.top; v < rect.bottom; ++v)
		for (short h = rect.left; h < rect.right; ++h)
			if (pixel_of(h, v) != white) {
				any = true;
				box.top = v < box.top ? v : box.top;
				box.bottom = v + 1 > box.bottom ? (short)(v + 1) : box.bottom;
				box.left = h < box.left ? h : box.left;
				box.right = h + 1 > box.right ? (short)(h + 1) : box.right;
			}
	return any ? box : (Rect){0, 0, 0, 0};
}

static inline uint32_t get_long(uint32_t address)
{
	return iigs_read(m.memory->ram + address, 4);
}

static inline void put(uint32_t address, unsigned size, uint32_t value)
{
	uint8_t bytes[4];
	iigs_write(bytes, size, value);
	CHECK(iigs_guest_write(m.memory, address, bytes, size));
}

#endif
