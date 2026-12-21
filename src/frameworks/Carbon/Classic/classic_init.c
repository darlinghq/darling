/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
#include "classic_init.h"

#include <stdio.h>

#include "../LaunchCFMApp/cfm_qd.h"
#include "classic_be.h"
#include "classic_internal.h"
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
int16_t SetDepth(void *device, int16_t depth, int16_t which_flags, int16_t flags);
#endif

static struct classic_grafport *bound_gp;
static uint32_t bound_a5;
static uint8_t *bound_lowmem;
static uint8_t *bound_qd;   /* the application's QuickDraw globals that InitGraf filled (cfm_qd_init's block), NULL before InitGraf */

void classic_init_bind(struct classic_grafport *gp, uint32_t a5, uint8_t *lowmem)
{
	bound_gp = gp;
	bound_a5 = a5;
	bound_lowmem = lowmem;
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

/* The screen of a 68k application is the 1-bit screen of the Macs of its time: classic QuickDraw's qd.screenBits is a BitMap,
   which describes the screen's pixels only when they are 1 bit (Imaging With QuickDraw, "The BitMap Record"; the book says the
   main screen's pixels are in screenBits only on a machine without Color QuickDraw), and the programs that write the screen
   directly take it as 1-bit. So the main graphics device is set to 1 bit for a 68k application (a PowerPC application keeps
   the display's depth). GUESS.tsv S1. SetDepth gives the device the 1-bit pixel map over the display's memory, which is
   shown (QuickDraw, CoreGraphics CGDisplayBaseAddress); the device has none when the SDK of the process is too new for
   that, and then qd.screenBits keeps its bounds only. The low-memory globals that describe the screen follow the BitMap:
   ScrnBase (the base address), ScreenRow (the row size), ScrVRes and ScrHRes (72 dots per inch, Imaging With QuickDraw,
   "Graphics Devices": hRes and vRes of a pixel map). */
static void classic_screen_setup(void)
{
	uint8_t bits[CFM_QD_BITMAP_SIZE];
	uint32_t at;
	uint8_t *p;

	SetDepth(GetMainDevice(), 1, 0, 0);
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
