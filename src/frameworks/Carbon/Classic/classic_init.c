/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
#include "classic_init.h"

#include <stdio.h>
#include <string.h>

#include "../LaunchCFMApp/cfm_qd.h"
#include "classic_be.h"
#include "classic_internal.h"
#include "classic_mem.h"
#include "classic_windows.h"
#include "classic_late.h"

#ifdef CLASSIC_LATE_BIND
CLASSIC_LATE_VOID(GetQDGlobalsWhite, (void *buf), (buf))
CLASSIC_LATE_VOID(GetQDGlobalsBlack, (void *buf), (buf))
CLASSIC_LATE_VOID(GetQDGlobalsGray, (void *buf), (buf))
CLASSIC_LATE_VOID(GetQDGlobalsLightGray, (void *buf), (buf))
CLASSIC_LATE_VOID(GetQDGlobalsDarkGray, (void *buf), (buf))
CLASSIC_LATE_VOID(GetQDGlobalsArrow, (void *buf), (buf))
CLASSIC_LATE_VOID(GetQDGlobalsScreenBits, (void *buf), (buf))
CLASSIC_LATE(void *, GetMainDevice, (void), ())
CLASSIC_LATE(int16_t, MemError, (void), ())
CLASSIC_LATE_VOID(ParamText, (const uint8_t *p0, const uint8_t *p1, const uint8_t *p2, const uint8_t *p3), (p0, p1, p2, p3))
CLASSIC_LATE(int16_t, FontScript, (void), ())
CLASSIC_LATE(int16_t, CharacterByteType, (void *text, int16_t offset, int16_t script), (text, offset, script))
CLASSIC_LATE(int16_t, CharacterType, (void *text, int16_t offset, int16_t script), (text, offset, script))
CLASSIC_LATE(uint8_t, FillParseTable, (void *table, int16_t script), (table, script))
CLASSIC_LATE(void *, FMSwapFont, (const void *in), (in))
CLASSIC_LATE_VOID(GetPort, (void **port), (port))
CLASSIC_LATE(int16_t, GetPortTextFont, (void *port), (port))
CLASSIC_LATE(int16_t, GetPortTextSize, (void *port), (port))
CLASSIC_LATE(uint8_t, GetPortTextFace, (void *port), (port))
CLASSIC_LATE_VOID(TextFont, (int16_t font), (font))
CLASSIC_LATE_VOID(TextSize, (int16_t size), (size))
CLASSIC_LATE_VOID(TextFace, (int16_t face), (face))
CLASSIC_LATE(int16_t, CharWidth, (int16_t ch), (ch))
CLASSIC_LATE(int16_t, SetDepth, (void *device, int16_t depth, int16_t which_flags, int16_t flags), (device, depth, which_flags, flags))
#else
void GetQDGlobalsWhite(void *p);
void GetQDGlobalsBlack(void *p);
void GetQDGlobalsGray(void *p);
void GetQDGlobalsLightGray(void *p);
void GetQDGlobalsDarkGray(void *p);
void GetQDGlobalsArrow(void *p);
void GetQDGlobalsScreenBits(void *p);
void *GetMainDevice(void);
int16_t MemError(void);
void ParamText(const uint8_t *p0, const uint8_t *p1, const uint8_t *p2, const uint8_t *p3);
int16_t FontScript(void);
int16_t CharacterByteType(void *text, int16_t offset, int16_t script);
int16_t CharacterType(void *text, int16_t offset, int16_t script);
uint8_t FillParseTable(void *table, int16_t script);
void *FMSwapFont(const void *in);
void GetPort(void **port);
int16_t GetPortTextFont(void *port);
int16_t GetPortTextSize(void *port);
uint8_t GetPortTextFace(void *port);
void TextFont(int16_t font);
void TextSize(int16_t size);
void TextFace(int16_t face);
int16_t CharWidth(int16_t ch);
int16_t SetDepth(void *device, int16_t depth, int16_t which_flags, int16_t flags);
#endif

static struct classic_grafport *bound_gp;
static uint32_t bound_a5;
static uint8_t *bound_lowmem;
static uint8_t *bound_qd;   /* the application's QuickDraw globals that InitGraf filled (cfm_qd_init's block), NULL before InitGraf */
static int bound_depth = 1; /* the depth InitGraf gives the main screen */

