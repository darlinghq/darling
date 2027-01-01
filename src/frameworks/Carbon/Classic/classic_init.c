/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
#include "classic_init.h"

#include <stdio.h>
#include <string.h>

#include "../LaunchCFMApp/cfm_qd.h"
#include "classic_be.h"
#include "classic_internal.h"
#include "classic_mem.h"
#include "classic_qd_native.h"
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
CLASSIC_LATE_VOID(SetDialogFont, (int16_t font), (font))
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
void SetDialogFont(int16_t font);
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

static const struct classic_glue_env *bound_env;  /* where guest memory is (the launch's environment, never NULL once bound) */
static struct classic_grafport *bound_gp;
static uint32_t bound_a5;
static uint8_t *bound_lowmem;
static uint8_t *bound_qd;   /* the application's QuickDraw globals that InitGraf filled (cfm_qd_init's block), NULL before InitGraf */
static int bound_depth = 1; /* the depth the main screen has when the application starts */

void classic_init_bind(const struct classic_glue_env *env, struct classic_grafport *gp, uint32_t a5, uint8_t *lowmem, int depth)
{
	bound_env = env;
	bound_gp = gp;
	bound_a5 = a5;
	bound_lowmem = lowmem;
	bound_depth = depth > 0 ? depth : 1;
}

/* A guest address and a host pointer, and the block that a handle of the program names (its master pointer is a guest address) */
static uint8_t *host_of(uint32_t guest)
{
	return guest == 0 ? NULL : cg_host(bound_env, guest);
}

static uint32_t guest_of(const void *host)
{
	return cg_guest(bound_env, host);
}

