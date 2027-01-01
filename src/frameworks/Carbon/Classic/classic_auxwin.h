/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The default auxiliary window record of the Color Window Manager and its window color table (Imaging With QuickDraw, "Color Window Manager":
   AuxWinRec, GetAuxWin, the window color table). The 68k launch (classic_windows.c, classic_GetAuxWin) and a PowerPC process
   (classic_toolbox.c, classic_tb_get_aux_win) make the record in their own memory and share this layout. GUESS WC1 (GUESS.tsv): the colors. */
#ifndef CLASSIC_AUXWIN_H
#define CLASSIC_AUXWIN_H

#include <stdint.h>

#include "classic_be.h"

/* the sizes of the records, and where the AuxWinRec holds awCTable */
enum { CLASSIC_AUXWIN_SIZE = 28, CLASSIC_AUXWIN_CTABLE = 8, CLASSIC_WCTB_ENTRIES = 13, CLASSIC_CTAB_HEADER = 8, CLASSIC_CTAB_ENTRY = 8 };
enum { CLASSIC_WCTB_SIZE = CLASSIC_CTAB_HEADER + CLASSIC_WCTB_ENTRIES * CLASSIC_CTAB_ENTRY };

/* Fills the zeroed block of CLASSIC_WCTB_SIZE bytes: ctSize is the number of entries less one, the entries are the part codes 0 to 12 of System 7
   with their colors. Content and title bar are white, frame, text and highlight black. The parts from 5 on are pairs of a light and a dark color
   that a window definition function mixes shades of (Macintosh Toolbox Essentials, Window Manager, "The Window Color Table Record"; Technical
   Note TB 33): highlight, title bar and dialog go from white to black, and the tinge from a light to a dark violet. A definition function
   looks for these parts without a check that they are there. */
static inline void classic_wctb_fill(uint8_t *table)
{
	static const uint16_t colors[CLASSIC_WCTB_ENTRIES][3] = {
		{ 0xFFFF, 0xFFFF, 0xFFFF }, { 0, 0, 0 }, { 0, 0, 0 }, { 0, 0, 0 }, { 0xFFFF, 0xFFFF, 0xFFFF },
		{ 0xFFFF, 0xFFFF, 0xFFFF }, { 0, 0, 0 }, /* wHiliteColorLight, wHiliteColorDark */
		{ 0xFFFF, 0xFFFF, 0xFFFF }, { 0, 0, 0 }, /* wTitleBarLight, wTitleBarDark */
		{ 0xFFFF, 0xFFFF, 0xFFFF }, { 0, 0, 0 }, /* wDialogLight, wDialogDark */
		{ 0xCCCC, 0xCCCC, 0xFFFF }, { 0x3333, 0x3333, 0x6666 }, /* wTingeLight, wTingeDark */
	};
	int i;

	classic_put16(table + 6, CLASSIC_WCTB_ENTRIES - 1);
	for (i = 0; i < CLASSIC_WCTB_ENTRIES; i++) {
		uint8_t *entry = table + CLASSIC_CTAB_HEADER + i * CLASSIC_CTAB_ENTRY;

		classic_put16(entry, (uint16_t)i);
		classic_put16(entry + 2, colors[i][0]);
		classic_put16(entry + 4, colors[i][1]);
		classic_put16(entry + 6, colors[i][2]);
	}
}

/* Fills the zeroed AuxWinRec: no owner, no next record, awCTable the handle of the table */
static inline void classic_auxwin_fill(uint8_t *record, uint32_t table_handle)
{
	classic_put32(record + CLASSIC_AUXWIN_CTABLE, table_handle);
}

#endif