void classic_init_bind(struct classic_grafport *gp, uint32_t a5, uint8_t *lowmem, int depth)
{
	bound_gp = gp;
	bound_a5 = a5;
	bound_lowmem = lowmem;
	bound_depth = depth > 0 ? depth : 1;
}

static uint32_t src_the_port(void *ctx)
{
	(void)ctx;
	return classic_grafport_current(bound_gp);
}

static void src_pattern(void *ctx, enum cfm_qd_pattern which, uint8_t out[CFM_QD_PATTERN_SIZE])
{
	(void)ctx;
	switch (which) {
	case CFM_QD_WHITE: GetQDGlobalsWhite(out); break;
	case CFM_QD_BLACK: GetQDGlobalsBlack(out); break;
	case CFM_QD_GRAY: GetQDGlobalsGray(out); break;
	case CFM_QD_LTGRAY: GetQDGlobalsLightGray(out); break;
	case CFM_QD_DKGRAY: GetQDGlobalsDarkGray(out); break;
	}
}

static void src_arrow(void *ctx, uint8_t out[CFM_QD_CURSOR_SIZE])
{
	(void)ctx;
	GetQDGlobalsArrow(out);
}

static void src_screen_bits(void *ctx, uint8_t out[CFM_QD_BITMAP_SIZE])
{
	(void)ctx;
	GetQDGlobalsScreenBits(out);
}

/* The screen of a 68k application has the depth the launcher chose for it (classic_screen.h: the user's ClassicScreenDepth, else
   the Automatic rule of GUESS.tsv S1: 256 colours for a program of Color QuickDraw's time, 1 bit for one from before it), and InitGraf
   sets the main graphics device to that depth (a PowerPC application keeps the display's depth unless a setting gives another). On
   the Macs with Color QuickDraw the user chose the depth in the Monitors control panel and a program found the screen at it; on the
   Macs without, the screen was 1 bit. SetDepth gives the device the pixel map of that depth over the display's memory, which is
   shown (QuickDraw, CoreGraphics CGDisplayBaseAddress); the device has none when the SDK of the process is too new for that, and
   then qd.screenBits keeps its bounds only. qd.screenBits describes the main screen as QuickDraw does (GetQDGlobalsScreenBits):
   at 1 bit it is the screen's BitMap (Imaging With QuickDraw, "The BitMap Record": the pixels of the main screen on a machine without
   Color QuickDraw), at a greater depth the base address and the row size of the main device's pixel map with the screen's bounds,
   as classic_SetDepth keeps it. The low-memory globals that describe the screen follow it: ScrnBase (the base address), ScreenRow
   (the row size), ScrVRes and ScrHRes (72 dots per inch, Imaging With QuickDraw, "Graphics Devices": hRes and vRes of a pixel
   map). */
static void classic_screen_setup(void)
{
	uint8_t bits[CFM_QD_BITMAP_SIZE];
	uint32_t at;
	uint8_t *p;

	SetDepth(GetMainDevice(), (int16_t)bound_depth, 0, 0);
	GetQDGlobalsScreenBits(bits);
	if (bound_lowmem == NULL)
		return;
#define LM_PUT(name, size, put, v) \
	do { if (classic_lowmem_address(name, size, &at, &(struct classic_error){ 0 }) == CLASSIC_OK) { p = bound_lowmem + at; put(p, v); } } while (0)
	LM_PUT("ScrnBase", 4, classic_put32, classic_get32(bits));
	LM_PUT("ScreenRow", 2, classic_put16, classic_get16(bits + 4));
	LM_PUT("ScrVRes", 2, classic_put16, 72);
	LM_PUT("ScrHRes", 2, classic_put16, 72);
#undef LM_PUT
}

/* SetDepth(gd, depth, whichFlags, flags): Darling's SetDepth and then, when the device is the main one, the low-memory globals that describe the
   screen follow its new pixel map: ScrnBase is the base address of the main screen's memory and ScreenRow its row size in bytes (Inside Macintosh:
   Imaging With QuickDraw, "Graphics Devices": the main screen's pixel map), so a depth change moves the row size from the 1-bit screen's to the new
   depth's. A program that finds the screen through them, as the programs that wrote the screen directly did before Color QuickDraw, then strides
   the memory as it is. qd.screenBits, the BitMap of the main screen in the application's QuickDraw globals, is made again from QuickDraw's
   description of the screen (GetQDGlobalsScreenBits), so that the base address, the row size and the bounds that it holds are the main
   device's whatever the depth is, as ScrnBase and ScreenRow are (Imaging With QuickDraw, "BitMap": the BitMap of the entire main screen). */