static uint8_t *data_of(const void *handle)
{
	return cg_handle_data(bound_env, handle);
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

/* QuickDraw's BitMap of the main screen, as the program has it: Darling writes its own (CQN_BITMAP_SIZE bytes, 18 in a 64-bit host), and the base
   address is a guest address, 0 when the pixels are not in guest memory */
static void screen_bits(uint8_t out[CFM_QD_BITMAP_SIZE])
{
	uint8_t native[CQN_BITMAP_SIZE] = { 0 };

	GetQDGlobalsScreenBits(native);
	cqn_bitmap_to_classic(bound_env, native, out);
}

static void src_screen_bits(void *ctx, uint8_t out[CFM_QD_BITMAP_SIZE])
{
	(void)ctx;
	screen_bits(out);
}

/* The screen of a 68k application has the depth the launcher chose for it (classic_screen.h: the user's ClassicScreenDepth, else
   the Automatic rule of GUESS.tsv S1: 256 colours for a program of Color QuickDraw's time, 1 bit for one from before it), and the launch
   sets the main graphics device to that depth before the application runs (a PowerPC application keeps the display's depth unless a
   setting gives another). On the Macs with Color QuickDraw the user chose the depth in the Monitors control panel and a program found
   the screen at it, also when it looked at the device before InitGraf; on the Macs without, the screen was 1 bit. InitGraf does not
   change the depth. SetDepth gives the device the pixel map of that depth over the display's memory, which is
   shown (QuickDraw, CoreGraphics CGDisplayBaseAddress); the device has none when the SDK of the process is too new for that, and
   then qd.screenBits keeps its bounds only. qd.screenBits describes the main screen as QuickDraw does (GetQDGlobalsScreenBits):
   at 1 bit it is the screen's BitMap (Imaging With QuickDraw, "The BitMap Record": the pixels of the main screen on a machine without
   Color QuickDraw), at a greater depth the base address and the row size of the main device's pixel map with the screen's bounds,
   as classic_SetDepth keeps it. The low-memory globals that describe the screen follow it: ScrnBase (the base address), ScreenRow
   (the row size), ScrVRes and ScrHRes (72 dots per inch, Imaging With QuickDraw, "Graphics Devices": hRes and vRes of a pixel
   map). */
static void describe_screen(void)
{
	uint8_t bits[CFM_QD_BITMAP_SIZE];
	uint32_t at;
	uint8_t *p;

	screen_bits(bits);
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

void classic_init_screen(void)
{
	SetDepth(GetMainDevice(), (int16_t)bound_depth, 0, 0);
	describe_screen();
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
	enum { ROWBYTES_MASK = 0x3FFF };  /* the offsets in a GDevice and a PixMap are those of Darling's records, classic_qd_native.h */
	int16_t err = SetDepth(device, depth, which_flags, flags);
	const uint8_t *gd, *pixmap_handle, *pixmap;
	uint32_t at, base;
	uint8_t *p;

	if (err != 0 || device == NULL || device != GetMainDevice())
		return err;
	if (bound_qd != NULL)
		screen_bits(bound_qd + CFM_QD_AT_SCREENBITS);
	if (bound_lowmem == NULL)
		return err;
	if ((gd = *(const uint8_t *const *)device) == NULL || (pixmap_handle = cqn_pointer(gd + CQN_GD_PMAP)) == NULL
		|| (pixmap = *(const uint8_t *const *)pixmap_handle) == NULL || (base = cqn_guest(bound_env, cqn_pointer(pixmap))) == 0)
		return err;
#define LM_PUT(name, size, put, v) \
	do { if (classic_lowmem_address(name, size, &at, &(struct classic_error){ 0 }) == CLASSIC_OK) { p = bound_lowmem + at; put(p, v); } } while (0)
	LM_PUT("ScrnBase", 4, classic_put32, base);
	LM_PUT("ScreenRow", 2, classic_put16, (uint16_t)cqn_short(pixmap + CQN_ROWBYTES) & ROWBYTES_MASK);
#undef LM_PUT
	return err;
}

void classic_InitGraf(void *the_port_address)
{
	const struct cfm_qd_source src = { NULL, src_the_port, src_pattern, src_arrow, src_screen_bits };
	uint8_t *const the_port = the_port_address;  /* the glue has made the guest address a host pointer */
	const uint32_t at = guest_of(the_port);

	if (bound_gp == NULL || at < CFM_QD_BELOW_THEPORT) {
		fputs("classic: InitGraf ran with no launch bound, or its pointer is not above the QuickDraw globals\n", stderr);
		return;
	}
	describe_screen();
	bound_qd = the_port - CFM_QD_BELOW_THEPORT;
	cfm_qd_init(bound_qd, &src);
	classic_put32(host_of(bound_a5), at);
	classic_grafport_set_the_port_slot(bound_gp, the_port);
	classic_grafport_set_rand_seed_slot(bound_gp, bound_qd);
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

/* Before a Toolbox call: the low-memory global DlgFont is the number of the font of the dialogs and alerts made afterwards. A program sets it by
   storing into the global, which is all the 68k SetDAFont does (Inside Macintosh volume I, Dialog Manager, SetDAFont). */
void classic_dialog_font_before(void)
{
	static int16_t current;
	static uint32_t at;
	int16_t font;

	if (bound_lowmem == NULL || (at == 0 && classic_lowmem_address("DlgFont", 2, &at, &(struct classic_error){ 0 }) != CLASSIC_OK))
		return;
	font = (int16_t)classic_get16(bound_lowmem + at);
	if (font != current) {
		current = font;
		SetDialogFont(font);
	}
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

/* The fields of a request that its width table depends on: family, size and face (bytes 0-4) and device, numer and denom (bytes 6-15), the
   ones the table records. needBits (byte 5) only asks for the font's bits to be loaded and does not change the widths. */
static int same_width_request(const uint8_t *a, const uint8_t *b)
{
	return memcmp(a, b, 5) == 0 && memcmp(a + 6, b + 6, FM_INPUT_SIZE - 6) == 0;
}

/* Fills the table t (WT_SIZE bytes) for the request in, measured in the port */
static void fill_width_table(uint8_t *t, const uint8_t *in, void *port)
{
	int16_t family = (int16_t)classic_get16(in), size = (int16_t)classic_get16(in + 2);
	uint8_t face = in[4];
	int16_t old_font = GetPortTextFont(port), old_size = GetPortTextSize(port);
	uint8_t old_face = GetPortTextFace(port);
	int c;

	TextFont(family);
	TextSize(size);
	TextFace(face);
	memset(t, 0, WT_SIZE);
	for (c = 0; c < 256; c++)
		classic_put32(t + WT_TABDATA + 4 * c, (uint32_t)(uint16_t)CharWidth((int16_t)c) << 16);
	TextFont(old_font);
	TextSize(old_size);
	TextFace(old_face);
	classic_put16(t + WT_FID, (uint16_t)family);
	classic_put16(t + WT_FSIZE, (uint16_t)size);
	classic_put16(t + WT_FACE, face);
	memcpy(t + WT_DEVICE, in + 6, 2);
	memcpy(t + WT_INNUMER, in + 8, 4);
	memcpy(t + WT_INDENOM, in + 12, 4);
	classic_put16(t + WT_AFID, (uint16_t)family);
	t[WT_AFACE] = face;
	classic_put16(t + WT_VOUTPUT, width_scale((int16_t)classic_get16(in + 8), (int16_t)classic_get16(in + 12)));
	classic_put16(t + WT_HOUTPUT, width_scale((int16_t)classic_get16(in + 10), (int16_t)classic_get16(in + 14)));
	classic_put16(t + WT_VFACTOR, 256);
	classic_put16(t + WT_HFACTOR, 256);
	classic_put16(t + WT_ASIZE, (uint16_t)(size ? size : 12));
	classic_put16(t + WT_TABSIZE, WT_SIZE);
}

/* Measuring the 256 characters of a font is slow, and a program that lays out text in two or three fonts by turns asks for each of them
   again and again, so the tables of the last WIDTH_TABLES different requests are kept, each in a handle of its own, and the low-memory
   globals point to the one of the last request. What a program reads (Inside Macintosh: Text, "The Global Width Table") is the same whether
   the table was made again or kept. */
enum { WIDTH_TABLES = 12 };

/* Makes the global width table of the request in_rec, which the current port measures */
static void make_width_table(const uint8_t *in)
{
	static struct {
		void *handle;                     /* the table, in the system heap; NULL while unused */
		uint8_t made_for[FM_INPUT_SIZE];  /* the request it is of */
		uint32_t used;                    /* when it was last asked for */
	} tables[WIDTH_TABLES];
	static uint32_t clock;
	void *port = NULL;
	int i, pick = 0;

	if (bound_lowmem == NULL)
		return;
	for (i = 0; i < WIDTH_TABLES; i++) {
		if (tables[i].handle != NULL && same_width_request(tables[i].made_for, in))
			break;
	}
	if (i == WIDTH_TABLES) {
		uint8_t t[WT_SIZE];

		GetPort(&port);
		if (port == NULL)
			return;
		for (i = 0; i < WIDTH_TABLES; i++) {  /* an unused entry, else the one asked for longest ago */
			if (tables[i].handle == NULL) {
				pick = i;
				break;
			}
			if (tables[i].used < tables[pick].used)
				pick = i;
		}
		i = pick;
		if (tables[i].handle == NULL && (tables[i].handle = classic_NewHandleSysClear(WT_SIZE)) == NULL)
			return;
		fill_width_table(t, in, port);
		memcpy(data_of(tables[i].handle), t, WT_SIZE);
		memcpy(tables[i].made_for, in, FM_INPUT_SIZE);
	}
	tables[i].used = ++clock;
	set_low_memory_pointer("WidthTabHandle", guest_of(tables[i].handle));
	set_low_memory_pointer("WidthPtr", guest_of(data_of(tables[i].handle)));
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
		void *h = host_of(classic_get32(slot));
		int32_t size = params[i] ? params[i][0] + 1 : 1;

		/* a StringHandle, as NewString makes and SetString changes it: as long as the string (a program may take the length from the
		   handle) */
		if (!h) {
			h = classic_NewHandle(size);
			if (!h)
				continue;
			classic_put32(slot, guest_of(h));
		} else {
			classic_SetHandleSize(h, size);
			if (MemError() != 0)
				continue;
		}
		if (params[i])
			memcpy(data_of(h), params[i], (size_t)size);
		else
			*data_of(h) = 0;
	}
}