int16_t classic_SetDepth(void *device, int16_t depth, int16_t which_flags, int16_t flags)
{
	enum { GD_PMAP = 22, PM_BASEADDR = 0, PM_ROWBYTES = 4, ROWBYTES_MASK = 0x3FFF };  /* offsets in a GDevice and a PixMap (Imaging With QuickDraw) */
	int16_t err = SetDepth(device, depth, which_flags, flags);
	const uint8_t *gd, *pixmap_handle, *pixmap;
	uint32_t at;
	uint8_t *p;

	if (err != 0 || device == NULL || device != GetMainDevice())
		return err;
	if (bound_qd != NULL)
		GetQDGlobalsScreenBits(bound_qd + CFM_QD_AT_SCREENBITS);
	if (bound_lowmem == NULL)
		return err;
	if ((gd = *(const uint8_t *const *)device) == NULL || (pixmap_handle = *(const uint8_t *const *)(gd + GD_PMAP)) == NULL
		|| (pixmap = *(const uint8_t *const *)pixmap_handle) == NULL || classic_get32(pixmap + PM_BASEADDR) == 0)
		return err;
#define LM_PUT(name, size, put, v) \
	do { if (classic_lowmem_address(name, size, &at, &(struct classic_error){ 0 }) == CLASSIC_OK) { p = bound_lowmem + at; put(p, v); } } while (0)
	LM_PUT("ScrnBase", 4, classic_put32, classic_get32(pixmap + PM_BASEADDR));
	LM_PUT("ScreenRow", 2, classic_put16, classic_get16(pixmap + PM_ROWBYTES) & ROWBYTES_MASK);
#undef LM_PUT
	return err;
}

void classic_InitGraf(void *the_port_address)
{
	const struct cfm_qd_source src = { NULL, src_the_port, src_pattern, src_arrow, src_screen_bits };
	uint32_t at = (uint32_t)(uintptr_t)the_port_address;

	if (bound_gp == NULL || at < CFM_QD_BELOW_THEPORT) {
		fputs("classic: InitGraf ran with no launch bound, or its pointer is not above the QuickDraw globals\n", stderr);
		return;
	}
	classic_screen_setup();
	/* a guest address is a host address, below 4 GiB */
	bound_qd = (uint8_t *)(uintptr_t)(at - CFM_QD_BELOW_THEPORT);
	cfm_qd_init(bound_qd, &src);
	classic_put32((uint8_t *)(uintptr_t)bound_a5, at);
	classic_grafport_set_the_port_slot(bound_gp, (uint8_t *)(uintptr_t)at);
	classic_grafport_set_rand_seed_slot(bound_gp, (uint8_t *)(uintptr_t)(at - CFM_QD_BELOW_THEPORT));
}

void classic_InitFonts(void)
{
}

void classic_InitWindows(void)
{
	classic_windows_init();
}

void classic_InitMenus(void)
{
}

void classic_DebugStr(const uint8_t *message)
{
	(void)message;
}

/* Debugger: a Macintosh without a debugger installed ignores it, as DebugStr (GUESS C80) */
void classic_Debugger(void)
{
}

void classic_SetFontLock(uint8_t lock)
{
	(void)lock;
}

/* SetFScaleDisable(fscaleDisable) and SetFractEnable(enable) (Inside Macintosh: Imaging With QuickDraw, Fonts; IM IV Font Manager): the Font Manager
   keeps each as a flag byte in low memory (FScaleDisable at 0xA63, FractEnable at 0xBF4), and a program that reads the byte finds the value it
   set. Darling draws text with the host's fonts, which it can render at every size and with fractional advances, so the flags have no other
   effect here (GUESS FM1). */
static void font_flag(const char *name, uint8_t value)
{
	uint32_t at;

	if (bound_lowmem != NULL && classic_lowmem_address(name, 1, &at, &(struct classic_error){ 0 }) == CLASSIC_OK)
		bound_lowmem[at] = value;
}

void classic_SetFScaleDisable(uint8_t disable)
{
	font_flag("FScaleDisable", disable);
}

void classic_SetFractEnable(uint8_t enable)
{
	font_flag("FractEnable", enable);
}

/* The Script Manager calls that name no script (Inside Macintosh: Text, Script Manager) act on the font script, which is the Roman script of a
   system that has only that script: CharByte, CharType and ParseTable are CharacterByteType, CharacterType and FillParseTable of that script
   (GUESS SM1). */
int16_t classic_CharByte(void *text, int16_t offset)
{
	return CharacterByteType(text, offset, FontScript());
}

int16_t classic_CharType(void *text, int16_t offset)
{
	return CharacterType(text, offset, FontScript());
}

uint8_t classic_ParseTable(void *table)
{
	return FillParseTable(table, FontScript());
}

/* FMSwapFont(inRec): the Font Manager's answer to a font request is an FMOutput record (26 bytes: Inside Macintosh volume IV, Font Manager), and
   the function returns a pointer to it that the 68k reads. Darling's QuickDraw keeps its own record at an address that a 24-bit application
   cannot reach, so the answer is copied to a record in the system heap, which every call overwrites as the Font Manager's does (GUESS FM2). */
enum { FM_OUTPUT_SIZE = 26 };

/* The global width table (Inside Macintosh: Text, "The Global Width Table"): the widths of the 256 characters of the font of the last
   request in Fixed, followed by what the Font Manager recorded of the request. A program that lays out text itself reads it through the
   low-memory globals WidthTabHandle and WidthPtr, which every FMSwapFont sets (WidthPtr is the table's address right after the call).
   The handles in the record (the font and family resources) are NIL, as in the FMOutput record. */
enum {
	WT_TABDATA = 0, WT_FID = 1036, WT_FSIZE = 1038, WT_FACE = 1040, WT_DEVICE = 1042, WT_INNUMER = 1044, WT_INDENOM = 1048,
	WT_AFID = 1052, WT_AFACE = 1059, WT_VOUTPUT = 1060, WT_HOUTPUT = 1062, WT_VFACTOR = 1064, WT_HFACTOR = 1066, WT_ASIZE = 1068,
	WT_TABSIZE = 1070, WT_SIZE = 1072, FM_INPUT_SIZE = 16
};

/* numer/denom as the 8.8 fixed-point factor of the table; 1 when either is not positive */
static uint16_t width_scale(int16_t numer, int16_t denom)
{
	int32_t v = numer > 0 && denom > 0 ? (int32_t)numer * 256 / denom : 256;

	return (uint16_t)(v > 0x7FFF ? 0x7FFF : v);
}

static void set_low_memory_pointer(const char *name, uint32_t value)
{
	struct classic_error err;
	uint32_t at;

	if (classic_lowmem_address(name, 4, &at, &err) == CLASSIC_OK)
		classic_put32(bound_lowmem + at, value);
}

/* Makes the global width table of the request in_rec, which the current port measures */
static void make_width_table(const uint8_t *in)
{
	static void *table;                   /* the handle of the table, in the system heap */
	static uint8_t made_for[FM_INPUT_SIZE];  /* the request the table is of */
	int16_t family = (int16_t)classic_get16(in), size = (int16_t)classic_get16(in + 2);
	uint8_t face = in[4], *t;
	void *port = NULL;
	int c;

	if (bound_lowmem == NULL)
		return;
	if (table == NULL || memcmp(made_for, in, sizeof made_for) != 0) {
		uint8_t widths[WT_SIZE];
		int16_t old_font, old_size;
		uint8_t old_face;

		GetPort(&port);
		if (port == NULL || (table == NULL && (table = classic_NewHandleSysClear(WT_SIZE)) == NULL))
			return;
		old_font = GetPortTextFont(port);
		old_size = GetPortTextSize(port);
		old_face = GetPortTextFace(port);
		TextFont(family);
		TextSize(size);
		TextFace(face);
		memset(widths, 0, sizeof widths);
		for (c = 0; c < 256; c++)
			classic_put32(widths + WT_TABDATA + 4 * c, (uint32_t)(uint16_t)CharWidth((int16_t)c) << 16);
		TextFont(old_font);
		TextSize(old_size);
		TextFace(old_face);
		classic_put16(widths + WT_FID, (uint16_t)family);
		classic_put16(widths + WT_FSIZE, (uint16_t)size);
		classic_put16(widths + WT_FACE, face);
		memcpy(widths + WT_DEVICE, in + 6, 2);
		memcpy(widths + WT_INNUMER, in + 8, 4);
		memcpy(widths + WT_INDENOM, in + 12, 4);
		classic_put16(widths + WT_AFID, (uint16_t)family);
		widths[WT_AFACE] = face;
		classic_put16(widths + WT_VOUTPUT, width_scale((int16_t)classic_get16(in + 8), (int16_t)classic_get16(in + 12)));
		classic_put16(widths + WT_HOUTPUT, width_scale((int16_t)classic_get16(in + 10), (int16_t)classic_get16(in + 14)));
		classic_put16(widths + WT_VFACTOR, 256);
		classic_put16(widths + WT_HFACTOR, 256);
		classic_put16(widths + WT_ASIZE, (uint16_t)(size ? size : 12));
		classic_put16(widths + WT_TABSIZE, WT_SIZE);
		memcpy(*(void **)table, widths, WT_SIZE);
		memcpy(made_for, in, sizeof made_for);
	}
	t = *(uint8_t **)table;
	set_low_memory_pointer("WidthTabHandle", (uint32_t)(uintptr_t)table);
	set_low_memory_pointer("WidthPtr", (uint32_t)(uintptr_t)t);
}

void *classic_FMSwapFont(const void *in_rec)
{
	static void *record;
	const void *answer = FMSwapFont(in_rec);

	if (record == NULL)
		record = classic_NewPtrSysClear(FM_OUTPUT_SIZE);
	if (record != NULL && answer != NULL)
		memcpy(record, answer, FM_OUTPUT_SIZE);
	if (answer != NULL && ((const uint8_t *)answer)[0] == 0 && ((const uint8_t *)answer)[1] == 0)  /* errNum noErr */
		make_width_table(in_rec);
	return record;
}

/* CouldAlert, FreeAlert, CouldDialog and FreeDialog (Inside Macintosh: Toolbox Essentials, Dialog Manager) only read an alert's or a
   dialog's resources into memory ahead of time, or let them go again. Darling's Dialog Manager reads them when the alert or dialog is
   used, so there is nothing to do. */
void classic_CouldAlert(int16_t id)
{
	(void)id;
}

void classic_FreeAlert(int16_t id)
{
	(void)id;
}

void classic_CouldDialog(int16_t id)
{
	(void)id;
}

void classic_FreeDialog(int16_t id)
{
	(void)id;
}

/* ParamText, and DAStrings, the low-memory global at 0xAA0 that holds four handles to the strings (Inside Macintosh volume I, Dialog
   Manager, "ParamText", and the global variables list): a program may read them there to replace ^0 to ^3 in text of its own. The Dialog
   Manager keeps its own copy, which is what dialogs show; a NIL parameter is the empty string there too. */
void classic_ParamText(const uint8_t *p0, const uint8_t *p1, const uint8_t *p2, const uint8_t *p3)
{
	const uint8_t *params[4] = { p0, p1, p2, p3 };
	struct classic_error err;
	uint32_t at;
	int i;

	ParamText(p0, p1, p2, p3);
	if (!bound_lowmem || classic_lowmem_address("DAStrings", 16, &at, &err) != CLASSIC_OK)
		return;
	for (i = 0; i < 4; i++) {
		uint8_t *slot = bound_lowmem + at + 4 * i;
		void *h = (void *)(uintptr_t)classic_get32(slot);
		int32_t size = params[i] ? params[i][0] + 1 : 1;

		/* a StringHandle, as NewString makes and SetString changes it: as long as the string (a program may take the length from the
		   handle) */
		if (!h) {
			h = classic_NewHandle(size);
			if (!h)
				continue;
			classic_put32(slot, (uint32_t)(uintptr_t)h);
		} else {
			classic_SetHandleSize(h, size);
			if (MemError() != 0)
				continue;
		}
		if (params[i])
			memcpy(*(void **)h, params[i], (size_t)size);
		else
			**(uint8_t **)h = 0;
	}
}
